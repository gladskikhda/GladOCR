# The markup pass consumes prepared pages Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The «Разметить» button starts the model within a moment on a document of any size — the orientation check prepares the pages ahead of the model instead of holding the whole scope back — and the pass shows its progress and can be stopped from the first second.

**Architecture:** A new `PagePreparer` (the producer) renders each page of the scope on its own thread, reads the orientation from the picture, applies the straightening the check measured and hands the ready page to the `LayoutController` (the consumer), which sends the request as soon as the page arrives. The bar is gone: `AppController::startLayout` starts the markup and the preparation together instead of chaining them, and the render moves off the GUI thread.

**Tech Stack:** Qt 6 / C++ / QML, CMake, `QtConcurrent`, the Qt PDF module, ctest.

**Spec:** `docs/superpowers/specs/2026-12-14-markup-page-preparation-design.md` (Russian mirror: `…-design.ru.md`).

## Global Constraints

- The base stack (Qt/C++/QML) does not change; the build stays CMake; the app layer stays the layer of `src/app/` and the include root stays `src/`.
- **The detector is not touched.** `detectPageOrientation`, `kWorkingEdge` (1200), `kMinPeriodicity`, `kLineProfileVariation` and every other constant of `src/app/PageOrientation.cpp` stay as they are; the corpus evidence of ADR 243 stays valid.
- **The model's input stays byte-identical:** the full page at 300 DPI, scaled to 1036×1036 exactly as `LayoutController::startNext` scales it today. No new resolution, no new resampling path.
- The straightening threshold stays `kAutoDeskewDegrees` = 0.5° — it moves from `OrientationController.cpp` to `PagePreparer.cpp` and changes nothing else.
- The correction composes: the page's own `skewDegrees` plus the measured one, in that order (`applyPageDeskew`, `src/app/AppController.cpp:2297`).
- The pages the user turned by hand (`userOriented`) keep their turn: the check does not read them.
- The auto-turn (ADR 246), its vote, the second pass and the suggested turn do not change.
- The auto pipeline inherits the change: its first stage is the markup.
- Secrets never go into `QSettings`; nothing of this change touches the secret store.
- Comments only where the code cannot be understood from the names; no comments that restate the code; no commented-out code.
- Every decision is recorded as **ADR 365** in `docs/07-glossary.md` and its Russian mirror; the docs are bilingual (`*.ru.md`).
- The branch is `feature/markup-page-preparation` (cut from `main`); the commits go there.

### How to build and test (Windows, MSVC 2022 x64)

From the repo root, in an «MSVC … x64 Developer Command Prompt» (or after `vcvars64.bat`):

```bat
set PATH=C:\Qt\6.10.3\msvc2022_64\bin;%PATH%
cmake --build build/win-msvc2022 -j 4
ctest --test-dir build/win-msvc2022 -j 4 --output-on-failure
```

One test target only:

```bat
cmake --build build/win-msvc2022 --target test_page_preparer -j 4
ctest --test-dir build/win-msvc2022 -R test_page_preparer --output-on-failure
```

The Qt DLLs must be on `PATH` to run any built exe (`0xc0000135` = DLL not found otherwise).

The whole gate — build, test, clang-format, qmllint — is one command under Git Bash:

```sh
scripts/check.sh --no-configure   # the tree in build/win-msvc2022 is the ready-made one
```

`BUILD_DIR=build/win-msvc2022 QT_PREFIX=/c/Qt/6.10.3/msvc2022_64 scripts/check.sh`

---

## The file map

| File | What it is after this plan |
| --- | --- |
| `src/app/PagePreparer.h` | the producer: the pages of a markup pass, prepared ahead of the model |
| `src/app/PagePreparer.cpp` | its worker: render → detect → apply the straightening → hand the page over |
| `src/app/LayoutController.h` | the consumer: the queue of the pages and the map of the ready pictures |
| `src/app/LayoutController.cpp` | the pass waits for the picture of a page before it sends the request |
| `src/app/AppController.h` | `m_preparer` replaces `m_orientation`; `m_pendingRun` is gone; two new properties |
| `src/app/AppController.cpp` | `startLayout` starts the markup and the preparation together; the renderer of the preparer |
| `src/app/OrientationController.h` | **deleted** — the preparer does its work |
| `src/app/OrientationController.cpp` | **deleted** |
| `src/CMakeLists.txt` | the app layer's source list: `PagePreparer` in, `OrientationController` out |
| `tests/test_page_preparer.cpp` | the producer's tests: the order, the verdicts, the stop, the replacement |
| `tests/test_layout_controller.cpp` | the consumer's tests: the pass waits for the picture |
| `tests/textpage.h` | the shared page helpers: `rotateBy` and `blankPage` move here |
| `tests/test_page_orientation.cpp` | the detector's tests stay; the controller's block becomes the preparer's |
| `tests/test_app_import.cpp` | the end-to-end markup; the new slot: the pass starts without the bar |
| `tests/CMakeLists.txt` | the two new targets |
| `src/qml/TaskStatus.qml` | the status line names the preparation while no page is marked up yet |
| `docs/07-glossary.md` (+ `.ru.md`) | ADR 365 |
| `docs/12-orientation-pipeline.md` (+ `.ru.md`) | the pipeline at a glance: the check feeds the markup |
| `docs/04-components.md` (+ `.ru.md`) | the component catalog: `PagePreparer` |
| `docs/09-tasks-and-verification.md` (+ `.ru.md`) | the markup task: the picture arrives prepared |
| `docs/19-testing.md` (+ `.ru.md`) | the test map: the two new targets |

---

### Task 1: `PagePreparer` — the producer

