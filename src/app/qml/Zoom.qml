import QtQuick
import QtQuick.Templates as T

// Größe der ganzen Oberfläche. Vergrößert wird an einer Stelle das ganze Fenster, deshalb
// rechnen alle anderen Dateien mit ihren üblichen Maßen und müssen davon nichts wissen.
// Was das Fenster ausfüllen soll, liegt in diesem Element und nicht direkt im Fenster.
Item {
    id: root

    required property Window window
    required property size screenSize
    // So viel Platz braucht die Oberfläche mindestens, in ihren eigenen Maßen.
    required property size minimumSize

    property int chosen: 0 // in Prozent, 0 = passend zum Bildschirm

    readonly property int smallest: 50
    // Mehr passt nicht ins Fenster. Wird es verkleinert, wird die Oberfläche mit kleiner; die
    // Wahl bleibt gespeichert. Umgekehrt verändert der Zoom nie das Fenster.
    readonly property int largest: Math.max(smallest, Math.min(150,
        tens(Math.floor, window.width / minimumSize.width),
        tens(Math.floor, window.height / minimumSize.height)))
    // Entworfen für 2560 × 1440. Unter 70 % wäre die Schrift kleiner als unter Windows üblich.
    readonly property int automatic: Math.max(70, Math.min(100,
        tens(Math.round, Math.min(screenSize.width / 2560, screenSize.height / 1440))))

    readonly property int percent: Math.max(smallest, Math.min(largest, chosen || automatic))
    readonly property real factor: percent / 100
    readonly property bool canGrow: percent < largest
    readonly property bool canShrink: percent > smallest

    signal requested(int percent)

    function tens(rounding: var, value: real): int {
        return rounding(value * 10) * 10
    }

    function grow() {
        if (canGrow)
            requested(percent + 10)
    }

    function shrink() {
        if (canShrink)
            requested(percent - 10)
    }

    function reset() {
        requested(0)
    }

    // Menüs, Rückfragen und Erklärungen liegen in einer eigenen Ebene. Qt setzt sie immer wieder
    // auf die Größe des Fensters; sie muss aber so groß sein wie die verkleinerte Oberfläche,
    // sonst stehen sie an der falschen Stelle.
    readonly property Item overlay: T.Overlay.overlay

    // Keine Bindungen, weil die Reihenfolge zählt: Offene Fenster richten sich beim letzten
    // Schritt neu aus, dann muss alles andere schon stimmen.
    function fit() {
        const content = window.contentItem
        content.transformOrigin = Item.TopLeft
        content.scale = factor
        fitOverlay()
        width = window.width / factor
        height = window.height / factor
    }

    function fitOverlay() {
        if (!overlay)
            return
        overlay.width = window.width / factor
        overlay.height = window.height / factor
    }

    Component.onCompleted: fit()
    onFactorChanged: fit()
    onOverlayChanged: fit()

    Connections {
        target: root.window

        function onWidthChanged() {
            root.fit()
        }

        function onHeightChanged() {
            root.fit()
        }
    }

    Connections {
        target: root.overlay

        function onWidthChanged() {
            root.fitOverlay()
        }

        function onHeightChanged() {
            root.fitOverlay()
        }
    }

    // Strg und Mausrad. Liegt über allem, damit nicht stattdessen die Seite scrollt.
    Item {
        anchors.fill: parent
        z: 1

        WheelHandler {
            property real turned: 0 // Touchpads melden eine Raste in vielen kleinen Teilen

            acceptedModifiers: Qt.ControlModifier
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onActiveChanged: turned = 0
            onWheel: event => {
                turned += event.angleDelta.y
                if (Math.abs(turned) < 120)
                    return
                if (turned > 0)
                    root.grow()
                else
                    root.shrink()
                turned = 0
            }
        }
    }
}
