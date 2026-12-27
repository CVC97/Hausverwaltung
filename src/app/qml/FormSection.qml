import QtQuick
import QtQuick.Layouts

// Beginn eines Abschnitts in einem Formular. Der Abstand nach oben ist deutlich größer als
// der zwischen den Feldern, damit man sieht, was zusammengehört.
ColumnLayout {
    id: root

    property alias title: header.title
    property alias symbol: header.symbol
    property alias actionText: header.actionText
    property string hint // Erklärung unter der Überschrift

    signal actionRequested()

    Layout.fillWidth: true
    Layout.topMargin: 36
    spacing: 16

    SectionHeader {
        id: header
        Layout.fillWidth: true
        onActionRequested: root.actionRequested()
    }

    Text {
        Layout.fillWidth: true
        visible: root.hint.length > 0
        text: root.hint
        color: Theme.textMuted
        font.pixelSize: Theme.fontNormal
        wrapMode: Text.WordWrap
    }
}
