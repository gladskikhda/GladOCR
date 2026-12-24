#include <QtTest>

#include <memory>

#include <QImage>

#include "app/LayoutController.h"
#include "config/RequestProfileStore.h"
#include "config/SettingsStore.h"
#include "gladllm/KnownModels.h"
#include "gladllm/LaunchProfileStore.h"
#include "gladllm/RuntimeController.h"
#include "gladllm/TaskRegistry.h"
#include "runtime/RuntimeHost.h"
#include "runtime/RuntimeSettingsAdapter.h"
#include "testsettings.h"

using namespace gladocr;
using gladllm::ConnectionMode;
using gladllm::KnownModels;
using gladllm::LaunchProfileStore;
using gladllm::RuntimeController;
using gladllm::TaskRegistry;

// The markup pass: the page goes out when its picture is there. The pass must
// not wait for the scope and must not send a page whose picture never came.
class TestLayoutController : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void thePassWaitsForThePicture();
    void thePagesGoOutInTheOrderOfTheScope();
    void thePictureOfAPageOutsideTheScopeIsDropped();
    void theDroppedPictureIsReleased();
    void theStopOfAPassThatWaitsForAPictureReleasesTheController();
    void thePassAnnouncesTheRequestItHolds();

private:
    TestSettingsIsolation m_settingsIsolation;
    QTemporaryDir m_dir;
    std::unique_ptr<SettingsStore> m_settings;
    std::unique_ptr<RuntimeSettingsAdapter> m_runtimeSettings;
    KnownModels m_models;
    TaskRegistry m_tasks;
    std::unique_ptr<LaunchProfileStore> m_launchProfiles;
    std::unique_ptr<RequestProfileStore> m_layoutProfiles;
    std::unique_ptr<RuntimeController> m_runtime;
    std::unique_ptr<LayoutController> m_layout;
};

void TestLayoutController::init()
{
    m_settings = std::make_unique<SettingsStore>();
    m_settings->setRuntimeRootDir(m_dir.filePath(QStringLiteral("runtime")));
    m_settings->setRuntimeModelsDir(m_dir.filePath(QStringLiteral("models")));
    // No connection is configured: the request of a page fails at once, which
    // is what says that the page went out.
    m_settings->setMode(ConnectionMode::External);
    m_settings->setBaseUrl(QString());
    m_runtimeSettings = std::make_unique<RuntimeSettingsAdapter>(*m_settings);
    m_tasks = TaskRegistry();
    registerTasks(m_tasks);
    m_launchProfiles = std::make_unique<LaunchProfileStore>(*m_runtimeSettings, m_models);
    m_layoutProfiles = std::make_unique<RequestProfileStore>(*m_settings, ConnectionRole::Layout);
    m_runtime = std::make_unique<RuntimeController>(*m_runtimeSettings, *m_launchProfiles, m_tasks, m_models);
    m_layout = std::make_unique<LayoutController>(*m_layoutProfiles, *m_runtime);
}

void TestLayoutController::cleanup()
{
    m_layout.reset();
    m_runtime.reset();
    m_layoutProfiles.reset();
    m_launchProfiles.reset();
    m_runtimeSettings.reset();
    m_settings.reset();
}

void TestLayoutController::thePassWaitsForThePicture()
{
    QSignalSpy finished(m_layout.get(), &LayoutController::layoutFinished);
    m_layout->layoutPages({0}, QStringLiteral("system"), QStringLiteral("prompt"));
    QVERIFY(m_layout->busy());
    QCOMPARE(finished.count(), 0);

    // Nothing was sent: the picture of the page has not come.
    QTest::qWait(50);
    QCOMPARE(finished.count(), 0);

    m_layout->setPageImage(0, QImage(32, 32, QImage::Format_RGB32));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QCOMPARE(finished.at(0).at(0).toInt(), 0);
    QVERIFY(!m_layout->busy());
}

void TestLayoutController::thePagesGoOutInTheOrderOfTheScope()
{
    QSignalSpy finished(m_layout.get(), &LayoutController::layoutFinished);
    m_layout->layoutPages({0, 1}, QStringLiteral("system"), QStringLiteral("prompt"));

    m_layout->setPageImage(1, QImage(32, 32, QImage::Format_RGB32));
    QTest::qWait(50);
    // The second page waits for the first one: the pass sends one request at
    // a time.
    QCOMPARE(finished.count(), 0);

    m_layout->setPageImage(0, QImage(32, 32, QImage::Format_RGB32));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 5000);
    QCOMPARE(finished.at(0).at(0).toInt(), 0);
    QCOMPARE(finished.at(1).at(0).toInt(), 1);
}

void TestLayoutController::thePictureOfAPageOutsideTheScopeIsDropped()
{
    QSignalSpy finished(m_layout.get(), &LayoutController::layoutFinished);
    m_layout->layoutPages({0}, QStringLiteral("system"), QStringLiteral("prompt"));

    m_layout->setPageImage(7, QImage(32, 32, QImage::Format_RGB32));
    QTest::qWait(50);
    QCOMPARE(finished.count(), 0);

    m_layout->setPageImage(0, QImage(32, 32, QImage::Format_RGB32));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
}

void TestLayoutController::theDroppedPictureIsReleased()
{
    QSignalSpy released(m_layout.get(), &LayoutController::pageReleased);
    m_layout->layoutPages({0}, QStringLiteral("system"), QStringLiteral("prompt"));

    // The picture of a page outside the scope is dropped: the room it held is
    // given back, or a preparation that waits for it would stand still.
    m_layout->setPageImage(7, QImage(32, 32, QImage::Format_RGB32));
    QTRY_COMPARE_WITH_TIMEOUT(released.count(), 1, 5000);
    QCOMPARE(released.at(0).at(0).toInt(), 7);
}

void TestLayoutController::theStopOfAPassThatWaitsForAPictureReleasesTheController()
{
    QSignalSpy finished(m_layout.get(), &LayoutController::layoutFinished);
    m_layout->layoutPages({0}, QStringLiteral("system"), QStringLiteral("prompt"));
    QVERIFY(m_layout->busy());

    // The pass waits for the picture of the page; the stop ends it.
    m_layout->stop();
    QVERIFY(!m_layout->busy());
    QCOMPARE(finished.count(), 0);
}

// The status line names the model while the request is out: the controller
// must say that it holds one, and that it holds none again.
void TestLayoutController::thePassAnnouncesTheRequestItHolds()
{
    QSignalSpy finished(m_layout.get(), &LayoutController::layoutFinished);
    QList<bool> held;
    connect(m_layout.get(), &LayoutController::requestStateChanged, this, [&]() { held.append(m_layout->requestInFlight()); });

    m_layout->layoutPages({0}, QStringLiteral("system"), QStringLiteral("prompt"));

    // The pass waits for the picture: it holds no request.
    QVERIFY(!m_layout->requestInFlight());
    QVERIFY(held.isEmpty());

    m_layout->setPageImage(0, QImage(32, 32, QImage::Format_RGB32));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);

    // The request went out and came back: the line may name the preparation
    // again.
    QCOMPARE(held, (QList<bool>{true, false}));
    QVERIFY(!m_layout->requestInFlight());
}

QTEST_MAIN(TestLayoutController)
#include "test_layout_controller.moc"
