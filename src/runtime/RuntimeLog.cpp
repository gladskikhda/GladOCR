#include "runtime/RuntimeLog.h"

#include <QQuickTextDocument>

namespace gladocr {

RuntimeLog::RuntimeLog(gladllm::RuntimeSettings &settings, QObject *parent) : gladllm::RuntimeLog(settings, parent) {}

void RuntimeLog::attachLogView(QQuickTextDocument *view)
{
    gladllm::RuntimeLog::attachLogView(view ? view->textDocument() : nullptr);
}

void RuntimeLog::attachJournalView(QQuickTextDocument *view)
{
    gladllm::RuntimeLog::attachJournalView(view ? view->textDocument() : nullptr);
}

}  // namespace gladocr
