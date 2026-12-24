#include <QDir>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QtConcurrent/QtConcurrentRun>
#include <QUrl>
#include <QVariantMap>

#include <algorithm>
#include <utility>

#include "gladllm/ByteSize.h"
#include "gladllm/HardwareInfo.h"
#include "gladllm/HostInfo.h"
#include "gladllm/HttpClient.h"
#include "gladllm/InstalledState.h"
#include "gladllm/KnownModels.h"
#include "gladllm/LaunchProfile.h"
#include "gladllm/LaunchProfileStore.h"
#include "gladllm/LlamaServerProcess.h"
#include "gladllm/ModelMemoryEstimator.h"
#include "gladllm/ProcessGuard.h"
#include "gladllm/RuntimeController.h"
#include "gladllm/RuntimeLocator.h"
#include "gladllm/RuntimePaths.h"
#include "gladllm/RuntimeSettings.h"
#include "gladllm/ServerCapabilities.h"
#include "gladllm/ServerLaunchConfig.h"
#include "gladllm/ServerOwner.h"
#include "gladllm/SingleInstanceGuard.h"
#include "gladllm/TaskRegistry.h"

namespace gladllm {

namespace {
constexpr int kModelsRequestTimeoutMs = 10000;   // /v1/models query
constexpr int kExternalContextTimeoutMs = 3000;  // the external server's model list
constexpr int kProbeTimeoutMs = 120000;          // RuntimeLocator::probeCached (cold Metal cache)
constexpr int kShutdownTimeoutMs = 5000;         // shutdownSync grace
constexpr double kMemoryBudgetFactor = 0.9;

// The managed server may listen only where the other machines cannot reach
// it; the launch host is compared by its host part ("host:port" and bracketed
// spellings are tolerated), case-insensitively.
bool isLoopbackHost(QString host)
{
    host = host.trimmed();
    if (host.startsWith(QLatin1Char('['))) {
        const int close = host.indexOf(QLatin1Char(']'));
        if (close > 0)
            host = host.mid(1, close - 1);
    } else if (host.count(QLatin1Char(':')) == 1) {
        host.truncate(host.indexOf(QLatin1Char(':')));  // a port, not part of "::1"
    }
    return host.compare(QLatin1String("127.0.0.1"), Qt::CaseInsensitive) == 0 || host.compare(QLatin1String("::1"), Qt::CaseInsensitive) == 0 ||
           host.compare(QLatin1String("localhost"), Qt::CaseInsensitive) == 0;
}

// The external server's context window: it publishes the size of every model
// in /v1/models. The app needs it to keep a request inside the window
// (ADR 193): without it the thinking budget cannot yield before the answer,
// and a request that does not fit is aborted by the server.
QHash<QString, int> externalContextSizes(const QString &baseUrl, const QString &apiKey)
{
    if (baseUrl.isEmpty())
        return {};
    QString root = baseUrl;
    while (root.endsWith('/'))
        root.chop(1);
    HttpClient::Options options;
    options.timeoutMs = kExternalContextTimeoutMs;
    if (!apiKey.isEmpty())
        options.authorization = "Bearer " + apiKey.toUtf8();
    const HttpClient::Response response = HttpClient::get(QUrl(root + QStringLiteral("/v1/models")), options, 5, /*allowInsecure=*/true);
    if (!response.error.isEmpty() || response.status != 200)
        return {};
    const QJsonDocument doc = QJsonDocument::fromJson(response.body);
    const QJsonArray models = doc.object().value(QStringLiteral("data")).toArray();
    QHash<QString, int> sizes;
    for (const QJsonValue &value : models) {
        const QJsonObject object = value.toObject();
        const int size = object.value(QStringLiteral("max_model_len")).toInt();
        if (size > 0)
            sizes.insert(object.value(QStringLiteral("id")).toString(), size);
    }
    return sizes;
}

// What the worker reads for an external task: the key from the secret
// provider and the server's context windows for its models.
struct ExternalRoleSecrets {
    QString apiKey;
    QHash<QString, int> contextSizes;  // model → window; empty when it was not fetched
    // Why there was no key, when there was none. A store that refused — the
    // item belongs to another build of the app — is not the same as a store
    // that has no key at all, and the user has to be told which one it is.
    QString keyError;
    SecretStatus keyStatus = SecretStatus::Ok;
};

bool isSecretBlocked(SecretStatus status)
{
    return status == SecretStatus::Refused || status == SecretStatus::Unavailable || status == SecretStatus::Failed;
}
}  // namespace

RuntimeController::RuntimeController(RuntimeSettings &settings, LaunchProfileStore &launchProfiles, const TaskRegistry &tasks, const KnownModels &models, InstalledState *state, QObject *parent)
    : QObject(parent), m_settings(settings), m_launchProfiles(launchProfiles), m_tasks(tasks), m_models(models), m_installedState(state), m_lastRuntimeRootDir(settings.runtimeRootDir()),
      m_lastRuntimeModelsDir(settings.runtimeModelsDir()), m_resolveRole(tasks.defaultTask()), m_startedRole(tasks.defaultTask())
{
    recomputeConfigValid();
    recomputeLaunchConfigDirty();
    recomputeTaskModels();
    connect(&m_settings, &RuntimeSettings::changed, this, &RuntimeController::recomputeConfigValid);
    connect(&m_settings, &RuntimeSettings::changed, this, &RuntimeController::recomputeLaunchConfigDirty);
    connect(&m_settings, &RuntimeSettings::changed, this, &RuntimeController::invalidateResolvedCache);
    connect(&m_settings, &RuntimeSettings::changed, this, &RuntimeController::recomputeTaskModels);
    connect(&m_settings, &RuntimeSettings::changed, this, [this]() {
        const QString rootDir = m_settings.runtimeRootDir();
        const QString modelsDir = m_settings.runtimeModelsDir();
        if (rootDir != m_lastRuntimeRootDir || modelsDir != m_lastRuntimeModelsDir) {
            m_lastRuntimeRootDir = rootDir;
            m_lastRuntimeModelsDir = modelsDir;
            scanForOrphanedServer();
        }
    });
    // A saved launch profile is a launch-setting change like any other.
    connect(&m_launchProfiles, &LaunchProfileStore::profileChanged, this, &RuntimeController::recomputeLaunchConfigDirty);
    scanForOrphanedServer();
}

void RuntimeController::setSecretProvider(const SecretProvider &provider)
{
    m_secretProvider = provider;
    invalidateResolvedCache();
}

void RuntimeController::setTaskMessageHandler(const TaskMessageHandler &handler)
{
    m_taskMessageHandler = handler;
}

QString RuntimeController::orphanInfo() const
{
    if (!m_orphan.isValid())
        return {};
    return tr("A llama-server from a previous %1 run is still running "
              "(pid %2, port %3).")
        .arg(applicationName())
        .arg(m_orphan.pid)
        .arg(m_orphan.port);
}

void RuntimeController::scanForOrphanedServer()
{
    const RuntimePaths paths = m_installedState ? m_installedState->paths() : currentPaths();
    const QString ownerPath = QDir(paths.runtimeDir()).filePath(QStringLiteral("owner.json"));
    m_orphanJsonPath = ownerPath;

    ServerOwnerRecord found;
    const bool orphan = ServerOwner::findOrphan(ownerPath, &found);
    if (orphan == m_orphan.isValid() && (!orphan || found.pid == m_orphan.pid))
        return;

    m_orphan = orphan ? found : ServerOwnerRecord{};
    emit orphanChanged();
    if (orphan)
        qWarning().noquote() << orphanInfo();
}

QString RuntimeController::terminateOrphan()
{
    if (!m_orphan.isValid())
        return tr("No orphaned server to terminate");
    if (!ServerOwner::isOrphan(m_orphan))
        return tr("The orphaned server is already gone");
    if (!ProcessGuard::terminateProcess(m_orphan.pid))
        return tr("Unable to terminate the process (pid %1)").arg(m_orphan.pid);
    ServerOwner::clear(m_orphanJsonPath);
    m_orphan = ServerOwnerRecord{};
    emit orphanChanged();
    return {};
}

RuntimePaths RuntimeController::currentPaths() const
{
    return RuntimePaths(m_settings.runtimeRootDir(), m_settings.runtimeModelsDir());
}

void RuntimeController::setSingleInstanceHeld(bool held)
{
    if (m_lockedOut == held)
        return;
    m_lockedOut = held;
    if (held)
        setStatusMessage(tr("Another %1 instance is already running; "
                            "local server operations are disabled.")
                             .arg(applicationName()));
    emit lockedOutChanged();
}

void RuntimeController::bindSingleInstanceGuard(SingleInstanceGuard *guard)
{
    m_instanceGuard = guard;
}

void RuntimeController::refreshSingleInstanceLock()
{
    if (!m_instanceGuard)
        return;
    QString error;
    const bool soleInstance = m_instanceGuard->tryAcquire(error);
    setSingleInstanceHeld(!soleInstance);
}

void RuntimeController::setState(RuntimeState next)
{
    if (m_state == next)
        return;
    m_state = next;
    m_resolvedCache.clear();
    if (next != RuntimeState::Starting && next != RuntimeState::Ready) {
        m_hasStartedConfig = false;
        if (m_launchConfigDirty) {
            m_launchConfigDirty = false;
            emit launchConfigDirtyChanged();
        }
    }
    emit stateChanged();
}

void RuntimeController::setBusyState(AppBusyState next)
{
    if (m_busyState == next)
        return;
    m_busyState = next;
    emit busyStateChanged();
}

void RuntimeController::setStatusMessage(const QString &msg)
{
    if (m_statusMessage == msg)
        return;
    m_statusMessage = msg;
    emit statusMessageChanged();
}

void RuntimeController::setLoadProgressPercent(int pct)
{
    if (m_loadProgressPercent == pct)
        return;
    m_loadProgressPercent = pct;
    emit loadProgressChanged();
}

void RuntimeController::recomputeConfigValid()
{
    const QString program = m_settings.serverPath().trimmed();
    const bool serverOk = !program.isEmpty() && QFileInfo(program).isFile();
    const bool modelOk = managedModelPathValid();

    // Without a managed task the local runtime is not used at all: neither the
    // binary nor a model file is needed then.
    const bool valid = !hasManagedTasks() || (serverOk && modelOk);

    const bool changed = valid != m_configValid || serverOk != m_serverPathValid || modelOk != m_modelPathValid;
    m_configValid = valid;
    m_serverPathValid = serverOk;
    m_modelPathValid = modelOk;
    if (changed)
        emit configValidChanged();
    if (valid && m_state == RuntimeState::NotConfigured)
        setState(RuntimeState::Stopped);
    else if (!valid && m_state == RuntimeState::Stopped)
        setState(RuntimeState::NotConfigured);
}

void RuntimeController::recomputeLaunchConfigDirty()
{
    const QString role = m_startedRole.isEmpty() ? m_tasks.defaultTask() : m_startedRole;
    ServerLaunchConfig current = ServerLaunchConfig::fromSettings(m_settings, m_launchProfiles, role);
    current.program = m_settings.serverPath().trimmed();
    const bool dirty = m_hasStartedConfig && current != m_startedConfig;
    if (dirty == m_launchConfigDirty)
        return;
    m_launchConfigDirty = dirty;
    emit launchConfigDirtyChanged();
}

void RuntimeController::invalidateResolvedCache()
{
    m_resolvedCache.clear();
    m_externalContextSizes.clear();
}

ConnectionMode RuntimeController::modeFromSettings(const RuntimeSettings &settings)
{
    return settings.managedTasks().isEmpty() ? ConnectionMode::External : ConnectionMode::Managed;
}

ConnectionMode RuntimeController::modeForRole(const RuntimeSettings &settings, const QString &task)
{
    return settings.isManagedTask(task) ? ConnectionMode::Managed : ConnectionMode::External;
}

ConnectionMode RuntimeController::modeForRole(const QString &task) const
{
    return modeForRole(m_settings, task);
}

bool RuntimeController::hasManagedTasks() const
{
    return !m_settings.managedTasks().isEmpty();
}

QString RuntimeController::firstManagedRole() const
{
    const QStringList roles = m_settings.managedTasks();
    return roles.isEmpty() ? QString() : roles.first();
}

QString RuntimeController::selfTestRole() const
{
    if (!hasManagedTasks())
        return QString();
    const QString defaultTask = m_tasks.defaultTask();
    if (!defaultTask.isEmpty() && modeForRole(defaultTask) == ConnectionMode::Managed)
        return defaultTask;
    return firstManagedRole();
}

// A managed task without a model of its own reuses the running server's
// model, so the rule is: every model that is set must be on disk, and one
// managed task must have a model.
bool RuntimeController::managedModelPathValid() const
{
    bool anyModel = false;
    for (const QString &task : m_tasks.taskIds()) {
        if (modeForRole(task) != ConnectionMode::Managed)
            continue;
        const QString model = m_settings.modelPathForTask(task).trimmed();
        if (model.isEmpty())
            continue;
        if (!QFileInfo(model).isFile())
            return false;
        anyModel = true;
    }
    return anyModel;
}

QString RuntimeController::roleModelPath(const QString &task) const
{
    return m_settings.modelPathForTask(task).trimmed();
}

QString RuntimeController::roleMmprojPath(const QString &task) const
{
    return m_settings.projectorPathForTask(task).trimmed();
}

bool RuntimeController::serverRunsRole(const QString &task) const
{
    const QString want = roleModelPath(task);
    if (want.isEmpty())
        return true;
    if (m_startedConfig.modelPath.trimmed() != want || m_startedConfig.mmprojPath.trimmed() != roleMmprojPath(task))
        return false;
    if (task == m_startedRole)
        return true;  // the running server is this task's own; changed launch settings are the restart banner's business

    // One model for both roles: the same weights are already loaded, and the
    // request parameters travel in the request body, so only the startup flags
    // can force a reload. Comparing them is what keeps the same model from being
    // loaded again between tasks — and what makes a task whose own layer differs
    // (a wider context, a different KV type, a vision budget) get the server it
    // asked for instead of the other task's.
    // The alias is a label and stays out: the running one is what
    // buildManagedConnection() reports and the request names.
    ServerLaunchConfig forRole = ServerLaunchConfig::fromSettings(m_settings, m_launchProfiles, task);
    forRole.program = m_startedConfig.program;
    forRole.modelAlias = m_startedConfig.modelAlias;
    return forRole == m_startedConfig;
}

QString RuntimeController::formatTaskMessage(TaskMessage kind, const QString &task, const QString &detail) const
{
    if (m_taskMessageHandler) {
        const QString custom = m_taskMessageHandler(kind, task, detail);
        if (!custom.isEmpty())
            return custom;
    }
    const QString label = m_tasks.displayName(task).isEmpty() ? task : m_tasks.displayName(task);
    switch (kind) {
    case TaskMessage::ModelNotSelected:
        return tr("%1 model is not selected").arg(label);
    case TaskMessage::ModelFileNotFound:
        return tr("%1 model file not found: %2").arg(label, detail);
    case TaskMessage::SwitchingToModel:
        return tr("Switching to the %1 model…").arg(label);
    }
    return QString();
}

QString RuntimeController::roleConfigError(const QString &task, CheckFailure *failure) const
{
    const auto note = [failure](CheckFailure kind) {
        if (failure)
            *failure = kind;
    };

    // An external task has no local server to look for: the check of the
    // server path below is the managed task's business alone.
    if (modeForRole(task) != ConnectionMode::Managed)
        return QString();

    const QString program = m_settings.serverPath().trimmed();
    if (program.isEmpty()) {
        note(CheckFailure::RuntimeMissing);
        return tr("Managed server is not configured");
    }
    if (!QFileInfo(program).isFile()) {
        note(CheckFailure::RuntimeMissing);
        return tr("File not found: %1").arg(program);
    }

    const QString model = roleModelPath(task);
    if (const QString buildError = modelBuildError(task); !buildError.isEmpty())
        return buildError;
    if (model.isEmpty()) {
        note(CheckFailure::ModelMissing);
        return formatTaskMessage(TaskMessage::ModelNotSelected, task);
    }
    if (!QFileInfo(model).isFile()) {
        note(CheckFailure::ModelMissing);
        return formatTaskMessage(TaskMessage::ModelFileNotFound, task, model);
    }
    return QString();
}

QString RuntimeController::modelBuildError(const QString &task) const
{
    const QString modelId = m_settings.modelIdForTask(task);
    const ModelTaskBinding *binding = m_models.binding(modelId, task);
    const ModelDescriptor *descriptor = m_models.find(modelId);
    const QString minBuild = descriptor ? descriptor->minBuild : QString();
    if (minBuild.isEmpty())
        return QString();

    ProbeResult probe;
    RuntimeLocator::cachedProbe(m_settings.serverPath(), currentPaths().cacheDir(), probe);
    if (!probe.ok || !probe.capabilities.ok)
        return QString();  // the binary says nothing; the start reports that
    if (ServerCapabilities::buildAtLeast(probe.capabilities.build, minBuild))
        return QString();

    const QString label = (binding && !binding->alias.isEmpty()) ? binding->alias : modelId;
    return tr("%1 needs llama.cpp %2 or newer (this build is %3) — update the "
              "runtime in Settings → Runtime")
        .arg(label, minBuild, probe.capabilities.build);
}

bool RuntimeController::taskModelAvailable(const QString &task) const
{
    const QString resolved = m_tasks.canonical(task);
    if (resolved.isEmpty())
        return false;
    if (modeForRole(resolved) == ConnectionMode::Managed)
        return QFileInfo::exists(m_settings.modelPathForTask(resolved));
    return !m_settings.modelNameForTask(resolved).trimmed().isEmpty();
}

void RuntimeController::recomputeTaskModels()
{
    QHash<QString, bool> fresh;
    for (const QString &task : m_tasks.taskIds())
        fresh.insert(task, taskModelAvailable(task));
    if (fresh == m_taskModels)
        return;
    m_taskModels = std::move(fresh);
    emit taskModelsChanged();
}

ResolvedConnection RuntimeController::resolveExternal(const QString &task) const
{
    ResolvedConnection conn;
    conn.baseUrl = m_settings.baseUrlForTask(task);
    conn.modelId = m_settings.modelNameForTask(task);
    conn.connectionTimeoutMs = m_settings.connectionTimeoutMs();
    conn.responseTimeoutMs = m_settings.responseTimeoutMs();
    return conn;
}

void RuntimeController::resolveExternalReady(QObject *context, const QString &task, const std::function<void(const ResolvedConnection &)> &onResolved)
{
    const auto cached = m_resolvedCache.constFind(task);
    if (cached != m_resolvedCache.constEnd()) {
        onResolved(cached.value());
        return;
    }

    // The key lives in the OS secret store, and reading it can block: a
    // locked keychain asks the user. The read happens in a worker, the
    // answer comes back to the GUI thread.
    ResolvedConnection conn = resolveExternal(task);
    const SecretProvider provider = m_secretProvider;
    const bool sizesKnown = m_externalContextSizes.contains(conn.baseUrl);
    const QHash<QString, int> knownSizes = m_externalContextSizes.value(conn.baseUrl);
    QPointer<RuntimeController> self(this);
    QPointer<QObject> guard(context);

    auto *watcher = new QFutureWatcher<ExternalRoleSecrets>();
    connect(watcher, &QFutureWatcher<ExternalRoleSecrets>::finished, watcher, [self, watcher, conn, onResolved, task, guard, context]() mutable {
        watcher->deleteLater();
        if (self.isNull())
            return;
        const ExternalRoleSecrets secrets = watcher->result();
        conn.apiKey = secrets.apiKey;
        conn.contextSize = secrets.contextSizes.value(conn.modelId, 0);
        if (conn.apiKey.isEmpty() && isSecretBlocked(secrets.keyStatus)) {
            // The key is in the store, and the store would not give it. The
            // request would go out without it and the server would answer
            // "API key required" — so the reason is named here instead.
            conn.error = tr("The API key is in the system secret store, but the store did not give it: %1").arg(secrets.keyError);
            conn.failure = CheckFailure::RequestRejected;
        } else {
            self->m_externalContextSizes.insert(conn.baseUrl, secrets.contextSizes);
        }
        if (conn.error.isEmpty())
            self->m_resolvedCache.insert(task, conn);
        if (context && guard.isNull())
            return;  // the caller is gone
        onResolved(conn);
    });
    watcher->setFuture(QtConcurrent::run([provider, task, conn, sizesKnown, knownSizes]() {
        ExternalRoleSecrets secrets;
        if (provider) {
            const SecretValue secret = provider(SecretKind::EndpointKey, task);
            secrets.apiKey = secret.value;
            secrets.keyError = secret.error;
            secrets.keyStatus = secret.status;
        }
        const bool keyBlocked = secrets.apiKey.isEmpty() && isSecretBlocked(secrets.keyStatus);
        // The window of every model comes with one request per server: the
        // tasks usually share the server, and the list is the same for all.
        secrets.contextSizes = (sizesKnown || keyBlocked) ? knownSizes : externalContextSizes(conn.baseUrl, secrets.apiKey);
        return secrets;
    }));
}

void RuntimeController::ensureConnectionReady(const std::function<void(const ResolvedConnection &)> &onResolved)
{
    ensureConnectionReady(nullptr, m_tasks.defaultTask(), onResolved);
}

void RuntimeController::ensureConnectionReady(QObject *context, const std::function<void(const ResolvedConnection &)> &onResolved)
{
    ensureConnectionReady(context, m_tasks.defaultTask(), onResolved);
}

void RuntimeController::ensureConnectionReady(const QString &task, const std::function<void(const ResolvedConnection &)> &onResolved)
{
    ensureConnectionReady(nullptr, task, onResolved);
}

void RuntimeController::ensureConnectionReady(QObject *context, const QString &task, const std::function<void(const ResolvedConnection &)> &onResolved)
{
    const QString resolvedTask = m_tasks.canonical(task);
    if (resolvedTask.isEmpty()) {
        ResolvedConnection fail;
        fail.error = tr("Unknown task: %1").arg(task);
        fail.failure = CheckFailure::Unknown;
        if (!context || !QPointer<QObject>(context).isNull())
            onResolved(fail);
        return;
    }

    if (modeForRole(resolvedTask) == ConnectionMode::External) {
        resolveExternalReady(context, resolvedTask, onResolved);
        return;
    }

    // Steady state: the server is Ready on this task and nothing that feeds
    // the connection has changed since the last resolve. Answering the
    // per-block calls from the cache keeps them off the /v1/models round-trip;
    // every state transition or settings change clears it, and an in-flight
    // resolve follows the queue below.
    if (!m_resolveInProgress && !m_switching && m_state == RuntimeState::Ready && !m_lockedOut && serverRunsRole(resolvedTask)) {
        const auto cached = m_resolvedCache.constFind(resolvedTask);
        if (cached != m_resolvedCache.constEnd()) {
            onResolved(cached.value());
            return;
        }
    }

    PendingResolve pending;
    pending.context = context;
    pending.guarded = context != nullptr;
    pending.role = resolvedTask;
    pending.onResolved = onResolved;

    if (m_resolveInProgress) {
        auto &queue = resolvedTask == m_resolveRole ? m_resolveCallbacks : m_deferredResolves;
        queue.push_back(std::move(pending));
        return;
    }

    m_resolveCallbacks.push_back(std::move(pending));
    startResolveForRole(resolvedTask);
}

void RuntimeController::startResolveForRole(const QString &task)
{
    m_resolveInProgress = true;
    m_resolveRole = task;

    if (m_lockedOut) {
        failResolve(tr("Another %1 instance is already running").arg(applicationName()), CheckFailure::InstanceRunning);
        return;
    }

    const bool serverLive = m_state == RuntimeState::Ready || m_state == RuntimeState::Starting;
    const bool switchNeeded = serverLive && !serverRunsRole(task);

    if (!serverLive || switchNeeded) {
        CheckFailure configFailure = CheckFailure::Unknown;
        const QString roleError = roleConfigError(task, &configFailure);
        if (!roleError.isEmpty()) {
            failResolve(roleError, configFailure);
            return;
        }
        if (!serverLive && m_state != RuntimeState::Stopping && !m_settings.autoStart() && !m_settings.startOnDemand()) {
            failResolve(tr("Server is not set to start automatically. "
                           "Start it from the main window or Settings → Runtime."),
                        CheckFailure::AutostartOff);
            return;
        }
    }

    if (switchNeeded) {
        beginRoleSwitch();
        return;
    }
    beginManagedResolve();
}

void RuntimeController::beginManagedResolve()
{
    switch (m_state) {
    case RuntimeState::Ready:
        fetchManagedModels();
        break;
    case RuntimeState::Starting:
    case RuntimeState::Stopping:
        break;
    case RuntimeState::NotConfigured: {
        CheckFailure configFailure = CheckFailure::Unknown;
        const QString roleError = roleConfigError(m_resolveRole, &configFailure);
        if (!roleError.isEmpty()) {
            failResolve(roleError, configFailure);
            break;
        }
        Q_FALLTHROUGH();
    }
    case RuntimeState::Stopped:
    case RuntimeState::Failed: {
        setBusyState(AppBusyState::StartingRuntime);
        const QString err = startServer(m_resolveRole);
        if (!err.isEmpty()) {
            setBusyState(AppBusyState::Idle);
            failResolve(err, m_startFailure);
        }
        break;
    }
    }  // switch (m_state)
}

void RuntimeController::deliverCallbacks(const std::vector<PendingResolve> &callbacks, const ResolvedConnection &conn)
{
    for (const auto &cb : callbacks) {
        if (cb.guarded && cb.context.isNull())
            continue;
        cb.onResolved(conn);
    }
}

void RuntimeController::completeResolve(ResolvedConnection conn)
{
    m_switching = false;
    if (!m_resolveInProgress)
        return;
    m_resolveInProgress = false;
    if (conn.error.isEmpty() && !conn.baseUrl.isEmpty())
        m_resolvedCache.insert(m_resolveRole, conn);
    const auto callbacks = std::move(m_resolveCallbacks);
    m_resolveCallbacks.clear();
    deliverCallbacks(callbacks, conn);

    if (m_resolveInProgress || m_deferredResolves.empty())
        return;

    const QString nextRole = m_deferredResolves.front().role;
    for (const auto &cb : std::as_const(m_deferredResolves)) {
        if (cb.role == nextRole)
            m_resolveCallbacks.push_back(cb);
    }
    m_deferredResolves.erase(std::remove_if(m_deferredResolves.begin(), m_deferredResolves.end(), [nextRole](const PendingResolve &cb) { return cb.role == nextRole; }), m_deferredResolves.end());

    startResolveForRole(nextRole);
}

void RuntimeController::failResolve(const QString &message, CheckFailure failure)
{
    ResolvedConnection fail;
    fail.error = message;
    fail.failure = failure;
    completeResolve(std::move(fail));
}

void RuntimeController::onServerStateForResolve()
{
    if (!m_resolveInProgress) {
        m_switching = false;
        if (m_state == RuntimeState::Ready || m_state == RuntimeState::Stopped || m_state == RuntimeState::Failed)
            setBusyState(AppBusyState::Idle);
        return;
    }
    if (m_state == RuntimeState::Ready) {
        fetchManagedModels();
    } else if (m_state == RuntimeState::Failed) {
        if (m_switching) {
            m_switching = false;
            beginManagedResolve();
            return;
        }
        setBusyState(AppBusyState::Idle);
        failResolve(describeServerFailure(), serverFailureKind());
    } else if (m_state == RuntimeState::Stopping || m_state == RuntimeState::Stopped) {
        if (m_switching) {
            if (m_state == RuntimeState::Stopped) {
                m_switching = false;
                beginManagedResolve();
            }
            return;
        }
        setBusyState(AppBusyState::Idle);
        failResolve(tr("Server stopped"), CheckFailure::ServerStartFailed);
    }
}

void RuntimeController::beginRoleSwitch()
{
    m_switching = true;
    setBusyState(AppBusyState::StartingRuntime);
    setLoadProgressPercent(-1);
    setStatusMessage(formatTaskMessage(TaskMessage::SwitchingToModel, m_resolveRole));
    if (!m_server) {
        m_switching = false;
        beginManagedResolve();
        return;
    }
    m_server->stop();  // Stopped → onServerStateForResolve → beginManagedResolve
}

ResolvedConnection RuntimeController::buildManagedConnection() const
{
    ResolvedConnection conn;
    const int port = m_server ? m_server->resolvedPort() : m_settings.launchPort();
    QUrl url;
    url.setScheme(QStringLiteral("http"));
    url.setHost(m_settings.launchHost());
    url.setPort(port);
    conn.baseUrl = url.toString();
    // A server this process spawned authenticates with its per-start token; a
    // server adopted from a previous run carries the token of its own start in
    // owner.json, and a record without one (an older build, a hand start) gets
    // keyless requests.
    if (m_server) {
        conn.apiKey = m_server->authToken();
    } else {
        const RuntimePaths paths = m_installedState ? m_installedState->paths() : currentPaths();
        conn.apiKey = ServerOwner::read(QDir(paths.runtimeDir()).filePath(QStringLiteral("owner.json"))).token;
    }
    if (!m_startedConfig.modelAlias.isEmpty())
        conn.modelId = m_startedConfig.modelAlias;
    else if (const ModelTaskBinding *binding = m_models.binding(m_settings.modelIdForTask(m_startedRole), m_startedRole))
        conn.modelId = binding->alias;
    if (conn.modelId.isEmpty())
        conn.modelId = managedAlias();
    conn.connectionTimeoutMs = m_settings.connectionTimeoutMs();
    conn.responseTimeoutMs = m_settings.responseTimeoutMs();
    return conn;
}

void RuntimeController::fetchManagedModels()
{
    const ResolvedConnection conn = buildManagedConnection();
    m_modelsBaseUrl = conn.baseUrl;
    if (!m_modelsNet)
        m_modelsNet = new QNetworkAccessManager(this);

    HttpClient::Options options;
    options.timeoutMs = kModelsRequestTimeoutMs;
    if (!conn.apiKey.isEmpty())
        options.authorization = "Bearer " + conn.apiKey.toUtf8();
    QNetworkRequest req = HttpClient::makeRequest(QUrl(m_modelsBaseUrl + QStringLiteral("/v1/models")), options);
    QNetworkReply *reply = m_modelsNet->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() { onModelsReply(reply); });
}

