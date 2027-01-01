import QtQuick
import QtQuick.Controls
import GladUI

// The "results are already in scope" confirmation for the rerunnable runs —
// the footer asks whether to redo everything or to fill in only what is
// missing.
Dialog {
    id: root

    property string prompt: ""
    signal redoRequested()
    signal continueRequested()

    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    width: Math.max(420, (footer ? footer.implicitWidth : 0) + leftPadding + rightPadding)
    standardButtons: Dialog.NoButton

    GladLabel {
        width: parent.width
        text: root.prompt
    }

    footer: DialogButtonBox {
        GladButton {
            text: qsTr("Only what's not done")
            onClicked: {
                root.close()
                root.continueRequested()
            }
        }
        GladButton {
            text: qsTr("Redo all")
            onClicked: {
                root.close()
                root.redoRequested()
            }
        }
        GladButton {
            text: qsTr("Cancel")
            flat: true
            onClicked: root.reject()
        }
    }
}
