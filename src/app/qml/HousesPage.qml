pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

ColumnLayout {
    id: root

    required property var houses

    signal newHouseRequested()

    spacing: 24

    RowLayout {
        Layout.fillWidth: true

        Text {
            Layout.fillWidth: true
            text: "Häuser"
            color: Theme.text
            font.pixelSize: Theme.fontTitle
            font.weight: Font.DemiBold
        }

        AppButton {
            objectName: "newHouseButton"
            text: "Haus anlegen"
            primary: true
            onClicked: root.newHouseRequested()
        }
    }

    Text {
        Layout.fillWidth: true
        visible: root.houses.count === 0
        text: "Es ist noch kein Haus angelegt. Klicken Sie oben rechts auf „Haus anlegen“."
        color: Theme.textMuted
        font.pixelSize: Theme.fontNormal
        wrapMode: Text.WordWrap
    }

    ListView {
        id: list

        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: 12
        boundsBehavior: Flickable.StopAtBounds
        model: root.houses

        delegate: Rectangle {
            id: row

            required property string name
            required property string address

            width: ListView.view.width - 20
            height: 84
            color: Theme.surface

            Column {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.margins: 24
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4

                Text {
                    width: parent.width
                    text: row.name
                    color: Theme.text
                    font.pixelSize: Theme.fontLarge
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                Text {
                    width: parent.width
                    visible: text.length > 0
                    text: row.address
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontNormal
                    elide: Text.ElideRight
                }
            }
        }

        T.ScrollBar.vertical: T.ScrollBar {
            id: scrollBar

            width: 12
            hoverEnabled: true
            visible: list.contentHeight > list.height

            contentItem: Rectangle {
                implicitWidth: 12
                color: scrollBar.hovered || scrollBar.pressed ? Theme.accent : Theme.border
            }
        }
    }
}
