#include <QSignalSpy>
#include <QtTest>

#include "FakeRuntimeSettings.h"

class TestFakeSettings : public QObject
{
    Q_OBJECT

private slots:
    void serverPathRoundTrips();
    void isManagedTaskTracksManagedTasks();
    void touchEmitsChanged();
    void activateRepositoryAndSaveRecordCalls();
};

void TestFakeSettings::serverPathRoundTrips()
{
    FakeRuntimeSettings fake;
    QVERIFY(fake.serverPath().isEmpty());

    fake.setServerPath(QStringLiteral("/opt/bin/llama-server"));
    QCOMPARE(fake.serverPath(), QStringLiteral("/opt/bin/llama-server"));
    QCOMPARE(fake.serverPath_, QStringLiteral("/opt/bin/llama-server"));
}

void TestFakeSettings::isManagedTaskTracksManagedTasks()
{
    FakeRuntimeSettings fake;
    QVERIFY(!fake.isManagedTask(QStringLiteral("translate")));

    fake.managedTasks_ = {QStringLiteral("translate")};
    QVERIFY(fake.isManagedTask(QStringLiteral("translate")));
    QVERIFY(!fake.isManagedTask(QStringLiteral("summarize")));
    QCOMPARE(fake.managedTasks(), QStringList{QStringLiteral("translate")});
}

void TestFakeSettings::touchEmitsChanged()
{
    FakeRuntimeSettings fake;
    QSignalSpy spy(&fake, &gladllm::RuntimeSettings::changed);
    QVERIFY(spy.isValid());

    fake.touch();
    QCOMPARE(spy.count(), 1);
}

void TestFakeSettings::activateRepositoryAndSaveRecordCalls()
{
    FakeRuntimeSettings fake;
    QCOMPARE(fake.saveCount_, 0);

    fake.activateRepository(QStringLiteral("org/model-gguf"), QStringLiteral("translate"));
    QCOMPARE(fake.activatedRepository_.first, QStringLiteral("org/model-gguf"));
    QCOMPARE(fake.activatedRepository_.second, QStringLiteral("translate"));

    fake.save();
    fake.save();
    QCOMPARE(fake.saveCount_, 2);
}

QTEST_MAIN(TestFakeSettings)
#include "test_fake_settings.moc"
