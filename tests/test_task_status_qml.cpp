// The status line of the markup pass: it must name what the user waits for
// in every phase, and it must never offer a counter that cannot move as
// progress.
//
// The preparation of the pages runs one page ahead of the model: the room is
// one page wide, so while the model loads and answers the first page, the
// preparation stands still and its count is frozen. The line named that
// count, and the user watched «Preparing 2 / 411» for as long as the model
// took.
//
// The file is read from the source tree, so the test covers the shipped QML.

#include <memory>
#include <QDir>
#include <QQmlEngine>
#include <QQmlError>
#include <QQuickStyle>
#include <QTranslator>
#include <QtTest>

namespace {

// The controller the line reads: the counts of the preparation, of the
// markup, and the state of the request.
class FakeController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool autoPipelineRunning READ autoPipelineRunning NOTIFY stateChanged)
    Q_PROPERTY(QString autoPipelineStageTitle READ autoPipelineStageTitle NOTIFY stateChanged)
    Q_PROPERTY(int autoPipelineProgressTotal READ autoPipelineProgressTotal NOTIFY stateChanged)
    Q_PROPERTY(int autoPipelineProgressDone READ autoPipelineProgressDone NOTIFY stateChanged)
    Q_PROPERTY(int autoPipelineStageIndex READ autoPipelineStageIndex NOTIFY stateChanged)
    Q_PROPERTY(int autoPipelineStageCount READ autoPipelineStageCount NOTIFY stateChanged)
    Q_PROPERTY(QString autoPipelineMessage READ autoPipelineMessage NOTIFY stateChanged)
    Q_PROPERTY(bool importing READ importing NOTIFY stateChanged)
    Q_PROPERTY(int importProgressDone READ importProgressDone NOTIFY stateChanged)
    Q_PROPERTY(int importProgressTotal READ importProgressTotal NOTIFY stateChanged)
    Q_PROPERTY(bool checkRunning READ checkRunning NOTIFY stateChanged)
    Q_PROPERTY(bool checkDecisionPhase READ checkDecisionPhase NOTIFY stateChanged)
    Q_PROPERTY(bool checkFixPhase READ checkFixPhase NOTIFY stateChanged)
    Q_PROPERTY(bool checkReadPhase READ checkReadPhase NOTIFY stateChanged)
    Q_PROPERTY(int checkProgressDone READ checkProgressDone NOTIFY stateChanged)
    Q_PROPERTY(int checkProgressTotal READ checkProgressTotal NOTIFY stateChanged)
    Q_PROPERTY(bool checkFinished READ checkFinished NOTIFY stateChanged)
    Q_PROPERTY(bool checkBusy READ checkBusy NOTIFY stateChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY stateChanged)
    Q_PROPERTY(bool layoutBusy READ layoutBusy NOTIFY stateChanged)
    Q_PROPERTY(int layoutProgressDone READ layoutProgressDone NOTIFY stateChanged)
    Q_PROPERTY(int layoutProgressTotal READ layoutProgressTotal NOTIFY stateChanged)
    Q_PROPERTY(int layoutPreparedDone READ layoutPreparedDone NOTIFY stateChanged)
    Q_PROPERTY(int layoutPreparedTotal READ layoutPreparedTotal NOTIFY stateChanged)
    Q_PROPERTY(bool layoutRequestInFlight READ layoutRequestInFlight NOTIFY stateChanged)

