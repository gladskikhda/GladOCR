#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#include "FakeRuntimeSettings.h"
#include "gladllm/CheckFailure.h"
#include "gladllm/HostInfo.h"
#include "gladllm/InstalledState.h"
#include "gladllm/KnownModels.h"
#include "gladllm/LaunchProfileStore.h"
#include "gladllm/ModelDescriptor.h"
#include "gladllm/ResolvedConnection.h"
#include "gladllm/RuntimeController.h"
#include "gladllm/RuntimePaths.h"
#include "gladllm/RuntimeState.h"
#include "gladllm/ServerCapabilities.h"
#include "gladllm/TaskRegistry.h"

#include <algorithm>
#include <functional>

using gladllm::CheckFailure;
using gladllm::InstalledState;
using gladllm::KnownModels;
using gladllm::LaunchParameter;
using gladllm::LaunchProfileStore;
using gladllm::LaunchValueKind;
using gladllm::ModelDescriptor;
using gladllm::ModelTaskBinding;
using gladllm::ResolvedConnection;
using gladllm::RuntimeController;
using gladllm::RuntimePaths;
using gladllm::RuntimeState;
using gladllm::SecretKind;
using gladllm::SecretStatus;
using gladllm::SecretValue;
using gladllm::ServerCapabilities;
using gladllm::TaskRegistry;

#ifndef GLADLLM_MOCK_SERVER
#define GLADLLM_MOCK_SERVER "mock_llama_server"
#endif

namespace {

QStringList allTasks()
{
    return {
        QStringLiteral("layout"),
        QStringLiteral("blockRecognition"),
        QStringLiteral("decision"),
        QStringLiteral("fix"),
    };
}

void registerStandardTasks(TaskRegistry &tasks)
{
    tasks.registerTask(QStringLiteral("layout"), QStringLiteral("Layout"));
    tasks.registerTask(QStringLiteral("blockRecognition"), QStringLiteral("Block OCR"), {QStringLiteral("check")});
    tasks.registerTask(QStringLiteral("decision"), QStringLiteral("Decision"));
    tasks.registerTask(QStringLiteral("fix"), QStringLiteral("Fix"));
    tasks.setDefaultTask(QStringLiteral("blockRecognition"));
}

TaskRegistry oneManagedTask(FakeRuntimeSettings &settings, const QString &serverPath)
{
    settings.serverPath_ = serverPath;
    settings.managedTasks_ = {QStringLiteral("translate")};
    TaskRegistry tasks;
    tasks.registerTask(QStringLiteral("translate"), QStringLiteral("Translation"));
    tasks.setDefaultTask(QStringLiteral("translate"));
    return tasks;
}

ModelDescriptor descriptor(const QString &id, const QString &alias, const QString &minBuild = QString())
{
    ModelDescriptor d;
    d.id = id;
    d.title = id;
    d.minBuild = minBuild;
    ModelTaskBinding binding;
    binding.alias = alias;
    d.tasks.insert(QStringLiteral("blockRecognition"), binding);
    return d;
}

ModelDescriptor twoRoleProfile(const QString &id, int blockCtxSize, int layoutCtxSize)
{
    ModelDescriptor profile;
    profile.id = id;
    profile.title = id;
    for (const QString &roleName : {QStringLiteral("blockRecognition"), QStringLiteral("layout")}) {
        ModelTaskBinding role;
        role.alias = QStringLiteral("gladocr-%1-%2").arg(id, roleName);
        LaunchParameter ctx;
        ctx.name = QStringLiteral("ctx-size");
        ctx.kind = LaunchValueKind::Number;
        ctx.value = roleName == QLatin1String("blockRecognition") ? blockCtxSize : layoutCtxSize;
        ctx.order = 1;
        role.launch.append(ctx);
        profile.tasks.insert(roleName, role);
    }
    return profile;
}

class ControllerSettings : public FakeRuntimeSettings
{
public:
    QString sharedBaseUrl_;
    QString sharedModelName_;
    QString sharedApiKey_;
    QHash<QString, QString> apiKeyForTask_;
    QHash<QString, QString> explicitMode_;
    QString globalMode_ = QStringLiteral("external");

    ControllerSettings() { syncManagedTasks(); }

    QString baseUrlForTask(const QString &task) const override
    {
        const QString own = baseUrlForTask_.value(task);
        return own.isEmpty() ? sharedBaseUrl_ : own;
    }

    QString modelNameForTask(const QString &task) const override
    {
        if (modelNameForTask_.contains(task))
            return modelNameForTask_.value(task);
        return task == QLatin1String("blockRecognition") ? sharedModelName_ : QString();
    }

    QString apiKeyFor(const QString &task) const
    {
        const QString own = apiKeyForTask_.value(task);
        return own.isEmpty() ? sharedApiKey_ : own;
    }

    void syncManagedTasks()
    {
        managedTasks_.clear();
        for (const QString &task : allTasks()) {
            const QString mode = explicitMode_.value(task, globalMode_);
            if (mode == QLatin1String("managed"))
                managedTasks_.append(task);
        }
    }

    void setConnectionMode(const QString &mode)
    {
        globalMode_ = mode;
        syncManagedTasks();
        touch();
    }

    void setRuntimeModeForRole(const QString &role, const QString &mode)
    {
        explicitMode_.insert(role, mode);
        syncManagedTasks();
        touch();
    }

    void setBaseUrl(const QString &url)
    {
        sharedBaseUrl_ = url;
        touch();
    }

    void setBaseUrlForRole(const QString &role, const QString &url)
    {
        baseUrlForTask_.insert(role, url);
        touch();
    }

    void setApiKey(const QString &key)
    {
        sharedApiKey_ = key;
        touch();
    }

    void setApiKeyForRole(const QString &role, const QString &key)
    {
        apiKeyForTask_.insert(role, key);
        touch();
    }

    void setModelName(const QString &name)
    {
        sharedModelName_ = name;
        modelNameForTask_.remove(QStringLiteral("blockRecognition"));
        touch();
    }

    void setModelNameForRole(const QString &role, const QString &name)
    {
        modelNameForTask_.insert(role, name);
        touch();
    }

    void setDecisionModelName(const QString &name)
    {
        modelNameForTask_.insert(QStringLiteral("decision"), name);
        touch();
    }

    void setConnectionTimeoutMs(int ms)
    {
        connectionTimeoutMs_ = ms;
        touch();
    }

    void setResponseTimeoutMs(int ms)
    {
        responseTimeoutMs_ = ms;
        touch();
    }

    void setServerPath(const QString &path) override
    {
        serverPath_ = path;
        touch();
    }

    void setRuntimeRootDir(const QString &path)
    {
        runtimeRootDir_ = path;
        touch();
    }

    void setRuntimeModelsDir(const QString &path)
    {
        runtimeModelsDir_ = path;
        touch();
    }

    void setStartOnDemand(bool v)
    {
        startOnDemand_ = v;
        touch();
    }

    void setAutoStart(bool v)
    {
        autoStart_ = v;
        touch();
    }

    void setAutoRestart(bool v)
    {
        autoRestart_ = v;
        touch();
    }

    void setStartupTimeoutMs(int ms)
    {
        startupTimeoutMs_ = ms;
        touch();
    }

    void setLaunchHost(const QString &host)
    {
        launchHost_ = host;
        touch();
    }

    void setAllowNonLoopback(bool v)
    {
        allowNonLoopback_ = v;
        touch();
    }

    void setLaunchModelPathForRole(const QString &role, const QString &path)
    {
        modelPathForTask_.insert(role, path);
        touch();
    }

    void setCheckLaunchModelPath(const QString &path) { setLaunchModelPathForRole(QStringLiteral("blockRecognition"), path); }
    QString checkLaunchModelPath() const { return modelPathForTask_.value(QStringLiteral("blockRecognition")); }
    void setLayoutLaunchModelPath(const QString &path) { setLaunchModelPathForRole(QStringLiteral("layout"), path); }
    void setDecisionLaunchModelPath(const QString &path) { setLaunchModelPathForRole(QStringLiteral("decision"), path); }
    void setFixLaunchModelPath(const QString &path) { setLaunchModelPathForRole(QStringLiteral("fix"), path); }

    void setModelRecipeId(const QString &id)
    {
        modelRecipeId_ = id;
        modelIdForTask_.insert(QStringLiteral("blockRecognition"), id);
        touch();
    }

    void setLayoutRequestProfileId(const QString &id)
    {
        modelIdForTask_.insert(QStringLiteral("layout"), id);
        touch();
    }
};

struct TestLaunchProfiles {
    KnownModels models;
    TaskRegistry tasks;
    LaunchProfileStore store;

    TestLaunchProfiles(ControllerSettings &settings, const QString &presetsPath) : store(settings, models, presetsPath) { registerStandardTasks(tasks); }

    operator LaunchProfileStore &() { return store; }
};

struct TestController : RuntimeController {
    TestController(ControllerSettings &settings, TestLaunchProfiles &lp, InstalledState *state = nullptr) : RuntimeController(settings, lp.store, lp.tasks, lp.models, state)
    {
        setSecretProvider([&settings](SecretKind kind, const QString &task) {
            SecretValue value;
            if (kind == SecretKind::EndpointKey) {
                value.value = settings.apiKeyFor(task);
                value.status = value.value.isEmpty() ? SecretStatus::NotFound : SecretStatus::Ok;
            }
            return value;
        });
    }
};

QString writeTestLaunchCatalog(const QTemporaryDir &dir, const QByteArray &parametersJson = QByteArrayLiteral("[]"))
{
    const QString path = QDir(dir.path()).filePath(QStringLiteral("launch-presets.json"));
    QSaveFile f(path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QByteArrayLiteral("{ \"schemaVersion\": 1, \"profiles\": ["
                                  "{ \"id\": \"test\", \"parameters\": ") +
                parametersJson + QByteArrayLiteral(" }] }"));
        f.commit();
    }
    return path;
}

