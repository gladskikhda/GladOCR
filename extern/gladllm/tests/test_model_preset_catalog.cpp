#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include "gladllm/ModelDescriptor.h"
#include "gladllm/ModelPreset.h"
#include "gladllm/ModelPresetCatalog.h"

using gladllm::ModelDescriptor;
using gladllm::ModelPreset;
using gladllm::ModelPresetCatalog;
using gladllm::ModelQuantization;

namespace {

QList<ModelDescriptor> sampleDescriptors()
{
    ModelDescriptor base;
    base.id = QStringLiteral("sample-model");
    base.title = QStringLiteral("Sample Model");
    base.minBuild = QStringLiteral("b8100");
    base.license = QStringLiteral("Apache-2.0");
    base.files.repo = QStringLiteral("org/sample-model-GGUF");
    base.files.revision = QStringLiteral("0123456789abcdef0123456789abcdef01234567");
    base.files.projector.file = QStringLiteral("mmproj-sample-Q8_0.gguf");
    base.files.projector.sha256 = QString(64, QLatin1Char('a'));
    base.files.projector.sizeBytes = 1000;
    base.files.draft.file = QStringLiteral("mtp-sample.gguf");
    base.files.draft.sha256 = QString(64, QLatin1Char('b'));
    base.files.draft.sizeBytes = 500;

    ModelQuantization q8;
    q8.id = QStringLiteral("q8_0");
    q8.file = QStringLiteral("sample-Q8_0.gguf");
    q8.sha256 = QString(64, QLatin1Char('c'));
    q8.sizeBytes = 2000;
    base.files.quants.append(q8);

    ModelQuantization q4;
    q4.id = QStringLiteral("q4_k_m");
    q4.file = QStringLiteral("sample-Q4_K_M.gguf");
    q4.sha256 = QString(64, QLatin1Char('d'));
    q4.sizeBytes = 1000;
    base.files.quants.append(q4);

    return {base};
}

}  // namespace

class TestModelPresetCatalog : public QObject
{
    Q_OBJECT

private slots:
    void expandBuildsPresetsFromDescriptors();
    void mergeByUserPrecedence();
    void importToJsonRoundTrips();
    void saveThenReset();
};

void TestModelPresetCatalog::expandBuildsPresetsFromDescriptors()
{
    const QList<ModelPreset> presets = ModelPresetCatalog::expand(sampleDescriptors());
    QCOMPARE(presets.size(), 2);

    const ModelPreset &first = presets.first();
    QCOMPARE(first.modelId, QStringLiteral("sample-model"));
    QCOMPARE(first.repo, QStringLiteral("org/sample-model-GGUF"));
    QCOMPARE(first.model, QStringLiteral("sample-Q8_0.gguf"));
    QCOMPARE(first.mmproj, QStringLiteral("mmproj-sample-Q8_0.gguf"));
    QCOMPARE(first.mtp, QStringLiteral("mtp-sample.gguf"));
    QCOMPARE(first.mtpRepo, first.repo);
    QCOMPARE(first.minBuild, QStringLiteral("b8100"));
    QCOMPARE(first.license, QStringLiteral("Apache-2.0"));
}

void TestModelPresetCatalog::mergeByUserPrecedence()
{
    const QList<ModelPreset> builtIn = ModelPresetCatalog::expand(sampleDescriptors());
    QVERIFY(!builtIn.isEmpty());

    QList<ModelPreset> user;
    ModelPreset override_;
    override_.id = builtIn.last().id;
    override_.title = QStringLiteral("User-tuned Sample");
    override_.repo = QStringLiteral("user/override-repo");
    override_.model = QStringLiteral("model.gguf");
    user << override_;

    ModelPreset added;
    added.id = QStringLiteral("brand-new-preset");
    added.title = QStringLiteral("New");
    added.repo = QStringLiteral("user/new-repo");
    added.model = QStringLiteral("new.gguf");
    user << added;

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString userPath = QDir(dir.path()).filePath(QStringLiteral("catalog.json"));
    QString err;
    QVERIFY(ModelPresetCatalog::save(userPath, user, err));
    QVERIFY(err.isEmpty());

    const QList<ModelPreset> merged = ModelPresetCatalog::load(builtIn, userPath, err);
    QVERIFY(err.isEmpty());

    bool sawOverride = false;
    bool sawNew = false;
    for (const ModelPreset &p : merged) {
        if (p.id == override_.id) {
            sawOverride = true;
            QCOMPARE(p.title, QStringLiteral("User-tuned Sample"));
            QCOMPARE(p.repo, QStringLiteral("user/override-repo"));
        }
        if (p.id == added.id)
            sawNew = true;
    }
    QVERIFY(sawOverride);
    QVERIFY(sawNew);
}

void TestModelPresetCatalog::importToJsonRoundTrips()
{
    ModelPreset p;
    p.id = QStringLiteral("x/y");
    p.title = QStringLiteral("T");
    p.repo = QStringLiteral("x/y");
    p.revision = QStringLiteral("deadbeef");
    p.model = QStringLiteral("model-Q4_K_M.gguf");
    p.mmproj = QStringLiteral("mmproj.gguf");
    p.ctxSize = 4096;
    p.minBuild = QStringLiteral("b4000");
    p.license = QStringLiteral("apache-2.0");
    p.sha256.insert(QStringLiteral("model-q4_k_m.gguf"), QStringLiteral("abcdef"));

    const ModelPreset restored = ModelPreset::fromJson(p.toJson());
    QCOMPARE(restored.id, p.id);
    QCOMPARE(restored.revision, p.revision);
    QCOMPARE(restored.model, p.model);
    QCOMPARE(restored.mmproj, p.mmproj);
    QCOMPARE(restored.ctxSize, 4096);
    QCOMPARE(restored.sha256.value(QStringLiteral("model-q4_k_m.gguf")), QStringLiteral("abcdef"));
    QCOMPARE(ModelPreset::fromJson(restored.toJson()).toJson().toVariantMap(), p.toJson().toVariantMap());
}

void TestModelPresetCatalog::saveThenReset()
{
    const QList<ModelPreset> builtIn = ModelPresetCatalog::expand(sampleDescriptors());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString userPath = QDir(dir.path()).filePath(QStringLiteral("catalog.json"));

    QList<ModelPreset> presets;
    ModelPreset p;
    p.id = QStringLiteral("one");
    p.repo = QStringLiteral("org/one");
    p.model = QStringLiteral("one.gguf");
    presets << p;

    QString err;
    QVERIFY(ModelPresetCatalog::save(userPath, presets, err));
    QVERIFY(QFile::exists(userPath));

    const QList<ModelPreset> loaded = ModelPresetCatalog::load(builtIn, userPath, err);
    QVERIFY(err.isEmpty());
    bool sawSaved = false;
    for (const ModelPreset &pp : loaded)
        if (pp.id == QStringLiteral("one"))
            sawSaved = true;
    QVERIFY(sawSaved);

    QVERIFY(ModelPresetCatalog::resetUserCatalog(userPath, err));
    QVERIFY(!QFile::exists(userPath));
    err.clear();
    const QList<ModelPreset> afterReset = ModelPresetCatalog::load(builtIn, userPath, err);
    QVERIFY(err.isEmpty());
    bool hasOne = false;
    for (const ModelPreset &pp : afterReset)
        if (pp.id == QStringLiteral("one"))
            hasOne = true;
    QVERIFY(!hasOne);
}

QTEST_MAIN(TestModelPresetCatalog)
#include "test_model_preset_catalog.moc"