void RuntimeController::onModelsReply(QNetworkReply *reply)
{
    reply->deleteLater();
    if (!m_resolveInProgress)
        return;

    const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() != QNetworkReply::NoError || code < 200 || code >= 300) {
        setBusyState(AppBusyState::Idle);
        failResolve(tr("Failed to query /v1/models: %1").arg(reply->errorString()), CheckFailure::NoAnswer);
        return;
    }

    QJsonArray data;
    QString parseError;
    if (!LlamaServerProcess::parseModelsResponse(reply->readAll(), data, &parseError)) {
        setBusyState(AppBusyState::Idle);
        failResolve(tr("Server returned a malformed /v1/models response: %1").arg(parseError), CheckFailure::RequestRejected);
        return;
    }
    if (data.isEmpty()) {
        setBusyState(AppBusyState::Idle);
        failResolve(tr("Server advertised no models via /v1/models. "
                       "Select a model in Settings → Models"),
                    CheckFailure::ModelMissing);
        return;
    }

    const QString alias = buildManagedConnection().modelId;
    QString modelId;
    for (const QJsonValue &v : data) {
        if (v.toObject().value(QStringLiteral("id")).toString() == alias) {
            modelId = alias;
            break;
        }
    }
    if (modelId.isEmpty())
        modelId = data.first().toObject().value(QStringLiteral("id")).toString();

    ResolvedConnection conn = buildManagedConnection();
    conn.modelId = modelId;
    setBusyState(AppBusyState::Idle);
    completeResolve(std::move(conn));
}

