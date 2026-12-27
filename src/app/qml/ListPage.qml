import QtQuick
import QtQuick.Layouts

// Bildschirm mit einer Liste. Auf jeder Ebene gleich aufgebaut: oben der Kopf,
// darunter eingerückt alles, was dazugehört.
Item {
    id: root

    required property var model
    property alias symbol: header.symbol
    property alias title: header.title
    property alias subtitle: header.subtitle
    property alias parentTitle: header.parentTitle
    property alias editable: header.editable
    property string listTitle
    property string emptyText
    property string newText // leer, wenn sich hier nichts anlegen lässt

    // Weitere Abschnitte über der Liste.
    default property alias sections: sectionColumn.data
    property bool sectionsVisible: true

    signal newRequested()
    signal opened(string itemId)
    signal menuRequested(string itemId, Item source, point position)
    signal upRequested()
    signal editRequested()
    signal removeRequested()

    ColumnLayout {
        width: Math.min(root.width, Theme.contentWidth)
        height: root.height
        spacing: 24

        PageHeader {
            id: header
            Layout.fillWidth: true
            onUpRequested: root.upRequested()
            onEditRequested: root.editRequested()
            onRemoveRequested: root.removeRequested()
        }

        ScrollPage {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 48

            ColumnLayout {
                id: sectionColumn
                Layout.fillWidth: true
                Layout.bottomMargin: 12
                visible: root.sectionsVisible && children.length > 0
                spacing: 20
            }

            SectionHeader {
                Layout.fillWidth: true
                title: root.listTitle
                actionText: root.newText
                onActionRequested: root.newRequested()
            }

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
                Layout.fillWidth: true
                model: root.model
                onOpened: itemId => root.opened(itemId)
                onMenuRequested: (itemId, source, position) =>
                    root.menuRequested(itemId, source, position)
            }
        }
    }
}
