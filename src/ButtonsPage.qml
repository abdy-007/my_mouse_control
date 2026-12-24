import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: page

    property int selected: 1
    signal edit(int button)

    RowLayout {
        anchors.fill: parent
        spacing: 32

        MouseDrawing {
            id: drawing
            Layout.preferredWidth: 300
            Layout.fillHeight: true
            selected: page.selected
            glow: backend.lightMode === 6 ? theme.colors.selection || theme.foreground
                : backend.lightMode === 0 && backend.stages.length ? Qt.lighter(backend.stages[backend.stage].color, 1.6)
                : theme.accent
            onPicked: button => { page.selected = button; page.edit(button) }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 4

            Repeater {
                model: backend.buttons
                delegate: AbstractButton {
                    id: row
                    required property var modelData
                    readonly property bool current: modelData.number === page.selected

                    objectName: "button" + modelData.number
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.maximumHeight: 52
                    focusPolicy: Qt.NoFocus
                    hoverEnabled: true
                    leftPadding: 12
                    rightPadding: 12
                    Accessible.name: modelData.name + ": " + modelData.action
                    onHoveredChanged: drawing.pointed = hovered ? modelData.number : 0
                    onClicked: { page.selected = modelData.number; page.edit(modelData.number) }

                    background: Rectangle {
                        radius: theme.radius
                        color: row.current || row.hovered || drawing.pointed === row.modelData.number
                               ? theme.colors.selection || theme.background : "transparent"
                    }
                    contentItem: RowLayout {
                        spacing: 12
                        Label {
                            Layout.preferredWidth: 20
                            text: row.modelData.number
                            color: theme.accent
                            font.bold: true
                        }
                        Label {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            text: row.modelData.name
                            color: theme.colors.light_foreground || theme.foreground
                            elide: Text.ElideRight
                        }
                        Label {
                            objectName: "action" + row.modelData.number
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            text: row.modelData.action
                            font.bold: true
                            elide: Text.ElideRight
                        }
                    }
                }
            }

            Item { Layout.fillHeight: true; Layout.preferredHeight: 0 }

            RowLayout {
                Layout.topMargin: 8
                spacing: 12
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Click a button to change what it does.")
                    color: theme.colors.light_foreground || theme.foreground
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignLeft
                }
                Choice {
                    objectName: "resetButtons"
                    text: qsTr("Reset this profile")
                    onClicked: backend.resetButtons()
                }
            }
        }
    }
}
