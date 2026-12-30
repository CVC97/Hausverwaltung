import QtQuick
import QtQuick.Templates as T

// Kleines Fenster, das unter einem Knopf der oberen Leiste hängt. Die Seite bleibt daneben
// sichtbar und wird nicht abgedunkelt.
T.Popup {
    id: root

    readonly property int available: (T.Overlay.overlay?.height ?? 0) - y - 40

    function toggle() {
        if (visible)
            close()
        else
            open()
    }

    popupType: T.Popup.Item
    x: (parent?.width ?? 0) - width
    y: (parent?.height ?? 0) + 18
    margins: 12
    padding: 24
    width: 480
    focus: true // damit Esc hier ankommt
    // Ein Klick auf den Knopf selbst schließt über toggle().
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent

    background: Rectangle {
        color: Theme.background
        border.width: Theme.line(1)
        border.pixelAligned: false
        border.color: Theme.border
    }
}
