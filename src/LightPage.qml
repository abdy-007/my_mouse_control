import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: page

    ColumnLayout {
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(parent.width, 720)
        spacing: 16

        Label { text: qsTr("Mode"); font.pixelSize: 18 }
        GridLayout {
            Layout.fillWidth: true
            columns: 3
            rowSpacing: 8
            columnSpacing: 8
            Repeater {
                model: backend.lightModes
                delegate: Choice {
                    required property int index
                    required property string modelData
                    objectName: "light" + index
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: 52
                    text: modelData
                    chosen: backend.lightMode === index
                    onClicked: backend.setLightMode(index)
                }
            }
        }
        Label {
            Layout.fillWidth: true
            visible: backend.lightMode === 0
            text: qsTr("Breathes in the color of the DPI stage in use. Pick the colors under DPI.")
            color: theme.colors.light_foreground || theme.foreground
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignLeft
        }

        Label { Layout.topMargin: 16; text: qsTr("Speed"); font.pixelSize: 18 }
        RowLayout {
            Layout.fillWidth: true
            enabled: backend.lightMode !== 6
            spacing: 12
            Label { text: qsTr("Slow") }
            Slider {
                id: speed
                objectName: "speed"
                Layout.fillWidth: true
                focusPolicy: Qt.NoFocus
                from: 0
                to: 7
                stepSize: 1
                snapMode: Slider.SnapAlways
                // Stored when let go, not at every step on the way: the mouse
                // writes each one to its EEPROM.
                onPressedChanged: if (!pressed) backend.setLightSpeed(value)
                Binding {
                    speed.value: backend.lightSpeed
                    when: !speed.pressed
                    restoreMode: Binding.RestoreNone
                }
            }
            Label { text: qsTr("Fast") }
        }

        Label { Layout.topMargin: 16; text: qsTr("Brightness"); font.pixelSize: 18 }
        RowLayout {
            enabled: backend.lightMode !== 6
            spacing: 8
            Choice {
                objectName: "half"
                text: qsTr("Half")
                chosen: !backend.fullBrightness
                onClicked: backend.setFullBrightness(false)
            }
            Choice {
                objectName: "full"
                text: qsTr("Full")
                chosen: backend.fullBrightness
                onClicked: backend.setFullBrightness(true)
            }
        }
    }
}
