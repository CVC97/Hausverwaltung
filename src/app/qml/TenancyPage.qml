pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// Ein Mieter und seine Abrechnung für ein Jahr.
Item {
    id: root

    property alias title: header.title
    property alias subtitle: header.subtitle
    property alias parentTitle: header.parentTitle
    property var years: []       // Liste von { id, text }
    property string statementId  // das angezeigte Jahr, leer ohne Abrechnung
    property var billing: ({})   // siehe BillingModel::ofTenancy
    property string savedPath    // gerade gespeichertes PDF
    property string errorMessage // warum das Speichern nicht ging

    readonly property string year:
        years.find(entry => entry.id === statementId)?.text ?? ""

    signal upRequested()
    signal editRequested()
    signal removeRequested()
    signal yearOpened(string statementId)
    signal yearMenuRequested(string statementId, Item source, point position)
    signal statementEditRequested()
    signal pdfRequested()

    ColumnLayout {
        width: Math.min(root.width, Theme.contentWidth)
        height: root.height
        spacing: 24

        PageHeader {
            id: header
            Layout.fillWidth: true
            symbol: "person"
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
                    title: "Abrechnung"
                    symbol: "edit"
                    actionText: root.year.length > 0
                                ? "Kosten und Angaben für " + root.year + " bearbeiten" : ""
                    onActionRequested: root.statementEditRequested()
                    pdfText: root.billing.complete === true ? "PDF für den Mieter erstellen" : ""
                    onPdfRequested: root.pdfRequested()
                },
                YearBar {
                    Layout.fillWidth: true
                    years: root.years
                    currentId: root.statementId
                    onOpened: id => root.yearOpened(id)
                    onMenuRequested: (id, source, position) =>
                        root.yearMenuRequested(id, source, position)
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

            Text {
                Layout.fillWidth: true
                visible: root.years.length === 0
                text: "Für die Zeit dieses Mieters gibt es noch keine Abrechnung. "
                      + "Angelegt wird sie einmal im Jahr für das ganze Haus, "
                      + "auf der Seite des Hauses."
                color: Theme.textMuted
                font.pixelSize: Theme.fontNormal
                wrapMode: Text.WordWrap
            }

            ErrorNote {
                Layout.fillWidth: true
                message: root.billing.complete === false
                         ? "Diese Abrechnung ist noch unvollständig. Was fehlt, steht beim "
                           + "jeweiligen Posten. Personenzahlen tragen Sie beim Mieter ein, "
                           + "alles andere über den Stift neben „Abrechnung“. "
                           + "Danach erscheint dort auch der Drucker, mit dem Sie das PDF erstellen." : ""
            }

            Text {
                Layout.fillWidth: true
                visible: root.statementId.length > 0
                text: "Zeitraum: " + (root.billing.period ?? "")
                color: Theme.textMuted
                font.pixelSize: Theme.fontNormal
                wrapMode: Text.WordWrap
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0

                Repeater {
                    model: root.billing.lines ?? []

                    BillingRow {
                        required property var modelData

                        Layout.fillWidth: true
                        title: modelData.name
                        subtitle: modelData.basis
                        amount: modelData.amount
                        total: modelData.total
                    }
                }

                BillingRow {
                    objectName: "sumRow"
                    Layout.fillWidth: true
                    visible: root.statementId.length > 0
                    strong: true
                    title: "Anteil an den Kosten"
                    amount: root.billing.sum ?? ""
                }

                BillingRow {
                    Layout.fillWidth: true
                    visible: root.statementId.length > 0
                    title: "Vorauszahlung Betriebskosten"
                    subtitle: root.billing.operatingNote ?? ""
                    amount: root.billing.operatingPrepaid ?? ""
                }

                BillingRow {
                    Layout.fillWidth: true
                    visible: root.statementId.length > 0
                    title: "Vorauszahlung Heizkosten"
                    subtitle: root.billing.heatingNote ?? ""
                    amount: root.billing.heatingPrepaid ?? ""
                }

                BillingRow {
                    objectName: "balanceRow"
                    Layout.fillWidth: true
                    visible: root.billing.complete === true
                    strong: true
                    title: root.billing.balanceTitle ?? ""
                    amount: root.billing.balance ?? ""
                }
            }
        }
    }
}
