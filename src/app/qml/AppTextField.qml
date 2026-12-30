import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// Eingabefeld mit dauerhaft sichtbarer Beschriftung darüber. kind legt fest, was sich
// eingeben lässt, z. B. InputRule.Date.
Column {
    id: root

    property string label
    property string hint
    property string description: label // für Bildschirmleser, falls label leer ist
    property alias kind: rule.kind
    property string problem // warum die Eingabe nicht gilt, nach dem Verlassen des Feldes
    property alias text: input.text
    property alias input: input

    signal accepted()
    signal edited()

    spacing: 8

    // Vereinheitlicht die Schreibweise und prüft, was sich beim Tippen noch nicht zeigt.
    function finish() {
        const result = rule.normalized(input.text)
        if (result !== input.text) {
            input.text = result
            edited()
        }
        problem = rule.problem(input.text)
    }

    InputRule {
        id: rule
    }

    RowLayout {
        width: root.width
        visible: root.label.length > 0 || root.problem.length > 0
        spacing: 10

        Text {
            visible: root.label.length > 0
            text: root.label
            color: Theme.text
            font.pixelSize: Theme.fontNormal
        }

        Text {
            Layout.fillWidth: true
            visible: root.hint.length > 0 && root.problem.length === 0
            text: root.hint
            color: Theme.textMuted
            elide: Text.ElideRight
            font.pixelSize: Theme.fontNormal
        }

        // Steht an der Stelle des Hinweises, damit darunter nichts springt.
        Rectangle {
            Layout.preferredWidth: 20
            Layout.preferredHeight: 20
            visible: root.problem.length > 0
            color: Theme.text

            Text {
                anchors.centerIn: parent
                text: "!"
                color: Theme.background
                font.pixelSize: 15
                font.weight: Font.DemiBold
            }
        }

        Text {
            objectName: "problemText"
            Layout.fillWidth: true
            visible: root.problem.length > 0
            text: root.problem
            color: Theme.text
            elide: Text.ElideRight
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
        Accessible.description: root.problem.length > 0 ? root.problem : root.hint
        validator: rule.kind === InputRule.Text ? null : rule
        onAccepted: {
            root.finish()
            root.accepted()
        }
        onTextEdited: {
            root.problem = ""
            root.edited()
        }
        // focus statt activeFocus: Ein Wechsel in ein anderes Programm zählt nicht als Verlassen.
        onFocusChanged: if (!focus) root.finish()

        background: Rectangle {
            color: input.hovered && !input.activeFocus ? Theme.surfaceHover : Theme.surface
            border.width: Theme.line(input.activeFocus ? 2 : 1)
            border.pixelAligned: false
            border.color: input.activeFocus ? Theme.accent : input.hovered ? Theme.text : Theme.border
        }
    }
}
