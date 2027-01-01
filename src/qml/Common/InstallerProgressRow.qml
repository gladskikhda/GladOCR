pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import GladOCR

import GladUI
RowLayout {
    id: root

    property bool busy: false
    property bool progressVisible: busy
    property real progress: 0
    property bool resumeVisible: false
    property bool cancelVisible: false

    signal resumeClicked()
    signal cancelClicked()

    spacing: Theme.spacingSmall

    ProgressBar {
        Layout.fillWidth: true
        Layout.preferredHeight: 12
        visible: root.progressVisible
        from: 0
        to: 1
        value: root.progress
    }

    GladButton {
        text: qsTr("Resume")
        emphasis: true
        visible: root.resumeVisible
        onClicked: root.resumeClicked()
    }

    GladButton {
        text: qsTr("Cancel")
        visible: root.cancelVisible
        onClicked: root.cancelClicked()
    }
}
