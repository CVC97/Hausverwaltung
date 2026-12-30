pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// Welche Version das Programm hat, was darin neu ist und ob es eine neuere gibt.
ButtonPanel {
    id: root

    required property var updates
    readonly property bool found: updates.newVersion.length > 0

    property bool showsHistory: false

    onClosed: showsHistory = false

    signal installRequested() // das Installationsprogramm liegt schon bereit

    function openInBrowser() {
        Qt.openUrlExternally(updates.download)
    }

    rightPadding: 6 // dazu der Platz für den Scrollbalken, siehe content
    height: Math.min(available, content.implicitHeight + topPadding + bottomPadding)

    component Paragraph: Text {
        Layout.fillWidth: true
        color: Theme.textMuted
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontNormal
        wrapMode: Text.WordWrap
    }

    contentItem: Flickable {
        id: scroller

        contentHeight: content.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        // Passt nicht alles hinein, rückt der Knopf nach oben, damit man die Liste sieht.
        function showHistory() {
            content.ensurePolished()
            contentY = Math.max(0, Math.min(historyButton.y, contentHeight - height))
        }

        T.ScrollBar.vertical: AppScrollBar {}

        WheelScroll {
            flickable: scroller
        }

        ColumnLayout {
            id: content

            width: root.availableWidth - 18
            spacing: 16

            Text {
                Layout.fillWidth: true
                text: "Version " + root.updates.version
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontLarge
                font.weight: Font.DemiBold
            }

            ColumnLayout {
                objectName: "changes"
                Layout.fillWidth: true
                visible: root.updates.changes.length > 0
                spacing: 10

                Paragraph {
                    text: root.found ? "Neu in Version " + root.updates.newVersion
                                     : "Neu in dieser Version"
                    color: Theme.text
                    font.weight: Font.DemiBold
                }

                Repeater {
                    model: root.updates.changes

                    BulletPoint {
                        required property string modelData

                        text: modelData
                    }
                }
            }

            Paragraph {
                objectName: "updateMessage"
                visible: text.length > 0
                text: root.updates.message
                color: Theme.text
            }

            Paragraph {
                visible: root.found && !root.updates.fetching
                text: root.updates.canInstall
                      ? "Das Programm sichert Ihre Daten, beendet sich, installiert die neue Version und "
                        + "öffnet sich danach wieder. Ihre Daten bleiben erhalten."
                      : "Das Installationsprogramm wird im Browser heruntergeladen. Beenden Sie danach "
                        + "dieses Programm und öffnen Sie die heruntergeladene Datei. Ihre Daten "
                        + "bleiben erhalten."
            }

            ColumnLayout {
                Layout.fillWidth: true
                visible: root.updates.fetching
                spacing: 8

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 8
                    color: Theme.surfaceHover

                    Rectangle {
                        objectName: "updateProgress"
                        width: parent.width * root.updates.progress
                        height: parent.height
                        color: Theme.accent
                    }
                }

                Paragraph {
                    text: root.updates.progressText.length > 0 ? root.updates.progressText : " "
                }
            }

            AppButton {
                objectName: "updateButton"
                Layout.fillWidth: true
                text: !root.found ? "Nach Updates suchen"
                    : root.updates.fetching ? "Abbrechen"
                    : !root.updates.canInstall ? "Version " + root.updates.newVersion + " herunterladen"
                    : root.updates.failed ? "Noch einmal versuchen" : "Jetzt aktualisieren"
                primary: !root.updates.fetching
                enabled: !root.updates.searching
                onClicked: {
                    if (!root.found)
                        root.updates.search()
                    else if (root.updates.fetching)
                        root.updates.cancel()
                    else if (!root.updates.canInstall)
                        root.openInBrowser()
                    else if (root.updates.ready)
                        root.installRequested()
                    else
                        root.updates.fetch()
                }
            }

            // Der bisherige Weg, falls es im Programm nicht klappt.
            AppButton {
                objectName: "updateBrowserButton"
                Layout.fillWidth: true
                visible: root.found && root.updates.canInstall && root.updates.failed
                text: "Im Browser herunterladen"
                onClicked: root.openInBrowser()
            }

            // Klappt nach unten auf, damit sich darüber nichts verschiebt.
            AppButton {
                id: historyButton
                objectName: "historyButton"
                Layout.fillWidth: true
                visible: root.updates.history.length > 0
                text: root.showsHistory ? "Versionshistorie ausblenden" : "Versionshistorie"
                onClicked: {
                    root.showsHistory = !root.showsHistory
                    if (root.showsHistory)
                        Qt.callLater(scroller.showHistory)
                }
            }

            Repeater {
                model: root.showsHistory ? root.updates.history : []

                ColumnLayout {
                    id: entry

                    required property int index
                    required property var modelData

                    objectName: "history" + index
                    Layout.fillWidth: true
                    spacing: 10

                    Paragraph {
                        text: "Version " + entry.modelData.version
                        color: Theme.text
                        font.weight: Font.DemiBold
                    }

                    Repeater {
                        model: entry.modelData.changes

                        BulletPoint {
                            required property string modelData

                            text: modelData
                        }
                    }
                }
            }
        }
    }
}
