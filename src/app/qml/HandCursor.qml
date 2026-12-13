import QtQuick

// Zeigt über dem umgebenden Knopf die Hand als Mauszeiger.
// Kein HoverHandler: Der lässt Qt (6.10) einen Rechtsklick mit leichter Mausbewegung
// wie einen normalen Klick behandeln.
MouseArea {
    anchors.fill: parent
    acceptedButtons: Qt.NoButton
    cursorShape: Qt.PointingHandCursor
}
