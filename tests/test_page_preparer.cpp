#include <QtTest>

#include <QImage>
#include <QMutex>
#include <QThread>
#include <QThreadPool>
#include <QWaitCondition>

#include <atomic>

#include "app/PageOrientation.h"
#include "app/PagePreparer.h"
#include "app/PageRotation.h"
#include "textpage.h"

using namespace gladocr;

namespace {

// The page the renderer hands out, one per index: 0 and 1 lie on their side,
// 2 is a picture the check cannot read, 3 is blank, 4 is skewed.
QImage pageFor(int index)
{
    if (index == 0 || index == 1)
        return rotateImage(syntheticTextPage(), 90);
    if (index == 2)
        return QImage();
    if (index == 3)
        return blankPage();
    return rotateBy(syntheticTextPage(), 3.0);
}

// The size of the global pool is a process-wide setting: the test class puts
// it back after every slot, even when a slot leaves through a failed
// assertion.
}  // namespace

// The pages of a markup pass, prepared ahead of the model: the pass must not
// wait for the whole scope, and the pages must arrive in the order of the
// scope.
class TestPagePreparer : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void thePagesArePreparedInTheOrderOfTheScope();
    void theVerdictOfAPageComesBeforeItsReadyPage();
    void aPageOutsideTheCheckedOnesIsHandedOverWithoutAVerdict();
    void aSkewedPageIsRenderedTwice();
    void aSkewedSidewaysPageReportsBothVerdicts();
    void thePreparationDoesNotRunAheadOfTheConsumer();
    void thePreparationDoesNotHoldAThreadOfTheGlobalPool();
    void theRoomIsOnePageWide();
    void anEmptyScopeFinishesWithNothingElse();
    void aSecondPreparationSupersedesTheRunningOne();
    void theStopEndsTheRunAtTheNextPage();
    void theDestructorStopsTheRunItWaitsFor();

private:
    int m_previousPoolSize = 0;
};

void TestPagePreparer::init()
{
    m_previousPoolSize = QThreadPool::globalInstance()->maxThreadCount();
}

void TestPagePreparer::cleanup()
{
    QThreadPool::globalInstance()->setMaxThreadCount(m_previousPoolSize);
}

void TestPagePreparer::thePagesArePreparedInTheOrderOfTheScope()
{
    PagePreparer preparer;
    QList<int> ready;
    connect(&preparer, &PagePreparer::pageReady, [&](int index, const QImage &image) {
        // The consumer took the picture: one more page may be prepared.
        preparer.pageReleased(index);
        // The page the document cannot render is handed over as an empty
        // picture; every other page comes as the picture itself.
        QCOMPARE(image.isNull(), index == 2);
        ready.append(index);
    });
    int finishedCount = 0;
    connect(&preparer, &PagePreparer::finished, [&] { ++finishedCount; });

    preparer.prepare({0, 1, 2, 3, 4}, {0, 1, 2, 3, 4}, [](int index, double) { return pageFor(index); });

    QTRY_COMPARE_WITH_TIMEOUT(finishedCount, 1, 10000);
    QCOMPARE(ready, (QList<int>{0, 1, 2, 3, 4}));
    QCOMPARE(preparer.preparedCount(), 5);
    QCOMPARE(preparer.totalCount(), 5);
    QVERIFY(!preparer.busy());
}

void TestPagePreparer::theVerdictOfAPageComesBeforeItsReadyPage()
{
    PagePreparer preparer;
    QStringList order;
    connect(&preparer, &PagePreparer::pageSkewed, [&](int, double) { order << QStringLiteral("skewed"); });
    connect(&preparer, &PagePreparer::pageSideways, [&](int) { order << QStringLiteral("sideways"); });
    connect(&preparer, &PagePreparer::pageUnclear, [&](int) { order << QStringLiteral("unclear"); });
    connect(&preparer, &PagePreparer::pageWithoutText, [&](int) { order << QStringLiteral("noText"); });
    connect(&preparer, &PagePreparer::pageReady, [&](int index, const QImage &) {
        // The consumer took the picture: one more page may be prepared.
        preparer.pageReleased(index);
        order << QStringLiteral("ready");
    });

    preparer.prepare({0, 1, 2, 3}, {0, 1, 2, 3}, [](int index, double) { return pageFor(index); });

    QTRY_COMPARE_WITH_TIMEOUT(order.size(), 8, 10000);
    // Page 0 lies on its side, page 1 as well, page 2 cannot be read, page 3
    // carries no text: every page's verdict comes before the page itself.
    QCOMPARE(order,
             (QStringList{QStringLiteral("sideways"),
                          QStringLiteral("ready"),
                          QStringLiteral("sideways"),
                          QStringLiteral("ready"),
                          QStringLiteral("unclear"),
                          QStringLiteral("ready"),
                          QStringLiteral("noText"),
                          QStringLiteral("ready")}));
}

