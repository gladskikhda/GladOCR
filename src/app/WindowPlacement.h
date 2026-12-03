#pragma once

#include <QList>
#include <QMargins>
#include <QObject>
#include <QRect>
#include <QSize>

namespace gladocr {

// The rules that keep the main window on a screen.
//
// The QML Window.x/y is the origin of the client area, while the native frame
// (the title bar) sits outside it: a window placed at (0,0) has its title bar
// off the screen. Every rule therefore works on the frame and hands back the
// client rect.
class WindowPlacement : public QObject
{
    Q_OBJECT

public:
    // A screen, as the rules need it: the whole area, the part of it that is
    // not covered by a panel, and whether it is the primary one.
    struct Screen {
        QRect geometry;
        QRect available;
        bool primary = false;
    };

    explicit WindowPlacement(QObject *parent = nullptr);

    // The rules on plain data, so the tests can drive them without a display.
    // The frame margins say how far the native frame reaches out around the
    // client area.
    static QRect firstStartOn(const QSize &requested, const QMargins &frame, const QList<Screen> &screens);
    static QRect restoreOn(const QRect &requested, const QMargins &frame, const QList<Screen> &screens);
    static bool reachableOn(const QRect &client, const QMargins &frame, const QList<Screen> &screens);

    // The same rules for the live window.
    Q_INVOKABLE QRect firstStart(QObject *window, int width, int height) const;
    Q_INVOKABLE QRect restore(QObject *window, int x, int y, int width, int height) const;
    Q_INVOKABLE bool isReachable(QObject *window) const;

private:
    static QMargins frameMargins(const QObject *window);
};

}  // namespace gladocr