QString RuntimeController::describeServerFailure() const
{
    QString msg = m_server ? translateServerLine(m_server->lastError()) : QString();
    const QString tail = m_server ? m_server->ringBuffer(20).join(QStringLiteral("\n")) : QString();
    if (!tail.isEmpty()) {
        if (msg.isEmpty())
            msg = tr("Server failed");
        msg += QStringLiteral("\n\n") + tail;
    }
    return msg;
}

CheckFailure RuntimeController::serverFailureKind() const
{
    if (!m_server)
        return CheckFailure::ServerStartFailed;
    return classifyServerLine(m_server->lastError());
}

CheckFailure RuntimeController::classifyServerLine(const QString &line)
{
    if (line.contains(QStringLiteral("address already in use")) || line.contains(QStringLiteral("failed to bind")) || line.contains(QStringLiteral("cannot bind")))
        return CheckFailure::PortBusy;
    if (line.contains(QStringLiteral("cudaMalloc failed")) || line.contains(QStringLiteral("buffer_type_alloc_buffer")))
        return CheckFailure::NotEnoughMemory;
    if (line.contains(QStringLiteral("cudart64")) || line.contains(QStringLiteral("libvulkan.so.1")))
        return CheckFailure::BackendUnavailable;
    if (line.contains(QStringLiteral("failed to load model")) || line.contains(QStringLiteral("no such file")))
        return CheckFailure::ModelMissing;
    if (line.contains(QStringLiteral("unknown model architecture")))
        return CheckFailure::ModelRejected;
    return CheckFailure::ServerStartFailed;
}

