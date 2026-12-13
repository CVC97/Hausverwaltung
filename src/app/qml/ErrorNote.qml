import QtQuick
import QtQuick.Layouts

// Fehler: Symbol und Text, weil die Akzentfarbe allein nicht als Fehler erkennbar ist.
RowLayout {
    id: root

    property string message

    visible: message.length > 0
    spacing: 12

    Rectangle {
        Layout.preferredWidth: 28
        Layout.preferredHeight: 28
        Layout.alignment: Qt.AlignTop
        color: Theme.text

        Text {
            anchors.centerIn: parent
            text: "!"
            color: Theme.background
            font.pixelSize: Theme.fontNormal
            font.weight: Font.DemiBold
        }
    }

    Text {
        Layout.fillWidth: true
        text: root.message
        color: Theme.text
        font.pixelSize: Theme.fontNormal
        wrapMode: Text.WordWrap
    }
}
