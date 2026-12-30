import QtQuick
import QtQuick.Layouts

// Scrollbarer Bereich, über dem die Überschrift und alles Zugehörige stehen bleibt. Der
// Scrollbalken beginnt darunter, neben dem, was er bewegt. In sehr niedrigen Fenstern scrollt der
// Kopf mit, sonst bliebe für den Inhalt kaum Platz.
Item {
    id: root

    default property alias items: scroll.items
    property alias head: headColumn.data
    readonly property alias scroller: scroll

    readonly property bool fixed: height - headColumn.implicitHeight >= Theme.minimumScroll

    Item {
        id: fixedPlace
        width: root.width
        height: root.fixed ? headColumn.implicitHeight : 0
    }

    ScrollPage {
        id: scroll

        anchors.top: fixedPlace.bottom
        anchors.topMargin: root.fixed ? spacing : 0
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        Item {
            id: scrollingPlace
            Layout.fillWidth: true
            visible: !root.fixed
            implicitHeight: headColumn.implicitHeight
        }
    }

    ColumnLayout {
        id: headColumn
        parent: root.fixed ? fixedPlace : scrollingPlace
        width: parent?.width ?? 0
        spacing: scroll.spacing
    }
}
