import QtQuick
import QtQuick.Templates as T

T.Button {
    id: control

    // Die wichtigste Aktion eines Bildschirms wird gefüllt dargestellt.
    property bool primary: false

    implicitWidth: label.implicitWidth + leftPadding + rightPadding
    implicitHeight: Theme.controlHeight
    leftPadding: 24
    rightPadding: 24
    hoverEnabled: true
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontNormal
    font.weight: Font.DemiBold

    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    contentItem: Text {
        id: label
        text: control.text
        font: control.font
        color: control.primary ? Theme.background : Theme.text
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

    background: Rectangle {
        color: control.primary ? Theme.text : Theme.surface
        border.width: control.hovered || control.visualFocus ? 2 : 1
        border.color: control.hovered || control.visualFocus ? Theme.accent : Theme.border

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: control.down ? 10 : 6
            visible: control.hovered || control.down
            color: Theme.accent
        }
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }
}
