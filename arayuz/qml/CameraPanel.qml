// "Dronun kamerası": the newest camera frame (CameraItem, one texture), with two switches that start off:
// "Yardımcı çizgiler" (distance arcs on the ground, the picture's centre) and "Modelin gördüğü" (the boxes of the
// Vision chain's status, read generally: the chosen one green, the others yellow, with their confidence). No box is
// drawn around the person by default. The badge says how much of the person is in the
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
    // Pikselden yön's cross and the two outputs of "A | B" (whatever card is open, "En yeni kare" or not) as well
    readonly property bool wantsMatch: vision.live && (split || ((showBoxes || boxesOfBlock || crossOfBlock) && !newestFrame))
    onWantsMatchChanged: camera.setMatching(wantsMatch)

    // where the picture should come from, said when it does not come
    readonly property string sourceText: root.sim ? "Gazebo kamerası (" + settings.droneModel + ")"
                                                  : "Pi'den H.264, UDP " + settings.realVideoPort + " (aktarım henüz yok)"
    heading: "Dronun kamerası"
    subtitle: root.replaying ? "kayıttan · " + (root.replay.deneme || "") + " · kare " + (root.replayFrame + 1).toLocaleString(Qt.locale("tr_TR"), "f", 0)
                               + " / " + Number(root.replay.toplam || 0).toLocaleString(Qt.locale("tr_TR"), "f", 0) + " · sim "
                               + Theme.num(root.replay.t || 0, 1) + " sn" + (replayVideo.error !== "" ? " · " + replayVideo.error : "")
                               + (root.replay.not ? " · " + root.replay.not : "")   // the chain's note (a short video)
            : camera.live ? liveSubtitle(camera, vision.frameRate)
                          : camera.hasSample ? "örnek kare (yalnız ekran dışı sınama) · görüntü gelmiyor: " + sourceText
                          : "görüntü gelmiyor: " + sourceText
    // the live camera's title (c: the camera, or the same values in a test: off screen the camera is never live;
    // statusRate: the chain's packets a second as they come, vision.frameRate). In frame matching the picture changes only
    // with the chain's packets: while it shows visibly fewer frames than come (c.shownSlow), both rates are said, the
    // shown one before the matching's gap so a narrow panel still shows it (a stuttering picture is not
    // hidden behind the camera's 30 FPS); while the chain keeps up, as before. The cause is said only as far as it is
    // known: the chain's packets come as slowly too (one a frame it processed) -> the chain; they come at the camera's
    // rate but fewer frames are shown -> the interface (packets read together, a frame drawn late)
    function liveSubtitle(c, statusRate) {
        var chainSlow = statusRate < c.slowBelow * c.frameRate
        return (c.path === "gz" ? "Gazebo" : c.path) + " · 35° aşağı · " + c.frameWidth + " × " + c.frameHeight + " · "
               + Theme.num(c.frameRate, 0) + " FPS"
               + (c.matching && c.shownSlow ? " geliyor · " + Theme.num(c.shownRate, 0) + " FPS gösteriliyor"
                                              + (chainSlow ? " (zincirin hızı)" : " (arayüz yetişemiyor)") : "")
               + (c.matching ? " · kutularla aynı an (" + Math.round(c.matchGapMs) + " ms fark)" : "")
    }
    bodyMargin: 8

    // a live comparison (the status's karsilastirma.son, Vision m12 §24b): "A | B" shows the same frame
    // twice, A's output on the left and B's on the right (spec 14d). Hedefi seç: the box each chose; Pikselden yön: where
    // each direction points in the picture, from the same chosen box. On when a comparison starts; × back to one frame.
    readonly property var liveCompare: {
        var c = root.comparison
        return c !== null && c.tur === "canli" && root.comparing && (c.yuva === "hedef_secici" || c.yuva === "pikselden_yon") ? c : null
    }
    property bool splitWanted: true
    onLiveCompareChanged: if (liveCompare === null) splitWanted = true   // the next comparison starts side by side again
    readonly property bool split: liveCompare !== null && splitWanted && (camera.live || camera.hasSample)
    readonly property var son: liveCompare !== null && liveCompare.son ? liveCompare.son : null
    // what the boxes, the cross and "A | B" draw. Live: the newest packet's (with frame matching the picture
    // is its frame). In a playback the packet comes before the video's frame is decoded: the result of the frame on the
    // screen ({}: none, nothing is drawn). root.replay is new with every packet, so this follows the packets and the
    // video's frames
    readonly property var played: (showBoxes || boxesOfBlock || crossOfBlock || split) && root.replay !== null
                                  ? vision.playedResult(replayVideo.shownFrame) : null
    readonly property var shownBoxes: played !== null ? (played.boxes || []) : vision.live ? vision.boxes : []
    readonly property int shownSelected: played === null ? vision.selected : played.selected !== undefined ? played.selected : -1

    buttons: [
        AfButton { objectName: "camera_ab"; text: "A | B"; chosen: p.split; fontSize: 14; implicitHeight: 24
                   visible: p.liveCompare !== null
                   tip: "Canlı karşılaştırma: aynı kare iki kez, solda A'nın, sağda B'nin çıktısı"
                   onClicked: p.splitWanted = !p.splitWanted },
        AfButton { objectName: "camera_newest"; text: "En yeni kare"; chosen: p.newestFrame; fontSize: 14; implicitHeight: 24
                   visible: vision.live && !p.split && (p.showBoxes || p.boxesOfBlock || p.crossOfBlock)
                   tip: "Gecikmesiz en yeni kare, zincirin kutuları olmadan (kapalıyken kutular kendi karelerine çizilir: ~60 ms geride)"
                   onClicked: p.newestFrame = !p.newestFrame },
        AfButton { objectName: "camera_guides"; text: "Yardımcı çizgiler"; chosen: p.showGuides; fontSize: 14; implicitHeight: 24
                   tip: "Yerdeki uzaklık yayları ve görüntünün ortası"; onClicked: p.showGuides = !p.showGuides },
        AfButton { objectName: "camera_boxes"; text: "Modelin gördüğü"; chosen: p.showBoxes; fontSize: 14; implicitHeight: 24
                   tip: "Vision zincirinin bulduğu kutular (durum paketlerinden)"; onClicked: p.showBoxes = !p.showBoxes },
        AfButton { objectName: "camera_save"; text: p.root.small ? "PNG" : "Kareyi kaydet"; fontSize: 14; implicitHeight: 24
                   enabled: camera.live || root.replaying || camera.hasSample
                   tip: "Görüntüyü çizimsiz PNG olarak kaydeder: " + root.shortPath(p.framesDir) + (root.replaying ? " (kayıttan: küçültülmüş hâli)" : "")
                   onClicked: camera.saveFrame(p.framesDir) }
    ]
    readonly property string framesDir: settings.recordsDir + "/kareler"
    Connections {
        target: camera
        function onFrameSaved(file, width, height, error) {
            root.logEvent(error !== "" ? "Kare kaydedilemedi: " + error : "Kare kaydedildi: " + root.shortPath(file) + " (" + width + " × " + height + ")", error !== "" ? 2 : 1)
        }
    }

    CameraItem {
        id: video
        split: p.split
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

    // the picture's place inside the item (black bars around it); the left copy, area2 the right one
    readonly property rect area: video.imageArea
    readonly property rect area2: video.secondArea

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
        font.pixelSize: 17
    }

    // "Yardımcı çizgiler": rings on flat ground at 10, 20, 30 m around the drone, seen through the camera (35° down,
    // the camera's angles; Theme), and the picture's centre
    readonly property real guideHeight: root.sim || root.sceneFromRecord ? (root.sceneNow.droneSeen ? root.sceneNow.droneHeight : 0) : (mavlink.connected ? mavlink.altitude : 0)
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
            c.font = "14px Ubuntu"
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
                c.fillText("uzaklık yayları dronun Altitude değeri gelince (havada) çizilir", 10, 20)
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
    readonly property bool crossOfBlock: blockView && blockSlot === "pikselden_yon"

    // a box's edges, 2 px inside its place on the picture as its border was; an edge the picture's edge cuts is left open
    // (ViewGeometry::boxOnPicture). The edges do not overlap: a half-transparent colour stays even at the corners
    component BoxEdges: Item {
        id: edges
        property var cut: ({})     // boxOnPicture's answer for the parent's box
        property color tone
        anchors.fill: parent
        readonly property real l: edges.cut.left === true ? 2 : 0
        readonly property real rr: edges.cut.right === true ? 2 : 0
        Rectangle { objectName: "camera_box_edge_top"; visible: edges.cut.top === true
                    x: edges.l; width: parent.width - edges.l - edges.rr; height: 2; color: edges.tone }
        Rectangle { objectName: "camera_box_edge_bottom"; visible: edges.cut.bottom === true
                    x: edges.l; y: parent.height - 2; width: parent.width - edges.l - edges.rr; height: 2; color: edges.tone }
        Rectangle { objectName: "camera_box_edge_left"; visible: edges.cut.left === true
                    width: 2; height: parent.height; color: edges.tone }
        Rectangle { objectName: "camera_box_edge_right"; visible: edges.cut.right === true
                    x: parent.width - 2; width: 2; height: parent.height; color: edges.tone }
    }

    // "Modelin gördüğü": the boxes of the newest status (in a playback of the frame on the screen), from full-size
    // pixels to the picture's place (ViewGeometry)
    Item {
        id: boxes
        objectName: "camera_boxes_layer"
        visible: (p.showBoxes || p.boxesOfBlock) && !p.newestFrame && !p.split
        anchors.fill: parent
        Repeater {
            // a count, not the array: the boxes stay and move (the array is new with every status, 30 a second: spec 14a)
            model: p.shownBoxes.length
            Item {
                id: chainBox
                readonly property var b: p.shownBoxes[index] || []
                readonly property var cut: geometry.boxOnPicture(b, p.root.frameW, p.root.frameH, p.area)
                readonly property rect r: cut.rect
                objectName: "camera_box_" + index
                visible: r.width > 0
                x: r.x; y: r.y; width: r.width; height: r.height
                BoxEdges {
                    cut: chainBox.cut
                    // İnsanı bul's view: every box alike (what the detector found); otherwise the chosen one green
                    tone: p.blockView && p.blockSlot === "algilayici" ? "#ffd34d" : index === p.shownSelected ? Theme.good : "#ffd34d"
                }
                Text {
                    objectName: "camera_box_label_" + index
                    readonly property point place: geometry.labelPlace(chainBox.r, implicitWidth, 18, p.area, false)
                    x: place.x - chainBox.r.x; y: place.y - chainBox.r.y
                    text: (index === p.shownSelected ? "seçilen · " : "") + "%" + Math.round(chainBox.b[4] * 100)
                    color: "white"; font.pixelSize: 13; font.bold: true
                    style: Text.Outline; styleColor: "black"
                }
            }
        }
        Text {
            visible: !vision.live
            x: p.area.x + 10; y: p.area.y + 10
            text: "Modelin gördüğü: Vision zincirinden durum gelmiyor (port " + vision.port + ")"
            color: "white"; font.pixelSize: 14
            style: Text.Outline; styleColor: "black"
        }
    }

    // the ground truth box (sim_kutu_paylas), purple and dashed, under İnsanı bul's and Hedefi seç's output, and alone when
    // the Ground truth block's card is open
    // in a playback the recording's box, never the live sim's; of the moment of the frame on the screen
    // (kamera_kareler.csv), not of the newest packet's; while the frame the chain's boxes belong to is shown
    // (frame matching), the box of that frame, not the newest one
    // kamera_kareler.csv's time is when the frame arrived; its picture is older by the trial's stream delay, which the
    // chain's status tells (the card's; 0 or none: the frame's own time)
    readonly property real replayDelay: p.root.replay !== null && p.root.replay.yayin_gecikmesi_ms > 0 ? p.root.replay.yayin_gecikmesi_ms / 1000 : 0  // [s]
    readonly property var truthBoxNow: p.root.replaying ? (timeline.ready ? recordedScene.boxAt(timeline.timeOf(replayVideo.shownFrame) - p.replayDelay) : [])
                                       : !p.root.sim || !scene.boxLive ? [] : camera.matching ? scene.boxAt(vision.frameTime) : scene.box
    readonly property bool truthShown: (p.boxesOfBlock || (p.blockView && p.blockSlot === "ground_truth")) && p.truthBoxNow.length >= 4 && !p.split
    Canvas {
        id: truthBox
        objectName: "camera_truth_box"
        visible: p.truthShown
        anchors.fill: parent
        renderStrategy: Canvas.Cooperative
        readonly property var cut: visible ? geometry.boxOnPicture(p.truthBoxNow, p.root.frameW, p.root.frameH, p.area) : ({})
        // painted again only when the box or its cut edges change: cut is new at every computation (the box comes again
        // with every message, 30 a second, at the same value while the person stands), a rect and a string signal only
        // a new value
        readonly property rect r: visible ? cut.rect : Qt.rect(0, 0, 0, 0)
        readonly property string drawnEdges: visible ? [cut.top, cut.bottom, cut.left, cut.right].join(",") : ""
        onRChanged: requestPaint()
        onDrawnEdgesChanged: requestPaint()
        onVisibleChanged: requestPaint()
        onPaint: {
            var c = getContext("2d")
            c.reset()
            if (!visible || r.width <= 0) return
            c.strokeStyle = "#c58cff"; c.lineWidth = 2; c.setLineDash([6, 4])
            if (cut.top && cut.bottom && cut.left && cut.right) {
                c.strokeRect(r.x, r.y, r.width, r.height)   // wholly on the picture: as before
            } else {                                        // the edges the picture cuts left open
                var x1 = r.x + r.width, y1 = r.y + r.height
                c.beginPath()
                if (cut.top) { c.moveTo(r.x, r.y); c.lineTo(x1, r.y) }
                if (cut.bottom) { c.moveTo(r.x, y1); c.lineTo(x1, y1) }
                if (cut.left) { c.moveTo(r.x, r.y); c.lineTo(r.x, y1) }
                if (cut.right) { c.moveTo(x1, r.y); c.lineTo(x1, y1) }
                c.stroke()
            }
            c.fillStyle = "#c58cff"; c.font = "bold 13px Ubuntu"
            var label = "◆ ground truth"
            var place = geometry.labelPlace(r, c.measureText(label).width, 18, p.area, true)
            c.fillText(label, place.x, place.y + 14)
        }
    }
    // Pikselden yön's input: the point it turned into a direction, with every status packet (the card's own lines stay
    // five a second: root.blockInfo); not on the newest frame, which is not the packet's
    Text {
        objectName: "camera_uv_cross"
        readonly property var uv: !p.crossOfBlock || p.split || p.newestFrame ? [] : p.played !== null ? (p.played.pixel || [])
                                  : vision.live ? vision.directionPixel : []
        visible: uv.length === 2
        text: "+"
        color: Theme.good
        font.pixelSize: 34
        font.bold: true
        style: Text.Outline; styleColor: "black"
        x: visible ? p.area.x + uv[0] / p.root.frameW * p.area.width - width / 2 : 0
        y: visible ? p.area.y + uv[1] / p.root.frameH * p.area.height - height / 2 : 0
    }
    // "A | B": each copy with its option's output; the last frame's difference over the gap
    component Half: Item {
        id: half
        property string side
        property rect area
        property string option
        property var box: null      // [u0, v0, u1, v1, confidence] full-size, or null
        property var point: null    // {valid, u, v} full-size: where the direction points, or null
        property bool chooser: false
        property color tone
        property real frameW: 1     // the full-size picture (an inline component does not see the panel's ids)
        property real frameH: 1
        // a file option by its file name (the chain says the whole path)
        readonly property string optionName: option.indexOf("/") >= 0 ? option.substring(option.lastIndexOf("/") + 1) : option
        // a direction outside the picture is marked at its edge, with which way it went
        readonly property bool pointShown: point !== null && point.valid === true
        readonly property real pu: pointShown ? point.u / frameW : 0.5
        readonly property real pv: pointShown ? point.v / frameH : 0.5
        readonly property bool outside: pointShown && (pu < 0 || pu > 1 || pv < 0 || pv > 1)
        anchors.fill: parent
        Rectangle {
            objectName: "camera_ab_label_" + half.side
            x: half.area.x + (half.area.width - width) / 2; y: half.area.y + 8
            width: Math.min(labelText.implicitWidth + 16, half.area.width - 16); height: 24; radius: 2
            color: "#d0141414"; border.color: half.tone; border.width: 2
            Text {
                id: labelText
                anchors.centerIn: parent
                width: Math.min(implicitWidth, parent.width - 12)
                elide: Text.ElideMiddle
                text: half.side + " · " + half.optionName
                color: "white"; font.pixelSize: 14; font.bold: true
            }
        }
        Item {
            id: halfBox
            readonly property var cut: geometry.boxOnPicture(half.box || [], half.frameW, half.frameH, half.area)
            readonly property rect r: cut.rect
            objectName: "camera_ab_box_" + half.side
            visible: half.box !== null && r.width > 0
            x: r.x; y: r.y; width: r.width; height: r.height
            BoxEdges { cut: halfBox.cut; tone: half.chooser ? half.tone : "#c0ffffff" }
        }
        Text {
            objectName: "camera_ab_none_" + half.side
            visible: half.chooser && half.box === null
            x: half.area.x + (half.area.width - width) / 2; y: half.area.y + 38
            text: "hedef seçilmedi"
            color: "white"; font.pixelSize: 14; style: Text.Outline; styleColor: "black"
        }
        Text {
            id: mark
            objectName: "camera_ab_point_" + half.side
            visible: half.pointShown
            text: "+"
            color: half.tone; font.pixelSize: 34; font.bold: true
            style: Text.Outline; styleColor: "black"
            x: half.area.x + Math.max(0.02, Math.min(0.98, half.pu)) * half.area.width - width / 2
            y: half.area.y + Math.max(0.14, Math.min(0.96, half.pv)) * half.area.height - height / 2  // under the label
        }
        Text {
            objectName: "camera_ab_outside_" + half.side
            visible: half.outside
            x: Math.max(half.area.x + 4, Math.min(half.area.x + half.area.width - width - 4, mark.x + mark.width / 2 - width / 2))
            y: half.pv < 0.5 ? mark.y + mark.height : mark.y - height
            text: (half.pv < 0 ? "↑ " : half.pv > 1 ? "↓ " : half.pu < 0 ? "← " : "→ ") + "yön resmin dışında"
            color: half.tone; font.pixelSize: 14; font.bold: true
            style: Text.Outline; styleColor: "black"
        }
    }
    Item {
        id: abLayer
        objectName: "camera_ab_layer"
        visible: p.split
        anchors.fill: parent
        readonly property bool chooser: p.liveCompare !== null && p.liveCompare.yuva === "hedef_secici"
        readonly property var boxesNow: p.shownBoxes
        readonly property int selectedNow: p.shownSelected
        readonly property var outputs: p.played !== null ? (p.played.compare || null) : p.son
        function boxAt(i) { return i !== null && i !== undefined && i >= 0 && i < boxesNow.length ? boxesNow[i] : null }
        function pointOf(d) { return d ? geometry.pixelOf(d, p.root.frameW, p.root.frameH, Theme.hfov, Theme.cameraTilt) : null }
        Half {
            side: "A"; area: p.area; option: p.liveCompare ? p.liveCompare.a : ""; tone: Theme.good; chooser: abLayer.chooser
            frameW: p.root.frameW; frameH: p.root.frameH
            box: !abLayer.outputs ? null : abLayer.boxAt(abLayer.chooser ? abLayer.outputs.a_kutu : abLayer.selectedNow)
            point: abLayer.chooser || !abLayer.outputs ? null : abLayer.pointOf(abLayer.outputs.a)
        }
        Half {
            side: "B"; area: p.area2; option: p.liveCompare ? p.liveCompare.b : ""; tone: "#5ab0ff"; chooser: abLayer.chooser
            frameW: p.root.frameW; frameH: p.root.frameH
            box: !abLayer.outputs ? null : abLayer.boxAt(abLayer.chooser ? abLayer.outputs.b_kutu : abLayer.selectedNow)
            point: abLayer.chooser || !abLayer.outputs ? null : abLayer.pointOf(abLayer.outputs.b)
        }
        Rectangle {
            objectName: "camera_ab_difference"
            anchors.horizontalCenter: parent.horizontalCenter
            y: p.area.y + p.area.height - height - 8
            width: differenceText.implicitWidth + 16; height: 24; radius: 2
            color: "#d0141414"; border.color: Theme.line
            Text {
                id: differenceText
                objectName: "camera_ab_difference_text"
                anchors.centerIn: parent
                readonly property var s: p.son || ({})
                function has(x) { return x !== undefined && x !== null }
                text: !p.son ? "karşılaştırma başlıyor: B'nin ilk karesi bekleniyor"
                      : "son kare: yön farkı " + (has(s.fark_deg) ? Theme.num(s.fark_deg, 1) + "°" : "—")
                        + (abLayer.chooser ? " · IoU " + (has(s.iou) ? Theme.num(s.iou, 2) : "—") + (s.ayni ? " · aynı kutu" : " · farklı kutu") : "")
                        + (has(s.hata) ? " · B'nin hatası: " + s.hata : "")
                color: Theme.textPrimary; font.pixelSize: 14
            }
        }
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
                    + (p.truthShown ? " · ◆ mor kesik: ground truth" + (p.root.replaying ? " (kayıttan)" : camera.matching ? " (aynı kare)" : "") : "")
            color: Theme.textPrimary
            font.pixelSize: 14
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
        Text { id: sampleText; anchors.centerIn: parent; text: "ÖRNEK KARE · canlı değil"; color: "#ffcf8a"; font.pixelSize: 14; font.bold: true }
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
            font.pixelSize: 15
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
        Text { id: hintText; anchors.centerIn: parent; text: "Ground truth yayını (sim_kutu_paylas) çalışmıyor: kadraj rozeti yok"; color: Theme.textSecondary; font.pixelSize: 14 }
    }

    // bottom right: how old the picture is and how fast the window draws. Only beside a live picture: with none, or in a
    // paused playback, there is little to draw and a low rate read as a slow interface (Ctrl+D always shows it)
    Rectangle {
        objectName: "camera_rate"
        visible: camera.live && !p.root.replaying
        anchors { right: parent.right; bottom: video.bottom; margins: 10 }
        width: latency.implicitWidth + 16
        height: 22
        radius: 2
        color: "#c0141414"
        Text {
            id: latency
            anchors.centerIn: parent
            text: (camera.simDelayMs >= 0 ? "gecikme " + Math.round(camera.simDelayMs) + " ms · " : "")
                  + (metrics.frameRate < 1 ? "arayüz boşta (çizecek değişiklik yok)" : "arayüz " + Math.round(metrics.frameRate) + " FPS")
            color: Theme.textSecondary
            font.pixelSize: 14
        }
    }

    // "Hız ölçümü" (Ctrl+D): the interface's own numbers of the last half second, like a game engine's stats overlay
    Rectangle {
        visible: p.root.isShown("metrics")
        anchors { right: parent.right; top: parent.top; margins: 10 }
        width: 360
        height: metricsColumn.implicitHeight + 16
        radius: 3
        color: "#e0141414"
        border.color: Theme.line
        Column {
            id: metricsColumn
            anchors { left: parent.left; top: parent.top; margins: 8 }
            spacing: 2
            Text { text: "Ölçüm katmanı (Ctrl+D) · son 0,5 sn"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 14 }
            Repeater {
                model: [
                    ["Ekran yenileme", Math.round(metrics.frameRate) + " FPS"],
                    ["Kare aralığı medyan / en kötü", Theme.num(metrics.frameGapMedian, 1) + " / " + Theme.num(metrics.frameGapWorst, 1) + " ms"],
                    ["Bir karenin işi (medyan)", Theme.num(metrics.frameWorkMedian, 2) + " ms"],
                    ["Pencere gecikmesi (en kötü)", Theme.num(metrics.windowLatencyWorst, 1) + " ms"],
                    ["Kamera karesi ekrana (medyan)", camera.live ? Theme.num(metrics.cameraWaitMedian, 1) + " ms" : "—"],
                    ["Kamera FPS · atlanan kare", Theme.num(camera.frameRate, 1) + " FPS · " + camera.skipped],
                    ["İşlemci (bu program)", "%" + Math.round(metrics.cpuPercent)]
                ]
                Row {
                    Text { width: 212; text: modelData[0]; color: Theme.textSecondary; font.pixelSize: 14 }
                    Text { text: modelData[1]; color: Theme.textPrimary; font.pixelSize: 14; font.family: Theme.monoFont }
                }
            }
        }
    }
}
