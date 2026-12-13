import QtQuick
import QtQuick.Templates as T

// Eingabefeld mit dauerhaft sichtbarer Beschriftung darüber.
Column {
    id: root

    property string label
    property alias text: input.text
    property alias input: input

    signal accepted()

    spacing: 8

    Text {
        text: root.label
        color: Theme.text
        font.pixelSize: Theme.fontNormal
    }

    T.TextField {
        id: input

        width: root.width
        height: Theme.controlHeight
        leftPadding: 14
        rightPadding: 14
        verticalAlignment: TextInput.AlignVCenter
        hoverEnabled: true
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontNormal
        color: Theme.text
        selectionColor: Theme.textMuted
        selectedTextColor: Theme.background
        selectByMouse: true
        Accessible.name: root.label
        onAccepted: root.accepted()

        background: Rectangle {
            color: Theme.surface
            border.width: input.activeFocus || input.hovered ? 2 : 1
            border.color: input.activeFocus || input.hovered ? Theme.accent : Theme.border
        }
    }
}
