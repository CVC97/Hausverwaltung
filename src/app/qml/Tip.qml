import QtQuick
import QtQuick.Templates as T

// Kurze Erklärung unter einem Element, erscheint beim Darüberfahren.
T.ToolTip {
    id: tip

    x: 0
    y: parent.height + 8
    margins: 8
    padding: 10
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: implicitContentHeight + topPadding + bottomPadding
    delay: 400

    contentItem: Text {
        text: tip.text
        textFormat: Text.PlainText
        color: Theme.background
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontNormal
    }

    background: Rectangle {
        color: Theme.text
    }
}
