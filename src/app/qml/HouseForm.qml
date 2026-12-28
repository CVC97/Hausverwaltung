import QtQuick
import QtQuick.Layouts

FormPage {
    id: form

    title: itemId.length > 0 ? "Haus bearbeiten" : "Haus anlegen"
    collect: () => ({
        name: nameField.text,
        street: streetField.text,
        postalCode: postalCodeField.text,
        city: cityField.text,
        number: numberField.text
    })

    AppTextField {
        id: nameField
        Layout.fillWidth: true
        label: "Name des Hauses"
        text: form.initial.name ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
        Component.onCompleted: input.forceActiveFocus()
    }

    AppTextField {
        id: streetField
        Layout.fillWidth: true
        label: "Straße und Hausnummer"
        text: form.initial.street ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spacing

        AppTextField {
            id: postalCodeField
            Layout.preferredWidth: 160
            label: "Postleitzahl"
            text: form.initial.postalCode ?? ""
            onEdited: form.edited()
            onAccepted: form.save()
        }

        AppTextField {
            id: cityField
            Layout.fillWidth: true
            label: "Ort"
            text: form.initial.city ?? ""
            onEdited: form.edited()
            onAccepted: form.save()
        }
    }

    AppTextField {
        id: numberField
        objectName: "numberField"
        Layout.fillWidth: true
        label: "Nummer"
        kind: InputRule.Number
        hint: "bestimmt die Reihenfolge, ist nicht die Hausnummer"
        text: form.itemId.length > 0 ? form.initial.number ?? "" : form.model.nextNumber()
        onEdited: form.edited()
        onAccepted: form.save()
    }
}
