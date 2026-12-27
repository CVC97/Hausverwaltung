import QtQuick
import QtQuick.Layouts

// Überschrift und ein Knopf, meist das Plus, verbunden durch eine Linie.
RowLayout {
    id: root

    property string title
    property string symbol: "plus"
    property string actionText // leer, wenn es hier nichts zu tun gibt

    signal actionRequested()

    spacing: Theme.spacing

    Text {
        text: root.title
        color: Theme.text
        font.pixelSize: Theme.fontLarge
        font.weight: Font.DemiBold
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 2
        color: Theme.accent
    }

    IconButton {
        objectName: "sectionButton"
        visible: root.actionText.length > 0
        symbol: root.symbol
        text: root.actionText
        primary: true
        onClicked: root.actionRequested()
    }
}
