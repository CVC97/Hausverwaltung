pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

// Liste anklickbarer Zeilen für jedes Modell vom Typ ListModel.
ListView {
    id: root

    signal opened(string itemId)
    signal menuRequested(string itemId, Item source, point position)

    readonly property bool scrollable: contentHeight > height

    clip: true
    spacing: 12
    boundsBehavior: Flickable.StopAtBounds

    T.ScrollBar.vertical: AppScrollBar {}

    delegate: T.AbstractButton {
        id: row

        required property int index
        required property string itemId
        required property string title
        required property string subtitle
        required property string detail

        objectName: "row" + index
        width: root.width - (root.scrollable ? 24 : 0)
        height: 84
        hoverEnabled: true
        text: title
        Accessible.description: subtitle
        Keys.onReturnPressed: click()
        Keys.onEnterPressed: click()
        onActiveFocusChanged: if (activeFocus) root.positionViewAtIndex(index, ListView.Contain)
        T.ContextMenu.onRequested: position => root.menuRequested(itemId, row, position)
        onClicked: root.opened(itemId)

        background: Rectangle {
            color: row.hovered || row.down ? Theme.surfaceHover : Theme.surface

            Behavior on color {
                ColorAnimation { duration: Theme.fadeDuration }
            }

            Rectangle {
                width: 5
                height: parent.height
                visible: row.hovered || row.down || row.visualFocus
                color: Theme.accent
            }
        }

        Column {
            anchors.left: parent.left
            anchors.right: detailText.left
            anchors.leftMargin: 24
            anchors.rightMargin: 24
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4

            Text {
                width: parent.width
                text: row.title
                textFormat: Text.PlainText
                color: Theme.text
                font.pixelSize: Theme.fontLarge
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            Text {
                width: parent.width
                visible: text.length > 0
                text: row.subtitle
                textFormat: Text.PlainText
                color: Theme.textMuted
                font.pixelSize: Theme.fontNormal
                elide: Text.ElideRight
            }
        }

        Text {
            id: detailText
            anchors.right: arrow.left
            anchors.rightMargin: 24
            anchors.verticalCenter: parent.verticalCenter
            text: row.detail
            color: Theme.textMuted
            font.pixelSize: Theme.fontNormal
        }

        Icon {
            id: arrow
            anchors.right: parent.right
            anchors.rightMargin: 24
            anchors.verticalCenter: parent.verticalCenter
            name: "right"
            size: 20
        }

        HandCursor {}
    }
}