QString RuntimeController::translateServerLine(const QString &line)
{
    if (line.isEmpty())
        return QString();
    if (line.contains(QStringLiteral("address already in use")) || line.contains(QStringLiteral("failed to bind")) || line.contains(QStringLiteral("cannot bind")))
        return tr("Port is busy. Change the port or enable auto-pick");
    if (line.contains(QStringLiteral("unknown argument")) || line.contains(QStringLiteral("invalid argument")))
        return tr("The server rejected an argument that is not supported by your build");
    if (line.contains(QStringLiteral("failed to load model")) || line.contains(QStringLiteral("no such file")))
        return tr("Model file not found. Re-check the model path in Settings");
    if (line.contains(QStringLiteral("cudaMalloc failed")) || line.contains(QStringLiteral("buffer_type_alloc_buffer")))
        return tr("Not enough VRAM. Lower --n-gpu-layers or --ctx-size");
    if (line.contains(QStringLiteral("cudart64")))
        return tr("CUDA runtime not installed. Install the CUDA archive or pick CPU/Vulkan");
    if (line.contains(QStringLiteral("libvulkan.so.1")))
        return tr("Vulkan is unavailable; pick a different backend");
    if (line.contains(QStringLiteral("unknown model architecture")))
        return tr("This GGUF format is not supported by your llama.cpp build");
    if (line.contains(QStringLiteral("did not answer /health")))
        return tr("Server did not respond in time; see the log below");
    return line;
}

