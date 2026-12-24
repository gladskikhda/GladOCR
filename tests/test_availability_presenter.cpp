#include <QImage>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "app/AvailabilityPresenter.h"
#include "app/BlockWorkList.h"
#include "app/DocumentModel.h"
#include "app/PageListModel.h"
#include "app/VerificationPromptStore.h"
#include "config/RequestProfileStore.h"
#include "config/SettingsStore.h"
#include "gladllm/KnownModels.h"
#include "gladllm/LaunchProfileStore.h"
#include "gladllm/RuntimeController.h"
#include "gladllm/TaskRegistry.h"
#include "runtime/RuntimeHost.h"
#include "runtime/RuntimeSettingsAdapter.h"
#include "testsettings.h"

using namespace gladocr;
using gladllm::KnownModels;
using gladllm::LaunchProfileStore;
using gladllm::RuntimeController;
using gladllm::TaskRegistry;

namespace {

// A block without text: the markup pass writes it and the reader takes it.
BoundingBox markupBox(const QString &label)
{
    BoundingBox box;
    box.label = label;
    return box;
}

// The presenter and the dependencies it reads. The runtime paths point inside
// the test's own directory, so the test never touches the user's profiles.
class AvailabilityFixture
{
public:
    explicit AvailabilityFixture(const QTemporaryDir &dir)
    {
        m_settings = std::make_unique<SettingsStore>();
        m_settings->setRuntimeRootDir(dir.filePath(QStringLiteral("runtime")));
        m_settings->setRuntimeModelsDir(dir.filePath(QStringLiteral("models")));
        m_runtimeSettings = std::make_unique<RuntimeSettingsAdapter>(*m_settings);
        registerTasks(m_tasks);
        m_launchProfiles = std::make_unique<LaunchProfileStore>(*m_runtimeSettings, m_models);
        m_checkProfiles = std::make_unique<RequestProfileStore>(*m_settings, ConnectionRole::BlockRecognition);
        m_runtime = std::make_unique<RuntimeController>(*m_runtimeSettings, *m_launchProfiles, m_tasks, m_models);
        m_verification = std::make_unique<VerificationPromptStore>(*m_settings);
        m_document = std::make_unique<DocumentModel>();
        m_pageModel = std::make_unique<PageListModel>();
        m_workList = std::make_unique<BlockWorkList>(BlockWorkList::Deps{*m_document, *m_verification, *m_checkProfiles});
        m_presenter = std::make_unique<AvailabilityPresenter>(AvailabilityPresenter::Deps{*m_document,
                                                                                          *m_pageModel,
                                                                                          *m_workList,
                                                                                          *m_runtime,
                                                                                          *m_verification,
                                                                                          [this] { return m_currentPage; },
                                                                                          [] { return false; },
                                                                                          [] { return false; },
                                                                                          [] { return false; },
                                                                                          [] { return false; }},
                                                              nullptr);
    }

    AvailabilityPresenter &presenter() { return *m_presenter; }
    PageListModel &pageModel() { return *m_pageModel; }
    DocumentModel &document() { return *m_document; }
    VerificationPromptStore &verification() { return *m_verification; }
    void setCurrentPage(int index) { m_currentPage = index; }

private:
    std::unique_ptr<SettingsStore> m_settings;
    std::unique_ptr<RuntimeSettingsAdapter> m_runtimeSettings;
    KnownModels m_models;
    TaskRegistry m_tasks;
    std::unique_ptr<LaunchProfileStore> m_launchProfiles;
    std::unique_ptr<RequestProfileStore> m_checkProfiles;
    std::unique_ptr<RuntimeController> m_runtime;
    std::unique_ptr<VerificationPromptStore> m_verification;
    std::unique_ptr<DocumentModel> m_document;
    std::unique_ptr<PageListModel> m_pageModel;
    std::unique_ptr<BlockWorkList> m_workList;
    std::unique_ptr<AvailabilityPresenter> m_presenter;
    int m_currentPage = 0;
};

}  // namespace

