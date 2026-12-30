pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

FormPage {
    id: form

    // Änderungen der Personenzahl. Die Felder schreiben direkt hinein; neu zugewiesen wird
    // nur, wenn sich die Zahl der Zeilen ändert.
    property var changes: []

    // Monatliche Zahlungen: ab dem Einzug und spätere Änderungen, ebenso.
    property var payment: ({})
    property var paymentChanges: []

    // Die vier Beträge eines Monats in zwei gleich breiten Spalten.
    component PaymentFields: GridLayout {
        id: fields

        property var values: ({})
        property string prefix

        signal changed(string key, string text)

        Layout.fillWidth: true
        columns: 2
        columnSpacing: Theme.spacing
        rowSpacing: 20
        uniformCellWidths: true

        Repeater {
            model: [{ key: "rent", label: "Kaltmiete", hint: "" },
                    { key: "garage", label: "Garage", hint: "falls vorhanden" },
                    { key: "ancillary", label: "Nebenkosten", hint: "zusammen" },
                    { key: "heating", label: "davon Heizkosten", hint: "" }]

            AppTextField {
                required property var modelData

                objectName: fields.prefix + modelData.key
                Layout.fillWidth: true
                label: modelData.label
                hint: modelData.hint
                kind: InputRule.Money
                text: fields.values[modelData.key] ?? ""
                onEdited: fields.changed(modelData.key, text)
                onAccepted: form.save()
            }
        }
    }

    component PaymentChange: ColumnLayout {
        property Item monthInput
    }

    component ChangeRow: RowLayout {
        property Item dateInput
    }

    title: itemId.length > 0 ? "Mieter bearbeiten" : "Mieter eintragen"
    collect: () => ({
        tenant: tenantField.text, start: startField.text, end: endField.text,
        persons: personsField.text, changes: changes,
        payment: payment, paymentChanges: paymentChanges,
        salutation: salutation.value, title: personTitle.enabled ? personTitle.value : "",
        street: streetField.text, town: townField.text
    })

    Component.onCompleted: {
        changes = (initial.changes ?? []).map(change =>
            ({ from: change.from, persons: change.persons }))
        payment = Object.assign({}, initial.payment)
        paymentChanges = (initial.paymentChanges ?? []).map(change => Object.assign({}, change))
        tenantField.input.forceActiveFocus()
    }

    // Auswahlfeld mit Beschriftung, eine von zwei gleich breiten Spalten.
    component Choice: ColumnLayout {
        id: choice

        property string label
        property string initialValue
        property alias box: box
        readonly property string value: box.currentValue ?? ""

        Layout.fillWidth: true
        spacing: 8
        opacity: enabled ? 1 : 0.4

        Text {
            text: choice.label
            color: Theme.text
            font.pixelSize: Theme.fontNormal
        }

        AppComboBox {
            id: box
            Layout.fillWidth: true
            Accessible.name: choice.label
            Component.onCompleted:
                currentIndex = Math.max(0, indexOfValue(choice.initialValue))
            onActivated: form.edited()
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spacing
        uniformCellSizes: true

        Choice {
            id: salutation
            label: "Anrede"
            initialValue: form.initial.salutation ?? ""
            box.objectName: "salutationBox"
            box.model: [
                { value: "", text: "Keine" },
                { value: "Frau", text: "Frau" },
                { value: "Herr", text: "Herr" },
                { value: "Familie", text: "Familie" },
                { value: "Damen und Herren", text: "Damen und Herren (Firma)" }
            ]
        }

        Choice {
            id: personTitle
            label: "Titel"
            initialValue: form.initial.title ?? ""
            enabled: salutation.value !== "Damen und Herren" // eine Firma hat keinen
            box.objectName: "titleBox"
            box.model: [
                { value: "", text: "Keiner" },
                { value: "Dr.", text: "Dr." },
                { value: "Prof.", text: "Prof." },
                { value: "Prof. Dr.", text: "Prof. Dr." }
            ]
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
        kind: InputRule.Date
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
        kind: InputRule.Date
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
        kind: InputRule.Count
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
                    kind: InputRule.Date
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
                    kind: InputRule.Count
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
        title: "Monatliche Zahlungen"
        hint: "Die vereinbarten Beträge in € ab dem Einzug. Was von den Nebenkosten nicht "
              + "Heizkosten sind, zählt als Betriebskosten. Ändert sich später etwas, z. B. durch "
              + "eine Mieterhöhung, tragen Sie es hier über das Plus ein."
        actionText: "Geänderte Beträge eintragen"
        onActionRequested: {
            // Meist ändert sich nur ein Betrag, deshalb stehen die bisherigen schon da.
            const last = form.paymentChanges[form.paymentChanges.length - 1] ?? form.payment
            form.paymentChanges = form.paymentChanges.concat([
                Object.assign({}, last, { from: "" })])
            form.edited()
            const row = paymentRows.itemAt(paymentRows.count - 1) as PaymentChange
            row?.monthInput.forceActiveFocus()
        }
    }

    PaymentFields {
        prefix: "payment_"
        values: form.payment
        onChanged: (key, text) => {
            form.payment[key] = text
            form.edited()
        }
    }

    Repeater {
        id: paymentRows

        model: form.paymentChanges

        PaymentChange {
            id: paymentChange

            required property int index
            required property var modelData

            Layout.fillWidth: true
            Layout.topMargin: 24
            spacing: Theme.fieldSpacing
            monthInput: monthField.input

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spacing
                uniformCellSizes: true

                AppTextField {
                    id: monthField
                    objectName: "paymentFrom" + paymentChange.index
                    Layout.fillWidth: true
                    label: "Geändert ab Monat"
                    hint: "z. B. 11.2026"
                    kind: InputRule.Month
                    text: paymentChange.modelData.from
                    onEdited: {
                        form.paymentChanges[paymentChange.index].from = text
                        form.edited()
                    }
                    onAccepted: form.save()
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    IconButton {
                        objectName: "paymentRemove" + paymentChange.index
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        symbol: "remove"
                        text: "Änderung entfernen"
                        onClicked: {
                            const remaining = form.paymentChanges.slice()
                            remaining.splice(paymentChange.index, 1)
                            form.paymentChanges = remaining
                            form.edited()
                        }
                    }
                }
            }

            PaymentFields {
                prefix: "payment" + paymentChange.index + "_"
                values: paymentChange.modelData
                onChanged: (key, text) => {
                    form.paymentChanges[paymentChange.index][key] = text
                    form.edited()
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
