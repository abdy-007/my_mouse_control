import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: page
    signal pickColor(int stage)

    ColumnLayout {
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(parent.width, 720)
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Layout.bottomMargin: 8
            Label { Layout.fillWidth: true; text: qsTr("DPI stages"); font.pixelSize: 18; horizontalAlignment: Text.AlignLeft }
            Choice {
                implicitWidth: 40
                text: "−"
                Accessible.name: qsTr("One stage fewer")
                enabled: backend.stageCount > 1
                onClicked: backend.setStageCount(backend.stageCount - 1)
            }
            Label {
                objectName: "stageCount"
                Layout.preferredWidth: 32
                horizontalAlignment: Text.AlignHCenter
                text: backend.stageCount
                font.bold: true
            }
            Choice {
                implicitWidth: 40
                text: "+"
                Accessible.name: qsTr("One stage more")
                enabled: backend.stageCount < 6
                onClicked: backend.setStageCount(backend.stageCount + 1)
            }
        }

        Repeater {
            model: backend.stages
            delegate: RowLayout {
                id: row
                required property int index
                required property var modelData

                Layout.fillWidth: true
                spacing: 16
                enabled: modelData.used
                opacity: modelData.used ? 1 : 0.35

                Choice {
                    objectName: "stage" + row.index
                    implicitWidth: 48
                    text: row.index + 1
                    chosen: backend.stage === row.index
                    onClicked: backend.setStage(row.index)
                }
                Slider {
                    id: slider
                    Layout.fillWidth: true
                    focusPolicy: Qt.NoFocus
                    from: 0
                    to: backend.dpiSteps.length - 1
                    stepSize: 1
                    snapMode: Slider.SnapAlways
                    onPressedChanged: if (!pressed) backend.setDpi(row.index, backend.dpiSteps[value])
                    Component.onCompleted: value = backend.dpiSteps.indexOf(row.modelData.dpi)
                }
                Label {
                    Layout.preferredWidth: 52
                    horizontalAlignment: Text.AlignRight
                    text: Number(backend.dpiSteps[slider.value]).toLocaleString(Qt.locale(translator.language), 'f', 0)
                    font.bold: true
                }
                AbstractButton {
                    id: swatch
                    objectName: "color" + row.index
                    implicitWidth: 40
                    implicitHeight: 40
                    focusPolicy: Qt.NoFocus
                    Accessible.name: qsTr("Color of stage %1").arg(row.index + 1)
                    onClicked: page.pickColor(row.index)
                    background: Rectangle {
                        radius: theme.radius
                        color: row.modelData.color
                        border.width: swatch.hovered ? 2 : 1
                        border.color: theme.colors.light_foreground || theme.foreground
                    }
                }
            }
        }

        Label { Layout.topMargin: 24; text: qsTr("Report rate"); font.pixelSize: 18 }
        RowLayout {
            Layout.topMargin: 8
            spacing: 8
            Repeater {
                model: backend.reportRates
                delegate: Choice {
                    required property int modelData
                    objectName: "rate" + modelData
                    implicitWidth: 96
                    text: modelData + " Hz"
                    chosen: backend.reportRate === modelData
                    onClicked: backend.setReportRate(modelData)
                }
            }
        }
        Label {
            Layout.fillWidth: true
            text: qsTr("The mouse restarts to change its rate, which takes a second or two.")
            color: theme.colors.light_foreground || theme.foreground
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignLeft
        }
    }
}
