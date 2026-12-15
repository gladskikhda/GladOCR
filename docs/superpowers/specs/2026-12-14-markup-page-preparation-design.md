# The markup pass consumes prepared pages (design)

> Why «Разметить» says nothing for forty seconds on a document of four hundred
> pages, what the bar between the orientation check and the model costs, and
> how the two are joined into one pipeline. Written 2026-12-14. On top of
> `docs/12-orientation-pipeline.md` (ADR 243, ADR 244, ADR 246) and the
> markup task of `docs/09-tasks-and-verification.md` (ADR 150). Russian mirror:
> `docs/superpowers/specs/2026-12-14-markup-page-preparation-design.ru.md`.

## 1. The finding

The user marks up `D:\0001202611300036.pdf` (411 pages) and nothing happens
for tens of seconds; on a small file the layout model starts loading at once.
The suspicion was a slow pre-processing of the pages.

The pre-processing is not slow for one page. It is a **bar**: the markup pass
does not start until the orientation check has run over *every* page of the
scope.

```
Header.qml → Controller.layoutScopePages → AppController::startLayout
                                            └─ runAfterOrientationCheck(pages, start)
                                                 ├─ OrientationController::check over ALL pages
                                                 └─ only then: LayoutController::layoutPages
```

`runAfterOrientationCheck` (`src/app/AppController.cpp:2326`) stores the
continuation in `m_pendingRun` and returns; the check runs on a worker; the
continuation — the markup itself — runs when the check reports back
(`AppController.cpp:131`). The model is loaded lazily, on the first request
(`ModelRequestController::beginRequest` → `ensureConnectionReady`,
`src/app/ModelRequestController.cpp:16`), so **the model load waits for the
check as well**.

Measured on the user's file with a throwaway program over the app's own
classes (`DocumentModel::renderDetached` + `detectPageOrientation`):

| What | Per page | For 411 pages |
| --- | --- | --- |
| render of the PDF page at 300 DPI (2480×3508) | 59.6 ms | 24.5 s |
| the detector on that render | 40.2 ms (9.3 ms of it the downscale) | 16.5 s |
| **the pre-pass in total** | **~100 ms** | **~41 s of silence** |

Three findings follow from the code and the numbers.

**The rendered page is thrown away.** The detector works on a copy of at most
1200 px (`kWorkingEdge`, `src/app/PageOrientation.cpp:17`) — the 300 DPI render
is downscaled to a quarter of its size before a single pixel is looked at. The
model, in turn, gets the same page scaled to 1036×1036
(`kLayoutImageSize`, `src/app/LayoutController.cpp:15,103`). Nothing between the
render and the detector needs the full size.

**The page is rendered twice.** The full-image cache holds four pages
(`kFullCacheLimit`, `src/app/DocumentModel.cpp:46`), so the page the check
rendered is gone by the time the markup asks for it, and the markup renders it
again — on the GUI thread, under the document's write lock
(`AppController::pageImage`, `src/app/AppController.cpp:561`). The GUI thread
blocks for the length of the render, once per page, twice per page.

**Nothing says that the app is working.** `m_layout.busy()` is set in
`layoutPages` (`src/app/LayoutController.cpp:60`), which the bar keeps from
running. During the forty seconds the toolbar shows an idle «Разметить»
button: no spinner, no progress, no stop. The orientation findings reach the
user only after the last page (`OrientationController::complete`).

The bar itself is not needed. The check and the markup are bound to **one
page**: the markup must see the straightened page, and the vote that turns a
sideways page reads the mark the check put on *that* page. Nothing in the
pipeline reads the check's verdict of another page.

## 2. Goals, non-goals, anti-goals

**Goals**

* The first request of the markup pass leaves the app as soon as the first
  page is ready — the model load starts with it, not after the whole scope.
* The preparation of the pages runs *ahead* of the model and never becomes the
  bottleneck.
* The pass is visible and stoppable from the first second: a busy state, a
  progress line, a stop that reaches both halves.