void TestPagePreparer::aPageOutsideTheCheckedOnesIsHandedOverWithoutAVerdict()
{
    PagePreparer preparer;
    QStringList order;
    connect(&preparer, &PagePreparer::pageSideways, [&](int) { order << QStringLiteral("sideways"); });
    connect(&preparer, &PagePreparer::pageReady, [&](int index, const QImage &image) {
        // The consumer took the picture: one more page may be prepared.
        preparer.pageReleased(index);
        QVERIFY(!image.isNull());
        order << QStringLiteral("ready");
    });

    // The page the user turned by hand: the check does not read it.
    preparer.prepare({0}, {}, [](int index, double) { return pageFor(index); });

    QTRY_COMPARE_WITH_TIMEOUT(order.size(), 1, 10000);
    QCOMPARE(order, (QStringList{QStringLiteral("ready")}));
}

void TestPagePreparer::aSkewedPageIsRenderedTwice()
{
    PagePreparer preparer;
    QList<double> skews;
    connect(&preparer, &PagePreparer::pageSkewed, [&](int, double degrees) { skews.append(degrees); });

    QList<double> renderedWith;
    preparer.prepare({4}, {4}, [&](int index, double extraSkew) {
        renderedWith.append(extraSkew);
        return pageFor(index);
    });

    QTRY_COMPARE_WITH_TIMEOUT(preparer.preparedCount(), 1, 10000);
    QCOMPARE(skews.size(), 1);
    QVERIFY(std::abs(skews.first()) >= 0.5);
    // The page is rendered once as it stands and once with the correction.
    QCOMPARE(renderedWith, (QList<double>{0.0, skews.first()}));
}

void TestPagePreparer::aSkewedSidewaysPageReportsBothVerdicts()
{
    PagePreparer preparer;
    QStringList order;
    QList<double> renderedWith;
    connect(&preparer, &PagePreparer::pageSkewed, [&](int, double) {
        // The corrected picture is rendered before the verdict goes out.
        QCOMPARE(renderedWith.size(), 2);
        order << QStringLiteral("skewed");
    });
    connect(&preparer, &PagePreparer::pageSideways, [&](int) { order << QStringLiteral("sideways"); });
    connect(&preparer, &PagePreparer::pageReady, [&](int index, const QImage &) {
        // The consumer took the picture: one more page may be prepared.
        preparer.pageReleased(index);
        order << QStringLiteral("ready");
    });

    // A page on its side and skewed: the straightening and the sideways mark
    // are independent facts, and the sideways mark is the precondition of the
    // auto-turn (ADR 246) — both have to reach the app.
    preparer.prepare({0}, {0}, [&](int, double extraSkew) {
        const QImage page = rotateBy(rotateImage(syntheticTextPage(), 90), 3.0);
        // The render is recorded when it is done: the picture takes a while,
        // and the order of the render and the verdict is what the slot reads.
        renderedWith.append(extraSkew);
        return page;
    });

    QTRY_COMPARE_WITH_TIMEOUT(order.size(), 3, 10000);
    QCOMPARE(order, (QStringList{QStringLiteral("skewed"), QStringLiteral("sideways"), QStringLiteral("ready")}));
    // The page was rendered once as it stands and once with the correction.
    QCOMPARE(renderedWith.size(), 2);
    QVERIFY(std::abs(renderedWith.last()) >= 0.5);
}

void TestPagePreparer::anEmptyScopeFinishesWithNothingElse()
{
    PagePreparer preparer;
    QStringList order;
    connect(&preparer, &PagePreparer::pageReady, [&](int, const QImage &) { order << QStringLiteral("ready"); });
    connect(&preparer, &PagePreparer::finished, [&] { order << QStringLiteral("finished"); });

    preparer.prepare({}, {}, [](int, double) { return QImage(); });

    QTRY_COMPARE_WITH_TIMEOUT(order.size(), 1, 10000);
    QCOMPARE(order, (QStringList{QStringLiteral("finished")}));
}

void TestPagePreparer::aSecondPreparationSupersedesTheRunningOne()
{
    PagePreparer preparer;
    QList<int> ready;
    connect(&preparer, &PagePreparer::pageReady, [&](int index, const QImage &) { ready.append(index); });
    int finishedCount = 0;
    connect(&preparer, &PagePreparer::finished, [&] { ++finishedCount; });

    preparer.prepare({0, 1, 2, 3, 4}, {0, 1, 2, 3, 4}, [](int index, double) { return pageFor(index); });
    preparer.prepare({9}, {9}, [](int, double) { return syntheticTextPage(); });

    QTRY_COMPARE_WITH_TIMEOUT(finishedCount, 1, 10000);
    // The second run reports; the first one reports nothing.
    QCOMPARE(ready, (QList<int>{9}));
}

