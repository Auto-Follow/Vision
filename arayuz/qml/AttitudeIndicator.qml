// QGC v5.1.4's attitude indicator (QGCAttitudeWidget.qml: QGCArtificialHorizon's sky and ground, crossHair.svg's red
// drone, attitudePointer.svg's red mark) in a rectangle that fills its place, with Mission Planner's numbers (Ahmet's
// two pictures, 07.12): a pitch ladder with a line every 5° and the degrees at both ends of every 10° line, the ±25°
// around the drone's pitch; over it a roll scale marked 0, 10, 20, 30, 45 and 60° each side. One scale for the
// horizon and the ladder (k px per degree: the 10° line is 10° from the horizon; QGC's two scales differ). The roll
// scale turns with the horizon and the red mark stays at the top: the mark points at the roll (QGC: attitudeDial.svg
// turns by -roll, attitudePointer.svg is fixed). Cheap to redraw (spec 10): a new attitude changes two transforms and
// the ladder's visibilities; the roll scale's Canvas is painted only when the size changes. Where the numbers would
// not be readable some are left out, in this order: the roll scale's 45 and 60, then the ladder's 5° lines, then the
// roll scale's 10 and 20. Without PX4's attitude (live false) it is grey and level, with "—" in the middle.
import QtQuick 2.15
import "."

