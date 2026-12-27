pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

FormPage {
    id: form

    // Änderungen der Personenzahl. Die Felder schreiben direkt hinein; neu zugewiesen wird
    // nur, wenn sich die Zahl der Zeilen ändert.
    property var changes: []

    component ChangeRow: RowLayout {
        property Item dateInput
    }

    title: itemId.length > 0 ? "Mieter bearbeiten" : "Mieter eintragen"
    collect: () => ({
        tenant: tenantField.text, start: startField.text, end: endField.text,
        persons: personsField.text, changes: changes,
        salutation: salutationBox.currentValue, street: streetField.text, town: townField.text
    })

    Component.onCompleted: {
        changes = (initial.changes ?? []).map(change =>
            ({ from: change.from, persons: change.persons }))
        tenantField.input.forceActiveFocus()
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 8

        Text {
            text: "Anrede"
            color: Theme.text
            font.pixelSize: Theme.fontNormal
        }

        AppComboBox {
            id: salutationBox
            objectName: "salutationBox"
            Layout.preferredWidth: 230
            Accessible.name: "Anrede"
            model: [
                { value: "", text: "Keine" },
                { value: "Frau", text: "Frau" },
                { value: "Herr", text: "Herr" },
                { value: "Familie", text: "Familie" }
            ]
            Component.onCompleted:
                currentIndex = Math.max(0, indexOfValue(form.initial.salutation ?? ""))
            onActivated: form.edited()
        }
    }

    AppTextField {
        id: tenantField
        objectName: "tenantField"
        Layout.fillWidth: true
        label: "Name des Mieters"
        text: form.initial.tenant ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
    }

    AppTextField {
        id: startField
        objectName: "startField"
        Layout.fillWidth: true
        label: "Einzug"
        hint: "z. B. 01.04.2024"
        text: form.initial.start ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
    }

    AppTextField {
        id: endField
        objectName: "endField"
        Layout.fillWidth: true
        label: "Auszug"
        hint: "leer lassen, solange der Mieter hier wohnt"
        text: form.initial.end ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
    }

    AppTextField {
        id: personsField
        objectName: "personsField"
        Layout.fillWidth: true
        label: "Personen beim Einzug"
        hint: "z. B. 2"
        text: form.initial.persons ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
    }

    FormSection {
        title: "Geänderte Personenzahl"
        hint: form.changes.length > 0 ? ""
              : "Zieht später jemand dazu oder aus, tragen Sie hier über das Plus ein, "
                + "ab wann wie viele Personen in der Wohnung leben."
        actionText: "Neue Personenzahl eintragen"
        onActionRequested: {
            form.changes = form.changes.concat([{ from: "", persons: "" }])
            form.edited()
            const row = changeRows.itemAt(changeRows.count - 1) as ChangeRow
            row?.dateInput.forceActiveFocus()
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        visible: form.changes.length > 0
        spacing: 12

        Repeater {
            id: changeRows

            model: form.changes

            ChangeRow {
                id: changeRow

                required property int index
                required property var modelData

                Layout.fillWidth: true
                spacing: 12
                dateInput: fromField.input

                AppTextField {
                    id: fromField
                    objectName: "changeFrom" + changeRow.index
                    Layout.fillWidth: true
                    label: changeRow.index === 0 ? "Ab" : ""
                    description: "Ab"
                    hint: "z. B. 01.06.2025"
                    text: changeRow.modelData.from
                    onEdited: {
                        form.changes[changeRow.index].from = text
                        form.edited()
                    }
                    onAccepted: form.save()
                }

                AppTextField {
                    objectName: "changePersons" + changeRow.index
                    Layout.preferredWidth: 200
                    label: changeRow.index === 0 ? "Personen insgesamt" : ""
                    description: "Personen insgesamt"
                    text: changeRow.modelData.persons
                    onEdited: {
                        form.changes[changeRow.index].persons = text
                        form.edited()
                    }
                    onAccepted: form.save()
                }

                IconButton {
                    objectName: "changeRemove" + changeRow.index
                    Layout.alignment: Qt.AlignBottom
                    symbol: "remove"
                    text: "Änderung entfernen"
                    onClicked: {
                        const remaining = form.changes.slice()
                        remaining.splice(changeRow.index, 1)
                        form.changes = remaining
                        form.edited()
                    }
                }
            }
        }
    }

    FormSection {
        title: "Postanschrift"
        hint: "Nur ausfüllen, wenn die Post nicht an die Anschrift des Hauses gehen soll, "
              + "z. B. nach dem Auszug."
    }

    AppTextField {
        id: streetField
        objectName: "streetField"
        Layout.fillWidth: true
        label: "Straße und Hausnummer"
        text: form.initial.street ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
    }

    AppTextField {
        id: townField
        objectName: "townField"
        Layout.fillWidth: true
        label: "Postleitzahl und Ort"
        text: form.initial.town ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
    }
}
