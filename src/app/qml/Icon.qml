import QtQuick
import QtQuick.Shapes

// Symbole als Linienzeichnung auf einem Raster von 24 × 24, damit sie in jeder Größe
// scharf sind und die Farbe der Ansicht annehmen.
Shape {
    id: root

    property string name
    property color color: Theme.text
    property int size: 24

    readonly property var paths: ({
        "back": "M15 4 L7 12 L15 20",
        "forward": "M9 4 L17 12 L9 20",
        "right": "M9 5 L16 12 L9 19",
        "down": "M5 9 L12 16 L19 9",
        "up": "M12 21 V5 M5 12 L12 5 L19 12",
        "plus": "M12 4 V20 M4 12 H20",
        "edit": "M4 20 L5 15 L16 4 L20 8 L9 19 Z M13 7 L17 11",
        "remove": "M4 7 H20 M9 7 V4 H15 V7 M6 7 L7 20 H17 L18 7 M10 11 V16 M14 11 V16",
        "sun": "M16 12 A4 4 0 1 1 8 12 A4 4 0 1 1 16 12 Z M12 2 V4 M12 20 V22 M2 12 H4 M20 12 H22 "
               + "M4.9 4.9 L6.3 6.3 M17.7 17.7 L19.1 19.1 M4.9 19.1 L6.3 17.7 M17.7 6.3 L19.1 4.9",
        "moon": "M20 14 A8.5 8.5 0 1 1 10 4 A7 7 0 0 0 20 14 Z",
        "house": "M3 11 L12 4 L21 11 M5 9.5 V20 H19 V9.5 M10 20 V14 H14 V20",
        "houses": "M2 12 L8.5 6 L15 12 M4 10.5 V20 H13 V10.5 M12 6.5 L15.5 3.5 L22 9.5 M20 8 V20 H16",
        "person": "M16 8 A4 4 0 1 1 8 8 A4 4 0 1 1 16 8 Z M4 21 V19 L8 15 H16 L20 19 V21",
        "bill": "M5 3 H19 V21 H5 Z M8 8 H16 M8 12 H16 M8 16 H12",
        "water": "M12 3 L17.4 10.6 A6.6 6.6 0 1 1 6.6 10.6 Z",
        "printer": "M7 8 V3 H17 V8 M7 17 H3 V8 H21 V17 H17 M7 13 H17 V21 H7 Z",
        "letter": "M3 5 H21 V19 H3 Z M3 6 L12 13 L21 6",
        "disk": "M3 3 H17 L21 7 V21 H3 Z M7 3 V9 H16 V3 M7 21 V13 H17 V21",
        // Zwei gekreuzte Schwerter: Klinge, Parierstange, Griff.
        "swords": "M14.5 17 L4 6.5 V3 H7.5 L18 13.5 M19.5 12 L13 18.5 M16.5 15.5 L21 20 "
                  + "M14.5 6.5 L18 3 H20 V6.5 L16.5 10 M9.5 11.5 L6 15 M4.5 12 L11 18.5 "
                  + "M7.5 15.5 L3 20",
        "info": "M21 12 A9 9 0 1 1 3 12 A9 9 0 1 1 21 12 Z M12 11 V17 M12 7 V9",
        "update": "M20 12 A8 8 0 0 0 5.5 7.3 M4 12 A8 8 0 0 0 18.5 16.7 M5.5 3 V7.5 H10 "
                  + "M18.5 21 V16.5 H14",
        "zoomIn": "M17 10 A7 7 0 1 1 3 10 A7 7 0 1 1 17 10 Z M15 15 L21 21 M10 7 V13 M7 10 H13",
        "zoomOut": "M17 10 A7 7 0 1 1 3 10 A7 7 0 1 1 17 10 Z M15 15 L21 21 M7 10 H13",
        "door": "M6 21 V3 H18 V21 M3 21 H21 M14 11 V13"
    })

    width: size
    height: size
    preferredRendererType: Shape.CurveRenderer

    ShapePath {
        scale: Qt.size(root.size / 24, root.size / 24)
        strokeColor: root.color
        strokeWidth: 2
        fillColor: "transparent"
        capStyle: ShapePath.FlatCap
        joinStyle: ShapePath.MiterJoin

        PathSvg {
            path: root.paths[root.name] ?? ""
        }
    }
}
