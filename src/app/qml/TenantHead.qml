import QtQuick
import QtQuick.Layouts

// Kopf eines Mieters in den Formularen: links grau die Nummer der Wohnung, auf halber Höhe der
// beiden Zeilen, daneben der Name und darunter die Wohnung. Die graue Linie davor trennt, was für
// sich steht: in der Abrechnung jeden Mieter, bei den Wasserständen jede Wohnung, weil sich
// ihre Mieter die Zähler teilen.
ColumnLayout {
    id: root

    property bool separated: true // mit Linie davor
    property alias number: numberText.text
    property alias name: nameText.text
    property alias place: placeText.text
    property real numberWidth: 0 // gemeinsame Breite aller Nummern im Formular
    readonly property alias numberImplicitWidth: numberText.implicitWidth
    default property alias actions: row.data // Knöpfe am rechten Rand

    Layout.fillWidth: true
    Layout.topMargin: separated ? 12 : 24 // deutlich mehr als zwischen den Feldern
    spacing: 36

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.line(1)
        visible: root.separated
        color: Theme.border
    }

    RowLayout {
        id: row

        Layout.fillWidth: true
        spacing: 20

        Text {
            id: numberText
            Layout.preferredWidth: root.numberWidth
            color: Theme.textMuted
            font.pixelSize: Theme.fontNormal
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            Text {
                id: nameText
                Layout.fillWidth: true
                textFormat: Text.PlainText
                color: Theme.text
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontNormal
                font.weight: Font.DemiBold
            }

            Text {
                id: placeText
                Layout.fillWidth: true
                textFormat: Text.PlainText
                color: Theme.textMuted
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontNormal
            }
        }
    }
}