QString RuntimeController::startServer()
{
    const QString role = firstManagedRole();
    if (role.isEmpty())
        return tr("No task uses the managed runtime");
    return startServer(role);
}

QString RuntimeController::startServer(const QString &task)
{
    auto refuse = [this](const QString &message, CheckFailure failure) {
        setStatusMessage(message);
        m_startFailure = failure;
        return message;
    };

    m_startFailure = CheckFailure::Unknown;

    const QString program = m_settings.serverPath().trimmed();
    if (program.isEmpty())
        return refuse(tr("No server binary selected"), CheckFailure::RuntimeMissing);
    const QFileInfo fi(program);
    if (!fi.exists())
        return refuse(tr("File not found: %1").arg(program), CheckFailure::RuntimeMissing);
    if (m_lockedOut)
        return refuse(tr("Another instance is already running"), CheckFailure::InstanceRunning);

    if (m_server && (m_server->state() == RuntimeState::Starting || m_server->state() == RuntimeState::Ready || m_server->state() == RuntimeState::Stopping))
        return refuse(tr("Server is already running"), CheckFailure::ServerStartFailed);

    const QString launchHost = m_settings.launchHost();
    if (!isLoopbackHost(launchHost) && !m_settings.allowNonLoopback())
        return refuse(tr("Host %1 is not allowed: the server is available only locally. "
                         "To allow a non-loopback host, enable the allowNonLoopback setting")
                          .arg(launchHost),
                      CheckFailure::Unknown);

    if (modeForRole(task) == ConnectionMode::Managed) {
        CheckFailure configFailure = CheckFailure::Unknown;
        const QString roleError = roleConfigError(task, &configFailure);
        if (!roleError.isEmpty()) {
            setStatusMessage(roleError);
            m_startFailure = configFailure;
            return roleError;
        }
    }

    RuntimePaths paths = m_installedState ? m_installedState->paths() : currentPaths();
    paths.ensureDirectories();
    const quint64 generation = ++m_startGeneration;
    const QString cacheDir = paths.cacheDir();
    setStatusMessage(tr("Probing %1…").arg(fi.fileName()));

    auto *watcher = new QFutureWatcher<ProbeResult>(this);
    connect(watcher, &QFutureWatcher<ProbeResult>::finished, this, [this, watcher, task, program, generation]() {
        const ProbeResult probe = watcher->result();
        watcher->deleteLater();
        if (generation != m_startGeneration)
            return;  // cancelled or superseded by a newer start
        finishStartServer(task, program, probe);
    });
    watcher->setFuture(QtConcurrent::run([program, cacheDir]() { return RuntimeLocator::probeCached(program, cacheDir, kProbeTimeoutMs); }));
    return QString();
}

