#include <QtTest>

#include "core/ConnectionRole.h"
#include "core/ModelProfiles.h"
#include "gladllm/KnownModels.h"
#include "gladllm/ModelCatalog.h"
#include "runtime/ModelDescriptors.h"

class TestModelDescriptors : public QObject
{
    Q_OBJECT

private slots:
    void theBridgeAnswersWhatTheProfilesAnswer();
};

void TestModelDescriptors::theBridgeAnswersWhatTheProfilesAnswer()
{
    const QList<gladocr::ModelProfiles::Profile> profiles = gladocr::ModelProfiles::instance();
    QVERIFY(!profiles.isEmpty());

    gladllm::KnownModels models;
    models.set(gladocr::modelDescriptorsFromProfiles(profiles));

    QCOMPARE(models.quantIdForFile(QStringLiteral("unsloth/gemma-4-12B-it-qat-GGUF"), QStringLiteral("gemma-4-12B-it-qat-UD-Q4_K_XL.gguf")), QStringLiteral("Q4_K_XL"));
    QCOMPARE(gladllm::ModelCatalog::quantizationForFile(models, QStringLiteral("unsloth/gemma-4-12B-it-qat-GGUF"), QStringLiteral("gemma-4-12B-it-qat-UD-Q4_K_XL.gguf")), QStringLiteral("Q4_K_XL"));
    QCOMPARE(gladllm::ModelCatalog::quantizationForFile(models, QStringLiteral("unsloth/gemma-4-12B-it-qat-GGUF"), QStringLiteral("other.gguf")), QString());
    QCOMPARE(gladllm::ModelCatalog::quantizationForFile(models, QStringLiteral("org/unknown"), QStringLiteral("model-Q4_K_M.gguf")), QStringLiteral("Q4_K_M"));

    for (const QString &task : gladocr::connectionRoleIds()) {
        QCOMPARE(models.defaultIdForTask(task), gladocr::ModelProfiles::defaultIdForRole(profiles, task));
        for (const gladocr::ModelProfiles::Profile &profile : profiles) {
            const gladllm::ModelDescriptor *descriptor = models.find(profile.id);
            QVERIFY(descriptor);
            QCOMPARE(models.visionTokensFor(*descriptor, task), gladocr::ModelProfiles::visionTokensFor(profile, task));
            QCOMPARE(descriptor->provenance, gladocr::ModelProfiles::provenanceLine(profile));
        }
    }

    const gladllm::ModelTaskBinding *mineruLayout = models.binding(QStringLiteral("mineru"), QStringLiteral("layout"));
    QVERIFY(mineruLayout);
    QVERIFY(mineruLayout->fullVisionBudget);
    QCOMPARE(mineruLayout->appFields.value(QStringLiteral("parser")).toString(), QStringLiteral("mineru-layout"));

    const gladllm::ModelTaskBinding *mineruBlock = models.binding(QStringLiteral("mineru"), QStringLiteral("blockRecognition"));
    QVERIFY(mineruBlock);
    QVERIFY(!mineruBlock->fullVisionBudget);
    QCOMPARE(mineruBlock->appFields.value(QStringLiteral("parser")).toString(), QStringLiteral("raw"));
}

QTEST_MAIN(TestModelDescriptors)
#include "test_model_descriptors.moc"
