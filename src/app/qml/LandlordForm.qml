import QtQuick
import QtQuick.Layouts

// Absender aller Abrechnungen.
FormPage {
    id: form

    property bool classic: initial.classic ?? false
    property bool qrCode: initial.qrCode ?? true
    property bool explanation: initial.explanation ?? false

    readonly property var yesNo: [{ value: true, text: "Ja" }, { value: false, text: "Nein" }]

    title: "Vermieter und Brief"
    collect: () => ({
        name: nameField.text, street: streetField.text, postalCode: postalCodeField.text,
        city: cityField.text, phone: phoneField.text, fax: faxField.text, email: emailField.text,
        bank: bankField.text, iban: ibanField.text, bic: bicField.text,
        classic: classic, qrCode: qrCode, explanation: explanation, paymentDays: daysField.text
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

    FormSection {
        title: "Gestaltung des Briefs"
        hint: "„Übersichtlich“ zeigt das Ergebnis zuerst und trennt Heizkosten und "
              + "Betriebskosten. „Klassisch“ ist eine große Tabelle wie bisher."
    }

    ChoiceRow {
        objectName: "layoutChoice"
        label: "Aufbau"
        options: [{ value: false, text: "Übersichtlich" }, { value: true, text: "Klassisch" }]
        value: form.classic
        onChosen: value => {
            form.classic = value
            form.edited()
        }
    }

    ChoiceRow {
        objectName: "qrChoice"
        label: "QR-Code zum Überweisen mit der Banking-App"
        options: form.yesNo
        value: form.qrCode
        onChosen: value => {
            form.qrCode = value
            form.edited()
        }
    }

    ChoiceRow {
        objectName: "explanationChoice"
        label: "Zusätzliche Seite, die die Verteilung erklärt"
        options: form.yesNo
        value: form.explanation
        onChosen: value => {
            form.explanation = value
            form.edited()
        }
    }

    AppTextField {
        id: daysField
        objectName: "daysField"
        Layout.fillWidth: true
        label: "Zahlungsziel in Tagen"
        kind: InputRule.Count
        hint: "ab dem Datum des Briefs"
        text: form.initial.paymentDays ?? "14"
        onEdited: form.edited()
        onAccepted: form.save()
    }

    AppButton {
        objectName: "previewButton"
        Layout.fillWidth: true
        text: "Muster ansehen"
        onClicked: {
            const file = form.model.preview(form.collect.call())
            if (file.toString().length > 0)
                Qt.openUrlExternally(file)
        }
    }
}
