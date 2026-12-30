pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls

TabBar {
    id: root

    required property var titles

    implicitHeight: Math.max(Theme.px(32), contentHeight)

    background: Rectangle {
        color: "transparent"
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: Theme.divider
        }
    }

    component TabItem: TabButton {
        id: tabItem

        required property string modelData

        implicitHeight: Math.max(Theme.px(32), contentItem.implicitHeight + topPadding + bottomPadding)
        leftPadding: 12
        rightPadding: 12
        topPadding: 4
        bottomPadding: 4
        text: tabItem.modelData

        background: Item {}

        contentItem: Text {
            text: tabItem.text
            font.pixelSize: Theme.bodySmallSize
            font.bold: tabItem.checked
            color: tabItem.checked ? Theme.textPrimary : Theme.textSecondary
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideNone
        }

        indicator: Rectangle {
            visible: tabItem.checked
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            height: 2
            radius: 1
            color: Theme.accent
        }
    }

    Repeater {
        model: root.titles
        TabItem {}
    }
}
