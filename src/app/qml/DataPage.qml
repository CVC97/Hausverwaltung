import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts

// Sichern, übertragen und zurückholen aller Daten.
ScrollPage {
    id: root

    required property var model // BackupModel

    signal restoreRequested(string path)

    maximumWidth: 900
    bottomPadding: 36
    spacing: 24

    component TwoButtons: RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spacing
        uniformCellSizes: true
    }

    component Info: Text {
        Layout.fillWidth: true
        color: Theme.text
        font.pixelSize: Theme.fontNormal
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
    }

    // Das Ergebnis steht ganz oben; ausgelöst wird es oft weiter unten.
    Connections {
        target: root.model

        function onChanged() {
            if (root.model.message.length === 0 && root.model.errorMessage.length === 0)
                return
            root.forceActiveFocus() // sonst holt ScrollPage den angeklickten Knopf zurück
            root.contentY = 0
        }
    }

    FolderDialog {
        id: placeDialog
        title: "Ordner für die Kopien wählen"
        onAccepted: root.model.chooseSecondPlace(selectedFolder)
    }

    FileDialog {
        id: exportDialog
        title: "Daten exportieren"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "sqlite"
        nameFilters: ["Daten der Nebenkostenabrechnung (*.sqlite)"]
        onAccepted: root.model.exportTo(selectedFile)
    }

    FileDialog {
        id: importDialog
        title: "Daten importieren"
        fileMode: FileDialog.OpenFile
        nameFilters: ["Daten der Nebenkostenabrechnung (*.sqlite)"]
        onAccepted: root.restoreRequested(root.model.localPath(selectedFile))
    }

    Component.onCompleted: model.refresh()

    Text {
        Layout.fillWidth: true
        text: "Daten sichern und übertragen"
        color: Theme.text
        font.pixelSize: Theme.fontTitle
        font.weight: Font.DemiBold
        wrapMode: Text.WordWrap
    }

    // Ergebnis der letzten Aktion, immer an derselben Stelle.
    Info {
        objectName: "dataMessage"
        visible: root.model.message.length > 0
        text: root.model.message
        font.weight: Font.DemiBold
    }

    ErrorNote {
        Layout.fillWidth: true
        message: root.model.errorMessage
    }

    FormSection {
        Layout.topMargin: 0
        title: "Auf diesem Computer"
        hint: "Das Programm sichert Ihre Daten von selbst beim Starten und Beenden, sobald sich "
              + "etwas geändert hat."
    }

    Info {
        text: root.model.lastBackup
    }

    TwoButtons {
        AppButton {
            objectName: "backupButton"
            Layout.fillWidth: true
            text: "Jetzt sichern"
            onClicked: root.model.backUpNow()
        }

        AppButton {
            Layout.fillWidth: true
            text: "Ordner öffnen"
            onClicked: Qt.openUrlExternally(root.model.folder)
        }
    }

    FormSection {
        title: "An einem zweiten Ort"
        hint: "Geht dieser Computer kaputt, sind auch die Sicherungen darauf weg. Wählen Sie "
              + "deshalb einen USB-Stick, ein Netzlaufwerk oder einen Cloud-Ordner. Die Kopien "
              + "enthalten Namen und Anschriften Ihrer Mieter."
    }

    Info {
        visible: root.model.secondPlace.length > 0
        text: root.model.secondPlace + "\n" + root.model.secondStatus
    }

    TwoButtons {
        AppButton {
            objectName: "placeButton"
            Layout.fillWidth: true
            text: root.model.secondPlace.length > 0 ? "Anderen Ort wählen" : "Ort wählen"
            onClicked: placeDialog.open()
        }

        AppButton {
            objectName: "forgetButton"
            Layout.fillWidth: true
            visible: root.model.secondPlace.length > 0
            text: "Nicht mehr verwenden"
            onClicked: root.model.forgetSecondPlace()
        }

        Item {
            Layout.fillWidth: true
            visible: root.model.secondPlace.length === 0
        }
    }

    FormSection {
        title: "Export und Import"
        hint: "Eine Datei mit allen Häusern, Wohnungen, Mietern und Abrechnungen, zum Beispiel "
              + "für einen neuen Computer. Ein Import ersetzt alle jetzigen Daten. Fertige PDFs "
              + "sind nicht enthalten, sie liegen in Ihren Dokumenten."
    }

    TwoButtons {
        AppButton {
            objectName: "exportButton"
            Layout.fillWidth: true
            text: "Alles exportieren"
            onClicked: {
                exportDialog.selectedFile = root.model.suggestedExport()
                exportDialog.open()
            }
        }

        AppButton {
            objectName: "importButton"
            Layout.fillWidth: true
            text: "Alles importieren"
            onClicked: importDialog.open()
        }
    }

    FormSection {
        title: "Frühere Sicherung zurückholen"
        hint: root.model.count > 0
              ? "Ein Klick auf eine Sicherung zeigt zuerst, was sie enthält."
              : "Hier erscheinen Ihre Sicherungen, sobald es welche gibt."
    }

    ItemList {
        Layout.fillWidth: true
        model: root.model
        onOpened: itemId => root.restoreRequested(itemId)
    }
}
