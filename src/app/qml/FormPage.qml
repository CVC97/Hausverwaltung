import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// Rahmen für alle Formulare: Überschrift, Felder, Fehlermeldung und Knöpfe.
// Die Felder werden als Kinder angegeben, collect() liefert ihre Werte.
Flickable {
    id: root

    required property var model
    property string itemId
    property string title
    property bool removable: false
    property bool dirty: false // es gibt Eingaben, die noch nicht gespeichert sind
    property var collect: () => ({})

    default property alias fields: fieldColumn.data

    // Gespeicherte Werte beim Bearbeiten, sonst leer.
    readonly property var initial: itemId.length > 0 ? model.values(itemId) : ({})

    signal saved(string savedId)
    signal cancelled()
    signal removeRequested()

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

    contentWidth: width
    contentHeight: column.implicitHeight
    boundsBehavior: Flickable.StopAtBounds
    clip: true

    Component.onCompleted: model.clearError()

    T.ScrollBar.vertical: AppScrollBar {}

    ColumnLayout {
        id: column

        width: Math.min(root.width, Theme.formWidth)
        spacing: 24

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing

            Text {
                Layout.fillWidth: true
                text: root.title
                color: Theme.text
                elide: Text.ElideRight
                font.pixelSize: Theme.fontTitle
                font.weight: Font.DemiBold
            }

            IconButton {
                objectName: "removeButton"
                visible: root.removable
                symbol: "remove"
                text: "Löschen"
                onClicked: root.removeRequested()
            }
        }

        ColumnLayout {
            id: fieldColumn
            Layout.fillWidth: true
            spacing: 24
        }

        ErrorNote {
            Layout.fillWidth: true
            message: root.model.errorMessage
        }

        // Gleich breit und zusammen so breit wie die Felder darüber.
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 8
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
