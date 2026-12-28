pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

// Ein Knopf je Jahr. Das geöffnete Jahr ist gefüllt.
Flow {
    id: root

    property var years: [] // Liste von { id, text }
    property string currentId
    property real buttonWidth: 0 // alle so breit wie der breiteste

    signal opened(string id)
    signal menuRequested(string id, Item source, point position)

    visible: years.length > 0
    spacing: 12

    Repeater {
        model: root.years

        AppButton {
            id: button

            required property int index
            required property var modelData

            objectName: "year" + index
            width: root.buttonWidth
            onImplicitWidthChanged: root.buttonWidth = Math.max(root.buttonWidth, implicitWidth)
            text: modelData.text
            primary: modelData.id === root.currentId
            T.ContextMenu.onRequested: position =>
                root.menuRequested(modelData.id, button, position)
            onClicked: root.opened(modelData.id)
        }
    }
}
