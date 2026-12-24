#include <QDir>
#include <QFile>
#include <QSet>
#include <QTemporaryDir>
#include <QTest>

#include <QAbstractItemModelTester>

#include "FakeRuntimeSettings.h"
#include "gladllm/KnownModels.h"
#include "gladllm/LaunchParametersModel.h"
#include "gladllm/LaunchProfile.h"
#include "gladllm/LaunchProfileStore.h"
#include "gladllm/ModelDescriptor.h"
#include "gladllm/RuntimePaths.h"

using gladllm::KnownModels;
using gladllm::LaunchParameter;
using gladllm::LaunchParametersModel;
using gladllm::LaunchProfile;
using gladllm::LaunchProfileStore;
using gladllm::LaunchValueKind;
using gladllm::ModelDescriptor;
using gladllm::ModelTaskBinding;
using gladllm::RuntimePaths;

namespace {

constexpr const char *kPresetsJson = R"({
    "schemaVersion": 1,
    "policy": { "parameters": [
        { "order": 1, "name": "parallel", "value": 1 },
        { "order": 2, "name": "no-warmup" }
    ] },
    "profiles": [
        { "id": "metal", "name": "Metal", "os": "macos", "backend": "metal",
          "parameters": [
              { "order": 1, "name": "ctx-size", "value": 16384 },
              { "order": 2, "name": "flash-attn", "value": "off" }
          ] },
        { "id": "cuda", "name": "CUDA", "os": "win", "backend": "cuda",
          "parameters": [
              { "order": 1, "name": "ctx-size", "value": 8192 }
          ] },
        { "id": "vulkan", "name": "Vulkan", "os": "win", "backend": "vulkan",
          "parameters": [
              { "order": 1, "name": "ctx-size", "value": 8192 }
          ] },
        { "id": "cpu", "name": "CPU", "backend": "cpu",
          "parameters": [
              { "order": 1, "name": "ctx-size", "value": 8192 }
          ] }
    ]
})";

constexpr const char *kEmptyCatalog = R"({ "schemaVersion": 1, "profiles": [] })";

constexpr const char *kLayeredPresetsJson = R"({
    "schemaVersion": 1,
    "policy": { "parameters": [
        { "order": 1, "name": "parallel", "value": 1 },
        { "order": 2, "name": "no-warmup" }
    ] },
    "profiles": [
        { "id": "cpu", "name": "CPU", "backend": "cpu",
          "parameters": [
              { "order": 1, "name": "ctx-size", "value": 16384 },
              { "order": 2, "name": "flash-attn", "value": "off" }
          ] }
    ]
})";

LaunchParameter numberParam(int order, const QString &name, double value)
{
    LaunchParameter p;
    p.order = order;
    p.name = name;
    p.kind = LaunchValueKind::Number;
    p.value = value;
    return p;
}

LaunchParameter stringParam(int order, const QString &name, const QString &value)
{
    LaunchParameter p;
    p.order = order;
    p.name = name;
    p.kind = LaunchValueKind::Text;
    p.value = value;
    return p;
}

ModelDescriptor unlimitedDescriptor()
{
    ModelDescriptor d;
    d.id = QStringLiteral("unlimited-ocr");
    d.title = QStringLiteral("Unlimited-OCR");
    ModelTaskBinding b;
    b.launch = {
        numberParam(1, QStringLiteral("ctx-size"), 16384),
        numberParam(2, QStringLiteral("image-min-tokens"), 456),
        stringParam(3, QStringLiteral("dry-sequence-breaker"), QStringLiteral("none")),
    };
    d.tasks.insert(QStringLiteral("blockRecognition"), b);
    return d;
}

ModelDescriptor lfmDescriptor()
{
    ModelDescriptor d;
    d.id = QStringLiteral("lfm25-vl-3b");
    d.title = QStringLiteral("LFM2.5-VL-3B");
    ModelTaskBinding b;
    b.launch = {numberParam(1, QStringLiteral("ctx-size"), 16384)};
    d.tasks.insert(QStringLiteral("blockRecognition"), b);
    return d;
}