void RuntimeController::finishStartServer(const QString &task, const QString &program, const ProbeResult &probe)
{
    if (!probe.ok) {
        setStatusMessage(probe.error);
        if (m_resolveInProgress) {
            setBusyState(AppBusyState::Idle);
            failResolve(probe.error, CheckFailure::ServerStartFailed);
        }
        return;
    }

    const QFileInfo fi(program);
    RuntimePaths paths = m_installedState ? m_installedState->paths() : currentPaths();
    paths.ensureDirectories();

    ServerLaunchConfig cfg = ServerLaunchConfig::fromSettings(m_settings, m_launchProfiles, task);
    cfg.program = program;
    QStringList args = cfg.toArguments(probe.capabilities);

    LlamaServerProcess::Options opts;
    opts.program = program;
    opts.arguments = args;
    opts.workingDirectory = fi.absolutePath();
    opts.host = m_settings.launchHost();
    opts.port = m_settings.launchPort();
    opts.startupTimeoutMs = m_settings.startupTimeoutMs();
    opts.autoRestart = m_settings.autoRestart();
    opts.logFile = paths.serverLogPath();
    opts.ownerJsonPath = QDir(paths.runtimeDir()).filePath(QStringLiteral("owner.json"));
    opts.stopOnExit = m_settings.stopOnExit();

    if (!m_server) {
        m_server = new LlamaServerProcess(opts, this);
        connect(m_server, &LlamaServerProcess::stateChanged, this, [this]() {
            setState(m_server->state());
            onServerStateForResolve();
        });
        connect(m_server, &LlamaServerProcess::statusMessageChanged, this, [this]() { setStatusMessage(m_server->statusMessage()); });
        connect(m_server, &LlamaServerProcess::loadProgressChanged, this, [this]() { setLoadProgressPercent(m_server->loadProgressPercent()); });
        emit serverChanged();
    } else {
        m_server->setOptions(opts);
    }

    setBusyState(AppBusyState::StartingRuntime);
    setLoadProgressPercent(-1);
    const QString err = m_server->start();
    if (!err.isEmpty()) {
        setBusyState(AppBusyState::Idle);
        setState(RuntimeState::Failed);
        setStatusMessage(err);
        if (m_resolveInProgress)
            failResolve(err, CheckFailure::ServerStartFailed);
        return;
    }
    if (m_server->state() == RuntimeState::Failed) {
        setBusyState(AppBusyState::Idle);
        const QString fail = describeServerFailure();
        setStatusMessage(fail);
        if (m_resolveInProgress)
            failResolve(fail, serverFailureKind());
        return;
    }
    setState(RuntimeState::Starting);
    m_startedConfig = cfg;
    m_startedConfig.program = program;
    m_startedRole = task;
    m_hasStartedConfig = true;
    recomputeLaunchConfigDirty();
    setStatusMessage(tr("Starting server…"));
}

