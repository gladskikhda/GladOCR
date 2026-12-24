#include <QLockFile>
#include <QTemporaryDir>
#include <QtTest>

#include "gladllm/HostInfo.h"
#include "gladllm/SingleInstanceGuard.h"

class TestHostInfo : public QObject
{
    Q_OBJECT

private slots:
    void cleanup()
    {
        gladllm::setApplicationName(QString());
        gladllm::setManagedAlias(QString());
    }

    void defaultsAreEmptyAndLocal();
    void managedAliasRoundTripsAndFallsBack();
    void applicationNameReachesTheLockMessage();
};

void TestHostInfo::defaultsAreEmptyAndLocal()
{
    QVERIFY(gladllm::applicationName().isEmpty());
    QCOMPARE(gladllm::managedAlias(), QStringLiteral("local"));
}

void TestHostInfo::managedAliasRoundTripsAndFallsBack()
{
    gladllm::setManagedAlias(QStringLiteral("custom-alias"));
    QCOMPARE(gladllm::managedAlias(), QStringLiteral("custom-alias"));

    gladllm::setManagedAlias(QString());
    QCOMPARE(gladllm::managedAlias(), QStringLiteral("local"));
}

void TestHostInfo::applicationNameReachesTheLockMessage()
{
    gladllm::setApplicationName(QStringLiteral("GladOCR"));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QLockFile holder(dir.filePath(QStringLiteral("instance.lock")));
    QVERIFY(holder.tryLock(0));

    gladllm::SingleInstanceGuard second(dir.filePath(QStringLiteral("instance.lock")));
    QString error;
    QVERIFY(!second.tryAcquire(error));
    QVERIFY2(error.contains(QStringLiteral("GladOCR")), qPrintable(error));

    gladllm::setApplicationName(QStringLiteral("OtherHost"));
    QVERIFY(!second.tryAcquire(error));
    QVERIFY2(error.contains(QStringLiteral("OtherHost")), qPrintable(error));
}

QTEST_MAIN(TestHostInfo)
#include "test_host_info.moc"