ModelDescriptor checkDescriptor()
{
    ModelDescriptor d;
    d.id = QStringLiteral("qwen3.5-4b");
    d.title = QStringLiteral("Qwen3.5-4B");
    ModelTaskBinding b;
    b.launch = {
        numberParam(1, QStringLiteral("ctx-size"), 8192),
        stringParam(2, QStringLiteral("cache-type-k"), QStringLiteral("q8_0")),
    };
    d.tasks.insert(QStringLiteral("blockRecognition"), b);
    return d;
}

ModelDescriptor decisionDescriptor()
{
    ModelDescriptor d;
    d.id = QStringLiteral("sample-decision");
    d.title = QStringLiteral("Sample decision model");
    ModelTaskBinding b;
    b.launch = {numberParam(1, QStringLiteral("ctx-size"), 8192)};
    d.tasks.insert(QStringLiteral("decision"), b);
    return d;
}

QString writeProfileFile(const QTemporaryDir &dir, const QString &name, const QByteArray &json)
{
    const QString path = QDir(dir.path()).filePath(name);
    QFile f(path);
    if (f.open(QIODevice::WriteOnly))
        f.write(json);
    return path;
}

}  // namespace

class TestLaunchProfile : public QObject
{
    Q_OBJECT

private slots:
    void storeResolvesAndAutoSwitches()
    {
        QTemporaryDir dir;
        const QString presetsPath = writeProfileFile(dir, QStringLiteral("presets.json"), kPresetsJson);

        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = QDir(dir.path()).filePath(QStringLiteral("models"));
        KnownModels models;
        LaunchProfileStore store(settings, models, presetsPath);
        QAbstractItemModelTester tester(store.draftModel(), QAbstractItemModelTester::FailureReportingMode::Fatal);
        const QSet<QString> everyDetectedBackend{QStringLiteral("metal"), QStringLiteral("cpu"), QStringLiteral("cuda"), QStringLiteral("vulkan")};
        const QString initialId = store.activeProfileId();
        QVERIFY(everyDetectedBackend.contains(initialId));

        settings.runtimeBackend_ = QStringLiteral("cpu");
        settings.touch();
        QCOMPARE(store.activeProfileId(), QStringLiteral("cpu"));
        QCOMPARE(settings.launchProfileId(), QStringLiteral("cpu"));

        settings.runtimeBackend_ = QStringLiteral("metal");
        settings.touch();
        QCOMPARE(store.activeProfileId(), QStringLiteral("metal"));
        QCOMPARE(settings.launchProfileId(), QStringLiteral("metal"));

        settings.runtimeBackend_ = QStringLiteral("rocm");
        settings.touch();
        QCOMPARE(store.activeProfileId(), QStringLiteral("metal"));
    }

    void draftFollowsTheResolvedProfile()
    {
        QTemporaryDir dir;
        const QString presetsPath = writeProfileFile(dir, QStringLiteral("presets.json"), kPresetsJson);

        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = QDir(dir.path()).filePath(QStringLiteral("models"));
        KnownModels models;
        LaunchProfileStore store(settings, models, presetsPath);
        QAbstractItemModelTester tester(store.draftModel(), QAbstractItemModelTester::FailureReportingMode::Fatal);
        const QSet<QString> everyDetectedBackend{QStringLiteral("metal"), QStringLiteral("cpu"), QStringLiteral("cuda"), QStringLiteral("vulkan")};
        QVERIFY(everyDetectedBackend.contains(store.draftProfileId()));

        settings.runtimeBackend_ = QStringLiteral("cpu");
        settings.touch();
        QCOMPARE(store.draftProfileId(), QStringLiteral("cpu"));
        settings.runtimeBackend_ = QStringLiteral("metal");
        settings.touch();
        QCOMPARE(store.draftProfileId(), QStringLiteral("metal"));
    }

