#include "app/PagePreparer.h"

#include "app/PageOrientation.h"

#include <QFutureWatcher>
#include <QMetaObject>
#include <QMutex>
#include <QPointer>
#include <QtConcurrent/QtConcurrentRun>
#include <QWaitCondition>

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