**Files:**
- Create: `src/app/PagePreparer.h`, `src/app/PagePreparer.cpp`
- Modify: `src/CMakeLists.txt` (the app layer's sources)
- Modify: `tests/textpage.h` (the shared helpers), `tests/test_page_orientation.cpp` (the helpers leave it)
- Create: `tests/test_page_preparer.cpp`
- Modify: `tests/CMakeLists.txt` (the new target)

**Interfaces:**
- Consumes: `detectPageOrientation(const QImage &image)` → `OrientationVerdict` (`src/app/PageOrientation.h`); `rotateImage(const QImage &, int)` and `deskewImage` (`src/app/PageRotation.h`).
- Produces:
  ```cpp
  using PageRenderer = std::function<QImage(int pageIndex, double extraSkewDegrees)>;

  class PagePreparer : public QObject
  {
      Q_OBJECT
  public:
      explicit PagePreparer(QObject *parent = nullptr);
      void prepare(const QList<int> &pages, const QSet<int> &pagesToCheck, const PageRenderer &renderer);
      void stop();
      bool busy() const;
      int preparedCount() const;
      int totalCount() const;

  signals:
      void pageReady(int pageIndex, const QImage &image);
      void pageSkewed(int pageIndex, double degrees);
      void pageSideways(int pageIndex);
      void pageUnclear(int pageIndex);
      void pageWithoutText(int pageIndex);
      void progressChanged();
      void finished();
  };
  ```
  `pageReady` carries the page as the markup must see it: the page the document renders, with the measured straightening added.

- [ ] **Step 1: Move the page helpers into the shared header**

`tests/textpage.h` gains the two helpers that `tests/test_page_orientation.cpp` keeps in its own anonymous namespace, so the new test can use the same pages:

```cpp
// The page turned by an arbitrary angle — the way a scan with an automatic
// document feeder or a phone photograph arrives, skewed by a degree or
// three. The quarter turns of PageRotation cannot express that.
inline QImage rotateBy(const QImage &page, double degrees)
{
    QTransform transform;
    transform.rotate(degrees);
    const QRect bounds = transform.mapRect(page.rect());
    QImage turned(bounds.size(), QImage::Format_Grayscale8);
    turned.fill(255);
    QPainter painter(&turned);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.setTransform(QTransform::fromTranslate(-bounds.x(), -bounds.y()) * transform);
    painter.drawImage(0, 0, page);
    painter.end();
    return turned;
}

inline QImage blankPage()
{
    QImage blank(800, 1000, QImage::Format_Grayscale8);
    blank.fill(255);
    return blank;
}
```

`tests/textpage.h` needs `#include <QTransform>` (it already includes `QPainter`, which pulls it in, but the include is explicit here).

In `tests/test_page_orientation.cpp` delete the local `rotateBy` and `blankPage` (the anonymous namespace goes away entirely) and keep the includes.

- [ ] **Step 2: Write the failing test**

Create `tests/test_page_preparer.cpp`:

```cpp
#include <QtTest>

#include <QImage>
#include <QThread>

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

}  // namespace

// The pages of a markup pass, prepared ahead of the model: the pass must not
// wait for the whole scope, and the pages must arrive in the order of the
// scope.
class TestPagePreparer : public QObject
{
    Q_OBJECT

private slots:
    void thePagesArePreparedInTheOrderOfTheScope();
    void theVerdictOfAPageComesBeforeItsReadyPage();
    void aPageOutsideTheCheckedOnesIsHandedOverWithoutAVerdict();
    void aSkewedPageIsRenderedTwice();
    void aSkewedSidewaysPageReportsBothVerdicts();
    void thePreparationDoesNotRunAheadOfTheConsumer();
    void thePreparationDoesNotHoldAThreadOfTheGlobalPool();
    void theRoomIsOnePageWide();
    void theDestructorStopsTheRunItWaitsFor();
    void anEmptyScopeFinishesWithNothingElse();
    void aSecondPreparationSupersedesTheRunningOne();
    void theStopEndsTheRunAtTheNextPage();
};

void TestPagePreparer::thePagesArePreparedInTheOrderOfTheScope()
{
    PagePreparer preparer;
    QList<int> ready;
    connect(&preparer, &PagePreparer::pageReady, [&](int index, const QImage &image) {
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
    connect(&preparer, &PagePreparer::pageReady, [&](int, const QImage &) { order << QStringLiteral("ready"); });

    preparer.prepare({0, 1, 2, 3}, {0, 1, 2, 3}, [](int index, double) { return pageFor(index); });

    QTRY_COMPARE_WITH_TIMEOUT(order.size(), 8, 10000);
    // Page 0 lies on its side, page 1 as well, page 2 cannot be read, page 3
    // carries no text: every page's verdict comes before the page itself.
    QCOMPARE(order, (QStringList{QStringLiteral("sideways"), QStringLiteral("ready"),
                                 QStringLiteral("sideways"), QStringLiteral("ready"),
                                 QStringLiteral("unclear"), QStringLiteral("ready"),
                                 QStringLiteral("noText"), QStringLiteral("ready")}));
}

void TestPagePreparer::aPageOutsideTheCheckedOnesIsHandedOverWithoutAVerdict()
{
    PagePreparer preparer;
    QStringList order;
    connect(&preparer, &PagePreparer::pageSideways, [&](int) { order << QStringLiteral("sideways"); });
    connect(&preparer, &PagePreparer::pageReady, [&](int, const QImage &image) {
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
    connect(&preparer, &PagePreparer::pageReady, [&](int, const QImage &) { order << QStringLiteral("ready"); });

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

QTEST_MAIN(TestPagePreparer)
#include "test_page_preparer.moc"
```

`renderedWith` is written by the worker thread and read by the test thread — the `QTRY_COMPARE_WITH_TIMEOUT` on `preparedCount()` is the happens-before edge (the counter grows on the preparer's thread after the render, and the queued delivery of that growth comes after the render finished) ✓.

**Register the target** in `tests/CMakeLists.txt` (right after the `test_page_orientation` block):

```cmake
# The pages of a markup pass, prepared ahead of the model.
qt_add_executable(test_page_preparer test_page_preparer.cpp)

target_link_libraries(test_page_preparer PRIVATE
    Qt6::Test
    gladocr_app
)
add_test(NAME test_page_preparer COMMAND test_page_preparer)
```

**Every test that expects more than one page releases the page.** The
preparation runs one page ahead of the consumer: after the consumer released a
picture — taken for a request or dropped — the preparer may ready the next one.
A test that expects the whole scope to be prepared must therefore call
`pageReleased(index)` in its `pageReady` handler — otherwise the preparation
waits for the release after the first page:

```cpp
    connect(&preparer, &PagePreparer::pageReady, [&](int index, const QImage &image) {
        // The consumer released the picture: one more page may be prepared.
        preparer.pageReleased(index);
        ...
    });
```

The room is one page wide and it is given back by the release, not counted:
a release that arrives twice, or a release of a page of an older run, opens
the room for one page only. A preparation that waits for the room must not
hold a thread of the global pool: the markup encodes its request there.

And the tests that pin both:

```cpp
    // The preparation does not run away from the consumer: without the
    // release of the page, the next page is not prepared.
    void thePreparationDoesNotRunAheadOfTheConsumer();

    // The preparation waits on its own thread: the global pool is free for
    // the markup.
    void thePreparationDoesNotHoldAThreadOfTheGlobalPool();

    // The room is one page wide: a release opens it for one page only.
    void theRoomIsOnePageWide();
```

- [ ] **Step 3: Run the test to verify it fails**

```bat
set PATH=C:\Qt\6.10.3\msvc2022_64\bin;%PATH%
cmake --build build/win-msvc2022 --target test_page_preparer -j 4
```

Expected: the build fails — `app/PagePreparer.h` does not exist.

- [ ] **Step 4: Write the producer**

Create `src/app/PagePreparer.h`:

```cpp
#pragma once

#include <QFuture>
#include <QImage>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QSet>
#include <QThreadPool>
#include <QWaitCondition>

#include <atomic>
#include <functional>

namespace gladocr {

// The page as the markup sees it: the page the document renders, with the
// correction the check measured added to the straightening.
using PageRenderer = std::function<QImage(int pageIndex, double extraSkewDegrees)>;

// The pages of a markup pass, prepared ahead of the model: the page is
// rendered, the orientation is read from the picture, the straightening the
// check measured is applied, and the ready page is handed to the markup.
//
// The preparation runs on its own thread and reports the pages as they are
// ready: the markup of a page starts while the next page is still being
// prepared. A run that is started while another is running replaces it —
// only the newest one reports.
class PagePreparer : public QObject
{
    Q_OBJECT

public:
    explicit PagePreparer(QObject *parent = nullptr);
    ~PagePreparer() override;

    // Prepares the pages in the order of the list. The pages of
    // `pagesToCheck` are the ones the orientation check reads; the others are
    // rendered and handed over as they stand.
    void prepare(const QList<int> &pages, const QSet<int> &pagesToCheck, const PageRenderer &renderer);

    // Ends the run at the next page.
    void stop();

public slots:
    // The consumer released a picture — taken for a request or dropped: one
    // more page may be prepared.
    //
    // The preparation runs one page ahead of the markup, never further: a
    // 300 DPI A4 page is 35 MB and the model needs seconds per page, so a
    // preparation that ran away from the consumer would hold the whole scope
    // in memory.
    //
    // The room is one page wide and it is given, not counted: a release that
    // arrives twice, or a release of a page of an older run, opens it for one
    // page only.
    void pageReleased(int pageIndex);

    bool busy() const { return m_busy; }
    int preparedCount() const { return m_prepared; }
    int totalCount() const { return m_total; }

signals:
    // The page is ready for the markup.
    void pageReady(int pageIndex, const QImage &image);
    // The check found a straightening worth applying: the page is rendered
    // again with it.
    void pageSkewed(int pageIndex, double degrees);
    // The page lies on its side: the direction of the turn is not read, the
    // user turns it by hand.
    void pageSideways(int pageIndex);
    // The picture cannot read the page at all.
    void pageUnclear(int pageIndex);
    // The page carries no text: there is no way up to get wrong.
    void pageWithoutText(int pageIndex);
    void progressChanged();
    void finished();

private:
    // Hands a result of the run over to the thread of the preparer, where the
    // generation is checked: the results of a replaced run are dropped.
    void post(quint64 generation, std::function<void()> deliver);

    // Waits until the consumer has released a picture: the preparation runs
    // one page ahead of the markup and no further.
    void waitForRoom(quint64 generation);

    std::atomic<quint64> m_generation{0};
    std::atomic<bool> m_stopped{false};
    QMutex m_roomMutex;
    QWaitCondition m_roomCondition;
    // The room for one more page: the consumer opens it.
    bool m_room = false;
    // The preparation waits for the room on its own thread: the markup
    // encodes its request on the global pool, and a preparation that held a
    // thread of it would starve the markup.
    QThreadPool m_pool;
    // The runs in flight: the destructor waits for them, so the worker never
    // reports into a preparer that is gone. The list holds the runs that may
    // still be alive; a run that is finished could be dropped from it.
    QList<QFuture<void>> m_futures;
    bool m_busy = false;
    int m_prepared = 0;
    int m_total = 0;
};

}  // namespace gladocr
```

Create `src/app/PagePreparer.cpp`:

```cpp
#include "app/PagePreparer.h"

#include "app/PageOrientation.h"

#include <QFutureWatcher>
#include <QMetaObject>
#include <QMutex>
#include <QPointer>
#include <QWaitCondition>
#include <QtConcurrent/QtConcurrentRun>

#include <cmath>

namespace gladocr {

namespace {

// A straightening below this is invisible and not worth a resample of the
// page; the check itself cannot resolve less.
constexpr double kAutoDeskewDegrees = 0.5;

}  // namespace

PagePreparer::PagePreparer(QObject *parent) : QObject(parent)
{
    // The preparation waits for the room between the pages: a pool of one
    // thread keeps the run off the global pool, where the markup encodes its
    // request.
    m_pool.setMaxThreadCount(1);
}

void PagePreparer::prepare(const QList<int> &pages, const QSet<int> &pagesToCheck, const PageRenderer &renderer)
{
    const quint64 generation = m_generation.fetch_add(1) + 1;
    m_stopped = false;
    {
        QMutexLocker locker(&m_roomMutex);
        m_room = false;
        m_roomCondition.wakeAll();
    }
    m_prepared = 0;
    m_total = pages.size();
    m_busy = true;
    emit progressChanged();

    auto *watcher = new QFutureWatcher<void>(this);
    connect(watcher, &QFutureWatcher<void>::finished, this, [this, watcher, generation]() {
        watcher->deleteLater();
        if (generation != m_generation.load())
            return;
        m_busy = false;
        emit finished();
    });
    // The worker outlives the preparer when the preparer is destroyed while a
    // run is still in flight; the pointer tells it that the object it would
    // report to is gone.
    const QPointer<PagePreparer> self(this);
    const auto deliver = [self, generation](std::function<void()> report) {
        if (!self)
            return;
        self->post(generation, std::move(report));
    };
    watcher->setFuture(QtConcurrent::run(&m_pool, [this, self, deliver, generation, pages, pagesToCheck, renderer]() {
        for (int i = 0; i < pages.size(); ++i) {
            const int index = pages.at(i);
            if (i > 0)
                waitForRoom(generation);
            if (!self || self->m_stopped.load() || generation != self->m_generation.load())
                return;
            QImage image = renderer ? renderer(index, 0.0) : QImage();
            if (pagesToCheck.contains(index)) {
                if (image.isNull()) {
                    // The document could not render the page: the check cannot
                    // read it either.
                    deliver([this, index]() { emit pageUnclear(index); });
                } else {
                    const OrientationVerdict verdict = detectPageOrientation(image);
                    // The straightening and the sideways mark are independent:
                    // a page that lies on its side can be skewed as well, and
                    // both facts are needed — the sideways mark is the
                    // precondition of the auto-turn (ADR 246).
                    if (verdict.axisKnown && std::abs(verdict.deskewDegrees) >= kAutoDeskewDegrees) {
                        const double degrees = verdict.deskewDegrees;
                        // The corrected picture is rendered before the verdict
                        // goes out: the renderer adds the correction to the
                        // page's own straightening, and that straightening must
                        // still be the one the check measured against.
                        image = renderer(index, degrees);
                        deliver([this, index, degrees]() { emit pageSkewed(index, degrees); });
                    }
                    if (!verdict.textLike) {
                        deliver([this, index]() { emit pageWithoutText(index); });
                    } else if (!verdict.axisKnown) {
                        deliver([this, index]() { emit pageUnclear(index); });
                    } else if (verdict.sideways) {
                        deliver([this, index]() { emit pageSideways(index); });
                    }
                }
            }
            const QImage ready = image;
            deliver([this, index, ready]() { emit pageReady(index, ready); });
            deliver([this]() {
                ++m_prepared;
                emit progressChanged();
            });
        }
    }));
    m_futures.append(watcher->future());
}

PagePreparer::~PagePreparer()
{
    // The runs in flight report into this object: the worker must be done
    // before it goes. The run is stopped first — the worker must not prepare
    // the rest of the scope while the destructor waits for it.
    m_stopped = true;
    {
        QMutexLocker locker(&m_roomMutex);
        m_roomCondition.wakeAll();
    }
    for (QFuture<void> future : m_futures)
        future.waitForFinished();
}

void PagePreparer::pageReleased(int pageIndex)
{
    Q_UNUSED(pageIndex)
    QMutexLocker locker(&m_roomMutex);
    // The room is one page wide: a release that arrives twice, or a release
    // of a page of an older run, opens it for one page only.
    m_room = true;
    m_roomCondition.wakeAll();
}

void PagePreparer::waitForRoom(quint64 generation)
{
    QMutexLocker locker(&m_roomMutex);
    while (!m_room && !m_stopped.load() && generation == m_generation.load())
        m_roomCondition.wait(&m_roomMutex);
    // A run that was replaced takes no room: the run that replaced it waits
    // for the room of its own.
    if (generation == m_generation.load() && !m_stopped.load())
        m_room = false;
}

void PagePreparer::stop()
{
    m_stopped = true;
    QMutexLocker locker(&m_roomMutex);
    m_roomCondition.wakeAll();
}

void PagePreparer::post(quint64 generation, std::function<void()> deliver)
{
    QMetaObject::invokeMethod(
        this,
        [this, generation, deliver = std::move(deliver)]() {
            if (generation != m_generation.load())
                return;
            deliver();
        },
        Qt::QueuedConnection);
}

}  // namespace gladocr
```

- [ ] **Step 5: Put the producer into the build**

In `src/CMakeLists.txt` replace the two lines

```cmake
    app/OrientationController.h
    app/OrientationController.cpp
```

with

```cmake
    app/PagePreparer.h
    app/PagePreparer.cpp
```

(the list is alphabetical: `PagePreparer` belongs between `PageOrientation.cpp` and `PageRotation.h`).

**Do not delete `OrientationController` yet** — Task 3 removes it, together with its last user.

- [ ] **Step 6: Run the test to verify it passes**

```bat
set PATH=C:\Qt\6.10.3\msvc2022_64\bin;%PATH%
cmake --build build/win-msvc2022 --target test_page_preparer -j 4
ctest --test-dir build/win-msvc2022 -R test_page_preparer --output-on-failure
```

Expected: `test_page_preparer` passes (7 slots).

- [ ] **Step 7: Commit**

```bat
git add src/app/PagePreparer.h src/app/PagePreparer.cpp src/CMakeLists.txt tests/test_page_preparer.cpp tests/textpage.h tests/test_page_orientation.cpp tests/CMakeLists.txt
git commit -m "feat: the pages of a markup pass are prepared ahead of the model"
```

---

### Task 2: `LayoutController` — the consumer

**Files:**
- Modify: `src/app/LayoutController.h`, `src/app/LayoutController.cpp`
- Create: `tests/test_layout_controller.cpp`
- Modify: `tests/CMakeLists.txt`

**Interfaces:**
- Consumes: `PagePreparer::pageReady(int pageIndex, const QImage &image)` — forwarded by the `AppController` (Task 3).
- Produces:
  ```cpp
  void layoutPages(const QList<int> &pages, const QString &systemPrompt, const QString &prompt);
  void setPageImage(int pageIndex, const QImage &image);
  ```
  `layoutPages` loses its `ImageProvider` parameter: the picture of a page is handed to the controller instead of pulled by it. `setPageImage` puts a ready picture into the map; a picture of a page that is not in the queue is dropped.

- [ ] **Step 1: Write the failing test**

Create `tests/test_layout_controller.cpp`:

```cpp
#include <QtTest>

#include <QImage>

#include "app/LayoutController.h"
#include "config/RequestProfileStore.h"
#include "config/SettingsStore.h"
#include "runtime/LaunchProfileStore.h"
#include "runtime/RuntimeController.h"
#include "testsettings.h"

using namespace gladocr;

// The markup pass: the page goes out when its picture is there. The pass must
// not wait for the scope and must not send a page whose picture never came.
class TestLayoutController : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void thePassWaitsForThePicture();
    void thePagesGoOutInTheOrderOfTheScope();
    void thePictureOfAPageOutsideTheScopeIsDropped();
    void theDroppedPictureIsReleased();
    void theStopOfAPassThatWaitsForAPictureReleasesTheController();

private:
    TestSettingsIsolation m_settingsIsolation;
    QTemporaryDir m_dir;
    std::unique_ptr<SettingsStore> m_settings;
    std::unique_ptr<LaunchProfileStore> m_launchProfiles;
    std::unique_ptr<RequestProfileStore> m_layoutProfiles;
    std::unique_ptr<RuntimeController> m_runtime;
    std::unique_ptr<LayoutController> m_layout;
};

void TestLayoutController::init()
{
    m_settings = std::make_unique<SettingsStore>();
    m_settings->setRuntimeRootDir(m_dir.filePath(QStringLiteral("runtime")));
    m_settings->setRuntimeModelsDir(m_dir.filePath(QStringLiteral("models")));
    // No connection is configured: the request of a page fails at once, which
    // is what says that the page went out.
    m_settings->setMode(ConnectionMode::External);
    m_settings->setBaseUrl(QString());
    m_launchProfiles = std::make_unique<LaunchProfileStore>(*m_settings);
    m_layoutProfiles = std::make_unique<RequestProfileStore>(*m_settings, ConnectionRole::Layout);
    m_runtime = std::make_unique<RuntimeController>(*m_settings, *m_launchProfiles);
    m_layout = std::make_unique<LayoutController>(*m_layoutProfiles, *m_runtime);
}

void TestLayoutController::cleanup()
{
    m_layout.reset();
    m_runtime.reset();
    m_layoutProfiles.reset();
    m_launchProfiles.reset();
    m_settings.reset();
}

void TestLayoutController::thePassWaitsForThePicture()
{
    QSignalSpy finished(m_layout.get(), &LayoutController::layoutFinished);
    m_layout->layoutPages({0}, QStringLiteral("system"), QStringLiteral("prompt"));
    QVERIFY(m_layout->busy());
    QCOMPARE(finished.count(), 0);

    // Nothing was sent: the picture of the page has not come.
    QTest::qWait(50);
    QCOMPARE(finished.count(), 0);

    m_layout->setPageImage(0, QImage(32, 32, QImage::Format_RGB32));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QCOMPARE(finished.at(0).at(0).toInt(), 0);
    QVERIFY(!m_layout->busy());
}

void TestLayoutController::thePagesGoOutInTheOrderOfTheScope()
{
    QSignalSpy finished(m_layout.get(), &LayoutController::layoutFinished);
    m_layout->layoutPages({0, 1}, QStringLiteral("system"), QStringLiteral("prompt"));

    m_layout->setPageImage(1, QImage(32, 32, QImage::Format_RGB32));
    QTest::qWait(50);
    // The second page waits for the first one: the pass sends one request at
    // a time.
    QCOMPARE(finished.count(), 0);

    m_layout->setPageImage(0, QImage(32, 32, QImage::Format_RGB32));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 5000);
    QCOMPARE(finished.at(0).at(0).toInt(), 0);
    QCOMPARE(finished.at(1).at(0).toInt(), 1);
}

void TestLayoutController::thePictureOfAPageOutsideTheScopeIsDropped()
{
    QSignalSpy finished(m_layout.get(), &LayoutController::layoutFinished);
    m_layout->layoutPages({0}, QStringLiteral("system"), QStringLiteral("prompt"));

    m_layout->setPageImage(7, QImage(32, 32, QImage::Format_RGB32));
    QTest::qWait(50);
    QCOMPARE(finished.count(), 0);

    m_layout->setPageImage(0, QImage(32, 32, QImage::Format_RGB32));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
}

void TestLayoutController::theStopOfAPassThatWaitsForAPictureReleasesTheController()
{
    QSignalSpy finished(m_layout.get(), &LayoutController::layoutFinished);
    m_layout->layoutPages({0}, QStringLiteral("system"), QStringLiteral("prompt"));
    QVERIFY(m_layout->busy());

    // The pass waits for the picture of the page; the stop ends it.
    m_layout->stop();
    QVERIFY(!m_layout->busy());
    QCOMPARE(finished.count(), 0);
}

QTEST_MAIN(TestLayoutController)
#include "test_layout_controller.moc"
```

**Register the target** in `tests/CMakeLists.txt` (right after the `test_page_preparer` block):

```cmake
# The markup pass: the page goes out when its picture is there.
qt_add_executable(test_layout_controller test_layout_controller.cpp)

target_link_libraries(test_layout_controller PRIVATE
    Qt6::Test
    gladocr_app
)
add_test(NAME test_layout_controller COMMAND test_layout_controller)
```

- [ ] **Step 2: Run the test to verify it fails**

```bat
set PATH=C:\Qt\6.10.3\msvc2022_64\bin;%PATH%
cmake --build build/win-msvc2022 --target test_layout_controller -j 4
```

Expected: the build fails — `LayoutController` has no `setPageImage`, and `layoutPages` still takes an `ImageProvider`.

- [ ] **Step 3: Make the consumer wait for the picture**

`src/app/LayoutController.h`:

```cpp
    // The pages of the scope. The picture of a page arrives separately: the
    // preparation of the pages runs ahead of the pass, and the page goes out
    // as soon as its picture is there.
    void layoutPages(const QList<int> &pages, const QString &systemPrompt, const QString &prompt);

    // The picture of a page, ready to be sent. A picture of a page that is
    // not in the scope is dropped.
    void setPageImage(int pageIndex, const QImage &image);
    void stop();
```

and in the signals section:

```cpp
signals:
    void layoutFinished(int pageIndex, const QString &rawText);
    void progressChanged();
    // The picture of the page left the controller — it went out with the
    // request, it failed to render, or it was dropped: the preparation of the
    // pages may ready the next one. The preparation runs one page ahead of the
    // markup and no further — a 300 DPI A4 page is 35 MB and the model needs
    // seconds per page.
    void pageReleased(int pageIndex);
```

The `using ImageProvider = std::function<QImage(int pageIndex)>;` and the member `ImageProvider m_imageProvider;` are **deleted** — nothing outside the controller used them (`grep` finds them only in `src/app/LayoutController.*`).

In the private section:

```cpp
    QList<int> m_queue;
    QHash<int, QImage> m_readyImages;
    bool m_requestInFlight = false;

    // Gives the pictures the controller holds back to the preparation: every
    // picture that leaves the controller — sent with a request, failed to
    // render, or dropped — opens the room for one more page.
    void releaseReadyPictures();
```

The header gains `#include <QHash>` (it has `<QImage>` and `<QList>` already — add `<QList>` too if it is not there).

`src/app/LayoutController.cpp` — the alias `using ImageProvider` and the provider member are gone (see above); the controller takes the picture from the outside:

```cpp
void LayoutController::layoutPages(const QList<int> &pages, const QString &systemPrompt, const QString &prompt)
{
    if (busy() || pages.isEmpty())
        return;

    releaseReadyPictures();
    m_queue = pages;
    m_requestInFlight = false;
    m_progressDone = 0;
    m_progressTotal = pages.size();
    emit progressChanged();
    setBusy(true);
    startNext();
}

void LayoutController::setPageImage(int pageIndex, const QImage &image)
{
    if (!m_queue.contains(pageIndex)) {
        // The page is not in the scope: the picture is dropped, and the room it
        // held is given back — a preparation that waits for the room would
        // stand still forever.
        emit pageReleased(pageIndex);
        return;
    }
    m_readyImages.insert(pageIndex, image);
    startNext();
}

void LayoutController::releaseReadyPictures()
{
    for (auto it = m_readyImages.constBegin(); it != m_readyImages.constEnd(); ++it)
        emit pageReleased(it.key());
    m_readyImages.clear();
}
```

`startNext` becomes:

```cpp
void LayoutController::startNext()
{
    if (m_requestInFlight)
        return;
    if (m_queue.isEmpty()) {
        finish();
        return;
    }

    const int page = m_queue.first();
    const auto ready = m_readyImages.constFind(page);
    if (ready == m_readyImages.constEnd())
        return;  // the picture of the page has not come: the pass waits
    const QImage image = ready.value();
    m_readyImages.remove(page);
    m_queue.removeFirst();
    m_currentPage = page;
    emit pageReleased(page);

    if (image.isNull()) {
        ++m_progressDone;
        emit progressChanged();
        emit statusRequested(StatusMessage::translate(trContext(), "Page %1 could not be rendered for markup.").arg(m_currentPage + 1));
        emit layoutFinished(m_currentPage, QString());
        QTimer::singleShot(0, this, [this]() { startNext(); });
        return;
    }

    m_requestInFlight = true;
    beginRequest(
        ConnectionRole::Layout,
        StatusMessage::translate(trContext(), "Stopped before markup started."),
        [this, image](const ResolvedConnection &conn) {
            CheckRequest request;
            request.image = image.scaled(kLayoutImageSize, kLayoutImageSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            request.systemPrompt = m_systemPrompt;
            request.typePrompt = m_prompt;
            request.modelId = conn.modelId;
            request.profileId = m_requestProfiles.activeProfileId();
            request.parameters = m_requestProfiles.activeProfile().parameters;
            request.task = CheckRequest::Task::Layout;

            m_watcher.setFuture(m_model->check(request, conn.toConnectionConfig()));
        },
        [this](const StatusMessage &) {
            m_requestInFlight = false;
            ++m_progressDone;
            emit progressChanged();
            emit layoutFinished(m_currentPage, QString());
            QTimer::singleShot(0, this, [this]() { startNext(); });
        });
}
```

The watcher's `finished` handler clears the flag before it goes on:

```cpp
    connect(&m_watcher, &QFutureWatcher<CheckResult>::finished, this, [this]() {
        m_requestInFlight = false;
        ++m_progressDone;
        emit progressChanged();
        ...
    });
```

`stop()` drops the pictures that did not go out and releases the busy flag:

```cpp
void LayoutController::stop()
{
    m_queue.clear();
    releaseReadyPictures();
    ModelRequestController::stop();
    // The pass may be waiting for a picture: nothing is in flight, so the
    // watcher's answer will never come. The busy flag is released here — a
    // controller that stayed busy would refuse every later pass and hang the
    // auto pipeline's markup stage.
    if (!m_requestInFlight)
        finish();
}
```

and `resetRun()` clears them too:

```cpp
void LayoutController::resetRun()
{
    m_currentPage = -1;
    releaseReadyPictures();
}
```

**The one call site must follow the signature.** `AppController.cpp:1722` calls
`m_layout.layoutPages(pages, [this](int index) { return pageImage(index); }, role->systemPrompt, prompt)` —
the provider argument is gone, so the call must change in this task or the app
layer does not compile:

```cpp
    m_layout.layoutPages(pages, role->systemPrompt, prompt);
```

That is the whole wiring for now: the pictures arrive in Task 3, when the
preparer is connected to the markup. Between the two commits the markup waits
for a picture that never comes — the branch is not in a shippable state until
Task 3 lands, and it does not.

- [ ] **Step 4: Run the test to verify it passes**

```bat
set PATH=C:\Qt\6.10.3\msvc2022_64\bin;%PATH%
cmake --build build/win-msvc2022 --target test_layout_controller -j 4
ctest --test-dir build/win-msvc2022 -R test_layout_controller --output-on-failure
```

Expected: `test_layout_controller` passes (3 slots).

- [ ] **Step 5: Commit**

```bat
git add src/app/LayoutController.h src/app/LayoutController.cpp tests/test_layout_controller.cpp tests/CMakeLists.txt
git commit -m "feat: the markup pass sends a page as soon as its picture is there"
```

---

### Task 3: `AppController` — the wiring, the bar is gone

**Files:**
- Modify: `src/app/AppController.h`, `src/app/AppController.cpp`
- Delete: `src/app/OrientationController.h`, `src/app/OrientationController.cpp`
- Modify: `src/CMakeLists.txt`
- Modify: `tests/test_page_orientation.cpp` (the controller's block moves to the preparer)
- Modify: `tests/test_app_import.cpp` (the new slot and the stale comment)

**Interfaces:**
- Consumes: `PagePreparer` (Task 1), `LayoutController::setPageImage` (Task 2), `DocumentModel::renderRequestFor(int)` and `DocumentModel::renderDetached(const RenderRequest &)` (both public, `src/app/DocumentModel.h:96,97`).
- Produces: `Controller.layoutPreparedDone` and `Controller.layoutPreparedTotal` (the QML properties, read in Task 4).

- [ ] **Step 1: Write the failing test**

In `tests/test_app_import.cpp` add a slot to the test class (next to the other markup slots):

```cpp
    // The markup pass does not wait for the orientation check: the check
    // prepares the pages ahead of the model, and the pass is busy from the
    // first moment.
    void theMarkupPassStartsWithoutWaitingForTheOrientationCheck()
    {
        auto &controller = *m_controller;
        m_settings->setOrientationCheckEnabled(true);
        controller.openFiles({QUrl::fromLocalFile(m_raster)});
        QTRY_COMPARE_WITH_TIMEOUT(controller.pageCount(), 1, kImportTimeoutMs);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.importing(), kImportTimeoutMs);

        QSignalSpy busySpy(&controller, &AppController::layoutStateChanged);
        controller.layoutScopePages();
        // The pass is busy right away: nothing waits for the check.
        QTRY_VERIFY_WITH_TIMEOUT(controller.layoutBusy(), kImportTimeoutMs);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.layoutBusy(), kImportTimeoutMs);
        QVERIFY(busySpy.count() > 0);
    }
```

The check of this test is the *first* `QTRY_VERIFY`: with the bar, `layoutBusy()` stays false until the check of the whole scope has finished — on a single page that is fast, so the assertion must be the one that says "busy at once". Make it exact instead of racy:

```cpp
        controller.layoutScopePages();
        // The pass is busy right away: the check does not hold it back.
        QVERIFY(controller.layoutBusy());
```

With the bar, `layoutScopePages()` returns with `layoutBusy() == false` (the check runs on a worker and the layout has not started) → the test fails ✓. With the new code, `layoutPages()` sets the busy flag synchronously → `layoutBusy()` is true ✓.

**Note:** the orientation check must be ON for this test to mean anything (`setOrientationCheckEnabled(true)`); the fixture turns it off for the other tests, so the slot turns it on itself. The slot leaves it on — if that breaks a later test, set it back to false at the end of the slot.

- [ ] **Step 2: Run the test to verify it fails**

```bat
set PATH=C:\Qt\6.10.3\msvc2022_64\bin;%PATH%
cmake --build build/win-msvc2022 --target test_app_import -j 4
ctest --test-dir build/win-msvc2022 -R test_app_import --output-on-failure
```

Expected: the new slot fails — with the bar, `layoutBusy()` is false right after `layoutScopePages()`.

- [ ] **Step 3: Replace the controller's orientation check with the preparer**

`src/app/AppController.h`:

- the include: `#include "app/OrientationController.h"` → `#include "app/PagePreparer.h"`;
- the member: `OrientationController m_orientation;` → `PagePreparer m_preparer;`;
- the member `std::function<void()> m_pendingRun;  // The run that waits for the orientation check.` is **deleted**;
- the declaration of `runAfterOrientationCheck` is **deleted** from the private section.

**The member order matters.** The members are destroyed in the reverse of their
declaration, and the preparer's destructor waits for its workers: a worker still
inside the renderer takes the document's read lock
(`QReadLocker locker(&m_documentLock)`). `PagePreparer m_preparer;` must be
declared **after** `m_documentLock`, so the lock outlives the preparer: the
preparer is destroyed first, while the lock is still there. Today
`m_orientation` sits at `AppController.h:637` and `m_documentLock` at `:663` —
the orientation controller is destroyed first, which is exactly the right order
for a member whose destructor joins a worker.

`src/app/AppController.cpp`:

- the four verdict handlers connect to the preparer:

```cpp
    connect(&m_preparer, &PagePreparer::skewed, this, &AppController::applyPageDeskew);
```

— the signal names of the preparer are `pageSkewed`, `pageSideways`, `pageUnclear`, `pageWithoutText`, so the connections become:

```cpp
    connect(&m_preparer, &PagePreparer::pageSkewed, this, &AppController::applyPageDeskew);
    connect(&m_preparer, &PagePreparer::pageSideways, this, [this](int index) {
        setPageOrientationProblem(index, PageOrientationProblem::Sideways);
        setStatus(StatusMessage::translate("AppController", "Page %1 lies on its side. The check cannot tell which way it has to be turned — turn it by hand.").arg(index + 1));
    });
    connect(&m_preparer, &PagePreparer::pageUnclear, this, [this](int index) {
        setPageOrientationProblem(index, PageOrientationProblem::Unclear);
        setStatus(StatusMessage::translate("AppController", "Page %1: the orientation is not clear, the page was left as it is.").arg(index + 1));
    });
    connect(&m_preparer, &PagePreparer::pageWithoutText, this, [this](int index) {
        setStatus(StatusMessage::translate("AppController", "Page %1: there is no text on the page, it was left as it is.").arg(index + 1));
    });
```

- the `finished` handler of the orientation controller (which started the deferred run) is **deleted**;
- the new handler: the ready page goes to the markup:

```cpp
    connect(&m_preparer, &PagePreparer::pageReady, this, [this](int index, const QImage &image) {
        m_layout.setPageImage(index, image);
    });
```

- and the room back: the markup released the picture, so the preparation may
  ready the next page:

```cpp
    connect(&m_layout, &LayoutController::pageReleased, this, [this](int index) {
        m_preparer.pageReleased(index);
    });
```

- `startLayout` loses the bar:

```cpp
void AppController::startLayout(const QList<int> &pages)
{
    if (pages.isEmpty() || m_layout.busy() || m_importing || checkBusy()) {
        finishMarkupPass(false);
        return;
    }
    const ModelProfiles::Role *role = m_layout.role();
    if (!role) {
        setStatus(StatusMessage::translate("AppController", "The layout model does not support page markup."));
        finishMarkupPass(false);
        return;
    }
    const QString prompt = role->prompts.isEmpty() ? QString() : role->prompts.constFirst().text;
    if (prompt.isEmpty()) {
        setStatus(StatusMessage::translate("AppController", "The model profile has no markup prompt."));
        finishMarkupPass(false);
        return;
    }

    // The pages the user turned by hand keep their turn: the check does not
    // touch them.
    QSet<int> checked;
    if (m_settings.orientationCheckEnabled()) {
        QReadLocker locker(&m_documentLock);
        for (const int index : pages) {
            if (m_document.isValidIndex(index) && !m_document.page(index).userOriented)
                checked.insert(index);
        }
    }

    // The markup and the preparation of the pages run together: the check
    // prepares the pages ahead of the model instead of holding the scope back.
    m_layout.layoutPages(pages, role->systemPrompt, prompt);
    m_preparer.prepare(pages, checked, [this](int index, double extraSkew) -> QImage {
        DocumentModel::RenderRequest request;
        {
            QReadLocker locker(&m_documentLock);
            if (!m_document.isValidIndex(index))
                return QImage();
            request = m_document.renderRequestFor(index);
        }
        request.page.skewDegrees += extraSkew;
        return DocumentModel::renderDetached(request);
    });
}
```

- `runAfterOrientationCheck` is **deleted** (the whole function, with its `m_pendingRun`).

- `stopLayout` stops both halves:

```cpp
void AppController::stopLayout()
{
    m_preparer.stop();
    m_layout.stop();
}
```

- the markup's `busyChanged` handler (the auto-turn second pass) stops the preparation of the finished run before it starts the next one:

```cpp
    connect(&m_layout, &LayoutController::busyChanged, this, [this]() {
        if (m_layout.busy())
            return;
        m_preparer.stop();
        if (!m_remarkupPages.isEmpty()) {
            QList<int> pages = m_remarkupPages;
            m_remarkupPages.clear();
            startLayout(pages);
            return;
        }
        finishMarkupPass(!m_markupPassMarkedPages.isEmpty());
    });
```

- the two new properties:

```cpp
    Q_PROPERTY(int layoutPreparedDone READ layoutPreparedDone NOTIFY layoutProgressChanged)
    Q_PROPERTY(int layoutPreparedTotal READ layoutPreparedTotal NOTIFY layoutProgressChanged)
```

```cpp
int AppController::layoutPreparedDone() const { return m_preparer.preparedCount(); }
int AppController::layoutPreparedTotal() const { return m_preparer.totalCount(); }
```

- the progress of the preparation reaches the QML:

```cpp
    connect(&m_preparer, &PagePreparer::progressChanged, this, &AppController::layoutProgressChanged);
```

**`#include "app/DocumentModel.h"`** — the `AppController` already includes it (the `DocumentModel::RenderRequest` is used in the renderer lambda); check the include list and add it if it is missing.

- [ ] **Step 4: Delete the orientation controller**

Delete `src/app/OrientationController.h` and `src/app/OrientationController.cpp`, and remove their two lines from `src/CMakeLists.txt`.

- [ ] **Step 5: Move the controller's test to the preparer**

In `tests/test_page_orientation.cpp` delete the slot `theFindingsArriveInPageOrderInTheFixedSignalOrder` and the two slots that drive the controller (`anEmptyScopeFinishesWithNothingElse`, `aSecondCheckSupersedesTheRunningOne`) — they are the preparer's tests now and live in `tests/test_page_preparer.cpp` (Task 1). The include of `app/OrientationController.h` goes with them.

What stays in `tests/test_page_orientation.cpp` is the detector's own tests (the slots that call `detectPageOrientation` directly).

- [ ] **Step 6: Fix the stale comment in the end-to-end test**

In `tests/test_app_import.cpp` the helper `recognizePage` carries this comment:

```cpp
    // The orientation check runs on a worker and the markup starts only when
    // it reports back, so «not busy» alone is already true before the pass
    // begins: a busy transition plus a settled busy flag is what says the
    // pass actually ran.
```

It describes the bar that is gone. Replace it with:

```cpp
    // The pass is busy from the first moment — the pages are prepared ahead
    // of the model — so a busy transition plus a settled busy flag is what
    // says the pass actually ran.
```

- [ ] **Step 7: Run the tests to verify they pass**

```bat
set PATH=C:\Qt\6.10.3\msvc2022_64\bin;%PATH%
cmake --build build/win-msvc2022 -j 4
ctest --test-dir build/win-msvc2022 -R "test_app_import|test_page_orientation|test_page_preparer|test_layout_controller" --output-on-failure
```

Expected: all four pass.

- [ ] **Step 8: Commit**

```bat
git add src/app/AppController.h src/app/AppController.cpp src/app/OrientationController.h src/app/OrientationController.cpp src/CMakeLists.txt tests/test_page_orientation.cpp tests/test_app_import.cpp
git commit -m "feat: the markup pass and the preparation of the pages run together"
```

---

### Task 4: The status line names the preparation

**Files:**
- Modify: `src/qml/TaskStatus.qml`
- Modify: `src/app/AppController.h`, `src/app/AppController.cpp` (the properties, if they are not in Task 3)

**Interfaces:**
- Consumes: `Controller.layoutBusy`, `Controller.layoutProgressDone`, `Controller.layoutProgressTotal`, `Controller.layoutPreparedDone`, `Controller.layoutPreparedTotal` (Task 3).
- Produces: the footer's line.

- [ ] **Step 1: Write the line**

In `src/qml/TaskStatus.qml` replace

```qml
        if (Controller.layoutBusy)
            return qsTr("Markup %1 / %2").arg(Controller.layoutProgressDone)
                                          .arg(Controller.layoutProgressTotal)
```

with

```qml
        if (Controller.layoutBusy) {
            // The preparation of the pages runs ahead of the model: while no
            // page is marked up yet, the line names the preparation — it is
            // what the user waits for at the start.
            if (Controller.layoutProgressDone === 0 && Controller.layoutPreparedTotal > 0)
                return qsTr("Preparing %1 / %2").arg(Controller.layoutPreparedDone)
                                                 .arg(Controller.layoutPreparedTotal)
            return qsTr("Markup %1 / %2").arg(Controller.layoutProgressDone)
                                          .arg(Controller.layoutProgressTotal)
        }
```

- [ ] **Step 2: Lint the QML**

```bat
cd src\qml
C:\Qt\6.10.3\msvc2022_64\bin\qmllint.exe --max-warnings 0 -I ..\..\build\win-msvc2022\src TaskStatus.qml
```

Expected: no output, exit code 0. (`.qmllint.ini` is picked up from `src/qml` upwards ✓.)

- [ ] **Step 3: Build the app so the module carries the new properties**

```bat
set PATH=C:\Qt\6.10.3\msvc2022_64\bin;%PATH%
cmake --build build/win-msvc2022 --target gladocr -j 4
```

Expected: the build succeeds — `qmllint` runs as part of the QML module's build and the new properties resolve.

- [ ] **Step 4: Commit**

```bat
git add src/qml/TaskStatus.qml src/app/AppController.h src/app/AppController.cpp
git commit -m "feat: the status line names the preparation of the pages"
```

---

### Task 5: The documents

**Files:**
- Modify: `docs/07-glossary.md` and `docs/07-glossary.ru.md` (ADR 365)
- Modify: `docs/12-orientation-pipeline.md` and `docs/12-orientation-pipeline.ru.md`
- Modify: `docs/04-components.md` and `docs/04-components.ru.md`
- Modify: `docs/09-tasks-and-verification.md` and `docs/09-tasks-and-verification.ru.md`
- Modify: `docs/19-testing.md` and `docs/19-testing.ru.md`

**Interfaces:**
- Consumes: the code of Tasks 1–4.
- Produces: the record of the decision.

- [ ] **Step 1: Write ADR 365**

In `docs/07-glossary.md` add the entry **365** to the ADR log (the log is grouped by theme; the entry follows the neighbours of the orientation decisions):

```markdown
- **365.** The markup pass consumes prepared pages: the orientation check is
  no longer a stage before the markup but the preparation that feeds it. The
  check runs ahead of the model on its own thread (`app/PagePreparer`), and
  the page goes out as soon as its picture is ready (`app/LayoutController`).
  The bar that made «Разметить» wait for the whole scope — and the model
  load with it — is gone; the preparation of a document of four hundred pages
  costs ~100 ms per page and hides behind the model. The detector is not
  touched (ADR 243) and the model's input is the same picture as before
  (ADR 150). The old `OrientationController` is replaced by the preparer; the
  correction of the straightening composes with the page's own (ADR 244).
```

The Russian mirror in `docs/07-glossary.ru.md` carries the same entry in Russian, in the same place of the log.

- [ ] **Step 2: Update the orientation pipeline**

In `docs/12-orientation-pipeline.md` §2 («The pipeline at a glance») the check is no longer a stage that ends before the markup begins. Read the section and rewrite it so the pipeline reads: the preparation renders the page, reads the axis, applies the straightening and hands the page to the markup, which sends the request while the next page is prepared. Add the measured numbers:

| Step | Per page | Measured on `D:\0001202611300036.pdf` (411 pages) |
| --- | --- | --- |
| the render at 300 DPI | 59.6 ms | 24.5 s |
| the detector | 40.2 ms | 16.5 s |

and the note that the preparation runs ahead of the model (ADR 365).

The Russian mirror carries the same change.

- [ ] **Step 3: Update the component catalog**

In `docs/04-components.md` the entry of `OrientationController` (§ the runtime components) is replaced by the entry of `PagePreparer`:

```markdown
### `PagePreparer` (`src/app/PagePreparer.h/.cpp`)

The pages of a markup pass, prepared ahead of the model: the page is rendered,
the orientation is read from the picture, the straightening the check measured
is applied, and the ready page is handed to the markup (`app/LayoutController`).
It runs on its own thread and reports the pages as they are ready (ADR 365).
```

The Russian mirror carries the same entry.

- [ ] **Step 4: Update the markup task**

In `docs/09-tasks-and-verification.md` the section of the `layout` task says that the picture of the page is pulled by the pass. It now arrives prepared: the pass sends the request for a page as soon as the preparation hands it over (ADR 365). The Russian mirror carries the same change.

- [ ] **Step 5: Update the test map**

In `docs/19-testing.md` add the two new targets to the list of the app-layer tests:

```markdown
| `test_page_preparer` | the pages of a markup pass: the order, the verdicts, the stop, the replacement of a run |
| `test_layout_controller` | the markup pass: the page goes out when its picture is there |
```

The Russian mirror carries the same two lines.

- [ ] **Step 6: Commit**

```bat
git add docs/07-glossary.md docs/07-glossary.ru.md docs/12-orientation-pipeline.md docs/12-orientation-pipeline.ru.md docs/04-components.md docs/04-components.ru.md docs/09-tasks-and-verification.md docs/09-tasks-and-verification.ru.md docs/19-testing.md docs/19-testing.ru.md
git commit -m "docs: the markup pass consumes prepared pages (ADR 365)"
```

---

### Task 6: The verification

**Files:**
- No files change.

- [ ] **Step 1: The whole suite**

```bat
set PATH=C:\Qt\6.10.3\msvc2022_64\bin;%PATH%
cmake --build build/win-msvc2022 -j 4
ctest --test-dir build/win-msvc2022 -j 4 --output-on-failure
```

Expected: every target passes (the suite had 86 targets; the two new ones make 88).

- [ ] **Step 2: The full gate**

Under Git Bash:

```sh
BUILD_DIR=build/win-msvc2022 QT_PREFIX=/c/Qt/6.10.3/msvc2022_64 scripts/check.sh
```

Expected: `OK` — the build, the tests, clang-format and qmllint are clean. (clang-format and qmllint degrade to a notice when the tools are not installed; read the notice.)

- [ ] **Step 3: The user's file**

Open `D:\0001202611300036.pdf` in the app and press «Разметить»:

- the status line names the preparation («Подготовка 2 / 411» — the room is one page wide) within a moment, then names the model's first answer («Ожидание первой разметки») while the model loads, and the page is marked up as the model answers;
- the first request leaves the app within a second — the runtime starts at once, not after the scope;
- the window stays responsive while the pass runs (the page list scrolls, the preview opens);
- «стоп» ends the pass at once.

Measure it: the time from the click to the first marked-up page is the model's time, not the scope's.

- [ ] **Step 4: Commit the verification notes**

Nothing to commit — the verification changes no file. If the check of step 3 found something, fix it in the task it belongs to and commit that.

---

## The self-review of this plan

**The spec's coverage:**

| The spec says | The task |
| --- | --- |
| §4.1 `PagePreparer` — the producer, the signals, the replacement of a run | Task 1 |
| §4.2 `LayoutController` — the consumer, `setPageImage`, the map of the pictures | Task 2 |
| §4.3 `AppController` — the bar is gone, the renderer, the stop, the second pass | Task 3 |
| §4.4 The interface — the busy state, the two properties, the status line | Tasks 3 and 4 |
| §5 The flow, step by step | Tasks 1–3 (the code follows it) |
| §6 The edges — the stop, the unrenderable page, the replaced run, the early end, the check off, the user's own turns | Tasks 1–3 (`stop()`, the null picture, the generation, the empty check set) |
| §7 What does not change | the global constraints |
| §8 The tests | Tasks 1–3 |
| §9 The documents | Task 5 |
| §10 The expected result | Task 6 |

**The names, checked across the tasks:** `PagePreparer::prepare(pages, pagesToCheck, renderer)`, `PagePreparer::setPageImage` does not exist (it is `LayoutController::setPageImage` ✓), `LayoutController::layoutPages(pages, systemPrompt, prompt)` ✓, `AppController::layoutPreparedDone` / `layoutPreparedTotal` ✓, `PageRenderer` ✓.

**The one gap the plan closes in the test:** the `aSkewedPageIsRenderedTwice` test needs the rendered skews — the plan gives the corrected version of the slot after the first draft, so the implementer writes the corrected one.
