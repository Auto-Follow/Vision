// The top strip, made plain (kararlar K6, spec 2): mode · Durum · link · ARMED / DISARMED · (sim) ▶ ❚❚ ▸| ·
// Kalkış · İniş · Mod ▾ …
// The application's name is in the window's title just above, not written again here (QGC's top bar has none either).
// (sim) Kayıt · ☰ Paneller · Yardım. Everything else is inside Durum (hover) or the Paneller menu. In real flight the
// sim-only buttons are hidden, not greyed (spec 9).
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Rectangle {
    id: s
    property var root
    // the commands are PX4's own (px4-commander); PX4's own mode list (AVAILABLE_MODES) decides whether AUTO FOLLOW is
    // offered. Follow Target has no commander word in PX4 v1.17 and the interface opens no MAVLink link (kararlar K12): it
    // goes to the PX4 bridge's request channel (m06 requirement 14), only while the bridge sends
    readonly property var modes: [
        { name: "AUTO FOLLOW", command: "mode ext1", ready: s.autoFollowAvailable,
          note: s.autoFollowAvailable ? "Takip modu" + (mavlink.modesSource === "kopru" ? " (mod listesi PX4 köprüsünden: QGC'ninki gelmedi)" : "")
                : s.autoFollowListed ? "PX4'ün birinci dış modu değil (ext1 başka modu seçer): QGC'nin mod listesinden seç"
                : mavlink.modes.length === 0 ? "PX4'ün mod listesi gelmedi (arayüz QGC'den sonra açıldı; QGC listeyi yalnız bağlanırken ister): QGC'yi kapatıp aç ya da modu QGC'den seç"
                : "PX4'ün mod listesinde yok (takip modülü bu derlemede yok)" },
        { name: "Hold", command: "mode auto:loiter", ready: true, note: "olduğu yerde bekler" },
        { name: "Follow Target", command: "kopru follow_target", ready: s.root.sim && bridge.live,
          note: s.root.sim && bridge.live ? "PX4 köprüsü üstünden (sim_px4_kopru)"
                                          : s.root.bridgeSilence + "; QGC'nin mod listesinden seçilebilir" }
    ]
    function askMode(name) {
        for (var i = 0; i < modes.length; i++) {
            if (modes[i].name === name && modes[i].ready && mavlink.connected) {
                confirm.command = modes[i].command
                confirm.modeName = name
                confirm.open()
            }
        }
    }
    // the two halves of the strip do not overlap (checked by the 1366 × 768 test)
    readonly property bool fits: leftRow.x + leftRow.width + 8 <= rightRow.x
    // a plain flag, so that the mode menu's list is not rebuilt on every MAVLink summary (5 a second)
    readonly property bool autoFollowListed: mavlink.modes.length >= 0 && mavlink.hasMode("AUTO FOLLOW") // modes: the dependency
    // the command is "mode ext1": offered only when AUTO FOLLOW is PX4's first external mode
    readonly property bool autoFollowAvailable: autoFollowListed && mavlink.modes.length >= 0 && mavlink.isFirstExternalMode("AUTO FOLLOW")
    property alias statusLamp: statusLamp // the scenarios read whether Durum's details are open
    property alias armIndicator: armIndicator
    // the items the introduction tour points at (IntroTour)
    property alias modeSwitch: modeSwitch
    property alias simControls: simControlsRow
    property alias flightButtons: flightRow
    property alias recordButton: recordButton
    property alias panelsButton: panelsButton
    property alias helpButton: helpButton
    height: 52
    color: Theme.strip

    Row {
        id: leftRow
        anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
        spacing: 8   // 10 before the arm state came: it fits at 1366 px with every sim button and the longest mode name

        // Simülasyon | Gerçek uçuş
        Row {
            id: modeSwitch
            objectName: "modeSwitch"
            anchors.verticalCenter: parent.verticalCenter
            Repeater {
                model: [{ k: "sim", t: "Simülasyon" }, { k: "real", t: "Gerçek uçuş" }]
                Rectangle {
                    objectName: "mode_" + modelData.k
                    width: modeText.implicitWidth + 24
                    height: 30
                    color: s.root.mode === modelData.k ? Theme.accent : modeArea.containsMouse ? "#3b3b3b" : Theme.raised
                    border.color: s.root.mode === modelData.k ? Theme.accent : Theme.line
                    radius: 2
                    Text {
                        id: modeText
                        anchors.centerIn: parent
                        text: modelData.t
                        color: s.root.mode === modelData.k ? "white" : Theme.textSecondary
                        font.pixelSize: 14
                        font.bold: s.root.mode === modelData.k
                    }
                    MouseArea {
                        id: modeArea
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: s.root.setMode(modelData.k)
                    }
                }
            }
        }

        StatusLamp {
            id: statusLamp
            objectName: "status"
            anchors.verticalCenter: parent.verticalCenter
            root: s.root
        }

        // the telemetry link quality, right of Durum, in both modes (spec 11)
        LinkIndicator {
            anchors.verticalCenter: parent.verticalCenter
            root: s.root
        }

        // the drone's arm state, right of the link, in both modes (Mission Planner's DISARMED / ARMED)
        ArmStatusIndicator {
            id: armIndicator
            anchors.verticalCenter: parent.verticalCenter
        }

        // ▶ ❚❚ ▸| : the simulation's own play / pause / step (Gazebo's world control), as in Unity
        Row {
            id: simControlsRow
            objectName: "simControls"
            visible: s.root.sim
            anchors.verticalCenter: parent.verticalCenter
            spacing: 0
            HoverHandler { id: simControlsHover }
            AfButton {
                // the sim closed: ▶ opens "Simi aç"; running: it resumes a paused sim (spec 5)
                // being opened (PX4 may compile for minutes in the terminal): no second terminal
                readonly property bool opening: !simStatus.running && (simLaunch.opening || processes.px4Running || processes.gzServer)
                objectName: "sim_play"
                text: "▶"
                implicitWidth: 38
                chosen: simStatus.running && !simStatus.paused
                enabled: !opening
                hoveredWhileOff: !enabled && simControlsHover.hovered && simControlsHover.point.position.x < width
                tip: simStatus.running ? "Simi sürdür (P)" : !opening ? "Simi aç…"
                     : s.root.gazeboDied ? "Gazebo aniden kapandı: önce Durum'dan simi kapat"
                     : simLaunch.opening ? "Sim açılıyor: terminalde derleniyor olabilir, \"PX4 SITL\" penceresine bak"
                     : "Sim açılıyor…"
                onClicked: simStatus.running ? simStatus.resume() : s.root.openSimDialog()
            }
            AfButton {
                objectName: "sim_pause"
                text: "❚❚"
                implicitWidth: 38
                leftPadding: 4    // the glyph comes from a wider fallback font: it was cut to "…" with 10 px sides
                rightPadding: 4
                chosen: simStatus.paused
                enabled: simStatus.running
                tip: "Simi duraklat (P)"
                onClicked: simStatus.pause()
            }
            AfButton {
                objectName: "sim_step"
                text: "▸|"
                implicitWidth: 38
                enabled: simStatus.running
                tip: "Duraklatıp tek adım ilerlet (N)"
                onClicked: simStatus.step()
            }
        }

        // take-off / landing / mode: sim only (K6); real flight stays with QGC and the RC
        Row {
            id: flightRow
            objectName: "flightButtons"
            visible: s.root.sim
            anchors.verticalCenter: parent.verticalCenter
            spacing: 6
            AfButton {
                objectName: "takeoff"
                text: "Takeoff"
                enabled: px4.available && mavlink.connected
                tip: px4.available ? "pxh> satırında commander takeoff yazmakla aynı" : "px4-commander bulunamadı, PX4 derlenmemiş olabilir"
                onClicked: { confirm.command = "takeoff"; confirm.open() }
            }
            AfButton {
                objectName: "land"
                text: "Land"
                enabled: px4.available && mavlink.connected
                tip: "pxh> satırında commander land yazmakla aynı"
                onClicked: { confirm.command = "land"; confirm.open() }
            }
            AfButton {
                id: modeButton
                objectName: "flightMode"
                // the flight mode now, as in QGC's toolbar: its name on the button, bold; it flashes orange ~2 s when
                // it changes (HEARTBEAT, once a second), so a switch to Hold, Return or Land is seen at once
                readonly property string shownMode: mavlink.connected ? mavlink.flightMode : ""
                property string lastMode: ""
                readonly property bool flashing: modeFlash.running
                text: shownMode !== "" ? shownMode + " ▾" : "Mod ▾"
                font.bold: shownMode !== ""
                fontSize: shownMode !== "" ? 16 : 14
                enabled: mavlink.connected
                tip: shownMode !== "" ? "Uçuş modu şimdi: " + shownMode + ". Değiştirmek için tıkla (onaylı)"
                                      : "Uçuş modunu seç (onaylı)"
                onShownModeChanged: {
                    if (shownMode !== "" && lastMode !== "" && shownMode !== lastMode) modeFlash.restart()
                    if (shownMode !== "") lastMode = shownMode
                }
                SequentialAnimation {
                    id: modeFlash
                    loops: 3
                    NumberAnimation { target: modeButton; property: "flash"; from: 0; to: 0.85; duration: 220 }
                    NumberAnimation { target: modeButton; property: "flash"; to: 0; duration: 400 }
                    onStopped: modeButton.flash = 0
                }
                chosen: modeMenu.opened
                menuOpen: modeMenu.opened
                onClicked: modeMenu.opened ? modeMenu.close() : modeMenu.open()
                Popup {
                    id: modeMenu
                    y: modeButton.height + 6
                    width: 480
                    padding: 6
                    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
                    background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 4 }
                    contentItem: Column {
                        spacing: 0
                        Repeater {
                            model: s.modes
                            Rectangle {
                                objectName: "mode_item_" + index
                                width: 468
                                height: Math.max(40, itemTexts.implicitHeight + 6)
                                radius: 3
                                color: itemArea.containsMouse && modelData.ready ? "#3a3a3a" : "transparent"
                                Column {
                                    id: itemTexts
                                    anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                                    Text {
                                        text: (mavlink.flightMode === modelData.name ? "● " : "") + modelData.name
                                        color: modelData.ready ? Theme.textPrimary : Theme.textMuted
                                        font.pixelSize: 14
                                        font.bold: mavlink.flightMode === modelData.name
                                    }
                                    Text { width: 448; wrapMode: Text.WordWrap; text: modelData.note; color: Theme.textMuted; font.pixelSize: 13 }
                                }
                                MouseArea {
                                    id: itemArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    enabled: modelData.ready
                                    onClicked: {
                                        modeMenu.close()
                                        confirm.command = modelData.command
                                        confirm.modeName = modelData.name
                                        confirm.open()
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Row {
        id: rightRow
        anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
        spacing: 8

        AfButton {
            id: recordButton
            objectName: "record"
            visible: s.root.sim   // spec 8: hidden in real flight (the ground station's record is m24/m26)
            text: s.root.recording ? "■ " + ("0" + Math.floor(s.root.recordSeconds / 60)).slice(-2) + ":"
                                       + ("0" + s.root.recordSeconds % 60).slice(-2)
                                    : "● Kayıt"
            danger: s.root.recording
            enabled: s.root.recording || s.root.simUp
            tip: s.root.recording ? "Kaydı durdur (sim_kayit'e Ctrl+C)" : s.root.simUp ? "Denemeyi kaydet (sim_kayit <ad>)" : "Önce simi aç"
            onClicked: s.root.toggleRecording()
        }
        AfButton {
            id: panelsButton
            objectName: "panels"
            text: "☰ Paneller ▾"
            chosen: menu.opened
            onClicked: menu.opened ? menu.close() : menu.open()
            PanelsMenu {
                id: menu
                root: s.root
                y: panelsButton.height + 6
                x: panelsButton.width - width
            }
        }
        AfButton {
            id: helpButton
            objectName: "help"
            text: "Yardım (F1)"
            onClicked: s.root.openHelp()
        }
    }

    Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } height: 1; color: "#111" }

    // confirmation of take-off / landing / a mode, with what it equals in pxh> (no long command is ever shown)
    Popup {
        id: confirm
        objectName: "confirm"
        property string command: "takeoff"
        property string modeName: ""
        readonly property bool isMode: command.indexOf("mode") === 0 || viaBridge
        readonly property bool viaBridge: command.indexOf("kopru") === 0
        x: Math.min(leftRow.width - 200, 520)
        y: s.height + 6
        width: 440
        padding: 14
        modal: false
        background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 4 }
        contentItem: Column {
            spacing: 10
            Text {
                text: confirm.isMode ? confirm.modeName + " moduna geçilsin mi?"
                                     : confirm.command === "takeoff" ? "Takeoff yapılsın mı?" : "Land yapılsın mı?"
                color: Theme.textPrimary
                font.bold: true
                font.pixelSize: 15
            }
            Text {
                width: 410
                wrapMode: Text.WordWrap
                text: confirm.viaBridge ? "PX4 köprüsü (sim_px4_kopru) PX4'e MAV_CMD_DO_SET_MODE (1, 4, 8) yollar; QGC'nin mod listesinden "
                                          + "Follow Target seçmekle aynıdır." + (bridge.waiting ? " · deneniyor…" : bridge.answer !== "" ? " · son cevap: " + bridge.answer : "")
                                        : "Simdeki PX4'e gider; pxh> satırında commander " + confirm.command + " yazmakla aynıdır."
                color: Theme.textSecondary
            }
            // in a paused sim PX4's clock stands (lockstep): commander waits until the sim runs; a command
            // pressed meanwhile waits for the one before it
            Text {
                objectName: "confirm_wait"
                visible: !confirm.viaBridge && (simStatus.paused || px4.running)
                width: 410
                wrapMode: Text.WordWrap
                text: (simStatus.paused ? "Sim duraklatılmış: PX4'ün saati durur, komut sim sürünce işlenir. " : "")
                      + (px4.running ? "Önceki komut (" + px4.current + ") daha bitmedi: bu komut sıraya girer, o bitince gider." : "")
                color: Theme.warn
            }
            Text {
                objectName: "confirm_no_qgc"
                visible: confirm.command === "takeoff" && !processes.qgcRunning
                width: 410
                wrapMode: Text.WordWrap
                text: "PX4 yer istasyonu olmadan kalkmaz: QGC açık değil."
                color: Theme.warn
            }
            Row {
                spacing: 8
                AfButton {
                    objectName: "confirm_yes"
                    text: confirm.isMode ? confirm.modeName : confirm.command === "takeoff" ? "Takeoff" : "Land"
                    primary: true
                    onClicked: {
                        if (confirm.viaBridge) {
                            s.root.requestFollowTarget()
                        } else {
                            px4.run(confirm.command)   // the request and the client's answer go to Olaylar
                        }
                        confirm.close()
                    }
                }
                AfButton { objectName: "confirm_no"; text: "Vazgeç"; onClicked: confirm.close() }
                AfButton {
                    visible: confirm.command === "takeoff" && !processes.qgcRunning
                    text: "QGC'yi aç"
                    onClicked: { confirm.close(); s.root.openQgc() }
                }
            }
        }
    }
}
