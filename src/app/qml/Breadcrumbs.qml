pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

// Zeigt, in welcher Ebene man sich befindet. Alle Einträge außer dem letzten führen dorthin.
Row {
    id: root

    // Liste von { text, place }; place fehlt bei einem Formular.
    property var path: []

    signal opened(var place)
    signal menuRequested(var place, Item source, point position)

    spacing: 12

    Repeater {
        model: root.path

        Row {
            id: crumb

            required property int index
            required property var modelData
            readonly property bool last: index === root.path.length - 1

            spacing: root.spacing

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: -3 // Mitte der Schrift ohne Unterstreichung
                visible: crumb.index > 0
                name: "right"
                size: 14
                color: Theme.textMuted
            }

            T.AbstractButton {
                id: link

                objectName: "crumb" + crumb.index
                enabled: !crumb.last
                hoverEnabled: true
                text: crumb.modelData.text
                implicitWidth: Math.min(label.implicitWidth, 300)
                implicitHeight: label.implicitHeight + 6
                Accessible.role: Accessible.Link
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                T.ContextMenu.onRequested: position => {
                    if (crumb.modelData.place?.houseId)
                        root.menuRequested(crumb.modelData.place, link, position)
                }
                onClicked: root.opened(crumb.modelData.place)

                contentItem: Text {
                    id: label
                    text: link.text
                    textFormat: Text.PlainText
                    color: crumb.last ? Theme.text : Theme.textMuted
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontNormal
                    font.weight: crumb.last ? Font.DemiBold : Font.Normal
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    visible: !crumb.last
                    height: Theme.line(link.hovered || link.visualFocus ? 3 : 1)
                    color: link.hovered || link.visualFocus ? Theme.accent : Theme.border
                }

                HandCursor {
                    visible: !crumb.last
                }
            }
        }
    }
}
