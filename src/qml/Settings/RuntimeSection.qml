pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import GladOCR
import "../Common"

Item {
    id: root

    signal edited()

    property var applySnapshot: null

    function takeApplySnapshot() {
        const modes = {}
        for (const role of Settings.taskRoles)
            modes[role] = Settings.runtimeModeForRole(role)
        root.applySnapshot = {
            connectionMode: Settings.connectionMode,
            roleModes: modes,
            channel: RuntimeInstaller.channel,
            backend: RuntimeInstaller.backend,
            selectedRelease: RuntimeInstaller.selectedRelease
        }
    }

    function restoreApplySnapshot() {
        if (!root.applySnapshot)
            return
        Settings.connectionMode = root.applySnapshot.connectionMode
        const modes = root.applySnapshot.roleModes
        if (modes) {
            for (const role of Settings.taskRoles) {
                if (modes[role] !== undefined)
                    Settings.setRuntimeModeForRole(role, modes[role])
            }
        }
        RuntimeInstaller.channel = root.applySnapshot.channel
        RuntimeInstaller.backend = root.applySnapshot.backend
        RuntimeInstaller.selectedRelease = root.applySnapshot.selectedRelease
        rtTab.syncControls()
    }

    function beginSession() {
        root.takeApplySnapshot()
    }

    function loadValues() {
        rtTab.loadValues()
        launchTab.loadValues()
        Runtime.refreshSingleInstanceLock()
    }

    function saveValues() {
        if (!launchTab.saveValues())
            return false
        rtTab.saveValues()
        return true
    }

    function cancelValues() {
        root.restoreApplySnapshot()
        rtTab.loadValues()
        launchTab.loadValues()
    }

    function resetValues() {
        Settings.resetRuntimeDefaults()
        rtTab.loadValues()
        launchTab.resetValues()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.spacing

        SettingsTabBar {
            id: tabBar
            Layout.fillWidth: true
            titles: [qsTr("Server"), qsTr("Launch parameters")]
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ScrollView {
                anchors.fill: parent
                visible: tabBar.currentIndex === 0
                contentWidth: availableWidth
                contentHeight: rtTab.implicitHeight
                ScrollBar.vertical.policy: ScrollBar.AsNeeded
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                RuntimeTab {
                    id: rtTab
                    width: parent.width
                    onEdited: root.edited()
                }
            }

            LaunchTab {
                id: launchTab
                anchors.fill: parent
                visible: tabBar.currentIndex === 1
                mode: Settings.connectionMode
                runtimeSectionAvailable: false
                onEdited: root.edited()
            }
        }
    }
}
