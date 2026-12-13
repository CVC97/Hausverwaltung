import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root

    required property var houses

    signal finished()

    function save() {
        if (houses.addHouse(nameField.text, streetField.text, postalCodeField.text, cityField.text))
            finished()
        else
            nameField.input.forceActiveFocus()
    }

    spacing: 24

    Component.onCompleted: {
        houses.clearError()
        nameField.input.forceActiveFocus()
    }

    Text {
        text: "Haus anlegen"
        color: Theme.text
        font.pixelSize: Theme.fontTitle
        font.weight: Font.DemiBold
    }

    AppTextField {
        id: nameField
        objectName: "nameField"
        Layout.fillWidth: true
        Layout.maximumWidth: 640
        label: "Name des Hauses"
        onTextChanged: root.houses.clearError()
        onAccepted: root.save()
    }

    AppTextField {
        id: streetField
        Layout.fillWidth: true
        Layout.maximumWidth: 640
        label: "Straße und Hausnummer"
        onAccepted: root.save()
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: 640
        spacing: Theme.spacing

        AppTextField {
            id: postalCodeField
            Layout.preferredWidth: 160
            label: "Postleitzahl"
            onAccepted: root.save()
        }

        AppTextField {
            id: cityField
            Layout.fillWidth: true
            label: "Ort"
            onAccepted: root.save()
        }
    }

    // Fehler: Symbol und Text, weil die Akzentfarbe allein nicht als Fehler erkennbar ist.
    RowLayout {
        Layout.fillWidth: true
        visible: root.houses.errorMessage.length > 0
        spacing: 12

        Rectangle {
            Layout.preferredWidth: 28
            Layout.preferredHeight: 28
            color: Theme.text

            Text {
                anchors.centerIn: parent
                text: "!"
                color: Theme.background
                font.pixelSize: Theme.fontNormal
                font.weight: Font.DemiBold
            }
        }

        Text {
            objectName: "errorText"
            Layout.fillWidth: true
            text: root.houses.errorMessage
            color: Theme.text
            font.pixelSize: Theme.fontNormal
            wrapMode: Text.WordWrap
        }
    }

    RowLayout {
        spacing: Theme.spacing

        AppButton {
            objectName: "saveButton"
            text: "Speichern"
            primary: true
            onClicked: root.save()
        }

        AppButton {
            text: "Abbrechen"
            onClicked: root.finished()
        }
    }

    Item {
        Layout.fillHeight: true
    }
}
