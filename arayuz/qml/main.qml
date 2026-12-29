// Main window of the general interface (sim and real flight): v11a's layout, the plain top strip of kararlar K6,
// panels that open and close, a layout remembered for every mode on its own and "Varsayılan düzene dön".
//
// Layout (docks, as in game engine editors and VS Code): the side bar at the left; on top the pipeline (open blocks,
// kararlar K12: eight boxes); next to the side bar a block's details when a box was clicked; in the middle the camera and under it a bottom dock whose open panels are tabs
// (Rota, Kayıtlar, Olaylar, Klavye); at the right the top view and the numbers. Every border can be dragged.
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Window 2.15
import "."

ApplicationWindow {
    id: root
    width: appInfo.winWidth
    height: appInfo.winHeight
    visible: true
    visibility: appInfo.maximized ? Window.Maximized : Window.Windowed
    // never larger than the screen, the window's title bar included: the window manager neither maximises a window
    // whose smallest size does not fit nor makes it smaller to fit
    // (than the screen it is on; Screen.desktopAvailable… is all the screens together)
    readonly property size screenRoom: uiScale.windowRoom(Qt.application.screens.length, Qt.size(Screen.width, Screen.height),
                                                          Qt.size(Screen.desktopAvailableWidth, Screen.desktopAvailableHeight))
    // the same on every screen: were it larger on the larger one, a window between the two would grow on the one, move to
    // the other by it, be made smaller there and move back, again and again (a small screen plugged in later)
    minimumWidth: Math.min.apply(null, [uiScale.minWidth, screenRoom.width].concat(otherRooms.map(function (r) { return r.width })))
    minimumHeight: Math.min.apply(null, [uiScale.minHeight, screenRoom.height].concat(otherRooms.map(function (r) { return r.height })))
    readonly property var otherRooms: {
        var rooms = [], screens = Qt.application.screens
        for (var i = 0; screens.length > 1 && i < screens.length; i++) {
            var r = uiScale.windowRoom(screens.length, Qt.size(screens[i].width, screens[i].height), Qt.size(0, 0))
            if (r.width > 0 && r.height > 0) rooms.push(r)
        }
        return rooms
    }
    // moved to a smaller screen while not maximised: made smaller to fit it (the window manager does not)
    onScreenRoomChanged: if (Qt.application.screens.length > 1 && appInfo.windowed) screenFit.restart()
    Timer {
        id: screenFit
        interval: 300
        onTriggered: {
            if (root.visibility !== Window.Windowed) return
            root.width = Math.min(root.width, root.screenRoom.width)
            root.height = Math.min(root.height, root.screenRoom.height)
        }
    }
    color: Theme.page
    title: "Auto-Follow"
    font.pixelSize: 14

    // --- mode: "sim" or "real" (remembered) ---------------------------------------------------------------------------
    property string mode: ""
    readonly property bool sim: mode === "sim"
    function setMode(m) {
        if (m === mode) return
        if (mode !== "") saveLayout()          // the layout of the mode that is left
        mode = m
        layoutStore.write("mode", m)
        loadLayout()
        logEvent(sim ? "Mod: Simülasyon" : "Mod: Gerçek uçuş (sime özgü paneller ve düğmeler gizlendi)", 1)
    }

    // --- views (spec 3b, kararlar K14): QGC's Fly / Plan / Analyze Tools / Vehicle Setup in the side bar ---------------
    // Every view shows its own panels; the top strip is in all of them. The opening is always Uçuş (not remembered).
    readonly property var viewList: [
        { name: "ucus",     label: "Uçuş",     icon: "topView",  shortcut: "Ctrl+1" },
        { name: "bloklar",  label: "Bloklar",  icon: "pipeline", shortcut: "Ctrl+2" },
        { name: "kayitlar", label: "Kayıtlar", icon: "records",  shortcut: "Ctrl+3" },
        { name: "kurulum",  label: "Kurulum",  icon: "setup",    shortcut: "Ctrl+4" }
    ]
    // the panels of each view; the speed layer (Ctrl+D) belongs to none: it lies over the camera wherever it is
    readonly property var viewPanels: ({ ucus: ["camera", "topView", "numbers", "route", "events", "keyboard", "sticks", "health"],
                                         bloklar: ["pipeline", "blocks", "camera"],
                                         kayitlar: ["records"],
                                         kurulum: [] })
    property string view: "ucus"
    function inView(name) { return name === "metrics" || viewPanels[view].indexOf(name) >= 0 }
    // the view a panel lives in (the camera: this one when it has it, else Uçuş)
    function viewOf(name) {
        if (inView(name)) return view
        for (var i = 0; i < viewList.length; i++) { if (viewPanels[viewList[i].name].indexOf(name) >= 0) return viewList[i].name }
        return view
    }
    function viewLabel(v) {
        for (var i = 0; i < viewList.length; i++) { if (viewList[i].name === v) return viewList[i].label }
        return v
    }
    function setView(v) {
        if (v === view || viewPanels[v] === undefined) return
        saveLayout()                            // the sizes of the view that is left
        view = v
        loadLayout()
    }
    function stepView(d) {
        for (var i = 0; i < viewList.length; i++) {
            if (viewList[i].name === view) { setView(viewList[(i + d + viewList.length) % viewList.length].name); return }
        }
    }

    // --- panels: open or closed, per mode and view ---------------------------------------------------------------------
    readonly property var panelList: [
        { name: "camera",   label: "Dronun kamerası",        shortName: "Kamera",   simOnly: false, below: false },
        { name: "numbers",  label: "Değerler",               shortName: "Değerler", simOnly: false, below: false },
        { name: "topView",  label: "Üstten görünüm",         shortName: "Üstten",   simOnly: false, below: false },
        { name: "route",    label: "Rota",                   shortName: "Rota",     simOnly: true,  below: true },
        { name: "pipeline", label: "Pipeline",               shortName: "Pipeline", simOnly: false, below: false },
        { name: "blocks",   label: "Blok ayrıntısı",         shortName: "Blok",     simOnly: false, below: false },
        { name: "records",  label: "Kayıtlar",               shortName: "Kayıtlar", simOnly: false, below: true },
        { name: "events",   label: "Olaylar",                shortName: "Olaylar",  simOnly: false, below: true },
        { name: "keyboard", label: "İnsanı klavyeyle yönet", shortName: "Klavye",   simOnly: true,  below: true },
        { name: "sticks",   label: "Kumanda stickleri",      shortName: "Kumanda",  simOnly: true,  below: true },
        { name: "health",   label: "Sağlık (titreşim, EKF, bağlantı)", shortName: "Sağlık", simOnly: false, below: true },
        { name: "metrics",  label: "Ölçüm katmanı (arayüzün kendi hızı)", shortName: "Ölçüm", simOnly: false, below: false }
    ]
    // spec 3 and 3b: open by default in its view; Olaylar, Klavye and the speed layer closed; the same in both modes
    // (sim-only panels are not shown in real flight whatever their state)
    readonly property var defaultOpen: ({ pipeline: true, camera: true, numbers: true, topView: true, route: true, blocks: true,
                                          records: true, events: false, keyboard: false, sticks: false, health: false, metrics: false })
    readonly property var bottomOrder: ["route", "health", "records", "events", "keyboard", "sticks"]
    QtObject {
        id: openState
        property bool camera: true
        property bool numbers: true
        property bool topView: true
        property bool route: true
        property bool pipeline: false
        property bool blocks: false
        property bool records: false
        property bool events: false
        property bool keyboard: false
        property bool sticks: false
        property bool health: false
        property bool metrics: false
    }
    property alias isOpen: openState              // the panels of the view on the screen (others: false)
    property string bottomTab: "route"           // which tab of the bottom dock is in front

    function panelDef(name) {
        for (var i = 0; i < panelList.length; i++) { if (panelList[i].name === name) return panelList[i] }
        return null
    }
    function simOnly(name) { var d = panelDef(name); return d !== null && d.simOnly }
    function isBottomPanel(name) { var d = panelDef(name); return d !== null && d.below }
    // a panel is on the screen when it is open, belongs to this view and to the mode (sim-only panels: not in real flight)
    function isShown(name) { return openState[name] && inView(name) && (sim || !simOnly(name)) }
    // the layout of each mode and view; the speed layer and the chosen numbers of each mode only
    function key(name) {
        return name === "numbers" || name === "panel_metrics" ? "layout/" + mode + "/" + name : "layout/" + mode + "/" + view + "/" + name
    }
    function setPanelOpen(name, open) {
        if (open && !inView(name)) setView(viewOf(name))   // a panel of another view: go there
        openState[name] = open
        layoutStore.write(key("panel_" + name), open)
        if (open && isBottomPanel(name)) setBottomTab(name)
        if (open && name === "sticks" && bottomDock.height < 210) bottomDock.SplitView.preferredHeight = 210   // room for a hand
        if (!open && bottomTab === name) fixBottomTab()
    }
    function setBottomTab(name) {
        bottomTab = name
        layoutStore.write(key("bottomTab"), name)
    }
    function fixBottomTab() {
        if (isShown(bottomTab)) return
        for (var i = 0; i < bottomOrder.length; i++) { if (isShown(bottomOrder[i])) { bottomTab = bottomOrder[i]; return } }
    }
    readonly property bool bottomDockOpen: isShown("route") || isShown("records") || isShown("events") || isShown("keyboard") || isShown("sticks") || isShown("health")
    // Sağlık (spec 11): the link indicator, the Durum items and ☰ Paneller open it in front, tall enough for its three boxes
    function openHealth() {
        setPanelOpen("health", true)
        if (bottomDock.height < 370) bottomDock.SplitView.preferredHeight = small ? 340 : 382
    }
    readonly property bool rightDockOpen: isShown("topView") || isShown("numbers")
    readonly property bool middleOpen: isShown("camera") || bottomDockOpen

    // default sizes of the docks [px]; dragging a border changes them, "Varsayılan düzene dön" puts them back.
    // Small screens (1366 × 768) get narrower docks so that the camera keeps its room.
    readonly property bool small: width < 1600
    readonly property int defBlocks: small ? 460 : 660
    // small: wide enough for the two instruments side by side; the camera's picture is as large as before (its height limits it)
    readonly property int defRight: small ? 456 : 470
    readonly property int defBottom: small ? 136 : 146
    // as high as its default gauges need (530: the two instruments, two rows of numbers, none under a scroll bar), while the
    // view from above keeps 320, the height under which it leaves its labels out: on a small window the two instruments
    readonly property int defNumbers: Math.max(240, Math.min(530, mainSplit.height - 328))

    function applyDefaultSizes() {
        blocksDock.SplitView.preferredWidth = defBlocks
        rightDock.SplitView.preferredWidth = defRight
        bottomDock.SplitView.preferredHeight = defBottom
        numbersPanel.SplitView.preferredHeight = Qt.binding(function () { return root.defNumbers })   // until the border is dragged
    }
    function defaultBottomTab() { return view === "kayitlar" ? "records" : "route" }
    function resetToDefaultLayout() {
        layoutStore.resetLayout(mode + "/" + view)          // only this view of this mode
        for (var name in defaultOpen) if (name !== "metrics") openState[name] = inView(name) && defaultOpen[name]
        applyDefaultSizes()
        bottomTab = defaultBottomTab()
        fixBottomTab()
        if (view === "ucus") { layoutStore.write(key("numbers"), ""); numbersPanel.load() }   // Sayılar's default again
        logEvent("Varsayılan düzene dönüldü (" + viewLabel(view) + ", " + (sim ? "simülasyon" : "gerçek uçuş") + ")", 1)
    }
    function saveLayout() {
        if (mode === "") return
        layoutStore.write(key("main"), mainSplit.saveState())
        layoutStore.write(key("middle"), middle.saveState())
        layoutStore.write(key("right"), rightDock.saveState())
    }
    function loadLayout() {
        for (var name in defaultOpen) openState[name] = inView(name) && isYes(layoutStore.read(key("panel_" + name)), defaultOpen[name])
        applyDefaultSizes()
        if (layoutStore.has(key("main"))) mainSplit.restoreState(layoutStore.read(key("main")))
        if (layoutStore.has(key("middle"))) middle.restoreState(layoutStore.read(key("middle")))
        if (layoutStore.has(key("right"))) rightDock.restoreState(layoutStore.read(key("right")))
        bottomTab = layoutStore.read(key("bottomTab"), defaultBottomTab())
        fixBottomTab()
        numbersPanel.load()
    }
    function isYes(v, defaultValue) { return v === undefined || v === null ? defaultValue : (v === true || v === "true") }

    Component.onCompleted: {
        var m = appInfo.startMode !== "" ? appInfo.startMode : layoutStore.read("mode", "sim")
        setMode(m === "real" ? "real" : "sim")
        camera.setImageListening(cameraWanted)
        px4.setTarget(px4TargetFolder, px4TargetInstance)
        params.setTarget(px4TargetFolder, px4TargetInstance)
        var recent = layoutStore.read("recentModels", "")
        recentModels = recent === "" || recent === undefined ? [] : String(recent).split("\n")
        logEvent("Arayüz açıldı", 1)
        if (portal.portalAvailable()) logEvent(portal.status, 1)
        else logEvent(portal.status, 2)
        // the introduction tour: once, by itself, at the first opening in the sim; off screen (tests, pictures) only when
        // --tanitim-turu asks for it
        if (sim && (appInfo.windowed || appInfo.introTour) && !isYes(layoutStore.read("tour/seen"), false)) tourFirst.start()
    }
    // the easy shutdown (spec 1's 05.12 item): in the sim, closing the window (its ×, Ctrl+Q) while something runs asks first
    // (StopDialog: Hepsini durdur ve kapat / Açık bırak ve kapat / Vazgeç); nothing running, or real flight: as before
    onClosing: function (event) {
        if (closeKept) { saveLayout(); return }
        if (stopAll.active) {           // closed again while the steps run: the interface closes when they are over
            event.accepted = false
            if (!stopDialog.quitAfter) logEvent("Kapatma: durdurma bitince arayüz kapanır", 1)
            stopDialog.quitAfter = true
            if (!stopDialog.opened) stopDialog.show("progress")
            return
        }
        if (sim && stopAll.anything(1)) {
            event.accepted = false
            if (tour.visible) tour.close()
            // the opening's question or the steps that did not all stop: the window's close turns them into this one
            if (!stopDialog.opened || stopDialog.mode !== "app") stopDialog.askApp()
            return
        }
        saveLayout()
    }
    // the interface closes without asking (Açık bırak ve kapat, the steps over, the UI scale's restart, a signal in
    // real flight): a line on its terminal, its layout saved
    property bool closeKept: false
    function quitNow(line) {
        if (line !== "") stopAll.say(line)
        closeKept = true
        saveLayout()
        Qt.quit()
    }
    function closeKeepingAll() { closeKept = true; root.close() }

    // the camera's topic only while its panel is shown in the sim (spec 4); real flight never listens to Gazebo
    readonly property bool cameraWanted: sim && isShown("camera")
    onCameraWantedChanged: camera.setImageListening(cameraWanted)

    // --- events (Olaylar panel): newest first, the last 500 -------------------------------------------------------------
    ListModel { id: eventList }
    property alias events: eventList
    function clockLabel() {
        if (sim && simStatus.running) {
            var s = Math.floor(simStatus.simTime)
            return "sim " + ("0" + Math.floor(s / 60)).slice(-2) + ":" + ("0" + (s % 60)).slice(-2)
        }
        return Qt.formatTime(new Date(), "hh:mm:ss")
    }
    // kind: 0 good, 1 information, 2 warning, 3 fault
    function logEvent(message, kind) {
        eventList.insert(0, { clockText: clockLabel(), message: message, kind: kind === undefined ? 1 : kind })
        if (eventList.count > 500) eventList.remove(500, eventList.count - 500)
    }
    property string watchMode: mavlink.connected ? mavlink.flightMode : ""
    onWatchModeChanged: if (watchMode !== "" && !mavlink.duplicateSysId) logEvent("Uçuş modu: " + watchMode, 1)
    property bool watchConnected: mavlink.connected
    onWatchConnectedChanged: logEvent(watchConnected ? "PX4 bağlandı (MAVLink, port " + mavlink.port + ")" : "PX4 bağlantısı yok", watchConnected ? 0 : 2)
    // another PX4 is shown from now on (the first one that is heard is "PX4 bağlandı" above); two with one number
    property int watchSystem: mavlink.sysId
    property int shownSystem: 0
    onWatchSystemChanged: {
        if (shownSystem !== 0 && watchSystem !== 0) logEvent("Gösterilen araç değişti: sistem " + shownSystem + " → sistem " + watchSystem, 2)
        shownSystem = watchSystem
    }
    property bool watchDuplicate: mavlink.duplicateSysId
    onWatchDuplicateChanged: if (watchDuplicate) logEvent("sistem " + mavlink.sysId + " numarasıyla iki PX4 geliyor: değerler ikisinden karışık", 3)
    property bool watchArmed: mavlink.armed
    onWatchArmedChanged: if (mavlink.connected && !mavlink.duplicateSysId) logEvent(watchArmed ? "Motorlar çalıştı" : "Motorlar durdu", 1)
    property bool watchVision: vision.live
    onWatchVisionChanged: {
        if (!watchVision) channel.forget()   // a stopped chain's last answer is not what runs
        logEvent(watchVision ? "Vision zincirinden durum geliyor (port " + vision.port + ")" : "Vision zincirinden durum gelmiyor", watchVision ? 0 : 1)
    }
    onRunningPresetChanged: channel.forget()  // another chain started
    // PX4's own messages (STATUSTEXT) and what the process finder sees start and stop
    Connections {
        target: mavlink
        function onTextArrived(severity, text) { root.logEvent("PX4: " + text, severity <= 3 ? 3 : severity === 4 ? 2 : 1) }
    }
    Connections {
        target: processes
        function onEvent(text, kind) { root.logEvent(text, kind) }
    }
    // the sim's helpers (sim_px4_kopru, sim_kutu_paylas, sim_konum_paylas): "Simi aç" and the cards start them, only in
    // the sim mode; they stop when the sim the interface opened closes (sim_helpers.h)
    Binding { target: simHelpers; property: "simMode"; value: root.sim }
    Binding { target: simHelpers; property: "positionPublished"; value: root.positionInfo }
    // the easy shutdown's names: the recording's clock, the chain's preset, a playback (Simi kapat leaves it)
    Binding { target: stopAll; property: "replaying"; value: root.replaying }
    Binding {
        target: stopAll
        property: "recordText"
        value: root.recording && root.recordSeconds > 0
               ? "■ " + ("0" + Math.floor(root.recordSeconds / 60)).slice(-2) + ":" + ("0" + root.recordSeconds % 60).slice(-2) : ""
    }
    Binding {
        target: stopAll
        property: "chainText"
        value: root.chainRunning && root.runningPreset !== "" ? root.runningPreset + (root.comparing ? " (karşılaştırma sürüyor: yarım kalır)" : "") : ""
    }
    // Konum kaynağı's "Konum hatası"; in Follow Target, the mode that uses this position, a
    // restart of the running one asks first, as another preset does
    function askPositionError(choice) {
        if (mavlink.connected && mavlink.flightMode === "Follow Target" && simHelpers.positionErrorRestarts(choice))
            confirmDialog.ask("Konum hatası değişsin mi?", "sim_konum_paylas yeniden başlarken insanın konumu birkaç saniye gelmez; "
                              + "Follow Target bu konumu izler. Bu deneme iki ayrı konum hatasıyla uçmuş olur.", "Değiştir", "positionError", choice)
        else simHelpers.positionError = choice
    }
    Connections {
        target: simHelpers
        function onEvent(text, kind) { root.logEvent(text, kind) }
    }
    // the take-off / landing / mode client: every request, its waiting and the client's answer. The client's
    // "Tamam" is not PX4's acceptance (commander returns 0 for a refused command too): after a take-off the motors
    // must start within 5 s, otherwise PX4 refused it and its reason is in the "PX4: …" line.
    // Task group 12: the motors stopping is no refusal when something else was asked after the take-off (İniş
    // waiting behind it disarms a drone still on the ground): the check is not set while a request waits, stops when
    // the next request goes, and warns only when the motors were never seen running
    Connections {
        target: px4
        function onReport(text, kind) { root.logEvent(text, kind) }
        function onFinished(what, ok) {
            if (what === "takeoff" && ok && !mavlink.armed && px4.waiting === 0) {
                takeoffWatch.armedSeen = false
                takeoffWatch.restart()
            }
        }
        // a new request: start() says resultChanged before the client process starts, so look once that is done
        function onResultChanged() { Qt.callLater(function () { if (px4.running) takeoffWatch.stop() }) }
    }
    Timer {
        id: takeoffWatch
        interval: 5000
        property bool armedSeen: false
        readonly property bool armedNow: mavlink.armed
        onArmedNowChanged: if (armedNow && running) armedSeen = true
        onTriggered: if (!armedSeen && !mavlink.armed) root.logEvent("Takeoff: 5 sn'de motorlar çalışmadı; PX4 reddetmiş olabilir (nedeni 'PX4: …' satırında)", 2)
    }
    property bool watchSim: simStatus.running
    // Gazebo is silent for more than 2 s while it loads its world (the sim's opening): not said while its server runs,
    // unless the silence lasts (simSilent)
    property bool simSaid: false   // the last line said "çalışıyor"
    function saySim(running) {
        if (simSaid === running) return
        simSaid = running
        logEvent(running ? "Simülasyon çalışıyor (" + simStatus.world + ")" : "Simülasyon görünmüyor", running ? 0 : 2)
    }
    onWatchSimChanged: {
        if (watchSim) { simSilent.stop(); saySim(true) }
        else if (processes.gzServer) simSilent.restart()
        else saySim(false)
    }
    Timer { id: simSilent; interval: 10000; onTriggered: root.saySim(false) }

    // --- a playback of a trial (spec 8b): the chain says so in its status (its "oynatma" field) --------------------------
    // a chain that is silent for a moment while it plays (a slow frame) keeps the playback open; one that ended does not
    readonly property bool chainHeard: vision.live || (vision.heard && chainRunning)
    readonly property var replay: chainHeard && vision.replayPart ? vision.replayPart : null
    readonly property bool replaying: replay !== null
    // spec 14b: while a trial plays, Üstten görünüm and Sayılar draw the recording's moment (gercek_degerler.csv), not
    // the live Gazebo; when the playback ends, the live scene again
    readonly property real replayTime: replay !== null && replay.t !== undefined && replay.t !== null ? replay.t : -1
    onReplayTimeChanged: recordedScene.setTime(replaying ? replayTime : -1)
    onReplayingChanged: recordedScene.setTime(replaying ? replayTime : -1)
    // a playback never draws the live sim, also where the recording has no row (its CSV ends
    // before the video, a gap, no file): in the sim mode the panels stay on the recording and say it has no such moment;
    // in the real flight mode a moment without a row falls back to the estimate from the chain, never to Gazebo
    readonly property bool sceneFromRecord: replaying && (sim || (timeline.ready && recordedScene.live))
    readonly property var sceneNow: replaying ? recordedScene : scene
    property var pendingReplay: null
    // Kayıtlar → "Kayıttan oynat…": the chain opens with the trial folder, paused on its first frame, frame by frame
    // (Vision m12 §20–§23); a running chain is stopped first, after a confirmation. preset: another one than the
    // flight's (the chain's --taban); none given: the flight's
    function askReplay(row, preset) {
        if (!row || !row.folder) return
        if (chainBusy) {
            pendingReplay = { folder: row.folder, preset: preset || null, frame: -1 }
            confirmDialog.ask("Çalışan zincir durdurulsun mu?", "Kayıttan oynatma zinciri bu denemenin kareleriyle yeniden açar; çalışan zincir ("
                              + (runningPreset !== "" ? runningPreset : "vision_zinciri") + ") önce Ctrl+C (SIGINT) ile durur."
                              // Follow Target does not use the chain's direction: nothing of it is interrupted
                              + (following && mavlink.flightMode === "AUTO FOLLOW" && chainActive ? " Dron şimdi zincirin yönüyle uçuyor: yön kesilir, AUTO FOLLOW 1 sn sonra Hold ister." : ""),
                              "Durdur ve oynat", "replay")
            return
        }
        startReplay(row, preset)
    }
    function startReplay(row, preset, frame) {
        if (chainBusy) { logEvent(chainBusyText, 2); return }
        var args = [row.folder, "--duraklat", "--oynatma", "kare"]
        if (preset) args.push("--taban", presetArgument(preset))
        // a Pi preset's profile allows only the Pi's camera; the frames are the sim's recording
        if (preset && preset.profile === "pi") args.push("--profil", "sim")
        replayReturn = frame > 0 ? { folder: row.folder, frame: frame } : null
        if (!appInfo.windowed && settings.chainCommand === "vision_zinciri") {
            logEvent("Oynatma başlatılmadı: ekran dışı çalıştırma (terminalde: vision_zinciri " + args.join(" ") + ")", 1); return
        }
        var pid = launcher.start("vision_zinciri", settings.chainCommand, args, settings.visionDir)
        logEvent(pid > 0 ? "Kayıttan oynatma açılıyor: " + shortCommand(settings.chainCommand) + " " + args.join(" ") + " (PX4'e hiçbir şey gönderilmez)"
                         : "Oynatma başlatılamadı: " + root.chainNotFound, pid > 0 ? 1 : 3)
        watchChain(pid, "Oynatma")
    }
    Timer { id: replayRestart; interval: 500; repeat: true
        onTriggered: if (!root.chainBusy && root.pendingReplay) {
            stop()
            var next = root.pendingReplay
            root.pendingReplay = null
            root.startReplay({ folder: next.folder }, next.preset, next.frame)
        } }
    // a playback opened again with another preset goes back to its frame, once the new chain (chainSpoke: not the
    // stopped one's last packet) shows the same trial
    property var replayReturn: null       // { folder, frame }
    // looked at on a clock: a paused chain's packets carry one frame, so no frame change may follow chainSpoke
    Timer {
        interval: 100; repeat: true; running: root.replayReturn !== null
        onTriggered: {
            var to = root.replayReturn
            if (!root.chainSpoke || root.replayFolder !== to.folder || root.replayFrame < 0) return
            root.replayReturn = null
            if (to.frame !== root.replayFrame) root.replaySeekFrame(to.frame)
        }
    }

    // while the chain plays a trial: the interface decodes its kamera.mkv itself and shows the status's frame; the time
    // line and the Takip modu / Dron boxes read the trial's own files (TrialTimeline, worker thread)
    readonly property string replayFolder: replaying ? (replay.klasor || "") : ""
    readonly property int replayFrame: replaying && replay.kare_no !== undefined && replay.kare_no !== null ? replay.kare_no : -1
    property var replayValues: ({})       // that moment of the flight (o uçuşun kaydı), five times a second
    // what a video that lacks frames means (records.cpp videoWarning), in Kayıtlar's tip and under the playback's time line
    readonly property string lateVideoText: "Bilgisayar kayıtta yetişememiş: görüntü kendi saatinden saniyelerce geri kalabilir. Gerçek kutu insanın üstünde durmayabilir; "
                                            + "bu videodan çıkan bulma oranına ve IoU'ya güvenme"
    readonly property string replayVideoWarning: replayFolder !== "" && records.trials.length >= 0 ? records.trial(replayFolder).videoWarning || "" : ""
    onReplayFolderChanged: {
        if (replayFolder === "") {
            camera.setReplay(false)
            replayVideo.close()
            timeline.load("")
            replayValues = {}
            return
        }
        var t = records.trial(replayFolder)
        setView("ucus")                       // the camera and the time line are there (spec 3b)
        timeline.load(replayFolder)
        replayVideo.open(replayFolder + "/" + (t.video ? t.video : "kamera.mkv"))
        camera.setReplay(true, replay.deneme || replayFolder.substring(replayFolder.lastIndexOf("/") + 1))
        logEvent("Kayıttan oynatma: " + (replay.deneme || shortPath(replayFolder)) + " (PX4'e hiçbir şey gönderilmez)", 1)
    }
    onReplayFrameChanged: if (replayFrame >= 0) replayVideo.show(replayFrame)
    // the playback's requests (Vision m12 §21): the chain answers in Turkish, the answer goes to Olaylar
    property var chainRequests: ({})      // request number -> what it was, for the answer's line in Olaylar
    property var chainKinds: ({})         // request number -> {kind, ...}: answers whose fields the interface reads
    function askChain(fields, what, kind) {
        var n = channel.request(fields)
        var m = chainRequests
        m[n] = what
        chainRequests = m
        if (kind) { var k = chainKinds; k[n] = kind; chainKinds = k }
        logEvent("İstek: " + what, 1)
        return n
    }
    Connections {
        target: channel
        function onAnswer(number, fields) {
            var kind = root.chainKinds[number]
            if (kind === undefined) return
            var k = root.chainKinds
            delete k[number]
            root.chainKinds = k
            root.chainAnswer(kind, fields, number)
        }
        function onAnswered(number, ok, message) {
            // no answer yet (the channel's timeout): what waited for the answer stops waiting, but the request is kept:
            // a busy chain's late answer is still taken
            if (!ok && message === "zincir cevap vermiyor") {
                if (root.chainKinds[number] !== undefined) root.chainAnswer(root.chainKinds[number], { tamam: false, mesaj: message })
                if (root.chainRequests[number] !== undefined) root.logEvent("Zincir (" + root.chainRequests[number] + "): " + message, 2)
                return
            }
            if (root.chainRequests[number] === undefined) return
            root.logEvent("Zincir (" + root.chainRequests[number] + "): " + message, ok ? 1 : 2)
            var m = root.chainRequests
            delete m[number]
            root.chainRequests = m
        }
    }
    function replayPlay() {
        if (replay && replay.durum === "bitti") askChain({ komut: "seek", kare_no: 0 }, "baştan")
        askChain({ komut: "play" }, "oynat")
    }
    function replayPause() { askChain({ komut: "pause" }, "duraklat") }
    function replaySpeed(real) { askChain({ komut: "speed", hiz: real ? "gercek" : "kare" }, real ? "gerçek zaman" : "kare kare") }
    function replaySeekTime(t) { askChain({ komut: "seek", t: Math.round(t * 1000) / 1000 }, "Atla: sim " + Theme.num(t, 1) + " sn") }
    function replaySeekFrame(n) { if (n >= 0) askChain({ komut: "seek", kare_no: n }, "Atla: kare " + (n + 1)) }
    function replayStep() { if (replayFrame >= 0 && replayFrame + 1 < replay.toplam) replaySeekFrame(replayFrame + 1) }
    function endReplay() { stopChain() }
    // the flight's own ULog (the follow mode's auto_follow_status is in it): PlotJuggler opens it
    // the ULog that holds the playback's moment (sim_kayit restarts PX4's logger: px4.ulg, px4_2.ulg, …)
    readonly property var ulogNow: {
        var names = replay && replay.px4_kaydi && replay.px4_kaydi.length > 0 ? replay.px4_kaydi : ["px4.ulg"]
        var i = names.length > 1 ? timeline.ulogIndexAt(replayTime, names.length) : 0
        return { name: names[Math.max(0, i)], known: i >= 0, count: names.length }
    }
    function openUlog(folder) {
        var args = ["-n", "-d", folder + "/" + ulogNow.name]
        if (settings.plotJugglerPath === "") { logEvent("PlotJuggler'ın dosyası ayarlarda yok (Kurulum → Ayarlar)", 2); return }
        if (!appInfo.windowed) { logEvent("Açılmadı (ekran dışı): " + settings.plotJugglerPath + " " + args.join(" "), 1); return }
        var pid = launcher.start("plotjuggler", settings.plotJugglerPath, args, folder)
        logEvent(pid > 0 ? "PlotJuggler açılıyor: " + shortPath(args[2]) : "PlotJuggler açılamadı", pid > 0 ? 1 : 3)
    }

    // --- comparing two options on the same frames (spec 8b; Vision m12 §24–§26) ---------------------------------
    // the chain's "karsilastirma" status: evre a / b / metrikler, yuzde, kalan_s; durum "bitti" with its folder; live:
    // son (the newest frame's two outputs) and metrikler (the last 30 s)
    readonly property var comparison: (replaying ? chainHeard : vision.live) && vision.comparisonPart ? vision.comparisonPart : null
    readonly property bool comparing: comparison !== null && comparison.durum !== "bitti" && comparison.durum !== "durduruldu"
                                      && comparison.durum !== "hata"
    readonly property string comparisonFolder: comparison !== null && comparison.durum === "bitti" && comparison.klasor ? comparison.klasor : ""
    onComparisonFolderChanged: if (comparisonFolder !== "") {
        timeline.loadCompare(comparisonFolder)
        logEvent("Karşılaştırma bitti: " + shortPath(comparisonFolder), 0)
    }
    // the trial a recorded comparison runs on when nothing plays: the one chosen in Kayıtlar
    property string chosenTrial: ""
    function startCompare(slot, a, b, live) {
        var f = live ? { komut: "compare", tur: "canli", yuva: slot, b: b } : { komut: "compare", yuva: slot, a: a, b: b }
        if (!live && !replaying) f.deneme = chosenTrial
        askChain(f, (live ? "canlı karşılaştırma " : "karşılaştırma ") + pipeline.slotNameOf(slot) + ": " + (live ? "" : a + " ↔ ") + b)
    }
    function stopCompare() { askChain({ komut: "compare", dur: true }, "karşılaştırmayı durdur") }

    // --- spec 12: new blocks and the preset (Vision m12 §27–32) ---------------------------------------------------
    // the preset's state: in every status packet and every answer (ayarlar.preset): name, label, changed, what changed,
    // whether Kaydet can write and why not
    // only from the status packets (an old answer of another chain is not what runs)
    readonly property var presetState: vision.live && vision.presetPart ? vision.presetPart : null
    property bool reverting: false
    property var saveAsAnswer: ({})       // the last save_as answer: tamam, mesaj, var, zaman, oneri
    property var blockWork: ({})          // slot -> {state: "template" | "testing" | "ok" | "refused", yol, kart, mesaj, istek}
    // the number of a slot's last "template" or "blok" request (blockWork's istek): an answer to an older one (late, after
    // another file was chosen or attached) is not written to the card
    property int blockRequests: 0
    function setBlockWork(slot, fields) {
        var w = Object.assign({}, blockWork)
        w[slot] = Object.assign({}, w[slot] || {}, fields)
        blockWork = w
    }
    function savePreset() { askChain({ komut: "save" }, "Kaydet (preset)", { kind: "save" }) }
    function savePresetAs(name, description, overwrite) {
        var f = { komut: "save_as", ad: name, ustune_yaz: overwrite === true }
        if (description !== "") f.aciklama = description
        saveAsAnswer = {}
        askChain(f, "Farklı kaydet: " + name + (overwrite ? " (üstüne yaz)" : ""), { kind: "save_as", name: name, description: description })
    }
    function revertPreset() {
        reverting = true
        askChain({ komut: "revert" }, "Geri al (preset)", { kind: "revert" })
    }
    function startFromTemplate(slot) {
        var n = ++blockRequests
        setBlockWork(slot, { state: "template", mesaj: "şablon kopyalanıyor…", yol: "", kart: null, istek: n })
        askChain({ komut: "template", yuva: slot }, "Şablondan başla: " + pipeline.slotNameOf(slot), { kind: "template", slot: slot, istek: n })
    }
    function attachBlock(slot, path) {
        var n = ++blockRequests
        setBlockWork(slot, { state: "testing", mesaj: "sınanıyor… (eski blok sürüyor)", yol: path, istek: n })
        askChain({ komut: "blok", blok: slot, yol: path }, "Tak: " + pipeline.slotNameOf(slot) + " ← " + shortPath(path),
                 { kind: "blok", slot: slot, yol: path, istek: n })
    }
    function setBlockSetting(slot, name, value) {
        askChain({ komut: "ayar", yuva: slot, ad: name, deger: value }, pipeline.slotNameOf(slot) + " " + name + " " + Theme.num(value, 2))
    }
    function chainAnswer(kind, a, number) {
        if (kind.kind === "model") {
            if (number === modelAsked && a.tamam !== true && a.siniflar) modelClasses = classesToChoose(kind.yol, a.siniflar)
            return
        }
        if ((kind.kind === "save" || kind.kind === "save_as") && a.tamam === true) presets.reload()   // the list shows it
        if (kind.kind === "revert") reverting = false
        else if (kind.kind === "save_as") {
            saveAsAnswer = a
            if (a.var === true)
                confirmDialog.ask(kind.name + " zaten var", kind.name + " zaten var (" + (a.zaman || "") + "). Üstüne yazılsın mı?",
                                  "Üstüne yaz", "saveAsOverwrite", { name: kind.name, description: kind.description })
        } else if (kind.kind === "save" && a.tamam !== true && a.degismis === true) {
            // the preset's file was changed by hand after the chain opened it; written over only
            // when asked
            confirmDialog.ask("Dosya elle değişmiş", "Preset dosyası zincir başladıktan sonra elle değişmiş" + (a.zaman ? " (" + a.zaman + ")" : "")
                              + ". Kaydet o değişikliğin üstüne yazar. Üstüne yazılsın mı?", "Üstüne yaz", "saveOverwrite")
        } else if ((kind.kind === "template" || kind.kind === "blok")
                   && (blockWork[kind.slot] === undefined || blockWork[kind.slot].istek !== kind.istek)) {
            // a late answer: another file was chosen or attached on the card meanwhile, which waits for its own answer
            // (the answer still goes to Olaylar)
        } else if (kind.kind === "template") {
            setBlockWork(kind.slot, a.tamam ? { state: "template", yol: a.yol || "", kart: a.kart || null, mesaj: a.mesaj }
                                            : { state: "refused", mesaj: a.mesaj, yol: "" })
            if (a.tamam && a.yol) blockFile.read(a.yol, settings.visionDir)   // its card then follows the file
        } else if (kind.kind === "blok") {
            setBlockWork(kind.slot, { state: a.tamam ? "ok" : "refused", mesaj: a.mesaj })
        }
    }
    // "Kendi .py dosyam…" and a dropped file: its header is read without running it, then "Tak" sends it
    property string portalPurpose: "model"
    function chooseBlockFile(slot) {
        portalPurpose = "block:" + slot
        portal.chooseFile(pipeline.slotNameOf(slot) + " için blok dosyası seç", "Python blok dosyası (.py)", ["*.py"])
    }
    function blockFileChosen(slot, path) {
        setBlockWork(slot, { state: "chosen", yol: path, mesaj: "", kart: null, istek: 0 })   // waits for its own Tak
        blockFile.read(path, settings.visionDir)
    }
    // spec 13: "Kendi rota dosyam…": m06's route check first (sim_rota --denetle; errors by line number); only a
    // route without errors goes to the person (its full path, as sim_rota sends an own file)
    property string pendingOwnRoute: ""
    function chooseOwnRoute() {
        portalPurpose = "route"
        portal.chooseFile("Rota dosyası seç", "Rota dosyası (.txt)", ["*.txt"])
    }
    function ownRouteChosen(path) {
        pendingOwnRoute = path
        logEvent("Rota denetleniyor: " + shortPath(path), 1)
        setupCheck.checkRoute(settings.autopilotDir, path)
    }
    Connections {
        target: setupCheck
        function onRouteChecked(route, ok) {
            if (route !== root.pendingOwnRoute) return
            root.pendingOwnRoute = ""
            var r = setupCheck.routeResult
            if (!ok) {
                root.logEvent("Rota gönderilmedi: " + (setupCheck.routeError !== "" ? setupCheck.routeError
                              : (r.errors || []).map(function (e) { return "satır " + e.line + ": " + e.text }).join(" · ")), 2)
                return
            }
            var sent = scene.startRoute(r.file || route)
            root.logEvent(sent ? "Kendi rota dosyası başlatıldı: " + root.shortPath(r.file || route) : "Rota gönderilemedi (Gazebo dinlenmiyor)", sent ? 1 : 2)
        }
    }
    // Kurulum: the setup check runs once when the view is first opened (it changes nothing), again with its button
    onViewChanged: if (view === "kurulum" && !setupCheck.running && setupCheck.finishedAt === "" && setupCheck.error === "") checkSetup()
    function checkSetup() { setupCheck.run(settings.autopilotDir); repoVersions.read(settings.autopilotDir, settings.visionDir) }

    // Model yükle's recent files (the five newest), as file windows remember them
    property var recentModels: []
    function rememberModel(path) {
        var list = [path].concat(recentModels.filter(function (p) { return p !== path })).slice(0, 5)
        recentModels = list
        layoutStore.write("recentModels", list.join("\n"))
    }

    // --- recording and the records (spec 8, task group 6) ----------------------------------------------------------------
    // A recording runs while sim_kayit runs (the process finder, in this Gazebo partition) or while the program this
    // interface started has not ended: found again after a reopening. Not the link denemeler/aktif: a sim_kayit that died
    // suddenly (kill -9, the power) leaves it behind, and the button would only stop, for good, with nothing to stop.
    // processes.kinds, not isRunning: a binding follows properties, never a call's result (it showed no sim_kayit
    // started in a terminal before its folder, and once it had, it kept showing it after it ended)
    readonly property bool recording: sim && (processes.kinds.indexOf("sim_kayit") >= 0 || records.jobs.indexOf("sim_kayit") >= 0)
    property double recordStartSim: -1   // the sim time the interface first saw the recording (when no Kayıt message)
    onRecordingChanged: {
        recordStartSim = recording && simStatus.running ? simStatus.simTime : -1
        if (!recording) recordStopCheck.stop()
        records.refresh()
    }
    // the clock on the button: the Kayıt message's sim duration (m06 Adım 51), else since the interface saw it start
    readonly property int recordSeconds: {
        // refreshCount: re-read five times a second (messageOf itself is not a binding)
        var out = refreshCount >= 0 && recording ? simBlocks.messageOf("kayit").output : undefined
        if (out && out.duration_s !== undefined && out.duration_s !== null) return Math.floor(out.duration_s)
        return recording && recordStartSim >= 0 && simStatus.running ? Math.max(0, Math.floor(simStatus.simTime - recordStartSim)) : 0
    }
    readonly property bool simUp: simStatus.running || processes.px4Running
    RecordDialog { id: recordDialog; root: root }
    SaveAsDialog { id: saveAsDialog; root: root }
    function askSaveAs() {
        if (presetState === null) return
        saveAsDialog.ask(presetState.kaynak === "kendi" ? presetState.ad : presetState.ad + "_benim")
    }
    Shortcut { sequence: "Ctrl+S"; enabled: !root.tourOpen && root.presetState !== null && root.presetState.kaydet === true; onActivated: root.savePreset() }
    Shortcut { sequence: "Ctrl+Shift+S"; enabled: !root.tourOpen && root.presetState !== null; onActivated: root.askSaveAs() }
    function toggleRecording() {
        if (recording) { stopRecording(); return }
        if (!simUp) { logEvent("Kayıt: önce simi aç (sim_kayit açık bir PX4'ü kaydeder)", 2); return }
        recordDialog.ask(runningPreset !== "" && runningPreset.indexOf("/") < 0 ? runningPreset : "deneme")
    }
    // a text as one word of a terminal line that is shown: inside "…" bash changes $ ` \ and !, inside '…'
    // nothing (only a ' must be written outside). Never used to start a program: its arguments go as they are
    function terminalWord(text) { return /["$`\\!]/.test(text) ? "'" + text.replace(/'/g, "'\\''") + "'" : "\"" + text + "\"" }
    // purpose: optional, sim_kayit --amac="<purpose>" (onto the trial's card); empty: no option. One word with "=":
    // a purpose that starts with "-" would be another option to sim_kayit's argument reader
    // video: an option of the catalogue's Kayıt card (sim_kayit --video); "" or "yayin": sim_kayit's own default
    function startRecording(name, purpose, video) {
        var clean = records.cleanName(name)
        if (clean === "") clean = "deneme"
        var aim = (purpose || "").trim()
        var program = m06Program("sim_kayit", settings.recordCommand)
        if (program === "") return
        var options = (aim !== "" ? ["--amac=" + aim] : []).concat(video && video !== "yayin" ? ["--video=" + video] : [])
        var pid = launcher.start("sim_kayit", program, [clean].concat(options))
        if (pid <= 0) { logEvent("Kayıt başlatılamadı: " + settings.recordCommand, 3); return }
        records.watchJob("sim_kayit", pid, launcher.lastLog, { name: clean })
        logEvent("Kayıt başlıyor: " + shortCommand(settings.recordCommand) + " " + clean + (aim !== "" ? " --amac=" + terminalWord(aim) : "")
                 + (video && video !== "yayin" ? " --video=" + video : "") + " (günlük " + shortPath(launcher.lastLog) + ")", 1)
        if (!chainRunning) logEvent("Zincir çalışmıyor: zincirin kaydı bu denemeye girmez (girmesi için kayıt sürerken zinciri başlat)", 1)
    }
    // Ö1: the running chain writes its record into the trial folder: asked whoever started the recording and whichever
    // comes first, the folder or the chain (the finder sees a new chain up to 1 s late, and a chain started
    // during a recording opens a folder of its own, it never reads denemeler/aktif), once per chain process and folder.
    // Asked after the chain's first status packet: its settings channel opens with it, an earlier request is lost.
    // Not asked: in a playback (replaying turns true only after the first packet, the packet itself says it), when the
    // chain says it already records there (it would refuse), and a chain that comes after the folder while no sim_kayit
    // runs (a crashed one leaves denemeler/aktif behind, an old trial; a new sim_kayit changes it a moment after its start)
    property string chainRecordFolder: ""
    property int chainRecordPid: -1
    readonly property string activeTrial: records.activeFolder
    onActiveTrialChanged: { if (activeTrial !== "") lastTrial = activeTrial; trialEnd.restart(); askChainRecord() }
    onChainSpokeChanged: if (processes.isRunning("sim_kayit")) askChainRecord()
    function askChainRecord() {
        if (activeTrial === "" || !chainSpoke || vision.replayPart) return
        if (activeTrial === chainRecordFolder && chainPid === chainRecordPid) return
        if (vision.fieldText("kayit") === activeTrial) return
        chainRecordFolder = activeTrial
        chainRecordPid = chainPid
        askChain({ komut: "kayit", klasor: activeTrial }, "zincirin kaydı deneme klasörüne (" + shortPath(activeTrial) + ")")  // its answer too
    }
    // the recording ended (denemeler/aktif is gone): a chain that still writes into that trial is asked once to go on in
    // a new folder of its own (m12 requirement 8: klasor null). Not asked when its record is elsewhere by then (the user
    // moved it). 1.5 s later: the finder (every 1 s) has seen a chain that ended with the recording, and a link that was
    // missing only for a moment is back (the chain could not return: it never overwrites its files)
    property string lastTrial: ""
    Timer { id: trialEnd; interval: 1500; onTriggered: root.askChainLeave() }
    function askChainLeave() {
        if (activeTrial !== "" || lastTrial === "" || !chainSpoke || vision.fieldText("kayit") !== lastTrial) return
        askChain({ komut: "kayit", klasor: null }, "biten denemeye artık yazma (" + shortPath(lastTrial) + ")")
    }
    function stopRecording() {
        var n = processes.interrupt("sim_kayit")
        if (n === 0 && records.interruptJob("sim_kayit")) n = 1
        logEvent(n > 0 ? "Kayıt durduruluyor: sim_kayit'e Ctrl+C (SIGINT); özeti sim_kayit yazar" : "Durdurulacak sim_kayit bulunamadı", n > 0 ? 1 : 2)
        if (n > 0) recordStopCheck.restart()
    }
    Timer { id: recordStopCheck; interval: 20000; onTriggered: if (root.recording) root.logEvent("Kayıt 20 sn'de kapanmadı; günlüğü (sim_kayit): (" + root.shortPath(launcher.logDir) + ")", 2) }
    function shortCommand(c) { return c.indexOf("/") >= 0 ? c.substring(c.lastIndexOf("/") + 1) : c }
    // m06's short commands (sim_kayit, ozet, karsilastir) are found as the sim's helpers are: on PATH, else in
    // ~/.local/bin (kur.sh's folder; an interface opened from the menu may have a PATH without it); "" and the event
    // that says to run kur.sh when there is none
    function m06Program(kind, command) {
        var program = simHelpers.resolve(command)
        if (program === "") logEvent(simHelpers.notFound(kind, command), 3)
        return program
    }

    // opening a file or a folder with the desktop's own program; an off-screen run never opens one, it only says what
    // it would have run (the tests read it from the events)
    function openPath(path, what) {
        if (!appInfo.windowed) { logEvent("Açılmadı (ekran dışı): xdg-open " + path, 1); return }
        var pid = launcher.start("xdg-open", "xdg-open", [path])
        logEvent(pid > 0 ? what + " açılıyor: " + shortPath(path) : what + " açılamadı: " + shortPath(path), pid > 0 ? 1 : 3)
    }
    function openPlotJuggler(folder) {
        var args = ["-n", "-l", "plotjuggler_karsilastir.xml"]
        if (settings.plotJugglerPath === "") { logEvent("PlotJuggler'ın dosyası ayarlarda yok (Kurulum → Ayarlar)", 2); return }
        if (!appInfo.windowed) { logEvent("Açılmadı (ekran dışı): cd " + folder + " ; " + settings.plotJugglerPath + " " + args.join(" "), 1); return }
        var pid = launcher.start("plotjuggler", settings.plotJugglerPath, args, folder)
        logEvent(pid > 0 ? "PlotJuggler açılıyor: " + shortPath(folder) : "PlotJuggler açılamadı", pid > 0 ? 1 : 3)
    }
    // Özeti aç: ozet.txt; without it ozet writes it first
    function openSummary(row, again) {   // again: written anew from the trial's files (after the sim's programs changed)
        if (row.hasSummaryText && again !== true) { openPath(row.folder + "/ozet.txt", "Özet"); return }
        if (records.jobRunning("sim_ozet")) { logEvent("sim_ozet zaten çalışıyor", 2); return }
        var program = m06Program("sim_ozet", settings.summaryCommand)
        if (program === "") return
        var pid = launcher.start("sim_ozet", program, [row.folder])
        if (pid > 0) records.watchJob("sim_ozet", pid, launcher.lastLog, { folder: row.folder })
        logEvent(pid > 0 ? "Özet yazılıyor: " + shortCommand(settings.summaryCommand) + " " + row.folder : "sim_ozet başlatılamadı", pid > 0 ? 1 : 3)
    }
    property var compareResult: ({})    // the newest karsilastir's {folders, folder}
    function compareTrials(folders, withoutVideo) {
        if (folders.length < 2 || folders.length > 3) { logEvent("Karşılaştır: iki ya da üç deneme seç", 2); return }
        if (records.jobRunning("sim_karsilastir")) { logEvent("Bir karşılaştırma zaten sürüyor", 2); return }
        // the oldest first, in whatever order they were ticked: the report reads "before, after" (a trial's name starts with its time)
        folders = folders.slice().sort(function (a, b) {
            var x = a.substring(a.lastIndexOf("/") + 1), y = b.substring(b.lastIndexOf("/") + 1)
            return x < y ? -1 : x > y ? 1 : 0
        })
        var program = m06Program("sim_karsilastir", settings.compareCommand)
        if (program === "") return
        var options = withoutVideo === true ? ["--video-yok"] : []
        var pid = launcher.start("sim_karsilastir", program, folders.concat(options))
        if (pid > 0) records.watchJob("sim_karsilastir", pid, launcher.lastLog, { folders: folders })
        logEvent(pid > 0 ? "Karşılaştırma başladı: " + shortCommand(settings.compareCommand) + " " + folders.concat(options).join(" ") + " (günlük " + shortPath(launcher.lastLog) + ")"
                         : "sim_karsilastir başlatılamadı: " + settings.compareCommand, pid > 0 ? 1 : 3)
    }
    Connections {
        target: records
        function onJobFinished(kind, ok, message, extra) {
            if (kind === "sim_karsilastir") {
                root.compareResult = ok ? { folders: extra.folders, folder: extra.folder } : ({})
                root.logEvent(ok ? "Karşılaştırma bitti: " + root.shortPath(extra.folder) : message + " (günlük " + root.shortPath(extra.log) + ")", ok ? 0 : 3)
            } else if (kind === "sim_ozet") {
                var row = records.trial(extra.folder)
                root.logEvent(ok ? "Özet yazıldı: " + root.shortPath(extra.folder) : message, ok ? 1 : 3)
                if (ok) root.openPath(extra.folder + "/ozet.txt", "Özet")
            } else if (kind === "sim_kayit") {
                root.logEvent("sim_kayit bitti (" + (ok ? "özeti yazdı" : message) + ")", ok ? 1 : 2)
            } else if (kind === "vision_zinciri") root.chainEnded(ok, message, extra)
        }
        function onDiskWarningStarted() {
            root.logEvent("Disk: kayıtlar " + Theme.num((records.trialBytes + Math.max(0, records.gazeboBytes)) / 1e9, 1)
                          + " GB, 20 GB'ı geçti (arayüz hiçbir şey silmez; eski denemeleri taşı ya da sil)", 2)
        }
    }

    // --- status lamps: one list, used by the Durum group and its pop-up -------------------------------------------------
    property double lastLossMs: 0       // when the person was last lost (sim: sim_kutu_paylas's share; real: detection)
    property int lossCount: 0
    // sim: rough check from the poses (hip point only), used while sim_kutu_paylas does not run
    readonly property bool inFrameSim: {
        if (!scene.droneSeen || !scene.personSeen) return false
        var vertAngle = Math.atan2(scene.droneHeight - 1.0, scene.groundDistance) * 180 / Math.PI
        return Math.abs(scene.bearing) < Theme.hfov / 2 && Math.abs(vertAngle - Theme.cameraTilt) < Theme.vfov / 2
    }
    // the picture's size the boxes are in: the camera's own while it streams; else the last live
    // frame's, else the camera of the sim the interface opened, else the sim's default (the real camera's, 1920×1080)
    readonly property size liveFrame: camera.live && camera.frameWidth > 0 && camera.frameHeight > 0
                                      ? Qt.size(camera.frameWidth, camera.frameHeight) : Qt.size(0, 0)
    property size lastLiveFrame: Qt.size(0, 0)   // forgotten when the interface opens a sim: that sim's camera is newer
    onLiveFrameChanged: if (liveFrame.width > 0) lastLiveFrame = liveFrame
    function frameSizeOf(text) { var p = text.split("x"); return Qt.size(Number(p[0]), Number(p[1])) }
    readonly property size fallbackFrame: lastLiveFrame.width > 0 ? lastLiveFrame
                                          : frameSizeOf(sim && simCameraSize !== "" ? simCameraSize : simControl.defaultCamera)
    readonly property real frameW: liveFrame.width > 0 ? liveFrame.width : fallbackFrame.width
    readonly property real frameH: liveFrame.width > 0 ? liveFrame.height : fallbackFrame.height
    // sim: KADRAJDA / KISMEN / KAYIP from sim_kutu_paylas (spec 4); null while it does not run
    // a playback: the recorded visible share at that moment (gercek_degerler.csv)
    readonly property var liveBadge: sim && scene.boxLive ? geometry.badge(scene.box, frameW, frameH) : null
    readonly property var simBadge: replaying ? (replayValues.visible !== undefined && replayValues.visible !== null ? geometry.badgeOfShare(replayValues.visible) : null)
                                    : liveBadge
    // real flight "(tahmin)": the chain's direction + PX4's attitude and height, flat ground (ViewGeometry)
    readonly property var estimate: !sim && vision.live && vision.targetSeen && mavlink.connected
                                    ? geometry.estimate(vision.direction, mavlink.roll, mavlink.pitch, mavlink.altitude) : { valid: false }
    readonly property bool targetVisible: sim ? (simBadge !== null ? simBadge.visible >= 0.5 : inFrameSim) : vision.targetSeen
    // a playback's losses are the recording's, not the live counter's. The live counter follows the live value
    // only (task group 12): the end of a playback, the recording's "seen" giving way to the live "not seen", is no loss
    readonly property bool liveTargetVisible: sim ? (liveBadge !== null ? liveBadge.visible >= 0.5 : inFrameSim) : !replaying && vision.targetSeen
    onLiveTargetVisibleChanged: if (!replaying && !liveTargetVisible && (sim ? scene.personSeen : vision.live)) { lastLossMs = Date.now(); lossCount++ }
    function recordedLoss() {   // the recording's losses up to the playback's moment: {count, last [s, sim] or -1}
        var n = 0, last = -1, l = timeline.losses
        for (var i = 0; i < l.length; i++) if (l[i].t0 <= replayTime) { n++; last = l[i].t0 }
        return { count: n, last: last }
    }

    // spec 2: one item per thing that can go wrong; level 0 good, 1 no information, 2 warning, 3 fault. An item may
    // carry one action button for its row in the details (action: {id, text}).
    readonly property bool following: mavlink.connected && (mavlink.flightMode === "AUTO FOLLOW" || mavlink.flightMode === "Follow Target")
    readonly property bool chainSends: root.chainRunning && vision.live && vision.fieldText("kip") === "etkin"
    readonly property int senderCount: processes.directionSenders + (chainSends ? 1 : 0)
    // in the sim, the PX4 the process finder found is not the vehicle QGC forwards (another SITL, a real vehicle).
    // Only when its system id is certain (ProcessFinder::systemIdOf) and only after 5 s: the old vehicle's heartbeat
    // lasts 3 s when a sim is opened again. Real flight is not changed.
    readonly property int simSystemId: sim && processes.px4Running ? processes.px4SystemId : -1
    readonly property bool systemDiffers: simSystemId > 0 && mavlink.connected && mavlink.sysId !== simSystemId
    property bool otherVehicle: false
    onSystemDiffersChanged: if (!systemDiffers) otherVehicle = false
    Timer { interval: 5000; running: root.systemDiffers; onTriggered: root.otherVehicle = root.systemDiffers }
    readonly property string otherVehicleText: "simdeki PX4 (instance " + processes.px4Instance + ") sistem " + simSystemId
    // Gazebo's server ended while PX4 runs (it crashed): PX4 waits for it for good, so the sim must be closed and opened
    // again. Not while a sim opens (PX4 first, its server a moment later) nor while one closes (PX4 first)
    property bool gazeboDied: false
    // which graphics card draws the sim: asked once when a world begins to publish
    readonly property bool simPublishes: sim && simStatus.running
    onSimPublishesChanged: if (simPublishes) graphicsCard.ask(settings.autopilotDir); else graphicsCard.clear()
    function cardItem() {
        var weak = graphicsCard.state === "zayif" || graphicsCard.state === "yazilim"
        return { name: "Ekran kartı", shortName: graphicsCard.state === "yazilim" ? "Ekran kartı kullanılmıyor" : "Zayıf ekran kartı",
                 level: weak ? 2 : graphicsCard.state === "iyi" ? 0 : 1,
                 message: (graphicsCard.name !== "" ? graphicsCard.name + " · " : "") + graphicsCard.reason }
    }
    readonly property bool gazeboUp: processes.gzServer
    readonly property bool px4Up: processes.px4Running
    onGazeboUpChanged: {
        gazeboDied = !gazeboUp && processes.px4Running
        if (!gazeboUp && !watchSim) { simSilent.stop(); saySim(false) }
    }
    onPx4UpChanged: if (!px4Up) gazeboDied = false
    // a port is tried once, at the opening
    function portBusy(port) { return "port " + port + " açılamadı (başka bir program kullanıyor): o programı kapatıp arayüzü yeniden aç" }
    readonly property var statusItems: {
        var k = []
        var qgcAction = processes.qgcRunning ? undefined : { id: "qgc", text: "QGC'yi aç" }
        if (sim) {
            var avg = simStatus.speedAverage
            var gazeboAlone = (processes.gzServer || processes.isRunning("gz_gui")) && !processes.px4Running
            k.push(gazeboAlone ? { name: "Sim", shortName: "Gazebo açık kaldı", level: 2, action: { id: "closeGazebo", text: "Gazebo'yu kapat" },
                                   message: "Gazebo çalışıyor ama PX4 kapalı" }
                  : !simStatus.running && simLaunch.opening ? { name: "Sim", shortName: "Sim açılıyor", level: 2,
                                           message: "terminalde açılıyor; PX4 derleniyorsa birkaç dakika sürebilir (\"PX4 SITL\" penceresine bak)" }
                  : !simStatus.running && gazeboDied ? { name: "Sim", shortName: "Gazebo durdu", level: 3, action: { id: "closeSim", text: "Simi kapat" },
                                           message: "Gazebo aniden kapandı, PX4 onu bekliyor: simi kapatıp yeniden aç" }
                  : !simStatus.running ? { name: "Sim", shortName: "Sim kapalı", level: 2,
                                           action: processes.px4Running ? undefined : { id: "openSim", text: "Simi aç" },
                                           message: processes.px4Running ? "PX4 çalışıyor, Gazebo'nun dünyası henüz yayın yapmıyor (açılıyor olabilir)"
                                                                         : "kapalı (bu Gazebo partition'ında sunucu yok" + (processes.partition !== "" ? ": " + processes.partition : "") + ")" }
                  : simStatus.paused ? { name: "Sim", shortName: "Sim duraklatıldı", message: "duraklatıldı (▶ ya da P ile sürer)", level: 2,
                                         action: { id: "closeSim", text: "Simi kapat" } }
                  : { name: "Sim", shortName: "Sim yavaş", level: avg >= 0 && avg < 0.95 ? 2 : 0, action: { id: "closeSim", text: "Simi kapat" },
                      message: "çalışıyor · RTF " + Theme.num(simStatus.speed, 2) + " (1 = gerçek zaman hızı)"
                               + (avg >= 0 ? " · son 10 sn ortalaması " + Theme.num(avg, 2) : " · ortalama ölçülüyor") })
        }
        // before "Sim yavaş" when it is the reason of it: the strip shows the first of the worst
        if (graphicsCard.state !== "") {
            if (cardItem().level === 2 && !simStatus.paused) k.unshift(cardItem()); else k.push(cardItem())
        }
        // said only when there is something wrong: the cards of these two would stay empty with no word of why
        if (!vision.portOpen) k.push({ name: "Vision portu", shortName: "Vision portu açılamadı", level: 3,
                                       message: portBusy(settings.visionStatusPort) + ". Zincirin blokları boş kalır" })
        if (sim && !bridge.portOpen) k.push({ name: "Köprü portu", shortName: "Köprü portu açılamadı", level: 3,
                                              message: portBusy(settings.bridgePort) + ". Takip modu ve Dron kartları boş kalır" })
        var simPx4 = sim && processes.px4Running   // in real flight a SITL left open is not the drone shown
        var px4Where = simPx4 ? "instance " + processes.px4Instance + " · " + root.shortPath(processes.px4Folder) : ""
        k.push(!mavlink.portOpen ? { name: "PX4", shortName: "PX4 portu açılamadı", level: 3,
                                     message: portBusy(mavlink.port) }
              : mavlink.connected && mavlink.duplicateSysId ? { name: "PX4", shortName: "Aynı numarada iki araç", level: 3,   
                    message: "sistem " + mavlink.sysId + " numarasıyla iki PX4 geliyor (saatleri farklı): mod, motorlar, Battery ve konum"
                             + " ikisinden karışık, QGC de ayıramaz. Açık kalan sim varsa onu kapat; yoksa birinin MAV_SYS_ID'sini yalnız yerde, motorlar dururken değiştir" }
              : mavlink.connected && mavlink.otherSysId !== 0 ? { name: "PX4", shortName: "İki araç", level: 2,   
                    message: "QGC iki araç iletiyor (sistem " + mavlink.sysId + " ve " + mavlink.otherSysId + "): yalnız sistem " + mavlink.sysId
                             + " gösteriliyor (ilk duyulan). QGC'de de sistem " + mavlink.sysId + " seçili mi, bak"
                             + (root.otherVehicle ? "; " + root.otherVehicleText + (mavlink.otherSysId === root.simSystemId ? ": gösterilmeyen o" : ": ikisi de değil") : "") }
              : root.otherVehicle ? { name: "PX4", shortName: "Başka araç", level: 2,
                    message: "QGC'nin ilettiği araç sistem " + mavlink.sysId + ", ama " + root.otherVehicleText
                             + ": gösterilen mod, motorlar ve Altitude simin dronunun değil (QGC başka bir aracı iletiyor)" }
              : mavlink.connected ? { name: "PX4", level: 0, message: "bağlı" + (px4Where !== "" ? " (" + px4Where + ")" : " (sistem " + mavlink.sysId + ")") }
              : mavlink.everConnected && mavlink.otherSysId !== 0 ? { name: "PX4", shortName: "Sistem " + mavlink.sysId + " sessiz", level: 2,   
                    message: "sistem " + mavlink.sysId + ": heartbeat kesildi (QGC'de \"Communication lost\"). QGC sistem " + mavlink.otherSysId
                             + " aracını da iletiyor; o gösterilmiyor (QGC'de de ilk duyulan araçta kalınır). Dronun sistem " + mavlink.otherSysId
                             + " ise arayüzü yeniden aç; değilse sistem " + mavlink.otherSysId + " açık kalan bir sim olabilir: kapat" }
              : !processes.qgcRunning ? { name: "PX4", shortName: "QGC kapalı", level: 2, action: qgcAction,
                                         message: (simPx4 ? "PX4 çalışıyor (" + px4Where + ") ama " : "")
                                                  + "QGC kapalı: PX4 bilgisi QGC'nin MAVLink yönlendirmesinden gelir" }
              : { name: "PX4", shortName: "PX4 bilgisi yok", level: 2,
                  message: (simPx4 ? "PX4 çalışıyor, QGC açık ama" : "QGC açık ama")
                           + " bilgi gelmiyor: QGC'de MAVLink yönlendirmesi kapalı ya da PX4 bağlı değil (localhost:" + mavlink.port + ")" })
        // spec 11: the telemetry link (Mission Planner master's quality) and PX4's health (vibration, EKF)
        var hl = mavlink.health.link || ({})
        var hq = hl.quality !== undefined ? hl.quality : -1
        var healthAction = { id: "health", text: "Sağlık'ı aç" }
        k.push(hq < 0 ? { name: "Bağlantı", level: 1, action: healthAction, message: hl.seen ? "PX4'ten heartbeat gelmiyor" : "QGC'den MAVLink gelmiyor" }
              : root.linkOld ? { name: "Bağlantı", shortName: "Bağlantı bilgisi eski", level: 1, action: healthAction,
                                 message: "son değer %" + hq + " · heartbeat yok, son paket " + Theme.num(Math.max(0, hl.lastAgo), 0)
                                          + " sn önce (10 sn'de %0)" }
              : { name: "Bağlantı", shortName: hq === 0 ? "Bağlantı yok" : "Bağlantı %" + hq, action: healthAction,
                  level: root.linkUnsure ? 1 : hq === 0 || hl.bars <= 1 ? 3 : hl.bars === 2 ? 2 : 0,   
                  message: (mavlink.duplicateSysId ? "aynı numarada iki araç, yüzde hesaplanamaz · "
                            : hl.links === 2 && hl.linkQualities.length === 2 ? "iki bağlantı (USB ve telsiz; değilse aynı numarada iki araç) %" + hl.linkQualities.join(" ve %") + ", iyisi gösteriliyor · " : "")
                           + "%" + hq + " (son paketlerde) · kayıp / gelen " + Math.round(hl.lost) + " / " + Math.round(hl.received)
                           + " · açıldığından beri %" + Theme.num(hl.qgcPercent || 0, 1) + " kayıp (QGC bunu gösterir)" })
        k.push(healthItem(healthAction))
        // in the sim the GPS is simulated and always good: said only when something is wrong with it
        var gps = gpsItem()
        if (!sim || gps.level >= 2) k.push(gps)
        // opened after QGC, PX4's mode list never came: an external mode has no name ("Dış mod 1")
        var unnamed = mavlink.connected && mavlink.modes.length === 0 && mavlink.flightMode.indexOf("Dış mod") === 0
        // two PX4 with one number: the mode and the motors on the screen are now one's, now the other's
        var mixed = mavlink.connected && mavlink.duplicateSysId ? "hangi aracınki belli değil: aynı numarada iki araç var · son gelen: " : ""
        k.push({ name: "Uçuş modu", level: mavlink.connected && mixed === "" ? 0 : 1,
                 message: !mavlink.connected ? "—" : mixed + mavlink.flightMode + (unnamed ? " (PX4'ün mod listesi gelmedi: arayüz QGC'den sonra açıldı;"
                                                                                + " adı için QGC'yi kapatıp aç)" : "") })
        var sender = processes.directionSender
        var visionText = vision.live ? "Vision durumu " + Theme.num(vision.frameRate, 0) + " paket/sn"
                                       + (vision.ageMs >= 0 ? " · gecikme " + Math.round(vision.ageMs) + " ms" : "") : ""
        var direction = sender !== "" || vision.live
        var noDirection = "yön gönderen yok (Yön gönderici, Vision zinciri ya da AF_LOS test göndericisi çalışmıyor)"
        var directionText = !direction ? noDirection
                            : (sender !== "" ? sender + " çalışıyor" : "yön gönderen yok") + (visionText !== "" ? " · " + visionText : "")
        // in the sim Follow Target's input is the person's position (sim_konum_paylas), not a direction; while
        // following, the active mode's own input missing is orange. Real flight is not changed.
        var position = sim && processes.kinds.indexOf("sim_konum_paylas") >= 0
        var positionText = !sim ? "" : position ? " · Konum gönderici (sim_konum_paylas) çalışıyor (Follow Target için)"
                                                : " · Konum gönderici (sim_konum_paylas) çalışmıyor"
        k.push(root.senderCount > 1 ? { name: "Hedef bilgisi", shortName: "İki yön gönderici", level: 3,
                                         message: "PX4'e (14540) birden çok gönderici: " + sender }
              : root.twoChains ? { name: "Hedef bilgisi", shortName: "İki Vision zinciri", level: 2,
                                   message: "İki Vision zinciri birden çalışıyor: kartlar ikisini karışık gösterir, ayarlar yalnız ilk açılana gider. "
                                            + "Fazla olanı kendi terminalinde Ctrl+C ile durdur" }
              : vision.live && vision.error !== "" ? { name: "Hedef bilgisi", shortName: "Vision hatası", level: 3,
                                                       message: "Vision zinciri hata bildiriyor: " + vision.error }
              // the detector is the sim's own true box, and the program that sends it does not run: the chain finds nobody
              : sim && vision.live && !root.replaying && vision.slotInfo("algilayici").option === "kusursuz_kutu"
                && processes.kinds.indexOf("sim_kutu_paylas") < 0
                ? { name: "Hedef bilgisi", shortName: "Ground truth kutusu yok", level: 2,
                    message: "İnsanı bul bloğu simin gerçek kutusunu kullanıyor ama sim_kutu_paylas çalışmıyor, insan bulunamaz (Ground truth kartında Başlat) · " + directionText }
              : sim && root.following && mavlink.flightMode === "AUTO FOLLOW" && !direction
                ? { name: "Hedef bilgisi", shortName: "Yön gönderen yok", level: 2,
                    message: "AUTO FOLLOW için " + noDirection + positionText }
              : sim && root.following && mavlink.flightMode === "Follow Target" && !position
                ? { name: "Hedef bilgisi", shortName: "Konum gönderen yok", level: 2,
                    message: "Follow Target için Konum gönderici (sim_konum_paylas) çalışmıyor (Konum kaynağı kartında Başlat) · " + directionText }
              : direction || position ? { name: "Hedef bilgisi", level: 0, message: directionText + positionText }
              : { name: "Hedef bilgisi", shortName: "Hedef bilgisi yok", level: root.following ? 2 : 1, message: noDirection + positionText })
        k.push({ name: "Motorlar", message: !mavlink.connected ? "—" : mixed + (mavlink.armed ? "çalışıyor" : "durgun")
                 + (mavlink.qgc.altitude && mavlink.qgc.altitude.has ? " · " + Theme.num(mavlink.altitude, 1) + " m" : " · Altitude —"), level: mavlink.connected && mixed === "" ? 0 : 1 })
        k.push(camera.live ? { name: "Kamera", message: "canlı · " + Theme.num(camera.frameRate, 0) + " FPS", level: 0 }
              : { name: "Kamera", shortName: "Görüntü gelmiyor", message: sim ? "görüntü gelmiyor (Gazebo kamerası)" : "görüntü gelmiyor (gerçek uçuşta görüntü aktarımı henüz yok)",
                  level: sim && simStatus.running ? 2 : 1 })
        if (sim) {
            k.push(root.twoRecorders ? { name: "Kayıt", shortName: "İki kayıt", level: 2,
                                         message: "İki kayıt birden çalışıyor: Vision zinciri yalnız son başlayana yazar, öncekinin algilama.csv'si yarım kalır. "
                                                  + "Fazla olanı kendi terminalinde Ctrl+C ile durdur; buradaki Kayıt düğmesi ikisini de durdurur" + (root.recordWarning !== "" ? " · " + root.recordWarning : "") }
                 : root.recordWarning !== "" ? { name: "Kayıt", shortName: "Kayıt eksik", level: 2, message: root.recordWarning }
                 : { name: "Kayıt", level: root.recording ? 0 : 1,
                     message: root.recording ? "sim_kayit sürüyor" + (root.activeTrial !== "" ? ": " + root.shortPath(root.activeTrial)
                                                : processes.detailOf("sim_kayit") !== "" ? ": " + processes.detailOf("sim_kayit") : "") : "kayıt yok" })
        }
        // the records' disk (spec 8): trials + Gazebo's own logs against 20 GB, measured every 5 min
        var used = records.trialBytes >= 0 ? records.trialBytes + Math.max(0, records.gazeboBytes) : -1
        k.push({ name: "Disk", shortName: "Disk dolu", level: used < 0 ? 1 : records.diskWarning ? 2 : 0,
                 message: used < 0 ? "ölçülüyor" : "kayıtlar " + Theme.num(used / 1e9, 1) + " GB / " + Theme.num(records.diskLimit / 1e9, 0) + " GB"
                                                   + (records.diskWarning ? " (eski denemeleri taşı ya da sil; arayüz silmez)" : "") })
        if (!sim) {
            k.push(batteryItem())
            k.push(radioItem())
        }
        return k
    }
    // Batarya (spec 9): the worse of PX4's own warning level (BATTERY_STATUS.charge_state) and the interface's
    // thresholds; an old value (or any with no link) is only the last value, grey, never good
    readonly property var batteryWords: ["", "", "düşük", "kritik", "acil", "arızalı", "sağlıksız", "şarj oluyor"]
    function batteryItem() {
        // old after 3 of its measured intervals, at least 5 s (mavlink.batteryStale; a slow radio sends it every
        // 3.5 s and rarer, a fixed 5 s made it grey and green in turn); "bağlantı yok" only when the heartbeat is gone
        var known = mavlink.battery >= 0 || mavlink.batteryState > 0
        var text = (mavlink.battery >= 0 ? "%" + mavlink.battery : "kalan bilinmiyor")
                   + (mavlink.batteryState >= 2 ? " · PX4: " + batteryWords[mavlink.batteryState] : "")
        if (known && (!mavlink.connected || mavlink.batteryStale))
            return { name: "Battery", shortName: "Battery bilgisi eski", level: 1,
                     message: "son değer " + text + " · " + Theme.num(Math.max(0, mavlink.batteryAge), 0) + " sn önce"
                              + (mavlink.connected ? " (bağlantı var; Battery bilgisi " + Theme.num(mavlink.batteryInterval, 1)
                                                     + " sn'de bir geliyordu)" : " (bağlantı yok)") }
        var own = mavlink.battery < 0 ? 0 : mavlink.battery < 20 ? 3 : mavlink.battery < 35 ? 2 : 0
        var px4 = mavlink.batteryState === 2 ? 2 : mavlink.batteryState >= 3 && mavlink.batteryState <= 6 ? 3 : 0
        return { name: "Battery", shortName: "Battery " + (mavlink.battery >= 0 ? "%" + mavlink.battery : batteryWords[mavlink.batteryState]),
                 message: known ? text : "—", level: known ? Math.max(own, px4) : 1 }
    }
    // PX4's GPS (GPS_RAW_INT), by the limits PX4 itself has for using it (health.h, gpsLevel)
    function gpsItem() {
        var g = mavlink.qgc.gps
        if (!g || !g.has) return { name: "GPS", level: 1, message: "—" }
        var text = (g.text !== "" ? g.text + " uydu · " : "") + g.fixText + (g.hdop !== "" ? " · HDOP " + g.hdop.replace(".", ",") : "")
        if (!mavlink.connected || g.stale)
            return { name: "GPS", shortName: "GPS bilgisi kesildi", level: mavlink.connected ? 2 : 1,
                     message: "son değer " + text + (mavlink.connected ? " (bağlantı var, GPS bilgisi gelmiyor)" : " (bağlantı yok)") }
        return { name: "GPS", shortName: g.level === "bad" ? "GPS konumu yok" : "GPS zayıf", message: text,
                 level: g.level === "bad" ? (mavlink.armed ? 3 : 2) : g.level === "warn" ? 2 : 0 }   // indoors, on the bench: no fault
    }
    // Telsiz (spec 9): coloured by the worse of the two fade margins the Sağlık panel shows (health.h, radioLevel):
    // "yerde" is what the ground radio hears, "dronda" what the radio on the drone hears
    function radioItem() {
        var r = mavlink.health.radio || ({})
        if (!r.seen) return { name: "Telsiz", shortName: "Telsiz", message: "—", level: 1 }
        var db = function (v) { return v === null || v === undefined ? "bilinmiyor" : Theme.num(v, 1) + " dB" }
        var text = "pay: yerde " + db(r.localMargin) + " · dronda " + db(r.remoteMargin)
        if (mavlink.radioAge > 5 || !mavlink.connected)
            return { name: "Telsiz", shortName: "Telsiz bilgisi eski", level: 1,
                     message: "son değer " + text + " · " + Theme.num(Math.max(0, mavlink.radioAge), 0) + " sn önce" }
        return { name: "Telsiz", shortName: r.level === "bad" ? "Telsiz çok zayıf" : "Telsiz zayıf",
                 message: text + " · hatalı paket " + mavlink.radioErrors,
                 level: r.level === "bad" ? 3 : r.level === "warn" ? 2 : r.level === "good" ? 0 : 1 }
    }
    // spec 11: the last link quality is old from 3 s without a heartbeat (QGC: "Communication lost") until Mission
    // Planner's 0 % at 10 s without a packet: grey, never green (the rule of Batarya and Telsiz)
    readonly property bool linkUnsure: linkOld || (mavlink.connected && mavlink.duplicateSysId)   // grey: old, or of two PX4
    readonly property bool linkOld: !mavlink.connected && mavlink.health.link !== undefined && mavlink.health.link.quality > 0
    readonly property var statusHeadline: statusSummary.headline(statusItems)
    // Durum's Sağlık item: the worst of vibration (accel, clipping) and the EKF; old or missing values give no colour
    function healthItem(action) {
        var v = mavlink.health.vibration || ({}), e = mavlink.health.ekf || ({})
        var levelOf = function (n) { return n === "good" ? 0 : n === "warn" ? 2 : n === "bad" ? 3 : 1 }
        var parts = [], level = -1
        var names = { vel_ratio: "hız", pos_horiz_ratio: "yatay konum", pos_vert_ratio: "dikey konum", mag_ratio: "pusula", hagl_ratio: "yere uzaklık" }
        if (e.seen && !e.stale) {
            var worstRatio = null
            for (var i = 0; i < e.ratios.length; i++) {
                var r = e.ratios[i]
                if (r.value !== null && r.value !== undefined && r.field !== "tas_ratio" && (worstRatio === null || r.value > worstRatio.value)) worstRatio = r
            }
            if (e.problems.length > 0) parts.push("EKF: " + e.problems.join(", "))
            else if (worstRatio !== null) parts.push("EKF: " + names[worstRatio.field] + " " + Theme.num(worstRatio.value, 2))
            level = Math.max(level, levelOf(e.level))
        }
        if (v.seen && !v.stale) {
            parts.push("titreşim: ivme " + Theme.num(v.accel, 1) + " m/s²" + (v.clippingLevel !== "good" ? ", clipping" : ""))
            level = Math.max(level, levelOf(v.level))
        }
        if (level < 0)
            return { name: "Sağlık", level: 1, action: action,
                     message: !e.seen && !v.seen ? "veri yok (VIBRATION, ESTIMATOR_STATUS gelmedi)" : "bayat (son değerler eski)" }
        return { name: "Sağlık", shortName: level >= 2 ? parts[0] : "Sağlık", level: level === 1 ? 0 : level, action: action, message: parts.join(" · ") }
    }
    function statusItem(name) {
        for (var i = 0; i < statusItems.length; i++) { if (statusItems[i].name === name) return statusItems[i] }
        return null
    }
    function findEvent(text) {
        for (var i = 0; i < eventList.count; i++) { if (eventList.get(i).message.indexOf(text) >= 0) return true }
        return false
    }
    function shortPath(path) { return path.indexOf(appInfo.home) === 0 ? "~" + path.substring(appInfo.home.length) : path }
    function statusAction(id) {
        if (id === "health") { openHealth(); return }
        if (id === "qgc") openQgc()
        else if (id === "openSim") openSimDialog()
        else if (id === "closeSim") confirmDialog.ask("Sim kapatılsın mı?", stopAll.summary(0), "Simi kapat", "closeSim")
        else if (id === "closeGazebo") confirmDialog.ask("Gazebo kapatılsın mı?", "PX4 olmadan çalışan Gazebo'ya (bu arayüzün siminin sunucusu ve penceresi) Ctrl+C (SIGINT) gider; 5 sn'de kapanmazsa SIGTERM.", "Gazebo'yu kapat", "closeGazebo")
    }
    ConfirmDialog {
        id: confirmDialog
        onAccepted: {
            if (actionId === "closeSim") root.closeSim()
            else if (actionId === "closeGazebo") root.closeGazebo()
            else if (actionId === "switchPreset") { root.stopChain(); presetRestart.restart() }
            else if (actionId === "positionError") simHelpers.positionError = confirmDialog.extra
            else if (actionId === "replay") { root.stopChain(); replayRestart.restart() }
            else if (actionId === "saveAsOverwrite") root.savePresetAs(confirmDialog.extra.name, confirmDialog.extra.description, true)
            else if (actionId === "saveOverwrite") root.askChain({ komut: "save", ustune_yaz: true }, "Kaydet (preset, üstüne yaz)", { kind: "save" })
            else if (actionId === "active") activeLater.start()
            else if (actionId === "sticksOff") root.setSticks(false)
            else if (actionId === "activeAfterStop") { processes.interrupt("sim_yon_paylas"); processes.interrupt("af_los_sender"); activeLater.start() }
            else if (actionId === "paramWrite") params.write(confirmDialog.extra.name, confirmDialog.extra.text)
            else if (actionId === "paramReset") params.reset(confirmDialog.extra.name)
        }
    }

    // --- the follow mode's AF_ settings on the Takip modu card: sim only, PX4's own px4-param (px4_params.h) -------
    // which parameters are the follow mode's: the param_prefix of its option in the catalogue ("" = none known)
    readonly property string followParamPrefix: {
        var card = catalogCards.takip_modu
        var his = card && card.options ? card.options.filter(function (o) { return o.option === "auto_follow" })[0] : undefined
        return his && his.param_prefix ? String(his.param_prefix) : ""
    }
    Binding { target: params; property: "prefix"; value: root.followParamPrefix }
    // AUTO FOLLOW flies now (the bridge names the running option, else QGC's flight mode): a change is asked first
    readonly property bool autoFollowFlies: sim && ((bridge.live && followInfo.option === "auto_follow")
                                                  || (mavlink.connected && mavlink.flightMode === "AUTO FOLLOW"))
    function askParamWrite(name, typed) {
        var c = params.check(name, typed)
        if (!c.ok || !autoFollowFlies) { params.write(name, typed); return }   // refused: the row says why, nothing is sent
        var now = params.values[name]
        var when = params.meta(name).rebootRequired === true ? "PX4 bu ayarı yalnız açılışta okur: yeni değer sim yeniden açılınca geçerli olur ("
                                                             : "Takip modu yeni değeri canlı, en geç ~1 sn içinde kullanır ("
        confirmDialog.ask(name + " değişsin mi?", "AUTO FOLLOW şu an uçuyor: " + when
                          + (now !== undefined ? params.shortText(name, now) + " → " : "") + params.shortText(name, c.value)
                          + "). pxh>'te param set " + name + " " + c.text + " yazmakla aynıdır.", "PX4'e yaz", "paramWrite",
                          { name: name, text: typed })
    }
    function askParamReset(name) {
        if (!autoFollowFlies) { params.reset(name); return }
        confirmDialog.ask(name + " varsayılana dönsün mü?", "AUTO FOLLOW şu an uçuyor: takip modu varsayılan değeri canlı, en geç ~1 sn içinde kullanır. "
                          + "pxh>'te param reset " + name + " yazmakla aynıdır.", "Varsayılana dön", "paramReset", { name: name })
    }
    Connections {
        target: params
        function onReport(text, kind) { root.logEvent(text, kind) }
    }
    // the card's values come from PX4 while it is open (5 s: a change made in QGC or pxh> shows too, and a PX4 built or
    // rebuilt since: its client and parameters.json are looked for again); none without PX4
    Timer {
        interval: 5000
        repeat: true
        triggeredOnStart: true
        running: root.sim && processes.px4Running && root.selectedBlock === "takip_modu" && root.isShown("blocks")
        onTriggered: { params.setTarget(root.px4TargetFolder, root.px4TargetInstance); params.refresh() }
    }
    readonly property bool px4There: processes.px4Running
    onPx4ThereChanged: if (!px4There) { params.forget(); bridge.forget() }
    function openCode() { codeViewer.openFor(px4TargetFolder) }

    // --- the pipeline and a block's details (open blocks, K12) -------------------------------------------------------
    property string selectedBlock: "algilayici"
    readonly property real tiltDeg: mavlink.attitudeSeen ? Math.acos(Math.cos(mavlink.roll) * Math.cos(mavlink.pitch)) * 180 / Math.PI : 0
    property var pipelineBoxes: []
    property var pipelineArrows: []
    property var simChips: []              // the SİM row and the position line (SimBlocks; sim only)
    property var positionInfo: ({})        // sim_konum_paylas's newest message (the top view draws its position)
    property var followInfo: ({})          // the PX4 bridge's newest "takip_modu" (sim; empty: the bridge does not run)
    property var droneInfo: ({})           // … and "dron"
    // sim_px4_kopru runs (the Takip modu and Dron cards' DURUM row says so) but has sent nothing yet: it waits for PX4.
    // Then the texts say "no message from the bridge", "not running" only when no such process runs
    readonly property bool bridgeRunning: simHelpers.running.indexOf("sim_px4_kopru") >= 0
    readonly property string bridgeSilence: bridgeRunning ? "PX4 köprüsünden mesaj yok (köprü çalışıyor, PX4'ü bekliyor olabilir)"
                                                          : "PX4 köprüsü çalışmıyor (sim_px4_kopru)"
    property var followSeries: ({})        // the last 10 s for the Takip modu / Dron card's graph (only while one is open)
    property var followTransitions: ({})   // how often each change of the follow mode's state machine happened
    property var blockInfo: ({})
    property var streamLines: []           // the Kamera card's "yayın" lines (spec 14c; only while that card is open)
    property string blockFlow: ""          // "Giren: …\nÇıkan: …" of the selected block
    // the selected block's input and output with their live values (BlockIo; only while the card shows)
    property var blockEnds: []
    // what the scene says, for the SİM boxes without a message of their own (Dünya ve insan, Rota)
    function sceneFacts() {
        return { world: settings.world, personHeight: scene.personHeight, sceneLive: scene.live, route: scene.route,
                 section: scene.section, percent: scene.percent, flightMode: mavlink.connected ? mavlink.flightMode : "", replaying: replaying }
    }
    // a block's live values: the chain's slot, or a SİM box's message (m06 Adım 51)
    function infoOf(slot) {
        if (simBlocks.isSimSlotOf(slot)) return simBlocks.cardInfoOf(slot, sceneFacts())
        if (slot === "takip_modu") return followInfo
        if (slot === "dron") return droneInfo
        return vision.live ? vision.slotInfo(slot) : ({})
    }
    function flowOf(slot, packet) {
        if (simBlocks.isSimSlotOf(slot)) return simBlocks.flowTextOf(slot, sceneFacts())
        if (slot === "takip_modu" || slot === "dron") return sim ? bridge.flowTextOf(slot, slot === "takip_modu" ? followInfo : droneInfo, bridgeRunning) : ""
        return vision.live ? pipeline.flowTextOf(slot, packet !== undefined ? packet : vision.packet) : ""
    }
    // the block catalogue as a JS object, made when the catalogue changes (spec 14a: each read of catalog.cards converts
    // the whole of it); Pipeline and SimBlocks have their own copy (main.cpp)
    readonly property var catalogCards: catalog.cards
    // the view Bloklar is on the screen: only then are the boxes, the arrows, the SİM row and the card's values made
    // (m20 "yenileme yükü"); made at once when the view or the card opens, before it is drawn
    readonly property bool blocksOnScreen: inView("blocks")
    readonly property bool blockCardOnScreen: isShown("blocks")
    onBlocksOnScreenChanged: if (blocksOnScreen) refreshPipeline()
    onBlockCardOnScreenChanged: if (blockCardOnScreen) refreshPipeline()
    // counts the refreshes: what reads a message five times a second depends on it (messageOf itself is no binding)
    property int refreshCount: 0
    property string recordWarning: ""
    // two recorders or two chains at once spoil each other's work. Told after 5 s: while the preset is changed the old
    // chain may still be there when the new one starts
    readonly property bool manyRecorders: sim && processes.counts.sim_kayit > 1
    readonly property bool manyChains: processes.counts.vision_zinciri > 1
    property bool twoRecorders: false
    property bool twoChains: false
    onManyRecordersChanged: if (!manyRecorders) twoRecorders = false
    onManyChainsChanged: if (!manyChains) twoChains = false
    Timer { interval: 5000; running: root.manyRecorders; onTriggered: root.twoRecorders = true }
    Timer { interval: 5000; running: root.manyChains; onTriggered: root.twoChains = true }
    property var routeMessage: ({})        // the route's newest message, read once for the Rota row and the top view
    function refreshPipeline() {
        // a playback shows the recorded flight, never the bridge's live one (a sim may run at the same time)
        followInfo = sim && !replaying ? bridge.messageOf("takip_modu") : ({})
        droneInfo = sim && !replaying ? bridge.messageOf("dron") : ({})
        replayValues = replaying && timeline.ready ? timeline.valuesAt(replay.t) : ({})
        positionInfo = sim ? simBlocks.messageOf("konum_kaynagi") : ({})
        routeMessage = simBlocks.messageOf("rota")
        // what sim_kayit says is wrong with the recording, for Durum; a slow sim and a full disk have rows of their own
        var said = recording ? (simBlocks.messageOf("kayit").warnings || []).filter(function (t) {
                                   return t.indexOf("sim yavaş") !== 0 && t.indexOf("UYARI: kayıtlar ") !== 0 }).join(" · ") : ""
        if (said !== recordWarning) recordWarning = said
        refreshCount++
        if (blocksOnScreen) refreshBlocks()
    }
    function refreshBlocks() {
        var chain = processes.isRunning("vision_zinciri")
        var px4Card = isShown("blocks") && (selectedBlock === "takip_modu" || selectedBlock === "dron")
        followSeries = sim && !replaying && px4Card ? bridge.series() : ({})
        followTransitions = sim && !replaying ? bridge.transitions() : ({})
        var packet = vision.packet   // once: each read converts the whole datagram
        pipelineBoxes = pipeline.boxes(sim, chain, vision.live, packet, mavlink.connected, mavlink.flightMode, tiltDeg,
                                       mavlink.altitude, followInfo, droneInfo, bridgeRunning)
        // each arrow's lamp: does what it carries arrive at the next block
        pipelineArrows = blockIo.arrowsWithFreshness(pipeline.arrows(sim, chain, vision.live, packet, mavlink.connected,
                                                                      mavlink.flightMode, followInfo, droneInfo))
        if (replaying) {
            pipelineBoxes = pipeline.boxesInReplay(pipelineBoxes, replay, replayValues)
            pipelineArrows = pipeline.arrowsInReplay(pipelineArrows, replay)
        }
        simChips = sim ? simBlocks.chipsOf(sceneFacts()) : []
        blockInfo = infoOf(selectedBlock)
        blockFlow = flowOf(selectedBlock, packet)
        blockEnds = isShown("blocks") ? blockIo.endsOf(selectedBlock) : []
        streamLines = isShown("blocks") && selectedBlock === "kare_kaynagi"
                      ? simBlocks.streamLinesOf(sim ? simBlocks.messageOf("kayit") : ({}), streamTrial(), replaying) : []
    }
    // the trial whose card tells the stream (spec 14c): the played one, or the one being recorded; an old card has no
    // delay written, the playback's state says the one it used
    function streamTrial() {
        var folder = replaying ? (replay.klasor || "") : recording ? activeTrial : ""
        var s = folder !== "" ? (records.trial(folder).stream || ({})) : ({})
        if (replaying && s.delayMs === undefined && replay.yayin_gecikmesi_ms !== undefined && replay.yayin_gecikmesi_ms !== null) {
            s.delayMs = replay.yayin_gecikmesi_ms
            s.delaySource = "oynatmanın durumu (" + (replay.gecikme_kaynagi || "—") + ")"
        }
        return s
    }
    // five times a second: a status stream of 30 packets a second never rebuilds the panel (spec 10)
    Timer { objectName: "pipeline_refresh"; interval: 200; repeat: true; running: true; triggeredOnStart: true; onTriggered: root.refreshPipeline() }
    // --- the chain: presets, start / stop, shadow / active mode, model (open blocks, spec requirement 7) ---------------
    // processes.kinds: the binding follows the finder (isRunning() alone was computed once, at the opening)
    readonly property bool chainRunning: processes.kinds.indexOf("vision_zinciri") >= 0
    // the chain's process in the finder's list (processes.processes is followed): a chain restarted between two scans
    // (Ctrl+C, then the command again) keeps chainRunning true but has another number and maybe another preset
    readonly property int chainPid: { var p = foundProcess(processes.processes, "vision_zinciri"); return p ? p.pid : -1 }
    readonly property string chainArgument: {
        var p = foundProcess(processes.processes, "vision_zinciri")
        return p ? p.detail.replace(/\/+$|\.yaml$/, "").replace(/^.*\//, "") : ""   // ~/…/tarifler/benim.yaml: benim
    }
    function foundProcess(list, kind) {
        for (var i = 0; i < list.length; i++) { if (list[i].kind === kind) return list[i] }
        return null
    }
    // a status packet came from this chain process; until then vision still holds a stopped chain's last packet. After
    // a busy moment the window hears of the new process first and only then reads that last packet, which waited in the
    // socket: what is read in the first 300 ms does not count (a chain sends at least one packet a second)
    property bool chainSpoke: false
    onChainPidChanged: {
        chainSpoke = false
        chainSettle.restart()
        if (activeChainPid === -1 && chainPid > 0) activeChainPid = chainPid  // went active before the finder saw it
    }
    Timer { id: chainSettle; interval: 300 }
    Connections {
        target: vision
        function onFrameChanged() { if (root.chainPid > 0 && !root.chainSpoke && !chainSettle.running) root.chainSpoke = true }
    }
    // spec 6: no change while motors run (nor while two PX4 with one number mix "armed")
    readonly property bool lockedNow: !sim && (mavlink.armed || !mavlink.connected || mavlink.duplicateSysId)
    // the preset the chain says ("tarif") once it has spoken, its command's argument before (a file's name without its
    // folder; a chain restarted with another preset showed the stopped one's name until its own first packet)
    readonly property string runningPreset: chainRunning ? (chainSpoke && vision.recipe !== "" ? vision.recipe : chainArgument) : ""
    readonly property bool chainActive: vision.live && vision.fieldText("kip") === "etkin"
    property string modelError: ""
    property var pendingPreset: null
    readonly property string chainNotFound: settings.chainCommand + " bulunamadı ya da çalıştırılamıyor ("
                                            + shortPath(settings.visionDir) + "/.venv/bin ve PATH'e bakıldı; kurulum: Vision'da arayuz/README.md)"
    // The chain this window started is watched until its process ends (Records): until the finder sees it (once a second)
    // and while it opens (loading a model takes long) a second start is refused, and when it ends by itself Olaylar says
    // why. A process that lives is opening, however long it takes; one the interface stopped has not failed.
    readonly property bool chainBusy: chainRunning || records.jobs.indexOf("vision_zinciri") >= 0
    readonly property string chainBusyText: chainRunning ? "Zincir zaten çalışıyor: önce Durdur" : "Zincir zaten açılıyor: ikincisi başlatılmadı"
    property bool chainOpened: false       // the watched chain sent a status packet
    property bool chainFailed: false       // the last one the window started ended before that
    onChainRunningChanged: if (chainRunning) chainFailed = false
    property double chainStartMs: 0
    function watchChain(pid, what) {
        if (pid <= 0) return
        chainOpened = false
        chainFailed = false
        chainStartMs = Date.now()
        records.watchJob("vision_zinciri", pid, launcher.lastLog, { what: what })
    }
    Connections {
        target: vision
        // not a stopped chain's last packet, which may still wait in the socket: no chain speaks this soon after its start
        function onFrameChanged() { if (!root.chainOpened && Date.now() - root.chainStartMs > 300) root.chainOpened = true }
    }
    // the chain's own record could not be written any more (disk full, folder deleted): it goes on without it; said once
    property string recordProblem: ""
    Connections {
        target: vision
        function onFrameChanged() {
            var last = vision.fieldText("son_olay"), head = "kayıt yazılamıyor: "
            var problem = last.indexOf(head) === 0 ? last.substring(head.length) : ""
            if (problem === root.recordProblem) return
            root.recordProblem = problem
            if (problem !== "") root.logEvent("Zincirin kaydı durdu: " + problem + "; zincir sürüyor", 3)
        }
    }
    function chainEnded(ok, reason, extra) {
        if (extra.interrupted || processes.wasSignalled(extra.pid)) return
        if (chainOpened && ok) return          // it had opened and ended without an error: the finder's line says it
        chainFailed = !chainOpened
        if (chainFailed) replayReturn = null   // the frame to go back to was for this one
        logEvent(extra.what + (chainOpened ? " durdu: " : " açılamadı: ") + (reason !== "" ? reason : "nedenini yazmadan kapandı")
                 + " (günlük " + shortPath(extra.log) + ")", 3)
    }
    // a preset as the chain's command takes it: git's by its name, one's own by its file
    function presetArgument(preset) { return preset.file.indexOf(settings.visionDir + "/config/tarifler/") === 0 ? preset.name : preset.file }
    // vision_zinciri <preset> in a session of its own; an off-screen run never starts the real chain
    function startChain(preset) {
        if (chainBusy) { logEvent(chainBusyText, 2); return }
        if (!appInfo.windowed && settings.chainCommand === "vision_zinciri") {
            logEvent("Zincir başlatılmadı: ekran dışı çalıştırma (terminalde: vision_zinciri " + preset.name + ")", 1); return
        }
        var pid = launcher.start("vision_zinciri", settings.chainCommand, [presetArgument(preset)], settings.visionDir)
        logEvent(pid > 0 ? "Zincir başlatılıyor: vision_zinciri " + preset.name + " (" + (preset.mode === "etkin" ? "active" : "shadow") + " mode)"
                         : "Zincir başlatılamadı: " + root.chainNotFound, pid > 0 ? 1 : 3)
        watchChain(pid, "Zincir")
    }
    function stopChain() {
        var n = processes.interrupt("vision_zinciri")
        if (n === 0 && records.interruptJob("vision_zinciri")) n = 1   // started a moment ago: the finder has not seen it
        logEvent(n > 0 ? "Zincire Ctrl+C (SIGINT) gönderildi" : "Durdurulacak zincir bulunamadı", n > 0 ? 1 : 2)
    }
    // choosing a preset while a chain runs: stop it, start the new one when it is gone. While a trial plays the same
    // trial plays with it, from the same frame: never a live chain in its place (nothing goes to PX4: not asked)
    function switchPreset(preset) {
        if (replaying) {
            pendingReplay = { folder: replayFolder, preset: preset, frame: replayFrame }
            stopChain()
            replayRestart.restart()
            return
        }
        if (!chainRunning) { startChain(preset); return }
        pendingPreset = preset
        if (following && chainActive)
            confirmDialog.ask("Preset değişsin mi?", "Zincir yeniden başlarken yön ~1,5 sn gelmez"
                              + (mavlink.flightMode === "AUTO FOLLOW" ? "; kesinti 1 sn'yi geçerse AUTO FOLLOW Hold ister. İstersen önce Mod ▾ → Hold."
                                                                      : "; Follow Target bu yönü kullanmaz."), "Değiştir", "switchPreset")
        else { stopChain(); presetRestart.restart() }
    }
    Timer { id: presetRestart; interval: 500; repeat: true
        onTriggered: if (!root.chainBusy && root.pendingPreset) { stop(); root.startChain(root.pendingPreset); root.pendingPreset = null } }
    // shadow / active (PX4'e gönder): one sender to PX4's 14540 at a time
    function setChainMode(active) {
        if (!active) { shadowAskedMs = Date.now(); askChain({ komut: "kip", kip: "golge" }, "shadow mode"); return }
        if (processes.directionSenders > 0)
            confirmDialog.ask("Active mode'a geçilsin mi?", "PX4'e (14540) şu an " + processes.directionSender + " gönderiyor; aynı anda tek gönderici olur. "
                              + "Önce o durdurulur, sonra zincirin yönü PX4'e gider.", "Durdur ve geç", "activeAfterStop")
        else
            confirmDialog.ask("Active mode'a geçilsin mi?", "Zincirin yönü PX4'e (AF_LOS) gider"
                              // Follow Target does not use the chain's direction: nothing of it is interrupted
                              + (following && mavlink.flightMode === "AUTO FOLLOW" ? "; geçiş takibi ~1,5 sn keser, Hold'a geçebilir." : "."),
                              "Active mode", "active")
    }
    Timer { id: activeLater; interval: 1000; onTriggered: root.askChain({ komut: "kip", kip: "etkin" }, "active mode") }
    // the chain leaving active mode without the interface asking (Vision m12: the chain noticed a sim started again)
    // is a line in Olaylar with its reason and what to do (VisionStatus::shadowReturnLine). No line for the
    // interface's own Shadow mode (its answer's line says it), Durdur, a preset change or a chain started again (a new
    // chain process starts in shadow mode; one that falls silent is forgotten: VisionStatusSource) or a closing chain
    // ("Vision zincirinden durum gelmiyor"). Every return of the chain is one change of kip: written once.
    property double shadowAskedMs: -1     // when the interface asked for shadow mode; its return is not written
    property int activeChainPid: -1       // the chain process that went into active mode (-1: not known, real flight)
    property var pendingReturn: null      // a line whose reason is not the chain's own, until returnCheck
    function sameChain() { return activeChainPid <= 0 || chainPid === activeChainPid }
    Connections {
        target: vision
        function onModeChanged(before, after, lastEvent) {
            if (after === "etkin") { root.activeChainPid = root.chainPid; return }
            if (before !== "etkin" || after !== "golge") return
            var asked = root.shadowAskedMs >= 0 && Date.now() - root.shadowAskedMs < 5000
            root.shadowAskedMs = -1
            if (asked || !root.sameChain()) return
            var line = vision.shadowReturnLine(lastEvent)
            if (!line.wait) { root.logEvent(line.text, line.kind); return }
            root.pendingReturn = line
            returnCheck.restart()
        }
    }
    // a chain started again in a terminal may send its first packet before the process finder (once a second) sees it
    Timer {
        id: returnCheck
        interval: 2000
        onTriggered: {
            var line = root.pendingReturn
            root.pendingReturn = null
            if (line && root.sameChain()) root.logEvent(line.text, line.kind)
        }
    }
    // "Model yükle…": the file's first bytes are checked here, the rest by the chain (m08). cls: the number of the class
    // that is the person, chosen after the chain could not tell (modelClasses); undefined: the chain's own rule
    function loadModel(path, cls) {
        modelClasses = null
        modelError = modelCheck.check(path, sim)
        if (modelError !== "") { logEvent("Model reddedildi: " + modelError, 2); return }
        rememberModel(path)
        var named = cls !== undefined
        modelAsked = askChain(named ? { komut: "model", yol: path, sinif: cls } : { komut: "model", yol: path },
                              "model " + path + (named ? " · insan sınıfı " + cls : ""), { kind: "model", yol: path })
    }
    property int modelAsked: -1        // the newest model request: a late answer of an earlier one offers no classes
    // the refused model whose person class the chain could not tell: {yol, names (as shown), guess: the likely one or -1}
    property var modelClasses: null
    readonly property var personWords: ["person", "persona", "insan", "kisi", "kişi", "human", "people", "pedestrian", "yaya"]
    function classesToChoose(path, told) {
        var names = []
        if (typeof told === "number") { for (var n = 0; n < told; n++) names.push("sınıf " + n) }
        else { for (var i = 0; i < told.length; i++) names.push(i + " · " + told[i]) }
        var guess = typeof told === "number" ? -1 : told.findIndex(function (t) { return personWords.indexOf(String(t).trim().toLowerCase()) >= 0 })
        return names.length > 0 ? { yol: path, names: names, guess: guess } : null
    }
    Connections {
        target: portal
        function onFileChosen(path) {
            if (root.portalPurpose.indexOf("block:") === 0) root.blockFileChosen(root.portalPurpose.substring(6), path)
            else if (root.portalPurpose === "route") root.ownRouteChosen(path)
            else root.loadModel(path)
            root.portalPurpose = "model"
        }
        function onError(msg) { root.modelError = msg }
    }

    // Follow Target through the PX4 bridge's request channel (the interface opens no MAVLink link)
    function requestFollowTarget() {
        var ok = bridge.requestFollowTarget()
        logEvent(ok ? "İstek: Follow Target (PX4 köprüsü, MAV_CMD_DO_SET_MODE 1, 4, 8)" : "Follow Target isteği gönderilemedi", ok ? 1 : 2)
    }
    Connections {
        target: bridge
        function onAnswered(result, text) { root.logEvent("PX4 köprüsü: " + text, result === "accepted" ? 1 : 2) }
    }
    // a mode from a card: the same confirmation as the strip's Mod ▾
    function askMode(name) { strip.askMode(name) }

    function boxOf(slot) {
        for (var i = 0; i < pipelineBoxes.length; i++) { if (pipelineBoxes[i].slot === slot) return pipelineBoxes[i] }
        for (var j = 0; j < simChips.length; j++) { if (simChips[j].slot === slot) return simChips[j] }
        return null
    }
    function openBlock(slot) {
        selectedBlock = slot
        blockInfo = infoOf(slot)
        blockFlow = flowOf(slot)
        blockEnds = blockIo.endsOf(slot)
        setPanelOpen("blocks", true)
    }

    // --- sim control (spec 5; sim only) -----------------------------------------------------------------------------
    SimOpenDialog { id: simOpenDialog; root: root }
    function openSimDialog() {
        if (simLaunch.opening) { logEvent("Sim zaten açılıyor: ikinci terminal açılmadı", 1); return }
        simOpenDialog.open()
    }
    property string simHeightText: ""   // the height the interface opened the sim with ("" = not opened here)
    property string simCameraSize: ""   // and its camera's size ("1920x1080", "2304x1296")
    // "Aç" first lets simLaunch check the set-up (kur.sh --denetle; kur.sh run when it mends what is
    // missing, e.g. PX4 built again): the dialog stays open meanwhile and shows what is done; ready -> the terminal,
    // failed -> the reason in the dialog. A terminal whose command ends before PX4 was seen opens the dialog again.
    property var simRequest: null   // the choices of the opening waiting for the check
    function requestSim(folder, line, heightText, cameraSize) {
        simRequest = { folder: folder, line: line, heightText: heightText, cameraSize: cameraSize }
        simLaunch.prepare(settings.expandPath(folder))
    }
    Connections {
        target: simLaunch
        function onEvent(text, kind) { root.logEvent(text, kind) }
        function onReady() {
            var r = root.simRequest
            root.simRequest = null
            if (!r) return
            root.openSim(r.folder, r.line, r.heightText, r.cameraSize)
            simOpenDialog.close()
        }
        function onFailed() {
            root.simRequest = null
            if (!simOpenDialog.opened) simOpenDialog.reopen()   // the choices tried stay in it
        }
    }
    // Ubuntu's terminal ("PX4 SITL") with the standard command, in a session of its own; an off-screen run never opens
    // a real terminal (a test gives a fake one with --terminal). The command runs under script: its output
    // and exit code are kept in the log folder, so a command that ends at once says why (simLaunch.watch).
    function openSim(folder, line, heightText, cameraSize) {
        var dir = settings.expandPath(folder)
        if (!appInfo.windowed && settings.terminal === "gnome-terminal") {
            logEvent("Sim açılmadı: ekran dışı çalıştırma (terminalde: " + line + ")", 1); return
        }
        var pid = launcher.start("sim", settings.terminal, simLaunch.terminalArguments(dir, line), dir)
        if (pid > 0) {
            simControl.openedByUs()
            simLaunch.watch()
            simHeightText = heightText
            simCameraSize = cameraSize || "1920x1080"
            lastLiveFrame = Qt.size(0, 0)
            logEvent("Sim açılıyor: \"PX4 SITL\" penceresinde " + line, 1)
            simHelpers.startAll()   // they wait for PX4 and Gazebo themselves
        } else {
            logEvent("Terminal açılamadı: " + settings.terminal, 3)
        }
    }
    // the easy shutdown: the recording (waited for while it writes its summary), the chain fed by the sim, PX4, then
    // Gazebo (5 s after PX4) and the sim's helpers; each step in StopDialog and in Olaylar (StopAll)
    function closeSim() {
        if (stopAll.active) { stopDialog.show("progress"); return }
        if (!stopAll.anything(0)) { logEvent("Simi kapat: çalışan sim bulunamadı", 2); return }
        stopDialog.run(0, false)
    }
    // the sim the interface opened closed by itself (its PX4 window was closed): the helpers got Ctrl+C (SimHelpers),
    // the chain fed by it too; a chain that plays a recorded trial needs no sim
    function simGone() {
        if (!sim || stopAll.active || !chainRunning) return
        if (stopAll.interruptFedChains() > 0) logEvent("Sim kapandı: simden beslenen zincire Ctrl+C (SIGINT)", 1)
    }
    function closeGazebo() {
        var n = processes.interrupt("gz_server") + processes.interrupt("gz_gui")
        logEvent(n > 0 ? "Gazebo'ya Ctrl+C (SIGINT) gönderildi" : "Kapatılacak Gazebo bulunamadı", n > 0 ? 1 : 2)
        if (n > 0) gazeboTerm.restart()
    }
    Timer {
        id: gazeboTerm
        interval: 5000
        onTriggered: if (processes.terminate("gz_server") + processes.terminate("gz_gui") > 0) root.logEvent("Gazebo 5 sn'de kapanmadı: SIGTERM gönderildi", 2)
    }
    // Gazebo left behind without PX4 (spec 5): ours is closed after 5 s, someone else's only warned about after 10 s
    Timer {
        interval: 1000
        repeat: true
        running: true
        onTriggered: {
            // before watchOrphan forgets "ours"; not while the easy shutdown runs: its plan alone signals the helpers (its
            // Ctrl+C and the sim-closed Ctrl+C a moment apart lost a stand-in's SIGTERM; one owner, one order)
            if (!stopAll.active && simHelpers.watchSim(simControl.ownSim(), processes.px4Running)) root.simGone()
            var action = simControl.watchOrphan(processes.px4Running, processes.gzServer || processes.isRunning("gz_gui"))
            var closing = stopAll.active   // the easy shutdown waits for this rule: its own words
            if (action === 1) root.logEvent("Gazebo açık kaldı: PX4 kapalı (başka yerden açılmış sim; Durum → Gazebo'yu kapat)", 2)
            else if (action === 2) {
                processes.interrupt("gz_server"); processes.interrupt("gz_gui")
                root.logEvent(closing ? "Gazebo: PX4 kapandıktan 5 sn sonra Ctrl+C (SIGINT) gönderildi" : "Gazebo arkada kalmıştı (PX4 kapandı): Ctrl+C gönderildi", closing ? 1 : 2)
            } else if (action === 3) {
                processes.terminate("gz_server"); processes.terminate("gz_gui")
                root.logEvent(closing ? "Gazebo: 5 sn'de kapanmadı: SIGTERM gönderildi" : "Gazebo arkada kalmıştı: kapatıldı (SIGTERM)", 2)
            }
        }
    }
    // px4-commander goes to the PX4 that runs (its folder and instance), else to the settings' folder
    readonly property string px4TargetFolder: processes.px4Running && processes.px4Folder !== "" ? processes.px4Folder : settings.autopilotDir
    readonly property int px4TargetInstance: processes.px4Running ? processes.px4Instance : appInfo.px4Instance
    onPx4TargetFolderChanged: { px4.setTarget(px4TargetFolder, px4TargetInstance); params.setTarget(px4TargetFolder, px4TargetInstance) }
    onPx4TargetInstanceChanged: { px4.setTarget(px4TargetFolder, px4TargetInstance); params.setTarget(px4TargetFolder, px4TargetInstance) }

    // --- the person by keyboard (panel.md "Klavyeyle yönetme"; sim only) ---------------------------------------------
    property bool keyboardOn: false
    property var keysDown: ({ w: false, a: false, s: false, d: false, shift: false })
    property var keyCommand: ({ speed: 0, theta: 0 })
    // [m/s] the keyboard's own speeds, until the interface is closed; the walk stays under the plugin's running (2 m/s)
    property real keyWalk: simControl.walkSpeed
    property real keyRun: simControl.runSpeed
    function setKeySpeed(run, v) {
        if (run) keyRun = Math.round(Math.max(2.5, Math.min(6, v)) * 10) / 10; else keyWalk = Math.round(Math.max(0.3, Math.min(2, v)) * 10) / 10
        if (anyKeyDown) keyCommand = { speed: keyCommand.speed > 0 ? (keysDown.shift ? keyRun : keyWalk) : 0, theta: keyCommand.theta }
    }
    readonly property bool anyKeyDown: keysDown.w || keysDown.a || keysDown.s || keysDown.d
    function setKey(name, down) {
        if (keysDown[name] === down) return
        var k = Object.assign({}, keysDown)
        k[name] = down
        keysDown = k
        // the direction is fixed in the world when the keys change (the drone turning does not bend the walk)
        keyCommand = simControl.keyCommand(k.w, k.a, k.s, k.d, k.shift, scene.droneYaw, keyWalk, keyRun)
        scene.sendDirection(keyCommand.speed, keyCommand.theta)
    }
    function releaseAllKeys() {
        if (!anyKeyDown && !keysDown.shift) return
        keysDown = { w: false, a: false, s: false, d: false, shift: false }
        keyCommand = { speed: 0, theta: scene.droneYaw }
        scene.sendDirection(0, scene.droneYaw)
    }
    function setKeyboardOn(on) {
        keyboardOn = on
        if (on) keyCatcher.forceActiveFocus(); else releaseAllKeys()
        logEvent(on ? "Klavye açık: W A S D insanı yürütür (Shift koşu)" : "Klavye kapalı", 1)
    }
    // the plugin stops the person after 0.5 s without a command: repeat it 10 times a second while a key is down
    Timer { interval: 100; repeat: true; running: root.anyKeyDown && root.keyboardOn; onTriggered: scene.sendDirection(root.keyCommand.speed, root.keyCommand.theta) }
    onActiveChanged: if (!active) { releaseAllKeys(); bridge.moveSticks(0, 0, 0, 0) }
    onSimChanged: if (!sim) { if (keyboardOn) setKeyboardOn(false); if (bridge.sticksOn) setSticks(false) }

    // --- the on-screen sticks (Kumanda; sim only). PX4 takes them for an RC: turned off in the air, it has lost it ---------
    function setSticks(on) {
        bridge.setSticksOn(on && sim)
        logEvent(on ? "Kumanda stickleri açık: PX4'e gidiyor" : "Kumanda stickleri kapalı", 1)
    }
    function askSticks(on) {
        if (on || !mavlink.armed) { setSticks(on); return }
        confirmDialog.ask("Stickler kapatılsın mı?", "Motorlar çalışıyor. PX4 bunu kumanda kopması sayar ve kendi ayarına göre davranır (NAV_RCL_ACT; "
                          + "PX4'ün varsayılanı: kısa süre Hold, sonra Return).", "Kapat", "sticksOff")
    }
    Item {
        id: keyCatcher
        objectName: "keyCatcher"
        focus: root.keyboardOn
        // keys by their place on the keyboard (X11 key codes), whatever the layout (Turkish Q or F)
        function keyName(event) {
            var places = { 25: "w", 38: "a", 39: "s", 40: "d", 50: "shift", 62: "shift" }
            if (event.nativeScanCode > 0 && places[event.nativeScanCode] !== undefined) return places[event.nativeScanCode]
            var keys = {}
            keys[Qt.Key_W] = "w"; keys[Qt.Key_A] = "a"; keys[Qt.Key_S] = "s"; keys[Qt.Key_D] = "d"; keys[Qt.Key_Shift] = "shift"
            return event.nativeScanCode > 0 ? "" : (keys[event.key] || "")
        }
        Keys.onPressed: function (event) {
            if (!root.keyboardOn || event.isAutoRepeat) return
            var n = keyName(event)
            if (n !== "") { root.setKey(n, true); event.accepted = true }
        }
        Keys.onReleased: function (event) {
            if (!root.keyboardOn || event.isAutoRepeat) return
            var n = keyName(event)
            if (n !== "") { root.setKey(n, false); event.accepted = true }
        }
        onActiveFocusChanged: if (!activeFocus) root.releaseAllKeys()
    }
    // QGroundControl, the file in the settings, in a session of its own (it stays when the interface closes)
    function openQgc() {
        if (!appInfo.windowed) { logEvent("QGC açılmadı: ekran dışı çalıştırma", 1); return }
        if (settings.qgcPath === "") { logEvent("QGC'nin dosyası ayarlarda yok (Kurulum → Ayarlar)", 2); return }
        var pid = launcher.start("qgc", settings.qgcPath, [])
        logEvent(pid > 0 ? "QGC açılıyor (günlük " + shortPath(launcher.lastLog) + ")" : "QGC açılamadı: " + settings.qgcPath, pid > 0 ? 1 : 3)
    }

    // --- shortcuts (none while the introduction tour is shown: nothing under it is reached) ------------------------------
    Shortcut { sequence: "Ctrl+D"; enabled: !root.tourOpen; onActivated: root.setPanelOpen("metrics", !openState.metrics) }
    Shortcut { sequence: "F1"; enabled: !root.tourOpen; onActivated: help.open() }
    Shortcut { sequence: "Ctrl+,"; enabled: !root.tourOpen; onActivated: root.setView("kurulum") }
    // the views: Ctrl+1…4 (the side bar's order), Ctrl+Tab / Ctrl+Shift+Tab the next / previous one (as tabs elsewhere)
    Shortcut { sequence: "Ctrl+1"; enabled: !root.tourOpen; onActivated: root.setView("ucus") }
    Shortcut { sequence: "Ctrl+2"; enabled: !root.tourOpen; onActivated: root.setView("bloklar") }
    Shortcut { sequence: "Ctrl+3"; enabled: !root.tourOpen; onActivated: root.setView("kayitlar") }
    Shortcut { sequence: "Ctrl+4"; enabled: !root.tourOpen; onActivated: root.setView("kurulum") }
    Shortcut { sequence: "Ctrl+Tab"; enabled: !root.tourOpen; onActivated: root.stepView(1) }
    Shortcut { sequences: ["Ctrl+Shift+Tab", "Ctrl+Backtab"]; enabled: !root.tourOpen; onActivated: root.stepView(-1) }
    Shortcut { sequence: "P"; enabled: root.sim && !root.tourOpen; onActivated: simStatus.paused ? simStatus.resume() : simStatus.pause() }
    Shortcut { sequence: "N"; enabled: root.sim && !root.tourOpen; onActivated: simStatus.step() }
    // closing as with the window's ×: in the sim it asks first when something runs
    Shortcut { sequence: "Ctrl+Q"; enabled: root.sim; onActivated: root.close() }   // never by a slip in real flight

    // --- the window ---------------------------------------------------------------------------------------------------
    TopBar {
        id: strip
        root: root
        anchors { left: parent.left; right: parent.right; top: parent.top }
    }

    // A stutter of Bloklar's FIRST show (not the 26 ms of its SECOND one: no shader is made ready there, its cause is
    // still open). Qt makes a text's shaders ready the first time such a text is drawn.
    // The outlined labels over the camera first come with Bloklar; with an empty shader cache (the first start, or a new
    // kernel or graphics driver) their two shaders took 8-9 ms there and the window thread waited 14-18 ms for that frame.
    // One outlined dot under the top strip has both made ready in the window's first frame. Its two colours must differ
    // (with one colour Qt draws the outline only, one shader); both are the page's colour to the eye.
    Text {
        objectName: "outline_warm_up"
        z: -1
        text: "."
        color: Theme.page
        style: Text.Outline; styleColor: Qt.darker(Theme.page, 1.03)
    }

    SideBar {
        id: sideBar
        root: root
        anchors { left: parent.left; top: strip.bottom; bottom: parent.bottom }
    }

    PipelinePanel {
        id: pipelinePanel
        objectName: "panel_pipeline"
        root: root
        visible: root.isShown("pipeline")
        anchors { left: sideBar.right; right: parent.right; top: strip.bottom; margins: 8; bottomMargin: 0 }
        height: implicitHeight
        onCloseRequested: root.setPanelOpen("pipeline", false)
    }

    SplitView {
        id: mainSplit
        objectName: "mainSplit"
        anchors { left: sideBar.right; right: parent.right; top: pipelinePanel.visible ? pipelinePanel.bottom : strip.bottom
                  bottom: parent.bottom; margins: 8; leftMargin: 8 }
        orientation: Qt.Horizontal
        handle: Rectangle {
            implicitWidth: 8
            color: SplitHandle.pressed ? Theme.accent : SplitHandle.hovered ? "#3a3a3a" : "transparent"
        }
        onResizingChanged: if (!resizing) root.saveLayout()

        Item {
            id: blocksDock
            objectName: "blocksDock"
            visible: root.isShown("blocks")
            SplitView.preferredWidth: root.defBlocks
            SplitView.minimumWidth: 340
            BlockDetail {
                id: blockDetail
                objectName: "panel_blocks"
                anchors.fill: parent
                root: root
                onCloseRequested: root.setPanelOpen("blocks", false)
            }
        }

        SplitView {
            id: middle
            objectName: "middle"
            visible: root.middleOpen
            SplitView.fillWidth: true
            SplitView.minimumWidth: 420
            orientation: Qt.Vertical
            handle: Rectangle {
                implicitHeight: 8
                color: SplitHandle.pressed ? Theme.accent : SplitHandle.hovered ? "#3a3a3a" : "transparent"
            }
            onResizingChanged: if (!resizing) root.saveLayout()

            CameraPanel {
                id: cameraPanel
                objectName: "panel_camera"
                visible: root.isShown("camera")
                root: root
                SplitView.fillHeight: true
                SplitView.minimumHeight: 200
                onCloseRequested: root.setPanelOpen("camera", false)
            }
            BottomDock {
                id: bottomDock
                objectName: "bottomDock"
                visible: root.bottomDockOpen
                root: root
                SplitView.preferredHeight: root.defBottom
                SplitView.minimumHeight: 110
                SplitView.fillHeight: !root.isShown("camera")
            }
        }

        SplitView {
            id: rightDock
            objectName: "rightDock"
            visible: root.rightDockOpen
            SplitView.preferredWidth: root.defRight
            SplitView.minimumWidth: 300
            SplitView.fillWidth: !root.middleOpen
            orientation: Qt.Vertical
            handle: Rectangle {
                implicitHeight: 8
                color: SplitHandle.pressed ? Theme.accent : SplitHandle.hovered ? "#3a3a3a" : "transparent"
            }
            onResizingChanged: if (!resizing) root.saveLayout()

            TopViewPanel {
                id: topViewPanel
                objectName: "panel_topView"
                visible: root.isShown("topView")
                root: root
                SplitView.fillHeight: true
                SplitView.minimumHeight: 180
                onCloseRequested: root.setPanelOpen("topView", false)
            }
            NumbersPanel {
                id: numbersPanel
                objectName: "panel_numbers"
                visible: root.isShown("numbers")
                root: root
                SplitView.preferredHeight: root.defNumbers
                SplitView.minimumHeight: 190
                // a layout saved in a larger window: the view from above keeps its least height, nothing leaves the window
                SplitView.maximumHeight: root.isShown("topView") ? Math.max(190, mainSplit.height - 188) : Infinity
                SplitView.fillHeight: !root.isShown("topView")
                onCloseRequested: root.setPanelOpen("numbers", false)
            }
        }
    }

    // nothing open at all: say where the panels are
    Text {
        visible: root.view !== "kurulum" && !root.middleOpen && !root.rightDockOpen && !root.isShown("blocks") && !root.isShown("pipeline")
        anchors.centerIn: mainSplit
        text: "Bu görünümün bütün panelleri kapalı. ☰ Paneller menüsünden açabilirsin."
        color: Theme.textMuted
        font.pixelSize: 17
    }

    // Kurulum: the settings (once a window) and the setup check, a page of their own (spec 3b, 13)
    SetupPage {
        id: setupPage
        objectName: "setup_page"
        root: root
        visible: root.view === "kurulum"
        anchors { left: sideBar.right; right: parent.right; top: strip.bottom; bottom: parent.bottom; margins: 8 }
    }

    HelpDialog { id: help; root: root }
    CodeViewer { id: codeViewer; root: root }   // "Kodu aç": the follow module, read only

    // --- the easy shutdown: only in the sim ------------------------------
    StopDialog { id: stopDialog; root: root }
    Connections {
        target: stopAll
        function onEvent(text, kind) { root.logEvent(text, kind) }
        function onFinished(purpose, ok) {
            if (stopDialog.quitAfter) {
                // Simi kapat or the opening's Durdur leave what closing the interface also stops (a playback): a signal
                // goes on without asking, the window's close asks (Açık bırak ve kapat stays possible)
                if (purpose !== 1 && stopAll.anything(1)) {
                    if (stopDialog.bySignal) stopAll.begin(1)
                    else { stopDialog.quitAfter = false; stopDialog.askApp() }
                    return
                }
                if (ok) root.quitNow("arayüz kapanıyor: arkada çalışanlar durduruldu")
                else if (stopDialog.bySignal) root.quitNow("arayüz kapanıyor: durmayanlar var (" + stopAll.steps.filter(function (s) {
                    return s.state === 4 }).map(function (s) { return s.text }).join(", ") + ")")
                // else: the window keeps the steps with Kapat (StopDialog)
            } else if (ok) {
                stopDialog.closeSoon()
            }
        }
    }
    // SIGHUP (the terminal closed), SIGINT (Ctrl+C in it), SIGTERM (kill): no question, everything stopped in order,
    // then the interface closes; a second signal closes it at once (main.cpp). Real flight: it closes as before, with
    // its layout saved
    Connections {
        target: signalWatch
        function onArrived(signal, count) { if (count === 1) root.closeBySignal(signalWatch.name(signal)) }
    }
    function closeBySignal(name) {
        if (!sim || (!stopAll.active && !stopAll.anything(1))) { quitNow("arayüz kapanıyor: " + name + " geldi"); return }
        logEvent(name + " geldi: arkada çalışanlar sırayla durduruluyor, sonra arayüz kapanır (bir Ctrl+C daha: beklemeden)", 2)
        stopAll.say("arayüz: " + name + " geldi: arkada çalışanlar sırayla durduruluyor (bir Ctrl+C daha: beklemeden çıkar)")
        if (tour.visible) tour.close()
        confirmDialog.close()
        stopDialog.bySignal = true
        if (stopAll.active) { stopDialog.quitAfter = true; stopDialog.show("progress") }
        else stopDialog.run(1, true)
    }
    // the opening (sim): PX4 missing while an earlier session's recording, chain fed by the sim or helpers run: an orange
    // line and one question, after the finder's first scan and never over the introduction tour
    property bool leftoversAsked: uiScale.reopened   // opened again for its scale: what runs is this session's own
    readonly property bool leftoversReady: sim && processes.scanned && processes.canSignal && !leftoversAsked && !tourFirst.running && !tour.visible
    onLeftoversReadyChanged: if (leftoversReady) leftoversCheck.restart()
    Timer { id: leftoversCheck; interval: 300; onTriggered: root.checkLeftovers() }
    function checkLeftovers() {
        if (!leftoversReady) return
        if (stopDialog.opened || stopAll.active) { leftoversCheck.restart(); return }   // asked once that is over
        leftoversAsked = true
        if (!stopAll.anything(2)) return
        var names = stopAll.leftoverList.map(function (r) { return r.text })
        logEvent("PX4 çalışmıyor ama bunlar çalışıyor (önceki oturumdan kalmış olabilir): " + names.join(", "), 2)
        stopDialog.askLeftovers()
    }
    function leftoversGone() {
        stopDialog.close()
        logEvent(processes.px4Running ? "PX4 geldi: önceki oturumdan kalanlar sorusu kapandı, hiçbir şey durdurulmadı"
                                      : "Önceki oturumdan kalanlar kendiliğinden bitti", 1)
    }
    function leaveLeftovers() {
        stopDialog.close()
        logEvent("Önceki oturumdan kalanlar: Bırakıldı (durdurulmadı)", 1)
    }
    function openHelp() { help.open() }

    // --- the introduction tour: the window's parts, step by step with İleri. Once by itself at the first
    // opening in the sim (Component.onCompleted), again from Yardım (F1) and Kurulum → Ayarlar; it starts in Uçuş
    IntroTour {
        id: tour
        root: root
        items: ({ mode: strip.modeSwitch, status: strip.statusLamp, simControls: strip.simControls,
                  flightButtons: strip.flightButtons, record: strip.recordButton, panels: strip.panelsButton,
                  help: strip.helpButton, sideBar: sideBar, camera: cameraPanel, rightDock: rightDock, bottomDock: bottomDock })
    }
    readonly property bool tourOpen: tour.visible
    function startTour() {
        help.close()
        setView("ucus")
        tour.begin()
    }
    // a moment after the opening: the window has its size and its panels are laid out
    Timer { id: tourFirst; interval: 700; onTriggered: if (root.sim && !tour.visible) root.startTour() }
    function openSettings() { setView("kurulum") }
    // Gazebo's own window ("gz sim -g") joins the running sim; never opened by an off-screen test run
    function openGazebo() {
        if (!appInfo.windowed) { logEvent("Gazebo penceresi açılmadı: ekran dışı çalıştırma (komut: gz sim -g)", 1); return }
        var ok = px4.openGazebo()
        logEvent(ok ? "Gazebo penceresi açılıyor (gz sim -g)" : "Gazebo penceresi açılamadı", ok ? 1 : 2)
    }
}
