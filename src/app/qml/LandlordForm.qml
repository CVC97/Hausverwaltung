import QtQuick
import QtQuick.Layouts

// Absender aller Abrechnungen.
FormPage {
    id: form

    title: "Angaben zum Vermieter"
    collect: () => ({
        name: nameField.text, street: streetField.text, postalCode: postalCodeField.text,
        city: cityField.text, phone: phoneField.text, fax: faxField.text, email: emailField.text,
        bank: bankField.text, iban: ibanField.text, bic: bicField.text
    })

    Text {
        Layout.fillWidth: true
        text: "Diese Angaben stehen auf jeder Abrechnung, für alle Häuser gleich."
        color: Theme.textMuted
        font.pixelSize: Theme.fontNormal
        wrapMode: Text.WordWrap
    }

    AppTextField {
        id: nameField
        objectName: "nameField"
        Layout.fillWidth: true
        label: "Name"
        text: form.initial.name ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
        Component.onCompleted: input.forceActiveFocus()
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

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spacing

        AppTextField {
            id: postalCodeField
            objectName: "postalCodeField"
            Layout.preferredWidth: 160
            label: "Postleitzahl"
            text: form.initial.postalCode ?? ""
            onEdited: form.edited()
            onAccepted: form.save()
        }

        AppTextField {
            id: cityField
            objectName: "cityField"
            Layout.fillWidth: true
            label: "Ort"
            text: form.initial.city ?? ""
            onEdited: form.edited()
            onAccepted: form.save()
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spacing
        uniformCellSizes: true

        AppTextField {
            id: phoneField
            Layout.fillWidth: true
            label: "Telefon"
            text: form.initial.phone ?? ""
            onEdited: form.edited()
            onAccepted: form.save()
        }

        AppTextField {
            id: faxField
            Layout.fillWidth: true
            label: "Fax"
            text: form.initial.fax ?? ""
            onEdited: form.edited()
            onAccepted: form.save()
        }
    }

    AppTextField {
        id: emailField
        Layout.fillWidth: true
        label: "E-Mail"
        text: form.initial.email ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
    }

    FormSection {
        title: "Konto für Nachzahlungen"
    }

    AppTextField {
        id: bankField
        Layout.fillWidth: true
        label: "Bank"
        text: form.initial.bank ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
    }

    AppTextField {
        id: ibanField
        objectName: "ibanField"
        Layout.fillWidth: true
        label: "IBAN"
        text: form.initial.iban ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
    }

    AppTextField {
        id: bicField
        Layout.fillWidth: true
        label: "BIC"
        text: form.initial.bic ?? ""
        onEdited: form.edited()
        onAccepted: form.save()
    }
}
