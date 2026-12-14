#include "app/PagePreparer.h"

#include "app/PageOrientation.h"

#include <QFutureWatcher>
#include <QMetaObject>
#include <QPointer>
#include <QtConcurrent/QtConcurrentRun>

#include <cmath>

namespace gladocr {

namespace {

// A straightening below this is invisible and not worth a resample of the
// page; the check itself cannot resolve less.
constexpr double kAutoDeskewDegrees = 0.5;

}  // namespace

PagePreparer::PagePreparer(QObject *parent) : QObject(parent) {}

void PagePreparer::prepare(const QList<int> &pages, const QSet<int> &pagesToCheck, const PageRenderer &renderer)
{
    const quint64 generation = m_generation.fetch_add(1) + 1;
    m_stopped = false;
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
    watcher->setFuture(QtConcurrent::run([this, self, deliver, generation, pages, pagesToCheck, renderer]() {
        for (const int index : pages) {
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
                    if (verdict.axisKnown && std::abs(verdict.deskewDegrees) >= kAutoDeskewDegrees) {
                        const double degrees = verdict.deskewDegrees;
                        deliver([this, index, degrees]() { emit pageSkewed(index, degrees); });
                        image = renderer(index, degrees);
                    } else if (!verdict.textLike) {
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
}

void PagePreparer::stop()
{
    m_stopped = true;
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
