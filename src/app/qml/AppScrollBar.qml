import QtQuick
import QtQuick.Templates as T

T.ScrollBar {
    id: control

    width: 12
    hoverEnabled: true
    visible: size < 1 && size > 0

    contentItem: Rectangle {
        implicitWidth: 12
        color: control.hovered || control.pressed ? Theme.accent : Theme.border
    }
}