    void storeDraftSaveLoad()
    {
        QTemporaryDir dir;
        const QString presetsPath = writeProfileFile(dir, QStringLiteral("presets.json"), kPresetsJson);

        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = QDir(dir.path()).filePath(QStringLiteral("models"));
        settings.runtimeBackend_ = QStringLiteral("cpu");
        KnownModels models;
        LaunchProfileStore store(settings, models, presetsPath);
        QAbstractItemModelTester tester(store.draftModel(), QAbstractItemModelTester::FailureReportingMode::Fatal);
        QCOMPARE(store.activeProfileId(), QStringLiteral("cpu"));
        QCOMPARE(store.draftModel()->rowCount(), 1);
        QCOMPARE(store.draftModel()->data(store.draftModel()->index(0), LaunchParametersModel::NameRole), QStringLiteral("ctx-size"));
        QCOMPARE(store.draftModel()->data(store.draftModel()->index(0), LaunchParametersModel::ValueTextRole), QStringLiteral("8192"));

        QVERIFY(store.setDraftValue(0, QStringLiteral("4096")));
        QCOMPARE(store.activeProfile().find(QStringLiteral("ctx-size"))->value.toDouble(), 8192.0);
        QVERIFY(!store.hasUserProfile());

        store.saveDraft();
        QVERIFY(store.hasUserProfile());
        QCOMPARE(store.activeProfile().find(QStringLiteral("ctx-size"))->value.toDouble(), 4096.0);
        QCOMPARE(settings.launchProfileId(), QStringLiteral("cpu"));

        LaunchProfileStore store2(settings, models, presetsPath);
        QCOMPARE(store2.activeProfile().find(QStringLiteral("ctx-size"))->value.toDouble(), 4096.0);

        store2.loadDefaultDraft();
        store2.saveDraft();
        QVERIFY(!store2.hasUserProfile());
        QCOMPARE(store2.activeProfile().find(QStringLiteral("ctx-size"))->value.toDouble(), 8192.0);
    }

    void modelParametersDoNotLeakBetweenModels()
    {
        QTemporaryDir dir;
        const QString presetsPath = writeProfileFile(dir, QStringLiteral("presets.json"), kLayeredPresetsJson);

        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = QDir(dir.path()).filePath(QStringLiteral("modelsDir"));
        settings.runtimeBackend_ = QStringLiteral("cpu");

        KnownModels models;
        models.set({unlimitedDescriptor(), lfmDescriptor()});
        LaunchProfileStore store(settings, models, presetsPath);

        const LaunchProfile unlimited = store.activeProfile(QStringLiteral("unlimited-ocr"), QStringLiteral("blockRecognition"));
        QVERIFY(unlimited.find(QStringLiteral("image-min-tokens")) != nullptr);
        QVERIFY(unlimited.find(QStringLiteral("dry-sequence-breaker")) != nullptr);
        QCOMPARE(unlimited.find(QStringLiteral("image-min-tokens"))->value.toDouble(), 456.0);

        const LaunchProfile lfm = store.activeProfile(QStringLiteral("lfm25-vl-3b"), QStringLiteral("blockRecognition"));
        QVERIFY(lfm.find(QStringLiteral("image-min-tokens")) == nullptr);
        QVERIFY(lfm.find(QStringLiteral("dry-sequence-breaker")) == nullptr);
        QVERIFY(lfm.find(QStringLiteral("ctx-size")) != nullptr);
        QVERIFY(lfm.find(QStringLiteral("flash-attn")) != nullptr);
        QVERIFY(lfm.find(QStringLiteral("parallel")) != nullptr);

        const LaunchProfile unknown = store.activeProfile(QStringLiteral("some-other-model"), QStringLiteral("blockRecognition"));
        QVERIFY(unknown.find(QStringLiteral("ctx-size")) != nullptr);
        QCOMPARE(unknown.find(QStringLiteral("ctx-size"))->value.toDouble(), 16384.0);
        QVERIFY(unknown.find(QStringLiteral("parallel")) != nullptr);
        QVERIFY(unknown.find(QStringLiteral("flash-attn")) != nullptr);
        QVERIFY(unknown.find(QStringLiteral("image-min-tokens")) == nullptr);
    }

