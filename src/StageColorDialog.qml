import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Popup {
    id: dialog

    property int stage: 0
    property color picked: "red"

    function show(index, color) {
        stage = index
        picked = color
        open()
    }

    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    padding: 24
    background: Rectangle {
        color: theme.background
        border.color: theme.colors.selection || theme.foreground
        radius: theme.radius
    }

    component Channel: RowLayout {
        id: channel
        property string name
        property real amount
        signal moved(real amount)
        spacing: 12
        Label { Layout.preferredWidth: 90; text: channel.name; elide: Text.ElideRight }
        Slider {
            id: slider
            Layout.preferredWidth: 260
            focusPolicy: Qt.NoFocus
            value: channel.amount
            onMoved: channel.moved(value)
        }
        Label {
            Layout.preferredWidth: 32
            horizontalAlignment: Text.AlignRight
            text: Math.round(channel.amount * 255)
        }
    }

    ColumnLayout {
        spacing: 16
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        Label { text: qsTr("Color of stage %1").arg(dialog.stage + 1); font.pixelSize: 20 }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 48
            radius: theme.radius
            color: dialog.picked
            border.color: theme.colors.selection || theme.foreground
        }
        RowLayout {
            spacing: 8
            Repeater {
                model: ["#ff0000", "#ff8000", "#ffff00", "#00ff00", "#00ffff", "#0000ff", "#ff00ff", "#ffffff"]
                delegate: AbstractButton {
                    id: swatch
                    required property string modelData
                    objectName: "swatch" + modelData
                    implicitWidth: 36
                    implicitHeight: 36
                    focusPolicy: Qt.NoFocus
                    Accessible.name: modelData
                    onClicked: dialog.picked = modelData
                    background: Rectangle { radius: 18; color: swatch.modelData; border.color: theme.colors.light_foreground || theme.foreground }
                }
            }
        }
        Channel { name: qsTr("Red"); amount: dialog.picked.r; onMoved: v => dialog.picked = Qt.rgba(v, dialog.picked.g, dialog.picked.b, 1) }
        Channel { name: qsTr("Green"); amount: dialog.picked.g; onMoved: v => dialog.picked = Qt.rgba(dialog.picked.r, v, dialog.picked.b, 1) }
        Channel { name: qsTr("Blue"); amount: dialog.picked.b; onMoved: v => dialog.picked = Qt.rgba(dialog.picked.r, dialog.picked.g, v, 1) }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 8
            Choice { text: qsTr("Cancel"); onClicked: dialog.close() }
            Choice {
                objectName: "useColor"
                text: qsTr("Use this color")
                chosen: true
                onClicked: { backend.setStageColor(dialog.stage, dialog.picked); dialog.close() }
            }
        }
    }
}
