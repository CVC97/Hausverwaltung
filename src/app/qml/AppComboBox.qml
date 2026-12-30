pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

// Auswahlfeld im Aussehen von AppTextField. model ist eine Liste von { value, text }.
T.ComboBox {
    id: control

    implicitHeight: Theme.controlHeight
    leftPadding: 14
    rightPadding: 40
    hoverEnabled: true
    textRole: "text"
    valueRole: "value"
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontNormal

    contentItem: Text {
        text: control.displayText
        color: Theme.text
        font: control.font
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
    }

    indicator: Icon {
        x: control.width - width - 12
        anchors.verticalCenter: parent.verticalCenter
        name: "down"
        size: 18
    }

    background: Rectangle {
        color: control.hovered && !control.activeFocus ? Theme.surfaceHover : Theme.surface
        border.width: Theme.line(control.activeFocus ? 2 : 1)
        border.pixelAligned: false
        border.color: control.activeFocus ? Theme.accent
                                          : control.hovered ? Theme.text : Theme.border
    }

    delegate: T.ItemDelegate {
        id: entry

        required property int index
        required property var modelData

        objectName: "option" + index
        width: ListView.view.width
        implicitHeight: 46
        hoverEnabled: true
        highlighted: control.highlightedIndex === index
        text: modelData.text

        contentItem: Text {
            leftPadding: 14
            text: entry.text
            color: entry.highlighted ? Theme.textOnAccent : Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontNormal
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }

        background: Rectangle {
            color: entry.highlighted ? Theme.accent : "transparent"
        }
    }

    popup: T.Popup {
        y: control.height
        width: control.width
        height: contentItem.implicitHeight + 2
        margins: 8
        padding: 1

        contentItem: ListView {
            implicitHeight: contentHeight
            clip: true
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
        }

        background: Rectangle {
            color: Theme.background
            border.width: Theme.line(1)
            border.pixelAligned: false
            border.color: Theme.border
        }
    }

    HandCursor {}
}
