#pragma once

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>
#include <QVariant>

#include <functional>
#include <vector>

#include "gladllm/ConnectionMode.h"
#include "gladllm/ResolvedConnection.h"
#include "gladllm/RuntimeLocator.h"
#include "gladllm/RuntimePaths.h"
#include "gladllm/SecretProvider.h"
#include "gladllm/ServerLaunchConfig.h"
#include "gladllm/ServerOwner.h"

class QNetworkAccessManager;
class QNetworkReply;

namespace gladllm {

class InstalledState;
class KnownModels;
class LaunchProfileStore;
class LlamaServerProcess;
class RuntimeSettings;
class SingleInstanceGuard;
class TaskRegistry;

enum class TaskMessage {
    ModelNotSelected,
    ModelFileNotFound,
    SwitchingToModel,
};

using TaskMessageHandler = std::function<QString(TaskMessage kind, const QString &task, const QString &detail)>;

class RuntimeController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(int state READ stateInt NOTIFY stateChanged)
    Q_PROPERTY(int busyState READ busyStateInt NOTIFY busyStateChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(int loadProgressPercent READ loadProgressPercent NOTIFY loadProgressChanged)
    Q_PROPERTY(bool configValid READ configValid NOTIFY configValidChanged)
    Q_PROPERTY(bool serverPathValid READ serverPathValid NOTIFY configValidChanged)
    Q_PROPERTY(bool modelPathValid READ modelPathValid NOTIFY configValidChanged)
    Q_PROPERTY(bool lockedOut READ lockedOut NOTIFY lockedOutChanged)
    Q_PROPERTY(bool launchConfigDirty READ launchConfigDirty NOTIFY launchConfigDirtyChanged)
    Q_PROPERTY(bool orphanDetected READ orphanDetected NOTIFY orphanChanged)
    Q_PROPERTY(QString orphanInfo READ orphanInfo NOTIFY orphanChanged)

public:
    explicit RuntimeController(
        RuntimeSettings &settings, LaunchProfileStore &launchProfiles, const TaskRegistry &tasks, const KnownModels &models, InstalledState *state = nullptr, QObject *parent = nullptr);

    enum class AppBusyState {
        Idle,
        StartingRuntime,  // server is starting / loading the model
        StoppingRuntime,
        Downloading,  // model or runtime download in progress
        Installing,   // archive extraction / verification
    };
    Q_ENUM(AppBusyState)

    enum class RuntimeState {
        NotConfigured,  // no valid binary / no model selected
        Stopped,
        Starting,
        Ready,
        Stopping,
        Failed,
    };
    Q_ENUM(RuntimeState)

    RuntimeState state() const { return m_state; }
    AppBusyState busyState() const { return m_busyState; }
    QString statusMessage() const { return m_statusMessage; }
    int loadProgressPercent() const { return m_loadProgressPercent; }
    bool configValid() const { return m_configValid; }
    bool serverPathValid() const { return m_serverPathValid; }
    bool modelPathValid() const { return m_modelPathValid; }
    bool lockedOut() const { return m_lockedOut; }
    bool launchConfigDirty() const { return m_launchConfigDirty; }
    // The launch configuration the running server was started with — the
    // context window and the image's token floor among its parameters. Empty
    // when no managed server runs (an external server's window is the user's).
    const ServerLaunchConfig &startedConfig() const { return m_startedConfig; }
    LlamaServerProcess *server() const { return m_server; }

    bool orphanDetected() const { return m_orphan.isValid(); }
    QString orphanInfo() const;
    Q_INVOKABLE QString terminateOrphan();

    Q_INVOKABLE QVariantMap estimateModelMemory(const QString &modelPath, const QString &role = QString());
    // The launch profile the machine runs with, composed with the model's own
    // rows: the estimate reads the context, the ubatch and the cache types
    // from it.
    LaunchProfileStore &launchProfiles() { return m_launchProfiles; }
    // Whether the task's model is picked at all: managed — the model file
    // exists on disk, external — a model name is set (the rework plan's §7
    // availability). The verdicts ride taskModelsChanged; the actions bind
    // them through the controller's availability flags.
    Q_INVOKABLE bool taskModelAvailable(const QString &task) const;
    // Whether a task uses the local runtime, and which task starts the server
    // when it is started by hand.
    Q_INVOKABLE bool hasManagedTasks() const;
    Q_INVOKABLE QString firstManagedRole() const;
    // The task the self-test probes: a managed one, so the check reaches the
    // local runtime instead of an external endpoint. Empty when no task is
    // managed.
    Q_INVOKABLE QString selfTestRole() const;
    void setSecretProvider(const SecretProvider &provider);
    void setTaskMessageHandler(const TaskMessageHandler &handler);
    void ensureConnectionReady(const std::function<void(const ResolvedConnection &)> &onResolved);
    void ensureConnectionReady(QObject *context, const std::function<void(const ResolvedConnection &)> &onResolved);
    void ensureConnectionReady(const QString &task, const std::function<void(const ResolvedConnection &)> &onResolved);
    void ensureConnectionReady(QObject *context, const QString &task, const std::function<void(const ResolvedConnection &)> &onResolved);
    void cancelPendingStart();
    void setSingleInstanceHeld(bool held);
    void bindSingleInstanceGuard(SingleInstanceGuard *guard);
    Q_INVOKABLE void refreshSingleInstanceLock();
    void scanForOrphanedServer();
    Q_INVOKABLE QString startServer();
    Q_INVOKABLE void stopServer();
    Q_INVOKABLE void restartServer();
    Q_INVOKABLE QString launchCommandPreview();
    void shutdownSync();

    void retranslate();

    static ConnectionMode modeFromSettings(const RuntimeSettings &settings);
    // The mode of one task: managed or external.
    static ConnectionMode modeForRole(const RuntimeSettings &settings, const QString &task);

private:
    struct PendingResolve;

    int stateInt() const { return static_cast<int>(m_state); }
    int busyStateInt() const { return static_cast<int>(m_busyState); }

    RuntimePaths currentPaths() const;
    void setState(RuntimeState next);
    void setBusyState(AppBusyState next);
    void setStatusMessage(const QString &msg);
    void setLoadProgressPercent(int pct);

private slots:
    void recomputeConfigValid();
    void recomputeLaunchConfigDirty();
    void recomputeTaskModels();
    void invalidateResolvedCache();

private:
    QString roleModelPath(const QString &task) const;
    QString roleMmprojPath(const QString &task) const;
    ConnectionMode modeForRole(const QString &task) const;
    bool managedModelPathValid() const;
    bool serverRunsRole(const QString &task) const;
    QString formatTaskMessage(TaskMessage kind, const QString &task, const QString &detail = QString()) const;
    QString roleConfigError(const QString &task, CheckFailure *failure = nullptr) const;
    QString modelBuildError(const QString &task) const;
    void beginRoleSwitch();

    ResolvedConnection resolveExternal(const QString &task) const;
    void resolveExternalReady(QObject *context, const QString &task, const std::function<void(const ResolvedConnection &)> &onResolved);
    ResolvedConnection buildManagedConnection() const;

    void beginManagedResolve();
    void startResolveForRole(const QString &task);
    void completeResolve(ResolvedConnection conn);
    void failResolve(const QString &message, CheckFailure failure = CheckFailure::Unknown);
    void deliverCallbacks(const std::vector<PendingResolve> &callbacks, const ResolvedConnection &conn);
    void onServerStateForResolve();
    void cancelPendingRestart();

    void fetchManagedModels();
    void onModelsReply(QNetworkReply *reply);

    QString startServer(const QString &task);
    void finishStartServer(const QString &task, const QString &program, const ProbeResult &probe);
    QString describeServerFailure() const;
    CheckFailure serverFailureKind() const;
    static QString translateServerLine(const QString &line);
    static CheckFailure classifyServerLine(const QString &line);

signals:
    void stateChanged();
    void busyStateChanged();
    void statusMessageChanged();
    void loadProgressChanged();
    void configValidChanged();
    void launchConfigDirtyChanged();
    void lockedOutChanged();
    void orphanChanged();
    void taskModelsChanged();
    void serverChanged();

private:
    LlamaServerProcess *m_server = nullptr;
    QMetaObject::Connection m_restartConn;
    SingleInstanceGuard *m_instanceGuard = nullptr;
    RuntimeSettings &m_settings;
    LaunchProfileStore &m_launchProfiles;
    const TaskRegistry &m_tasks;
    const KnownModels &m_models;
    InstalledState *m_installedState = nullptr;
    SecretProvider m_secretProvider;
    TaskMessageHandler m_taskMessageHandler;
    QString m_lastRuntimeRootDir;
    QString m_lastRuntimeModelsDir;
    struct PendingResolve {
        QPointer<QObject> context;
        bool guarded = false;
        QString role;
        std::function<void(const ResolvedConnection &)> onResolved;
    };
    std::vector<PendingResolve> m_resolveCallbacks;
    std::vector<PendingResolve> m_deferredResolves;
    QString m_resolveRole;
    // Per-role resolved connections of a Ready server that runs the role;
    // served without the /v1/models round-trip until a state transition or
    // any settings change clears them.
    QHash<QString, ResolvedConnection> m_resolvedCache;
    // The context window of the external server's models, keyed by the server:
    // the app needs it to keep a request inside the window (ADR 193), and the
    // server publishes it in /v1/models.
    QHash<QString, QHash<QString, int>> m_externalContextSizes;
    bool m_switching = false;
    bool m_resolveInProgress = false;
    QNetworkAccessManager *m_modelsNet = nullptr;
    QString m_modelsBaseUrl;
    ServerLaunchConfig m_startedConfig;
    QString m_startedRole;
    bool m_hasStartedConfig = false;
    RuntimeState m_state = RuntimeState::NotConfigured;
    AppBusyState m_busyState = AppBusyState::Idle;
    QString m_statusMessage;
    int m_loadProgressPercent = -1;
    bool m_configValid = false;
    bool m_serverPathValid = false;
    bool m_modelPathValid = false;
    bool m_launchConfigDirty = false;
    bool m_lockedOut = false;
    QHash<QString, bool> m_taskModels;
    ServerOwnerRecord m_orphan;
    QString m_orphanJsonPath;
    quint64 m_startGeneration = 0;
    // What the last refused start was about: the message explains it for the
    // log, the kind for the wizard's check screen.
    CheckFailure m_startFailure = CheckFailure::Unknown;
};

}  // namespace gladllm