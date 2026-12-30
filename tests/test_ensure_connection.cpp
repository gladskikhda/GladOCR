#include <QDir>
#include <QFile>
#include <QFutureWatcher>
#include <QImage>
#include <QSaveFile>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "app/CheckController.h"
#include "config/RequestProfileStore.h"
#include "config/SettingsStore.h"
#include "gladllm/HostInfo.h"
#include "gladllm/KnownModels.h"
#include "gladllm/LaunchProfileStore.h"
#include "gladllm/RuntimeController.h"
#include "gladllm/RuntimeState.h"
#include "gladllm/TaskRegistry.h"
#include "runtime/ModelDescriptors.h"
#include "runtime/RuntimeHost.h"
#include "runtime/RuntimeSettingsAdapter.h"
#include "runtime/SelfTestController.h"
#include "testsettings.h"

using namespace gladocr;
using gladllm::InstalledState;
using gladllm::KnownModels;
using gladllm::LaunchProfileStore;
using gladllm::RuntimeController;
using gladllm::RuntimeState;
using gladllm::TaskRegistry;

#ifndef GLADOCR_MOCK_SERVER
#define GLADOCR_MOCK_SERVER "mock_llama_server"
#endif

namespace {

struct TestLaunchProfiles {
    RuntimeSettingsAdapter runtimeSettings;
    KnownModels models;
    TaskRegistry tasks;
    LaunchProfileStore store;

    TestLaunchProfiles(SettingsStore &settings, const QString &presetsPath) : runtimeSettings(settings), store(runtimeSettings, models, presetsPath) { registerTasks(tasks); }

    operator LaunchProfileStore &() { return store; }
};

struct TestRuntime : RuntimeController {
    TestRuntime(SettingsStore &, TestLaunchProfiles &lp, InstalledState *state = nullptr) : RuntimeController(lp.runtimeSettings, lp.store, lp.tasks, lp.models, state)
    {
        setSecretProvider(secretProvider());
        setTaskMessageHandler(taskMessage);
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

}  // namespace

class TestRuntimeSelfTest : public QObject
{
    Q_OBJECT

private:
    TestSettingsIsolation m_settingsIsolation;

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("gladocr_test"));
        QCoreApplication::setApplicationName(QStringLiteral("test_runtime_selftest"));
        gladllm::setApplicationName(QStringLiteral("GladOCR"));
        gladllm::setManagedAlias(QStringLiteral("gladocr-local"));
    }

    void cleanup()
    {
        QSettings().clear();
        m_settingsIsolation.clearSecrets();
    }

    // Stopping a check stops the check, not the server it borrowed. The managed
    // runtime is app-wide state: a start or role switch the check triggered keeps
    // running after the job is abandoned (ADR 133), so the check only reports the
    // stop once the resolve lands.
    void stoppingACheckLeavesTheManagedServerRunning()
    {
        QTemporaryDir dir;
        QFile model(dir.filePath(QStringLiteral("ocr.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("ocr");
        model.close();
        QFile checkModel(dir.filePath(QStringLiteral("check.gguf")));
        QVERIFY(checkModel.open(QIODevice::WriteOnly));
        checkModel.write("check");
        checkModel.close();

        SettingsStore store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADOCR_MOCK_SERVER));
        store.setCheckLaunchModelPath(model.fileName());
        store.setCheckLaunchModelPath(checkModel.fileName());
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir, QByteArrayLiteral("[ { \"order\": 1, \"name\": \"delay-start\", \"value\": 2000 } ]")));
        store.setStartupTimeoutMs(30000);

        TestRuntime runtime(store, launchProfiles);
        RequestProfileStore checkProfiles(store);
        CheckController check(checkProfiles, runtime);
        QSignalSpy finishedSpy(&check, &CheckController::checkFinished);

        QList<int> states;
        connect(&runtime, &RuntimeController::stateChanged, &runtime, [&]() { states.append(int(runtime.state())); });

        QImage block(24, 16, QImage::Format_RGB32);
        block.fill(Qt::white);
        check.checkBlock(block, QString(), QString());
        QTRY_VERIFY_WITH_TIMEOUT(runtime.state() == RuntimeState::Starting, 5000);

        check.stop();

        QTRY_VERIFY_WITH_TIMEOUT(!check.busy(), 20000);
        QVERIFY2(finishedSpy.isEmpty(), "a stopped check must not report a result for the abandoned block");
        QTRY_COMPARE_WITH_TIMEOUT(runtime.state(), RuntimeState::Ready, 20000);
        QVERIFY2(!states.contains(int(RuntimeState::Stopped)), "stopping the check must not stop the managed server");

