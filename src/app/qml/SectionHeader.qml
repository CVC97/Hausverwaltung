import QtQuick
import QtQuick.Layouts

// Überschrift und ein Knopf, meist das Plus, verbunden durch eine Linie. Davor kann ein Drucker
// stehen, der ein PDF erstellt.
RowLayout {
    id: root

    property string title
    property string number // steht grau vor dem Titel, zum Beispiel bei einer Wohnung
    property string symbol: "plus"
    property string actionText // leer, wenn es hier nichts zu tun gibt

    property string pdfText // leer, wenn es hier kein PDF gibt

    signal actionRequested()
    signal pdfRequested()

    spacing: Theme.spacing

    Text {
        visible: root.number.length > 0
        text: root.number
        color: Theme.textMuted
        font.pixelSize: Theme.fontLarge
    }

    Text {
        text: root.title
        color: Theme.text
        font.pixelSize: Theme.fontLarge
        font.weight: Font.DemiBold
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.line(2)
        color: Theme.accent
    }

    IconButton {
        objectName: "pdfButton"
        visible: root.pdfText.length > 0
        symbol: "printer"
        text: root.pdfText
        primary: true
        onClicked: root.pdfRequested()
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
