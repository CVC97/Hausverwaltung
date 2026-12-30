pragma Singleton
import QtQuick

// Alle Farben und Maße der Oberfläche an einer Stelle.
// Regel: Schrift nur in text/textMuted, accent nur für Flächen, Linien und Hover.
QtObject {
    property bool dark: true

    readonly property color accent: "#fa2a55"
    readonly property color accentPressed: "#d41d44"
    readonly property color textOnAccent: "#ffffff"
    readonly property color background: dark ? "#1e1e1e" : "#ffffff"
    readonly property color surface: dark ? "#2a2a2a" : "#f0f0f0"
    readonly property color surfaceHover: dark ? "#363636" : "#e4e4e4"
    readonly property color border: dark ? "#6e6e6e" : "#8a8a8a"
    readonly property color text: dark ? "#ffffff" : "#2a2a2a"
    readonly property color textMuted: dark ? "#b8b8b8" : "#5a5a5a"

    readonly property string fontFamily: "Inter"
    readonly property int fontNormal: 18
    readonly property int fontLarge: 22
    readonly property int fontTitle: 34

    readonly property int spacing: 16
    // So viel muss zum Scrollen übrig bleiben, etwa drei Zeilen einer Liste. Sonst bleibt oben
    // nichts stehen.
    readonly property int minimumScroll: 260
    readonly property int fieldSpacing: 24 // zwischen zwei Feldern untereinander, in jedem Formular
    readonly property int margin: 40
    readonly property int sidebarWidth: 332
    readonly property int contentWidth: 1200
    readonly property int controlHeight: 52
    readonly property int formWidth: 640
    readonly property int fadeDuration: 120

    // Bildschirmpixel je Pixel der Oberfläche, siehe Zoom. Setzt Main.
    property real pixels: 1

    // Dicke für Linien und Rahmen: immer ganze Bildschirmpixel, mindestens einer. Sonst
    // verschwinden dünne Linien, wenn alles kleiner angezeigt wird. Rahmen brauchen dazu
    // border.pixelAligned: false. Der Zuschlag fängt Rundungsfehler ab.
    function line(width: int): real {
        return width === 0 ? 0 : (Math.max(1, Math.round(width * pixels)) + 0.01) / pixels
    }
}