QString writeTestLaunchCatalogWithParameter(const QTemporaryDir &dir)
{
    const QString path = QDir(dir.path()).filePath(QStringLiteral("launch-presets.json"));
    QSaveFile f(path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QByteArrayLiteral("{ \"schemaVersion\": 1, \"profiles\": ["
                                  "{ \"id\": \"test\", \"parameters\": ["
                                  "{ \"order\": 1, \"name\": \"ctx-size\", \"value\": 8192 }"
                                  "] }] }"));
        f.commit();
    }
    return path;
}

}  // namespace

class TestRuntimeController : public QObject
{
    Q_OBJECT

private:
    static bool waitFor(const std::function<bool()> &ready, int timeoutMs = 5000)
    {
        QElapsedTimer timer;
        timer.start();
        while (!ready() && timer.elapsed() < timeoutMs)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        return ready();
    }

private slots:
    void initTestCase()
    {
        gladllm::setApplicationName(QStringLiteral("GladOCR"));
        gladllm::setManagedAlias(QStringLiteral("gladocr-local"));
    }

    void anUnregisteredTaskIsRefused()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = dir.filePath(QStringLiteral("models"));
        const TaskRegistry tasks = oneManagedTask(settings, QString::fromUtf8(GLADLLM_MOCK_SERVER));

        KnownModels models;
        LaunchProfileStore launchProfiles(settings, models);
        RuntimeController controller(settings, launchProfiles, tasks, models);

        bool called = false;
        ResolvedConnection resolved;
        controller.ensureConnectionReady(QStringLiteral("nobodyRegisteredMe"), [&](const ResolvedConnection &conn) {
            called = true;
            resolved = conn;
        });

