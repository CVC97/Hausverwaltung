pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

// Linke Leiste: alle Häuser mit ihren Wohnungen. Zeigt, wo man sich befindet.
Rectangle {
    id: root

    required property var model
    property string currentHouseId
    property string currentApartmentId

    // apartmentId ist leer, wenn es um das Haus geht.
    signal opened(string houseId, string apartmentId)
    signal menuRequested(string houseId, string apartmentId, Item source, point position)

    implicitWidth: Theme.sidebarWidth
    color: Theme.surface

    NavigationItem {
        id: overview
        objectName: "navOverview"
        anchors.top: parent.top
        anchors.topMargin: 16
        width: parent.width
        text: "Alle Häuser"
        symbol: "houses"
        current: root.currentHouseId.length === 0
        onClicked: root.opened("", "")
    }

    Rectangle {
        id: separator
        anchors.top: overview.bottom
        anchors.topMargin: 8
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 24
        anchors.rightMargin: 24
        height: Theme.line(1)
        color: Theme.border
    }

    ListView {
        id: list
        anchors.top: separator.bottom
        anchors.topMargin: 8
        anchors.bottom: parent.bottom
        width: parent.width
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: root.model

        T.ScrollBar.vertical: AppScrollBar {
            width: 8
        }

        WheelScroll {
            flickable: list
        }

        delegate: NavigationItem {
            id: entry

            required property int index
            required property string houseId
            required property string apartmentId
            required property string title
            readonly property bool isHouse: apartmentId.length === 0

            // number, expandable und expanded kommen ebenfalls aus dem Modell.
            required number
            required expandable
            required expanded

            objectName: "nav" + index
            width: ListView.view.width
            text: title
            symbol: isHouse ? "house" : ""
            indent: isHouse ? 0 : 24
            active: houseId === root.currentHouseId
                    && (isHouse || apartmentId === root.currentApartmentId)
            current: houseId === root.currentHouseId && apartmentId === root.currentApartmentId
            onExpandToggled: root.model.toggle(houseId)
            onClicked: root.opened(houseId, apartmentId)
            onMenuRequested: position => root.menuRequested(houseId, apartmentId, entry, position)
        }
    }
}
