#pragma once

#include <QFuture>
#include <QFutureInterface>
#include <QObject>
#include <QString>

#include <QQmlEngine>

#include <memory>

#include "gladllm/CheckFailure.h"
#include "gladllm/ResolvedConnection.h"
#include "models/OcrModel.h"

namespace gladllm {
class RuntimeController;
}  // namespace gladllm

namespace gladocr {

class SettingsStore;
class RequestProfileStore;

struct SelfTestResult {
    bool ok = false;
    QString text;
    QString error;
    gladllm::CheckFailure failure = gladllm::CheckFailure::None;
};

class SelfTestController : public QObject
{
    Q_OBJECT
    // See UiController.h: registered by hand in main.cpp until the module
    // singletons get their create() factories (stage 4).

    Q_PROPERTY(bool selftestRunning READ selftestRunning NOTIFY selftestFinished)
    Q_PROPERTY(bool selftestOk READ selftestOk NOTIFY selftestFinished)
    Q_PROPERTY(QString selftestMessage READ selftestMessage NOTIFY selftestFinished)
    // What the last run's failure means, as a stable key ("portBusy",
    // "notEnoughMemory", …). The wizard's last step turns it into the
    // plain-language answer; the message above stays in the log.
    Q_PROPERTY(QString selftestFailure READ selftestFailure NOTIFY selftestFinished)

public:
    explicit SelfTestController(SettingsStore &settings, gladllm::RuntimeController &runtime, RequestProfileStore &requestProfiles, QObject *parent = nullptr);

    QFuture<SelfTestResult> runSelfTest();
    Q_INVOKABLE void runSelfTestQml();
    // Throws the last run's verdict away: a wizard that opens again must not
    // show the message of a run that belongs to the previous visit, and must
    // not be able to open its Finish gate with it.
    Q_INVOKABLE void resetSelfTest();

    bool selftestRunning() const { return m_selftestRunning; }
    bool selftestOk() const { return m_selftestOk; }
    QString selftestMessage() const { return m_selftestMessage; }
    QString selftestFailure() const { return m_selftestFailure; }

    void retranslate();

signals:
    void selftestFinished();

private:
    void runSelfTestRequest(const gladllm::ResolvedConnection &conn, std::shared_ptr<QFutureInterface<SelfTestResult>> promise);
    static QImage makeTestImage();

private:
    SettingsStore &m_settings;
    gladllm::RuntimeController &m_runtime;
    RequestProfileStore &m_requestProfiles;
    std::unique_ptr<OcrModel> m_selftestModel;

    bool m_selftestRunning = false;
    bool m_selftestOk = false;
    QString m_selftestMessage;
    QString m_selftestFailure;
};

}  // namespace gladocr