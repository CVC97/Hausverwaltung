import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// Rückfrage vor einem Verlust von Daten. Vorausgewählt ist immer die ungefährliche Antwort.
T.Popup {
    id: root

    property string title
    property string message
    property string keepText
    property string confirmText
    property var action: null

    function askRemove(title: string, message: string, action: var) {
        ask(title, message, "Nein, behalten", "Ja, löschen", action)
    }

    function ask(title: string, message: string, keepText: string, confirmText: string,
                 action: var) {
        root.title = title
        root.message = message
        root.keepText = keepText
        root.confirmText = confirmText
        root.action = action
        open()
    }

    parent: T.Overlay.overlay
    anchors.centerIn: parent
    width: 560
    height: implicitHeight
    implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
    padding: 32
    modal: true
    focus: true
    closePolicy: T.Popup.CloseOnEscape
    onOpened: keepButton.forceActiveFocus(Qt.TabFocusReason)

    T.Overlay.modal: Rectangle {
        color: "#b0000000"
    }

    background: Rectangle {
        color: Theme.background
        border.width: Theme.line(1)
        border.pixelAligned: false
        border.color: Theme.border

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: Theme.line(3)
            color: Theme.accent
        }
    }

    contentItem: ColumnLayout {
        spacing: 24

        Text {
            Layout.fillWidth: true
            text: root.title
            color: Theme.text
            font.pixelSize: Theme.fontLarge
            font.weight: Font.DemiBold
        }

        Text {
            Layout.fillWidth: true
            text: root.message
            textFormat: Text.PlainText
            color: Theme.text
            font.pixelSize: Theme.fontNormal
            lineHeight: 1.2
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing
            uniformCellSizes: true

            AppButton {
                id: keepButton
                objectName: "keepButton"
                Layout.fillWidth: true
                text: root.keepText
                primary: true
                onClicked: root.close()
            }

            AppButton {
                objectName: "confirmButton"
                Layout.fillWidth: true
                text: root.confirmText
                onClicked: {
                    root.close()
                    root.action.call()
                }
            }
        }
    }
}
