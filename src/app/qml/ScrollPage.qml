import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// Scrollbarer Bereich, dessen Inhalt untereinander steht. Wer mit der Tastatur weitergeht,
// sieht immer das Feld, in dem er gerade ist.
Flickable {
    id: root

    property alias spacing: content.spacing
    property int maximumWidth: 100000
    property int bottomPadding: 0
    property real topInset: 0 // so viel ist oben von einer stehenden Überschrift verdeckt
    readonly property alias columnWidth: content.width

    default property alias items: content.data

    readonly property Item focusItem: Window.activeFocusItem

    // Erst nach dem laufenden Schritt: Ein gerade angelegtes Feld hat vorher noch keinen Platz.
    onFocusItemChanged: Qt.callLater(reveal)

    function settle() {
        content.ensurePolished()
    }

    function reveal() {
        content.ensurePolished()
        let parent = focusItem
        while (parent && parent !== content && !parent["pinned"])
            parent = parent.parent
        if (parent !== content)
            return
        wheel.stop()
        const margin = topInset + 40 // damit auch die Beschriftung über dem Feld zu sehen ist
        const top = focusItem.mapToItem(content, 0, 0).y
        const lowest = Math.max(0, contentHeight - height)
        contentY = Math.max(0, Math.min(lowest, top - margin,
                                        Math.max(contentY, top + focusItem.height + 8 - height)))
    }

    contentWidth: width
    contentHeight: content.implicitHeight + bottomPadding
    boundsBehavior: Flickable.StopAtBounds
    clip: true

    T.ScrollBar.vertical: AppScrollBar {}

    WheelScroll {
        id: wheel
        flickable: root
    }

    ColumnLayout {
        id: content

        // Rechts Platz für den Scrollbalken, sobald er gebraucht wird.
        width: Math.min(root.width - (root.contentHeight > root.height ? 24 : 0),
                        root.maximumWidth)
        spacing: 20
    }
}
