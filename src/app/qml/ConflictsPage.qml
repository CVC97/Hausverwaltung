pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// Alle Abweichungen im Programm, oben die offenen, darunter die geklärten.
Item {
    id: root

    required property var model // ConflictModel

    signal opened(var conflict)
    signal upRequested()

    component Hint: Text {
        Layout.fillWidth: true
        color: Theme.textMuted
        font.pixelSize: Theme.fontNormal
        wrapMode: Text.WordWrap
    }

    component ConflictList: ColumnLayout {
        id: list

        property var conflicts: []
        property bool cleared: false

        Layout.fillWidth: true
        visible: conflicts.length > 0
        spacing: 12

        Repeater {
            model: list.conflicts

            Rectangle {
                id: card

                required property int index
                required property var modelData

                Layout.fillWidth: true
                implicitHeight: content.implicitHeight + 40
                color: Theme.surface

                ColumnLayout {
                    id: content

                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 20
                    anchors.leftMargin: 24
                    anchors.rightMargin: 24
                    spacing: 6

                    Text {
                        Layout.fillWidth: true
                        text: card.modelData.title
                        textFormat: Text.PlainText
                        color: Theme.text
                        elide: Text.ElideRight
                        font.pixelSize: Theme.fontLarge
                        font.weight: Font.DemiBold
                    }

                    Text {
                        Layout.fillWidth: true
                        text: card.modelData.place
                        textFormat: Text.PlainText
                        color: Theme.textMuted
                        elide: Text.ElideRight
                        font.pixelSize: Theme.fontNormal
                    }

                    Text {
                        Layout.fillWidth: true
                        Layout.topMargin: 6
                        text: card.modelData.details
                        textFormat: Text.PlainText
                        color: Theme.text
                        wrapMode: Text.Wrap
                        font.pixelSize: Theme.fontNormal
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 14
                        spacing: Theme.spacing
                        uniformCellSizes: true

                        AppButton {
                            objectName: (list.cleared ? "clearedOpen" : "conflictOpen") + card.index
                            Layout.fillWidth: true
                            text: card.modelData.openText
                            onClicked: root.opened(card.modelData)
                        }

                        AppButton {
                            objectName: (list.cleared ? "conflictReopen" : "conflictClear")
                                        + card.index
                            Layout.fillWidth: true
                            text: list.cleared ? "Wieder öffnen" : "Als geklärt markieren"
                            onClicked: root.model.setCleared(card.modelData.key, !list.cleared)
                        }
                    }
                }
            }
        }
    }

    ColumnLayout {
        width: Math.min(root.width, Theme.contentWidth)
        height: root.height
        spacing: 24

        PageHeader {
            Layout.fillWidth: true
            symbol: "swords"
            title: "Konflikte"
            subtitle: root.model.openCount + " offen  ·  " + root.model.cleared.length + " geklärt"
            parentTitle: "Alle Häuser"
            editable: false
            onUpRequested: root.upRequested()
        }

        ScrollPage {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 48

            ErrorNote {
                Layout.fillWidth: true
                message: root.model.errorMessage
            }

            SectionHeader {
                Layout.fillWidth: true
                title: "Offen"
            }

            Hint {
                text: root.model.openCount > 0
                      ? "Hier wurde von Hand etwas anderes eingetragen, als sich aus den "
                        + "Monatsbeträgen oder den abgelesenen Wasserständen ergibt. Stimmt das "
                        + "so, markieren Sie es als geklärt. Sonst ändern Sie einen der beiden "
                        + "Werte."
                      : "Zurzeit gibt es keine offenen Konflikte."
            }

            ConflictList {
                conflicts: root.model.open
            }

            SectionHeader {
                Layout.fillWidth: true
                Layout.topMargin: 24
                visible: root.model.cleared.length > 0
                title: "Geklärt"
            }

            Hint {
                visible: root.model.cleared.length > 0
                text: "Diese Abweichungen haben Sie bestätigt. Ändert sich einer der Werte, "
                      + "stehen sie wieder unter „Offen“."
            }

            ConflictList {
                conflicts: root.model.cleared
                cleared: true
            }
        }
    }
}
