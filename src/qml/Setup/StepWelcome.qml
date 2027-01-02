pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import GladOCR
import GladUI

Item {
    id: root

    // 0 = managed, download llama.cpp via the app
    // 1 = external server
    property int choice: -1
    property bool complete: choice >= 0

    onChoiceChanged: {
        if (root.choice >= 0)
            root.applyChoice()
    }

    function applyChoice() {
        Settings.setRuntimeModeForAllRoles((root.choice === 1) ? "external" : "managed")
    }

    implicitHeight: contentColumn.implicitHeight + 40

    ColumnLayout {
        id: contentColumn
        anchors.fill: parent
        anchors.margins: 20
        spacing: Theme.spacingMedium

        GladLabel {
            Layout.fillWidth: true
            text: qsTr("Welcome to GladOCR")
            font.pixelSize: Theme.headingSize3
            font.bold: true
            color: Theme.textPrimary
        }

        GladLabel {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.textSecondary
            text: qsTr("Choose your interface settings and how you want to run the recognition LLM.")
        }

        AppearanceSettings {
            Layout.fillWidth: true
            language: Settings.language
            themeMode: Settings.themeMode
            onLanguageActivated: (langId) => {
                Settings.language = langId
                I18n.setLanguage(langId)
            }
            onThemeActivated: (mode) => {
                UiController.mode = mode
            }
        }

        GladLabel {
            Layout.fillWidth: true
            text: qsTr("Server mode")
            font.bold: true
            color: Theme.textPrimary
        }

        Repeater {
            model: [
                {
                    title: qsTr("Managed local server (GladOCR downloads llama.cpp)"),
                    hint: qsTr("A prebuilt llama.cpp and OCR models are downloaded and managed by the app.")
                },
                {
                    title: qsTr("External OpenAI-compatible server"),
                    hint: qsTr("Connect to an existing server you run yourself.")
                }
            ]

            delegate: Rectangle {
                id: choiceCard

                required property int index
                required property var modelData

                Layout.fillWidth: true
                Layout.preferredHeight: Math.max(Theme.px(78), cardRow.implicitHeight + 2 * Theme.spacingMedium)
                radius: Theme.radius
                color: root.choice === choiceCard.index
                       ? Theme.surfaceSunken
                       : (mouse.containsMouse ? Theme.surfaceAlt : Theme.surface)
                border.color: root.choice === choiceCard.index
                              ? Theme.accent : Theme.border
                border.width: root.choice === choiceCard.index ? 2 : 1

                MouseArea {
                    id: mouse
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: root.choice = choiceCard.index
                }

                RowLayout {
                    id: cardRow
                    anchors.fill: parent
                    anchors.margins: Theme.spacingMedium
                    anchors.rightMargin: 20
                    spacing: Theme.spacing

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spacingSmall
                        GladLabel {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: choiceCard.modelData.title
                            font.bold: true
                            color: Theme.textPrimary
                        }
                        GladLabel {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            font.pixelSize: Theme.captionSize
                            color: Theme.helpColor
                            text: choiceCard.modelData.hint
                        }
                    }

                    Icon {
                        visible: root.choice === choiceCard.index
                        name: "check"
                        size: Theme.iconSizeMedium
                        color: Theme.accent
                    }
                }
            }
        }

        Item { Layout.fillHeight: true }
    }
}