        QTRY_VERIFY(called);
        QVERIFY(!resolved.error.isEmpty());
        QVERIFY(resolved.baseUrl.isEmpty());
        QCOMPARE(controller.server(), nullptr);
    }

    void aRefusedKeyStopsTheRequest()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = dir.filePath(QStringLiteral("models"));
        settings.baseUrlForTask_.insert(QStringLiteral("translate"), QStringLiteral("http://127.0.0.1:9"));
        settings.modelNameForTask_.insert(QStringLiteral("translate"), QStringLiteral("demo-model"));

        TaskRegistry tasks;
        tasks.registerTask(QStringLiteral("translate"), QStringLiteral("Translation"));
        tasks.setDefaultTask(QStringLiteral("translate"));

        KnownModels models;
        LaunchProfileStore launchProfiles(settings, models);
        RuntimeController controller(settings, launchProfiles, tasks, models);
        controller.setSecretProvider([](SecretKind, const QString &) {
            SecretValue value;
            value.status = SecretStatus::Refused;
            value.error = QStringLiteral("the item belongs to another build");
            return value;
        });

        bool called = false;
        ResolvedConnection resolved;
        controller.ensureConnectionReady(QStringLiteral("translate"), [&](const ResolvedConnection &conn) {
            called = true;
            resolved = conn;
        });

        QTRY_VERIFY(called);
        QVERIFY(resolved.error.contains(QStringLiteral("the item belongs to another build")));
        QCOMPARE(resolved.failure, CheckFailure::RequestRejected);
    }

    void aSettingsChangeInvalidatesTheResolvedConnection()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        QProcess server;
        server.setProcessChannelMode(QProcess::MergedChannels);
        server.start(QLatin1String(GLADLLM_MOCK_SERVER), {QStringLiteral("--port"), QStringLiteral("0")});
        QVERIFY(server.waitForStarted(10000));

        int port = 0;
        QString output;
        const QRegularExpression portPattern(QStringLiteral("127\\.0\\.0\\.1:(\\d+)"));
        for (int waited = 0; waited < 100 && port == 0; ++waited) {
            if (!server.waitForReadyRead(100))
                continue;
            output += QString::fromUtf8(server.readAllStandardOutput());
            const QRegularExpressionMatch match = portPattern.match(output);
            if (match.hasMatch())
                port = match.captured(1).toInt();
        }
        QVERIFY2(port > 0, "the mock server did not report its port");

        FakeRuntimeSettings fake;
        fake.runtimeRootDir_ = dir.path();
        fake.runtimeModelsDir_ = dir.filePath(QStringLiteral("models"));
        const QString liveUrl = QStringLiteral("http://127.0.0.1:%1").arg(port);
        fake.baseUrlForTask_.insert(QStringLiteral("translate"), liveUrl);
        fake.modelNameForTask_.insert(QStringLiteral("translate"), QStringLiteral("gladocr-local"));

        TaskRegistry tasks;
        tasks.registerTask(QStringLiteral("translate"), QStringLiteral("Translation"));
        tasks.setDefaultTask(QStringLiteral("translate"));

        KnownModels models;
        LaunchProfileStore launchProfiles(fake, models, writeTestLaunchCatalog(dir));
        RuntimeController controller(fake, launchProfiles, tasks, models);

        ResolvedConnection first;
        bool firstCalled = false;
        controller.ensureConnectionReady(QStringLiteral("translate"), [&](const ResolvedConnection &conn) {
            first = conn;
            firstCalled = true;
        });
        QVERIFY(waitFor([&] { return firstCalled; }, 15000));
        QVERIFY2(first.error.isEmpty(), qPrintable(first.error));
        QCOMPARE(first.baseUrl, liveUrl);
        QCOMPARE(first.contextSize, 16384);

        fake.baseUrlForTask_[QStringLiteral("translate")] = QStringLiteral("http://127.0.0.1:59999");
        fake.touch();

        ResolvedConnection second;
        bool secondCalled = false;
        controller.ensureConnectionReady(QStringLiteral("translate"), [&](const ResolvedConnection &conn) {
            second = conn;
            secondCalled = true;
        });
        QVERIFY(!secondCalled);
        QVERIFY(waitFor([&] { return secondCalled; }, 15000));
        QCOMPARE(second.baseUrl, QStringLiteral("http://127.0.0.1:59999"));
        QCOMPARE(second.contextSize, 0);

        server.kill();
        server.waitForFinished(5000);
    }

    void externalResolvesWithItsOwnEndpointKeyAndAlias()
    {
        QTemporaryDir dir;
        ControllerSettings settings;
        TestLaunchProfiles launchProfiles(settings, writeTestLaunchCatalog(dir));
        settings.setConnectionMode(QStringLiteral("external"));
        settings.setBaseUrl(QStringLiteral("http://custom.example:9000"));
        settings.setApiKey(QStringLiteral("k"));
        settings.setModelName(QStringLiteral("my-model"));
        settings.setConnectionTimeoutMs(5000);
        settings.setResponseTimeoutMs(15000);

        TestController runtime(settings, launchProfiles);
        ResolvedConnection conn;
        bool called = false;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) {
            conn = c;
            called = true;
        });
        QVERIFY(waitFor([&] { return called; }));  // the key is read in a worker
        QCOMPARE(conn.baseUrl, QStringLiteral("http://custom.example:9000"));
        QCOMPARE(conn.apiKey, QStringLiteral("k"));
        QCOMPARE(conn.modelId, QStringLiteral("my-model"));
        QCOMPARE(conn.connectionTimeoutMs, 5000);
        QCOMPARE(conn.responseTimeoutMs, 15000);
        QVERIFY(conn.error.isEmpty());

        // The next call is answered from the cache, without a worker.
        ResolvedConnection again;
        bool calledAgain = false;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) {
            again = c;
            calledAgain = true;
        });
        QVERIFY(calledAgain);
        QCOMPARE(again.apiKey, QStringLiteral("k"));
    }

    // The external server publishes the window of its models (ADR 231): the
    // app reads it, so the answer's budget can be clipped to the window
    // instead of asking for more than the server can hold.
    void externalResolveReadsTheServerContextWindow()
    {
        QTemporaryDir dir;
        ControllerSettings settings;
        TestLaunchProfiles launchProfiles(settings, writeTestLaunchCatalog(dir));
        settings.setConnectionMode(QStringLiteral("external"));
        settings.setModelName(QStringLiteral("gladocr-local"));

        QProcess server;
        server.setProcessChannelMode(QProcess::MergedChannels);
        server.start(QLatin1String(GLADLLM_MOCK_SERVER), {QStringLiteral("--port"), QStringLiteral("0")});
        QVERIFY(server.waitForStarted(10000));

        // The mock prints the port it bound to.
        int port = 0;
        QString output;
        const QRegularExpression portPattern(QStringLiteral("127\\.0\\.0\\.1:(\\d+)"));
        for (int waited = 0; waited < 100 && port == 0; ++waited) {
            // The process reads its pipe in the event loop, so the wait has to
            // pump it: a blocking sleep would leave the line in the pipe.
            if (!server.waitForReadyRead(100))
                continue;
            output += QString::fromUtf8(server.readAllStandardOutput());
            const QRegularExpressionMatch match = portPattern.match(output);
            if (match.hasMatch())
                port = match.captured(1).toInt();
        }
        QVERIFY2(port > 0, "the mock server did not report its port");
        settings.setBaseUrl(QStringLiteral("http://127.0.0.1:%1").arg(port));

        TestController runtime(settings, launchProfiles);
        ResolvedConnection conn;
        bool called = false;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) {
            conn = c;
            called = true;
        });
        QVERIFY(waitFor([&] { return called; }, 15000));
        QCOMPARE(conn.modelId, QStringLiteral("gladocr-local"));
        QCOMPARE(conn.contextSize, 16384);

        server.kill();
        server.waitForFinished(5000);
    }

    // Every task has its own connection: the endpoint, the key and the alias
    // are the task's, the rest falls back to the shared ones (ADR 226).
    void everyRoleHasItsOwnConnection()
    {
        QTemporaryDir dir;
        ControllerSettings settings;
        TestLaunchProfiles launchProfiles(settings, writeTestLaunchCatalog(dir));
        settings.setConnectionMode(QStringLiteral("external"));
        settings.setBaseUrl(QStringLiteral("http://shared:8080"));
        settings.setApiKey(QStringLiteral("shared-key"));
        settings.setBaseUrlForRole(QStringLiteral("decision"), QStringLiteral("http://decision:9000"));
        settings.setApiKeyForRole(QStringLiteral("decision"), QStringLiteral("decision-key"));
        settings.setModelNameForRole(QStringLiteral("decision"), QStringLiteral("decision-model"));

        TestController runtime(settings, launchProfiles);
        ResolvedConnection block, decision;
        bool blockCalled = false, decisionCalled = false;
        runtime.ensureConnectionReady(QStringLiteral("blockRecognition"), [&](const ResolvedConnection &c) {
            block = c;
            blockCalled = true;
        });
        runtime.ensureConnectionReady(QStringLiteral("decision"), [&](const ResolvedConnection &c) {
            decision = c;
            decisionCalled = true;
        });
        QVERIFY(waitFor([&] { return blockCalled && decisionCalled; }));

        QCOMPARE(block.baseUrl, QStringLiteral("http://shared:8080"));
        QCOMPARE(block.apiKey, QStringLiteral("shared-key"));
        QCOMPARE(decision.baseUrl, QStringLiteral("http://decision:9000"));
        QCOMPARE(decision.apiKey, QStringLiteral("decision-key"));
        QCOMPARE(decision.modelId, QStringLiteral("decision-model"));
    }

    void externalCheckRoleUsesTheSharedModelName()
    {
        QTemporaryDir dir;
        ControllerSettings settings;
        TestLaunchProfiles launchProfiles(settings, writeTestLaunchCatalog(dir));
        settings.setConnectionMode(QStringLiteral("external"));
        settings.setBaseUrl(QStringLiteral("http://custom.example:9000"));
        settings.setModelName(QStringLiteral("ocr-model"));
        settings.setDecisionModelName(QStringLiteral("decision-model"));

        TestController runtime(settings, launchProfiles);
        ResolvedConnection check, decision;
        bool checkCalled = false, decisionCalled = false;
        runtime.ensureConnectionReady(QStringLiteral("blockRecognition"), [&](const ResolvedConnection &c) {
            check = c;
            checkCalled = true;
        });
        runtime.ensureConnectionReady(QStringLiteral("decision"), [&](const ResolvedConnection &c) {
            decision = c;
            decisionCalled = true;
        });
        QVERIFY(waitFor([&] { return checkCalled && decisionCalled; }));
        QCOMPARE(check.modelId, QStringLiteral("ocr-model"));
        QCOMPARE(decision.modelId, QStringLiteral("decision-model"));
        QCOMPARE(decision.baseUrl, check.baseUrl);
        QCOMPARE(decision.apiKey, check.apiKey);
        QCOMPARE(decision.connectionTimeoutMs, check.connectionTimeoutMs);
        QCOMPARE(decision.responseTimeoutMs, check.responseTimeoutMs);

        // An empty model name is sent as-is: single-model servers (e.g.
        // llama-server) ignore the model field entirely, and a multi-model
        // OpenAI-compatible server returns its own "model not found" error,
        // which is surfaced verbatim (§7.5).
        settings.setModelName(QString());
        ResolvedConnection empty;
        bool emptyCalled = false;
        runtime.ensureConnectionReady(QStringLiteral("blockRecognition"), [&](const ResolvedConnection &c) {
            empty = c;
            emptyCalled = true;
        });
        QVERIFY(waitFor([&] { return emptyCalled; }));
        QVERIFY(empty.modelId.isEmpty());
    }

    // The §7 availability: managed — the task's model file exists on disk,
    // external — the task's model name is set. A change announces itself.
    void taskModelAvailabilityFollowsTheTaskSettings()
    {
        QTemporaryDir dir;
        ControllerSettings settings;
        TestLaunchProfiles launchProfiles(settings, writeTestLaunchCatalog(dir));
        settings.setConnectionMode(QStringLiteral("external"));
        settings.setModelName(QStringLiteral("page-model"));

        TestController runtime(settings, launchProfiles);
        QSignalSpy changedSpy(&runtime, &RuntimeController::taskModelsChanged);
        QVERIFY(runtime.taskModelAvailable(QStringLiteral("blockRecognition")));
        QVERIFY(!runtime.taskModelAvailable(QStringLiteral("decision")));

        settings.setDecisionModelName(QStringLiteral("decision-model"));
        QVERIFY(runtime.taskModelAvailable(QStringLiteral("decision")));
        QVERIFY(!changedSpy.isEmpty());

        settings.setConnectionMode(QStringLiteral("managed"));
        QVERIFY(!runtime.taskModelAvailable(QStringLiteral("blockRecognition")));
        QVERIFY(!runtime.taskModelAvailable(QStringLiteral("decision")));
        const QString model = dir.filePath(QStringLiteral("page-Q4_K_M.gguf"));
        QFile modelFile(model);
        QVERIFY(modelFile.open(QIODevice::WriteOnly));
        modelFile.write("gguf");
        modelFile.close();
        settings.setLaunchModelPathForRole(QStringLiteral("blockRecognition"), model);
        QVERIFY(runtime.taskModelAvailable(QStringLiteral("blockRecognition")));
        QVERIFY(!runtime.taskModelAvailable(QStringLiteral("decision")));
    }

    // The decision model has its own weights, so a resolve for the decision
    // role stops the server the OCR role started and restarts it with the
    // decision model (ADR 74, per-role config).
    void managedDecisionRoleSwitchesServer()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile ocrModel(dir.filePath(QStringLiteral("ocr-Q4_K_M.gguf")));
        QVERIFY(ocrModel.open(QIODevice::WriteOnly));
        ocrModel.write("ocr");
        ocrModel.close();
        QFile decisionModel(dir.filePath(QStringLiteral("decision-Q8_0.gguf")));
        QVERIFY(decisionModel.open(QIODevice::WriteOnly));
        decisionModel.write("decision");
        decisionModel.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("ocr-Q4_K_M.gguf")));
        store.setDecisionLaunchModelPath(dir.filePath(QStringLiteral("decision-Q8_0.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);

        int first = 0;
        runtime.ensureConnectionReady([&](const ResolvedConnection &) { ++first; });
        QTRY_VERIFY_WITH_TIMEOUT(first == 1, 15000);
        QCOMPARE(runtime.state(), RuntimeState::Ready);

        QList<int> states;
        connect(&runtime, &RuntimeController::stateChanged, &runtime, [&]() { states.append(int(runtime.state())); });

        int done = 0;
        ResolvedConnection resolved;
        runtime.ensureConnectionReady(QStringLiteral("decision"), [&](const ResolvedConnection &c) {
            resolved = c;
            ++done;
        });
        QTRY_VERIFY_WITH_TIMEOUT(done == 1, 15000);
        QVERIFY2(resolved.error.isEmpty(), qPrintable(resolved.error));
        QVERIFY(!resolved.baseUrl.isEmpty());
        QCOMPARE(runtime.state(), RuntimeState::Ready);
        QVERIFY2(states.contains(int(RuntimeState::Stopped)), "expected the server to be stopped for the role switch");

        states.clear();
        int done2 = 0;
        ResolvedConnection resolved2;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) {
            resolved2 = c;
            ++done2;
        });
        QTRY_VERIFY_WITH_TIMEOUT(done2 == 1, 15000);
        QVERIFY2(resolved2.error.isEmpty(), qPrintable(resolved2.error));
        QCOMPARE(runtime.state(), RuntimeState::Ready);
        QVERIFY2(states.contains(int(RuntimeState::Stopped)), "expected a restart switching back to the OCR model");

        runtime.stopServer();
    }

    // Model per task (ADR 74): when the live managed server carries another
    // role's model, the resolve stops it and restarts it with the requested
    // role's configuration.
    void managedFixRoleSwitchesServer()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile ocrModel(dir.filePath(QStringLiteral("ocr-Q4_K_M.gguf")));
        QVERIFY(ocrModel.open(QIODevice::WriteOnly));
        ocrModel.write("ocr");
        ocrModel.close();
        QFile fixModel(dir.filePath(QStringLiteral("fix-Q4_K_M.gguf")));
        QVERIFY(fixModel.open(QIODevice::WriteOnly));
        fixModel.write("fix");
        fixModel.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("ocr-Q4_K_M.gguf")));
        store.setFixLaunchModelPath(dir.filePath(QStringLiteral("fix-Q4_K_M.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);

        int first = 0;
        runtime.ensureConnectionReady([&](const ResolvedConnection &) { ++first; });
        QTRY_VERIFY_WITH_TIMEOUT(first == 1, 15000);
        QCOMPARE(runtime.state(), RuntimeState::Ready);

        QList<int> states;
        connect(&runtime, &RuntimeController::stateChanged, &runtime, [&]() { states.append(int(runtime.state())); });

        int done = 0;
        ResolvedConnection resolved;
        runtime.ensureConnectionReady(QStringLiteral("fix"), [&](const ResolvedConnection &c) {
            resolved = c;
            ++done;
        });
        QTRY_VERIFY_WITH_TIMEOUT(done == 1, 15000);
        QVERIFY2(resolved.error.isEmpty(), qPrintable(resolved.error));
        QVERIFY(!resolved.baseUrl.isEmpty());
        QCOMPARE(runtime.state(), RuntimeState::Ready);
        QVERIFY2(states.contains(int(RuntimeState::Stopped)), "expected the server to be stopped for the role switch");

        states.clear();
        int done2 = 0;
        ResolvedConnection resolved2;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) {
            resolved2 = c;
            ++done2;
        });
        QTRY_VERIFY_WITH_TIMEOUT(done2 == 1, 15000);
        QVERIFY2(resolved2.error.isEmpty(), qPrintable(resolved2.error));
        QCOMPARE(runtime.state(), RuntimeState::Ready);
        QVERIFY2(states.contains(int(RuntimeState::Stopped)), "expected a restart switching back to the OCR model");

        runtime.stopServer();
    }

    // The other half of the switch rule: one model for both roles does not mean
    // two loads. The same weights are already in memory and the request
    // parameters travel in the body, so a markup request on a running OCR server
    // of the same model has to be answered by that server — not by a reload the
    // user would watch as a multi-second stall between recognising and marking up.
    void sameModelForBothRolesKeepsTheRunningServer()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile model(dir.filePath(QStringLiteral("shared-Q4_K_M.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("shared");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("shared-Q4_K_M.gguf")));
        store.setLayoutLaunchModelPath(dir.filePath(QStringLiteral("shared-Q4_K_M.gguf")));
        store.setModelRecipeId(QStringLiteral("shared"));
        store.setLayoutRequestProfileId(QStringLiteral("shared"));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        // Same launch layer in both roles — the shape a model used for both
        // tasks is expected to ship (mineru).
        launchProfiles.models.set({twoRoleProfile(QStringLiteral("shared"), 16384, 16384)});
        TestController runtime(store, launchProfiles);

        int first = 0;
        runtime.ensureConnectionReady([&](const ResolvedConnection &) { ++first; });
        QTRY_VERIFY_WITH_TIMEOUT(first == 1, 15000);
        QCOMPARE(runtime.state(), RuntimeState::Ready);

        QList<int> states;
        connect(&runtime, &RuntimeController::stateChanged, &runtime, [&]() { states.append(int(runtime.state())); });

        int done = 0;
        ResolvedConnection resolved;
        runtime.ensureConnectionReady(QStringLiteral("layout"), [&](const ResolvedConnection &c) {
            resolved = c;
            ++done;
        });
        QTRY_VERIFY_WITH_TIMEOUT(done == 1, 15000);
        QVERIFY2(resolved.error.isEmpty(), qPrintable(resolved.error));
        QVERIFY(!resolved.baseUrl.isEmpty());
        QCOMPARE(runtime.state(), RuntimeState::Ready);
        QVERIFY2(!states.contains(int(RuntimeState::Stopped)), "the running server was stopped to serve a markup request on the same model");
        QVERIFY2(!states.contains(int(RuntimeState::Starting)), "the model was loaded again for the layout role");

        runtime.stopServer();
    }

    // …and the other side of the coin: the same weights with a different launch
    // layer per role. Those flags are startup flags, so the server has to be
    // restarted — the alternative is silently serving the check role with the
    // OCR role's context window and KV type.
    void sameWeightsWithDifferentLaunchFlagsRestartTheServer()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile model(dir.filePath(QStringLiteral("shared-Q4_K_M.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("shared");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("shared-Q4_K_M.gguf")));
        store.setLayoutLaunchModelPath(dir.filePath(QStringLiteral("shared-Q4_K_M.gguf")));
        store.setModelRecipeId(QStringLiteral("shared"));
        store.setLayoutRequestProfileId(QStringLiteral("shared"));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        // One model, two roles, two different context windows.
        launchProfiles.models.set({twoRoleProfile(QStringLiteral("shared"), 32768, 16384)});
        TestController runtime(store, launchProfiles);

        int first = 0;
        runtime.ensureConnectionReady([&](const ResolvedConnection &) { ++first; });
        QTRY_VERIFY_WITH_TIMEOUT(first == 1, 15000);
        QCOMPARE(runtime.state(), RuntimeState::Ready);

        QList<int> states;
        connect(&runtime, &RuntimeController::stateChanged, &runtime, [&]() { states.append(int(runtime.state())); });

        int done = 0;
        ResolvedConnection resolved;
        runtime.ensureConnectionReady(QStringLiteral("layout"), [&](const ResolvedConnection &c) {
            resolved = c;
            ++done;
        });
        QTRY_VERIFY_WITH_TIMEOUT(done == 1, 15000);
        QVERIFY2(resolved.error.isEmpty(), qPrintable(resolved.error));
        QCOMPARE(runtime.state(), RuntimeState::Ready);
        QVERIFY2(states.contains(int(RuntimeState::Stopped)), "the layout role kept the OCR role's launch flags instead of restarting the server");

        runtime.stopServer();
    }

    // The model layer is part of the launch configuration, so switching the OCR
    // model changes what the server should be started with even though the
    // Launch tab (the platform layer alone) looks untouched: the running server
    // must be flagged for a restart, and switching back must clear it.
    void switchingTheOcrModelRaisesTheRestartBanner()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile model(dir.filePath(QStringLiteral("a-Q4_K_M.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("a");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("a-Q4_K_M.gguf")));
        store.setModelRecipeId(QStringLiteral("a"));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        // Model "a" carries a row of its own (the Unlimited-OCR shape); model
        // "b" does not (the LFM2.5-VL shape). The launch path deliberately
        // stays on the same file: the model layer is what varies here.
        ModelDescriptor a;
        a.id = QStringLiteral("a");
        a.title = QStringLiteral("A");
        ModelTaskBinding aRole;
        aRole.alias = QStringLiteral("gladocr-a");
        LaunchParameter ctx;
        ctx.name = QStringLiteral("ctx-size");
        ctx.kind = LaunchValueKind::Number;
        ctx.value = 16384;
        ctx.order = 1;
        aRole.launch.append(ctx);
        LaunchParameter vision;
        vision.name = QStringLiteral("image-min-tokens");
        vision.kind = LaunchValueKind::Number;
        vision.value = 456;
        vision.order = 2;
        aRole.launch.append(vision);
        a.tasks.insert(QStringLiteral("blockRecognition"), aRole);

        ModelDescriptor b;
        b.id = QStringLiteral("b");
        b.title = QStringLiteral("B");
        ModelTaskBinding bRole;
        bRole.alias = QStringLiteral("gladocr-b");
        bRole.launch.append(ctx);
        b.tasks.insert(QStringLiteral("blockRecognition"), bRole);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        launchProfiles.models.set({a, b});
        QVERIFY(launchProfiles.store.activeProfile(QStringLiteral("a"), QStringLiteral("blockRecognition")).find(QStringLiteral("image-min-tokens")) != nullptr);
        QVERIFY(launchProfiles.store.activeProfile(QStringLiteral("b"), QStringLiteral("blockRecognition")).find(QStringLiteral("image-min-tokens")) == nullptr);

        TestController runtime(store, launchProfiles);
        int finished = 0;
        runtime.ensureConnectionReady([&](const ResolvedConnection &) { ++finished; });
        QTRY_VERIFY_WITH_TIMEOUT(finished == 1, 15000);
        QCOMPARE(runtime.state(), RuntimeState::Ready);
        QVERIFY(!runtime.launchConfigDirty());

        // Switching to a model whose launch layer differs flags the running
        // server for a restart — the Launch tab did not change, but what the
        // server should be started with did.
        store.setModelRecipeId(QStringLiteral("b"));
        QVERIFY(runtime.launchConfigDirty());

        // …and switching back resolves it without a restart.
        store.setModelRecipeId(QStringLiteral("a"));
        QVERIFY(!runtime.launchConfigDirty());

        runtime.stopServer();
    }

    // The banner's Restart brings the server back for the role it was serving:
    // a restart that always rebuilt the block-recognition config moved a
    // server started for another task onto the OCR model (the rework plan's
    // stage 8 takes the old todo bug into the per-task world).
    void restartBringsBackTheStartedRole()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile checkModel(dir.filePath(QStringLiteral("check-Q4_K_M.gguf")));
        QVERIFY(checkModel.open(QIODevice::WriteOnly));
        checkModel.write("check");
        checkModel.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        // The decision task has no model at all: a Decision restart would be
        // refused outright, which is how the test tells the roles apart.
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("check-Q4_K_M.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);

        int started = 0;
        runtime.ensureConnectionReady(QStringLiteral("blockRecognition"), [&](const ResolvedConnection &) { ++started; });
        QTRY_VERIFY_WITH_TIMEOUT(started == 1, 15000);
        QCOMPARE(runtime.state(), RuntimeState::Ready);

        runtime.restartServer();
        QTRY_VERIFY_WITH_TIMEOUT(runtime.state() == RuntimeState::Ready, 15000);
        runtime.stopServer();
    }

    // Regression: a Check request that arrives while an Ocr resolve is still in
    // flight must not be answered with the in-flight (OCR) connection — the
    // single managed server serves one role at a time, so the check request has
    // to get its own dispatch, including the role switch.
    void crossRoleRequestDuringResolveIsNotAnsweredWithTheWrongRole()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile ocrModel(dir.filePath(QStringLiteral("ocr-Q4_K_M.gguf")));
        QVERIFY(ocrModel.open(QIODevice::WriteOnly));
        ocrModel.write("ocr");
        ocrModel.close();
        QFile decisionModel(dir.filePath(QStringLiteral("decision-Q8_0.gguf")));
        QVERIFY(decisionModel.open(QIODevice::WriteOnly));
        decisionModel.write("decision");
        decisionModel.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("ocr-Q4_K_M.gguf")));
        store.setDecisionLaunchModelPath(dir.filePath(QStringLiteral("decision-Q8_0.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);

        QStringList events;
        connect(&runtime, &RuntimeController::stateChanged, &runtime, [&]() {
            if (runtime.state() == RuntimeState::Stopped)
                events.append(QStringLiteral("stopped"));
        });

        ResolvedConnection ocrConn;
        ResolvedConnection decisionConn;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) {
            ocrConn = c;
            events.append(QStringLiteral("ocr"));
        });
        // Issued while the first resolve is still in flight.
        runtime.ensureConnectionReady(QStringLiteral("decision"), [&](const ResolvedConnection &c) {
            decisionConn = c;
            events.append(QStringLiteral("decision"));
        });

        QTRY_VERIFY_WITH_TIMEOUT(events.contains(QStringLiteral("decision")), 20000);
        QCOMPARE(runtime.state(), RuntimeState::Ready);
        QVERIFY2(ocrConn.error.isEmpty(), qPrintable(ocrConn.error));
        QVERIFY2(decisionConn.error.isEmpty(), qPrintable(decisionConn.error));
        QVERIFY(!ocrConn.baseUrl.isEmpty());
        QVERIFY(!decisionConn.baseUrl.isEmpty());

        // The OCR request is answered first, and only then does the server switch
        // for the decision role.
        QCOMPARE(events.indexOf(QStringLiteral("ocr")), 0);
        QVERIFY2(events.indexOf(QStringLiteral("stopped")) > events.indexOf(QStringLiteral("ocr")), qPrintable(events.join(QLatin1Char(','))));
        QVERIFY2(events.indexOf(QStringLiteral("decision")) > events.indexOf(QStringLiteral("stopped")), qPrintable(events.join(QLatin1Char(','))));

        runtime.stopServer();
    }

    // A check resolve without a selected (or existing) check model fails with
    // an actionable message naming the check model, and the server is left
    // untouched.
    void managedCheckRoleRefusedWithoutModel()
    {
        QTemporaryDir dir;

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);

        ResolvedConnection resolved;
        runtime.ensureConnectionReady(QStringLiteral("blockRecognition"), [&](const ResolvedConnection &c) { resolved = c; });
        QVERIFY2(resolved.error.contains(QStringLiteral("Block OCR model"), Qt::CaseInsensitive), qPrintable(resolved.error));
        QVERIFY(resolved.baseUrl.isEmpty());
        QVERIFY(runtime.state() != RuntimeState::Starting);
        QVERIFY(runtime.state() != RuntimeState::Ready);

        // A stale check-model path is named in the error.
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("gone.gguf")));
        ResolvedConnection resolved2;
        runtime.ensureConnectionReady(QStringLiteral("blockRecognition"), [&](const ResolvedConnection &c) { resolved2 = c; });
        QVERIFY2(resolved2.error.contains(QStringLiteral("gone.gguf")), qPrintable(resolved2.error));

        // The decision role refuses the same way, naming its own window.
        ResolvedConnection resolved3;
        runtime.ensureConnectionReady(QStringLiteral("decision"), [&](const ResolvedConnection &c) { resolved3 = c; });
        QVERIFY2(resolved3.error.contains(QStringLiteral("Decision model"), Qt::CaseInsensitive), qPrintable(resolved3.error));

        // The layout role refuses the same way, naming its own window.
        ResolvedConnection resolved4;
        runtime.ensureConnectionReady(QStringLiteral("layout"), [&](const ResolvedConnection &c) { resolved4 = c; });
        QVERIFY2(resolved4.error.contains(QStringLiteral("Layout model"), Qt::CaseInsensitive), qPrintable(resolved4.error));
        QVERIFY(resolved4.baseUrl.isEmpty());
    }

    // The layout role owns its model selection: pointing it at weights other
    // than the running server's reloads them, exactly like the check role.
    void managedLayoutRoleSwitchesServer()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile ocrModel(dir.filePath(QStringLiteral("ocr-Q4_K_M.gguf")));
        QVERIFY(ocrModel.open(QIODevice::WriteOnly));
        ocrModel.write("ocr");
        ocrModel.close();
        QFile layoutModel(dir.filePath(QStringLiteral("layout-Q4_K_M.gguf")));
        QVERIFY(layoutModel.open(QIODevice::WriteOnly));
        layoutModel.write("layout");
        layoutModel.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("ocr-Q4_K_M.gguf")));
        store.setLayoutLaunchModelPath(dir.filePath(QStringLiteral("layout-Q4_K_M.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);

        int first = 0;
        runtime.ensureConnectionReady([&](const ResolvedConnection &) { ++first; });
        QTRY_VERIFY_WITH_TIMEOUT(first == 1, 15000);
        QCOMPARE(runtime.state(), RuntimeState::Ready);

        QList<int> states;
        connect(&runtime, &RuntimeController::stateChanged, &runtime, [&]() { states.append(int(runtime.state())); });

        int done = 0;
        ResolvedConnection resolved;
        runtime.ensureConnectionReady(QStringLiteral("layout"), [&](const ResolvedConnection &c) {
            resolved = c;
            ++done;
        });
        QTRY_VERIFY_WITH_TIMEOUT(done == 1, 15000);
        QVERIFY2(resolved.error.isEmpty(), qPrintable(resolved.error));
        QVERIFY(!resolved.baseUrl.isEmpty());
        QCOMPARE(runtime.state(), RuntimeState::Ready);
        QVERIFY2(states.contains(int(RuntimeState::Stopped)), "expected the server to be stopped for the layout role switch");

        runtime.stopServer();
    }

    // The probe spawns the binary and waits for it — up to two minutes on a
    // cold cache. It must not run on the GUI thread: a timer has to keep firing
    // while the resolve is in flight, or the window is frozen (ADR 105).
    // The llama-server owner record is finally read back: a server left running
    // by a previous GladOCR run must be detected (ADR 107) and terminable, while
    // a dead pid or a recycled one must be left alone.
    void orphanedServerIsDetectedAndCanBeTerminated()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("m.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        const RuntimePaths paths(store.runtimeRootDir(), store.runtimeModelsDir());
        paths.ensureDirectories();
        const QString ownerPath = QDir(paths.runtimeDir()).filePath(QStringLiteral("owner.json"));
        QVERIFY(!QFileInfo(ownerPath).absolutePath().isEmpty());

        const auto writeRecord = [&ownerPath](qint64 pid, qint64 parentPid, int port, const QString &program) {
            QJsonObject object;
            object.insert(QStringLiteral("pid"), double(pid));
            object.insert(QStringLiteral("parentPid"), double(parentPid));
            object.insert(QStringLiteral("port"), port);
            object.insert(QStringLiteral("program"), program);
            QFile file(ownerPath);
            if (!file.open(QIODevice::WriteOnly))
                return false;
            file.write(QJsonDocument(object).toJson(QJsonDocument::Compact));
            file.close();
            return true;
        };
        const QString mock = QFileInfo(QString::fromUtf8(GLADLLM_MOCK_SERVER)).absoluteFilePath();

        // No record at all: nothing to report.
        TestController runtime(store, launchProfiles);
        QVERIFY(!runtime.orphanDetected());
        QVERIFY(runtime.orphanInfo().isEmpty());

        // A record for a dead pid, and one naming ourselves: neither is an
        // orphan. Each check is a fresh controller, i.e. the next app start.
        QVERIFY(writeRecord(999999, 999998, 18080, mock));
        TestController deadRecord(store, launchProfiles);
        QVERIFY2(!deadRecord.orphanDetected(), "a dead pid is not an orphan");

        QVERIFY(writeRecord(QCoreApplication::applicationPid(), 1, 18081, mock));
        TestController ownRecord(store, launchProfiles);
        QVERIFY2(!ownRecord.orphanDetected(), "our own server is not an orphan");

        // A live foreign process whose image matches the record: an orphan.
        QProcess server;
        server.start(mock, {QStringLiteral("--port"), QStringLiteral("0"), QStringLiteral("--never-healthy")});
        QVERIFY(server.waitForStarted(10000));
        QVERIFY(writeRecord(server.processId(), 999998, 18082, QFileInfo(server.program()).absoluteFilePath()));

        TestController runtime2(store, launchProfiles);
        QVERIFY2(runtime2.orphanDetected(), "a live llama-server from a previous run must be reported");
        QVERIFY(runtime2.orphanInfo().contains(QString::number(server.processId())));

        const QString result = runtime2.terminateOrphan();
        QVERIFY2(result.isEmpty(), qPrintable(result));
        QVERIFY(!runtime2.orphanDetected());
        QVERIFY(server.waitForFinished(10000));
        QVERIFY(!QFile::exists(ownerPath));
    }

    // A moved runtime directory must take everything with it: the paths, and the
    // install lock. RuntimeInstaller used to freeze both in its constructor
    // while rescanInstalledBuilds() already looked in the new tree (ADR 109).
    void movingTheRuntimeDirectoryMovesTheInstallLock()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        ControllerSettings settings;
        settings.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime-a")));
        settings.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        InstalledState installed(settings);

        const QString lockA = installed.paths().installLockPath();
        installed.ensureDirectories();  // the lock file needs its directory
        QCOMPARE(installed.installLock().fileName(), lockA);
        QVERIFY(installed.installLock().tryLock(0));
        QVERIFY(installed.installLock().isLocked());
        installed.installLock().unlock();

        settings.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime-b")));
        QSignalSpy changed(&installed, &InstalledState::pathsChanged);
        installed.installLock();  // a request through the state refreshes it

        const QString lockB = installed.paths().installLockPath();
        QVERIFY(lockB != lockA);
        installed.ensureDirectories();
        QCOMPARE(installed.installLock().fileName(), lockB);
        QVERIFY(installed.installLock().tryLock(0));
        installed.installLock().unlock();
        // The old directory is a different path entirely, so the old lock file
        // cannot be mistaken for the new one.
        QVERIFY(!installed.paths().installLockPath().contains(QStringLiteral("runtime-a")));
    }

    void managedStartKeepsTheEventLoopRunning()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile model(dir.filePath(QStringLiteral("m.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("x");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("m.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);

        // Make the probe deterministically slow (the mock delays its --version
        // answer), so a probe running on the GUI thread would freeze the loop
        // for the whole delay. The binary is copied to a unique path first:
        // ServerCapabilities caches per path, so probing the shared mock would be
        // a cache hit and no binary would be spawned at all. The assertion is on
        // the *longest gap* between timer ticks, not on the tick count — the rest
        // of the start is asynchronous and would keep the loop busy, so a count
        // would pass even with a blocking probe.
        const QString mock = QFileInfo(QString::fromUtf8(GLADLLM_MOCK_SERVER)).absoluteFilePath();
        const QString serverCopy = QDir(dir.path()).filePath(QStringLiteral("llama-server-copy"));
        QVERIFY(QFile::copy(mock, serverCopy));
        store.setServerPath(serverCopy);

        constexpr int kVersionDelayMs = 800;
        ::qputenv("GLADLLM_MOCK_VERSION_DELAY_MS", QByteArray::number(kVersionDelayMs));

        int ticks = 0;
        qint64 maxGapMs = 0;
        qint64 lastTick = 0;
        QTimer heartbeat;
        connect(&heartbeat, &QTimer::timeout, this, [&] {
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            if (lastTick > 0)
                maxGapMs = std::max(maxGapMs, now - lastTick);
            lastTick = now;
            ++ticks;
        });
        heartbeat.start(5);
        // Let the timer establish a baseline tick before the resolve, otherwise
        // there is no "previous tick" to measure a gap against and a block at
        // the very beginning of the start would go unnoticed.
        QTest::qWait(60);
        lastTick = QDateTime::currentMSecsSinceEpoch();
        maxGapMs = 0;

        int finished = 0;
        ResolvedConnection resolved;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) {
            resolved = c;
            ++finished;
        });

        QTRY_VERIFY_WITH_TIMEOUT(finished == 1, 20000);
        ::qunsetenv("GLADLLM_MOCK_VERSION_DELAY_MS");
        QVERIFY2(resolved.error.isEmpty(), qPrintable(resolved.error));
        QCOMPARE(runtime.state(), RuntimeState::Ready);
        QVERIFY2(ticks > 0, "the timer never fired");
        // A probe on the GUI thread blocks the loop for the whole delay; the
        // health poll ticks every 250 ms, so anything near the delay is a block.
        QVERIFY2(maxGapMs < kVersionDelayMs / 2,
                 qPrintable(QStringLiteral("longest gap between timer ticks: %1 ms "
                                           "(probe delay was %2 ms, %3 ticks total)")
                                .arg(maxGapMs)
                                .arg(kVersionDelayMs)
                                .arg(ticks)));

        runtime.stopServer();
    }

    void managedStartsAndResolvesAlias()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        // A "model file" the configValid gate requires to exist.
        QFile model(dir.filePath(QStringLiteral("model-Q4_K_M.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("dummy");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("model-Q4_K_M.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setAutoStart(false);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);
        QVERIFY(runtime.configValid());

        int finished = 0;
        ResolvedConnection resolved;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) {
            resolved = c;
            ++finished;
        });

        QTRY_VERIFY_WITH_TIMEOUT(finished == 1, 15000);
        QVERIFY(resolved.baseUrl.startsWith(QStringLiteral("http://127.0.0.1:")));
        QCOMPARE(resolved.modelId, QStringLiteral("gladocr-local"));
        QVERIFY(!resolved.apiKey.isEmpty());
        QVERIFY(resolved.error.isEmpty());

        runtime.stopServer();
    }

    // The managed server authenticates its callers with the per-start token:
    // the mock refuses every request without the Bearer key it was started
    // with, so only the probes and the resolve that carry the token get
    // through to Ready.
    void managedBearerRequiredServerAuthenticates()
    {
        QTemporaryDir dir;
        QFile model(dir.filePath(QStringLiteral("m.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("x");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("m.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);

        ::qputenv("GLADLLM_MOCK_REQUIRE_BEARER", "argv");
        int done = 0;
        ResolvedConnection resolved;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) {
            resolved = c;
            ++done;
        });
        QTRY_VERIFY_WITH_TIMEOUT(done == 1, 20000);
        ::qunsetenv("GLADLLM_MOCK_REQUIRE_BEARER");
        QVERIFY2(resolved.error.isEmpty(), qPrintable(resolved.error));
        QCOMPARE(resolved.modelId, QStringLiteral("gladocr-local"));
        QVERIFY(!resolved.apiKey.isEmpty());

        runtime.stopServer();
    }

    // A server whose token the app does not hold must fail the resolve with a
    // readable error, not hang until the watchdog or resolve silently.
    void managedBearerMismatchFailsWithReadableError()
    {
        QTemporaryDir dir;
        QFile model(dir.filePath(QStringLiteral("m.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("x");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("m.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setAutoRestart(false);
        store.setStartupTimeoutMs(1200);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);

        ::qputenv("GLADLLM_MOCK_REQUIRE_BEARER", "not-the-app-token");
        int done = 0;
        ResolvedConnection resolved;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) {
            resolved = c;
            ++done;
        });
        QTRY_VERIFY_WITH_TIMEOUT(done == 1, 20000);
        ::qunsetenv("GLADLLM_MOCK_REQUIRE_BEARER");
        QVERIFY(resolved.baseUrl.isEmpty());
        QVERIFY2(!resolved.error.isEmpty(), "a rejected client must surface an error");

        runtime.stopServer();
    }

    // Per-block verification calls must not redo the /v1/models round-trip
    // while the server is Ready and nothing changed (C++-19): the cache answers
    // synchronously, without an event-loop turn.
    void repeatedResolveOnReadyServerIsSynchronous()
    {
        QTemporaryDir dir;
        QFile model(dir.filePath(QStringLiteral("m.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("x");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("m.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);

        int done = 0;
        ResolvedConnection first;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) {
            first = c;
            ++done;
        });
        QTRY_VERIFY_WITH_TIMEOUT(done == 1, 15000);
        QVERIFY(!first.baseUrl.isEmpty());

        ResolvedConnection second;
        bool secondCalled = false;
        runtime.ensureConnectionReady([&second, &secondCalled](const ResolvedConnection &c) {
            second = c;
            secondCalled = true;
        });
        QVERIFY(secondCalled);
        QCOMPARE(second.baseUrl, first.baseUrl);
        QCOMPARE(second.modelId, first.modelId);

        runtime.stopServer();
    }

    // A settings change must drop the cached connection: the next resolve goes
    // through /v1/models again (delivered asynchronously).
    void resolveCacheInvalidatesOnSettingsChange()
    {
        QTemporaryDir dir;
        QFile model(dir.filePath(QStringLiteral("m.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("x");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("m.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);

        int done = 0;
        runtime.ensureConnectionReady([&done](const ResolvedConnection &) { ++done; });
        QTRY_VERIFY_WITH_TIMEOUT(done == 1, 15000);

        store.setConnectionTimeoutMs(store.connectionTimeoutMs() + 1000);

        bool called = false;
        runtime.ensureConnectionReady([&called](const ResolvedConnection &c) {
            QVERIFY(!c.baseUrl.isEmpty());
            called = true;
        });
        QVERIFY(!called);  // not served from the invalidated cache
        QTRY_VERIFY_WITH_TIMEOUT(called, 15000);

        runtime.stopServer();
    }

    void concurrentCallersShareFuture()
    {
        QTemporaryDir dir;
        QFile model(dir.filePath(QStringLiteral("m.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("x");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("m.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);

        // Two "concurrent" callers issued before the first one completes. Only a
        // single start may happen; both must end up with the same connection.
        int done = 0;
        ResolvedConnection ra, rb;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) {
            ra = c;
            ++done;
        });
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) {
            rb = c;
            ++done;
        });

        QTRY_VERIFY_WITH_TIMEOUT(done == 2, 15000);
        QVERIFY(!ra.baseUrl.isEmpty());
        QVERIFY(!rb.baseUrl.isEmpty());
        QCOMPARE(ra.baseUrl, rb.baseUrl);
        QCOMPARE(ra.modelId, rb.modelId);

        runtime.stopServer();
    }

    void cancelPendingStartInterrupts()
    {
        QTemporaryDir dir;
        QFile model(dir.filePath(QStringLiteral("m.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("x");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("m.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        // Delay the socket bind so the resolve stays in Starting. The delay is
        // a platform row of the test preset.
        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir, QByteArrayLiteral("[ { \"order\": 1, \"name\": \"delay-start\", \"value\": 4000 } ]")));
        store.setStartupTimeoutMs(30000);

        TestController runtime(store, launchProfiles);

        int done = 0;
        ResolvedConnection resolved;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) {
            resolved = c;
            ++done;
        });

        QTRY_VERIFY_WITH_TIMEOUT(runtime.state() == RuntimeState::Starting, 5000);
        runtime.cancelPendingStart();

        QTRY_VERIFY_WITH_TIMEOUT(done == 1, 5000);
        QVERIFY(resolved.baseUrl.isEmpty());
        QVERIFY(resolved.error.contains(QStringLiteral("cancel")));

        runtime.stopServer();
    }

    void healthTimeoutSurfacesError()
    {
        QTemporaryDir dir;
        QFile model(dir.filePath(QStringLiteral("m.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("x");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("m.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setAutoRestart(false);
        store.setStartupTimeoutMs(1200);
        // --never-healthy alone is rescued by the /v1/models fallback (the mock
        // answers it with 200); --no-models disables that fallback so the
        // health watchdog truly hits the startup timeout. Both flags are
        // platform rows of the test preset.
        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir, QByteArrayLiteral("[ { \"order\": 1, \"name\": \"never-healthy\" }, { \"order\": 2, \"name\": \"no-models\" } ]")));

        TestController runtime(store, launchProfiles);
        ResolvedConnection resolved;
        int done = 0;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) {
            resolved = c;
            ++done;
        });

        QTRY_VERIFY_WITH_TIMEOUT(done == 1, 15000);
        QVERIFY(resolved.baseUrl.isEmpty());
        QVERIFY(!resolved.error.isEmpty());

        runtime.stopServer();
    }

    // Settings-reset recovery: the server is already Ready, but the model path
    // was wiped from the settings while it kept running. The running server is
    // the source of truth — the resolve must go through (the /v1/models check
    // with the first-model fallback validates it), not fail with
    // "Managed server is not configured".
    void readyServerResolvesAfterModelSettingWiped()
    {
        QTemporaryDir dir;
        QFile model(dir.filePath(QStringLiteral("m.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("x");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("m.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);

        int first = 0;
        runtime.ensureConnectionReady([&](const ResolvedConnection &) { ++first; });
        QTRY_VERIFY_WITH_TIMEOUT(first == 1, 15000);
        QCOMPARE(runtime.state(), RuntimeState::Ready);

        // Simulate the settings reset: the model path (and with it configValid)
        // is gone while the server keeps running.
        store.setCheckLaunchModelPath(QString());
        QVERIFY(!runtime.configValid());
        QCOMPARE(runtime.state(), RuntimeState::Ready);

        int done = 0;
        ResolvedConnection resolved;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) {
            resolved = c;
            ++done;
        });

        QTRY_VERIFY_WITH_TIMEOUT(done == 1, 15000);
        QVERIFY2(resolved.error.isEmpty(), qPrintable(resolved.error));
        QVERIFY(!resolved.baseUrl.isEmpty());
        // The model id comes from the running server (mock advertises the
        // default alias), not from the wiped settings.
        QCOMPARE(resolved.modelId, QStringLiteral("gladocr-local"));

        runtime.stopServer();
    }

    // A Managed start without a selected model is refused with an actionable
    // message instead of producing a Ready server that can never resolve.
    void managedStartRefusedWithoutModel()
    {
        QTemporaryDir dir;
        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        // launchModelPath intentionally left empty.
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);
        QVERIFY(!runtime.configValid());

        const QString err = runtime.startServer();
        QVERIFY2(!err.isEmpty(), "start must be refused without a model");
        QVERIFY2(err.contains(QStringLiteral("model"), Qt::CaseInsensitive), qPrintable(err));
        // Nothing was spawned.
        QVERIFY(runtime.state() != RuntimeState::Starting);
        QVERIFY(runtime.state() != RuntimeState::Ready);

        // The recognition gate reports the same actionable reason when a start
        // would be needed (the server is not live).
        ResolvedConnection resolved;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) { resolved = c; });
        QVERIFY(resolved.error.contains(QStringLiteral("model"), Qt::CaseInsensitive));
    }

    // A stale model path (recorded but no longer on disk) must name the path
    // in both the start refusal and the recognition error.
    void missingModelPathNamedInErrors()
    {
        QTemporaryDir dir;
        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("gone.gguf")));
        // The manual start serves the first managed task (the layout one), the
        // recognition gate asks for the block-recognition one: both name the
        // same stale path.
        store.setLayoutLaunchModelPath(dir.filePath(QStringLiteral("gone.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);
        QVERIFY(!runtime.configValid());

        const QString err = runtime.startServer();
        QVERIFY2(err.contains(QStringLiteral("gone.gguf")), qPrintable(err));

        ResolvedConnection resolved;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) { resolved = c; });
        QVERIFY2(resolved.error.contains(QStringLiteral("gone.gguf")), qPrintable(resolved.error));
    }

    // launchHost=0.0.0.0 listens on every interface: the start refuses and
    // names the switch that permits it, both on the direct start and through
    // the recognition gate's resolve.
    void managedNonLoopbackHostRefusedWithoutAllowNonLoopback()
    {
        QTemporaryDir dir;
        QFile model(dir.filePath(QStringLiteral("m.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("x");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("m.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);
        store.setLaunchHost(QStringLiteral("0.0.0.0"));
        QVERIFY(!store.allowNonLoopback());

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);
        QVERIFY(runtime.configValid());

        const QString err = runtime.startServer();
        QVERIFY2(!err.isEmpty(), "a non-loopback host must be refused");
        QVERIFY2(err.contains(QStringLiteral("allowNonLoopback")), qPrintable(err));
        QVERIFY(runtime.state() != RuntimeState::Starting);
        QVERIFY(runtime.state() != RuntimeState::Ready);

        ResolvedConnection resolved;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) { resolved = c; });
        QVERIFY2(resolved.error.contains(QStringLiteral("allowNonLoopback")), qPrintable(resolved.error));
    }

    // With the switch on the gate lets the start through. The refusal that
    // comes back is the missing-model one — nothing was spawned, and the host
    // was not the reason.
    void managedNonLoopbackHostAllowedWithAllowNonLoopback()
    {
        QTemporaryDir dir;
        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        // launchModelPath intentionally left empty: the start stops at the model
        // gate right after the host one, so no server is started on 0.0.0.0.
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);
        store.setLaunchHost(QStringLiteral("0.0.0.0"));
        store.setAllowNonLoopback(true);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);

        const QString err = runtime.startServer();
        QVERIFY2(!err.contains(QStringLiteral("allowNonLoopback")), qPrintable(err));
        QVERIFY2(err.contains(QStringLiteral("model"), Qt::CaseInsensitive), qPrintable(err));
        QVERIFY(runtime.state() != RuntimeState::Starting);
        QVERIFY(runtime.state() != RuntimeState::Ready);
    }

    // The loopback forms pass the gate without the switch: case-insensitive,
    // and a "host:port" or bracketed spelling counts by its host part.
    void managedLoopbackHostVariantsPassTheGate()
    {
        QTemporaryDir dir;
        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        for (const QString &host : {QStringLiteral("LocalHost"), QStringLiteral("[::1]"), QStringLiteral("127.0.0.1:8080")}) {
            store.setLaunchHost(host);
            TestController runtime(store, launchProfiles);
            const QString err = runtime.startServer();
            QVERIFY2(!err.contains(QStringLiteral("allowNonLoopback")), qPrintable(err));
            QVERIFY2(err.contains(QStringLiteral("model"), Qt::CaseInsensitive), qPrintable(err));
        }
    }

    // A build tag is a number, not text: «b11312» sorts before «b4000», so the
    // profile's minBuild used to refuse every five-digit build and sent the user
    // to Settings → Runtime for a runtime that was already new enough.
    void minBuildIsComparedByNumber()
    {
        QTemporaryDir dir;
        const QString binary = dir.filePath(QStringLiteral("llama-server"));
        QFile binaryFile(binary);
        QVERIFY(binaryFile.open(QIODevice::WriteOnly));
        binaryFile.close();

        // The probe answers from this cache instead of running the binary, so the
        // build is the one this test names.
        const QString cacheDir = dir.filePath(QStringLiteral("runtime/cache"));
        QVERIFY(QDir().mkpath(cacheDir));
        QFile probeFile(ServerCapabilities::cacheFileName(cacheDir, binary));
        QVERIFY(probeFile.open(QIODevice::WriteOnly));
        ServerCapabilities caps;
        caps.ok = true;
        caps.build = QStringLiteral("b11312");
        probeFile.write(QJsonDocument(caps.toJson()).toJson(QJsonDocument::Compact));
        probeFile.close();

        const QString modelPath = dir.filePath(QStringLiteral("model.gguf"));
        QFile modelFile(modelPath);
        QVERIFY(modelFile.open(QIODevice::WriteOnly));
        modelFile.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(binary);
        store.setCheckLaunchModelPath(modelPath);
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        // Neither switch: the resolve stops at «not set to start automatically»
        // instead of spawning anything, so the assertion is about the refusal.
        store.setAutoStart(false);
        store.setStartOnDemand(false);
        // A profile the catalog knows, whose minBuild is far below the build.
        store.setModelRecipeId(QStringLiteral("unlimited-ocr"));

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        launchProfiles.models.set({descriptor(QStringLiteral("unlimited-ocr"), QStringLiteral("gladocr-unlimited"), QStringLiteral("b4000"))});
        TestController runtime(store, launchProfiles);

        ResolvedConnection resolved;
        runtime.ensureConnectionReady([&](const ResolvedConnection &c) { resolved = c; });
        QVERIFY2(!resolved.error.isEmpty(), "the resolve must refuse rather than start");
        QVERIFY2(!resolved.error.contains(QStringLiteral("needs llama.cpp")), qPrintable(resolved.error));
    }

    // The wizard gates used to be `Settings.serverPath.trim().length > 0`, so a
    // path that no longer exists advanced the step and the start then failed with
    // «File not found». The gates are now C++'s and mean "usable" (ADR 113).
    void configGatesRequireTheFilesToExist()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString modelPath = dir.filePath(QStringLiteral("m.gguf"));
        QFile model(modelPath);
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("x");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(modelPath);
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);
        QVERIFY(runtime.serverPathValid());
        QVERIFY(runtime.modelPathValid());
        QVERIFY(runtime.configValid());

        // Set but missing: not a valid configuration, however non-empty the string.
        const QString absent = dir.filePath(QStringLiteral("not-here.gguf"));
        store.setCheckLaunchModelPath(absent);
        QVERIFY(!store.checkLaunchModelPath().isEmpty());
        QVERIFY(!runtime.modelPathValid());
        QVERIFY(!runtime.configValid());
        // The binary gate is independent — the model step asks about it alone.
        QVERIFY(runtime.serverPathValid());

        store.setCheckLaunchModelPath(modelPath);
        QVERIFY(runtime.configValid());
        store.setServerPath(absent);
        QVERIFY(!runtime.serverPathValid());
        QVERIFY(!runtime.configValid());
    }

    // The restart banner used to be raised by a hand-written list of eleven
    // Settings signals in QML. It is now the comparison of the configuration the
    // live server was started with against the one the settings produce — so a
    // setting nobody remembered to list still raises it, and an unrelated one
    // does not (ADR 113).
    void launchConfigDirtyFollowsTheRealLaunchConfiguration()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile model(dir.filePath(QStringLiteral("m.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("x");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("m.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalogWithParameter(dir));
        TestController runtime(store, launchProfiles);
        // Nothing is running, so there is nothing to restart.
        QVERIFY(!runtime.launchConfigDirty());

        int finished = 0;
        runtime.ensureConnectionReady([&](const ResolvedConnection &) { ++finished; });
        QTRY_VERIFY_WITH_TIMEOUT(finished == 1, 15000);
        QCOMPARE(runtime.state(), RuntimeState::Ready);
        // Just started with these settings — nothing to restart yet.
        QVERIFY(!runtime.launchConfigDirty());

        // A setting the launch configuration does not read must stay quiet: the
        // old signal list would have raised a banner for a window-geometry change.
        store.touch();
        QVERIFY(!runtime.launchConfigDirty());

        // A launch parameter the old list did not cover: a saved user profile —
        // the exact path the Launch tab takes (edit the draft, save it).
        const QAbstractListModel *draft = launchProfiles.store.draftModel();
        QVERIFY(draft->rowCount() > 0);
        QVERIFY(launchProfiles.store.setDraftValue(0, QStringLiteral("4096")));
        launchProfiles.store.saveDraft();
        QVERIFY(runtime.launchConfigDirty());

        runtime.stopServer();
        QTRY_COMPARE(runtime.state(), RuntimeState::Stopped);
        // A stopped server has no stale configuration to restart.
        QVERIFY(!runtime.launchConfigDirty());

        // …and a fresh start adopts the current settings, clearing it again.
        int restarted = 0;
        runtime.ensureConnectionReady([&](const ResolvedConnection &) { ++restarted; });
        QTRY_VERIFY_WITH_TIMEOUT(restarted == 1, 15000);
        QCOMPARE(runtime.state(), RuntimeState::Ready);
        QVERIFY(!runtime.launchConfigDirty());
        runtime.stopServer();
    }

    // The runtime mode is read per task: the task's own choice decides the
    // path it takes, and the global mode is only the default for the tasks
    // that have no choice of their own.
    void theTaskModeDecidesThePath()
    {
        QTemporaryDir dir;
        ControllerSettings settings;
        TestLaunchProfiles launchProfiles(settings, writeTestLaunchCatalog(dir));
        settings.setRuntimeModeForRole(QStringLiteral("blockRecognition"), QStringLiteral("external"));
        settings.setRuntimeModeForRole(QStringLiteral("decision"), QStringLiteral("managed"));
        settings.setBaseUrl(QStringLiteral("http://shared:8080"));
        settings.setModelNameForRole(QStringLiteral("blockRecognition"), QStringLiteral("ocr-model"));
        settings.setDecisionModelName(QStringLiteral("decision-model"));

        TestController runtime(settings, launchProfiles);
        QCOMPARE(runtime.taskModelAvailable(QStringLiteral("blockRecognition")), true);
        QCOMPARE(runtime.taskModelAvailable(QStringLiteral("decision")), false);
    }

    void anExternalTaskDoesNotNeedTheLocalServer()
    {
        QTemporaryDir dir;
        ControllerSettings settings;
        TestLaunchProfiles launchProfiles(settings, writeTestLaunchCatalog(dir));
        settings.setRuntimeModeForRole(QStringLiteral("blockRecognition"), QStringLiteral("external"));
        settings.setModelNameForRole(QStringLiteral("blockRecognition"), QStringLiteral("ocr-model"));
        // No server path at all: a managed task would be refused here.
        settings.setServerPath(QString());

        TestController runtime(settings, launchProfiles);
        QCOMPARE(runtime.taskModelAvailable(QStringLiteral("blockRecognition")), true);
        QCOMPARE(runtime.configValid(), true);
    }

    void withoutAManagedTaskThereIsNoServerToStart()
    {
        QTemporaryDir dir;
        ControllerSettings settings;
        TestLaunchProfiles launchProfiles(settings, writeTestLaunchCatalog(dir));
        for (const QString &role : allTasks())
            settings.setRuntimeModeForRole(role, QStringLiteral("external"));

        TestController runtime(settings, launchProfiles);
        QCOMPARE(runtime.hasManagedTasks(), false);
        QCOMPARE(runtime.firstManagedRole(), QString());
        QVERIFY(runtime.launchCommandPreview().isEmpty());
    }

    void theFirstManagedRoleIsTheOneThatStartsTheServer()
    {
        QTemporaryDir dir;
        ControllerSettings settings;
        TestLaunchProfiles launchProfiles(settings, writeTestLaunchCatalog(dir));
        // The decision task is written first: the canonical order decides
        // which task starts the server, not the order the tasks were set in.
        settings.setRuntimeModeForRole(QStringLiteral("decision"), QStringLiteral("managed"));
        settings.setRuntimeModeForRole(QStringLiteral("blockRecognition"), QStringLiteral("managed"));
        settings.setRuntimeModeForRole(QStringLiteral("layout"), QStringLiteral("external"));
        settings.setRuntimeModeForRole(QStringLiteral("fix"), QStringLiteral("external"));

        TestController runtime(settings, launchProfiles);
        QCOMPARE(runtime.hasManagedTasks(), true);
        QCOMPARE(runtime.firstManagedRole(), QStringLiteral("blockRecognition"));
    }

    void switchingTheModeDropsTheResolvedConnection()
    {
        QTemporaryDir dir;
        ControllerSettings settings;
        TestLaunchProfiles launchProfiles(settings, writeTestLaunchCatalog(dir));
        settings.setRuntimeModeForRole(QStringLiteral("blockRecognition"), QStringLiteral("external"));
        settings.setBaseUrl(QStringLiteral("http://shared:8080"));
        settings.setModelNameForRole(QStringLiteral("blockRecognition"), QStringLiteral("ocr-model"));

        TestController runtime(settings, launchProfiles);
        QSignalSpy changedSpy(&runtime, &RuntimeController::taskModelsChanged);
        settings.setRuntimeModeForRole(QStringLiteral("blockRecognition"), QStringLiteral("managed"));
        QVERIFY(!changedSpy.isEmpty());
        // The managed task now needs a model on disk.
        QCOMPARE(runtime.taskModelAvailable(QStringLiteral("blockRecognition")), false);
    }

    // The cached connection of a task that changed its mode is dropped: the
    // task must not keep answering from the endpoint of its old mode.
    void theModeSwitchDropsTheCachedConnection()
    {
        QTemporaryDir dir;
        QFile model(dir.filePath(QStringLiteral("m.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("x");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("m.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);

        // The endpoint is set before the resolve: a later change of it would
        // drop the cache on its own, and the mode switch would prove nothing.
        store.setBaseUrl(QStringLiteral("http://external.example:9000"));

        int done = 0;
        runtime.ensureConnectionReady([&done](const ResolvedConnection &) { ++done; });
        QTRY_VERIFY_WITH_TIMEOUT(done == 1, 15000);

        store.setRuntimeModeForRole(QStringLiteral("blockRecognition"), QStringLiteral("external"));

        ResolvedConnection conn;
        bool called = false;
        runtime.ensureConnectionReady(QStringLiteral("blockRecognition"), [&](const ResolvedConnection &c) {
            conn = c;
            called = true;
        });
        QVERIFY(!called);  // not served from the invalidated cache
        QTRY_VERIFY_WITH_TIMEOUT(called, 15000);
        QCOMPARE(conn.baseUrl, QStringLiteral("http://external.example:9000"));

        runtime.stopServer();
    }

    // The command the preview shows is the command the manual start runs:
    // the first managed task's model, not the default role's.
    void theLaunchPreviewShowsTheManagedTaskCommand()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString layoutModel = dir.filePath(QStringLiteral("layout-Q4_K_M.gguf"));
        QFile layoutFile(layoutModel);
        QVERIFY(layoutFile.open(QIODevice::WriteOnly));
        layoutFile.write("layout");
        layoutFile.close();
        const QString checkModel = dir.filePath(QStringLiteral("check-Q4_K_M.gguf"));
        QFile checkFile(checkModel);
        QVERIFY(checkFile.open(QIODevice::WriteOnly));
        checkFile.write("check");
        checkFile.close();

        ControllerSettings settings;
        TestLaunchProfiles launchProfiles(settings, writeTestLaunchCatalog(dir));
        settings.setConnectionMode(QStringLiteral("managed"));
        settings.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        settings.setLayoutLaunchModelPath(layoutModel);
        settings.setCheckLaunchModelPath(checkModel);
        settings.setRuntimeModeForRole(QStringLiteral("blockRecognition"), QStringLiteral("external"));
        settings.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        settings.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));

        TestController runtime(settings, launchProfiles);
        const QString preview = runtime.launchCommandPreview();
        QVERIFY2(preview.contains(QStringLiteral("layout-Q4_K_M.gguf")), qPrintable(preview));
        QVERIFY2(!preview.contains(QStringLiteral("check-Q4_K_M.gguf")), qPrintable(preview));
    }

    // A restart without a running server serves the first managed task: the
    // block-recognition role may be external, and an external task has no
    // local server to start.
    void theRestartServesTheFirstManagedTask()
    {
        QTemporaryDir dir;
        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADLLM_MOCK_SERVER));
        store.setRuntimeModeForRole(QStringLiteral("blockRecognition"), QStringLiteral("external"));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);

        runtime.restartServer();
        // The layout task has no model: the refusal names it, and that is how
        // the test tells the roles apart.
        QVERIFY2(runtime.statusMessage().contains(QStringLiteral("Layout model"), Qt::CaseInsensitive), qPrintable(runtime.statusMessage()));

        runtime.stopServer();
    }

    // A managed task needs the local runtime: in a mixed setup the missing
    // server binary is the managed task's business alone.
    void aManagedTaskWithoutTheServerPathIsNotValid()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString modelPath = dir.filePath(QStringLiteral("layout-Q4_K_M.gguf"));
        QFile model(modelPath);
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("x");
        model.close();

        ControllerSettings store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setLayoutLaunchModelPath(modelPath);
        store.setRuntimeModeForRole(QStringLiteral("blockRecognition"), QStringLiteral("external"));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestController runtime(store, launchProfiles);
        QVERIFY(runtime.hasManagedTasks());
        QVERIFY(!runtime.serverPathValid());
        QVERIFY(!runtime.configValid());
    }
};

QTEST_GUILESS_MAIN(TestRuntimeController)
#include "test_runtime_controller.moc"
