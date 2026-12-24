#include <QString>
#include <QtTest>

#include "core/ModelProfiles.h"
#include "gladllm/KnownModels.h"
#include "gladllm/ModelMemoryEstimator.h"
#include "runtime/ModelDescriptors.h"

using namespace gladocr;
using gladllm::estimateMemory;
using gladllm::KnownModels;
using gladllm::ModelDescriptor;
using gladllm::ModelMemoryBudget;
using gladllm::ModelMemoryEstimate;
using gladllm::ModelMemoryShape;
using gladllm::shapeFromCard;

class TestModelMemoryEstimatorCalibration : public QObject
{
    Q_OBJECT

private slots:
    void aFlatVisionCostDoesNotFollowTheTokenCount();
    void aDraftOfItsOwnHoldsAContext();
    void aSlidingWindowCacheHasAFixedPart();
    void everyProfileCarriesItsArchitecture();
    void theRequirementFollowsTheMeasuredNumbers();
    void aPageFillsTheImageBudgetAndACropDoesNot();
};

// A draft that is a model of its own runs in its own context: its weights,
// its KV cache and its compute buffer are all memory the card has to hold.
void TestModelMemoryEstimatorCalibration::aDraftOfItsOwnHoldsAContext()
{
    const QList<ModelProfiles::Profile> profiles = ModelProfiles::instance();
    const ModelProfiles::Profile *gemma = ModelProfiles::find(profiles, QStringLiteral("gemma-4-e4b"));
    QVERIFY(gemma);
    QVERIFY(gemma->memory.draftBytes > 0);
    QVERIFY(gemma->memory.draftKvBytesPerToken > 0);
    QVERIFY(gemma->memory.draftContextBytes > 0);

    KnownModels models;
    models.set(modelDescriptorsFromProfiles(profiles));
    const ModelDescriptor *gemmaDesc = models.find(QStringLiteral("gemma-4-e4b"));
    QVERIFY(gemmaDesc);
    const ModelMemoryShape shape = shapeFromCard(gemmaDesc->memory);
    QCOMPARE(shape.draftBytes, gemma->memory.draftBytes);

    ModelMemoryBudget budget;
    budget.ctxSize = 16384;
    budget.ubatchTokens = 512;
    const ModelMemoryEstimate e = estimateMemory(shape, budget);
    QCOMPARE(e.draftContextBytes, gemma->memory.draftContextBytes + gemma->memory.draftKvBytesPerToken * 16384);
    QCOMPARE(e.totalBytes, e.modelBytes + e.draftBytes + e.draftContextBytes + e.mmprojBytes + e.kvCacheBytes + e.computeBufferBytes + e.visionBufferBytes);
    QVERIFY(e.requiredVramBytes > e.totalBytes);

    ModelMemoryBudget bigger = budget;
    bigger.ctxSize = 32768;
    QVERIFY(estimateMemory(shape, bigger).draftContextBytes > e.draftContextBytes);
}

// A sliding-window hybrid keeps a cache that does not follow the context:
// the sliding layers get a fixed number of cells.
void TestModelMemoryEstimatorCalibration::aSlidingWindowCacheHasAFixedPart()
{
    const QList<ModelProfiles::Profile> profiles = ModelProfiles::instance();
    const ModelProfiles::Profile *gemma = ModelProfiles::find(profiles, QStringLiteral("gemma-4-12b"));
    QVERIFY(gemma);
    QVERIFY(gemma->memory.kvBytesFixed > 0);

    KnownModels models;
    models.set(modelDescriptorsFromProfiles(profiles));
    const ModelDescriptor *gemmaDesc = models.find(QStringLiteral("gemma-4-12b"));
    QVERIFY(gemmaDesc);
    const ModelMemoryShape shape = shapeFromCard(gemmaDesc->memory);
    ModelMemoryBudget budget;
    budget.ctxSize = 16384;
    const ModelMemoryEstimate e = estimateMemory(shape, budget);
    QCOMPARE(e.kvCacheBytes, 2LL * gemma->memory.nKvLayers * gemma->memory.nKvHead * gemma->memory.headDim * 2 * 16384 + gemma->memory.kvBytesFixed);

    ModelMemoryBudget smaller = budget;
    smaller.ctxSize = 8192;
    const ModelMemoryEstimate less = estimateMemory(shape, smaller);
    QCOMPARE(less.kvCacheBytes, e.kvCacheBytes - 128LL * 1024 * 1024);
}

// A projector whose cost does not follow the token count carries the whole
// working set: the gemma-4-E4B runs without flash attention, so its encoder
// holds an attention matrix over every patch of the page.
void TestModelMemoryEstimatorCalibration::aFlatVisionCostDoesNotFollowTheTokenCount()
{
    const QList<ModelProfiles::Profile> profiles = ModelProfiles::instance();
    const ModelProfiles::Profile *e4b = ModelProfiles::find(profiles, QStringLiteral("gemma-4-e4b"));
    QVERIFY(e4b);
    QVERIFY(e4b->memory.visionBufferBytes > 0);

    KnownModels models;
    models.set(modelDescriptorsFromProfiles(profiles));
    const ModelDescriptor *e4bDesc = models.find(QStringLiteral("gemma-4-e4b"));
    QVERIFY(e4bDesc);
    const ModelMemoryShape shape = shapeFromCard(e4bDesc->memory);
    ModelMemoryBudget budget;
    budget.visionTokens = 1120;
    const ModelMemoryEstimate e = estimateMemory(shape, budget);
    QCOMPARE(e.visionBufferBytes, e4b->memory.visionBufferBytes);

    ModelMemoryBudget bigger = budget;
    bigger.visionTokens = 4480;
    QCOMPARE(estimateMemory(shape, bigger).visionBufferBytes, e.visionBufferBytes);
}

