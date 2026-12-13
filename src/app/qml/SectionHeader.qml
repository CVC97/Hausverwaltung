import QtQuick
import QtQuick.Layouts

// Überschrift und Plus, verbunden durch eine Linie.
RowLayout {
    id: root

    property string title
    property string newText

    signal newRequested()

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
        objectName: "newButton"
        symbol: "plus"
        text: root.newText
        primary: true
        onClicked: root.newRequested()
    }
}
