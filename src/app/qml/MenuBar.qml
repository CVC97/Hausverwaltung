import QtQuick
import QtQuick.Layouts

// Obere Leiste. Die Knöpfe bleiben immer an derselben Stelle; was gerade nicht
// möglich ist, wird ausgegraut.
Rectangle {
    id: root

    property bool canGoBack: false
    property bool canGoForward: false
    property bool dataEnabled: true
    property bool conflictsEnabled: true
    property int conflictCount: 0 // offene Konflikte
    property bool landlordEnabled: true
    property bool dataAttention: false // Hinweis zur Datensicherung
    property alias helpTopic: help.topic // Erklärung zur geöffneten Seite, siehe HelpTexts

    // Abstand der Knöpfe zu den senkrechten Linien. Das Symbol steht damit so weit rechts wie
    // der Inhalt darunter.
    readonly property int separatorGap: Theme.margin - 12

    signal backRequested()
    signal forwardRequested()
    signal conflictsRequested()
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
            Layout.preferredWidth: Theme.sidebarWidth + root.separatorGap - parent.spacing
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
                text: "Hausverwaltung"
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

        // Trennt das Blättern von den Funktionen des Programms.
        Rectangle {
            Layout.leftMargin: root.separatorGap - parent.spacing
            Layout.rightMargin: root.separatorGap - parent.spacing
            Layout.preferredWidth: 1
            Layout.preferredHeight: 32
            color: Theme.border
        }

        IconButton {
            id: conflictsButton
            objectName: "conflictsButton"
            symbol: "swords"
            text: root.conflictCount > 0 ? "Konflikte: " + root.conflictCount + " offen"
                                         : "Konflikte"
            enabled: root.conflictsEnabled
            onClicked: root.conflictsRequested()

            // Beim Darüberfahren ist der Knopf selbst in der Akzentfarbe.
            Rectangle {
                objectName: "conflictBadge"
                anchors.right: parent.right
                anchors.top: parent.top
                visible: root.conflictCount > 0
                width: Math.max(height, badgeText.implicitWidth + 8)
                height: 18
                color: conflictsButton.accented ? Theme.textOnAccent : Theme.accent

                Text {
                    id: badgeText
                    anchors.centerIn: parent
                    text: root.conflictCount > 99 ? "99+" : root.conflictCount
                    color: conflictsButton.accented ? "#2a2a2a" : Theme.textOnAccent
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                }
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
            objectName: "dataButton"
            symbol: "disk"
            text: "Daten sichern und übertragen"
            enabled: root.dataEnabled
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

        Item {
            Layout.fillWidth: true
        }

        IconButton {
            id: helpButton
            objectName: "helpButton"
            symbol: "info"
            text: "Erklärung zu dieser Seite"
            enabled: help.help !== null
            primary: help.visible
            opened: help.visible
            onClicked: help.toggle()

            HelpPanel {
                id: help
                objectName: "helpPanel"
                parent: helpButton
            }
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
