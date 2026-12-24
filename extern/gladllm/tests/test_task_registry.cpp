#include <QTest>

#include "gladllm/TaskRegistry.h"

using gladllm::TaskRegistry;

class TestTaskRegistry : public QObject
{
    Q_OBJECT

private slots:
    void aFormerNameResolvesToItsTask();
};

void TestTaskRegistry::aFormerNameResolvesToItsTask()
{
    TaskRegistry tasks;
    tasks.registerTask(QStringLiteral("layout"), QStringLiteral("Markup"));
    tasks.registerTask(QStringLiteral("blockRecognition"), QStringLiteral("Block recognition"), {QStringLiteral("check")});
    tasks.registerTask(QStringLiteral("decision"), QStringLiteral("Verification"));
    tasks.setDefaultTask(QStringLiteral("blockRecognition"));

    QCOMPARE(tasks.taskIds(), QStringList({QStringLiteral("layout"), QStringLiteral("blockRecognition"), QStringLiteral("decision")}));
    QCOMPARE(tasks.displayName(QStringLiteral("blockRecognition")), QStringLiteral("Block recognition"));
    QVERIFY(tasks.contains(QStringLiteral("layout")));
    QVERIFY(!tasks.contains(QStringLiteral("check")));
    QCOMPARE(tasks.canonical(QStringLiteral("check")), QStringLiteral("blockRecognition"));
    QCOMPARE(tasks.canonical(QStringLiteral("blockRecognition")), QStringLiteral("blockRecognition"));
    QVERIFY(tasks.canonical(QStringLiteral("unknown")).isEmpty());
    QCOMPARE(tasks.defaultTask(), QStringLiteral("blockRecognition"));
}

QTEST_MAIN(TestTaskRegistry)
#include "test_task_registry.moc"
