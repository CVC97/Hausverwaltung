import QtQuick
import QtQuick.Layouts

// Überschrift und Liste, der Teil unter dem Kopf einer Ebene. Die Überschrift bleibt stehen.
HeadPage {
    id: root

    required property var model
    property string listTitle
    property string emptyText
    property string newText // leer, wenn sich hier nichts anlegen lässt

    // Weitere Abschnitte über der Liste.
    property alias sections: sectionColumn.data
    property bool sectionsVisible: true

    property alias sortable: list.sortable // nur mit einem NumberedModel

    signal newRequested()
    signal opened(string itemId)
    signal reordered() // die neue Reihenfolge ist gespeichert
    signal renumberRequested()
    signal menuRequested(string itemId, Item source, point position)

    head: [
        ColumnLayout {
            id: sectionColumn
            Layout.fillWidth: true
            Layout.bottomMargin: 12
            visible: root.sectionsVisible && children.length > 0
            spacing: 20
        },
        SectionHeader {
            Layout.fillWidth: true
            title: root.listTitle
            actionText: root.newText
            onActionRequested: root.newRequested()
        }
    ]

    ErrorNote {
        Layout.fillWidth: true
        message: root.model.errorMessage
    }

    Text {
        Layout.fillWidth: true
        visible: root.model.count === 0
        text: root.emptyText
        color: Theme.textMuted
        font.pixelSize: Theme.fontNormal
        wrapMode: Text.WordWrap
    }

    ItemList {
        id: list
        Layout.fillWidth: true
        model: root.model
        scroller: root.scroller
        onReordered: {
            root.model.saveOrder()
            root.reordered()
        }
        onOpened: itemId => root.opened(itemId)
        onMenuRequested: (itemId, source, position) =>
            root.menuRequested(itemId, source, position)
    }

    // Nur nach dem Verschieben: zurück zu den Nummern oder die Nummern anpassen.
    ButtonRow {
        visible: root.sortable && !root.model.sortedByNumber

        AppButton {
            objectName: "sortByNumber"
            Layout.fillWidth: true
            text: "Nach Nummer sortieren"
            onClicked: {
                root.model.sortByNumber()
                root.reordered()
            }
        }

        AppButton {
            objectName: "renumber"
            Layout.fillWidth: true
            text: "Neu nummerieren"
            onClicked: root.renumberRequested()
        }
    }
}
