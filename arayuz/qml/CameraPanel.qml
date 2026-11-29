// "Dronun kamerası": the newest camera frame (CameraItem, one texture), with two switches that start off:
// "Yardımcı çizgiler" (distance arcs on the ground, the picture's centre) and "Modelin gördüğü" (the boxes of the
// Vision chain's status, read generally: the chosen one green, the others yellow, with their confidence). No box is
// drawn around the person by default (Ahmet's earlier request). The badge says how much of the person is in the
// picture: in the sim from sim_kutu_paylas (KADRAJDA / KISMEN / KAYIP and the edge it left by), in real flight from
// the detection (ALGILANDI · %güven / YOK). With no picture the panel says so and never shows an old frame as live.
import QtQuick 2.15
import QtQuick.Controls 2.15
import AutoFollow 1.0
import "."

Panel {
    id: p
    property var root
    property bool showGuides: false
    property bool showBoxes: false
    property bool newestFrame: false   // "En yeni kare": no matching, the newest frame without the chain's boxes
    // frame matching (design §5.2): while boxes of the chain are drawn, the frame they belong to is shown
    readonly property bool wantsMatch: (showBoxes || boxesOfBlock) && vision.live && !newestFrame
    onWantsMatchChanged: camera.setMatching(wantsMatch)

    // where the picture should come from, said when it does not come
    readonly property string sourceText: root.sim ? "Gazebo kamerası (" + settings.droneModel + ")"
                                                  : "Pi'den H.264, UDP " + settings.realVideoPort + " (aktarım m24'te)"
    heading: "Dronun kamerası"
    subtitle: root.replaying ? "kayıttan · " + (root.replay.deneme || "") + " · kare " + (root.replayFrame + 1).toLocaleString(Qt.locale("tr_TR"), "f", 0)
                               + " / " + Number(root.replay.toplam || 0).toLocaleString(Qt.locale("tr_TR"), "f", 0) + " · sim "
                               + Theme.num(root.replay.t || 0, 1) + " sn" + (replayVideo.error !== "" ? " · " + replayVideo.error : "")
            : camera.live ? (camera.path === "gz" ? "Gazebo" : camera.path) + " · 35° aşağı · " + camera.frameWidth + " × "
                            + camera.frameHeight + " · " + Theme.num(camera.frameRate, 0) + " FPS" + matchText
                          : camera.hasSample ? "örnek kare (yalnız ekran dışı sınama) · görüntü gelmiyor: " + sourceText
                          : "görüntü gelmiyor: " + sourceText
    readonly property string matchText: camera.matching ? " · kutularla aynı an (" + Math.round(camera.matchGapMs) + " ms fark)" : ""
    bodyMargin: 8

    buttons: [
        AfButton { objectName: "camera_newest"; text: "En yeni kare"; chosen: p.newestFrame; fontSize: 12; implicitHeight: 24
                   visible: vision.live && (p.showBoxes || p.boxesOfBlock)
                   tip: "Gecikmesiz en yeni kare, zincirin kutuları olmadan (kapalıyken kutular kendi karelerine çizilir: ~60 ms geride)"
                   onClicked: p.newestFrame = !p.newestFrame },
        AfButton { objectName: "camera_guides"; text: "Yardımcı çizgiler"; chosen: p.showGuides; fontSize: 12; implicitHeight: 24
                   tip: "Yerdeki uzaklık yayları ve görüntünün ortası"; onClicked: p.showGuides = !p.showGuides },
        AfButton { objectName: "camera_boxes"; text: "Modelin gördüğü"; chosen: p.showBoxes; fontSize: 12; implicitHeight: 24
                   tip: "Vision zincirinin bulduğu kutular (durum paketlerinden)"; onClicked: p.showBoxes = !p.showBoxes }
    ]

    CameraItem {
        id: video
        anchors { fill: parent; bottomMargin: replayBar.visible ? replayBar.height + 6 : 0 }
    }

    // a playback's time line under the picture (spec 8b; in the Uçuş view, as Mission Planner plays a log in DATA)
    ReplayBar {
        id: replayBar
        objectName: "replay_bar"
        root: p.root
        visible: p.root.replaying
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
    }

    // the picture's place inside the item (black bars around it)
    readonly property rect area: video.imageArea

    // no picture and no labelled sample: a dark area and where the picture should come from
    Text {
        objectName: "camera_no_picture"
        visible: !camera.live && !camera.hasSample
        anchors.centerIn: parent
        width: parent.width - 40
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        text: "Görüntü gelmiyor: " + p.sourceText
        color: Theme.textSecondary
        font.pixelSize: 15
    }

    // "Yardımcı çizgiler": rings on flat ground at 10, 20, 30 m around the drone, seen through the camera (35° down,
    // the camera's angles; Theme), and the picture's centre
    readonly property real guideHeight: root.sim ? (scene.droneSeen ? scene.droneHeight : 0) : (mavlink.connected ? mavlink.altitude : 0)
    Canvas {
        id: guides
        objectName: "camera_guides_layer"
        visible: p.showGuides
        x: p.area.x; y: p.area.y; width: p.area.width; height: p.area.height
        renderStrategy: Canvas.Cooperative
        readonly property string signature: [Math.round(p.guideHeight * 10), width, height, visible].join(",")
        onSignatureChanged: if (visible) requestPaint()
        onPaint: {
            var c = getContext("2d")
            c.reset()
            var w = width, h = height
            var f = (w / 2) / Math.tan(Theme.hfov / 2 * Math.PI / 180)   // [px] focal length of the shown picture
            var tilt = Theme.cameraTilt * Math.PI / 180
            var hy = p.guideHeight
            c.lineWidth = 1.5
            c.font = "12px Ubuntu"
            if (hy > 1.0) {
                for (var r = 10; r <= 30; r += 10) {
                    c.strokeStyle = "rgba(255,255,255,0.55)"
                    c.beginPath()
                    var started = false, label = null
                    for (var deg = -60; deg <= 60; deg += 2) {
                        var a = deg * Math.PI / 180
                        var ahead = r * Math.cos(a), right = r * Math.sin(a)
                        var zc = ahead * Math.cos(tilt) + hy * Math.sin(tilt)      // forward of the camera
                        var yc = -ahead * Math.sin(tilt) + hy * Math.cos(tilt)     // down in the picture
                        if (zc < 0.5) { started = false; continue }
                        var u = w / 2 + f * right / zc, v = h / 2 + f * yc / zc
                        if (started) c.lineTo(u, v); else { c.moveTo(u, v); started = true }
                        if (deg === 0 && v > 10 && v < h - 4) label = [u + 6, v - 4]
                    }
                    c.stroke()
                    if (label) { c.fillStyle = "rgba(255,255,255,0.85)"; c.fillText(r + " m", label[0], label[1]) }
                }
            } else {
                c.fillStyle = "rgba(255,255,255,0.8)"
                c.fillText("uzaklık yayları: dronun yüksekliği bilinince (havada) çizilir", 10, 20)
            }
            c.strokeStyle = "rgba(255,255,255,0.8)"; c.lineWidth = 2
            c.beginPath(); c.moveTo(w / 2 - 12, h / 2); c.lineTo(w / 2 + 12, h / 2); c.stroke()
            c.beginPath(); c.moveTo(w / 2, h / 2 - 12); c.lineTo(w / 2, h / 2 + 12); c.stroke()
        }
    }

    // a block's details are open: only that block's output is drawn (open blocks, design §4.3)
    readonly property bool blockView: root.isShown("blocks")
    readonly property string blockSlot: root.selectedBlock
    readonly property bool boxesOfBlock: blockView && (blockSlot === "algilayici" || blockSlot === "hedef_secici")

    // "Modelin gördüğü": the boxes of the newest status, from full-size pixels to the picture's place (ViewGeometry)
    Item {
        id: boxes
        objectName: "camera_boxes_layer"
        visible: (p.showBoxes || p.boxesOfBlock) && !p.newestFrame
        anchors.fill: parent
        Repeater {
            model: vision.live ? vision.boxes : []
            Rectangle {
                readonly property rect r: geometry.boxInView(modelData, p.root.frameW, p.root.frameH, p.area)
                objectName: "camera_box_" + index
                x: r.x; y: r.y; width: r.width; height: r.height
                color: "transparent"
                border.width: 2
                // İnsanı bul's view: every box alike (what the detector found); otherwise the chosen one green
                border.color: p.blockView && p.blockSlot === "algilayici" ? "#ffd34d" : index === vision.selected ? Theme.good : "#ffd34d"
                Text {
                    y: -18
                    text: (index === vision.selected ? "seçilen · " : "") + "%" + Math.round(modelData[4] * 100)
                    color: "white"; font.pixelSize: 11; font.bold: true
                    style: Text.Outline; styleColor: "black"
                }
            }
        }
        Text {
            visible: !vision.live
            x: p.area.x + 10; y: p.area.y + 10
            text: "Modelin gördüğü: Vision zincirinden durum gelmiyor (port " + vision.port + ")"
            color: "white"; font.pixelSize: 12
            style: Text.Outline; styleColor: "black"
        }
    }

    // the ground truth box (sim_kutu_paylas), purple and dashed, under İnsanı bul's and Hedefi seç's output, and alone when
    // the Ground truth block's card is open
    Canvas {
        id: truthBox
        objectName: "camera_truth_box"
        visible: (p.boxesOfBlock || (p.blockView && p.blockSlot === "ground_truth")) && p.root.sim && scene.boxLive && scene.box.length >= 4
        anchors.fill: parent
        renderStrategy: Canvas.Cooperative
        readonly property rect r: visible ? geometry.boxInView(scene.box, p.root.frameW, p.root.frameH, p.area) : Qt.rect(0, 0, 0, 0)
        onRChanged: requestPaint()
        onVisibleChanged: requestPaint()
        onPaint: {
            var c = getContext("2d")
            c.reset()
            if (!visible) return
            c.strokeStyle = "#c58cff"; c.lineWidth = 2; c.setLineDash([6, 4])
            c.strokeRect(r.x, r.y, r.width, r.height)
            c.fillStyle = "#c58cff"; c.font = "bold 11px Ubuntu"
            c.fillText("◆ ground truth", r.x, r.y + r.height + 14)
        }
    }
    // Pikselden yön's input: the point it turned into a direction
    Text {
        objectName: "camera_uv_cross"
        readonly property var uv: p.blockView && p.blockSlot === "pikselden_yon" && p.root.blockInfo.input ? p.root.blockInfo.input.uv : undefined
        visible: uv !== undefined && uv !== null
        text: "+"
        color: Theme.good
        font.pixelSize: 34
        font.bold: true
        style: Text.Outline; styleColor: "black"
        x: visible ? p.area.x + uv[0] / p.root.frameW * p.area.width - width / 2 : 0
        y: visible ? p.area.y + uv[1] / p.root.frameH * p.area.height - height / 2 : 0
    }
    // what the camera shows now
    Rectangle {
        visible: p.blockView
        anchors { left: parent.left; bottom: video.bottom; margins: 10; bottomMargin: 44 }
        width: blockText.implicitWidth + 16
        height: 22
        radius: 2
        color: "#d0141414"
        border.color: Theme.accent
        Text {
            id: blockText
            anchors.centerIn: parent
            readonly property bool simOnlyBox: simBlocks.isSimSlotOf(p.blockSlot) && p.blockSlot !== "ground_truth"
            text: simOnlyBox ? "Kamerada: dronun görüntüsü · " + (p.root.boxOf(p.blockSlot) ? p.root.boxOf(p.blockSlot).name : p.blockSlot)
                               + " kutusunun kamerada çizilecek çıktısı yok"
                  : "Kamerada: " + (pipeline.slotNameOf(p.blockSlot) || (p.root.boxOf(p.blockSlot) ? p.root.boxOf(p.blockSlot).name : p.blockSlot))
                    + " bloğunun çıktısı"
                    + ((p.boxesOfBlock || p.blockSlot === "ground_truth") && p.root.sim ? " · ◆ mor kesik: ground truth" : "")
            color: Theme.textPrimary
            font.pixelSize: 12
        }
    }

    // never let a fixed picture pass for a live one (off-screen tests only)
    Rectangle {
        objectName: "camera_sample_label"
        visible: !camera.live && camera.hasSample
        x: p.area.x + 10
        y: p.area.y + p.area.height - height - 10
        width: sampleText.implicitWidth + 16
        height: 24
        radius: 2
        color: "#d0141414"
        border.color: Theme.warn
        Text { id: sampleText; anchors.centerIn: parent; text: "ÖRNEK KARE · canlı değil"; color: "#ffcf8a"; font.pixelSize: 12; font.bold: true }
    }

    // the badge
    readonly property string badgeState: root.sim || root.replaying ? (root.simBadge ? root.simBadge.state : "")
                                                  : (vision.live ? (vision.targetSeen ? "ALGILANDI" : "YOK") : "")
    readonly property string badgeEdge: (root.sim || root.replaying) && root.simBadge ? root.simBadge.edge : ""
    readonly property var edgeWords: ({ "sol": "← solda çıktı", "sağ": "sağda çıktı →", "üst": "↑ üstte çıktı",
                                        "alt": "↓ altta çıktı", "arka": "kameranın arkasında" })
    Rectangle {
        id: badge
        objectName: "camera_badge"
        visible: p.badgeState !== ""
        readonly property color tone: p.badgeState === "KADRAJDA" || p.badgeState === "ALGILANDI" ? Theme.good
                                      : p.badgeState === "KISMEN" ? Theme.warn : Theme.bad
        // top left of the picture: at the top middle it covered a person at the upper edge
        x: p.area.x + 10
        y: p.area.y + 10
        width: badgeText.implicitWidth + 28
        height: 30
        radius: 3
        color: "#d0141414"
        border.width: 2
        border.color: tone
        Text {
            id: badgeText
            anchors.centerIn: parent
            text: p.badgeState === "ALGILANDI" ? "✓  ALGILANDI · %" + Math.round(vision.bestConfidence * 100)
                  : p.badgeState === "KADRAJDA" ? "✓  KADRAJDA"
                  : p.badgeState === "KISMEN" ? "◐  KISMEN · %" + Math.round(p.root.simBadge.visible * 100)
                  : p.badgeState === "KAYIP" ? "✕  KAYIP" + (p.badgeEdge !== "" ? " · " + p.edgeWords[p.badgeEdge] : "")
                  : "✕  YOK"
            color: "white"
            font.pixelSize: 14
            font.bold: true
        }
    }
    // the arrow at the edge the person left by
    Text {
        objectName: "camera_exit_arrow"
        visible: p.badgeState === "KAYIP" && ["sol", "sağ", "üst", "alt"].indexOf(p.badgeEdge) >= 0
        text: p.badgeEdge === "sol" ? "◀" : p.badgeEdge === "sağ" ? "▶" : p.badgeEdge === "üst" ? "▲" : "▼"
        color: Theme.bad
        font.pixelSize: 34
        style: Text.Outline; styleColor: "black"
        x: p.badgeEdge === "sol" ? p.area.x + 8 : p.badgeEdge === "sağ" ? p.area.x + p.area.width - width - 8 : p.area.x + (p.area.width - width) / 2
        y: p.badgeEdge === "üst" ? p.area.y + 46 : p.badgeEdge === "alt" ? p.area.y + p.area.height - height - 8 : p.area.y + (p.area.height - height) / 2
    }
    // sim_kutu_paylas does not run: no badge, and say how it would come (spec 3.6)
    Rectangle {
        objectName: "camera_box_hint"
        visible: p.root.sim && !p.root.replaying && !scene.boxLive && scene.live
        x: p.area.x + 10
        y: p.area.y + 10
        width: hintText.implicitWidth + 20
        height: 26
        radius: 3
        color: "#d0141414"
        border.color: Theme.line
        Text { id: hintText; anchors.centerIn: parent; text: "sim_kutu_paylas çalışmıyor: kadraj rozeti yok"; color: Theme.textSecondary; font.pixelSize: 12 }
    }

    // bottom right: how old the picture is and how fast the window draws
    Rectangle {
        anchors { right: parent.right; bottom: video.bottom; margins: 10 }
        width: latency.implicitWidth + 16
        height: 22
        radius: 2
        color: "#c0141414"
        Text {
            id: latency
            anchors.centerIn: parent
            text: (camera.live && camera.simDelayMs >= 0 ? "gecikme " + Math.round(camera.simDelayMs) + " ms · " : "")
                  + (metrics.frameRate < 1 ? "arayüz boşta (çizecek değişiklik yok)" : "arayüz " + Math.round(metrics.frameRate) + " FPS")
            color: Theme.textSecondary
            font.pixelSize: 12
        }
    }

    // "Hız ölçümü" (Ctrl+D): the interface's own numbers of the last half second, like a game engine's stats overlay
    Rectangle {
        visible: p.root.isShown("metrics")
        anchors { right: parent.right; top: parent.top; margins: 10 }
        width: 300
        height: metricsColumn.implicitHeight + 16
        radius: 3
        color: "#e0141414"
        border.color: Theme.line
        Column {
            id: metricsColumn
            anchors { left: parent.left; top: parent.top; margins: 8 }
            spacing: 2
            Text { text: "Hız ölçümü (Ctrl+D) · son 0,5 sn"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 12 }
            Repeater {
                model: [
                    ["Ekran yenileme", Math.round(metrics.frameRate) + " FPS"],
                    ["Kare aralığı ortanca / en kötü", Theme.num(metrics.frameGapMedian, 1) + " / " + Theme.num(metrics.frameGapWorst, 1) + " ms"],
                    ["Bir karenin işi (ortanca)", Theme.num(metrics.frameWorkMedian, 2) + " ms"],
                    ["Pencere gecikmesi (en kötü)", Theme.num(metrics.windowLatencyWorst, 1) + " ms"],
                    ["Kamera karesi ekrana (ortanca)", camera.live ? Theme.num(metrics.cameraWaitMedian, 1) + " ms" : "—"],
                    ["Kamera FPS · atlanan kare", Theme.num(camera.frameRate, 1) + " FPS · " + camera.skipped],
                    ["İşlemci (bu program)", "%" + Math.round(metrics.cpuPercent)]
                ]
                Row {
                    Text { width: 190; text: modelData[0]; color: Theme.textSecondary; font.pixelSize: 12 }
                    Text { text: modelData[1]; color: Theme.textPrimary; font.pixelSize: 12; font.family: Theme.monoFont }
                }
            }
        }
    }
}
