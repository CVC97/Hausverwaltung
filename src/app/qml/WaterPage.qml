pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// Wasserstände eines Hauses für ein Jahr: je Mieter eine Zeile pro Zähler und die Summe.
Item {
    id: root

    property var sheet: ({}) // siehe WaterModel::sheet
    property alias title: header.title
    property alias parentTitle: header.parentTitle

    property string savedPath    // gerade gespeichertes PDF
    property string errorMessage // warum das Speichern nicht ging

    property real numberWidth: 0 // Breite der längsten Wohnungsnummer

    signal upRequested()
    signal editRequested()
    signal removeRequested()
    signal pdfRequested()

    // Spalte mit fester Breite, damit die Zahlen aller Wohnungen untereinander stehen.
    component Cell: Text {
        Layout.preferredWidth: 110
        horizontalAlignment: Text.AlignRight
        color: Theme.text
        font.pixelSize: Theme.fontNormal
    }

    component Line: Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.line(1)
        color: Theme.surfaceHover
    }

    ColumnLayout {
        width: Math.min(root.width, Theme.contentWidth)
        height: root.height
        spacing: 24

        PageHeader {
            id: header
            Layout.fillWidth: true
            symbol: "water"
            subtitle: root.sheet.summary ?? ""
            onUpRequested: root.upRequested()
            onEditRequested: root.editRequested()
            onRemoveRequested: root.removeRequested()
        }

        HeadPage {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 48

            head: [
                SectionHeader {
                    Layout.fillWidth: true
                    title: "Verbrauch je Mieter"
                    pdfText: (root.sheet.shares ?? []).length > 0 ? "PDF zum Drucken erstellen" : ""
                    onPdfRequested: root.pdfRequested()
                },
                CheckLine {
                    visible: (root.sheet.check?.sum ?? "").length > 0
                    check: root.sheet.check
                },
                ErrorNote {
                    Layout.fillWidth: true
                    message: root.errorMessage
                },
                Text {
                    Layout.fillWidth: true
                    visible: root.savedPath.length > 0
                    text: "Gespeichert unter: " + root.savedPath
                    textFormat: Text.PlainText
                    color: Theme.text
                    font.pixelSize: Theme.fontNormal
                    wrapMode: Text.Wrap
                }
            ]

            ErrorNote {
                Layout.fillWidth: true
                message: root.sheet.problems ?? ""
            }

            Text {
                Layout.fillWidth: true
                visible: (root.sheet.shares ?? []).length === 0
                text: "In diesem Jahr ist in diesem Haus kein Mieter eingetragen."
                color: Theme.textMuted
                font.pixelSize: Theme.fontNormal
                wrapMode: Text.WordWrap
            }

            Repeater {
                model: root.sheet.shares ?? []

                Rectangle {
                    id: card

                    required property int index
                    required property var modelData

                    objectName: "share" + index
                    Layout.fillWidth: true
                    implicitHeight: content.implicitHeight + 36
                    color: Theme.surface

                    ColumnLayout {
                        id: content

                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.topMargin: 18
                        anchors.leftMargin: 24
                        anchors.rightMargin: 24
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 24

                            Text {
                                Layout.preferredWidth: root.numberWidth
                                text: card.modelData.apartmentNumber
                                color: Theme.textMuted
                                font.pixelSize: Theme.fontLarge
                                onImplicitWidthChanged:
                                    root.numberWidth = Math.max(root.numberWidth, implicitWidth)
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4

                                Text {
                                    Layout.fillWidth: true
                                    text: card.modelData.tenant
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
                            }

                            Text {
                                objectName: "sum" + card.index
                                text: card.modelData.sum
                                color: Theme.text
                                font.pixelSize: Theme.fontLarge
                                font.weight: Font.DemiBold
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.topMargin: 6
                            visible: card.modelData.lines.length > 0
                            spacing: 16

                            Item { Layout.fillWidth: true }
                            Cell { text: card.modelData.endLabel; color: Theme.textMuted }
                            Cell { text: card.modelData.startLabel; color: Theme.textMuted }
                            Cell { text: "Verbrauch"; color: Theme.textMuted }
                        }

                        Repeater {
                            model: card.modelData.lines

                            ColumnLayout {
                                id: line

                                required property var modelData

                                Layout.fillWidth: true
                                spacing: 10

                                Line {}

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 16

                                    Text {
                                        Layout.maximumWidth: implicitWidth
                                        Layout.fillWidth: true
                                        text: line.modelData.name
                                        textFormat: Text.PlainText
                                        color: Theme.text
                                        wrapMode: Text.Wrap
                                        font.pixelSize: Theme.fontNormal
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: line.modelData.number.length > 0
                                              ? "Nr. " + line.modelData.number : ""
                                        textFormat: Text.PlainText
                                        color: Theme.textMuted
                                        elide: Text.ElideRight
                                        font.pixelSize: Theme.fontNormal
                                    }
                                    Cell { text: line.modelData.end }
                                    Cell { text: line.modelData.start }
                                    Cell { text: line.modelData.consumption }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
