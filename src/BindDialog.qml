import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Popup {
    id: dialog

    property int button: 1
    property string buttonName: ""
    property string currentId: ""
    property int modifiers: 0
    property int usage: 0
    property int page: 0
    // The groups in the order the backend lists them, after the keyboard.
    readonly property var groups: {
        const names = []
        for (const action of backend.actions)
            if (!names.includes(action.group))
                names.push(action.group)
        return names
    }

    function show(entry) {
        button = entry.number
        buttonName = entry.name
        currentId = entry.id
        modifiers = entry.modifiers
        usage = entry.usage
        page = 0
        if (!entry.isKey)
            for (const action of backend.actions)
                if (action.id === entry.id)
                    page = groups.indexOf(action.group) + 1
        open()
    }
    function bindKey() {
        backend.bindKey(button, modifiers, usage)
        close()
    }

    // Otherwise the field is still listening at the next opening, and takes the
    // Escape meant to close it.
    onClosed: capture.focus = false

    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    padding: 24
    // Escape is a key like any other while the field listens for one.
    closePolicy: capture.activeFocus ? Popup.CloseOnPressOutside : Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Rectangle {
        color: theme.background
        border.color: theme.colors.selection || theme.foreground
        radius: theme.radius
    }

    ColumnLayout {
        spacing: 20
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        Label {
            objectName: "bindTitle"
            Layout.fillWidth: true
            text: dialog.button + "  " + dialog.buttonName
            font.pixelSize: 20
        }

        RowLayout {
            spacing: 24

            ColumnLayout {
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 160
                spacing: 4
                Repeater {
                    model: [qsTr("Keyboard")].concat(dialog.groups)
                    delegate: Choice {
                        required property int index
                        required property string modelData
                        objectName: "group" + index
                        Layout.fillWidth: true
                        text: modelData
                        chosen: dialog.page === index
                        onClicked: dialog.page = index
                    }
                }
            }

            Item {
                implicitWidth: 440
                implicitHeight: 360

                ColumnLayout {
                    anchors.fill: parent
                    visible: dialog.page === 0
                    spacing: 16

                    Rectangle {
                        id: capture
                        objectName: "capture"
                        Layout.fillWidth: true
                        implicitHeight: 96
                        radius: theme.radius
                        color: theme.colors.lighter_background || theme.background
                        border.width: activeFocus ? 2 : 1
                        border.color: activeFocus ? theme.accent : theme.colors.selection || theme.foreground
                        Accessible.name: qsTr("Press a key")

                        Keys.onShortcutOverride: event => event.accepted = true
                        Keys.onPressed: event => {
                            event.accepted = true
                            if (event.isAutoRepeat)
                                return
                            const usage = backend.keyUsage(event.key, event.nativeScanCode)
                            if (!usage)
                                return
                            dialog.usage = usage
                            dialog.modifiers = (event.modifiers & Qt.ControlModifier ? 1 : 0)
                                             | (event.modifiers & Qt.ShiftModifier ? 2 : 0)
                                             | (event.modifiers & Qt.AltModifier ? 4 : 0)
                                             | (event.modifiers & Qt.MetaModifier ? 8 : 0)
                        }

                        Label {
                            objectName: "captured"
                            anchors.fill: parent
                            anchors.margins: 12
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            fontSizeMode: Text.Fit
                            font.pixelSize: 26
                            text: dialog.usage || dialog.modifiers ? backend.describeKey(dialog.modifiers, dialog.usage)
                                : capture.activeFocus ? qsTr("Press a key") : qsTr("Click here, then press a key")
                        }
                        MouseArea { anchors.fill: parent; onClicked: capture.forceActiveFocus() }
                    }

                    // The desktop keeps Super combinations to itself, so
                    // modifiers can be set by hand as well.
                    RowLayout {
                        spacing: 8
                        Repeater {
                            model: [{ name: "Super", bit: 8 }, { name: "Ctrl", bit: 1 }, { name: "Alt", bit: 4 }, { name: "Shift", bit: 2 }]
                            delegate: Choice {
                                required property var modelData
                                objectName: "modifier" + modelData.bit
                                text: modelData.name
                                chosen: dialog.modifiers & modelData.bit
                                onClicked: dialog.modifiers ^= modelData.bit
                            }
                        }
                    }

                    Label {
                        text: qsTr("Keys that aren't on most keyboards, free for shortcuts of your own:")
                        color: theme.colors.light_foreground || theme.foreground
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        horizontalAlignment: Text.AlignLeft
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 6
                        rowSpacing: 4
                        columnSpacing: 4
                        Repeater {
                            model: 12
                            delegate: Choice {
                                required property int index
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                implicitWidth: 40
                                implicitHeight: 32
                                text: "F" + (index + 13)
                                chosen: dialog.usage === 0x68 + index
                                onClicked: dialog.usage = 0x68 + index
                            }
                        }
                    }
                    Item { Layout.fillHeight: true }
                }

                GridLayout {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    visible: dialog.page > 0
                    columns: 2
                    rowSpacing: 8
                    columnSpacing: 8
                    Repeater {
                        model: backend.actions.filter(action => action.group === dialog.groups[dialog.page - 1])
                        delegate: Choice {
                            required property var modelData
                            objectName: "do-" + modelData.id
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            text: modelData.label
                            chosen: dialog.currentId === modelData.id
                            onClicked: { backend.bindAction(dialog.button, modelData.id); dialog.close() }
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 8
            Choice { text: qsTr("Cancel"); onClicked: dialog.close() }
            Choice {
                objectName: "bindKey"
                visible: dialog.page === 0
                text: qsTr("Use this key")
                chosen: enabled
                enabled: dialog.usage || dialog.modifiers
                onClicked: dialog.bindKey()
            }
        }
    }
}
