import QtQuick

// Kopf jeder Ebene: Pfeil nach oben, Symbol, Name und rechts Bearbeiten und Löschen oder ein Betrag.
Rectangle {
    id: root

    property string symbol
    property string title
    property string subtitle
    property string parentTitle // Name der Ebene darüber, leer auf der obersten
    property bool editable: true // Bearbeiten und Löschen
    property string amount // nur ohne editable
    property string amountText // was der Betrag bedeutet

    // Auf schmalen Fenstern steht der Betrag unter dem Namen statt rechts.
    readonly property bool narrow: width < 660

    signal upRequested()
    signal editRequested()
    signal removeRequested()

    implicitHeight: Math.max(108, names.implicitHeight + 32)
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
        id: names
        anchors.left: icon.right
        anchors.leftMargin: 24
        anchors.right: amountColumn.visible ? amountColumn.left
                     : actions.visible ? actions.left : parent.right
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

        Text {
            width: parent.width
            visible: root.narrow && root.amount.length > 0
            text: root.amount + "  " + root.amountText
            color: Theme.text
            elide: Text.ElideRight
            font.pixelSize: Theme.fontNormal
            font.weight: Font.DemiBold
        }
    }

    Column {
        id: amountColumn
        objectName: "headerAmount"
        visible: !root.narrow && root.amount.length > 0
        anchors.right: parent.right
        anchors.rightMargin: 24
        anchors.verticalCenter: parent.verticalCenter
        spacing: 4

        Text {
            anchors.right: parent.right
            text: root.amount
            color: Theme.text
            font.pixelSize: Theme.fontLarge
            font.weight: Font.DemiBold
        }

        Text {
            anchors.right: parent.right
            text: root.amountText
            color: Theme.textMuted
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
