import QtQuick
import QtQuick.Layouts

// Rahmen für alle Formulare: Überschrift und Felder, darunter abgetrennt Fehlermeldung und
// Knöpfe. Die Felder werden als Kinder angegeben, collect() liefert ihre Werte.
Item {
    id: root

    required property var model
    property string itemId
    property string title
    property bool dirty: false // es gibt Eingaben, die noch nicht gespeichert sind
    property var collect: () => ({})
    property alias maximumWidth: scroll.maximumWidth

    default property alias fields: fieldColumn.data

    // Gespeicherte Werte beim Bearbeiten, sonst leer.
    readonly property var initial: itemId.length > 0 ? model.values(itemId) : ({})

    signal saved(string savedId)
    signal cancelled()

    function edited() {
        dirty = true
        model.clearError()
    }

    function save() {
        const values = collect.call()
        values.id = itemId
        const id = model.save(values)
        if (id.length > 0)
            saved(id)
    }

    // Von den Abschnitten bleibt immer die Überschrift dessen stehen, in dem man gerade ist.
    readonly property bool pinsSections:
        height - footer.height >= Theme.minimumScroll + 100 // 100: die Überschrift selbst
    property var sections: []

    function addSection(section: Item) {
        sections = sections.concat([section])
        updateSections()
    }

    function removeSection(section: Item) {
        sections = sections.filter(entry => entry !== section)
    }

    function updateSections() {
        Qt.callLater(pinSections)
    }

    function pinSections() {
        scroll.settle()
        const all = sections.filter(section => section.visible)
            .map(section => ({ section: section, top: section.mapToItem(scroll.contentItem, 0, 0).y }))
            .sort((a, b) => a.top - b.top)
        all.forEach((entry, i) => {
            const height = entry.section.pinnedHeight
            const end = i + 1 < all.length ? all[i + 1].top : scroll.contentHeight
            const current = pinsSections && scroll.contentY > entry.top
            entry.section.pinOffset = !current ? 0
                : Math.max(0, Math.min(scroll.contentY, end - height) - entry.top)
            // Wer schon weggeschoben ist, ist nicht mehr zu sehen.
            entry.section.pinned = current && scroll.contentY <= end - height
        })
        scroll.topInset = pinsSections
            ? Math.max(0, ...all.map(entry => entry.section.pinnedHeight)) : 0
    }

    onPinsSectionsChanged: updateSections()
    Component.onCompleted: model.clearError()

    ScrollPage {
        id: scroll

        // Bei kurzen Formularen folgen die Knöpfe direkt auf die Felder, bei langen bleiben
        // sie unten stehen und nur die Felder scrollen.
        width: root.width
        height: Math.min(Math.ceil(contentHeight), root.height - footer.height)
        maximumWidth: Theme.formWidth
        bottomPadding: 36
        spacing: 24
        onContentYChanged: root.pinSections() // sofort, damit nichts nachzieht
        onContentHeightChanged: root.updateSections()

        Text {
            Layout.fillWidth: true
            text: root.title
            color: Theme.text
            elide: Text.ElideRight
            font.pixelSize: Theme.fontTitle
            font.weight: Font.DemiBold
        }

        ColumnLayout {
            id: fieldColumn
            Layout.fillWidth: true
            spacing: Theme.fieldSpacing
        }
    }

    ColumnLayout {
        id: footer

        anchors.top: scroll.bottom
        width: scroll.columnWidth
        spacing: 24

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.line(1)
            color: Theme.border
        }

        ErrorNote {
            Layout.fillWidth: true
            message: root.model.errorMessage
        }

        // Gleich breit und zusammen so breit wie die Felder darüber.
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing
            uniformCellSizes: true

            AppButton {
                objectName: "cancelButton"
                Layout.fillWidth: true
                text: "Abbrechen"
                onClicked: root.cancelled()
            }

            AppButton {
                objectName: "saveButton"
                Layout.fillWidth: true
                text: "Speichern"
                primary: true
                onClicked: root.save()
            }
        }
    }
}
