pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import GladOCR
import GladUI

Item {
    id: root

    signal edited()

    property bool loading: false

    // The thinking budget is a level, not a token count: the row of buttons
    // picks the level, the level maps onto the tokens the model may spend.
    property int fixReasoningIndex: 0
    property int readReasoningIndex: 0

    readonly property var reasoningBudgetSteps: [0, 128, 256, 512]
    readonly property var reasoningOptions: [
        { label: qsTr("Off") },
        { label: qsTr("Low") },
        { label: qsTr("Medium") },
        { label: qsTr("High") }
    ]

    // The remedy of a type: the segment of the row. The index of the segment
    // is the value of the action (ADR 343).
    readonly property var actionOptions: [
        { label: qsTr("Nothing") },
        { label: qsTr("Fix") },
        { label: qsTr("Read") }
    ]

    // The column of the names: the names are short, and a column of its own
    // keeps the action segments in one column right next to them instead of
    // at the far edge of the window.
    readonly property int nameColumnWidth: 200

    function reasoningIndexFor(tokens) {
        const index = root.reasoningBudgetSteps.indexOf(tokens)
        return index >= 0 ? index : 0
    }

    function loadValues() {
        loading = true
        showConfidenceCheckBox.checked = Settings.showConfidence
        root.fixReasoningIndex = root.reasoningIndexFor(Settings.fixReasoningBudgetTokens)
        root.readReasoningIndex = root.reasoningIndexFor(Settings.readReasoningBudgetTokens)
        loading = false
    }

    function saveValues() {
        Settings.showConfidence = showConfidenceCheckBox.checked
        Settings.fixReasoningBudgetTokens = root.reasoningBudgetSteps[root.fixReasoningIndex]
        Settings.readReasoningBudgetTokens = root.reasoningBudgetSteps[root.readReasoningIndex]
    }

    function resetValues() {
        // Write through at once (like Verification.resetToDefaults()):
        // Cancel after Reset must not resurrect the old values from settings.
        Settings.fixReasoningBudgetTokens = 256
        Settings.readReasoningBudgetTokens = 256
        root.fixReasoningIndex = 2
        root.readReasoningIndex = 2
    }

    component BlockTypeRow: RowLayout {
        id: typeRow

        // Note: the Repeater model is a group-filtered proxy, so there is no
        // `required property int index` here — the source-model row is
        // resolved from the unique `type` (see the handlers below). The
        // check-state role arrives as `checkEnabled`, not `enabled`: a
        // required `enabled` would shadow Item::enabled and disable the whole
        // row exactly when its type is unchecked.
        required property string type
        required property string name
        required property bool checkEnabled
        required property int action

        Layout.fillWidth: true
        Layout.preferredHeight: Theme.rowHeightCompact
        spacing: Theme.spacing

        GladCheckBox {
            checked: typeRow.checkEnabled
            Accessible.name: BlockNames.displayName(typeRow.name, typeRow.type)
            onClicked: {
                const sourceRow = Verification.blockModel.rowOfType(typeRow.type)
                if (sourceRow >= 0) {
                    Verification.blockModel.setEnabled(sourceRow, checked)
                    root.edited()
                }
            }
        }

        GladLabel {
            Layout.preferredWidth: root.nameColumnWidth
            Layout.minimumWidth: 0
            text: BlockNames.displayName(typeRow.name, typeRow.type)
            font.pixelSize: Theme.bodySize
            color: Theme.textPrimary
            elide: Text.ElideRight
        }

        SegmentedControl {
            currentIndex: typeRow.action
            options: root.actionOptions
            onActivated: (idx) => {
                const sourceRow = Verification.blockModel.rowOfType(typeRow.type)
                if (sourceRow >= 0) {
                    Verification.blockModel.setAction(sourceRow, idx)
                    root.edited()
                }
            }
        }

        Item { Layout.fillWidth: true }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        GridLayout {
            columns: 3
            columnSpacing: Theme.spacing
            Layout.topMargin: Theme.spacingSmall
            GladLabel {
                text: qsTr("Thinking during fix")
                font.pixelSize: Theme.bodySize
                color: Theme.textPrimary
            }
            SegmentedControl {
                currentIndex: root.fixReasoningIndex
                options: root.reasoningOptions
                onActivated: (idx) => {
                    root.fixReasoningIndex = idx
                    root.edited()
                }
            }
            Item { Layout.fillWidth: true }

            GladLabel {
                text: qsTr("Thinking during recognition (LLM)")
                font.pixelSize: Theme.bodySize
                color: Theme.textPrimary
            }
            SegmentedControl {
                currentIndex: root.readReasoningIndex
                options: root.reasoningOptions
                onActivated: (idx) => {
                    root.readReasoningIndex = idx
                    root.edited()
                }
            }
            Item { Layout.fillWidth: true }
        }

        GladLabel {
            Layout.fillWidth: true
            Layout.topMargin: Theme.spacingSmall
            font.pixelSize: Theme.footnoteSize
            color: Theme.helpColor
            wrapMode: Text.WordWrap
            text: qsTr("Tokens the model may spend thinking before the answer. "
                       + "Models without a thinking channel ignore this; when the "
                       + "context window cannot fit the thinking, the budget is cut "
                       + "and the status line says so.")
        }

        GladCheckBox {
            id: showConfidenceCheckBox
            Layout.fillWidth: true
            Layout.topMargin: Theme.spacing
            text: qsTr("Show model confidence")
            font.pixelSize: Theme.bodySize
            onToggled: if (!loading) root.edited()
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.spacingLarge
            spacing: Theme.spacing

            GladLabel {
                text: qsTr("Block types to check")
                font.pixelSize: Theme.bodySize
                color: Theme.textPrimary
            }
            GladLabel {
                text: qsTr("Select all")
                font.pixelSize: Theme.footnoteSize
                color: selAllHover.hovered ? Theme.textPrimary : Theme.linkColor
                TapHandler {
                    onTapped: {
                        Verification.blockModel.setAllEnabled(true)
                        root.edited()
                    }
                }
                HoverHandler {
                    id: selAllHover
                    cursorShape: Qt.PointingHandCursor
                }
            }
            GladLabel {
                text: "\u00b7"
                font.pixelSize: Theme.footnoteSize
                color: Theme.helpColor
            }
            GladLabel {
                text: qsTr("Deselect all")
                font.pixelSize: Theme.footnoteSize
                color: selNoneHover.hovered ? Theme.textPrimary : Theme.linkColor
                TapHandler {
                    onTapped: {
                        Verification.blockModel.setAllEnabled(false)
                        root.edited()
                    }
                }
                HoverHandler {
                    id: selNoneHover
                    cursorShape: Qt.PointingHandCursor
                }
            }
            GladLabel {
                text: "\u00b7"
                font.pixelSize: Theme.footnoteSize
                color: Theme.helpColor
            }
            GladLabel {
                text: qsTr("Reset")
                font.pixelSize: Theme.footnoteSize
                color: resetTypesHover.hovered ? Theme.textPrimary : Theme.linkColor
                TapHandler {
                    onTapped: {
                        // Both axes go back to the built-in defaults: the check
                        // scope as it ships and the fix for every type. The user
                        // file is not touched here — it is written on save.
                        Verification.restoreBuiltIns()
                        root.edited()
                    }
                }
                HoverHandler {
                    id: resetTypesHover
                    cursorShape: Qt.PointingHandCursor
                }
            }
            Item { Layout.fillWidth: true }
        }

        // The bulk actions of the action column: their own row, so the head
        // fits the page in the shipped language.
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.spacingSmall
            spacing: Theme.spacing

            GladLabel {
                text: qsTr("All → fix")
                font.pixelSize: Theme.footnoteSize
                color: allFixHover.hovered ? Theme.textPrimary : Theme.linkColor
                TapHandler {
                    onTapped: {
                        // The index of the segment is the value of the action
                        // (ADR 343): 1 is the fix, 2 is the read.
                        Verification.blockModel.setAllActions(1)
                        root.edited()
                    }
                }
                HoverHandler {
                    id: allFixHover
                    cursorShape: Qt.PointingHandCursor
                }
            }
            GladLabel {
                text: "\u00b7"
                font.pixelSize: Theme.footnoteSize
                color: Theme.helpColor
            }
            GladLabel {
                text: qsTr("All → read")
                font.pixelSize: Theme.footnoteSize
                color: allReadHover.hovered ? Theme.textPrimary : Theme.linkColor
                TapHandler {
                    onTapped: {
                        Verification.blockModel.setAllActions(2)
                        root.edited()
                    }
                }
                HoverHandler {
                    id: allReadHover
                    cursorShape: Qt.PointingHandCursor
                }
            }
            GladLabel {
                text: "\u00b7"
                font.pixelSize: Theme.footnoteSize
                color: Theme.helpColor
            }
            GladLabel {
                text: qsTr("All → nothing")
                font.pixelSize: Theme.footnoteSize
                color: allNothingHover.hovered ? Theme.textPrimary : Theme.linkColor
                TapHandler {
                    onTapped: {
                        Verification.blockModel.setAllActions(0)
                        root.edited()
                    }
                }
                HoverHandler {
                    id: allNothingHover
                    cursorShape: Qt.PointingHandCursor
                }
            }
        }

        ScrollView {
            id: typesScroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: Theme.spacing
            contentWidth: availableWidth
            // The content is the natural height of the table: a language with
            // taller lines must not clip the last row of the last group.
            contentHeight: tableColumn.implicitHeight

            ColumnLayout {
                id: tableColumn
                width: typesScroll.availableWidth
                spacing: Theme.spacing

                Repeater {
                    model: [
                        { group: "content", source: Verification.blockModelContent },
                        { group: "captions", source: Verification.blockModelCaptions },
                        { group: "service", source: Verification.blockModelService }
                    ]
                    delegate: ColumnLayout {
                        id: groupSection
                        required property var modelData

                        Layout.fillWidth: true
                        spacing: Theme.spacingTiny

                        GladLabel {
                            Layout.fillWidth: true
                            text: BlockNames.groupTitle(groupSection.modelData.group)
                            font.pixelSize: Theme.bodySize
                            font.bold: true
                            color: Theme.textPrimary
                            elide: Text.ElideRight
                        }

                        Repeater {
                            model: groupSection.modelData.source
                            delegate: BlockTypeRow {}
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.spacing
            spacing: Theme.spacing

            GladLabel {
                font.pixelSize: Theme.footnoteSize
                color: Theme.helpColor
                text: qsTr("Selected %1 of %2")
                      .arg(Verification.blockModel.enabledCount)
                      .arg(Verification.blockModel.totalCount)
            }
            GladLabel {
                font.pixelSize: Theme.footnoteSize
                color: Theme.helpColor
                text: qsTr("Fix %1 · Read %2 · Nothing %3")
                      .arg(Verification.blockModel.fixCount)
                      .arg(Verification.blockModel.readCount)
                      .arg(Verification.blockModel.nothingCount)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.spacing
            spacing: Theme.spacingSmall

            Icon {
                name: "info"
                size: Theme.iconSizeMedium
                Layout.preferredWidth: Theme.iconSizeMedium
                Layout.preferredHeight: Theme.iconSizeMedium
                Layout.alignment: Qt.AlignVCenter
                color: Theme.helpColor
                Accessible.ignored: true
            }
            GladLabel {
                Layout.fillWidth: true
                font.pixelSize: Theme.footnoteSize
                color: Theme.helpColor
                wrapMode: Text.WordWrap
                text: qsTr("Blocks without OCR text are not checked.")
            }
        }
    }
}
