#include <QTemporaryDir>
#include <QtTest>

#include "FakeRuntimeSettings.h"
#include "gladllm/KnownModels.h"
#include "gladllm/LaunchProfileStore.h"
#include "gladllm/RuntimeController.h"
#include "gladllm/TaskRegistry.h"

class TestRuntimeController : public QObject
{
    Q_OBJECT

private slots:
    void anUnregisteredTaskIsRefused()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = dir.filePath(QStringLiteral("models"));
        settings.managedTasks_ = {QStringLiteral("translate")};

        gladllm::TaskRegistry tasks;
        tasks.registerTask(QStringLiteral("translate"), QStringLiteral("Translation"));
        tasks.setDefaultTask(QStringLiteral("translate"));

        gladllm::KnownModels models;
        gladllm::LaunchProfileStore launchProfiles(settings, models);
        gladllm::RuntimeController controller(settings, launchProfiles, tasks, models);

        bool called = false;
        gladllm::ResolvedConnection resolved;
        controller.ensureConnectionReady(QStringLiteral("nobodyRegisteredMe"), [&](const gladllm::ResolvedConnection &conn) {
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

        gladllm::TaskRegistry tasks;
        tasks.registerTask(QStringLiteral("translate"), QStringLiteral("Translation"));
        tasks.setDefaultTask(QStringLiteral("translate"));

        gladllm::KnownModels models;
        gladllm::LaunchProfileStore launchProfiles(settings, models);
        gladllm::RuntimeController controller(settings, launchProfiles, tasks, models);
        controller.setSecretProvider([](gladllm::SecretKind, const QString &) {
            gladllm::SecretValue value;
            value.status = gladllm::SecretStatus::Refused;
            value.error = QStringLiteral("the item belongs to another build");
            return value;
        });

        bool called = false;
        gladllm::ResolvedConnection resolved;
        controller.ensureConnectionReady(QStringLiteral("translate"), [&](const gladllm::ResolvedConnection &conn) {
            called = true;
            resolved = conn;
        });

        QTRY_VERIFY(called);
        QVERIFY(resolved.error.contains(QStringLiteral("the item belongs to another build")));
        QCOMPARE(resolved.failure, gladllm::CheckFailure::RequestRejected);
    }
};

QTEST_GUILESS_MAIN(TestRuntimeController)
#include "test_runtime_controller.moc"
