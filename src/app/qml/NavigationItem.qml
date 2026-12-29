import QtQuick
import QtQuick.Templates as T

// Eine Zeile der linken Leiste.
T.AbstractButton {
    id: control

    property string symbol
    property string number // steht an der Stelle des Symbols, meist leer
    property int indent: 0
    property bool current: false  // genau dieser Eintrag ist geöffnet
    property bool active: current // dieser Eintrag oder etwas darunter ist geöffnet
    property bool expandable: false
    property bool expanded: false

    signal expandToggled()
    signal menuRequested(point position)

    implicitHeight: 48
    hoverEnabled: true
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    T.ContextMenu.onRequested: position => menuRequested(position)
    Keys.onRightPressed: if (expandable && !expanded) expandToggled()
    Keys.onLeftPressed: if (expandable && expanded) expandToggled()

    background: Rectangle {
        // Hover wie in den Listen: heller mit rotem Strich. Wo man sich befindet, hat die
        // Farbe des Hauptbereichs und einen weißen Strich, wie eine geöffnete Registerkarte.
        color: control.hovered ? Theme.surfaceHover
                               : control.current ? Theme.background : Theme.surface

        Rectangle {
            width: 5
            height: parent.height
            visible: control.current || control.hovered || control.visualFocus
            color: control.current ? Theme.text : Theme.accent
        }
    }

    Icon {
        id: icon
        anchors.left: parent.left
        anchors.leftMargin: 24 + control.indent
        anchors.verticalCenter: parent.verticalCenter
        visible: control.symbol.length > 0
        name: control.symbol
        size: 22
    }

    // Endet, wo das Symbol enden würde, damit die Namen untereinander stehen.
    Text {
        anchors.right: icon.right
        anchors.baseline: title.baseline
        visible: control.number.length > 0
        text: control.number
        color: Theme.textMuted
        font.pixelSize: Theme.fontNormal
    }

    Text {
        id: title
        anchors.left: icon.right
        anchors.leftMargin: 12
        anchors.right: arrow.visible ? arrow.left : parent.right
        anchors.rightMargin: arrow.visible ? 0 : 16
        anchors.verticalCenter: parent.verticalCenter
        text: control.text
        textFormat: Text.PlainText
        color: Theme.text
        elide: Text.ElideRight
        font.pixelSize: Theme.fontNormal
        font.weight: control.active ? Font.DemiBold : Font.Normal
    }

    T.AbstractButton {
        id: arrow

        objectName: control.objectName + "Arrow"
        anchors.right: parent.right
        width: 48
        height: parent.height
        visible: control.expandable
        hoverEnabled: true
        focusPolicy: Qt.NoFocus
        Accessible.name: control.expanded ? "Zuklappen" : "Aufklappen"
        onClicked: control.expandToggled()

        background: Rectangle {
            color: arrow.hovered ? Theme.accent : "transparent"
        }

        Icon {
            anchors.centerIn: parent
            name: control.expanded ? "down" : "right"
            size: 18
            color: arrow.hovered ? Theme.textOnAccent : Theme.text
        }
    }

    HandCursor {}
}
