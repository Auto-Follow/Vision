// "Üstten görünüm": the drone at the bottom, its nose up; the ground the camera sees (from the height, the 35° tilt
// and the camera's angles), 10 m / 20 m rings, the wanted distance, and the person (sim: Gazebo's pose; real flight:
// the estimate). Drawn with Canvas (QtQuick.Shapes is not installed), only when a number changed, at most 10 times
// a second.
import QtQuick 2.15
import "."

Panel {
    id: p
    property var root
    property real zoom: 1.0      // + / − zoom
    heading: "Üstten görünüm"
    subtitle: "dron altta, burnu yukarı"
    buttons: [
        AfButton { text: "+"; implicitWidth: 26; implicitHeight: 24; onClicked: p.zoom = Math.min(3, p.zoom * 1.25) },
        AfButton { text: "−"; implicitWidth: 26; implicitHeight: 24; onClicked: p.zoom = Math.max(0.4, p.zoom / 1.25) }
    ]

    readonly property real altitude: root.sim ? (scene.droneSeen ? scene.droneHeight : 9) : (mavlink.connected ? mavlink.altitude : 9)
    readonly property bool personSeen: root.sim ? scene.personSeen && scene.droneSeen : (vision.live && vision.targetSeen && distanceEstimate > 0)
    readonly property real distanceEstimate: {
        if (!vision.live || vision.direction.length !== 3 || !mavlink.connected) return -1
        var down = Math.atan2(vision.direction[2], Math.sqrt(vision.direction[0] * vision.direction[0] + vision.direction[1] * vision.direction[1]))
        return down > 0.02 ? (mavlink.altitude - 0.86) / Math.tan(down) : -1
    }
    readonly property real personAhead: root.sim ? scene.ahead : distanceEstimate * Math.cos(Math.atan2(vision.direction[1] || 0, vision.direction[0] || 1))
    readonly property real personRight: root.sim ? scene.rightM : distanceEstimate * Math.sin(Math.atan2(vision.direction[1] || 0, vision.direction[0] || 1))
    readonly property string signature: [Math.round(altitude * 10), Math.round(personAhead * 10), Math.round(personRight * 10),
                                    personSeen, root.sim, zoom, width, height].join(",")
    // at most 30 repaints a second: dragging a border changes the size on every mouse move, and a Canvas paints on the
    // window thread
    onSignatureChanged: if (visible && !paintThrottle.running) paintThrottle.start()
    onVisibleChanged: if (visible) canvas.requestPaint()
    Timer { id: paintThrottle; interval: 33; onTriggered: canvas.requestPaint() }

    Canvas {
        id: canvas
        anchors.fill: parent
        renderStrategy: Canvas.Cooperative
        onPaint: {
            var c = getContext("2d")
            c.reset()
            var w = width, h = height
            var ox = w / 2, oy = h - 46                          // the drone
            var m = Math.min((h - 76) / 36, w * 0.45 / 14) * p.zoom   // [px per m]: 36 m ahead fit (the far edge at 9 m height)
            function point(ahead, rightM) { return [ox + rightM * m, oy - ahead * m] }

            // rings 10 / 20 m
            c.strokeStyle = "#444"; c.lineWidth = 1
            c.fillStyle = "#8c8c8c"; c.font = "12px Ubuntu"
            for (var r = 10; r <= 30; r += 10) {
                c.beginPath(); c.arc(ox, oy, r * m, Math.PI * 1.08, Math.PI * 1.92); c.stroke()
                c.fillText(r + " m", ox + 6, oy - r * m + 14)
            }

            // the ground the camera sees: rays at the picture's corners down to the ground
            var hy = p.altitude
            var hhalf = Theme.hfov / 2 * Math.PI / 180, vhalf = Theme.vfov / 2 * Math.PI / 180
            var tilt = Theme.cameraTilt * Math.PI / 180
            function groundPoint(downAngle, sideTan) {   // angle below the horizon, tan of the side angle at the picture's edge
                var a = Math.max(downAngle, 0.03)
                var ahead = hy / Math.tan(a)
                var slant = Math.sqrt(ahead * ahead + hy * hy)
                return point(ahead, sideTan * slant)
            }
            var tanY = Math.tan(hhalf)
            if (hy < 1.0) {   // on the ground: the camera sees no ground area worth drawing
                c.fillStyle = "#8c8c8c"
                c.fillText("dron yerde: kameranın yerde gördüğü alan kalkıştan sonra çizilir", 10, h - 12)
            } else {
            var farLeft = groundPoint(tilt - vhalf, -tanY), farRight = groundPoint(tilt - vhalf, tanY)
            var nearRight = groundPoint(tilt + vhalf, tanY), nearLeft = groundPoint(tilt + vhalf, -tanY)
            c.beginPath()
            c.moveTo(farLeft[0], farLeft[1]); c.lineTo(farRight[0], farRight[1])
            c.lineTo(nearRight[0], nearRight[1]); c.lineTo(nearLeft[0], nearLeft[1]); c.closePath()
            c.fillStyle = "rgba(58,155,220,0.16)"; c.fill()
            c.strokeStyle = "#3A9BDC"; c.lineWidth = 1.5; c.stroke()
            c.fillStyle = "#9fd0f2"
            c.fillText("kameranın yerde gördüğü alan", Math.max(8, (farLeft[0] + farRight[0]) / 2 - 80), Math.max(16, farLeft[1] + 18))
            }

            // the wanted distance
            c.setLineDash([5, 5]); c.strokeStyle = "#d070d0"; c.lineWidth = 1.2
            c.beginPath(); c.arc(ox, oy, Theme.wantedDistance * m, Math.PI * 1.3, Math.PI * 1.7); c.stroke()
            c.setLineDash([])

            // the drone
            c.strokeStyle = "white"; c.lineWidth = 2
            for (var i = 0; i < 4; i++) {
                var a2 = Math.PI / 4 + i * Math.PI / 2
                c.beginPath(); c.arc(ox + Math.cos(a2) * 11, oy + Math.sin(a2) * 11, 6, 0, 2 * Math.PI); c.stroke()
            }
            c.fillStyle = Theme.textSecondary
            c.fillText("dron · " + Theme.num(hy, 1) + " m yükseklikte", ox + 24, oy + 5)

            // the person
            if (p.personSeen) {
                var n = point(p.personAhead, p.personRight)
                var outside = n[0] < 8 || n[0] > w - 8 || n[1] < 8 || n[1] > h - 8
                n = [Math.max(8, Math.min(w - 8, n[0])), Math.max(8, Math.min(h - 8, n[1]))]   // outside: at the edge
                c.strokeStyle = "rgba(255,255,255,0.35)"; c.setLineDash([3, 4])
                c.beginPath(); c.moveTo(ox, oy); c.lineTo(n[0], n[1]); c.stroke(); c.setLineDash([])
                c.fillStyle = p.root.targetVisible ? "#00e04b" : "#f32836"
                c.beginPath(); c.arc(n[0], n[1], 7, 0, 2 * Math.PI); c.fill()
                c.strokeStyle = "#111"; c.lineWidth = 1.5; c.stroke()
                c.fillStyle = "white"
                var dist = Math.sqrt(p.personAhead * p.personAhead + p.personRight * p.personRight)
                var ang = Math.round(Math.atan2(p.personRight, p.personAhead) * 180 / Math.PI)
                c.fillText((p.root.sim ? "insan · " : "insan (tahmin) · ") + Theme.num(dist, 1) + " m · "
                           + Math.abs(ang) + "° " + (ang > 0 ? "sağda" : ang < 0 ? "solda" : "") + (outside ? " (görünüm dışında)" : ""),
                           Math.min(n[0] + 12, w - 260), Math.max(n[1] - 8, 14))
            } else {
                c.fillStyle = "#8c8c8c"
                c.fillText(p.root.sim ? "insan görünmüyor (Gazebo'da dron ya da insan yok)" : "insan: algılama yok", 10, 20)
            }
        }
    }
}
