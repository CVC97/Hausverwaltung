import QtQuick
import QtQuick.Layouts

// Beginn eines Abschnitts in einem Formular. Der Abstand nach oben ist deutlich größer als
// der zwischen den Feldern, damit man sieht, was zusammengehört.
// Die Überschrift bleibt beim Scrollen oben stehen, bis der nächste Abschnitt sie wegschiebt,
// siehe FormPage.pinSections.
ColumnLayout {
    id: root

    property alias title: header.title
    property alias number: header.number
    property alias symbol: header.symbol
    property alias actionText: header.actionText
    property string hint // Erklärung unter der Überschrift, scrollt mit
    property alias pinnedItems: pinnedColumn.data // bleibt mit der Überschrift stehen

    // Beides setzt FormPage: wie weit die Überschrift verschoben ist und ob sie ganz oben steht.
    property real pinOffset: 0
    property bool pinned: false
    readonly property real pinnedHeight: pinnedPart.implicitHeight + spacing

    signal actionRequested()

    function page(): Item {
        let item = parent
        while (item && !(item instanceof FormPage))
            item = item.parent
        return item
    }

    Layout.fillWidth: true
    Layout.topMargin: 36
    spacing: 16
    z: 1 // über den Feldern, die darunter durchlaufen

    onVisibleChanged: (page() as FormPage)?.updateSections()
    onPinnedHeightChanged: (page() as FormPage)?.updateSections()
    Component.onCompleted: (page() as FormPage)?.addSection(root)
    Component.onDestruction: (page() as FormPage)?.removeSection(root)

    Item {
        id: pinnedPart

        // Was hier steht, ist schon zu sehen: ScrollPage muss nicht dorthin scrollen.
        readonly property bool pinned: root.pinned

        Layout.fillWidth: true
        implicitHeight: pinnedColumn.implicitHeight
        z: 1
        transform: Translate { y: root.pinOffset }

        // Verdeckt, was darunter durchläuft, auch für die Maus.
        Rectangle {
            width: parent.width
            height: root.pinnedHeight
            visible: root.pinOffset > 0
            color: Theme.background

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
            }

            // Steht unter der roten Linie noch etwas, braucht es eine eigene Grenze zu den Feldern.
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: Theme.line(1)
                visible: pinnedColumn.implicitHeight > header.height
                color: Theme.border
            }
        }

        ColumnLayout {
            id: pinnedColumn

            width: parent.width
            spacing: root.spacing

            SectionHeader {
                id: header
                Layout.fillWidth: true
                Layout.preferredHeight: 48 // mit und ohne Knopf gleich, damit die Abstände stimmen
                onActionRequested: root.actionRequested()
            }
        }
    }

    Text {
        Layout.fillWidth: true
        visible: root.hint.length > 0
        text: root.hint
        color: Theme.textMuted
        font.pixelSize: Theme.fontNormal
        wrapMode: Text.WordWrap
    }
}