        runtime.stopServer();
    }

    void runSelfTestSucceeds()
    {
        QTemporaryDir dir;
        QFile model(dir.filePath(QStringLiteral("m.gguf")));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.write("x");
        model.close();

        SettingsStore store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADOCR_MOCK_SERVER));
        store.setCheckLaunchModelPath(dir.filePath(QStringLiteral("m.gguf")));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestRuntime runtime(store, launchProfiles);
        QCOMPARE(runtime.selfTestRole(), QStringLiteral("blockRecognition"));

        ModelProfiles::Profile selfTestProfile;
        selfTestProfile.id = QStringLiteral("unlimited-ocr");
        ModelProfiles::Role selfTestRole;
        selfTestRole.request = {
            RequestParameter{.name = QStringLiteral("temperature"), .kind = RequestValueKind::Number, .value = 0.0, .order = 1},
            RequestParameter{.name = QStringLiteral("max_tokens"), .kind = RequestValueKind::Number, .value = 1024.0, .order = 2},
            RequestParameter{.name = QStringLiteral("stream"), .kind = RequestValueKind::Boolean, .value = false, .order = 3},
        };
        selfTestProfile.roles.insert(QStringLiteral("blockRecognition"), selfTestRole);
        RequestProfileStore profiles(store);
        profiles.setModelProfiles({selfTestProfile});
        SelfTestController selfTest(store, runtime, profiles);
        SelfTestResult result;
        int done = 0;
        QFutureWatcher<SelfTestResult> watch;
        connect(&watch, &QFutureWatcher<SelfTestResult>::finished, this, [&]() {
            result = watch.result();
            ++done;
        });
        watch.setFuture(selfTest.runSelfTest());

        QTRY_VERIFY_WITH_TIMEOUT(done == 1, 15000);
        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.text, QStringLiteral("SELFTEST_OK"));

        runtime.stopServer();
    }

    void theSelfTestProbesTheManagedTask()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile layoutModel(dir.filePath(QStringLiteral("layout-Q4_K_M.gguf")));
        QVERIFY(layoutModel.open(QIODevice::WriteOnly));
        layoutModel.write("layout");
        layoutModel.close();

        SettingsStore store;
        store.setConnectionMode(QStringLiteral("managed"));
        store.setServerPath(QString::fromUtf8(GLADOCR_MOCK_SERVER));
        store.setLayoutLaunchModelPath(dir.filePath(QStringLiteral("layout-Q4_K_M.gguf")));
        store.setRuntimeModeForRole(QStringLiteral("blockRecognition"), QStringLiteral("external"));
        store.setBaseUrl(QStringLiteral("http://127.0.0.1:59999"));
        store.setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        store.setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        store.setStartOnDemand(true);
        store.setStartupTimeoutMs(10000);

        TestLaunchProfiles launchProfiles(store, writeTestLaunchCatalog(dir));
        TestRuntime runtime(store, launchProfiles);
        QCOMPARE(runtime.selfTestRole(), QStringLiteral("layout"));

        ModelProfiles::Profile selfTestProfile;
        selfTestProfile.id = QStringLiteral("unlimited-ocr");
        ModelProfiles::Role selfTestRole;
        selfTestRole.request = {
            RequestParameter{.name = QStringLiteral("temperature"), .kind = RequestValueKind::Number, .value = 0.0, .order = 1},
            RequestParameter{.name = QStringLiteral("max_tokens"), .kind = RequestValueKind::Number, .value = 1024.0, .order = 2},
            RequestParameter{.name = QStringLiteral("stream"), .kind = RequestValueKind::Boolean, .value = false, .order = 3},
        };
        selfTestProfile.roles.insert(QStringLiteral("blockRecognition"), selfTestRole);
        RequestProfileStore profiles(store);
        profiles.setModelProfiles({selfTestProfile});
        SelfTestController selfTest(store, runtime, profiles);
        SelfTestResult result;
        int done = 0;
        QFutureWatcher<SelfTestResult> watch;
        connect(&watch, &QFutureWatcher<SelfTestResult>::finished, this, [&]() {
            result = watch.result();
            ++done;
        });
        watch.setFuture(selfTest.runSelfTest());

        QTRY_VERIFY_WITH_TIMEOUT(done == 1, 15000);
        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.text, QStringLiteral("SELFTEST_OK"));

        runtime.stopServer();
    }
};

QTEST_MAIN(TestRuntimeSelfTest)
#include "test_ensure_connection.moc"
