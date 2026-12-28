import QtQuick
import QtQuick.Layouts

FormPage {
    id: form

    title: itemId.length > 0 ? "Wohnung bearbeiten" : "Wohnung anlegen"
    collect: () => ({ name: nameField.text, area: areaField.text })

    AppTextField {
        id: nameField
        Layout.fillWidth: true
        label: "Bezeichnung"
        hint: "z. B. 1. OG links"
        text: form.initial.name ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
        Component.onCompleted: input.forceActiveFocus()
    }

    AppTextField {
        id: areaField
        Layout.fillWidth: true
        label: "Wohnfläche in m²"
        kind: InputRule.Area
        hint: "z. B. 72,50"
        text: form.initial.area ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
    }
}
