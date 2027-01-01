#include <QtTest>

#include "gladui/WindowPlacement.h"

using namespace gladui;

namespace {

// The frame of a normal window: the title bar above the client area and the
// border on the sides.
QMargins windowFrame()
{
    return QMargins(8, 31, 8, 0);
}

WindowPlacement::Screen screen(const QRect &available, bool primary = false)
{
    return {available, available, primary};
}

}  // namespace

class TestWindowPlacement : public QObject
{
    Q_OBJECT

private slots:
    void firstStartCentersTheFrame();
    void firstStartFitsTheScreen();
    void firstStartWithoutScreens();
    void restoreKeepsAReachablePosition();
    void restoreMovesAnUnreachableWindow();
    void restoreRepairsTheTopLeftCorner();
    void restoreShrinksAWindowThatDoesNotFit();
    void restoreKeepsAWindowOnASecondScreen();
    void restoreWithoutScreens();
    void reachableRejectsTheTopLeftCorner();
    void reachableRejectsAWindowOffTheScreen();
    void reachableAcceptsAWindowHangingOverTheEdge();
    void reachableAcceptsAWindowOnASecondScreen();

private:
    static void compareRect(const QRect &actual, const QRect &expected);
};

void TestWindowPlacement::compareRect(const QRect &actual, const QRect &expected)
{
    QCOMPARE(actual.x(), expected.x());
    QCOMPARE(actual.y(), expected.y());
    QCOMPARE(actual.width(), expected.width());
    QCOMPARE(actual.height(), expected.height());
}

void TestWindowPlacement::firstStartCentersTheFrame()
{
    const QList<WindowPlacement::Screen> screens = {screen(QRect(0, 0, 1920, 1040), true)};

    // The frame is 1376x851 and goes to the middle of the screen; the client
    // area sits inside it, below the title bar.
    compareRect(WindowPlacement::firstStartOn(QSize(1360, 820), windowFrame(), screens), QRect(280, 125, 1360, 820));
}

void TestWindowPlacement::firstStartFitsTheScreen()
{
    const QList<WindowPlacement::Screen> screens = {screen(QRect(0, 0, 1920, 1040), true)};

    // A window bigger than the screen is shrunk so that its frame fits.
    compareRect(WindowPlacement::firstStartOn(QSize(3000, 2000), windowFrame(), screens), QRect(8, 31, 1904, 1009));
}

void TestWindowPlacement::firstStartWithoutScreens()
{
    compareRect(WindowPlacement::firstStartOn(QSize(1360, 820), windowFrame(), {}), QRect(0, 0, 1360, 820));
}

void TestWindowPlacement::restoreKeepsAReachablePosition()
{
    const QList<WindowPlacement::Screen> screens = {screen(QRect(0, 0, 1920, 1040), true)};

    compareRect(WindowPlacement::restoreOn(QRect(100, 100, 1360, 820), windowFrame(), screens), QRect(100, 100, 1360, 820));
}

void TestWindowPlacement::restoreMovesAnUnreachableWindow()
{
    const QList<WindowPlacement::Screen> screens = {screen(QRect(0, 0, 1920, 1040), true)};

    // The window is on a screen that is gone: it comes back to the middle of
    // the one that is left.
    compareRect(WindowPlacement::restoreOn(QRect(3000, 100, 1360, 820), windowFrame(), screens), QRect(280, 125, 1360, 820));
}

void TestWindowPlacement::restoreRepairsTheTopLeftCorner()
{
    const QList<WindowPlacement::Screen> screens = {screen(QRect(0, 0, 1920, 1040), true)};

    // The client area in the corner of the screen puts the title bar above it,
    // off the screen: the window is moved back.
    compareRect(WindowPlacement::restoreOn(QRect(0, 0, 1360, 820), windowFrame(), screens), QRect(280, 125, 1360, 820));
}

void TestWindowPlacement::restoreShrinksAWindowThatDoesNotFit()
{
    const QList<WindowPlacement::Screen> screens = {screen(QRect(0, 0, 1920, 1040), true)};

    compareRect(WindowPlacement::restoreOn(QRect(100, 100, 3000, 2000), windowFrame(), screens), QRect(100, 100, 1904, 1009));
}

void TestWindowPlacement::restoreKeepsAWindowOnASecondScreen()
{
    const QList<WindowPlacement::Screen> screens = {screen(QRect(0, 0, 1920, 1040), true), screen(QRect(1920, 0, 1920, 1040))};

    compareRect(WindowPlacement::restoreOn(QRect(2000, 100, 1360, 820), windowFrame(), screens), QRect(2000, 100, 1360, 820));
}

void TestWindowPlacement::restoreWithoutScreens()
{
    compareRect(WindowPlacement::restoreOn(QRect(100, 100, 1360, 820), windowFrame(), {}), QRect(100, 100, 1360, 820));
}

void TestWindowPlacement::reachableRejectsTheTopLeftCorner()
{
    const QList<WindowPlacement::Screen> screens = {screen(QRect(0, 0, 1920, 1040), true)};

    QVERIFY(!WindowPlacement::reachableOn(QRect(0, 0, 1360, 820), windowFrame(), screens));
}

void TestWindowPlacement::reachableRejectsAWindowOffTheScreen()
{
    const QList<WindowPlacement::Screen> screens = {screen(QRect(0, 0, 1920, 1040), true)};

    QVERIFY(!WindowPlacement::reachableOn(QRect(3000, 100, 1360, 820), windowFrame(), screens));
}

void TestWindowPlacement::reachableAcceptsAWindowHangingOverTheEdge()
{
    const QList<WindowPlacement::Screen> screens = {screen(QRect(0, 0, 1920, 1040), true)};

    // The title bar is on the screen, so the window can be grabbed and moved
    // back even though its bottom hangs over the edge.
    QVERIFY(WindowPlacement::reachableOn(QRect(100, 900, 1360, 820), windowFrame(), screens));
}

void TestWindowPlacement::reachableAcceptsAWindowOnASecondScreen()
{
    const QList<WindowPlacement::Screen> screens = {screen(QRect(0, 0, 1920, 1040), true), screen(QRect(1920, 0, 1920, 1040))};

    QVERIFY(WindowPlacement::reachableOn(QRect(2000, 100, 1360, 820), windowFrame(), screens));
}

QTEST_MAIN(TestWindowPlacement)
#include "test_window_placement.moc"
