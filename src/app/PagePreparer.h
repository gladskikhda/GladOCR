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
