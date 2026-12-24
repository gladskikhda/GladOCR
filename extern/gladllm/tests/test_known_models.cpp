#include <QtTest>

#include "gladllm/KnownModels.h"
#include "gladllm/LaunchProfile.h"
#include "gladllm/ModelDescriptor.h"

namespace {

gladllm::LaunchParameter parameter(const QString &name, int value)
{
    gladllm::LaunchParameter p;
    p.name = name;
    p.kind = gladllm::LaunchValueKind::Number;
    p.value = value;
    return p;
}

}  // namespace

class TestKnownModels : public QObject
{
    Q_OBJECT

private slots:
    void visionTokensFollowTheTaskAndTheModel();
    void defaultsAndReposAnswerWhatTheProfilesAnswer();
};

void TestKnownModels::visionTokensFollowTheTaskAndTheModel()
{
    using gladllm::ModelDescriptor;
    using gladllm::ModelTaskBinding;

    ModelDescriptor model;
    model.id = QStringLiteral("m1");
    model.memory.visionTokens = 2000;

    ModelTaskBinding page;
    page.wholePage = true;
    page.launch << parameter(QStringLiteral("image-max-tokens"), 3000);

    ModelTaskBinding crop;
    crop.launch << parameter(QStringLiteral("image-min-tokens"), 700);

    model.tasks = {{QStringLiteral("markup"), page}, {QStringLiteral("check"), crop}};

    gladllm::KnownModels models;
    models.set({model});
    QCOMPARE(models.visionTokensFor(model, QStringLiteral("markup")), 3000);
    QCOMPARE(models.visionTokensFor(model, QStringLiteral("check")), 700);

    page.launch.clear();
    crop.launch.clear();
    model.tasks = {{QStringLiteral("markup"), page}, {QStringLiteral("check"), crop}};
    models.set({model});
    QCOMPARE(models.visionTokensFor(model, QStringLiteral("markup")), 2000);
    QCOMPARE(models.visionTokensFor(model, QStringLiteral("check")), 512);

    model.memory.visionTokens = 0;
    models.set({model});
    QCOMPARE(models.visionTokensFor(model, QStringLiteral("markup")), 4096);
}

void TestKnownModels::defaultsAndReposAnswerWhatTheProfilesAnswer()
{
    using gladllm::ModelDescriptor;
    using gladllm::ModelQuantization;
    using gladllm::ModelTaskBinding;

    ModelDescriptor external;
    external.id = QStringLiteral("ext-only");
    external.title = QStringLiteral("AAA External");
    external.externalOnly = true;
    ModelTaskBinding extBinding;
    extBinding.isDefault = true;
    external.tasks.insert(QStringLiteral("t1"), extBinding);
    external.tasks.insert(QStringLiteral("ext-only-task"), extBinding);

    ModelDescriptor first;
    first.id = QStringLiteral("alpha");
    first.title = QStringLiteral("Alpha");
    first.files.repo = QStringLiteral("org/alpha-gguf");
    first.files.quants = {ModelQuantization{QStringLiteral("q4_k_xl"), QStringLiteral("alpha-UD-Q4_K_XL.gguf"), {}, 0}};
    first.tasks.insert(QStringLiteral("t1"), ModelTaskBinding{});
    first.tasks.insert(QStringLiteral("t2"), ModelTaskBinding{});

    ModelDescriptor second;
    second.id = QStringLiteral("beta");
    second.title = QStringLiteral("Beta");
    second.files.repo = QStringLiteral("org/beta-gguf");
    ModelTaskBinding defaultBinding;
    defaultBinding.isDefault = true;
    second.tasks.insert(QStringLiteral("t1"), defaultBinding);
    second.tasks.insert(QStringLiteral("t2"), ModelTaskBinding{});

    gladllm::KnownModels models;
    models.set({external, first, second});

    QCOMPARE(models.defaultIdForTask(QStringLiteral("t1")), QStringLiteral("beta"));
    QCOMPARE(models.defaultIdForTask(QStringLiteral("t2")), QStringLiteral("alpha"));
    QCOMPARE(models.defaultIdForTask(QStringLiteral("ext-only-task")), QString());
    QCOMPARE(models.defaultIdForTask(QStringLiteral("unknown")), QString());

    QCOMPARE(models.idForRepo(QStringLiteral("org/alpha-gguf")), QStringLiteral("alpha"));
    QCOMPARE(models.idForRepo(QStringLiteral("org/beta-gguf")), QStringLiteral("beta"));
    QCOMPARE(models.idForRepo(QStringLiteral("org/missing")), QString());
    QCOMPARE(models.idForRepo(QString()), QString());

    QCOMPARE(models.quantIdForFile(QStringLiteral("org/alpha-gguf"), QStringLiteral("alpha-UD-Q4_K_XL.gguf")), QStringLiteral("Q4_K_XL"));
    QCOMPARE(models.quantIdForFile(QStringLiteral("org/unknown"), QStringLiteral("model-Q4_K_M.gguf")), QStringLiteral("Q4_K_M"));
    QCOMPARE(models.quantIdForFile(QStringLiteral("org/unknown"), QStringLiteral("readme.txt")), QString());

    const QList<const ModelDescriptor *> t1Models = models.forTask(QStringLiteral("t1"));
    QCOMPARE(t1Models.size(), 3);
    QCOMPARE(t1Models.at(0)->id, QStringLiteral("ext-only"));
    QCOMPARE(t1Models.at(1)->id, QStringLiteral("beta"));
    QCOMPARE(t1Models.at(2)->id, QStringLiteral("alpha"));
}

QTEST_MAIN(TestKnownModels)
#include "test_known_models.moc"
