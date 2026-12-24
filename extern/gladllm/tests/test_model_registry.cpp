#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

#include "gladllm/ModelRegistry.h"
#include "gladllm/TaskRegistry.h"

using gladllm::ModelEntry;
using gladllm::ModelOrigin;
using gladllm::ModelRegistry;
using gladllm::TaskRegistry;

class TestModelRegistry : public QObject
{
    Q_OBJECT

private slots:
    void anEntryKeepsTheFieldsItDoesNotKnow();
};

void TestModelRegistry::anEntryKeepsTheFieldsItDoesNotKnow()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString modelDir = QDir(dir.path()).filePath(QStringLiteral("org__model"));
    QVERIFY(QDir().mkpath(modelDir));
    const QString modelPath = QDir(modelDir).filePath(QStringLiteral("model-Q4_K_M.gguf"));
    {
        QFile f(modelPath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        QVERIFY(f.write("GGUF") == 4);
    }

    TaskRegistry tasks;
    tasks.registerTask(QStringLiteral("layout"), QStringLiteral("Markup"));
    tasks.registerTask(QStringLiteral("blockRecognition"), QStringLiteral("Block recognition"), {QStringLiteral("check")});

    ModelEntry entry;
    entry.id = QStringLiteral("org__model_Q4_K_M");
    entry.title = QStringLiteral("Model");
    entry.repo = QStringLiteral("org/model");
    entry.repoId = QStringLiteral("org/model");
    entry.dir = modelDir;
    entry.modelPath = modelPath;
    entry.origin = ModelOrigin::Managed;
    entry.quantization = QStringLiteral("Q4_K_M");
    entry.addedAt = QStringLiteral("2026-12-24T00:00:00Z");
    entry.tasks = {QStringLiteral("layout")};
    entry.appFields = QJsonObject{{QStringLiteral("parser"), QStringLiteral("mineru-layout")}};

    QString err;
    QVERIFY2(ModelRegistry::save(tasks, dir.path(), {entry}, err), qPrintable(err));

    QFile indexFile(ModelRegistry::indexPathFor(dir.path()));
    QVERIFY(indexFile.open(QIODevice::ReadOnly));
    const QJsonDocument doc = QJsonDocument::fromJson(indexFile.readAll());
    indexFile.close();
    QVERIFY(doc.isObject());
    const QJsonArray models = doc.object().value(QStringLiteral("models")).toArray();
    QCOMPARE(models.size(), 1);
    QCOMPARE(models.first().toObject().value(QStringLiteral("parser")).toString(), QStringLiteral("mineru-layout"));

    bool rebuilt = false;
    err.clear();
    const QList<ModelEntry> reloaded = ModelRegistry::load(tasks, dir.path(), rebuilt, err);
    QVERIFY2(err.isEmpty(), qPrintable(err));
    QVERIFY(!rebuilt);
    QCOMPARE(reloaded.size(), 1);
    QCOMPARE(reloaded.first().appFields.value(QStringLiteral("parser")).toString(), QStringLiteral("mineru-layout"));
}

QTEST_MAIN(TestModelRegistry)
#include "test_model_registry.moc"
