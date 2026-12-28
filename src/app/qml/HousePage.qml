pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// Ein Haus: oben der Kopf, darunter vier Ansichten, von denen immer eine zu sehen ist. Jede
// füllt den Platz so, wie es auf den anderen Ebenen die Liste tut.
Item {
    id: root

    property alias title: header.title
    property alias subtitle: header.subtitle
    property string view // siehe Main.atView, leer = Wohnungen
    property Component content

    signal viewRequested(string view)
    signal upRequested()
    signal editRequested()
    signal removeRequested()

    ColumnLayout {
        width: Math.min(root.width, Theme.contentWidth)
        height: root.height
        spacing: 24

        PageHeader {
            id: header
            Layout.fillWidth: true
            symbol: "house"
            parentTitle: "Alle Häuser"
            onUpRequested: root.upRequested()
            onEditRequested: root.editRequested()
            onRemoveRequested: root.removeRequested()
        }

        // In schmalen Fenstern zwei Reihen, damit kein Name abgeschnitten wird.
        GridLayout {
            Layout.fillWidth: true
            columns: root.width < 760 ? 2 : 4
            columnSpacing: 12
            rowSpacing: 12
            uniformCellWidths: true

            Repeater {
                model: [{ view: "", text: "Wohnungen" },
                        { view: "income", text: "Einnahmen" },
                        { view: "water", text: "Wasserstände" },
                        { view: "statements", text: "Abrechnungen" }]

                ChoiceButton {
                    required property int index
                    required property var modelData

                    objectName: "view" + index
                    Layout.fillWidth: true
                    text: modelData.text
                    primary: modelData.view === root.view
                    onClicked: root.viewRequested(modelData.view)
                }
            }
        }

        Loader {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 48
            sourceComponent: root.content
        }
    }
}
