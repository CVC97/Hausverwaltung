import QtQuick
import QtQuick.Layouts

// Ein Punkt einer Aufzählung in den kleinen Fenstern der oberen Leiste.
RowLayout {
    id: root

    property alias text: label.text

    Layout.fillWidth: true
    spacing: 14

    Rectangle {
        Layout.alignment: Qt.AlignTop
        Layout.topMargin: 8
        Layout.leftMargin: 8
        Layout.rightMargin: 8
        Layout.preferredWidth: 6
        Layout.preferredHeight: 6
        color: Theme.accent
    }

    Text {
        id: label
        Layout.fillWidth: true
        textFormat: Text.PlainText
        color: Theme.textMuted
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontNormal
        wrapMode: Text.WordWrap
    }
}
