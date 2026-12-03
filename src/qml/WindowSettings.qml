pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
import QtQuick.Controls

import GladOCR

Item
{
    property Window window

    // Suppress save-timer arming while saved geometry is being restored at
    // startup, so it doesn't overwrite the "never positioned" sentinel.
    property bool _restoring: true

    // The last geometry seen in the Windowed state. While maximized/fullscreen
    // the live width/height are the blown-up ones, so the save path falls back
    // to this — without it a first session that goes straight to maximized
    // never persists a size, and the next launch loses the maximized state too.
    property rect lastWindowed: Qt.rect(0, 0, 0, 0)

    Component.onCompleted:
    {
        lastWindowed = Qt.rect(window.x, window.y, window.width, window.height);
        // The placement rules live in WindowPlacement: they work on the native
        // frame, which is where the title bar is, and the QML coordinates are
        // the client area inside it.
        const rect = (Settings.windowWidth > 0 && Settings.windowHeight > 0)
            ? WindowPlacement.restore(window, Settings.windowX, Settings.windowY,
                                      Settings.windowWidth, Settings.windowHeight)
            : WindowPlacement.firstStart(window, window.width, window.height);
        window.x = rect.x;
        window.y = rect.y;
        window.width = rect.width;
        window.height = rect.height;
        window.visibility = Settings.windowState;
        _restoring = false
    }

    Connections
    {
        target: window
        function onXChanged(x) { trackWindowed(); if (_restoring) return; saveSettingsTimer.restart() }
        function onYChanged(y) { trackWindowed(); if (_restoring) return; saveSettingsTimer.restart() }
        function onWidthChanged() { trackWindowed(); if (_restoring) return; saveSettingsTimer.restart() }
        function onHeightChanged() { trackWindowed(); if (_restoring) return; saveSettingsTimer.restart() }
        function onVisibilityChanged() { trackWindowed(); if (_restoring) return; saveSettingsTimer.restart() }
    }

    Timer
    {
        id: saveSettingsTimer
        interval: 1000
        repeat: false
        onTriggered: saveSettings()
    }

    function trackWindowed() {
        if (window.visibility === ApplicationWindow.Windowed)
            lastWindowed = Qt.rect(window.x, window.y, window.width, window.height)
    }

    function saveSettings() {
        if (window.visibility === ApplicationWindow.Windowed) {
            lastWindowed = Qt.rect(window.x, window.y, window.width, window.height);
            // A position the user cannot reach is not persisted: the stored
            // coordinates stay at the last one that could be used, so the
            // window cannot come back off the screen.
            if (WindowPlacement.isReachable(window)) {
                Settings.windowX = window.x;
                Settings.windowY = window.y;
            }
            Settings.windowWidth = window.width;
            Settings.windowHeight = window.height;
            Settings.windowState = window.visibility;
        } else if (window.visibility === ApplicationWindow.FullScreen
                   || window.visibility === ApplicationWindow.Maximized) {
            if (lastWindowed.width > 0 && lastWindowed.height > 0) {
                Settings.windowX = lastWindowed.x;
                Settings.windowY = lastWindowed.y;
                Settings.windowWidth = lastWindowed.width;
                Settings.windowHeight = lastWindowed.height;
            }
            Settings.windowState = window.visibility;
        }
    }
}
