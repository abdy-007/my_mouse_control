import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1000
    height: 700
    minimumWidth: 760
    minimumHeight: 560
    visible: true
    title: "My Mouse Control"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool connected: backend.state === "connected"
    // 0 buttons, 1 light, 2 DPI
    property int page: 0
    // Single keys belong to a dialog while one is open.
    readonly property bool free: !bindDialog.opened && !colorDialog.opened && !help.opened
    readonly property bool ready: free && connected

    function edit(button) {
        bindDialog.show(backend.buttons[button - 1])
    }

    Shortcut { sequence: "?"; enabled: win.free || help.opened; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; enabled: win.free; onActivated: Qt.quit() }
    Shortcut { sequence: "1"; enabled: win.ready; onActivated: win.page = 0 }
    Shortcut { sequence: "2"; enabled: win.ready; onActivated: win.page = 1 }
    Shortcut { sequence: "3"; enabled: win.ready; onActivated: win.page = 2 }
    Shortcut { sequence: "P"; enabled: win.ready; onActivated: backend.setProfile(backend.profile === 0 ? 1 : 0) }
    Shortcut { sequence: "L"; enabled: win.ready; onActivated: backend.setLightMode((backend.lightMode + 1) % 7) }
    Shortcut { sequence: "Up"; enabled: win.ready && win.page === 0; onActivated: buttonsPage.selected = Math.max(1, buttonsPage.selected - 1) }
    Shortcut { sequence: "Down"; enabled: win.ready && win.page === 0; onActivated: buttonsPage.selected = Math.min(9, buttonsPage.selected + 1) }
    Shortcut { sequence: "Space"; enabled: win.ready && win.page === 0; onActivated: win.edit(buttonsPage.selected) }
    Shortcut { sequence: "Return"; enabled: win.ready && win.page === 0; onActivated: win.edit(buttonsPage.selected) }
    Shortcut { sequence: "Ctrl+Z"; enabled: win.ready; onActivated: backend.undo() }
    Shortcut { sequence: "Ctrl+Shift+Z"; enabled: win.ready; onActivated: backend.redo() }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 24
            spacing: 24
            visible: win.connected

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Repeater {
                    model: [qsTr("Buttons"), qsTr("Light"), qsTr("DPI")]
                    delegate: Choice {
                        required property int index
                        required property string modelData
                        objectName: "page" + index
                        text: modelData
                        chosen: win.page === index
                        onClicked: win.page = index
                    }
                }
                Item { Layout.fillWidth: true }
                Label { text: qsTr("Profile"); color: theme.colors.light_foreground || theme.foreground }
                Repeater {
                    model: [qsTr("Office"), qsTr("Game")]
                    delegate: Choice {
                        required property int index
                        required property string modelData
                        objectName: "profile" + index
                        text: modelData
                        chosen: backend.profile === index
                        onClicked: backend.setProfile(index)
                    }
                }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: win.page

                ButtonsPage { id: buttonsPage; onEdit: button => win.edit(button) }
                LightPage {}
                SensorPage { onPickColor: stage => colorDialog.show(stage, backend.stages[stage].color) }
            }

            Label {
                objectName: "error"
                Layout.fillWidth: true
                visible: text !== ""
                text: backend.error
                color: theme.colors.red || theme.accent
                wrapMode: Text.Wrap
            }
        }

        // What to do when there is no mouse to show.
        ColumnLayout {
            anchors.centerIn: parent
            width: Math.min(parent.width - 48, 520)
            visible: !win.connected
            spacing: 20

            Label {
                objectName: "trouble"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                font.pixelSize: 24
                text: backend.state === "restarting" ? qsTr("The mouse is restarting")
                    : backend.state === "noAccess" ? qsTr("The mouse is locked")
                    : backend.state === "unsupported" ? qsTr("This mouse isn't one I know")
                    : qsTr("Plug in the mouse")
            }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                color: theme.colors.light_foreground || theme.foreground
                text: backend.state === "restarting" ? qsTr("It comes back by itself in a second or two.")
                    : backend.state === "noAccess" ? qsTr("Linux lets only root change a mouse's settings. Allow it for this mouse once, with your password.")
                    : backend.state === "unsupported" ? qsTr("It has the same USB id as the MG330 but answers differently, so nothing was changed on it.")
                    : qsTr("Looking for a 2E MG330. It appears here by itself.")
            }
            Choice {
                objectName: "allow"
                Layout.alignment: Qt.AlignHCenter
                visible: backend.state === "noAccess"
                enabled: !backend.askingAccess
                chosen: true
                text: qsTr("Allow access")
                onClicked: backend.requestAccess()
            }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                visible: text !== ""
                text: backend.error
                color: theme.colors.red || theme.accent
                wrapMode: Text.Wrap
            }
        }
    }

    BindDialog { id: bindDialog; objectName: "bindDialog" }
    StageColorDialog { id: colorDialog; objectName: "colorDialog" }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection || theme.foreground
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Repeater {
                model: [
                    { keys: "1  2  3", action: qsTr("Buttons, light, DPI") },
                    { keys: "↑  ↓", action: qsTr("Choose a button") },
                    { keys: "Space", action: qsTr("Change what it does") },
                    { keys: "P", action: qsTr("Switch the profile") },
                    { keys: "L", action: qsTr("Next light mode") },
                    { keys: "Ctrl+Z", action: qsTr("Undo") },
                    { keys: "Ctrl+Shift+Z", action: qsTr("Redo") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24
                    Label {
                        Layout.preferredWidth: 110
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }
        }
    }
}
