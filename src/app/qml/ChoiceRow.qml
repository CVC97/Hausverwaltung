pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// Auswahl zwischen wenigen Möglichkeiten, alle auf einen Blick sichtbar.
ColumnLayout {
    id: root

    property string label
    property var options: [] // Liste von { value, text }
    property var value

    signal chosen(var value)

    Layout.fillWidth: true
    spacing: 8

    Text {
        text: root.label
        color: Theme.text
        font.pixelSize: Theme.fontNormal
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spacing
        uniformCellSizes: true

        Repeater {
            model: root.options

            ChoiceButton {
                required property int index
                required property var modelData

                objectName: root.objectName + index
                Layout.fillWidth: true
                text: modelData.text
                primary: modelData.value === root.value
                onClicked: root.chosen(modelData.value)
            }
        }
    }
}
