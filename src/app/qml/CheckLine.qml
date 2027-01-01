import QtQuick
import QtQuick.Layouts

// Vergleich beim Eintragen: links, wie viel vom Ganzen zugeordnet ist, rechts der Rest.
// Steht unter der Überschrift des Abschnitts, in niedrigen Fenstern mit atEnd nach dem letzten
// Feld, weil dort oben nichts stehen bleibt.
ColumnLayout {
    id: root

    property var check: null // { sum, rest }
    property bool atEnd: false

    Layout.fillWidth: true
    Layout.topMargin: atEnd ? 12 : 0
    spacing: 16

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.line(2)
        visible: root.atEnd
        color: Theme.text
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spacing

        Text {
            objectName: "checkSum"
            Layout.fillWidth: true
            text: root.check?.sum ?? ""
            color: Theme.text
            font.pixelSize: Theme.fontNormal
            font.weight: Font.DemiBold
            wrapMode: Text.WordWrap
        }

        Text {
            objectName: "checkRest"
            Layout.alignment: Qt.AlignTop
            text: root.check?.rest ?? ""
            color: Theme.textMuted
            font.pixelSize: Theme.fontNormal
        }
    }
}
