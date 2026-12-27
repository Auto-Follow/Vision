// "Üstten görünüm": the drone at the bottom, its nose up; the ground the camera sees (from the height, the 35° tilt
// and the camera's angles), 10 m / 20 m rings, the wanted distance, and the person (sim: Gazebo's pose; real flight:
// the estimate, "tahmin"). Outside the view the person is marked at the edge. Drawn with Canvas (QtQuick.Shapes is not
// installed), only when a number changed, at most 30 times a second (spec 10). Sim: while sim_konum_paylas runs, the
// position it shares (what Follow Target follows, orange) against the ground truth position (m06 Adım 51; design §2.1
// "Konum kaynağı").
import QtQuick 2.15
import "."

Panel {
    id: p
    property var root
    property real zoom: 1.0      // + / − zoom
    heading: "Üstten görünüm"
    subtitle: fromRecord ? "dron altta, burnu yukarı · kayıttan · o uçuşun kaydı"
              : root.sim ? "dron altta, burnu yukarı" + (modeEstimateSeen ? " · modun tahmini ↔ ground truth" : "")
                         : "dron altta, burnu yukarı · insan: tahmin"
    buttons: [
        AfButton { text: "+"; implicitWidth: 26; implicitHeight: 24; onClicked: p.zoom = Math.min(3, p.zoom * 1.25) },
        AfButton { text: "−"; implicitWidth: 26; implicitHeight: 24; onClicked: p.zoom = Math.max(0.4, p.zoom / 1.25) }
    ]

    // a playback draws the recording's moment (root.sceneNow: the trial's ground truth, spec 14b); the live parts below
    // (shared position, the mode's estimate, the speed request) are not drawn then: they are not in the recording
    readonly property bool fromRecord: root.sceneFromRecord
    readonly property var sc: root.sceneNow
    property var live: scene     // the running sim's scene (a test gives its own)
    readonly property bool truth: root.sim || fromRecord
    // no height told (no sim, no drone connected, no position message yet): "—", and the ground the camera would see
    // from 9 m is drawn faint, as an example
    property bool altitudeKnown: truth ? sc.droneSeen : mavlink.connected && mavlink.qgc.altitude !== undefined && mavlink.qgc.altitude.has
    property real altitude: !altitudeKnown ? 9 : truth ? sc.droneHeight : mavlink.altitude
    // real flight: the estimate (the chain's direction turned level with PX4's attitude, flat ground; root.estimate)
    readonly property bool personSeen: truth ? sc.personSeen && sc.droneSeen : root.estimate.valid
    readonly property real personAhead: truth ? sc.ahead : (root.estimate.valid ? root.estimate.ahead : 0)
    readonly property real personRight: truth ? sc.rightM : (root.estimate.valid ? root.estimate.right : 0)
    // the position line (sim): the shared position and the ground truth position of the same message, in the drone's frame
    readonly property var position: root.positionInfo
    readonly property bool sharedSeen: root.sim && !fromRecord && live.droneSeen && position.status === "running" && position.output !== undefined
                                       && position.output !== null && position.output.position !== undefined && position.input !== undefined
                                       && position.input !== null && position.input.position !== undefined
    readonly property var shared: sharedSeen ? simBlocks.droneFrame(position.output.position[0], position.output.position[1],
                                                                    live.droneX, live.droneY, live.droneYaw) : null
    readonly property var truthAtShare: sharedSeen ? simBlocks.droneFrame(position.input.position[0], position.input.position[1],
                                                                          live.droneX, live.droneY, live.droneYaw) : null
    readonly property real sharedError: sharedSeen ? Math.sqrt(Math.pow(position.output.position[0] - position.input.position[0], 2)
                                                               + Math.pow(position.output.position[1] - position.input.position[1], 2)) : 0
    // the way the person still has to walk (sim, a route being walked): the points of the route file from the one they are
    // going to on, in the drone's frame. While they go to where the route begins no line is told: the whole way
    readonly property var routeMsg: root.simChips.length >= 0 ? simBlocks.messageOf("rota") : ({})
    readonly property string routeAsked: root.sim && !fromRecord && live.droneSeen && live.personSeen && routeMsg.output && routeMsg.output.route
                                         ? routeMsg.name || routeMsg.output.route : ""
    readonly property var routePoints: routeAsked !== "" ? scene.routePoints(routeAsked) : []
    readonly property int routeLine: routeAsked !== "" && routeMsg.output.line ? routeMsg.output.line : 0
    readonly property var wayLeft: routePoints.filter(function (q) { return q.line >= routeLine })
    // the flying mode's estimate of the person against the ground truth (design §4.9), from the PX4 bridge: the follow
    // mode's (target_est_ned) while AUTO FOLLOW flies, PX4's Follow Target estimator's (pos_est) while that flies
    readonly property var followMsg: root.followInfo
    readonly property var modeEstimate: root.sim && !fromRecord && live.droneSeen && followMsg.output !== undefined && followMsg.output !== null
                                        ? bridge.modeEstimateOf(followMsg, root.droneInfo, live.droneX, live.droneY) : ({})
    readonly property bool modeEstimateSeen: modeEstimate.x !== undefined
    readonly property var modePoint: modeEstimateSeen ? simBlocks.droneFrame(modeEstimate.x, modeEstimate.y, live.droneX, live.droneY,
                                                                             live.droneYaw) : null
    // … and his speed request (guidance.vel_cmd, north and east [m/s]) as an arrow from the drone, in its frame; not
    // while the bridge tells "stopped" (the sim paused, PX4 closed): the last request is not shown as live
    readonly property var modeCommand: modeEstimateSeen && modeEstimate.who === "AUTO FOLLOW" && followMsg.status !== "stopped"
                                       && followMsg.output.auto_follow.guidance && followMsg.output.auto_follow.guidance.vel_cmd ? followMsg.output.auto_follow.guidance.vel_cmd : null
    readonly property var commandPoint: modeCommand && modeCommand.length >= 2
                                        ? simBlocks.droneFrame(live.droneX + modeCommand[1], live.droneY + modeCommand[0], live.droneX,
                                                               live.droneY, live.droneYaw) : null
    readonly property string signature: [altitudeKnown, Math.round(altitude * 10), Math.round(personAhead * 10), Math.round(personRight * 10),
                                    modePoint ? Math.round(modePoint.ahead * 10) + ":" + Math.round(modePoint.right * 10) : "",
                                    commandPoint ? Math.round(commandPoint.ahead * 10) + ":" + Math.round(commandPoint.right * 10) : "",
                                    personSeen, root.sim, fromRecord, zoom, width, height, sharedSeen,
                                    wayLeft.length > 0 ? [routeAsked, routeLine, Math.round(live.droneX * 10), Math.round(live.droneY * 10), Math.round(live.droneYaw * 100)].join(":") : "",
                                    shared ? Math.round(shared.ahead * 10) + ":" + Math.round(shared.right * 10) : "",
                                    truthAtShare ? Math.round(truthAtShare.ahead * 10) + ":" + Math.round(truthAtShare.right * 10) : ""].join(",")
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
            // the texts: "put" writes one where it is told; "write" moves it up or down to the nearest free line when an
            // earlier text is there (the fixed ones come first; where no line is free it stays)
            var taken = [[ox - 17, oy - 4, 34], [ox - 17, oy + 12, 34]]   // [x, line, width]; first the drone's drawing
            function put(text, x, y) {
                taken.push([x, y, c.measureText(text).width])
                c.fillText(text, x, y)
            }
            function write(text, x, y) {
                var width = c.measureText(text).width
                function free(line) {
                    return line >= 14 && line <= h - 4 && !taken.some(function(o) {
                        return x < o[0] + o[2] && o[0] < x + width && Math.abs(line - o[1]) < 16 })
                }
                var line = y
                for (var step = 0; step <= 100 && !free(line); step += 4) line = free(y + step) ? y + step : y - step
                put(text, x, free(line) ? line : y)
            }

            // rings 10 / 20 m
            c.strokeStyle = "#444"; c.lineWidth = 1
            c.fillStyle = "#8c8c8c"; c.font = "14px Ubuntu"
            for (var r = 10; r <= 30; r += 10) {
                c.beginPath(); c.arc(ox, oy, r * m, Math.PI * 1.08, Math.PI * 1.92); c.stroke()
                put(r + " m", ox + 6, oy - r * m + 14)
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
                put("dron yerde: kameranın yerde gördüğü alan Takeoff'tan sonra çizilir", 10, h - 12)
            } else {
            var farLeft = groundPoint(tilt - vhalf, -tanY), farRight = groundPoint(tilt - vhalf, tanY)
            var nearRight = groundPoint(tilt + vhalf, tanY), nearLeft = groundPoint(tilt + vhalf, -tanY)
            c.beginPath()
            c.moveTo(farLeft[0], farLeft[1]); c.lineTo(farRight[0], farRight[1])
            c.lineTo(nearRight[0], nearRight[1]); c.lineTo(nearLeft[0], nearLeft[1]); c.closePath()
            c.fillStyle = p.altitudeKnown ? "rgba(58,155,220,0.16)" : "rgba(58,155,220,0.05)"; c.fill()
            c.strokeStyle = p.altitudeKnown ? "#3A9BDC" : "rgba(58,155,220,0.4)"; c.lineWidth = 1.5; c.stroke()
            // the area's name in its colour, in the corner below the drone (where the sentence above is on the ground): at the
            // near edge it lay over the rings' labels in a small window, and it would move with the height
            c.fillStyle = p.altitudeKnown ? "#9fd0f2" : "#8c8c8c"
            put(p.altitudeKnown ? "kameranın yerde gördüğü alan" : "örnek: kameranın 9 m'den gördüğü alan", 10, h - 12)
            }

            // the wanted distance
            c.setLineDash([5, 5]); c.strokeStyle = "#d070d0"; c.lineWidth = 1.2
            c.beginPath(); c.arc(ox, oy, Theme.wantedDistance * m, Math.PI * 1.3, Math.PI * 1.7); c.stroke()
            c.setLineDash([])

            // the way the person still has to walk, from where they are; a square where the route ends
            if (p.wayLeft.length > 0) {
                var here = point(p.live.ahead, p.live.rightM), way = here
                c.strokeStyle = "rgba(255,255,255,0.55)"; c.lineWidth = 1.5
                c.beginPath(); c.moveTo(here[0], here[1])
                p.wayLeft.forEach(function (q) {
                    var f = simBlocks.droneFrame(q.x, q.y, p.live.droneX, p.live.droneY, p.live.droneYaw)
                    way = point(f.ahead, f.right)
                    c.lineTo(way[0], way[1])
                })
                c.stroke()
                c.fillStyle = "#cfcfcf"
                c.fillRect(way[0] - 4, way[1] - 4, 8, 8)
                if (h >= 320 && way[0] > 8 && way[0] < w - 90 && way[1] > 14 && way[1] < h - 60) write("rotanın sonu", way[0] + 8, way[1] + 4)
            }

            // the drone
            c.strokeStyle = "white"; c.lineWidth = 2
            for (var i = 0; i < 4; i++) {
                var a2 = Math.PI / 4 + i * Math.PI / 2
                c.beginPath(); c.arc(ox + Math.cos(a2) * 11, oy + Math.sin(a2) * 11, 6, 0, 2 * Math.PI); c.stroke()
            }
            c.fillStyle = Theme.textSecondary
            put("dron · Altitude " + (p.altitudeKnown ? Theme.num(hy, 1) + " m" : "—"), ox + 24, oy + 5)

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
                var personText = (p.root.sim ? "insan · " : "insan (tahmin) · ") + Theme.num(dist, 1) + " m · "
                        + Math.abs(ang) + "° " + (ang > 0 ? "sağda" : ang < 0 ? "solda" : "") + (outside ? " (görünüm dışında)" : "")
                write(personText, Math.max(8, Math.min(n[0] + 12, w - c.measureText(personText).width - 8)), Math.max(n[1] - 8, 14))
            } else {
                c.fillStyle = "#8c8c8c"
                write(p.fromRecord ? "insan görünmüyor (kayıtta dron ya da insan yok)"
                           : p.root.sim ? "insan görünmüyor (Gazebo'da dron ya da insan yok)" : "insan: algılama yok", 10, 20)
            }

            // The follow mode's speed request: an orange arrow from the drone, as long as 2 s of flight at that speed
            if (p.commandPoint) {
                var cmdSpeed = Math.sqrt(p.commandPoint.ahead * p.commandPoint.ahead + p.commandPoint.right * p.commandPoint.right)
                if (cmdSpeed > 0.05) {
                    var tip = point(p.commandPoint.ahead * 2, p.commandPoint.right * 2)
                    var ux = (tip[0] - ox) / (cmdSpeed * 2 * m), uy = (tip[1] - oy) / (cmdSpeed * 2 * m)
                    c.strokeStyle = "#e8833a"; c.fillStyle = "#e8833a"; c.lineWidth = 2.5
                    c.beginPath(); c.moveTo(ox + ux * 16, oy + uy * 16); c.lineTo(tip[0], tip[1]); c.stroke()
                    c.beginPath(); c.moveTo(tip[0] + ux * 9, tip[1] + uy * 9)
                    c.lineTo(tip[0] - uy * 5, tip[1] + ux * 5); c.lineTo(tip[0] + uy * 5, tip[1] - ux * 5); c.closePath(); c.fill()
                    c.fillStyle = "#f0a86a"
                    var cmdText = "hız isteği " + Theme.num(cmdSpeed, 1) + " m/s"
                    if (h >= 320) write(cmdText, Math.max(8, Math.min(tip[0] + 10, w - c.measureText(cmdText).width - 8)), tip[1] + 4)
                }
            }

            // The follow mode's estimate: an orange cross, its distance beside it (the person's dot is the ground
            // truth)
            if (p.modeEstimateSeen) {
                var e = [Math.max(8, Math.min(w - 8, point(p.modePoint.ahead, p.modePoint.right)[0])),
                         Math.max(8, Math.min(h - 8, point(p.modePoint.ahead, p.modePoint.right)[1]))]
                c.strokeStyle = "#e8833a"; c.lineWidth = 3
                c.beginPath(); c.moveTo(e[0] - 7, e[1] - 7); c.lineTo(e[0] + 7, e[1] + 7); c.moveTo(e[0] + 7, e[1] - 7); c.lineTo(e[0] - 7, e[1] + 7); c.stroke()
                var estimateRange = Math.sqrt(p.modePoint.ahead * p.modePoint.ahead + p.modePoint.right * p.modePoint.right)
                var who = p.modeEstimate.who === "Follow Target" ? "Follow Target'ın tahmini " : "modun tahmini "
                var words = [who + Theme.num(estimateRange, 1) + " m ↔ ◆ " + Theme.num(p.live.groundDistance, 1) + " m",
                             "tahmin " + Theme.num(estimateRange, 1) + " m"]
                var ex = -1, word = words[1]
                for (var q = 0; q < words.length && ex < 0; q++) {
                    var ww = c.measureText(words[q]).width
                    if (e[0] - 12 - ww >= 8) { ex = e[0] - 12 - ww; word = words[q] }
                    else if (q === words.length - 1) { ex = Math.min(e[0] + 12, w - ww - 8); word = words[q] }
                }
                c.fillStyle = "#f0a86a"
                if (h >= 320) write(word, ex, e[1] + 16)   // below: the person's label is above its dot
                if (p.modeEstimate.assumed && h >= 320) {
                    c.fillStyle = "#8c8c8c"
                    write("modun tahmini: PX4'ün yerel ekseni Gazebo'nun (0, 0)'ı varsayıldı", 10, 18)
                }
            }

            // the shared position (sim_konum_paylas, orange) and the ground truth position of the same moment (purple ring)
            if (p.sharedSeen) {
                function inside(q) { return [Math.max(8, Math.min(w - 8, q[0])), Math.max(8, Math.min(h - 8, q[1]))] }
                var s = inside(point(p.shared.ahead, p.shared.right)), t = inside(point(p.truthAtShare.ahead, p.truthAtShare.right))
                c.strokeStyle = "#e8833a"; c.lineWidth = 1.5; c.setLineDash([4, 3])
                c.beginPath(); c.moveTo(t[0], t[1]); c.lineTo(s[0], s[1]); c.stroke(); c.setLineDash([])
                c.strokeStyle = "#c58cff"; c.lineWidth = 2
                c.beginPath(); c.arc(t[0], t[1], 10, 0, 2 * Math.PI); c.stroke()
                c.fillStyle = "#e8833a"
                c.beginPath(); c.moveTo(s[0], s[1] - 8); c.lineTo(s[0] + 7, s[1]); c.lineTo(s[0], s[1] + 8); c.lineTo(s[0] - 7, s[1]); c.closePath(); c.fill()
                // the label beside the marker: the long words if they fit on its left (the rings' labels are on the right
                // of the centre line), else the short ones on whichever side has room
                var metres = Theme.num(p.sharedError, 1) + " m"
                var labels = ["paylaşılan konum ↔ ◆ ground truth " + metres, "paylaşılan ↔ ◆ " + metres]
                var lx = -1, label = labels[1]
                for (var k = 0; k < labels.length && lx < 0; k++) {
                    var lw = c.measureText(labels[k]).width
                    if (s[0] - 14 - lw >= 8) { lx = s[0] - 14 - lw; label = labels[k] }
                    else if (k === labels.length - 1) { lx = Math.min(s[0] + 14, w - lw - 8); label = labels[k] }
                }
                c.fillStyle = "#f0a86a"
                if (h >= 320) write(label, lx, Math.min(h - 8, s[1] + 4))   // a small view keeps only the marks
            }
        }
    }
}
