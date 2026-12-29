pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// Kurze Erklärung zur geöffneten Seite, hängt unter dem „i“ in der oberen Leiste. Die Seite
// bleibt daneben sichtbar und wird nicht abgedunkelt.
T.Popup {
    id: root

    property string topic // siehe HelpTexts
    readonly property var help: texts.topics[topic] ?? null

    readonly property int available: (parent?.Window.height ?? 0) - y - 40

    function toggle() {
        if (visible)
            close()
        else
            open()
    }

    onTopicChanged: close()

    popupType: T.Popup.Item
    x: (parent?.width ?? 0) - width
    y: (parent?.height ?? 0) + 18
    margins: 12
    padding: 24
    rightPadding: 6 // dazu der Platz für den Scrollbalken, siehe content
    width: 480
    height: Math.min(available, content.implicitHeight + topPadding + bottomPadding)
    focus: true // damit Esc hier ankommt
    // Ein Klick auf das „i“ selbst schließt über toggle().
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent

    HelpTexts {
        id: texts
    }

    component Heading: Text {
        Layout.fillWidth: true
        Layout.topMargin: 12
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontNormal
        font.weight: Font.DemiBold
    }

    component Paragraph: Text {
        Layout.fillWidth: true
        color: Theme.textMuted
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontNormal
        wrapMode: Text.WordWrap
    }

    contentItem: Flickable {
        id: scroller

        contentHeight: content.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: AppScrollBar {}

        WheelScroll {
            flickable: scroller
        }

        ColumnLayout {
            id: content

            width: root.availableWidth - 20
            spacing: 10

            Text {
                Layout.fillWidth: true
                text: root.help?.title ?? ""
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontLarge
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
            }

            Paragraph {
                text: root.help?.about ?? ""
            }

            Heading {
                visible: (root.help?.actions ?? []).length > 0
                text: "Was Sie hier tun können"
            }

            Repeater {
                model: root.help?.actions ?? []

                RowLayout {
                    id: action

                    required property string modelData

                    Layout.fillWidth: true
                    spacing: 14

                    Rectangle {
                        Layout.alignment: Qt.AlignTop
                        Layout.topMargin: 8
                        Layout.leftMargin: 8
                        Layout.rightMargin: 8
                        Layout.preferredWidth: 6
                        Layout.preferredHeight: 6
                        color: Theme.accent
                    }

                    Paragraph {
                        text: action.modelData
                    }
                }
            }

            Heading {
                visible: (root.help?.symbols ?? []).length > 0
                text: "Symbole"
            }

            Repeater {
                model: root.help?.symbols ?? []

                RowLayout {
                    id: entry

                    required property var modelData

                    Layout.fillWidth: true
                    spacing: 14

                    Icon {
                        Layout.alignment: Qt.AlignTop
                        name: entry.modelData.symbol
                        size: 22
                    }

                    Paragraph {
                        text: entry.modelData.text
                    }
                }
            }
        }
    }

    background: Rectangle {
        color: Theme.background
        border.width: 1
        border.color: Theme.border
    }
}
