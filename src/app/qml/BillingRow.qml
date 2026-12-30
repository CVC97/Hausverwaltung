import QtQuick
import QtQuick.Layouts

// Ein Posten der Abrechnung: links Name und Verteilung, rechts der Anteil des Mieters.
ColumnLayout {
    id: root

    property string title
    property string subtitle
    property string amount
    property string total
    property bool strong: false // Summenzeile

    spacing: 10

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.line(root.strong ? 2 : 1)
        color: root.strong ? Theme.text : Theme.surfaceHover
    }

    GridLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: 10
        columns: 2
        columnSpacing: 24
        rowSpacing: 2

        Text {
            Layout.fillWidth: true
            text: root.title
            textFormat: Text.PlainText
            color: Theme.text
            wrapMode: Text.Wrap
            font.pixelSize: root.strong ? Theme.fontLarge : Theme.fontNormal
            font.weight: Font.DemiBold
        }

        Text {
            Layout.alignment: Qt.AlignRight | Qt.AlignTop
            text: root.amount
            color: Theme.text
            font.pixelSize: root.strong ? Theme.fontLarge : Theme.fontNormal
            font.weight: Font.DemiBold
        }

        Text {
            Layout.fillWidth: true
            visible: root.subtitle.length > 0
            text: root.subtitle
            textFormat: Text.PlainText
            color: Theme.textMuted
            wrapMode: Text.Wrap
            font.pixelSize: Theme.fontNormal
        }

        Text {
            Layout.alignment: Qt.AlignRight | Qt.AlignTop
            visible: root.subtitle.length > 0
            text: root.total
            color: Theme.textMuted
            font.pixelSize: Theme.fontNormal
        }
    }
}
