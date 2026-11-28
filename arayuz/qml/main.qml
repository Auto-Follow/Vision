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
    minimumWidth: 1280
    minimumHeight: 720
    color: Theme.page
    title: "Auto-Follow"
    font.pixelSize: 13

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

    // --- panels: open or closed, per mode ------------------------------------------------------------------------------
    readonly property var panelList: [
        { name: "camera",   label: "Dronun kamerası",        shortName: "Kamera",   simOnly: false, below: false },
        { name: "numbers",  label: "Sayılar",                shortName: "Sayılar",  simOnly: false, below: false },
        { name: "topView",  label: "Üstten görünüm",         shortName: "Üstten",   simOnly: false, below: false },
        { name: "route",    label: "Rota",                   shortName: "Rota",     simOnly: true,  below: true },
        { name: "pipeline", label: "Pipeline (8 blok)",      shortName: "Pipeline", simOnly: false, below: false },
        { name: "blocks",   label: "Blok ayrıntısı",         shortName: "Blok",     simOnly: false, below: false },
        { name: "records",  label: "Kayıtlar",               shortName: "Kayıtlar", simOnly: false, below: true },
        { name: "events",   label: "Olaylar",                shortName: "Olaylar",  simOnly: false, below: true },
        { name: "keyboard", label: "İnsanı klavyeyle yönet", shortName: "Klavye",   simOnly: true,  below: true },
        { name: "metrics",  label: "Ölçüm katmanı (arayüzün kendi hızı)", shortName: "Ölçüm", simOnly: false, below: false }
    ]
    // spec 3: open by default camera, numbers, top view, route (sim only); closed the rest; the same in both modes
    // (sim-only panels are not shown in real flight whatever their state)
    readonly property var defaultOpen: ({ pipeline: true, camera: true, numbers: true, topView: true, route: true, blocks: false,
                                          records: false, events: false, keyboard: false, metrics: false })
    readonly property var bottomOrder: ["route", "records", "events", "keyboard"]
    QtObject {
        id: openState
        property bool camera: true
        property bool numbers: true
        property bool topView: true
        property bool route: true
        property bool pipeline: true
        property bool blocks: false
        property bool records: false
        property bool events: false
        property bool keyboard: false
        property bool metrics: false
    }
    property alias isOpen: openState
    property string bottomTab: "route"           // which tab of the bottom dock is in front

    function panelDef(name) {
        for (var i = 0; i < panelList.length; i++) { if (panelList[i].name === name) return panelList[i] }
        return null
    }
    function simOnly(name) { var d = panelDef(name); return d !== null && d.simOnly }
    function isBottomPanel(name) { var d = panelDef(name); return d !== null && d.below }
    // a panel is on the screen when it is open and belongs to the mode (sim-only panels are hidden in real flight)
    function isShown(name) { return openState[name] && (sim || !simOnly(name)) }
    function key(name) { return "layout/" + mode + "/" + name }
    function setPanelOpen(name, open) {
        openState[name] = open
        layoutStore.write(key("panel_" + name), open)
        if (open && isBottomPanel(name)) setBottomTab(name)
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
    readonly property bool bottomDockOpen: isShown("route") || isShown("records") || isShown("events") || isShown("keyboard")
    readonly property bool rightDockOpen: isShown("topView") || isShown("numbers")
    readonly property bool middleOpen: isShown("camera") || bottomDockOpen

    // default sizes of the docks [px]; dragging a border changes them, "Varsayılan düzene dön" puts them back.
    // Small screens (1366 × 768) get narrower docks so that the camera keeps its room.
    readonly property bool small: width < 1600
    readonly property int defBlocks: small ? 380 : 470
    readonly property int defRight: small ? 330 : 430
    readonly property int defBottom: small ? 130 : 140
    readonly property int defNumbers: small ? 210 : 230

    function applyDefaultSizes() {
        blocksDock.SplitView.preferredWidth = defBlocks
        rightDock.SplitView.preferredWidth = defRight
        bottomDock.SplitView.preferredHeight = defBottom
        numbersPanel.SplitView.preferredHeight = defNumbers
    }
    function resetToDefaultLayout() {
        layoutStore.resetLayout(mode)
        for (var name in defaultOpen) openState[name] = defaultOpen[name]
        applyDefaultSizes()
        bottomTab = "route"
        fixBottomTab()
        numbersPanel.load()
        logEvent("Varsayılan düzene dönüldü (" + (sim ? "simülasyon" : "gerçek uçuş") + ")", 1)
    }
    function saveLayout() {
        if (mode === "") return
        layoutStore.write(key("main"), mainSplit.saveState())
        layoutStore.write(key("middle"), middle.saveState())
        layoutStore.write(key("right"), rightDock.saveState())
    }
    function loadLayout() {
        for (var name in defaultOpen) openState[name] = isYes(layoutStore.read(key("panel_" + name)), defaultOpen[name])
        applyDefaultSizes()
        if (layoutStore.has(key("main"))) mainSplit.restoreState(layoutStore.read(key("main")))
        if (layoutStore.has(key("middle"))) middle.restoreState(layoutStore.read(key("middle")))
        if (layoutStore.has(key("right"))) rightDock.restoreState(layoutStore.read(key("right")))
        bottomTab = layoutStore.read(key("bottomTab"), "route")
        fixBottomTab()
        numbersPanel.load()
    }
    function isYes(v, defaultValue) { return v === undefined || v === null ? defaultValue : (v === true || v === "true") }

    Component.onCompleted: {
        var m = appInfo.startMode !== "" ? appInfo.startMode : layoutStore.read("mode", "sim")
        setMode(m === "real" ? "real" : "sim")
        camera.setImageListening(cameraWanted)
        px4.setTarget(px4TargetFolder, px4TargetInstance)
        logEvent("Arayüz açıldı", 1)
        if (portal.portalAvailable()) logEvent(portal.status, 1)
        else logEvent(portal.status, 2)
    }
    onClosing: saveLayout()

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
    onWatchModeChanged: if (watchMode !== "") logEvent("Uçuş modu: " + watchMode, 1)
    property bool watchConnected: mavlink.connected
    onWatchConnectedChanged: logEvent(watchConnected ? "PX4 bağlandı (MAVLink, port " + mavlink.port + ")" : "PX4 bağlantısı yok", watchConnected ? 0 : 2)
    property bool watchArmed: mavlink.armed
    onWatchArmedChanged: if (mavlink.connected) logEvent(watchArmed ? "Motorlar çalıştı" : "Motorlar durdu", 1)
    property bool watchVision: vision.live
    onWatchVisionChanged: logEvent(watchVision ? "Vision zincirinden durum geliyor (port " + vision.port + ")"
                                     : "Vision zincirinden durum gelmiyor", watchVision ? 0 : 1)
    // PX4's own messages (STATUSTEXT) and what the process finder sees start and stop
    Connections {
        target: mavlink
        function onTextArrived(severity, text) { root.logEvent("PX4: " + text, severity <= 3 ? 3 : severity === 4 ? 2 : 1) }
    }
    Connections {
        target: processes
        function onEvent(text, kind) { root.logEvent(text, kind) }
    }
    property bool watchSim: simStatus.running
    onWatchSimChanged: logEvent(watchSim ? "Simülasyon çalışıyor (" + simStatus.world + ")" : "Simülasyon görünmüyor", watchSim ? 0 : 2)

    // --- recording (the button and the clock only; sim_kayit is started in task group 6) --------------------------------
    property bool recording: false
    property int recordSeconds: 0
    Timer { interval: 1000; repeat: true; running: root.recording; onTriggered: root.recordSeconds++ }
    function toggleRecording() {
        recording = !recording
        if (recording) recordSeconds = 0
        logEvent(recording ? "Kayıt düğmesi: sim_kayit 6. görev grubunda bağlanır (şimdilik yalnız saat)" : "Kayıt düğmesi bırakıldı", 1)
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
    // the picture's size the boxes are in: the camera's own while it streams, else the sim camera's / Pi camera's
    readonly property real frameW: camera.live && camera.frameWidth > 0 ? camera.frameWidth : 2304
    readonly property real frameH: camera.live && camera.frameHeight > 0 ? camera.frameHeight : 1296
    // sim: KADRAJDA / KISMEN / KAYIP from sim_kutu_paylas (spec 4); null while it does not run
    readonly property var simBadge: sim && scene.boxLive ? geometry.badge(scene.box, frameW, frameH) : null
    // real flight "(tahmin)": the chain's direction + PX4's attitude and height, flat ground (ViewGeometry)
    readonly property var estimate: !sim && vision.live && vision.targetSeen && mavlink.connected
                                    ? geometry.estimate(vision.direction, mavlink.roll, mavlink.pitch, mavlink.altitude) : { valid: false }
    readonly property bool targetVisible: sim ? (simBadge !== null ? simBadge.visible >= 0.5 : inFrameSim) : vision.targetSeen
    onTargetVisibleChanged: if (!targetVisible && (sim ? scene.personSeen : vision.live)) { lastLossMs = Date.now(); lossCount++ }

    // spec 2: one item per thing that can go wrong; level 0 good, 1 no information, 2 warning, 3 fault. An item may
    // carry one action button for its row in the details (action: {id, text}).
    readonly property bool following: mavlink.connected && (mavlink.flightMode === "AUTO FOLLOW" || mavlink.flightMode === "Follow Target")
    readonly property bool chainSends: processes.isRunning("vision_zinciri") && vision.live && vision.fieldText("kip") === "etkin"
    readonly property int senderCount: processes.directionSenders + (chainSends ? 1 : 0)
    readonly property var statusItems: {
        var k = []
        var qgcAction = processes.qgcRunning ? undefined : { id: "qgc", text: "QGC'yi aç" }
        if (sim) {
            var avg = simStatus.speedAverage
            var gazeboAlone = (processes.gzServer || processes.isRunning("gz_gui")) && !processes.px4Running
            k.push(gazeboAlone ? { name: "Sim", shortName: "Gazebo arkada kaldı", level: 2, action: { id: "closeGazebo", text: "Gazebo'yu kapat" },
                                   message: "Gazebo çalışıyor ama PX4 yok (arkada kalmış olabilir)" }
                  : !simStatus.running ? { name: "Sim", shortName: "Sim kapalı", level: 2,
                                           action: processes.px4Running ? undefined : { id: "openSim", text: "Simi aç" },
                                           message: processes.px4Running ? "PX4 çalışıyor, Gazebo'nun dünyası henüz yayın yapmıyor (açılıyor olabilir)"
                                                                         : "kapalı (bu bölümde Gazebo yok" + (processes.partition !== "" ? ": " + processes.partition : "") + ")" }
                  : simStatus.paused ? { name: "Sim", shortName: "Sim duraklatıldı", message: "duraklatıldı (▶ ya da P ile sürer)", level: 2,
                                         action: { id: "closeSim", text: "Simi kapat" } }
                  : { name: "Sim", shortName: "Sim yavaş", level: avg >= 0 && avg < 0.95 ? 2 : 0, action: { id: "closeSim", text: "Simi kapat" },
                      message: "çalışıyor · RTF " + Theme.num(simStatus.speed, 2) + " (1 = gerçek zaman hızı)"
                               + (avg >= 0 ? " · son 10 sn ortalaması " + Theme.num(avg, 2) : " · ortalama ölçülüyor") })
        }
        var px4Where = processes.px4Running ? "instance " + processes.px4Instance + " · " + root.shortPath(processes.px4Folder) : ""
        k.push(!mavlink.portOpen ? { name: "PX4", shortName: "PX4 portu açılamadı", level: 3,
                                     message: "port " + mavlink.port + " açılamadı (başka bir program kullanıyor)" }
              : mavlink.connected ? { name: "PX4", level: 0, message: "bağlı" + (px4Where !== "" ? " (" + px4Where + ")" : " (sistem " + mavlink.sysId + ")") }
              : !processes.qgcRunning ? { name: "PX4", shortName: "QGC kapalı", level: 2, action: qgcAction,
                                         message: (processes.px4Running ? "PX4 çalışıyor (" + px4Where + ") ama " : "")
                                                  + "QGC kapalı: PX4 bilgisi QGC'nin MAVLink yönlendirmesinden gelir" }
              : { name: "PX4", shortName: "PX4 bilgisi yok", level: 2,
                  message: (processes.px4Running ? "PX4 çalışıyor, QGC açık ama" : "QGC açık ama")
                           + " bilgi gelmiyor: QGC'de MAVLink yönlendirmesi kapalı ya da PX4 bağlı değil (localhost:" + mavlink.port + ")" })
        k.push({ name: "Uçuş modu", message: mavlink.connected ? mavlink.flightMode : "—", level: mavlink.connected ? 0 : 1 })
        var sender = processes.directionSender
        var visionText = vision.live ? "Vision durumu " + Theme.num(vision.frameRate, 0) + " paket/sn"
                                       + (vision.ageMs >= 0 ? " · gecikme " + Math.round(vision.ageMs) + " ms" : "") : ""
        k.push(root.senderCount > 1 ? { name: "Hedef bilgisi", shortName: "İki yön gönderici", level: 3,
                                         message: "PX4'e (14540) birden çok gönderici: " + sender }
              : vision.live && vision.error !== "" ? { name: "Hedef bilgisi", shortName: "Vision hatası", level: 3,
                                                       message: "Vision zinciri hata bildiriyor: " + vision.error }
              : sender !== "" || vision.live ? { name: "Hedef bilgisi", level: 0,
                                                 message: (sender !== "" ? sender + " çalışıyor" : "yön gönderen yok")
                                                          + (visionText !== "" ? " · " + visionText : "") }
              : { name: "Hedef bilgisi", shortName: "Hedef bilgisi yok", level: root.following ? 2 : 1,
                  message: "yön gönderen yok (sim_yon_paylas, vision_zinciri ya da Kurt'un göndericisi çalışmıyor)" })
        k.push({ name: "Motorlar", message: !mavlink.connected ? "—" : (mavlink.armed ? "çalışıyor · " : "durgun · ")
                 + Theme.num(mavlink.altitude, 1) + " m", level: mavlink.connected ? 0 : 1 })
        k.push(camera.live ? { name: "Kamera", message: "canlı · " + Theme.num(camera.frameRate, 0) + " FPS", level: 0 }
              : { name: "Kamera", shortName: "Görüntü gelmiyor", message: sim ? "görüntü gelmiyor (Gazebo kamerası)" : "görüntü gelmiyor (aktarım m24'te)",
                  level: sim && simStatus.running ? 2 : 1 })
        if (sim) {
            var recording = processes.isRunning("sim_kayit")
            k.push({ name: "Kayıt", level: recording ? 0 : 1,
                     message: recording ? "sim_kayit sürüyor" + (processes.detailOf("sim_kayit") !== "" ? ": " + processes.detailOf("sim_kayit") : "") : "kayıt yok" })
        }
        if (!sim) {
            k.push({ name: "Batarya", shortName: "Batarya %" + mavlink.battery, message: mavlink.battery >= 0 ? "%" + mavlink.battery : "—",
                     level: mavlink.battery < 0 ? 1 : mavlink.battery < 20 ? 3 : mavlink.battery < 35 ? 2 : 0 })
            k.push({ name: "Telsiz", shortName: "Telsiz zayıf", message: mavlink.radio >= 0 ? "%" + mavlink.radio + " · hatalı paket " + mavlink.radioErrors : "—",
                     level: mavlink.radio < 0 ? 1 : mavlink.radio < 30 ? 2 : 0 })
        }
        return k
    }
    readonly property var statusHeadline: statusSummary.headline(statusItems)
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
        if (id === "qgc") openQgc()
        else if (id === "openSim") openSimDialog()
        else if (id === "closeSim") confirmDialog.ask("Sim kapatılsın mı?", "PX4'e Ctrl+C (SIGINT) gider: \"PX4 SITL\" penceresinde pxh>'te Ctrl+C'ye basmakla aynıdır. Gazebo da kapanır.", "Simi kapat", "closeSim")
        else if (id === "closeGazebo") confirmDialog.ask("Gazebo kapatılsın mı?", "PX4 olmadan çalışan Gazebo'ya (bu bölümdeki sunucu ve pencere) Ctrl+C (SIGINT) gider; 5 sn'de kapanmazsa SIGTERM.", "Gazebo'yu kapat", "closeGazebo")
    }
    ConfirmDialog {
        id: confirmDialog
        onAccepted: {
            if (actionId === "closeSim") root.closeSim()
            else if (actionId === "closeGazebo") root.closeGazebo()
            else if (actionId === "switchPreset") { root.stopChain(); presetRestart.restart() }
            else if (actionId === "active") activeLater.start()
            else if (actionId === "activeAfterStop") { processes.interrupt("sim_yon_paylas"); processes.interrupt("kurt_sender"); activeLater.start() }
        }
    }

    // --- the pipeline and a block's details (open blocks, K12) -------------------------------------------------------
    property string selectedBlock: "algilayici"
    readonly property real tiltDeg: mavlink.attitudeSeen ? Math.acos(Math.cos(mavlink.roll) * Math.cos(mavlink.pitch)) * 180 / Math.PI : 0
    property var pipelineBoxes: []
    property var pipelineArrows: []
    property var simChips: []              // the SİM row and the position line (SimBlocks; sim only)
    property var positionInfo: ({})        // sim_konum_paylas's newest message (the top view draws its position)
    property var followInfo: ({})          // the PX4 bridge's newest "takip_modu" (sim; empty: the bridge does not run)
    property var droneInfo: ({})           // … and "dron"
    property var followSeries: ({})        // the last 10 s for the Takip modu / Dron card's graph (only while one is open)
    property var followTransitions: ({})   // how often each change of Kurt's state machine happened
    property var blockInfo: ({})
    property string blockFlow: ""          // "Giren: …\nÇıkan: …" of the selected block
    // what the scene says, for the SİM boxes without a message of their own (Dünya ve insan, Rota)
    function sceneFacts() {
        return { world: settings.world, personHeight: scene.personHeight, sceneLive: scene.live, route: scene.route,
                 section: scene.section, percent: scene.percent, flightMode: mavlink.connected ? mavlink.flightMode : "" }
    }
    // a block's live values: the chain's slot, or a SİM box's message (m06 Adım 51)
    function infoOf(slot) {
        if (simBlocks.isSimSlotOf(slot)) return simBlocks.cardInfoOf(slot, sceneFacts())
        if (slot === "takip_modu") return followInfo
        if (slot === "dron") return droneInfo
        return vision.live ? vision.slotInfo(slot) : ({})
    }
    function flowOf(slot) {
        if (simBlocks.isSimSlotOf(slot)) return simBlocks.flowTextOf(slot, sceneFacts())
        if (slot === "takip_modu" || slot === "dron") return sim ? bridge.flowTextOf(slot, slot === "takip_modu" ? followInfo : droneInfo) : ""
        return vision.live ? pipeline.flowTextOf(slot, vision.packet) : ""
    }
    function refreshPipeline() {
        var chain = processes.isRunning("vision_zinciri")
        followInfo = sim ? bridge.messageOf("takip_modu") : ({})
        droneInfo = sim ? bridge.messageOf("dron") : ({})
        var px4Card = isShown("blocks") && (selectedBlock === "takip_modu" || selectedBlock === "dron")
        followSeries = sim && px4Card ? bridge.series() : ({})
        followTransitions = sim ? bridge.transitions() : ({})
        pipelineBoxes = pipeline.boxes(sim, chain, vision.live, vision.packet, catalog.cards, mavlink.connected, mavlink.flightMode,
                                       tiltDeg, mavlink.altitude, followInfo, droneInfo)
        pipelineArrows = pipeline.arrows(sim, chain, vision.live, vision.packet, mavlink.connected, mavlink.flightMode, followInfo)
        simChips = sim ? simBlocks.chipsOf(sceneFacts(), catalog.cards) : []
        positionInfo = sim ? simBlocks.messageOf("konum_kaynagi") : ({})
        blockInfo = infoOf(selectedBlock)
        blockFlow = flowOf(selectedBlock)
    }
    // five times a second: a status stream of 30 packets a second never rebuilds the panel (spec 10)
    Timer { interval: 200; repeat: true; running: true; triggeredOnStart: true; onTriggered: root.refreshPipeline() }
    // --- the chain: presets, start / stop, shadow / active mode, model (open blocks, spec requirement 7) ---------------
    readonly property bool chainRunning: processes.isRunning("vision_zinciri")
    readonly property bool lockedNow: !sim && (mavlink.armed || !mavlink.connected)  // spec 6: no change while motors run
    readonly property string runningPreset: chainRunning ? (vision.packet.tarif || processes.detailOf("vision_zinciri")) : ""
    readonly property bool chainActive: vision.live && vision.fieldText("kip") === "etkin"
    property string modelError: ""
    property var pendingPreset: null
    // vision_zinciri <preset> in a session of its own; an off-screen run never starts the real chain
    function startChain(preset) {
        if (chainRunning) { logEvent("Zincir zaten çalışıyor: önce Durdur", 2); return }
        if (!appInfo.windowed && settings.chainCommand === "vision_zinciri") {
            logEvent("Zincir başlatılmadı: ekran dışı çalıştırma (terminalde: vision_zinciri " + preset.name + ")", 1); return
        }
        var own = preset.file.indexOf(settings.visionDir + "/config/tarifler/") !== 0
        var pid = launcher.start("vision_zinciri", settings.chainCommand, [own ? preset.file : preset.name], settings.visionDir)
        logEvent(pid > 0 ? "Zincir başlatılıyor: vision_zinciri " + preset.name + " (" + (preset.mode === "etkin" ? "active" : "shadow") + " mode)"
                         : "Zincir başlatılamadı: " + settings.chainCommand, pid > 0 ? 1 : 3)
    }
    function stopChain() {
        var n = processes.interrupt("vision_zinciri")
        logEvent(n > 0 ? "Zincire Ctrl+C (SIGINT) gönderildi" : "Durdurulacak zincir bulunamadı", n > 0 ? 1 : 2)
    }
    // choosing a preset while a chain runs: stop it, start the new one when it is gone
    function switchPreset(preset) {
        if (!chainRunning) { startChain(preset); return }
        pendingPreset = preset
        if (following && chainActive)
            confirmDialog.ask("Preset değişsin mi?", "Zincir yeniden başlarken yön ~1,5 sn gelmez; Kurt'un modu 1 sn'yi geçerse Hold ister. "
                              + "İstersen önce Mod ▾ → Hold.", "Değiştir", "switchPreset")
        else { stopChain(); presetRestart.restart() }
    }
    Timer { id: presetRestart; interval: 500; repeat: true
        onTriggered: if (!root.chainRunning && root.pendingPreset) { stop(); root.startChain(root.pendingPreset); root.pendingPreset = null } }
    // shadow / active (PX4'e gönder): one sender to PX4's 14540 at a time
    function setChainMode(active) {
        if (!active) { channel.request({ komut: "kip", kip: "golge" }); logEvent("İstek: shadow mode", 1); return }
        if (processes.directionSenders > 0)
            confirmDialog.ask("Active mode'a geçilsin mi?", "PX4'e (14540) şu an " + processes.directionSender + " gönderiyor; aynı anda tek gönderici olur. "
                              + "Önce o durdurulur, sonra zincirin yönü PX4'e gider.", "Durdur ve geç", "activeAfterStop")
        else
            confirmDialog.ask("Active mode'a geçilsin mi?", "Zincirin yönü PX4'e (AF_LOS) gider" + (following ? "; takas takibi ~1,5 sn keser, Hold'a geçebilir." : "."),
                              "Active mode", "active")
    }
    Timer { id: activeLater; interval: 1000; onTriggered: { channel.request({ komut: "kip", kip: "etkin" }); root.logEvent("İstek: active mode", 1) } }
    // "Model yükle…": the file's first bytes are checked here, the rest by the chain (m08)
    function loadModel(path) {
        modelError = modelCheck.check(path, sim)
        if (modelError !== "") { logEvent("Model reddedildi: " + modelError, 2); return }
        channel.request({ komut: "model", yol: path })
        logEvent("İstek: model " + path, 1)
    }
    Connections {
        target: portal
        function onFileChosen(path) { root.loadModel(path) }
        function onError(msg) { root.modelError = msg }
    }

    // Follow Target through the PX4 bridge's request channel (H27; the interface opens no MAVLink link)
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
        setPanelOpen("blocks", true)
    }

    // --- sim control (spec 5; sim only) -----------------------------------------------------------------------------
    SimOpenDialog { id: simOpenDialog; root: root }
    function openSimDialog() { simOpenDialog.open() }
    property string simHeightText: ""   // the height the interface opened the sim with ("" = not opened here)
    // Ubuntu's terminal ("PX4 SITL") with the standard command, in a session of its own; an off-screen run never opens
    // a real terminal (a test gives a fake one with --terminal)
    function openSim(folder, line, heightText) {
        var dir = settings.expandPath(folder)
        if (!appInfo.windowed && settings.terminal === "gnome-terminal") {
            logEvent("Sim açılmadı: ekran dışı çalıştırma (terminalde: " + line + ")", 1); return
        }
        var pid = launcher.start("sim", settings.terminal, simControl.terminalArguments(dir, line), dir)
        if (pid > 0) {
            simControl.openedByUs()
            simHeightText = heightText
            logEvent("Sim açılıyor: \"PX4 SITL\" penceresinde " + line, 1)
        } else {
            logEvent("Terminal açılamadı: " + settings.terminal, 3)
        }
    }
    function closeSim() {
        var n = processes.interrupt("px4")
        logEvent(n > 0 ? "Simi kapat: PX4'e Ctrl+C (SIGINT) gönderildi" : "Simi kapat: bu bölümde çalışan PX4 bulunamadı", n > 0 ? 1 : 2)
        if (n > 0) closeCheck.restart()
    }
    Timer { id: closeCheck; interval: 10000; onTriggered: if (processes.px4Running) root.logEvent("PX4 10 sn içinde kapanmadı: \"PX4 SITL\" penceresindeki pxh>'e bakın", 2) }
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
            var action = simControl.watchOrphan(processes.px4Running, processes.gzServer || processes.isRunning("gz_gui"))
            if (action === 1) root.logEvent("Gazebo arkada kaldı: PX4 yok (başka yerden açılmış sim; Durum → Gazebo'yu kapat)", 2)
            else if (action === 2) { processes.interrupt("gz_server"); processes.interrupt("gz_gui"); root.logEvent("Gazebo arkada kalmıştı (PX4 kapandı): Ctrl+C gönderildi", 2) }
            else if (action === 3) { processes.terminate("gz_server"); processes.terminate("gz_gui"); root.logEvent("Gazebo arkada kalmıştı: kapatıldı (SIGTERM)", 2) }
        }
    }
    // px4-commander goes to the PX4 that runs (its folder and instance), else to the settings' folder
    readonly property string px4TargetFolder: processes.px4Running && processes.px4Folder !== "" ? processes.px4Folder : settings.autopilotDir
    readonly property int px4TargetInstance: processes.px4Running ? processes.px4Instance : appInfo.px4Instance
    onPx4TargetFolderChanged: px4.setTarget(px4TargetFolder, px4TargetInstance)
    onPx4TargetInstanceChanged: px4.setTarget(px4TargetFolder, px4TargetInstance)

    // --- the person by keyboard (panel.md "Klavyeyle yönetme"; sim only) ---------------------------------------------
    property bool keyboardOn: false
    property var keysDown: ({ w: false, a: false, s: false, d: false, shift: false })
    property var keyCommand: ({ speed: 0, theta: 0 })
    readonly property bool anyKeyDown: keysDown.w || keysDown.a || keysDown.s || keysDown.d
    function setKey(name, down) {
        if (keysDown[name] === down) return
        var k = Object.assign({}, keysDown)
        k[name] = down
        keysDown = k
        // the direction is fixed in the world when the keys change (the drone turning does not bend the walk)
        keyCommand = simControl.keyCommand(k.w, k.a, k.s, k.d, k.shift, scene.droneYaw)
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
    onActiveChanged: if (!active) releaseAllKeys()
    onSimChanged: if (!sim && keyboardOn) setKeyboardOn(false)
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
        if (settings.qgcPath === "") { logEvent("QGC'nin dosyası ayarlarda yok (☰ Paneller → Ayarlar…)", 2); return }
        var pid = launcher.start("qgc", settings.qgcPath, [])
        logEvent(pid > 0 ? "QGC açılıyor (günlük " + shortPath(launcher.lastLog) + ")" : "QGC açılamadı: " + settings.qgcPath, pid > 0 ? 1 : 3)
    }

    // --- shortcuts ----------------------------------------------------------------------------------------------------
    Shortcut { sequence: "Ctrl+D"; onActivated: root.setPanelOpen("metrics", !openState.metrics) }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Shortcut { sequence: "Ctrl+,"; onActivated: settingsDialog.open() }
    Shortcut { sequence: "P"; enabled: root.sim; onActivated: simStatus.paused ? simStatus.resume() : simStatus.pause() }
    Shortcut { sequence: "N"; enabled: root.sim; onActivated: simStatus.step() }

    // --- the window ---------------------------------------------------------------------------------------------------
    TopBar {
        id: strip
        root: root
        anchors { left: parent.left; right: parent.right; top: parent.top }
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
                SplitView.fillHeight: !root.isShown("topView")
                onCloseRequested: root.setPanelOpen("numbers", false)
            }
        }
    }

    // nothing open at all: say where the panels are
    Text {
        visible: !root.middleOpen && !root.rightDockOpen && !root.isShown("blocks") && !root.isShown("pipeline")
        anchors.centerIn: mainSplit
        text: "Bütün paneller kapalı. Soldaki çubuktan ya da ☰ Paneller menüsünden açabilirsiniz."
        color: Theme.textMuted
        font.pixelSize: 15
    }

    HelpDialog { id: help; root: root }
    SettingsDialog { id: settingsDialog; root: root }
    function openHelp() { help.open() }
    function openSettings() { settingsDialog.open() }
    // Gazebo's own window ("gz sim -g") joins the running sim; never opened by an off-screen test run
    function openGazebo() {
        if (!appInfo.windowed) { logEvent("Gazebo penceresi açılmadı: ekran dışı çalıştırma (komut: gz sim -g)", 1); return }
        var ok = px4.openGazebo()
        logEvent(ok ? "Gazebo penceresi açılıyor (gz sim -g)" : "Gazebo penceresi açılamadı", ok ? 1 : 2)
    }
}
