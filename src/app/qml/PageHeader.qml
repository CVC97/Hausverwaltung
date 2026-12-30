import QtQuick

// Kopf jeder Ebene: Pfeil nach oben, Symbol, Name und rechts Bearbeiten und Löschen.
Rectangle {
    id: root

    property string symbol
    property string title
    property string subtitle
    property string parentTitle // Name der Ebene darüber, leer auf der obersten
    property bool editable: true // Bearbeiten und Löschen

    signal upRequested()
    signal editRequested()
    signal removeRequested()

    implicitHeight: 108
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
            width: Theme.line(1)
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
