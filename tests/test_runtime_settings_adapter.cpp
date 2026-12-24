#include <QSignalSpy>
#include <QtTest>

#include "config/SettingsStore.h"
#include "runtime/RuntimeSettingsAdapter.h"
#include "testsettings.h"

class TestRuntimeSettingsAdapter : public QObject
{
    Q_OBJECT

private:
    TestSettingsIsolation m_settingsIsolation;

private slots:
    void settersWriteTheStoreReadersReadIt();
    void aStoreChangeAnnouncesChanged();
    void activationSelectsTheProfile();
};

void TestRuntimeSettingsAdapter::settersWriteTheStoreReadersReadIt()
{
    gladocr::SettingsStore settings;
    settings.resetToDefaults();
    gladocr::RuntimeSettingsAdapter adapter(settings);

    adapter.setServerPath(QStringLiteral("/tmp/llama-server"));
    QCOMPARE(settings.serverPath(), QStringLiteral("/tmp/llama-server"));
    QCOMPARE(adapter.serverPath(), QStringLiteral("/tmp/llama-server"));

    adapter.setInstalledBuild(QStringLiteral("b5000"));
    QCOMPARE(settings.installedBuild(), QStringLiteral("b5000"));
    QCOMPARE(adapter.installedBuild(), QStringLiteral("b5000"));

    adapter.setRuntimeChannel(QStringLiteral("nightly"));
    QCOMPARE(settings.runtimeChannel(), QStringLiteral("nightly"));
    QCOMPARE(adapter.runtimeChannel(), QStringLiteral("nightly"));

    adapter.setModelPathForTask(QStringLiteral("decision"), QStringLiteral("/models/decision.gguf"));
    QCOMPARE(settings.decisionLaunchModelPath(), QStringLiteral("/models/decision.gguf"));
    QCOMPARE(adapter.modelPathForTask(QStringLiteral("decision")), QStringLiteral("/models/decision.gguf"));

    adapter.setProjectorPathForTask(QStringLiteral("layout"), QStringLiteral("/models/layout-mmproj.gguf"));
    QCOMPARE(settings.layoutLaunchMmprojPath(), QStringLiteral("/models/layout-mmproj.gguf"));
    QCOMPARE(adapter.projectorPathForTask(QStringLiteral("layout")), QStringLiteral("/models/layout-mmproj.gguf"));

    settings.setAutoStart(true);
    QCOMPARE(adapter.autoStart(), true);

    settings.setRuntimeModeForAllRoles(QString::fromLatin1(gladocr::SettingsStore::kModeExternal));
    settings.setRuntimeModeForRole(QStringLiteral("layout"), QString::fromLatin1(gladocr::SettingsStore::kModeManaged));
    QCOMPARE(adapter.managedTasks(), QStringList{QStringLiteral("layout")});
    QVERIFY(adapter.isManagedTask(QStringLiteral("layout")));
    QVERIFY(!adapter.isManagedTask(QStringLiteral("fix")));

    QCOMPARE(adapter.modelIdForTask(QStringLiteral("fix")), settings.fixRequestProfileId());
}

void TestRuntimeSettingsAdapter::aStoreChangeAnnouncesChanged()
{
    gladocr::SettingsStore settings;
    settings.resetToDefaults();
    gladocr::RuntimeSettingsAdapter adapter(settings);

    QSignalSpy spy(&adapter, &gladllm::RuntimeSettings::changed);
    QVERIFY(spy.isValid());

    settings.setServerPath(QStringLiteral("/opt/llama-server"));
    QVERIFY(spy.count() >= 1);
}

void TestRuntimeSettingsAdapter::activationSelectsTheProfile()
{
    gladocr::SettingsStore settings;
    settings.resetToDefaults();
    gladocr::RuntimeSettingsAdapter adapter(settings);

    adapter.activateRepository(QStringLiteral("unsloth/gemma-4-E4B-it-qat-GGUF"), QStringLiteral("fix"));
    QCOMPARE(settings.fixRequestProfileId(), QStringLiteral("gemma-4-e4b"));
}

QTEST_MAIN(TestRuntimeSettingsAdapter)
#include "test_runtime_settings_adapter.moc"
