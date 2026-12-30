import QtQuick

// Scrollen mit dem Mausrad, als Kind eines Flickable. Ohne das verwirft Qt bei jeder Raste den
// Rest der vorigen Bewegung: Je schneller man dreht, desto weniger kommt an. Hier zählt jede
// Raste ganz. Beim Wischen auf dem Touchpad folgt die Seite den Fingern.
WheelHandler {
    id: root

    required property Flickable flickable

    // Beim üblichen Wert 3 sind es 144 Pixel je Raste, anderthalb Zeilen einer Liste.
    // Negativ steht unter Windows für „eine Seite“.
    readonly property int lines: Application.styleHints.wheelScrollLines
    readonly property real step: lines < 0 ? flickable.height
                                           : Math.min(flickable.height, lines * 48)

    // Unter Wayland meldet Qt auch das Mausrad als Touchpad. Das Gerät sagt also nichts aus;
    // Wischen erkennt man daran, dass es Pixel liefert.
    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad

    readonly property NumberAnimation glide: NumberAnimation {
        target: root.flickable
        property: "contentY"
        duration: 150
        easing.type: Easing.OutCubic
    }

    // Wer contentY selbst setzt, hält damit vorher die laufende Bewegung an.
    function stop() {
        glide.stop()
    }

    onWheel: event => {
        const top = flickable.originY
        const lowest = Math.max(top, top + flickable.contentHeight - flickable.height)
        const swiped = event.pixelDelta.y !== 0
        const from = glide.running && !swiped ? glide.to : flickable.contentY
        // Die Finger bewegen sich in Pixeln des Bildschirms, die Seite in ihren eigenen, siehe Zoom.
        const fingers = flickable.mapFromItem(null, 0, event.pixelDelta.y).y
                        - flickable.mapFromItem(null, 0, 0).y
        const way = swiped ? fingers : event.angleDelta.y / 120 * step
        const to = Math.max(top, Math.min(lowest, from - way))
        if (way === 0) // Beginn und Ende des Wischens
            return
        glide.stop()
        if (swiped) {
            flickable.contentY = to
        } else {
            glide.to = to
            glide.start()
        }
    }
}