public:
    bool autoPipelineRunning() const { return false; }
    QString autoPipelineStageTitle() const { return QString(); }
    int autoPipelineProgressTotal() const { return 0; }
    int autoPipelineProgressDone() const { return 0; }
    int autoPipelineStageIndex() const { return 0; }
    int autoPipelineStageCount() const { return 0; }
    QString autoPipelineMessage() const { return QString(); }
    bool importing() const { return false; }
    int importProgressDone() const { return 0; }
    int importProgressTotal() const { return 0; }
    bool checkRunning() const { return false; }
    bool checkDecisionPhase() const { return false; }
    bool checkFixPhase() const { return false; }
    bool checkReadPhase() const { return false; }
    int checkProgressDone() const { return 0; }
    int checkProgressTotal() const { return 0; }
    bool checkFinished() const { return false; }
    bool checkBusy() const { return false; }
    bool busy() const { return false; }
    QString statusMessage() const { return m_statusMessage; }
    bool layoutBusy() const { return m_layoutBusy; }
    int layoutProgressDone() const { return m_layoutProgressDone; }
    int layoutProgressTotal() const { return m_layoutProgressTotal; }
    int layoutPreparedDone() const { return m_layoutPreparedDone; }
    int layoutPreparedTotal() const { return m_layoutPreparedTotal; }
    bool layoutRequestInFlight() const { return m_layoutRequestInFlight; }

    void setStatusMessage(const QString &message)
    {
        if (m_statusMessage == message)
            return;
        m_statusMessage = message;
        emit stateChanged();
    }

    // The state of the markup pass: what the preparation has handed over,
    // what the model has marked up, and whether the model holds the request.
    void setLayout(bool busy, int progressDone, int progressTotal, int preparedDone, int preparedTotal, bool requestInFlight)
    {
        if (m_layoutBusy == busy && m_layoutProgressDone == progressDone && m_layoutProgressTotal == progressTotal && m_layoutPreparedDone == preparedDone && m_layoutPreparedTotal == preparedTotal &&
            m_layoutRequestInFlight == requestInFlight)
            return;
        m_layoutBusy = busy;
        m_layoutProgressDone = progressDone;
        m_layoutProgressTotal = progressTotal;
        m_layoutPreparedDone = preparedDone;
        m_layoutPreparedTotal = preparedTotal;
        m_layoutRequestInFlight = requestInFlight;
        emit stateChanged();
    }

signals:
    void stateChanged();

private:
    QString m_statusMessage;
    bool m_layoutBusy = false;
    int m_layoutProgressDone = 0;
    int m_layoutProgressTotal = 0;
    int m_layoutPreparedDone = 0;
    int m_layoutPreparedTotal = 0;
    bool m_layoutRequestInFlight = false;
};

// The installer of the models: the line reads its queue before anything else.
class FakeModelInstaller : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool taskQueueActive READ taskQueueActive CONSTANT)
    Q_PROPERTY(QString statusMessage READ statusMessage CONSTANT)
    Q_PROPERTY(int taskQueueRemaining READ taskQueueRemaining CONSTANT)

public:
    bool taskQueueActive() const { return false; }
    QString statusMessage() const { return QString(); }
    int taskQueueRemaining() const { return 0; }
};

}  // namespace

class TestTaskStatusQml : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();

    void thePreparationNamesItsCount();
    void theModelHoldsTheLineWhileItAnswersTheFirstPage();
    void theMarkedUpPagesCountAfterTheFirstAnswer();
    void theCountNeverExceedsItsTotal();
    void theIdleLineIsTheStatusMessage();
    void theRussianCatalogCarriesTheLine();

private:
    QString line();

    std::unique_ptr<FakeController> m_controller;
    std::unique_ptr<FakeModelInstaller> m_modelInstaller;
    std::unique_ptr<QQmlEngine> m_engine;
    QObject *m_status = nullptr;
    QStringList m_warnings;
};

