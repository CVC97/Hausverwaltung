import QtQuick
import QtQuick.Layouts

// Welche Version das Programm hat und ob es eine neuere gibt.
ButtonPanel {
    id: root

    required property var updates
    readonly property bool found: updates.newVersion.length > 0

    height: content.implicitHeight + topPadding + bottomPadding

    component Paragraph: Text {
        Layout.fillWidth: true
        color: Theme.textMuted
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontNormal
        wrapMode: Text.WordWrap
    }

    contentItem: ColumnLayout {
        id: content

        spacing: 16

        Text {
            Layout.fillWidth: true
            text: "Version " + root.updates.version
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontLarge
            font.weight: Font.DemiBold
        }

        Paragraph {
            objectName: "updateMessage"
            visible: text.length > 0
            text: root.updates.message
            color: Theme.text
        }

        Paragraph {
            visible: root.found
            text: "Das Installationsprogramm wird im Browser heruntergeladen. Beenden Sie danach "
                  + "dieses Programm und öffnen Sie die heruntergeladene Datei. Ihre Daten bleiben "
                  + "erhalten."
        }

        AppButton {
            objectName: "updateButton"
            Layout.fillWidth: true
            text: root.found ? "Version " + root.updates.newVersion + " herunterladen"
                             : "Nach Updates suchen"
            primary: true
            enabled: !root.updates.searching
            onClicked: {
                if (root.found)
                    Qt.openUrlExternally(root.updates.download)
                else
                    root.updates.search()
            }
        }
    }
}