// The availability presenter: the flags the toolbar's buttons read and the
// announcement when one of them flips.
class TestAvailabilityPresenter : public QObject
{
    Q_OBJECT

private:
    // Must precede any SettingsStore created by the tests (see the header).
    TestSettingsIsolation m_settingsIsolation;
    QTemporaryDir m_dir;

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("gladocr_test"));
        QCoreApplication::setApplicationName(QStringLiteral("test_availability_presenter"));

        QImage source(64, 48, QImage::Format_ARGB32);
        source.fill(Qt::white);
        QVERIFY(source.save(m_dir.filePath(QStringLiteral("page.png")), "PNG"));
    }

    // A page of the given rejected blocks: the decision model refused them,
    // so they wait for a remedy.
    void makeRejectedPage(AvailabilityFixture &fixture, int blockCount)
    {
        QVERIFY(fixture.document().appendImage(m_dir.filePath(QStringLiteral("page.png"))));
        const int index = fixture.document().pageCount() - 1;
        fixture.document().page(index).recognized = true;
        OcrPage page;
        for (int i = 0; i < blockCount; ++i) {
            BoundingBox box = markupBox(QStringLiteral("text"));
            box.text = QStringLiteral("wrong %1").arg(i);
            box.checkStatus = BoxCheckStatus::Mismatch;
            page.boxes.push_back(box);
        }
        fixture.document().page(index).result.pages = {page};
    }

    // The count of the blocks the remedy would take follows the scope: when
    // the scope moves to a page with a different number of blocks, the
    // presenter announces it. Nothing else changes then — the same number of
    // selected pages, the same verdict on the page, the same markup-only
    // mode — so the count is the only flag that flips, and the toolbar's
    // number must not stay behind.
    void theScopeBlockCountIsAnnounced()
    {
        AvailabilityFixture fixture(m_dir);
        makeRejectedPage(fixture, 2);
        makeRejectedPage(fixture, 3);
        fixture.pageModel().appendPages(2);

        fixture.pageModel().selectSingle(0);
        fixture.presenter().refresh({1, 0, 1, 0});
        QCOMPARE(fixture.presenter().scopedRemedyCount(), 2);

        QSignalSpy spy(&fixture.presenter(), &AvailabilityPresenter::changed);
        fixture.pageModel().selectSingle(1);
        fixture.presenter().refresh({1, 0, 2, 0});

        QCOMPARE(fixture.presenter().scopedRemedyCount(), 3);
        QCOMPARE(spy.count(), 1);
    }

    // The count is the work the remedy would do: the blocks the decision
    // model rejected and the type's remedy touches (ADR 345).
    void theCountOnACheckedPageIsTheRejectedBlocks()
    {
        AvailabilityFixture fixture(m_dir);
        QVERIFY(fixture.document().appendImage(m_dir.filePath(QStringLiteral("page.png"))));
        fixture.document().page(0).recognized = true;
        OcrPage page;
        for (int i = 0; i < 3; ++i) {
            BoundingBox box = markupBox(QStringLiteral("text"));
            box.text = QStringLiteral("text %1").arg(i);
            box.checkStatus = i == 0 ? BoxCheckStatus::Mismatch : BoxCheckStatus::Ok;
            page.boxes.push_back(box);
        }
        fixture.document().page(0).result.pages = {page};
        fixture.pageModel().appendPages(1);
        fixture.pageModel().selectSingle(0);
        fixture.presenter().refresh({1, 0, 1, 0});

        QCOMPARE(fixture.presenter().scopedRemedyCount(), 1);
    }

    // The number on the button is the number of requests the remedy run makes
    // (ADR 345): the rejected blocks whose type the remedy touches.
    void theRemedyCountIsTheWorkList()
    {
        AvailabilityFixture fixture(m_dir);
        QVERIFY(fixture.document().appendImage(m_dir.filePath(QStringLiteral("page.png"))));
        const int index = fixture.document().pageCount() - 1;
        fixture.document().page(index).recognized = true;
        OcrPage page;
        BoundingBox mismatch;
        mismatch.label = QStringLiteral("text");
        mismatch.text = QStringLiteral("wrong");
        mismatch.checkStatus = BoxCheckStatus::Mismatch;
        page.boxes.push_back(mismatch);
        fixture.document().page(index).result.pages = {page};

        QCOMPARE(fixture.presenter().scopedRemedyCount(), 1);
    }

    // The pending count is the blocks that wait whatever the action of their
    // type: a type marked «Ничего» waits too — the remedy does not touch it,
    // so the work is empty while the waiting is not. The tooltip needs both
    // numbers to tell why the button is off.
    void thePendingCountCountsTheNothingTypes()
    {
        AvailabilityFixture fixture(m_dir);
        makeRejectedPage(fixture, 2);
        fixture.pageModel().appendPages(1);
        fixture.pageModel().selectSingle(0);
        fixture.presenter().refresh({1, 0, 1, 0});

        QCOMPARE(fixture.presenter().scopedRemedyCount(), 2);
        QCOMPARE(fixture.presenter().scopedPendingCount(), 2);

        auto *model = qobject_cast<VerificationBlocksModel *>(fixture.verification().blockModel());
        QVERIFY(model);
        const int row = model->rowOfType(QStringLiteral("text"));
        QVERIFY(row >= 0);
        model->setAction(row, int(BlockRemedyAction::Nothing));
        fixture.presenter().refresh({1, 0, 1, 1});

        // The work is empty — the remedy takes nothing — but the two blocks
        // still wait, so the pending count keeps them.
        QCOMPARE(fixture.presenter().scopedRemedyCount(), 0);
        QCOMPARE(fixture.presenter().scopedPendingCount(), 2);
    }

    // The pending count is announced on its own: the settings can leave the
    // waiting blocks alone, so the work stays empty while the waiting drops
    // — the tooltip has to follow it.
    void thePendingCountIsAnnounced()
    {
        AvailabilityFixture fixture(m_dir);
        makeRejectedPage(fixture, 1);
        fixture.pageModel().appendPages(1);
        fixture.pageModel().selectSingle(0);

        auto *model = qobject_cast<VerificationBlocksModel *>(fixture.verification().blockModel());
        QVERIFY(model);
        const int row = model->rowOfType(QStringLiteral("text"));
        QVERIFY(row >= 0);
        model->setAction(row, int(BlockRemedyAction::Nothing));
        fixture.presenter().refresh({1, 0, 1, 1});
        QCOMPARE(fixture.presenter().scopedRemedyCount(), 0);
        QCOMPARE(fixture.presenter().scopedPendingCount(), 1);

        // The remedy answers the block: it waits for the operator now.
        fixture.document().page(0).result.pages.first().boxes[0].fixStatus = BoxFixStatus::NotNeeded;

        QSignalSpy spy(&fixture.presenter(), &AvailabilityPresenter::changed);
        fixture.presenter().refresh({2, 0, 1, 1});

        QCOMPARE(fixture.presenter().scopedPendingCount(), 0);
        QCOMPARE(spy.count(), 1);
    }
};

QTEST_MAIN(TestAvailabilityPresenter)
#include "test_availability_presenter.moc"
