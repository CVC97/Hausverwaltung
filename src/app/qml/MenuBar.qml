import QtQuick
import QtQuick.Layouts

// Obere Leiste. Die Knöpfe bleiben immer an derselben Stelle; was gerade nicht
// möglich ist, wird ausgegraut.
Rectangle {
    id: root

    property bool canGoBack: false
    property bool canGoForward: false
    property bool landlordEnabled: true
    property bool dataAttention: false // Hinweis zur Datensicherung

    signal backRequested()
    signal forwardRequested()
    signal dataRequested()
    signal landlordRequested()
    signal themeToggled()

    implicitHeight: 68
    color: Theme.surface

    RowLayout {
        anchors.fill: parent
        anchors.rightMargin: 12
        anchors.bottomMargin: line.height
        spacing: 8

        Item {
            // So breit, dass die Knöpfe mit dem Inhalt neben der linken Leiste beginnen.
            Layout.preferredWidth: Theme.sidebarWidth + Theme.margin - 12 - parent.spacing
            Layout.fillHeight: true

            Logo {
                id: logo
                anchors.left: parent.left
                anchors.leftMargin: 20
                anchors.verticalCenter: parent.verticalCenter
            }

            Text {
                anchors.left: logo.right
                anchors.leftMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                text: "Nebenkostenabrechnung"
                color: Theme.text
                font.pixelSize: 20
                font.weight: Font.DemiBold
            }

            // Liegt genau über dem rechten Rand der linken Leiste.
            Rectangle {
                x: Theme.sidebarWidth - width
                anchors.verticalCenter: parent.verticalCenter
                width: 1
                height: 32
                color: Theme.border
            }
        }

        IconButton {
            objectName: "backButton"
            symbol: "back"
            text: "Zurück"
            enabled: root.canGoBack
            onClicked: root.backRequested()
        }

        IconButton {
            objectName: "forwardButton"
            symbol: "forward"
            text: "Vorwärts"
            enabled: root.canGoForward
            onClicked: root.forwardRequested()
        }

        Item {
            Layout.fillWidth: true
        }

        IconButton {
            objectName: "dataButton"
            symbol: "data"
            text: "Daten sichern und übertragen"
            onClicked: root.dataRequested()

            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 8
                visible: root.dataAttention
                width: 10
                height: 10
                color: Theme.accent
            }
        }

        IconButton {
            objectName: "landlordButton"
            symbol: "letter"
            text: "Vermieter und Brief"
            enabled: root.landlordEnabled
            onClicked: root.landlordRequested()
        }

        IconButton {
            objectName: "themeButton"
            symbol: Theme.dark ? "sun" : "moon"
            text: Theme.dark ? "Helle Ansicht" : "Dunkle Ansicht"
            onClicked: root.themeToggled()
        }
    }

    Rectangle {
        id: line
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 3
        color: Theme.accent
    }
}