* The GUI thread does not render pages: no write lock held over a 300 DPI
  render, no stall while a pass runs.

**Non-goals**

* The detector is not touched. Its measurements (ADR 243, the corpus in
  `tests/fixtures/orientation-corpus/`) stay as they are.
* The model's input stays byte-identical: the full page at 300 DPI, scaled to
  1036×1036 exactly as `LayoutController::startNext` scales it today.
* No cache of the orientation verdicts between runs. With the bar gone the
  reason for it is gone too: a repeated pass prepares the pages again, in the
  background, while the model works.
* No pool of preparing threads. One worker is an order of magnitude faster
  than the model; a pool is a measured follow-up, not a guess.
* The block-level stages (recognition, verification, fix, read) are not
  touched: they work on the crops of the current page and have no pre-pass.

**Anti-goals**

* Not "make the pre-pass fast enough to wait for". A faster bar is still a
  bar.
* Not "show a spinner over the same forty seconds".

## 3. The shape of the change

The check becomes a **producer** and the markup a **consumer**. One worker
prepares the pages of the scope in order and hands each prepared page to the
markup; the markup sends the request for a page as soon as that page is
ready.

```
click ──► LayoutController: the queue of pages (busy from the first moment)
             ▲                                │
             │ pageReady(index, image)        │ request → answer → applyLayout
             │                                ▼
          PagePreparer (its own thread): render → detect → verdict → render with the
          correction → pageReady
```

The preparation (≈100 ms per page) runs ahead of the model (seconds per page)
and is therefore never the limiting factor.

## 4. The components

### 4.1 `PagePreparer` (new: `src/app/PagePreparer.h/.cpp`)

The producer. It replaces `OrientationController`, whose whole job — "run the
detector on a worker and collect the findings" — is the worker's loop of the
preparer now.

