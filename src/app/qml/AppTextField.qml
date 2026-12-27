import QtQuick
import QtQuick.Templates as T

// Eingabefeld mit dauerhaft sichtbarer Beschriftung darüber.
Column {
    id: root

    property string label
    property string hint
    property string description: label // für Bildschirmleser, falls label leer ist
    property alias text: input.text
    property alias input: input

    signal accepted()
    signal edited()

    spacing: 8

    Row {
        visible: root.label.length > 0
        spacing: 10

        Text {
            text: root.label
            color: Theme.text
            font.pixelSize: Theme.fontNormal
        }

        Text {
            visible: root.hint.length > 0
            text: root.hint
            color: Theme.textMuted
            font.pixelSize: Theme.fontNormal
        }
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
        Accessible.name: root.description
        Accessible.description: root.hint
        onAccepted: root.accepted()
        onTextEdited: root.edited()

        background: Rectangle {
            color: input.hovered && !input.activeFocus ? Theme.surfaceHover : Theme.surface
            border.width: input.activeFocus ? 2 : 1
            border.color: input.activeFocus ? Theme.accent : input.hovered ? Theme.text : Theme.border
        }
    }
}
