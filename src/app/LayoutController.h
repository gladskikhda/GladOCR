#pragma once

#include <memory>
#include <QFutureWatcher>
#include <QHash>
#include <QImage>
#include <QList>

#include "app/ModelRequestController.h"
#include "core/CheckRequest.h"
#include "core/CheckResult.h"
#include "core/ModelProfiles.h"
#include "models/LayoutModel.h"

namespace gladocr {

class RequestProfileStore;

// The manual page-markup pass ("layout" role in the model profile): a full
// page image per request, the reply parsed into boxes by the caller. Resolves
// its own ConnectionRole::Layout — the layout model is configured separately
// in Settings → Layout model, and for the models that ship a layout role
// (TeleOCR) it is the same weights as block recognition, only the prompt
// differs.
class LayoutController : public ModelRequestController
{
    Q_OBJECT

public:
    explicit LayoutController(RequestProfileStore &requestProfiles, gladllm::RuntimeController &runtime, QObject *parent = nullptr);

    // The pages of the scope. The picture of a page arrives separately: the
    // preparation of the pages runs ahead of the pass, and the page goes out
    // as soon as its picture is there.
    void layoutPages(const QList<int> &pages, const QString &systemPrompt, const QString &prompt);

    void stop();

    int progressDone() const { return m_progressDone; }
    int progressTotal() const { return m_progressTotal; }

    // The pass holds a request: the connection is being resolved (the model
    // loads inside that resolution) or the model is answering. The
    // preparation of the pages cannot advance while the request holds the
    // room — the room is one page wide.
    bool requestInFlight() const { return m_requestInFlight; }

    // The layout role of the active profile: the prompt and the parser the
    // markup pass runs with (ADR 213).
    const ModelProfiles::Role *role() const;
    bool available() const;

public slots:
    // The picture of a page, ready to be sent. A picture of a page that is
    // not in the scope is dropped.
    void setPageImage(int pageIndex, const QImage &image);

signals:
    void layoutFinished(int pageIndex, const QString &rawText);
    void progressChanged();
    // The pass holds a request, or it holds none: the status line names the
    // model, not the preparation, while the request is out.
    void requestStateChanged();
    // The picture of the page left the controller — it went out with the
    // request, it failed to render, or it was dropped: the preparation of the
    // pages may ready the next one. The preparation runs one page ahead of the
    // markup and no further — a 300 DPI A4 page is 35 MB and the model needs
    // seconds per page.
    void pageReleased(int pageIndex);

private:
    void startNext();
    void abortRequest() override;
    void resetRun() override;

    void setRequestInFlight(bool inFlight);

    // Gives the pictures the controller holds back to the preparation: every
    // picture that leaves the controller — sent with a request, failed to
    // render, or dropped — opens the room for one more page.
    void releaseReadyPictures();

    RequestProfileStore &m_requestProfiles;
    std::unique_ptr<LayoutModel> m_model;
    QFutureWatcher<CheckResult> m_watcher;
    QList<int> m_queue;
    QHash<int, QImage> m_readyImages;
    bool m_requestInFlight = false;
    QString m_systemPrompt;
    QString m_prompt;
    int m_currentPage = -1;
    int m_progressDone = 0;
    int m_progressTotal = 0;
};

}  // namespace gladocr
