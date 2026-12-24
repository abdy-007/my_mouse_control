import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Shapes

// The mouse from above, with a numbered marker on each button. It is a picture
// of a thing, so it stays as it is in right-to-left languages.
Item {
    id: drawing

    property int selected: 1
    property int pointed: 0
    property color glow: theme.accent
    signal picked(int button)

    // Drawn on a 260 x 440 sheet and scaled to fit.
    readonly property real unit: Math.min(width / 260, height / 440)
    readonly property color line: theme.colors.light_foreground || theme.foreground
    readonly property color body: theme.colors.lighter_background || theme.background

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: true

    Item {
        width: 260
        height: 440
        anchors.centerIn: parent
        scale: drawing.unit

        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer

            // The thumb rest, behind the body.
            ShapePath {
                strokeColor: drawing.line; strokeWidth: 2; fillColor: drawing.body
                PathSvg { path: "M 62 190 C 30 205 14 240 16 285 C 18 325 36 350 66 352 Z" }
            }
            // The body.
            ShapePath {
                strokeColor: drawing.line; strokeWidth: 2; fillColor: drawing.body
                PathSvg { path: "M 72 40 C 100 26 200 26 226 42 C 236 90 230 140 232 200 C 236 270 246 330 220 380 C 200 418 108 418 86 380 C 58 330 60 270 62 200 C 64 140 60 90 72 40 Z" }
            }
            // Between left, right and the middle strip.
            ShapePath {
                strokeColor: drawing.line; strokeWidth: 1.5; fillColor: "transparent"
                PathSvg { path: "M 132 31 L 132 214 M 168 31 L 168 214 M 132 214 C 140 222 160 222 168 214 M 62 214 C 90 236 118 226 132 214 M 232 214 C 210 236 182 226 168 214" }
            }
            // The light along the back edge.
            ShapePath {
                strokeColor: drawing.glow; strokeWidth: 5; fillColor: "transparent"; capStyle: ShapePath.RoundCap
                PathSvg { path: "M 84 372 C 108 412 200 412 222 372" }
            }
        }

        // The wheel, lit on both sides.
        Rectangle {
            x: 139; y: 66; width: 22; height: 62; radius: 9
            color: theme.background
            border.width: 3
            border.color: drawing.glow
        }

        Repeater {
            model: [
                { number: 1, x: 100, y: 96 },
                { number: 2, x: 200, y: 96 },
                { number: 3, x: 150, y: 97 },
                { number: 4, x: 70, y: 166 },
                { number: 5, x: 68, y: 232 },
                { number: 6, x: 150, y: 158 },
                { number: 7, x: 150, y: 194 },
                { number: 8, x: 78, y: 62 },
                { number: 9, x: 34, y: 280 }
            ]
            delegate: Rectangle {
                id: marker
                required property var modelData
                readonly property bool active: modelData.number === drawing.selected || modelData.number === drawing.pointed

                objectName: "marker" + modelData.number
                x: modelData.x - width / 2
                y: modelData.y - height / 2
                width: 30
                height: 30
                radius: 15
                color: active ? theme.accent : theme.background
                border.width: 2
                border.color: active ? theme.accent : drawing.line

                Label {
                    anchors.centerIn: parent
                    text: marker.modelData.number
                    font.pixelSize: 14
                    font.bold: true
                    color: marker.active ? theme.accentForeground : theme.foreground
                }
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onEntered: drawing.pointed = marker.modelData.number
                    onExited: drawing.pointed = 0
                    onClicked: drawing.picked(marker.modelData.number)
                }
            }
        }
    }
}