void RuntimeController::stopServer()
{
    if (!m_server)
        return;
    cancelPendingRestart();
    setBusyState(AppBusyState::StoppingRuntime);
    m_server->stop();
    setLoadProgressPercent(-1);
    setBusyState(AppBusyState::Idle);
}

void RuntimeController::cancelPendingRestart()
{
    if (m_restartConn) {
        disconnect(m_restartConn);
        m_restartConn = QMetaObject::Connection();
    }
}

void RuntimeController::restartServer()
{
    // Restart brings back the server for the task it was serving: the dirty
    // comparison is per started task, so restarting with a default task here
    // would silently move the server onto a different task's model.
    if (!m_hasStartedConfig && !hasManagedTasks())
        return;
    const QString role = m_hasStartedConfig ? m_startedRole : firstManagedRole();
    if (m_server && m_server->state() != RuntimeState::Stopped) {
        setBusyState(AppBusyState::StoppingRuntime);
        setStatusMessage(tr("Stopping…"));
        cancelPendingRestart();
        m_restartConn = connect(m_server, &LlamaServerProcess::stateChanged, this, [this, role]() {
            if (m_server->state() != RuntimeState::Stopped)
                return;
            cancelPendingRestart();
            setBusyState(AppBusyState::Idle);
            const QString err = startServer(role);
            if (!err.isEmpty())
                setStatusMessage(err);
        });
        m_server->stop();
        return;
    }
    const QString err = startServer(role);
    if (!err.isEmpty())
        setStatusMessage(err);
}

QString RuntimeController::launchCommandPreview()
{
    if (!hasManagedTasks())
        return QString();
    const QString program = m_settings.serverPath().trimmed();
    if (program.isEmpty())
        return QString();
    const RuntimePaths paths = m_installedState ? m_installedState->paths() : currentPaths();
    ProbeResult probe;
    RuntimeLocator::cachedProbe(program, paths.cacheDir(), probe);
    ServerLaunchConfig cfg = ServerLaunchConfig::fromSettings(m_settings, m_launchProfiles, firstManagedRole());
    cfg.program = program;
    return cfg.toDisplayCommand(probe.ok ? probe.capabilities : ServerCapabilities{});
}

