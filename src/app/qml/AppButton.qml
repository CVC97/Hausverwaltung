import QtQuick
import QtQuick.Templates as T

T.Button {
    id: control

    // Die wichtigste Aktion eines Bildschirms wird gefüllt dargestellt.
    property bool primary: false

    readonly property bool accented: hovered || down

    implicitWidth: label.implicitWidth + leftPadding + rightPadding
    implicitHeight: Theme.controlHeight
    leftPadding: 24
    rightPadding: 24
    hoverEnabled: true
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontNormal
    font.weight: Font.DemiBold

    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    contentItem: Text {
        id: label
        text: control.text
        font: control.font
        color: control.accented ? Theme.textOnAccent
                                    : control.primary ? Theme.background : Theme.text
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter

        Behavior on color {
            ColorAnimation { duration: Theme.fadeDuration }
        }
    }

    background: Rectangle {
        color: control.down ? Theme.accentPressed
                            : control.hovered ? Theme.accent
                                              : control.primary ? Theme.text : Theme.surface
        border.width: Theme.line(control.visualFocus ? 3 : control.primary || control.accented ? 0 : 1)
        border.pixelAligned: false
        border.color: control.visualFocus ? Theme.accent : Theme.border

        Behavior on color {
            ColorAnimation { duration: Theme.fadeDuration }
        }
    }

    HandCursor {}
}
