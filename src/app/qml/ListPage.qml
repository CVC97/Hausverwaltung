import QtQuick
import QtQuick.Layouts

// Bildschirm mit einer Liste. Auf jeder Ebene gleich aufgebaut: oben der Kopf,
// darunter eingerückt alles, was dazugehört.
Item {
    id: root

    property alias model: content.model
    property alias symbol: header.symbol
    property alias title: header.title
    property alias subtitle: header.subtitle
    property alias parentTitle: header.parentTitle
    property alias editable: header.editable
    property alias amount: header.amount
    property alias amountText: header.amountText
    property alias listTitle: content.listTitle
    property alias emptyText: content.emptyText
    property alias newText: content.newText
    property alias sortable: content.sortable

    // Weitere Abschnitte über der Liste.
    default property alias sections: content.sections
    property alias sectionsVisible: content.sectionsVisible

    signal newRequested()
    signal opened(string itemId)
    signal reordered()
    signal renumberRequested()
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

        ListContent {
            id: content
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 48
            onNewRequested: root.newRequested()
            onOpened: itemId => root.opened(itemId)
            onReordered: root.reordered()
            onRenumberRequested: root.renumberRequested()
            onMenuRequested: (itemId, source, position) =>
                root.menuRequested(itemId, source, position)
        }
    }
}
