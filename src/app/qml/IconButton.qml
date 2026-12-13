import QtQuick
import QtQuick.Templates as T

// Quadratischer Knopf mit Symbol. text ist Pflicht: Er erscheint beim Darüberfahren
// als Erklärung und wird von Bildschirmlesern vorgelesen.
T.Button {
    id: control

    property string symbol
    property bool primary: false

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
        border.width: control.visualFocus ? 3 : 0
        border.color: Theme.accent

        Behavior on color {
            ColorAnimation { duration: Theme.fadeDuration }
        }
    }

    T.ToolTip {
        id: tip

        x: 0
        y: control.height + 8
        margins: 8
        padding: 10
        implicitWidth: implicitContentWidth + leftPadding + rightPadding
        implicitHeight: implicitContentHeight + topPadding + bottomPadding
        visible: control.hovered || control.visualFocus
        delay: 400
        text: control.text

        contentItem: Text {
            text: tip.text
            textFormat: Text.PlainText
            color: Theme.background
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontNormal
        }

        background: Rectangle {
            color: Theme.text
        }
    }

    HandCursor {}
}
