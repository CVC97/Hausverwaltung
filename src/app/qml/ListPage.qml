import QtQuick
import QtQuick.Layouts

// Bildschirm mit einer Liste. Auf jeder Ebene gleich aufgebaut: oben der Kopf,
// darunter eingerückt alles, was dazugehört.
Item {
    id: root

    required property var model
    property string symbol
    property string title
    property string subtitle
    property string listTitle
    property string emptyText
    property string newText

    property string parentTitle // Name der Ebene darüber, leer auf der obersten
    property bool editable: true // Bearbeiten und Löschen im Kopf

    signal newRequested()
    signal opened(string itemId)
    signal menuRequested(string itemId, Item source, point position)
    signal upRequested()
    signal editRequested()
    signal removeRequested()

    ColumnLayout {
        width: Math.min(root.width, Theme.contentWidth)
        height: root.height
        spacing: 24

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 108
            color: Theme.surface

            // Gegenstück zum Klick auf eine Zeile: führt eine Ebene nach oben.
            IconButton {
                id: upButton
                objectName: "upButton"
                visible: root.parentTitle.length > 0
                width: visible ? 64 : 0
                height: parent.height
                symbol: "up"
                text: "Zu „" + root.parentTitle + "“"
                onClicked: root.upRequested()

                Rectangle {
                    anchors.right: parent.right
                    width: 1
                    height: parent.height
                    color: Theme.background
                }
            }

            Icon {
                id: icon
                anchors.left: upButton.right
                anchors.leftMargin: 28
                anchors.verticalCenter: parent.verticalCenter
                name: root.symbol
                size: 44
            }

            Column {
                anchors.left: icon.right
                anchors.leftMargin: 24
                anchors.right: actions.left
                anchors.rightMargin: 24
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4

                Text {
                    width: parent.width
                    text: root.title
                    textFormat: Text.PlainText
                    color: Theme.text
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                }

                Text {
                    width: parent.width
                    visible: text.length > 0
                    text: root.subtitle
                    textFormat: Text.PlainText
                    color: Theme.textMuted
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontNormal
                }
            }

            Row {
                id: actions
                visible: root.editable
                anchors.right: parent.right
                anchors.rightMargin: 24
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8

                IconButton {
                    objectName: "editButton"
                    symbol: "edit"
                    text: "„" + root.title + "“ bearbeiten"
                    onClicked: root.editRequested()
                }

                IconButton {
                    objectName: "removeButton"
                    symbol: "remove"
                    text: "„" + root.title + "“ löschen"
                    onClicked: root.removeRequested()
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 48
            spacing: 20

            SectionHeader {
                Layout.fillWidth: true
                title: root.listTitle
                newText: root.newText
                onNewRequested: root.newRequested()
            }

            ErrorNote {
                Layout.fillWidth: true
                message: root.model.errorMessage
            }

            Text {
                Layout.fillWidth: true
                visible: root.model.count === 0
                text: root.emptyText
                color: Theme.textMuted
                font.pixelSize: Theme.fontNormal
                wrapMode: Text.WordWrap
            }

            ItemList {
                Layout.fillWidth: true
                Layout.fillHeight: true
                model: root.model
                onOpened: itemId => root.opened(itemId)
                onMenuRequested: (itemId, source, position) =>
                    root.menuRequested(itemId, source, position)
            }
        }
    }
}
