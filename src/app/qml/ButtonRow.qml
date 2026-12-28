import QtQuick
import QtQuick.Layouts

// Knöpfe nebeneinander, alle so breit wie der breiteste. Jeder braucht Layout.fillWidth.
RowLayout {
    id: root

    // Ganze Pixel, sonst weichen die Knöpfe um einen voneinander ab.
    readonly property int widest: Math.ceil(Math.max(
        ...Array.from(children, item => item.implicitWidth)))

    Layout.fillWidth: false
    Layout.preferredWidth: children.length * widest + (children.length - 1) * spacing
    spacing: Theme.spacing
    uniformCellSizes: true
}
