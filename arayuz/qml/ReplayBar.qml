// The time line of a playback (spec 8b; Vision m12 §21), under the camera's picture: ▶ ❚❚ ▸| (one frame), the
// speed (real time · frame by frame), the route's sections, the flight's losses (orange: visible share under 0.5),
// mode changes (blue), and after a comparison the frames B missed and A found (red). A click or a drag let go goes to
// that moment (seek t), a red mark to its frame (seek kare_no); "Oynatmayı bitir" stops the chain (SIGINT).
// The positions come from the chain's status (oynatma.t, kare_no); nothing here waits for a file.
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Rectangle {
    id: b
    property var root
    readonly property var r: root.replay || ({})
    // a trial without its CSVs has no times of its own: the chain's t_bas / t_son, not 0
    readonly property bool ownTimes: timeline.ready && timeline.tEnd > timeline.tStart
    readonly property double t0: ownTimes ? timeline.tStart : (r.t_bas || 0)
    readonly property double t1: ownTimes ? timeline.tEnd : (r.t_son || t0 + 1)
    readonly property double span: Math.max(0.001, t1 - t0)
    readonly property bool playing: r.durum === "oynuyor"
    readonly property bool realTime: r.hiz === "gercek"
    property double dragT: -1           // while the cursor is dragged: where it would go
    // a file of the trial is missing. With no sections the empty strip says so; with
    // sections (from olaylar.txt) a line of its own between the buttons and the track says it
    readonly property bool missingFile: timeline.ready && timeline.problem !== ""
    // ... and a video that lacks frames (its picture may lag) always has that line
    readonly property string lateVideo: root.replayVideoWarning !== "" ? root.replayVideoWarning + ". " + root.lateVideoText : ""
    readonly property bool problemLine: missingFile && timeline.sections.length > 0 || lateVideo !== ""
    height: problemLine ? 92 : 76
    color: Theme.card
    radius: 3
    border.color: Theme.line

    function xOf(t, w) { return Math.max(0, Math.min(w, (t - t0) / span * w)) }
    function clock(t) {
        var s = Math.max(0, t - t0)
        return Math.floor(s / 60) + ":" + ("0" + Math.floor(s % 60)).slice(-2)
    }

    Row {
        id: controls
        x: 8; y: 6
        spacing: 6
        AfButton {
            objectName: "replay_play"
            text: b.playing ? "❚❚" : "▶"
            implicitWidth: 40; implicitHeight: 26
            leftPadding: 4; rightPadding: 4
            primary: !b.playing
            tip: b.playing ? "Duraklat" : b.r.durum === "bitti" ? "Baştan oynat" : "Oynat"
            onClicked: b.playing ? b.root.replayPause() : b.root.replayPlay()
        }
        AfButton {
            objectName: "replay_step"
            text: "▸|"
            implicitWidth: 40; implicitHeight: 26
            enabled: !b.playing
            tip: "Bir sonraki kare (duraklatılmışken)"
            onClicked: b.root.replayStep()
        }
        Row {
            spacing: 0
            Repeater {
                model: [{ real: true, t: "Gerçek zaman" }, { real: false, t: "Kare kare" }]
                AfButton {
                    objectName: modelData.real ? "replay_speed_real" : "replay_speed_frames"
                    text: modelData.t
                    fontSize: 14; implicitHeight: 26
                    chosen: b.realTime === modelData.real
                    tip: modelData.real ? "Kaydın kendi hızında; yetişilemeyen kareler atlanır" : "Her kare işlenir (yavaş olabilir, hiçbir kare atlanmaz)"
                    onClicked: b.root.replaySpeed(modelData.real)
                }
            }
        }
        AfButton {
            objectName: "replay_prev_mark"
            visible: timeline.marks.length > 0
            text: "◀ önceki fark"
            fontSize: 14; implicitHeight: 26
            tip: "B'nin kaçırıp A'nın bulduğu bir önceki kare"
            onClicked: b.root.replaySeekFrame(timeline.markNear(b.root.replayFrame, -1))
        }
        AfButton {
            objectName: "replay_next_mark"
            visible: timeline.marks.length > 0
            text: "sonraki fark ▶"
            fontSize: 14; implicitHeight: 26
            tip: "B'nin kaçırıp A'nın bulduğu bir sonraki kare"
            onClicked: b.root.replaySeekFrame(timeline.markNear(b.root.replayFrame, 1))
        }
        Text {
            objectName: "replay_where"
            anchors.verticalCenter: parent.verticalCenter
            leftPadding: 6
            text: (b.r.durum === "oynuyor" ? "oynuyor" : b.r.durum === "bitti" ? "bitti" : "duraklatıldı")
                  + " · " + b.clock(b.dragT >= 0 ? b.dragT : (b.r.t || b.t0)) + " / " + b.clock(b.t1)
                  + (b.r.atlanan > 0 ? " · atlanan " + b.r.atlanan : "")
                  + (b.root.replayValues.section ? " · bölüm " + b.root.replayValues.section : "")
            color: Theme.textSecondary
            font.pixelSize: 14
        }
    }
    AfButton {
        objectName: "replay_end"
        anchors { right: parent.right; rightMargin: 8; top: parent.top; topMargin: 6 }
        text: "Oynatmayı bitir"
        fontSize: 14; implicitHeight: 26
        danger: true
        tip: "Oynatan zinciri durdurur (Ctrl+C, SIGINT); kamera canlıya döner"
        onClicked: b.root.endReplay()
    }

    // why a strip is empty or thin: in the empty section strip, else on its own line above the track
    Text {
        objectName: "replay_problem"
        visible: b.missingFile || b.lateVideo !== ""
        x: b.problemLine ? 8 : track.x + 4
        y: b.problemLine ? controls.y + 29 : track.y + (18 - height) / 2
        width: b.problemLine ? b.width - 16 : track.width - 8
        z: 4
        text: [b.missingFile ? "denemede eksik: " + timeline.problem + (timeline.sections.length === 0 ? " (bölüm, kayıp ve mod şeritleri boş)" : "") : "", b.lateVideo]
              .filter(function (x) { return x !== "" }).join(" · ")
        ToolTip.visible: truncated && problemTip.containsMouse
        ToolTip.text: text
        MouseArea { id: problemTip; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
        elide: Text.ElideRight
        color: Theme.warn
        font.pixelSize: 13
    }

    // the track
    Item {
        id: track
        objectName: "replay_track"
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 8; bottomMargin: 6 }
        height: 32

        // the route's sections, one shade each, their names inside
        Repeater {
            model: timeline.sections
            Rectangle {
                x: b.xOf(modelData.t0, track.width)
                width: Math.max(1, b.xOf(modelData.t1, track.width) - x)
                y: 0; height: 18
                color: index % 2 === 0 ? "#2f3c47" : "#26323b"
                border.color: "#3a4a57"
                Text {
                    anchors { left: parent.left; leftMargin: 4; verticalCenter: parent.verticalCenter }
                    width: parent.width - 6
                    text: modelData.name
                    elide: Text.ElideRight
                    color: Theme.textSecondary
                    font.pixelSize: 13
                }
            }
        }
        Rectangle {
            visible: timeline.sections.length === 0; y: 0; width: parent.width; height: 18; color: "#2a2a2a"; border.color: Theme.line
        }
        // losses: the person less than half in view (orange)
        Repeater {
            model: timeline.losses
            Rectangle {
                objectName: "replay_loss_" + index
                x: b.xOf(modelData.t0, track.width)
                width: Math.max(2, b.xOf(modelData.t1, track.width) - x)
                y: 20; height: 5
                color: Theme.warn
            }
        }
        // mode changes (blue ticks)
        Repeater {
            model: timeline.modes
            Rectangle {
                x: b.xOf(modelData.t, track.width) - 1
                y: 0; width: 2; height: 25
                color: Theme.accent
                ToolTip.visible: modeArea.containsMouse
                ToolTip.text: "mod: " + modelData.name
                MouseArea { id: modeArea; anchors.fill: parent; anchors.margins: -3; hoverEnabled: true; acceptedButtons: Qt.NoButton }
            }
        }
        // the frames B missed and A found (red); a click goes to that frame
        Repeater {
            model: timeline.marks
            Rectangle {
                objectName: "replay_mark_" + index
                x: b.xOf(modelData.t, track.width) - 1
                y: 26; width: 2; height: 6
                color: Theme.bad
                z: 2
                MouseArea {
                    anchors.fill: parent; anchors.margins: -3
                    cursorShape: Qt.PointingHandCursor
                    onClicked: b.root.replaySeekFrame(modelData.frame)
                }
            }
        }
        // where the playback is (white) and where a drag would go
        Rectangle {
            objectName: "replay_cursor"
            x: b.xOf(b.dragT >= 0 ? b.dragT : (b.r.t || b.t0), track.width) - 1
            y: -2; width: 3; height: 34
            color: "white"
            z: 3
        }
        MouseArea {
            id: seekArea
            objectName: "replay_seek"
            anchors { left: parent.left; right: parent.right; top: parent.top; bottom: parent.bottom; bottomMargin: 7 }
            hoverEnabled: true
            function tAt(mx) { return b.t0 + Math.max(0, Math.min(1, mx / track.width)) * b.span }
            onPressed: function (mouse) { b.dragT = tAt(mouse.x) }
            onPositionChanged: function (mouse) { if (pressed) b.dragT = tAt(mouse.x) }
            onReleased: function (mouse) { var t = tAt(mouse.x); b.dragT = -1; b.root.replaySeekTime(t) }
            ToolTip.visible: containsMouse && !pressed
            readonly property bool atLoss: containsMouse && timeline.losses.some(function (l) { return tAt(mouseX) >= l.t0 && tAt(mouseX) <= l.t1 })
            ToolTip.text: b.clock(tAt(mouseX)) + " · sim " + Theme.num(tAt(mouseX), 1) + " sn"
                          + (atLoss ? " · turuncu: insanın yarısından azı görüntüde" : "")
        }
    }
}