void TestTaskStatusQml::initTestCase()
{
    QQuickStyle::setStyle(QStringLiteral("Fusion"));

    const QString qmlRoot = QFINDTESTDATA(QStringLiteral("../src/qml"));
    QVERIFY(!qmlRoot.isEmpty());

    m_controller = std::make_unique<FakeController>();
    m_modelInstaller = std::make_unique<FakeModelInstaller>();
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "Controller", m_controller.get());
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "ModelInstaller", m_modelInstaller.get());

    const QUrl statusUrl = QUrl::fromLocalFile(qmlRoot + QStringLiteral("/TaskStatus.qml"));
    qmlRegisterSingletonType(statusUrl, "GladOCR", 1, 0, "TaskStatus");

    m_engine = std::make_unique<QQmlEngine>();
    connect(m_engine.get(), &QQmlEngine::warnings, this, [this](const QList<QQmlError> &reported) {
        for (const QQmlError &error : reported)
            m_warnings.append(error.toString());
    });

    m_status = m_engine->singletonInstance<QObject *>(QStringLiteral("GladOCR"), QStringLiteral("TaskStatus"));
    QVERIFY(m_status);
}

// The mapping must load and run without a word of complaint: a broken branch
// the test happens not to call would otherwise stay unnoticed.
void TestTaskStatusQml::cleanup()
{
    QVERIFY2(m_warnings.isEmpty(), qPrintable(m_warnings.join(QStringLiteral("; "))));
}

QString TestTaskStatusQml::line()
{
    QVariant result;
    const bool ok = QMetaObject::invokeMethod(m_status, "text", Q_RETURN_ARG(QVariant, result));
    if (!QTest::qVerify(ok, "text()", "the status line has a text()", __FILE__, __LINE__))
        return QString();
    return result.toString();
}

// Before the first request goes out, the preparation is what the user waits
// for, and its count moves.
void TestTaskStatusQml::thePreparationNamesItsCount()
{
    m_controller->setLayout(true, 0, 411, 2, 411, false);
    QCOMPARE(line(), QStringLiteral("Preparing 2 / 411"));
}

// While the model loads and answers the first page, the preparation cannot
// advance: the line must name the model, not the frozen count.
void TestTaskStatusQml::theModelHoldsTheLineWhileItAnswersTheFirstPage()
{
    m_controller->setLayout(true, 0, 411, 2, 411, true);
    const QString text = line();
    QCOMPARE(text, QStringLiteral("Waiting for the first markup"));
    QVERIFY2(!text.contains(QStringLiteral("411")), qPrintable(text));
}

// The first page is marked up: the line counts the pages again.
void TestTaskStatusQml::theMarkedUpPagesCountAfterTheFirstAnswer()
{
    m_controller->setLayout(true, 1, 411, 2, 411, true);
    QCOMPARE(line(), QStringLiteral("Markup 1 / 411"));
}

// A count may not pass its total.
void TestTaskStatusQml::theCountNeverExceedsItsTotal()
{
    m_controller->setLayout(true, 0, 411, 411, 411, false);
    QCOMPARE(line(), QStringLiteral("Preparing 411 / 411"));

    m_controller->setLayout(true, 411, 411, 411, 411, false);
    QCOMPARE(line(), QStringLiteral("Markup 411 / 411"));
}

// The idle line is the message of the app.
void TestTaskStatusQml::theIdleLineIsTheStatusMessage()
{
    m_controller->setLayout(false, 0, 0, 0, 0, false);
    m_controller->setStatusMessage(QStringLiteral("Ready"));
    QCOMPARE(line(), QStringLiteral("Ready"));
}

// The shipped app must not fall back to English: the catalog carries the
// Russian word of the line.
void TestTaskStatusQml::theRussianCatalogCarriesTheLine()
{
    QTranslator translator;
    QVERIFY2(translator.load(QStringLiteral(GLADOCR_QM_FILE)), GLADOCR_QM_FILE);
    QCOMPARE(translator.translate("TaskStatus", "Waiting for the first markup"), QString::fromUtf8("Ожидание первой разметки"));

    QVERIFY(QCoreApplication::installTranslator(&translator));
    m_controller->setLayout(true, 0, 411, 2, 411, true);
    m_engine->retranslate();
    QCOMPARE(line(), QString::fromUtf8("Ожидание первой разметки"));
    QCoreApplication::removeTranslator(&translator);
}

QTEST_MAIN(TestTaskStatusQml)
#include "test_task_status_qml.moc"
