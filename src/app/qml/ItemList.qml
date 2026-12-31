pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

// Liste anklickbarer Zeilen für jedes Modell vom Typ ListModel. Sie ist so hoch wie ihr
// Inhalt; gescrollt wird die ganze Seite.
// Eine Zeile ohne itemId, z. B. ein Leerstand, steht nur zur Übersicht da.
// Mit sortable lässt sich jede Zeile verschieben: links, bis einschließlich der Nummer, mit der
// Maus (der Mauszeiger zeigt es) oder mit Alt und den Pfeiltasten.
ListView {
    id: root

    property bool sortable: false
    property ScrollPage scroller // die Seite, in der die Liste steht

    signal opened(string itemId)
    signal reordered() // nach dem Loslassen; das Modell hat schon die neue Reihenfolge
    signal menuRequested(string itemId, Item source, point position)

    implicitHeight: contentHeight
    interactive: false
    currentIndex: -1 // eine ausgewählte Zeile gibt es nicht
    spacing: 12

    readonly property int rowHeight: 84
    readonly property int step: rowHeight + spacing
    readonly property int numberGap: 28 // von der roten Linie zur Nummer und von ihr zum Titel
    property real numberWidth: 0 // Breite der längsten Nummer
    property Item draggedRow: null
    property real dragY // wo die gezogene Zeile in der Liste zu sehen ist
    property real grabOffset // Abstand vom oberen Rand der Zeile zum Mauszeiger
    property real pointerY // Mauszeiger im Fenster
    property bool dragging: false // false auch, während die losgelassene Zeile noch einrastet

    function startDrag(row: Item, sceneY: real) {
        settle.stop()
        pointerY = sceneY
        dragY = row.y
        grabOffset = mapFromItem(null, 0, sceneY).y - row.y
        draggedRow = row
        dragging = true
    }

    function drag() {
        const top = mapFromItem(null, 0, pointerY).y - grabOffset
        dragY = Math.max(0, Math.min((count - 1) * step, top))
        model.move(draggedRow.index, Math.round(dragY / step))
    }

    function drop(from: int) {
        dragging = false
        settle.to = draggedRow.index * step
        settle.restart()
        if (draggedRow.index !== from)
            reordered()
    }

    function moveByKey(row: Item, to: int) {
        if (dragging || to < 0 || to >= count)
            return
        model.move(row.index, to)
        reordered()
    }

    NumberAnimation {
        id: settle
        target: root
        property: "dragY"
        duration: Theme.fadeDuration
        onFinished: root.draggedRow = null
    }

    // Am oberen und unteren Rand der Seite scrollt sie beim Ziehen mit.
    FrameAnimation {
        running: root.dragging
        onTriggered: {
            const edge = 60
            const y = root.scroller.mapFromItem(null, 0, root.pointerY).y
            const beyond = Math.min(0, y - edge) + Math.max(0, y - (root.scroller.height - edge))
            if (beyond === 0)
                return
            const lowest = Math.max(0, root.scroller.contentHeight - root.scroller.height)
            const speed = Math.max(-edge, Math.min(edge, beyond)) * 12
            root.scroller.contentY = Math.max(0, Math.min(lowest,
                root.scroller.contentY + speed * frameTime))
            root.drag()
        }
    }

    // Mit den Pfeiltasten verschoben, bleibt die Zeile zu sehen.
    move: Transition {
        onRunningChanged: if (!running && !root.dragging) root.scroller.reveal()

        NumberAnimation { property: "y"; duration: Theme.fadeDuration }
    }

    moveDisplaced: Transition {
        NumberAnimation { property: "y"; duration: Theme.fadeDuration }
    }

    delegate: T.AbstractButton {
        id: row

        required property int index
        required property string itemId
        required property string title
        required property string subtitle
        required property string detail
        required property string number
        required property string amount

        readonly property bool openable: itemId.length > 0
        readonly property bool lifted: root.draggedRow === row
        // Beim Ziehen ist nur die gezogene Zeile hervorgehoben.
        readonly property bool marked: lifted || (!root.dragging && (hovered || down))

        objectName: "row" + index
        width: root.width
        height: root.rowHeight
        enabled: openable
        z: lifted ? 1 : 0
        transform: Translate { y: row.lifted ? root.dragY - row.y : 0 }
        hoverEnabled: true
        text: title
        Accessible.description: subtitle
        Keys.onReturnPressed: click()
        Keys.onEnterPressed: click()
        Keys.onPressed: event => {
            const up = event.key === Qt.Key_Up
            if (!root.sortable || !(event.modifiers & Qt.AltModifier)
                || !(up || event.key === Qt.Key_Down))
                return
            event.accepted = true
            root.moveByKey(row, row.index + (up ? -1 : 1))
        }
        T.ContextMenu.onRequested: position => root.menuRequested(itemId, row, position)
        onClicked: root.opened(itemId)

        background: Rectangle {
            color: row.marked ? Theme.surfaceHover : row.openable ? Theme.surface : "transparent"
            border.width: row.openable ? 0 : Theme.line(1)
            border.pixelAligned: false
            border.color: Theme.surfaceHover

            Behavior on color {
                ColorAnimation { duration: Theme.fadeDuration }
            }

            Rectangle {
                id: marker
                width: 5
                height: parent.height
                visible: row.marked || row.visualFocus
                color: Theme.accent
            }
        }

        // Überall so breit wie die längste Nummer, damit die Titel untereinander stehen.
        Text {
            id: numberText
            anchors.left: parent.left
            anchors.leftMargin: visible ? marker.width + root.numberGap : 24
            anchors.verticalCenter: parent.verticalCenter
            width: visible ? root.numberWidth : 0
            visible: row.number.length > 0
            text: row.number
            color: Theme.textMuted
            font.pixelSize: Theme.fontLarge
            onImplicitWidthChanged: root.numberWidth = Math.max(root.numberWidth, implicitWidth)
        }

        Column {
            anchors.left: numberText.right
            anchors.right: details.left
            anchors.leftMargin: numberText.visible ? root.numberGap : 0
            anchors.rightMargin: 24
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4

            Text {
                width: parent.width
                text: row.title
                textFormat: Text.PlainText
                color: Theme.text
                font.pixelSize: Theme.fontLarge
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            Text {
                width: parent.width
                visible: text.length > 0
                text: row.subtitle
                textFormat: Text.PlainText
                color: Theme.textMuted
                font.pixelSize: Theme.fontNormal
                elide: Text.ElideRight
            }
        }

        Column {
            id: details
            anchors.right: arrow.left
            anchors.rightMargin: 24
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4

            Text {
                anchors.right: parent.right
                visible: text.length > 0
                text: row.amount
                color: Theme.text
                font.pixelSize: Theme.fontNormal
                font.weight: Font.DemiBold
            }

            Text {
                anchors.right: parent.right
                text: row.detail
                color: Theme.textMuted
                font.pixelSize: Theme.fontNormal
            }
        }

        Icon {
            id: arrow
            anchors.right: parent.right
            anchors.rightMargin: 24
            anchors.verticalCenter: parent.verticalCenter
            visible: row.openable // der Platz bleibt, damit die Zusätze untereinander stehen
            name: "right"
            size: 20
        }

        HandCursor {}

        // Hier wird gezogen. Ein Klick ohne Ziehen öffnet die Zeile wie überall sonst.
        MouseArea {
            id: grip

            property real pressY
            property int startIndex
            readonly property bool dragging: root.dragging && row.lifted

            width: numberText.x + numberText.width + 14
            height: parent.height
            visible: root.sortable && root.count > 1
            hoverEnabled: true
            preventStealing: true // sonst würde stattdessen die Seite gescrollt
            cursorShape: Qt.SizeVerCursor
            onPressed: mouse => pressY = mapToItem(null, 0, mouse.y).y
            onPositionChanged: mouse => {
                if (!pressed)
                    return
                const y = mapToItem(null, 0, mouse.y).y
                if (!dragging) {
                    if (Math.abs(y - pressY) < Application.styleHints.startDragDistance)
                        return
                    row.forceActiveFocus(Qt.MouseFocusReason)
                    startIndex = row.index
                    root.startDrag(row, pressY)
                }
                root.pointerY = y
                root.drag()
            }
            onReleased: {
                if (dragging)
                    root.drop(startIndex)
                else if (containsMouse)
                    row.click()
            }
            onCanceled: if (dragging) root.drop(startIndex)

            Tip {
                x: numberText.x
                visible: grip.containsMouse && !root.dragging
                text: "Verschieben: ziehen oder Alt + Pfeiltasten"
            }
        }
    }
}
