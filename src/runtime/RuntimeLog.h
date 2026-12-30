#pragma once

#include "gladllm/RuntimeLog.h"

class QQuickTextDocument;

namespace gladocr {

class RuntimeLog : public gladllm::RuntimeLog
{
    Q_OBJECT

public:
    explicit RuntimeLog(gladllm::RuntimeSettings &settings, QObject *parent = nullptr);

    using gladllm::RuntimeLog::attachJournalView;
    using gladllm::RuntimeLog::attachLogView;
    Q_INVOKABLE void attachLogView(QQuickTextDocument *view);
    Q_INVOKABLE void attachJournalView(QQuickTextDocument *view);
};

}  // namespace gladocr