```cpp
class PagePreparer : public QObject
{
    Q_OBJECT
public:
    // The page as the markup sees it: the page the document renders, with the
    // correction the check measured added to the straightening.
    using PageRenderer = std::function<QImage(int pageIndex, double extraSkewDegrees)>;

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

The loop of the worker, per page:

1. `image = renderer(index, 0.0)` — the page as it stands.
2. If the page is in `pagesToCheck`: `verdict = detectPageOrientation(image)`.
3. A skew of at least 0.5° (`kAutoDeskewDegrees`) is **applied**, not
   reported: the signal `pageSkewed(index, degrees)` goes out, and the page is
   rendered again — `renderer(index, degrees)` — so the markup sees the
   straightened page. The correction composes with the page's own
   straightening, exactly as `applyPageDeskew` composes it on the page
   (`src/app/AppController.cpp:2297`).
4. The other verdicts are reported as they are found: `pageSideways`,
   `pageUnclear`, `pageWithoutText`.
5. `pageReady(index, image)` — the page is ready for the markup.
6. `preparedCount` grows; `progressChanged` goes out.

A page that is not in `pagesToCheck` — a page the user turned by hand, which
the check leaves alone — is rendered and handed over without a verdict.

A run that is started while another is running replaces it: only the newest
run reports (the generation counter of `OrientationController::check`).

### 4.2 `LayoutController` — the consumer

`layoutPages` loses its `ImageProvider`: the picture of a page is no longer
pulled by the controller, it is handed to it.

```cpp
void layoutPages(const QList<int> &pages, const QString &systemPrompt, const QString &prompt);
void setPageImage(int pageIndex, const QImage &image);
```

The controller keeps the queue of the pages of the scope and a map of the ready
pictures, keyed by the page's index. A request goes out when the next page of
the scope and its picture are both in place: the head of the page queue names
the page, the map holds its picture, and until the picture arrives the
controller waits. One request at a time, as today.

`progressDone`/`progressTotal` keep their meaning (the pages whose answer
arrived). `stop()` clears the queue of the pages and drops the pictures that
did not go out.

### 4.3 `AppController`

* `runAfterOrientationCheck` and `m_pendingRun` are **removed**: there is no
  continuation to defer any more.
* `startLayout(pages)` starts the markup and the preparation together:
  `m_layout.layoutPages(pages, role->systemPrompt, prompt)` and
  `m_preparer.prepare(pages, unchecked, renderer)`.
* The four verdict handlers (`skewed`, `sideways`, `unclear`, `noText`) connect
  to the preparer instead of the orientation controller. Their bodies do not
  change.
* The preparer's `pageReady` is forwarded to the markup:
  `connect(&m_preparer, &PagePreparer::pageReady, this, [this](int index, const QImage &image) { m_layout.setPageImage(index, image); });`
  — and only while the run is the current one, so the pictures of a
  superseded run never reach the markup.
* The renderer of the preparer:

  ```cpp
  [this](int index, double extraSkew) {
      DocumentModel::RenderRequest request;
      {
          QReadLocker locker(&m_documentLock);
          if (!m_document.isValidIndex(index))
              return {};
          request = m_document.renderRequestFor(index);
      }
      request.page.skewDegrees += extraSkew;
      return DocumentModel::renderDetached(request);
  }
  ```

  The document lock covers the copy of the page's metadata and nothing else;
  the render happens outside it, on the preparing thread, with that thread's
  own PDF handle (`renderDetached` → `pdfForCurrentThread`, ADR 209). The
  composition of the render — turn, then straightening — is the one of
  `DocumentModel::renderFull` (`src/app/DocumentModel.cpp:296`), so the
  picture the model sees is the picture the document renders.
* `stopLayout()` stops the markup **and** the preparation.
* The auto-turn second pass (`m_remarkupPages`, ADR 246) is unchanged: the
  layout goes idle, the pages that were turned are marked up again, and their
  preparation runs again — on the turned page this time.

### 4.4 The user interface

`Controller.layoutBusy` is true from the start of the pass (the markup is
started at once), so the «Разметить» button turns into «стоп» immediately and
the footer shows a spinner.

Two new properties, `layoutPreparedDone` and `layoutPreparedTotal`, carry the
preparation's progress, and a third one, `layoutRequestInFlight`, says that
the model holds the request. The status line (`src/qml/TaskStatus.qml:44`)
reads:

* while the preparation is ahead of the model — «Подготовка 2 / 411» (the
  preparation is what the user waits for at the start); the count moves only
  as far as the room allows, and the room is one page wide;
* while the model loads and answers the first page — «Ожидание первой
  разметки»: the preparation stands still then, and a count that cannot move
  is no progress;
* afterwards — «Разметка 12 / 411», as today.

## 5. The flow, step by step

1. The user presses «Разметить». `layoutScopePages` collects the scope and
   calls `startLayout`.
2. `startLayout` checks the guards (no other run, a role, a prompt) and starts
   the markup: the queue of the pages, `busy = true`.
3. `startLayout` starts the preparation: the pages of the scope and the subset
   that the check reads (the pages the user did not turn by hand).
4. The preparing thread renders page 1, checks it, and emits `pageReady(1,
   image)`.
5. The layout takes the picture and sends the request for page 1. The model
   server starts and the model loads — now, not after the scope.
6. The preparing thread renders page 2, checks it, and emits `pageReady(2,
   image)` — while the model works on page 1.
7. The answer for page 1 arrives: `applyLayout` stores the blocks, the vote
   reads the mark of page 1, and the page is turned and marked up again if the
   vote says so.
8. The preparation ends: `finished`. The layout ends when its last answer
   arrives.

## 6. The edges

**The stop.** `stopLayout()` stops the markup (the queue is cleared, the
request in flight is aborted) and the preparation (the worker leaves its loop
at the next page). The pages that were prepared but not sent are dropped. The
pass ends with the same "stopped" message as today.

**A page that does not render.** The preparer hands over an empty picture; the
layout reports «Page N could not be rendered for markup» and moves on to the
next page — the behaviour of `LayoutController::startNext` today.

**A run that is replaced.** A new pass (the auto-turn second pass, or a new
click) stops the old preparation; the signals of the old run are ignored by the
generation counter, and the layout's queue of the pictures is cleared with the
run.

**A preparation that ends early.** The preparation prepares every page of the
scope unless it is stopped; if it ends without a page (a run that was
superseded, a document that was closed), the layout must not wait for a
picture that will never come: the run's end releases the pages that were not
prepared — the layout reports them as failed and finishes.

**The orientation check is off** (`Settings → «Проверять ориентацию»`). The
preparation runs with an empty set of pages to check: the pages are rendered
and handed over, no verdict is read. The markup is not delayed any more than
the preparation of the first page — and the render leaves the GUI thread.

**The pages the user turned by hand** keep their turn: the check does not read
them, and the preparation hands them over as they stand.

**The document changes under the pass.** The import is refused while the
markup runs (`startLayout` refuses while `m_importing`), and the removal or
the move of a page is refused while the pass is busy — as today.

## 7. What does not change

* `detectPageOrientation` and every constant of the detector (ADR 243).
* The markup request: the same prompt, the same profile, the same picture
  scaled to 1036×1036.
* The auto-turn and its vote (ADR 245, ADR 246), the second pass, the
  suggested turn, the orientation marks on the pages.
* The auto pipeline: its first stage is the markup, and it inherits the whole
  change. The stage's progress is the layout's progress, as today.
* The project file, the export, the crops of the blocks (they are cut from the
  full-resolution page, which the document renders on demand).

## 8. The tests

**New: `tests/test_page_preparer.cpp`** — the producer.

* The pages are prepared in the order of the scope; `pageReady` comes before
  `finished`; the ready pictures carry the pages' indices.
* The verdict of a page is reported before its `pageReady`.
* A page outside `pagesToCheck` is handed over without a verdict.
* A skewed page is rendered twice: the second render carries the correction.
* An empty scope finishes with nothing else.
* A run that is started while another is running replaces it.
* `stop()` ends the run; the pages after the stop are not prepared.

**Changed: `tests/test_page_orientation.cpp`** — the block that asserts the
bar ("the verdicts of one run arrive only after its last page",
`tests/test_page_orientation.cpp:162`) is replaced by the streaming order: the
verdicts of a page arrive as the page is read, and the run ends with the last
page.

**Changed: `tests/test_app_import.cpp`** — the comment that describes the bar
("the markup starts only when it reports back") is corrected; the end-to-end
markup flow itself is unchanged.

**Unchanged:** the detector's own tests (13 slots), the layout parser's tests,
the auto pipeline's tests.

## 9. The documents

* `docs/12-orientation-pipeline.md` — the pipeline at a glance: the check is
  no longer a stage before the markup but the preparation that feeds it.
* `docs/04-components.md` — the component catalog: `OrientationController`
  gives way to `PagePreparer`.
* `docs/07-glossary.md` — **ADR 365**: the markup pass consumes prepared
  pages; the orientation check runs ahead of the model instead of before it.
* `docs/09-tasks-and-verification.md` — the markup task: the picture of the
  page arrives prepared.
* `docs/19-testing.md` — the test map: the new target.
* `src/CMakeLists.txt` — the app layer's source list: `OrientationController`
  gives way to `PagePreparer`; the tests' list gains `test_page_preparer`.

Every one of them with its `.ru.md` mirror.

## 10. The expected result

On the user's file (411 pages):

| | today | after |
| --- | --- | --- |
| the first request leaves the app | ~41 s | ~0.1 s |
| the model's load starts | after the scope | at once |
| the progress line | nothing for 41 s | from the first second |
| the stop button | not there | from the first second |
| the GUI thread | blocked 60 ms per page, twice | free |
| the pages rendered per page | twice | once |

The preparation keeps a lead of the model as long as the model needs more
than ~100 ms per page — a layout model on a local server needs seconds. The
bar is gone; the pipeline is one.
