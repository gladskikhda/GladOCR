// The window placement, end to end.
//
// The QML restores the geometry through the placement rules, and the rules
// work on the native frame: the title bar is what used to leave the screen,
// while the QML coordinates are the client area inside it. The test covers the
// bridge (the window is handed to the rules from the QML), the first start
// and the repair of a position that is not on a screen anymore.

#include <QDir>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlError>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScreen>
#include <QtTest>

#include <memory>

#include "config/SettingsStore.h"
#include "gladui/ModuleResources.h"
#include "gladui/WindowPlacement.h"
#include "testsettings.h"

using namespace gladocr;

namespace {

const char *kWindowQml = R"(import QtQuick
import QtQuick.Window
import GladOCR

Window {
    id: win
    width: 1360
    height: 820
    visible: true
    WindowSettings {
        id: settings
        window: win
    }
}
)";

}  // namespace

class TestWindowSettingsQml : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void firstStartKeepsTheWindowOnTheScreen();
    void anOffScreenPositionIsMovedBack();
    void anUnreachablePositionIsNotPersisted();

private:
    QQuickWindow *createWindow();

    TestSettingsIsolation m_settingsIsolation;
    std::unique_ptr<SettingsStore> m_settings;
    std::unique_ptr<gladui::WindowPlacement> m_placement;
    std::unique_ptr<QQmlEngine> m_engine;
    QStringList m_warnings;
};

void TestWindowSettingsQml::initTestCase()
{
    m_settings = std::make_unique<SettingsStore>();
    gladuiInitResources();
    m_placement = std::make_unique<gladui::WindowPlacement>();
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "Settings", m_settings.get());
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "WindowPlacement", m_placement.get());

    // The window is loaded from the source tree, so the test covers the
    // shipped QML rather than a copy.
    const QString qmlRoot = QFINDTESTDATA(QStringLiteral("../src/qml"));
    QVERIFY2(!qmlRoot.isEmpty(), "the QML sources are not found");
    qmlRegisterType(QUrl::fromLocalFile(qmlRoot + QStringLiteral("/WindowSettings.qml")), "GladOCR", 1, 0, "WindowSettings");

    m_engine = std::make_unique<QQmlEngine>();
    m_engine->addImportPath(QStringLiteral("qrc:/qt/qml"));
    m_engine->addImportPath(QString::fromUtf8(GLADUI_QML_IMPORT_DIR));
    connect(m_engine.get(), &QQmlEngine::warnings, this, [this](const QList<QQmlError> &reported) {
        for (const QQmlError &error : reported)
            m_warnings.append(error.toString());
    });
}

void TestWindowSettingsQml::cleanupTestCase()
{
    m_engine.reset();
    m_placement.reset();
    m_settings.reset();
}

QQuickWindow *TestWindowSettingsQml::createWindow()
{
    QQmlComponent component(m_engine.get());
    component.setData(QByteArray(kWindowQml), QUrl::fromLocalFile(QFINDTESTDATA(QStringLiteral("../src/qml")) + QStringLiteral("/host.qml")));
    if (!component.isReady()) {
        m_warnings.append(component.errorString());
        return nullptr;
    }

    QObject *object = component.create();
    if (!object)
        m_warnings.append(component.errorString());
    return qobject_cast<QQuickWindow *>(object);
}

void TestWindowSettingsQml::firstStartKeepsTheWindowOnTheScreen()
{
    QVERIFY(!QGuiApplication::screens().isEmpty());
    m_settings->setWindowWidth(0);
    m_settings->setWindowHeight(0);

    QQuickWindow *window = createWindow();
    QVERIFY2(window, qPrintable(m_warnings.join(QLatin1Char('\n'))));

    const QRect available = QGuiApplication::primaryScreen()->availableGeometry();
    const QString message = QStringLiteral("the window is at %1,%2 %3x%4, the screen is %5,%6 %7x%8")
                                .arg(window->x())
                                .arg(window->y())
                                .arg(window->width())
                                .arg(window->height())
                                .arg(available.x())
                                .arg(available.y())
                                .arg(available.width())
                                .arg(available.height());
    QVERIFY2(available.contains(window->frameGeometry()), qPrintable(message));
    delete window;
}

void TestWindowSettingsQml::anOffScreenPositionIsMovedBack()
{
    m_settings->setWindowWidth(1360);
    m_settings->setWindowHeight(820);
    m_settings->setWindowX(5000);
    m_settings->setWindowY(5000);

    QQuickWindow *window = createWindow();
    QVERIFY2(window, qPrintable(m_warnings.join(QLatin1Char('\n'))));

    const QRect available = QGuiApplication::primaryScreen()->availableGeometry();
    QVERIFY2(available.contains(window->frameGeometry()), "the window has to come back to the screen");
    delete window;
}

void TestWindowSettingsQml::anUnreachablePositionIsNotPersisted()
{
    m_settings->setWindowWidth(1360);
    m_settings->setWindowHeight(820);
    m_settings->setWindowX(120);
    m_settings->setWindowY(140);

    QQuickWindow *window = createWindow();
    QVERIFY2(window, qPrintable(m_warnings.join(QLatin1Char('\n'))));

    // The item that keeps the geometry: the QML function that saves it is
    // what the test calls.
    QQmlContext *context = m_engine->contextForObject(window);
    QVERIFY(context);
    QQmlExpression expression{context, window, QStringLiteral("settings")};
    QObject *placement = expression.evaluate().value<QObject *>();
    QVERIFY(placement);
    QVERIFY(QMetaObject::invokeMethod(placement, "saveSettings"));

    // The window sits on the screen: the position is stored.
    QCOMPARE(m_settings->windowX(), window->x());
    QCOMPARE(m_settings->windowY(), window->y());

    // The window is dragged off the screen: the stored position stays at the
    // one that could be used.
    window->setPosition(5000, 5000);
    QVERIFY(QMetaObject::invokeMethod(placement, "saveSettings"));
    QCOMPARE(m_settings->windowX(), 120);
    QCOMPARE(m_settings->windowY(), 140);

    delete window;
}

QTEST_MAIN(TestWindowSettingsQml)
#include "test_window_settings_qml.moc"
