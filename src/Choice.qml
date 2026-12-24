import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

// One of a set of options, or a plain button when nothing is ever chosen.
AbstractButton {
    id: control

    property bool chosen: false

    implicitWidth: Math.max(64, label.implicitWidth + 32)
    implicitHeight: 40
    focusPolicy: Qt.NoFocus
    hoverEnabled: true
    opacity: enabled ? 1 : 0.4
    Accessible.role: Accessible.Button
    Accessible.name: text

    background: Rectangle {
        radius: theme.radius
        color: control.chosen ? theme.accent
             : control.hovered || control.down ? theme.colors.selection || theme.background
             : theme.colors.lighter_background || theme.background
        border.width: control.chosen ? 0 : 1
        border.color: theme.colors.selection || theme.foreground
    }
    contentItem: Label {
        id: label
        text: control.text
        color: control.chosen ? theme.accentForeground : theme.foreground
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
