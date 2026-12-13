import QtQuick
import QtQuick.Shapes

// Programmlogo: Haus mit den Zeilen einer Abrechnung. Gleicher Pfad wie in assets/logo/logo.svg.
Shape {
    id: root

    property int size: 30

    width: size
    height: size
    preferredRendererType: Shape.CurveRenderer

    ShapePath {
        scale: Qt.size(root.size / 24, root.size / 24)
        fillColor: Theme.accent
        fillRule: ShapePath.OddEvenFill
        strokeColor: "transparent"
        strokeWidth: -1

        PathSvg {
            path: "M12 1.5 L22.5 10 V22.5 H1.5 V10 Z M6.5 11 H17.5 V13 H6.5 Z "
                  + "M6.5 14.5 H17.5 V16.5 H6.5 Z M6.5 18 H12.5 V20 H6.5 Z"
        }
    }
}
