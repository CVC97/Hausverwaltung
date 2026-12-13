pragma ComponentBehavior: Bound
import QtCore
import QtQuick
import QtQuick.Layouts

Window {
    id: window

    required property var houses
    required property string startupError
    required property url settingsFile

    property alias dark: settings.dark

    width: 1100
    height: 760
    minimumWidth: 800
    minimumHeight: 680
    visible: true
    title: "Nebenkostenabrechnung"
    color: Theme.background

    Settings {
        id: settings
        location: window.settingsFile
        property bool dark: true
    }

    Binding {
        target: Theme
        property: "dark"
        value: settings.dark
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 84
            color: Theme.surface

            Text {
                anchors.left: parent.left
                anchors.leftMargin: Theme.margin
                anchors.verticalCenter: parent.verticalCenter
                text: "Nebenkostenabrechnung"
                color: Theme.text
                font.pixelSize: Theme.fontLarge
                font.weight: Font.DemiBold
            }

            AppButton {
                objectName: "themeButton"
                anchors.right: parent.right
                anchors.rightMargin: Theme.margin
                anchors.verticalCenter: parent.verticalCenter
                text: Theme.dark ? "Helle Ansicht" : "Dunkle Ansicht"
                onClicked: settings.dark = !settings.dark
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 3
                color: Theme.accent
            }
        }

        Loader {
            id: page

            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: Theme.margin
            sourceComponent: window.startupError.length > 0 ? errorPage : housesPage
        }
    }

    Component {
        id: housesPage

        HousesPage {
            houses: window.houses
            onNewHouseRequested: page.sourceComponent = newHousePage
        }
    }

    Component {
        id: newHousePage

        NewHousePage {
            houses: window.houses
            onFinished: page.sourceComponent = housesPage
        }
    }

    Component {
        id: errorPage

        Text {
            text: "Die Daten können nicht geöffnet werden.\n\n" + window.startupError
            color: Theme.text
            font.pixelSize: Theme.fontLarge
            wrapMode: Text.WordWrap
        }
    }
}
