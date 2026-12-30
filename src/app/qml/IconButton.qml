import QtQuick
import QtQuick.Templates as T

// Quadratischer Knopf mit Symbol. text ist Pflicht: Er erscheint beim Darüberfahren
// als Erklärung und wird von Bildschirmlesern vorgelesen.
T.Button {
    id: control

    property string symbol
    property bool primary: false
    property bool opened: false // was der Knopf öffnet, ist gerade zu sehen

    readonly property bool accented: enabled && (hovered || down)

    implicitWidth: 48
    implicitHeight: 48
    hoverEnabled: true
    Accessible.name: text

    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: control.symbol
            opacity: control.enabled ? 1 : 0.3
            color: control.accented ? Theme.textOnAccent
                                    : control.primary ? Theme.background : Theme.text
        }
    }

    background: Rectangle {
        color: !control.enabled ? "transparent"
                                : control.down ? Theme.accentPressed
                                               : control.hovered ? Theme.accent
                                                                 : control.primary ? Theme.text
                                                                                   : "transparent"
        border.width: Theme.line(control.visualFocus ? 3 : 0)
        border.pixelAligned: false
        border.color: Theme.accent

        Behavior on color {
            ColorAnimation { duration: Theme.fadeDuration }
        }
    }

    Tip {
        visible: !control.opened && (control.hovered || control.visualFocus)
        text: control.text
    }

    HandCursor {}
}
