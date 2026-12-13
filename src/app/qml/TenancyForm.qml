import QtQuick
import QtQuick.Layouts

FormPage {
    id: form

    title: itemId.length > 0 ? "Mieter bearbeiten" : "Mieter eintragen"
    removable: itemId.length > 0
    collect: () => ({ tenant: tenantField.text, start: startField.text, end: endField.text })

    AppTextField {
        id: tenantField
        Layout.fillWidth: true
        label: "Name des Mieters"
        text: form.initial.tenant ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
        Component.onCompleted: input.forceActiveFocus()
    }

    AppTextField {
        id: startField
        Layout.fillWidth: true
        label: "Einzug"
        hint: "z. B. 01.04.2024"
        text: form.initial.start ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
    }

    AppTextField {
        id: endField
        Layout.fillWidth: true
        label: "Auszug"
        hint: "leer lassen, solange der Mieter hier wohnt"
        text: form.initial.end ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
    }
}
