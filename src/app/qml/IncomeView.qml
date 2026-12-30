pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// Einnahmen eines Hauses in einem Monat: je Mieter eine Zeile, darunter die Summen des Monats
// und des Jahres. Hier wird nichts eingegeben, alles steht beim Mieter. Monat und Spaltentitel
// bleiben beim Scrollen stehen.
HeadPage {
    id: root

    property var income: ({}) // siehe IncomeModel::of
    property string savedPath    // gerade gespeichertes PDF
    property string errorMessage // warum das Speichern nicht ging

    signal monthRequested(string month)
    signal opened(var line)
    signal menuRequested(var line, Item source, point position)
    signal pdfRequested()

    // Auf schmalen Fenstern stehen die Zahlen unter dem Namen statt daneben.
    readonly property bool narrow: width < 660

    // Erst auf breiten Fenstern haben Fläche und Preis je m² eigene Spalten.
    readonly property bool wide: width >= 960

    property real numberWidth: 0 // Breite der längsten Wohnungsnummer
    // Rückt Überschriften und Summen so weit ein wie die Beträge unter dem Namen.
    readonly property real amountIndent: narrow ? numberWidth + 20 : 0

    component Amount: Text {
        Layout.fillWidth: root.narrow
        horizontalAlignment: Text.AlignRight
        color: Theme.text
        font.pixelSize: Theme.fontNormal
    }

    // Die Spalten mit Zahlen, in jeder Zeile gleich breit. Fläche und Preis sind grau, weil sie
    // nicht zur Summe rechts gehören.
    component Amounts: RowLayout {
        id: amounts

        property var values: ({})
        property bool strong: false
        property color color: Theme.text

        Layout.fillWidth: root.narrow
        spacing: 12

        Amount {
            Layout.preferredWidth: 105
            visible: root.wide
            text: amounts.values.area ?? ""
            color: Theme.textMuted
        }
        Amount {
            Layout.preferredWidth: 80
            visible: root.wide
            text: amounts.values.price ?? ""
            color: Theme.textMuted
        }
        Amount {
            Layout.preferredWidth: 95
            text: amounts.values.rent ?? ""
            color: amounts.color
            font.weight: amounts.strong ? Font.DemiBold : Font.Normal
        }
        Amount {
            Layout.preferredWidth: 85
            text: amounts.values.garage ?? ""
            color: amounts.color
            font.weight: amounts.strong ? Font.DemiBold : Font.Normal
        }
        Amount {
            Layout.preferredWidth: 115
            text: amounts.values.ancillary ?? ""
            color: amounts.color
            font.weight: amounts.strong ? Font.DemiBold : Font.Normal
        }
        Amount {
            Layout.preferredWidth: 105
            text: amounts.values.total ?? ""
            color: amounts.color
            font.weight: Font.DemiBold
        }
    }

    // Eine Summenzeile mit Linie darüber.
    component SumRow: ColumnLayout {
        id: sumRow

        property string title
        property var values: ({})

        Layout.fillWidth: true
        spacing: 12

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.line(2)
            color: Theme.text
        }

        GridLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 20
            Layout.rightMargin: 20
            columns: root.narrow ? 1 : 2
            columnSpacing: 16

            Text {
                Layout.fillWidth: true
                text: sumRow.title
                color: Theme.text
                elide: Text.ElideRight
                font.pixelSize: Theme.fontNormal
                font.weight: Font.DemiBold
            }

            Amounts {
                objectName: sumRow.objectName + "Values"
                Layout.leftMargin: root.amountIndent
                values: sumRow.values
                strong: true
            }
        }
    }

    head: [
        SectionHeader {
            Layout.fillWidth: true
            Layout.preferredHeight: 48 // so hoch wie in den Ansichten mit Plus
            title: "Einnahmen"
            pdfText: (root.income.lines ?? []).length > 0 ? "PDF zum Drucken erstellen" : ""
            onPdfRequested: root.pdfRequested()
        },
        // Der Monatsname hat einen festen Platz, damit die Pfeile beim Blättern nicht wandern.
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            IconButton {
                objectName: "previousMonth"
                symbol: "back"
                text: "Vorheriger Monat"
                onClicked: root.monthRequested(root.income.previous)
            }

            Text {
                objectName: "monthName"
                Layout.preferredWidth: 200
                horizontalAlignment: Text.AlignHCenter
                text: root.income.monthName ?? ""
                color: Theme.text
                font.pixelSize: Theme.fontLarge
                font.weight: Font.DemiBold
            }

            IconButton {
                objectName: "nextMonth"
                symbol: "forward"
                text: "Nächster Monat"
                onClicked: root.monthRequested(root.income.next)
            }

            Text {
                Layout.fillWidth: true
                Layout.leftMargin: 8
                text: root.income.summary ?? ""
                color: Theme.textMuted
                elide: Text.ElideRight
                font.pixelSize: Theme.fontNormal
            }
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
        message: root.income.problems ?? ""
    }

    Text {
        Layout.fillWidth: true
        visible: (root.income.lines ?? []).length === 0
        text: "In diesem Haus ist noch keine Wohnung angelegt."
        color: Theme.textMuted
        font.pixelSize: Theme.fontNormal
        wrapMode: Text.WordWrap
    }

    ColumnLayout {
        id: table

        Layout.fillWidth: true
        visible: (root.income.lines ?? []).length > 0
        spacing: 8

        // Die Spaltentitel wandern bis an den oberen Rand mit und bleiben dort, damit man auch bei
        // der letzten Wohnung weiß, welche Zahl was ist.
        Item {
            id: titles

            readonly property real above: root.scroller.contentY - table.y - y

            objectName: "columnTitles"
            Layout.fillWidth: true
            implicitHeight: titleRow.implicitHeight
            z: 1
            transform: Translate {
                y: root.fixed && !root.narrow ? Math.max(0, titles.above) : 0
            }

            // Verdeckt die Zeilen, die darunter durchlaufen, auch für die Maus.
            Rectangle {
                width: parent.width
                height: parent.height + table.spacing
                color: Theme.background
            }

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
            }

            GridLayout {
                id: titleRow

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                columns: root.narrow ? 1 : 2
                columnSpacing: 16

                Text {
                    Layout.fillWidth: true
                    text: "Beträge in €"
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontNormal
                }

                Amounts {
                    Layout.leftMargin: root.amountIndent
                    color: Theme.textMuted
                    values: ({ area: "Fläche", price: "je m²", rent: "Miete", garage: "Garage", ancillary: "Nebenkosten",
                               total: "Gesamt" })
                }
            }
        }

        Repeater {
            model: root.income.lines ?? []

            T.AbstractButton {
                id: row

                required property int index
                required property var modelData
                readonly property string details:
                    modelData.area + (modelData.price.length > 0 ? ", " + modelData.price + "/m²" : "")

                objectName: "incomeLine" + index
                Layout.fillWidth: true
                implicitHeight: content.implicitHeight + 28
                hoverEnabled: true
                text: modelData.title
                Accessible.description: modelData.subtitle + " " + details
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                T.ContextMenu.onRequested: position =>
                    root.menuRequested(modelData, row, position)
                onClicked: root.opened(modelData)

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

                // Überall so breit wie die längste Nummer, damit die Namen untereinander stehen.
                Text {
                    id: numberText
                    anchors.left: parent.left
                    anchors.leftMargin: 20
                    anchors.verticalCenter: parent.verticalCenter
                    width: root.numberWidth
                    text: row.modelData.number
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontNormal
                    onImplicitWidthChanged:
                        root.numberWidth = Math.max(root.numberWidth, implicitWidth)
                }

                GridLayout {
                    id: content

                    anchors.left: numberText.right
                    anchors.right: parent.right
                    anchors.leftMargin: 20
                    anchors.rightMargin: 20
                    anchors.verticalCenter: parent.verticalCenter
                    columns: root.narrow ? 1 : 2
                    columnSpacing: 16
                    rowSpacing: 8

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Text {
                            Layout.fillWidth: true
                            text: row.modelData.title
                            textFormat: Text.PlainText
                            color: Theme.text
                            wrapMode: Text.Wrap
                            font.pixelSize: Theme.fontNormal
                            font.weight: Font.DemiBold
                        }

                        Text {
                            Layout.fillWidth: true
                            text: row.modelData.subtitle
                            textFormat: Text.PlainText
                            color: Theme.textMuted
                            wrapMode: Text.Wrap
                            font.pixelSize: Theme.fontNormal
                        }

                        Text {
                            Layout.fillWidth: true
                            visible: !root.wide && text.length > 0
                            text: row.details
                            color: Theme.textMuted
                            wrapMode: Text.Wrap
                            font.pixelSize: Theme.fontNormal
                        }

                        // Zum Beispiel eine kommende Mieterhöhung.
                        Text {
                            Layout.fillWidth: true
                            visible: text.length > 0
                            text: row.modelData.change
                            color: Theme.textMuted
                            wrapMode: Text.Wrap
                            font.pixelSize: Theme.fontNormal
                        }
                    }

                    Amounts {
                        visible: root.wide || row.modelData.tenancyId.length > 0
                        values: row.modelData
                    }
                }

                HandCursor {}
            }
        }

        SumRow {
            objectName: "monthSum"
            Layout.topMargin: 12
            title: "Summe im Monat"
            values: root.income.monthSum ?? ({})
        }

        SumRow {
            objectName: "yearSum"
            Layout.topMargin: 8
            title: "Ganzes Jahr " + (root.income.year ?? "")
            values: root.income.yearSum ?? ({})
        }

        Text {
            objectName: "yearRent"
            Layout.fillWidth: true
            Layout.leftMargin: 20
            Layout.topMargin: 16
            text: "Miete und Garage im ganzen Jahr " + (root.income.year ?? "") + ": "
                  + (root.income.yearRent ?? "")
            color: Theme.text
            wrapMode: Text.WordWrap
            font.pixelSize: Theme.fontLarge
            font.weight: Font.DemiBold
        }
    }
}