void TestPagePreparer::theStopEndsTheRunAtTheNextPage()
{
    PagePreparer preparer;
    QList<int> ready;
    connect(&preparer, &PagePreparer::pageReady, [&](int index, const QImage &) { ready.append(index); });
    int finishedCount = 0;
    connect(&preparer, &PagePreparer::finished, [&] { ++finishedCount; });

    preparer.prepare({0, 1, 2, 3, 4}, {0, 1, 2, 3, 4}, [](int index, double) {
        // The stop lands while the first page is being prepared.
        QThread::msleep(20);
        return pageFor(index);
    });
    QTest::qWait(30);
    preparer.stop();

    QTRY_COMPARE_WITH_TIMEOUT(finishedCount, 1, 10000);
    QVERIFY(ready.size() < 5);
}

void TestPagePreparer::thePreparationDoesNotRunAheadOfTheConsumer()
{
    PagePreparer preparer;
    QList<int> ready;
    std::atomic<int> rendered{0};
    // The room is withheld on purpose: the preparation must not run away from
    // the consumer.
    connect(&preparer, &PagePreparer::pageReady, [&](int index, const QImage &) { ready.append(index); });

    preparer.prepare({0, 1, 2, 3, 4}, {0, 1, 2, 3, 4}, [&](int index, double) {
        ++rendered;
        return pageFor(index);
    });

    // The first page needs no room: there is nothing before it.
    QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 1, 10000);
    QCOMPARE(ready.first(), 0);

    // Without the release of the page, the next page is not rendered: the
    // preparation waits for the room before it renders it.
    QTest::qWait(300);
    QCOMPARE(rendered.load(), 1);
    QCOMPARE(ready.size(), 1);

    // The consumer released the picture: one more page may be prepared.
    preparer.pageReleased(0);
    QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 2, 10000);
    QCOMPARE(ready.at(1), 1);
}

void TestPagePreparer::thePreparationDoesNotHoldAThreadOfTheGlobalPool()
{
    // One thread of the global pool: the markup encodes its request there.
    QThreadPool::globalInstance()->setMaxThreadCount(1);

    PagePreparer preparer;
    QList<int> ready;
    connect(&preparer, &PagePreparer::pageReady, [&](int index, const QImage &) { ready.append(index); });

    preparer.prepare({0, 1, 2}, {}, [](int, double) { return syntheticTextPage(); });

    // The first page is prepared; the worker waits for the room.
    QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 1, 10000);

    // The global pool is free: the preparation waits on its own thread.
    std::atomic<bool> ran{false};
    QThreadPool::globalInstance()->start([&ran]() { ran = true; });
    QTRY_VERIFY_WITH_TIMEOUT(ran.load(), 5000);
}

void TestPagePreparer::theRoomIsOnePageWide()
{
    PagePreparer preparer;
    QMutex gateMutex;
    QWaitCondition gate;
    bool open = false;
    std::atomic<int> rendered{0};
    QList<int> ready;
    connect(&preparer, &PagePreparer::pageReady, [&](int index, const QImage &) { ready.append(index); });

    // The first page waits for the gate: the releases arrive while the worker
    // is still in it, so the room is opened before it is taken.
    preparer.prepare({0, 1, 2, 3}, {}, [&](int, double) {
        QMutexLocker locker(&gateMutex);
        while (!open)
            gate.wait(&gateMutex);
        ++rendered;
        return syntheticTextPage();
    });

    // The room is opened twice: it is one page wide, not a counter.
    preparer.pageReleased(0);
    preparer.pageReleased(0);

    {
        QMutexLocker locker(&gateMutex);
        open = true;
    }
    gate.wakeAll();

    QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 2, 10000);
    // The third page waits for a release: two releases opened the room for one
    // page only.
    QTest::qWait(300);
    QCOMPARE(rendered.load(), 2);
    QCOMPARE(ready.size(), 2);
}

void TestPagePreparer::theDestructorStopsTheRunItWaitsFor()
{
    int rendered = 0;
    {
        PagePreparer preparer;
        preparer.prepare({0, 1, 2, 3, 4, 5, 6, 7, 8, 9}, {}, [&](int, double) {
            QThread::msleep(20);
            ++rendered;
            return syntheticTextPage();
        });
        QTest::qWait(30);
    }
    // The destructor stops the run and waits for the worker: the rest of the
    // scope is not prepared while the object goes.
    QVERIFY(rendered < 10);
}

QTEST_MAIN(TestPagePreparer)
#include "test_page_preparer.moc"