QVariantMap RuntimeController::estimateModelMemory(const QString &modelPath, const QString &role)
{
    QVariantMap out;
    const QString resolved = m_tasks.canonical(role);
    const QString task = role.isEmpty() ? m_tasks.defaultTask() : (resolved.isEmpty() ? role : resolved);
    const QString modelId = m_settings.modelIdForTask(task);
    const LaunchProfile launch = m_launchProfiles.activeProfile(modelId, task);
    const QString mmprojPath = m_settings.projectorPathForTask(task).trimmed();

    // A model of the catalog carries the numbers measured against llama.cpp
    // (ADR 191); anything else is read from its own header.
    const ModelDescriptor *descriptor = m_models.find(modelId);
    ModelMemoryShape shape;
    bool valid = false;
    QString error;
    if (descriptor && descriptor->memory.valid) {
        shape = shapeFromCard(descriptor->memory);
        valid = true;
    } else {
        shape = shapeFromFile(modelPath, &valid, &error);
    }
    shape.weightsBytes = QFileInfo(modelPath).size();
    shape.projectorBytes = mmprojPath.isEmpty() ? 0 : QFileInfo(mmprojPath).size();

    const int visionTokens = descriptor ? m_models.visionTokensFor(*descriptor, task) : 0;
    const ModelMemoryBudget budget = budgetFromLaunch(launch, visionTokens);
    const ModelMemoryEstimate e = estimateMemory(shape, budget);

    out.insert(QStringLiteral("modelBytes"), e.modelBytes);
    out.insert(QStringLiteral("mmprojBytes"), e.mmprojBytes);
    out.insert(QStringLiteral("draftBytes"), e.draftBytes);
    out.insert(QStringLiteral("draftContextBytes"), e.draftContextBytes);
    out.insert(QStringLiteral("kvCacheBytes"), e.kvCacheBytes);
    out.insert(QStringLiteral("computeBufferBytes"), e.computeBufferBytes);
    out.insert(QStringLiteral("visionBufferBytes"), e.visionBufferBytes);
    out.insert(QStringLiteral("overheadBytes"), e.overheadBytes);
    out.insert(QStringLiteral("totalBytes"), e.totalBytes);
    out.insert(QStringLiteral("requiredVramBytes"), e.requiredVramBytes);
    out.insert(QStringLiteral("systemRamBytes"), e.systemRamBytes);
    out.insert(QStringLiteral("valid"), valid);
    out.insert(QStringLiteral("error"), error);
    out.insert(QStringLiteral("nLayer"), e.nLayer);
    out.insert(QStringLiteral("nKvLayer"), e.nKvLayer);
    out.insert(QStringLiteral("nKvHead"), e.nKvHead);
    out.insert(QStringLiteral("headDim"), e.headDim);
    out.insert(QStringLiteral("overBudget"), valid && e.systemRamBytes > 0 && e.requiredVramBytes > static_cast<qint64>(e.systemRamBytes * kMemoryBudgetFactor));

    const HardwareReport hardware = HardwareInfo::detect();
    out.insert(QStringLiteral("vramBytes"), hardware.primaryGpuMemoryBytes());
    out.insert(QStringLiteral("vramBudgetBytes"), hardware.memoryBudgetBytes());
    out.insert(QStringLiteral("overVramBudget"), valid && hardware.primaryGpuMemoryBytes() > 0 && e.requiredVramBytes > hardware.primaryGpuMemoryBytes());
    out.insert(QStringLiteral("totalLabel"), formatBytes(e.totalBytes));
    out.insert(QStringLiteral("requiredLabel"), formatBytes(e.requiredVramBytes));
    out.insert(QStringLiteral("draftLabel"), formatBytes(e.draftBytes + e.draftContextBytes));
    out.insert(QStringLiteral("modelLabel"), formatBytes(e.modelBytes));
    out.insert(QStringLiteral("mmprojLabel"), formatBytes(e.mmprojBytes));
    out.insert(QStringLiteral("kvLabel"), formatBytes(e.kvCacheBytes));
    out.insert(QStringLiteral("computeLabel"), formatBytes(e.computeBufferBytes));
    out.insert(QStringLiteral("visionLabel"), formatBytes(e.visionBufferBytes));
    out.insert(QStringLiteral("overheadLabel"), formatBytes(e.overheadBytes));
    out.insert(QStringLiteral("vramLabel"), formatBytes(hardware.primaryGpuMemoryBytes()));

    const bool cpuOffload = descriptor && descriptor->memory.valid && descriptor->memory.cpuOffload;
    out.insert(QStringLiteral("cpuOffload"), cpuOffload);
    const qint64 vramBudget = hardware.primaryGpuMemoryBytes() > 0 ? hardware.memoryBudgetBytes() : 0;
    const MemorySplit s = splitForVramBudget(e, vramBudget);
    out.insert(QStringLiteral("splitInVramLabel"), cpuOffload ? (s.weightsInVramBytes > 0 ? formatBytes(s.weightsInVramBytes) : QStringLiteral("0 B")) : QString());
    out.insert(QStringLiteral("splitInRamLabel"), cpuOffload ? formatBytes(s.weightsInRamBytes) : QString());
    out.insert(QStringLiteral("vramFloorLabel"), cpuOffload ? formatBytes(e.vramFloorBytes) : QString());
    out.insert(QStringLiteral("requiredRamLabel"), cpuOffload ? formatBytes(ramFloorLabelBytes(e.requiredRamBytes)) : QString());
    out.insert(QStringLiteral("ramLabel"), formatBytes(e.systemRamBytes));
    out.insert(QStringLiteral("overRamBudget"), cpuOffload && valid && e.systemRamBytes > 0 && e.requiredRamBytes > e.systemRamBytes);
    return out;
}

void RuntimeController::cancelPendingStart()
{
    if (!hasManagedTasks())
        return;
    if (!m_resolveInProgress && m_deferredResolves.empty())
        return;

    setBusyState(AppBusyState::Idle);
    ++m_startGeneration;
    const QString message = tr("Server start cancelled");

    const auto deferred = std::move(m_deferredResolves);
    m_deferredResolves.clear();

    if (m_resolveInProgress) {
        failResolve(message);
        if (m_server && m_server->state() == RuntimeState::Starting) {
            m_server->stop();
            setLoadProgressPercent(-1);
        }
    }

    ResolvedConnection fail;
    fail.error = message;
    deliverCallbacks(deferred, fail);
    setStatusMessage(tr("Stopped"));
}

void RuntimeController::shutdownSync()
{
    cancelPendingRestart();
    if (m_server)
        m_server->shutdownSync(kShutdownTimeoutMs);
}

void RuntimeController::retranslate()
{
    if (m_server)
        m_server->retranslate();
}

}  // namespace gladllm