    void modelParametersArePerRole()
    {
        QTemporaryDir dir;
        const QString presetsPath = writeProfileFile(dir, QStringLiteral("presets.json"), kLayeredPresetsJson);

        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = QDir(dir.path()).filePath(QStringLiteral("modelsDir"));
        settings.runtimeBackend_ = QStringLiteral("cpu");

        KnownModels models;
        models.set({checkDescriptor()});
        LaunchProfileStore store(settings, models, presetsPath);

        const LaunchProfile check = store.activeProfile(QStringLiteral("qwen3.5-4b"), QStringLiteral("blockRecognition"));
        QCOMPARE(check.find(QStringLiteral("cache-type-k"))->value.toString(), QStringLiteral("q8_0"));
        QCOMPARE(check.find(QStringLiteral("ctx-size"))->value.toDouble(), 8192.0);

        const LaunchProfile fix = store.activeProfile(QStringLiteral("qwen3.5-4b"), QStringLiteral("fix"));
        QVERIFY(fix.find(QStringLiteral("cache-type-k")) == nullptr);
        QVERIFY(fix.find(QStringLiteral("cache_prompt")) == nullptr);
        QCOMPARE(fix.find(QStringLiteral("ctx-size"))->value.toDouble(), 16384.0);

        settings.modelRecipeId_ = QStringLiteral("qwen3.5-4b");
        settings.modelIdForTask_.insert(QStringLiteral("blockRecognition"), QStringLiteral("qwen3.5-4b"));
        QVERIFY(!store.modelProfileMissing());
        QVERIFY(!store.modelProfileMissingForRole(QStringLiteral("blockRecognition")));
        settings.modelRecipeId_ = QStringLiteral("some-hand-picked-gguf");
        settings.modelIdForTask_.insert(QStringLiteral("blockRecognition"), QStringLiteral("some-hand-picked-gguf"));
        QVERIFY(store.modelProfileMissing());
        QVERIFY(store.modelProfileMissingForRole(QStringLiteral("blockRecognition")));
    }

    void decisionModelLayerComposesPerRole()
    {
        QTemporaryDir dir;
        const QString presetsPath = writeProfileFile(dir, QStringLiteral("presets.json"), kLayeredPresetsJson);

        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = QDir(dir.path()).filePath(QStringLiteral("modelsDir"));
        settings.runtimeBackend_ = QStringLiteral("cpu");

        KnownModels models;
        models.set({decisionDescriptor()});
        LaunchProfileStore store(settings, models, presetsPath);

        const LaunchProfile decision = store.activeProfile(QStringLiteral("sample-decision"), QStringLiteral("decision"));
        QCOMPARE(decision.find(QStringLiteral("ctx-size"))->value.toDouble(), 8192.0);

        const LaunchProfile fix = store.activeProfile(QStringLiteral("sample-decision"), QStringLiteral("fix"));
        QCOMPARE(fix.find(QStringLiteral("ctx-size"))->value.toDouble(), 16384.0);
    }

    void modelProfileMissingIsReported()
    {
        QTemporaryDir dir;
        const QString presetsPath = writeProfileFile(dir, QStringLiteral("presets.json"), kLayeredPresetsJson);

        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = QDir(dir.path()).filePath(QStringLiteral("modelsDir"));
        KnownModels models;
        LaunchProfileStore store(settings, models, presetsPath);

        QVERIFY(store.modelProfileMissing());

        models.set({unlimitedDescriptor()});

        settings.modelRecipeId_ = QStringLiteral("unlimited-ocr");
        QVERIFY(!store.modelProfileMissing());
        QVERIFY(store.modelProfileMissingForRole(QStringLiteral("decision")));

        settings.modelRecipeId_ = QStringLiteral("some-other-model");
        QVERIFY(store.modelProfileMissing());
    }