Item {
    id: a
    objectName: "attitude"
    property bool live: false
    property real roll: 0                   // [deg] right wing down: positive
    property real pitch: 0                  // [deg] nose up: positive
    readonly property real shownRoll: live ? roll : 0
    readonly property real shownPitch: live ? pitch : 0
    readonly property real cx: width / 2
    readonly property real cy: height / 2
    readonly property real s: Math.min(height, width / 1.1)        // QGC's size: the drone's and the colours' scale
    readonly property real labelR: Math.max(20, Math.min(height, width) / 2 - 10)   // the roll scale's numbers' middles
    readonly property real tickR: labelR - 9                       // its marks' outer end
    readonly property real pointerTip: tickR - 12                  // the red mark's tip, under the marks
    // px per degree: the ladder's ±25° end under the red mark, and its outermost numbers (±20°, at the ends of the
    // 10° lines) stay under it at any roll: their farthest corner within the mark's base less a pixel
    readonly property real longHalf: 0.12 * s
    readonly property real k: {
        var base = pointerTip - 9 - 1, side = longHalf + 4 + ladderDigits.implicitWidth / 2
        var up = Math.sqrt(Math.max(0, (base - 8) * (base - 8) - side * side))
        return Math.max(0.5, Math.min((base - 8) / 25, up / 20))
    }
    readonly property color ink: live ? "white" : "#8c8c8c"
    // what is left out where it would not be readable (0: nothing)
    readonly property bool wideFits: labelR * Math.sin(Math.PI / 3) + digits.implicitWidth / 2 + 2 <= width / 2
    readonly property bool fiveFits: 5 * k >= 10
    readonly property bool tenFits: labelR * Math.PI / 18 >= digits.implicitWidth + 3
    readonly property int thinned: !tenFits ? 3 : !fiveFits ? 2 : !wideFits ? 1 : 0
    clip: true

    Text { id: digits; visible: false; font.pixelSize: 13; text: "20" }   // the roll scale's widest number
    Text { id: ladderDigits; visible: false; font.pixelSize: 13; font.bold: true; text: "-20" }   // the ladder's

    // turns with the roll about the middle: the horizon, the ladder and the roll scale (QGC: angle -roll)
    Item {
        id: rollFrame
        objectName: "attitude_roll"
        width: a.width
        height: a.height
        rotation: -a.shownRoll

        // QGCArtificialHorizon's colours: the sky dark 2 sizes over the horizon, the ground dark 1 size under it; big
        // enough to cover the face at ±90° and any roll
        Item {
            id: horizon
            objectName: "attitude_horizon"
            readonly property real shift: a.shownPitch * a.k
            readonly property real half: 90 * a.k + Math.sqrt(a.width * a.width + a.height * a.height)
            width: 2 * half
            height: 2 * half
            x: a.cx - half
            y: a.cy - half + shift
            Rectangle {
                width: parent.width
                height: horizon.half
                gradient: Gradient {
                    GradientStop { position: Math.max(0, 1 - 2 * a.s / horizon.half); color: a.live ? Qt.hsla(0.6, 1.0, 0.25, 1) : "#3a3a3a" }
                    GradientStop { position: 1; color: a.live ? Qt.hsla(0.6, 0.5, 0.55, 1) : "#5c5c5c" }
                }
            }
            Rectangle {
                y: horizon.half
                width: parent.width
                height: horizon.half
                gradient: Gradient {
                    GradientStop { position: 0; color: a.live ? Qt.hsla(0.25, 0.5, 0.45, 1) : "#474747" }
                    GradientStop { position: Math.min(1, a.s / horizon.half); color: a.live ? Qt.hsla(0.25, 0.75, 0.25, 1) : "#333333" }
                }
            }
        }

        // every 5° from +90 to -90: a line, longer every 10° with the degrees at both ends (not at 0: the horizon)
        Item {
            id: ladder
            objectName: "attitude_ladder"
            visible: a.live
            readonly property real shift: a.shownPitch * a.k
            width: a.width
            height: a.height
            y: shift
            Repeater {
                model: 37
                Item {
                    readonly property int deg: 90 - index * 5
                    readonly property bool major: deg % 10 === 0
                    readonly property real half: major ? a.longHalf : a.longHalf / 2
                    visible: Math.abs(deg - a.shownPitch) <= 25 && (major || a.thinned < 2)
                    width: a.width
                    height: 1
                    y: a.cy - deg * a.k
                    Rectangle {
                        x: a.cx - parent.half
                        width: parent.half * 2
                        height: 1
                        color: "white"
                        antialiasing: true
                    }
                    Text {
                        objectName: "attitude_ladder_" + parent.deg + "_left"
                        visible: parent.major && parent.deg !== 0
                        text: parent.deg
                        color: "white"
                        style: Text.Outline
                        styleColor: "#55000000"
                        font.pixelSize: 13
                        font.bold: true
                        x: a.cx - parent.half - 4 - width
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        objectName: "attitude_ladder_" + parent.deg + "_right"
                        visible: parent.major && parent.deg !== 0
                        text: parent.deg
                        color: "white"
                        style: Text.Outline
                        styleColor: "#55000000"
                        font.pixelSize: 13
                        font.bold: true
                        x: a.cx + parent.half + 4
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
        }

        // the roll scale: an arc from -60 to 60° with its marks (0 the longest, 30 and 60 longer), painted once ...
        Canvas {
            id: scale
            x: a.cx - a.tickR - 2
            y: a.cy - a.tickR - 2
            width: 2 * a.tickR + 4
            height: a.tickR + 4
            property color ink: a.ink
            onInkChanged: requestPaint()
            onWidthChanged: requestPaint()
            onPaint: {
                var c = getContext("2d")
                c.reset()
                var ox = width / 2, oy = a.tickR + 2, r = a.tickR
                c.strokeStyle = ink
                c.lineWidth = 1.5
                c.beginPath()
                c.arc(ox, oy, r, -Math.PI / 2 - Math.PI / 3, -Math.PI / 2 + Math.PI / 3, false)
                c.stroke()
                var marks = [-60, -45, -30, -20, -10, 0, 10, 20, 30, 45, 60]
                for (var i = 0; i < marks.length; i++) {
                    var t = marks[i] * Math.PI / 180
                    var len = marks[i] === 0 ? 11 : Math.abs(marks[i]) % 30 === 0 ? 8 : 6
                    c.beginPath()
                    c.moveTo(ox + r * Math.sin(t), oy - r * Math.cos(t))
                    c.lineTo(ox + (r - len) * Math.sin(t), oy - (r - len) * Math.cos(t))
                    c.stroke()
                }
            }
        }
        // ... and its numbers, along the arc
        Repeater {
            model: [-60, -45, -30, -20, -10, 0, 10, 20, 30, 45, 60]
            Text {
                readonly property real t: modelData * Math.PI / 180
                readonly property int far: Math.abs(modelData)
                objectName: "attitude_roll_" + modelData
                visible: far >= 45 ? a.thinned < 1 : far >= 10 && far <= 20 ? a.thinned < 3 : true
                text: far
                color: a.ink
                font.pixelSize: 13
                x: a.cx + a.labelR * Math.sin(t) - width / 2
                y: a.cy - a.labelR * Math.cos(t) - height / 2
                rotation: modelData
            }
        }
    }

    // fixed: the red mark under the roll scale, pointing up at the roll (attitudePointer.svg) ...
    Canvas {
        id: pointer
        objectName: "attitude_pointer"
        width: 12
        height: 9
        x: a.cx - width / 2
        y: a.cy - a.pointerTip
        property color fill: a.live ? "#ED1C24" : "#8c8c8c"
        onFillChanged: requestPaint()
        onPaint: {
            var c = getContext("2d")
            c.reset()
            c.fillStyle = fill
            c.beginPath()
            c.moveTo(width / 2, 0)
            c.lineTo(width, height)
            c.lineTo(0, height)
            c.closePath()
            c.fill()
        }
    }

    // ... and the drone: two wings and a flat V under the middle (crossHair.svg; the wings further out than QGC's,
    // past the ladder's numbers)
    Item {
        id: crossHair
        anchors.fill: parent
        readonly property real t: Math.max(2, 0.0104 * a.s)
        readonly property color ink: a.live ? "#7D1317" : "#8c8c8c"
        Rectangle { x: a.cx - 0.48 * a.s; y: a.cy - height / 2; width: 0.18 * a.s; height: crossHair.t; color: crossHair.ink }
        Rectangle { x: a.cx + 0.30 * a.s; y: a.cy - height / 2; width: 0.18 * a.s; height: crossHair.t; color: crossHair.ink }
        Rectangle {
            x: a.cx
            y: a.cy - height / 2
            width: 0.1358 * a.s
            height: crossHair.t
            radius: height / 2
            color: crossHair.ink
            antialiasing: true
            transformOrigin: Item.Left
            rotation: 14.5
        }
        Rectangle {
            x: a.cx - width
            y: a.cy - height / 2
            width: 0.1358 * a.s
            height: crossHair.t
            radius: height / 2
            color: crossHair.ink
            antialiasing: true
            transformOrigin: Item.Right
            rotation: -14.5
        }
    }

    Text {
        objectName: "attitude_none"
        visible: !a.live
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -a.s * 0.15
        text: "—"
        color: Theme.textPrimary
        font.pixelSize: 30
        font.bold: true
    }
}
