#include "app/LayoutController.h"

#include <QTimer>

#include "config/RequestProfileStore.h"

namespace gladocr {

using gladllm::ResolvedConnection;
using gladllm::RuntimeController;

namespace {

// TeleOCR's and MinerU's layout passes are calibrated on square 1036x1036
// inputs (upstream resizes the page hard, without keeping the aspect).
// Normalized block coordinates are invariant to that squeeze, so matching the
// training input costs nothing and keeps the boxes accurate.
constexpr int kLayoutImageSize = 1036;

}  // namespace

LayoutController::LayoutController(RequestProfileStore &requestProfiles, RuntimeController &runtime, QObject *parent)
    : ModelRequestController(runtime, "LayoutController", parent), m_requestProfiles(requestProfiles), m_model(std::make_unique<LayoutModel>())
{
    connect(&m_watcher, &QFutureWatcher<CheckResult>::finished, this, [this]() {
        setRequestInFlight(false);
        ++m_progressDone;
        emit progressChanged();
        if (stopRequested()) {
            emit statusRequested(StatusMessage::translate(trContext(), "Markup stopped."));
            finish();
            return;
        }
        const CheckResult result = watcherResult(m_watcher);
        if (result.status == CheckStatus::Failed) {
            emit statusRequested(result.errorMessage);
            emit layoutFinished(m_currentPage, QString());
        } else {
            // An empty reply means the model produced no usable markup; the
            // caller reports it as a failed page instead of wiping the blocks.
            // The reason is named: a page that stays unmarked and says
            // nothing is a silent failure (ADR 212). The empty answer of a
            // model that does not see the image looks exactly like this.
            if (result.status != CheckStatus::Recognized || result.text.isEmpty())
                emit statusRequested(StatusMessage::translate(trContext(), "The model returned no markup: the server's answer was empty."));
            emit layoutFinished(m_currentPage, result.status == CheckStatus::Recognized ? result.text : QString());
        }
        startNext();
    });
}

void LayoutController::layoutPages(const QList<int> &pages, const QString &systemPrompt, const QString &prompt)
{
    if (busy() || pages.isEmpty())
        return;

    m_systemPrompt = systemPrompt;
    m_prompt = prompt;
    releaseReadyPictures();
    m_queue = pages;
    setRequestInFlight(false);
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

const ModelProfiles::Role *LayoutController::role() const
{
    return ModelProfiles::roleFor(m_requestProfiles.activeProfileId(), QStringLiteral("layout"));
}

bool LayoutController::available() const
{
    return role() != nullptr;
}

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

    setRequestInFlight(true);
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
            setRequestInFlight(false);
            ++m_progressDone;
            emit progressChanged();
            emit layoutFinished(m_currentPage, QString());
            QTimer::singleShot(0, this, [this]() { startNext(); });
        });
}

void LayoutController::abortRequest()
{
    if (m_model)
        m_model->abort();
}

void LayoutController::resetRun()
{
    m_currentPage = -1;
    setRequestInFlight(false);
    releaseReadyPictures();
}

void LayoutController::setRequestInFlight(bool inFlight)
{
    if (m_requestInFlight == inFlight)
        return;
    m_requestInFlight = inFlight;
    emit requestStateChanged();
}

}  // namespace gladocr