    void staleUserCopyIsDroppedWholesale()
    {
        QTemporaryDir dir;
        const QString presetsPath = writeProfileFile(dir, QStringLiteral("presets.json"), kLayeredPresetsJson);
        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = QDir(dir.path()).filePath(QStringLiteral("models"));
        settings.runtimeBackend_ = QStringLiteral("cpu");

        const QDir profilesDir = RuntimePaths(settings.runtimeRootDir(), settings.runtimeModelsDir()).profilesDir();
        QVERIFY(QDir().mkpath(profilesDir.path()));
        const QString userPath = profilesDir.filePath(QStringLiteral("serverLaunch.json"));
        QFile user(userPath);
        QVERIFY(user.open(QIODevice::WriteOnly));
        user.write(QByteArrayLiteral("{\"schemaVersion\":1,\"profiles\":[{\"id\":\"cpu\",\"parameters\":["
                                     "{\"order\":1,\"name\":\"ctx-size\",\"value\":8192},"
                                     "{\"order\":2,\"name\":\"n-predict\",\"value\":4096},"
                                     "{\"order\":3,\"name\":\"flash-attn\",\"value\":\"off\"},"
                                     "{\"order\":4,\"name\":\"image-min-tokens\",\"value\":456}]}]}"));
        user.close();

        KnownModels models;
        LaunchProfileStore store(settings, models, presetsPath);

        QVERIFY(!store.hasUserProfile());
        const QAbstractListModel *draft = store.draftModel();
        QCOMPARE(draft->rowCount(), 2);
        QCOMPARE(draft->data(draft->index(0), LaunchParametersModel::NameRole), QStringLiteral("ctx-size"));
        QCOMPARE(draft->data(draft->index(0), LaunchParametersModel::ValueTextRole), QStringLiteral("16384"));
        QCOMPARE(draft->data(draft->index(1), LaunchParametersModel::NameRole), QStringLiteral("flash-attn"));

        const LaunchProfile active = store.activeProfile();
        QCOMPARE(active.find(QStringLiteral("ctx-size"))->value.toDouble(), 16384.0);
        QVERIFY(active.find(QStringLiteral("parallel")) != nullptr);
        QCOMPARE(draft->data(draft->index(0), LaunchParametersModel::NameRole), QStringLiteral("ctx-size"));
    }

    void policyLayerIsSharedAndOutOfTheTable()
    {
        QTemporaryDir dir;
        const QString presetsPath = writeProfileFile(dir, QStringLiteral("presets.json"), kLayeredPresetsJson);

        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = QDir(dir.path()).filePath(QStringLiteral("models"));
        settings.runtimeBackend_ = QStringLiteral("cpu");
        KnownModels models;
        LaunchProfileStore store(settings, models, presetsPath);
        QAbstractItemModelTester tester(store.draftModel(), QAbstractItemModelTester::FailureReportingMode::Fatal);

        const QAbstractListModel *model = store.draftModel();
        QCOMPARE(model->rowCount(), 2);
        QCOMPARE(model->data(model->index(0), LaunchParametersModel::NameRole), QStringLiteral("ctx-size"));
        QCOMPARE(model->data(model->index(1), LaunchParametersModel::NameRole), QStringLiteral("flash-attn"));

        QVERIFY(store.setDraftValue(0, QStringLiteral("4096")));

        QVERIFY(store.activeProfile().find(QStringLiteral("parallel")) != nullptr);
        QVERIFY(store.activeProfile().find(QStringLiteral("no-warmup")) != nullptr);
        settings.runtimeBackend_ = QStringLiteral("cpu");
        settings.touch();
        QVERIFY(store.activeProfile().find(QStringLiteral("parallel")) != nullptr);
        settings.runtimeBackend_ = QStringLiteral("metal");
        settings.touch();
        QVERIFY(store.activeProfile().find(QStringLiteral("parallel")) != nullptr);
    }

    void emptyCatalogStillWorks()
    {
        QTemporaryDir dir;
        const QString presetsPath = writeProfileFile(dir, QStringLiteral("presets.json"), kEmptyCatalog);

        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = QDir(dir.path()).filePath(QStringLiteral("models"));
        KnownModels models;
        LaunchProfileStore store(settings, models, presetsPath);
        QAbstractItemModelTester tester(store.draftModel(), QAbstractItemModelTester::FailureReportingMode::Fatal);
        QVERIFY(store.activeProfileId().isEmpty());
        QVERIFY(store.activeProfile().parameters.isEmpty());
        QVERIFY(store.draftModel()->rowCount() == 0);
        store.saveDraft();
        QVERIFY(!store.hasUserProfile());
        QVERIFY(store.activeProfile().parameters.isEmpty());
    }
};

QTEST_MAIN(TestLaunchProfile)
#include "test_launch_profile.moc"