void TestModelMemoryEstimatorCalibration::everyProfileCarriesItsArchitecture()
{
    const QList<ModelProfiles::Profile> profiles = ModelProfiles::instance();
    QVERIFY(!profiles.isEmpty());
    for (const ModelProfiles::Profile &profile : profiles) {
        if (profile.externalOnly)
            continue;
        QVERIFY2(profile.memory.valid, qPrintable(profile.id));
        QVERIFY(profile.memory.nEmbd > 0);
        QVERIFY(profile.memory.nLayer > 0);
        QVERIFY(profile.memory.visionBytesPerToken > 0 || profile.memory.visionBufferBytes > 0);
        QVERIFY(profile.files.mmproj.sizeBytes > 0);
    }
    const ModelProfiles::Profile *jev = ModelProfiles::find(profiles, QStringLiteral("minicpm-jev"));
    QVERIFY(jev);
    QCOMPARE(jev->memory.nKvLayers, 6);
    KnownModels models;
    models.set(modelDescriptorsFromProfiles(profiles));
    const ModelDescriptor *jevDesc = models.find(QStringLiteral("minicpm-jev"));
    QVERIFY(jevDesc);
    const ModelMemoryShape shape = shapeFromCard(jevDesc->memory);
    QCOMPARE(shape.nKvLayers, 6);
    QCOMPARE(shape.nEmbd, 2048);
}

void TestModelMemoryEstimatorCalibration::theRequirementFollowsTheMeasuredNumbers()
{
    const QList<ModelProfiles::Profile> profiles = ModelProfiles::instance();

    const ModelProfiles::Profile *jev = ModelProfiles::find(profiles, QStringLiteral("minicpm-jev"));
    QVERIFY(jev);
    KnownModels models;
    models.set(modelDescriptorsFromProfiles(profiles));
    const ModelDescriptor *jevDesc = models.find(QStringLiteral("minicpm-jev"));
    QVERIFY(jevDesc);
    ModelMemoryShape jevShape = shapeFromCard(jevDesc->memory);
    jevShape.weightsBytes = 2012021120;
    jevShape.projectorBytes = jev->files.mmproj.sizeBytes;
    jevShape.draftBytes = jev->memory.draftBytes;
    ModelMemoryBudget jevBudget;
    jevBudget.ctxSize = 16384;
    jevBudget.ubatchTokens = 512;
    jevBudget.visionTokens = ModelProfiles::visionTokensFor(*jev, QStringLiteral("decision"));
    QCOMPARE(jevBudget.visionTokens, 512);
    const ModelMemoryEstimate jevEstimate = estimateMemory(jevShape, jevBudget);
    QCOMPARE(jevEstimate.kvCacheBytes, 2LL * jev->memory.nKvLayers * jev->memory.nKvHead * jev->memory.headDim * 2 * 16384);
    QVERIFY(jevEstimate.visionBufferBytes > 0);
    QVERIFY(jevEstimate.requiredVramBytes > jevShape.weightsBytes + jevShape.projectorBytes + jevEstimate.kvCacheBytes);
    QVERIFY(jevEstimate.requiredVramBytes < 6LL * 1024 * 1024 * 1024);

    const ModelProfiles::Profile *glm = ModelProfiles::find(profiles, QStringLiteral("glm-ocr"));
    QVERIFY(glm);
    const ModelDescriptor *glmDesc = models.find(QStringLiteral("glm-ocr"));
    QVERIFY(glmDesc);
    ModelMemoryShape glmShape = shapeFromCard(glmDesc->memory);
    glmShape.weightsBytes = 950433408;
    glmShape.projectorBytes = glm->files.mmproj.sizeBytes;
    ModelMemoryBudget glmBudget;
    glmBudget.ctxSize = 16384;
    glmBudget.ubatchTokens = 512;
    glmBudget.visionTokens = ModelProfiles::visionTokensFor(*glm, QStringLiteral("layout"));
    QCOMPARE(glmBudget.visionTokens, 6144);
    const ModelMemoryEstimate glmEstimate = estimateMemory(glmShape, glmBudget);
    QVERIFY(glmEstimate.visionBufferBytes > glmEstimate.kvCacheBytes);
    QVERIFY(glmEstimate.requiredVramBytes > 4LL * 1024 * 1024 * 1024);
}

void TestModelMemoryEstimatorCalibration::aPageFillsTheImageBudgetAndACropDoesNot()
{
    const QList<ModelProfiles::Profile> profiles = ModelProfiles::instance();
    const ModelProfiles::Profile *glm = ModelProfiles::find(profiles, QStringLiteral("glm-ocr"));
    QVERIFY(glm);
    QCOMPARE(ModelProfiles::visionTokensFor(*glm, QStringLiteral("layout")), 6144);
    QCOMPARE(ModelProfiles::visionTokensFor(*glm, QStringLiteral("blockRecognition")), 456);

    const ModelProfiles::Profile *mineru = ModelProfiles::find(profiles, QStringLiteral("mineru"));
    QVERIFY(mineru);
    QCOMPARE(ModelProfiles::visionTokensFor(*mineru, QStringLiteral("layout")), mineru->memory.visionTokens);
    QVERIFY(ModelProfiles::visionTokensFor(*mineru, QStringLiteral("blockRecognition")) < mineru->memory.visionTokens);
}

QTEST_MAIN(TestModelMemoryEstimatorCalibration)
#include "test_model_memory_estimator_calibration.moc"
