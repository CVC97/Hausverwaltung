pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

// Rechtsklick-Menü. Die Einträge stehen bewusst als Text da, ohne Symbole.
T.Menu {
    id: root

    // Liste von { text, run }, run ist eine Funktion.
    property var entries: []

    function show(entries: var, item: Item, position: point) {
        root.entries = entries
        popup(item, position.x, position.y)
    }

    popupType: T.Popup.Item
    margins: 8
    padding: 1
    implicitWidth: 260
    implicitHeight: contentHeight + topPadding + bottomPadding
    contentHeight: contentItem.implicitHeight

    contentItem: ListView {
        implicitHeight: contentHeight
        model: root.contentModel
        currentIndex: root.currentIndex
        interactive: false
    }

    background: Rectangle {
        color: Theme.background
        border.width: Theme.line(1)
        border.pixelAligned: false
        border.color: Theme.border
    }

    Instantiator {
        model: root.entries

        delegate: T.MenuItem {
            id: entry

            required property int index
            required property var modelData

            objectName: "menu" + index
            implicitWidth: root.availableWidth
            implicitHeight: 46
            hoverEnabled: true
            text: modelData.text
            // Erst nach dem Schließen ausführen, sonst nimmt das Menü einer Rückfrage den Fokus.
            onTriggered: Qt.callLater(modelData.run)

            contentItem: Text {
                leftPadding: 18
                rightPadding: 18
                text: entry.text
                color: entry.highlighted ? Theme.textOnAccent : Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontNormal
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
            }

            background: Rectangle {
                color: entry.highlighted ? Theme.accent : "transparent"
            }
        }

        onObjectAdded: (index, object) => root.insertItem(index, object as T.MenuItem)
        onObjectRemoved: (index, object) => root.removeItem(object as T.MenuItem)
    }
}
