// "Sayılar": by default the attitude indicator, the 3D attitude view and four numbers; "✎ Düzenle" picks and orders them
// from panel.md's twelve (and the sim speed, QGC's values, the two instruments). The choice is part of the layout of each
// mode (saved with it, "Varsayılan düzene dön" brings the default back). The attitude indicator and the 3D view open on
// every start: see load.
// In the sim the numbers are the truth (Gazebo's poses, sim_kutu_paylas's box); in real flight they are estimates
// (the Vision chain's direction + PX4's attitude and height, flat ground) and say so ("tahmin").
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "."

Panel {
    id: p
    property var root
    // open on every start, in this order at the top of the card when missing
    readonly property var openOnStart: ["qgcAttitudeIndicator", "attitude3d"]
    readonly property var defaultChoice: openOnStart.concat(["ground", "bearing", "visible", "lastLoss"])
    property var selected: defaultChoice
    // the saved choices (one per mode, root.key("numbers")) already read in this run of the interface
    property var readInThisRun: ({})
    // every number this panel knows, in panel.md's order; simOnly ones are not offered in real flight
    readonly property var catalog: [
        { id: "ground", name: "Yerdeki uzaklık" }, { id: "camera", name: "Kameraya uzaklık" },
        { id: "bearing", name: "Sağ-sol açısı" }, { id: "down", name: "Aşağı bakış açısı" },
        { id: "visible", name: p.sim ? "Görünen kısım" : "Confidence" }, { id: "margin", name: "Kenara uzaklık" },
        { id: "personSpeed", name: "İnsanın hızı" }, { id: "droneSpeed", name: "Dronun hızı" },
        { id: "droneTilt", name: "Dronun eğimi" }, { id: "height", name: "Dronun Altitude'u" },
        { id: "lastLoss", name: "Son kayıp" }, { id: "lossCount", name: "Kayıp sayısı" },
        { id: "simSpeed", name: "RTF (sim hızı)", simOnly: true },
        { id: "followState", name: "Takip durumu" },
        // the 3D attitude view (its own, apart from QGC's 2D attitude indicator); its size as that one's (spanOf)
        { id: "attitude3d", name: "Yönelim (3B)", instrument: "attitude3d" },
        // QGC's telemetry bar, PX4's values computed as QGC v5.1.4 computes them (MavlinkDecoder::qgcValues);
        // qgc = the name under the value on QGC's screen (the bar's own labels,
        // InstrumentValueData's text, not the facts' longer shortDescription); "⏱": QGC's stopwatch icon
        { id: "qgcGroundSpeed", name: "Yer hızı", qgc: "GroundSpd", key: "groundSpeed", unit: "m/s" },
        { id: "qgcAltitude", name: "Altitude", qgc: "Alt", key: "altitude", unit: "m" },
        { id: "qgcHomeDistance", name: "Eve uzaklık", qgc: "Distance to Home", key: "homeDistance", unit: "m" },
        { id: "qgcPitch", name: "Pitch", qgc: "Pitch", key: "pitch", unit: "°" },
        { id: "qgcClimbRate", name: "Tırmanma hızı", qgc: "Climb Rate", key: "climbRate", unit: "m/s" },
        { id: "qgcFlightTime", name: "Uçuş süresi", qgc: "⏱", key: "flightTime", unit: "" },
        { id: "qgcFlightDistance", name: "Uçuş mesafesi", qgc: "Flight Distance", key: "flightDistance", unit: "m" },
        { id: "qgcRoll", name: "Roll", qgc: "Roll", key: "roll", unit: "°" },
        // QGC's "Next WP distance" (NAV_CONTROLLER_OUTPUT: PX4 v1.17 never sends it for a multicopter, only
        // in the list), its battery (BATTERY_STATUS) and its attitude indicator (QGCAttitudeWidget)
        { id: "qgcNextWaypoint", name: "Sonraki noktaya uzaklık", qgc: "Next WP distance", key: "nextWaypointDistance", unit: "m" },
        { id: "qgcBattery", name: "Battery", special: "battery" },
        { id: "qgcAttitudeIndicator", name: "Yapay ufuk", special: "attitude" },
        { id: "gps", name: "GPS", special: "gps" }
    ]
    function entryOf(id) { return catalog.filter(function (c) { return c.id === id })[0] }
    function isQgc(c) { return c.qgc !== undefined || c.special !== undefined }
    // QGC's bar values (catalog order); QGC's battery and attitude indicator
    readonly property var qgcIds: catalog.filter(function (c) { return c.qgc !== undefined }).map(function (c) { return c.id })
    readonly property var qgcSpecialIds: catalog.filter(function (c) { return c.special !== undefined }).map(function (c) { return c.id })
    // what "QGC'deki değerleri ekle" adds, in this order: the bar's eight, the attitude indicator, the battery and
    // the GPS (the indicator first: with the four default gauges no cell is left empty between them in two columns). Next WP
    // distance stays in the list below the button: PX4 v1.17 sends it only for a rover, on the X500 it would be empty
    readonly property var qgcSet: ["qgcGroundSpeed", "qgcAltitude", "qgcHomeDistance", "qgcClimbRate", "qgcFlightTime",
                                   "qgcFlightDistance", "qgcPitch", "qgcRoll", "qgcAttitudeIndicator", "qgcBattery", "gps"]
    readonly property var qgcMissing: qgcSet.filter(function (id) { return selected.indexOf(id) < 0 })
    // the editor's QGC part: everything of QGC's not shown, the button's first
    readonly property var qgcUnpicked: qgcSet.concat(qgcIds.concat(qgcSpecialIds).filter(function (id) { return qgcSet.indexOf(id) < 0 }))
                                       .filter(function (id) { return selected.indexOf(id) < 0 })
    function addQgc() { save(selected.concat(qgcMissing)) }
    readonly property var shown: selected.filter(function (id) { return id !== "simSpeed" || root.sim })

    heading: "Değerler"
    subtitle: shown.length + " gösterge · " + (fromRecord ? "kayıttan · o uçuşun kaydı (ground truth)"
                                                : root.sim ? (p.width >= 420 ? "ground truth (simin bildiği)" : "ground truth") : "algılamadan tahmin")
    buttons: [ AfButton { objectName: "numbers_edit"; text: "✎ Düzenle"; fontSize: 14; implicitHeight: 24; chosen: editor.opened
                          tip: "Göstergeleri seç ve sırala (düzenle birlikte hatırlanır)"; onClicked: editor.opened ? editor.close() : editor.open() } ]

    // the mode's saved choice ("" or none: the default). The first time in a run (load runs again at every view and mode
    // change) the attitude indicator and the 3D view missing from it go to the top, the indicator first, and that is
    // saved, so that the later loads of this run (a view or the other mode and back) find them; one already in it keeps
    // its place. Closed with ✎ Düzenle they stay closed until the next start
    function load() {
        var key = root.key("numbers")
        var v = layoutStore.read(key, "")
        var list = v === "" || v === undefined ? defaultChoice : String(v).split(",")
        if (!readInThisRun[key]) {
            readInThisRun[key] = true
            var missing = openOnStart.filter(function (id) { return list.indexOf(id) < 0 })
            if (missing.length > 0) { save(missing.concat(list)); return }
        }
        selected = list
    }
    function save(list) {
        selected = list
        layoutStore.write(root.key("numbers"), list.join(","))
    }
    function toggle(id) {
        var list = selected.slice()
        var i = list.indexOf(id)
        if (i >= 0) list.splice(i, 1); else list.push(id)
        save(list)
    }
    function move(id, step) {
        var list = selected.slice()
        var i = list.indexOf(id), j = i + step
        if (i < 0 || j < 0 || j >= list.length) return
        list[i] = list[j]; list[j] = id
        save(list)
    }

    readonly property int gaugeMinWidth: 190   // "00:00:00" at the value's size, and the margins
    readonly property int gaugeMinHeight: 92   // name, value, the grey line
    readonly property int columns: grid.columns
    // from the rows, not from what the grid measures: the grid's width leaves room for the scroll bar, and its height
    // follows its width (Qt: "Binding loop detected for property width")
    readonly property real gridHeight: grid.rows * grid.rowHeight + (grid.rows - 1) * grid.rowSpacing
    readonly property bool scrolls: gridHeight > flick.height
    property double now: Date.now()
    Timer { interval: 1000; running: p.visible; repeat: true; onTriggered: p.now = Date.now() }

    // the inputs of the numbers (sim: truth; real: estimate); a playback: the recording's truth (spec 14b)
    readonly property var est: root.estimate
    readonly property var followInfo: root.followInfo
    readonly property bool fromRecord: root.sceneFromRecord
    readonly property var sc: root.sceneNow
    readonly property bool sim: root.sim || fromRecord
    readonly property real ground: sim ? (sc.personSeen && sc.droneSeen ? sc.groundDistance : -1) : (est.valid ? est.ground : -1)
    readonly property real drop: (sim ? sc.droneHeight : mavlink.altitude) - 0.86
    readonly property var simBox: sim && sc.boxLive && sc.box.length >= 4 ? sc.box : null
    readonly property var realBox: !sim && vision.live && vision.selected >= 0 && vision.selected < vision.boxes.length ? vision.boxes[vision.selected] : null
    // a playback: PX4's values of that moment from the trial's px4.ulg (FlightLog: as QGC would have shown them); why there
    // are none, "" when there are
    readonly property var logged: fromRecord && timeline.telemetryReady ? timeline.telemetryAt(sc.rowTime) : ({})
    readonly property string notLogged: !timeline.telemetryReady ? "PX4 kaydı okunuyor…" : timeline.telemetryProblem !== "" ? timeline.telemetryProblem
                                        : logged.battery === undefined ? "PX4 kaydında bu an yok" : ""
    function tahmin(name) { return sim ? name : name + " (tahmin)" }
    function signed(v, digits) { return (v > 0 ? "+" : "") + Theme.num(v, digits) }

    // one of QGC's values (catalog's qgc entries): the same number as QGC's bar, or "—" and why not
    function qgcGauge(c) {
        var none = function (why) { return { name: c.name, value: "—", unit: "", below: why } }
        if (fromRecord) {
            var r = logged[c.key]
            if (c.key === "nextWaypointDistance") return none("PX4 v1.17 çok rotorda yollamıyor")
            if (notLogged !== "") return none(notLogged)
            if (!r || !r.has) return none(c.key === "flightTime" || c.key === "flightDistance" ? "motorlar daha çalışmadı"
                                          : c.key === "homeDistance" && !logged.homeSeen ? "kayıtta ev konumu yok" : "PX4 kaydında bu an yok")
            return { name: c.name, value: c.key === "flightTime" ? r.text : r.text.replace(".", ","), unit: c.unit,
                     below: c.key === "flightDistance" && logged.flownFromStart ? "kaydın başından beri" : "QGC: " + c.qgc + " · kayıttan" }
        }
        if (!mavlink.everConnected) return none("QGC'den MAVLink gelmiyor")
        var q = mavlink.qgc
        var v = q[c.key]
        var time = c.key === "flightTime" || c.key === "flightDistance"
        if (!v || !v.has) {
            return none(time ? "bu açılışta motorlar hiç çalışmadı"
                        : c.key === "homeDistance" ? (q.homeSeen ? "PX4'ten konum gelmedi" : "ev konumu henüz gelmedi")
                        : c.key === "altitude" ? (q.altitudeInvalid ? "PX4'ün Altitude değeri geçersiz" : "PX4'ten Altitude gelmedi")
                        : c.key === "nextWaypointDistance" ? "PX4 v1.17 çok rotorda yollamıyor"
                        : c.key === "pitch" || c.key === "roll" ? "PX4'ten ATTITUDE gelmedi" : "PX4'ten VFR_HUD gelmedi")
        }
        // PX4 sends it only while its topic changes (a rover's mission): stopped, not a distance any more
        if (v.stale && mavlink.connected) return none("PX4 yollamayı bıraktı")
        return { name: c.name, value: c.key === "flightTime" ? v.text : v.text.replace(".", ","), unit: c.unit,
                 below: !mavlink.connected ? "PX4 sustu · son değer"
                        : time && q.armedAtFirstSight ? "arayüz açıldığından beri (Armed'dı)" : "QGC: " + c.qgc + " · PX4" }
    }

    // QGC's attitude indicator: PX4's attitude as QGC reads it (MavlinkDecoder::qgcValues: roll, pitch), or grey
    // with "—" and why not
    function qgcAttitude(c) {
        var o = { name: c.name, value: "—", unit: "", below: "", instrument: "attitude", live: false, roll: 0, pitch: 0 }
        var q = mavlink.qgc
        if (fromRecord) {
            o.below = notLogged !== "" ? notLogged : !logged.attitude.has ? "PX4 kaydında bu an yok" : "PX4'ün değeri · kayıttan"
            if (notLogged === "" && logged.attitude.has) { o.value = ""; o.live = true; o.roll = logged.attitude.roll; o.pitch = logged.attitude.pitch }
        } else if (!mavlink.everConnected) o.below = "QGC'den MAVLink gelmiyor"
        else if (!q.roll || !q.roll.has) o.below = "PX4'ten ATTITUDE gelmedi"
        else {
            o.value = ""
            o.live = true
            o.roll = q.roll.value
            o.pitch = q.pitch.value
            o.below = !mavlink.connected ? "PX4 sustu · son değer" : "QGC'deki değer · PX4"
        }
        return o
    }

    // the 3D attitude view: PX4's ATTITUDE (the view reads mavlink.attitude itself, at the message's rate; this follows
    // only the summary, 5 a second): live while PX4's heartbeat and its ATTITUDE come; the last attitude in grey when
    // PX4 fell silent or ATTITUDE stopped (2 s); without any, grey and level with "—"; and why, in the grey line
    function attitude3d(c) {
        var o = { name: c.name, value: "—", unit: "", below: "", instrument: "attitude3d", live: false, hasValue: false, roll: 0, pitch: 0 }
        if (fromRecord) {
            o.below = notLogged !== "" ? notLogged : !logged.attitude.has ? "PX4 kaydında bu an yok" : "PX4'ün değeri · kayıttan"
            if (notLogged === "" && logged.attitude.has) {
                o.value = ""; o.hasValue = o.live = true
                o.recorded = Qt.vector3d(logged.attitude.roll, logged.attitude.pitch, logged.attitude.yaw)
            }
        } else if (!mavlink.everConnected) o.below = "QGC'den MAVLink gelmiyor"
        else if (!mavlink.attitudeSeen) o.below = "PX4'ten ATTITUDE gelmedi"
        else {
            o.value = ""
            o.hasValue = true
            o.live = mavlink.connected && mavlink.attitudeRate > 0
            o.below = !mavlink.connected ? "PX4 sustu · son değer"
                      : mavlink.attitudeRate <= 0 ? "ATTITUDE gelmiyor · son değer"
                      : "PX4'ün ATTITUDE'u · " + Theme.num(mavlink.attitudeRate, 0) + "/sn"
        }
        return o
    }

    // QGC's battery 0 (BatteryFactGroup: BATTERY_STATUS only): the percent; volts and amperes under it; the colour
    // PX4's own level (charge_state: LOW orange; CRITICAL, EMERGENCY, FAILED, UNHEALTHY red), no threshold of ours
    readonly property string simBatteryTip: "Simde bu, PX4'ün benzetilmiş Battery değeri (battery_simulator): Armed iken\n"
        + "SIM_BAT_DRAIN hızıyla iner (varsayılan: 60 sn'de %100), SIM_BAT_MIN_PCT'de\n"
        + "durur (varsayılan %50), Disarmed olunca yeniden dolar. Akım ölçülmez:\n"
        + "PX4 −1 A yollar, QGC de −1,00 A gösterir."
    readonly property string nextWaypointTip: "QGC'nin gösterdiği değer (NAV_CONTROLLER_OUTPUT mesajı).\n"
        + "PX4 v1.17 bu mesajı X500 gibi çok rotorlu araçta göndermez;\n"
        + "QGC orada 0 m gösterir."
    function qgcBattery(c) {
        var tip = "QGC'nin gösterdiği değer (BATTERY_STATUS mesajı, battery 0): yüzde,\n"
            + "hücrelerin toplam gerilimi ve akım. Renk PX4'ün kendi uyarısı\n"
            + "(charge_state): turuncu düşük, kırmızı kritik/acil." + (root.sim ? "\n\n" + simBatteryTip : "")
        var none = function (why) { return { name: c.name, value: "—", unit: "", below: why, tip: tip } }
        if (fromRecord && notLogged !== "") return none(notLogged)
        if (!fromRecord && !mavlink.everConnected) return none("QGC'den MAVLink gelmiyor")
        var b = fromRecord ? logged.battery : mavlink.qgc.battery
        if (!b || !b.has) return none(fromRecord ? "PX4 kaydında bu an yok" : "PX4'ten BATTERY_STATUS gelmedi")
        var comma = function (t) { return t === "" ? "—" : t.replace(".", ",") }
        var st = b.chargeState
        return { name: c.name, value: b.text === "" ? "—" : b.text, unit: b.text === "" ? "" : "%", tip: tip,
                 valueColor: st === 2 ? Theme.warn : st >= 3 && st <= 6 ? Theme.bad : Theme.textPrimary,
                 below: !fromRecord && !mavlink.connected ? "PX4 sustu · son değer"
                        : comma(b.voltage) + " V · " + comma(b.current) + " A · " + (fromRecord ? "kayıttan" : root.sim ? "PX4 sim" : "PX4") }
    }

    // PX4's GPS (GPS_RAW_INT; a playback: sensor_gps of its log): the satellites PX4 uses, under them the kind of fix and
    // HDOP; coloured by the limits PX4 itself has for using the GPS (health.h, gpsLevel)
    function gpsGauge(c) {
        var tip = "PX4'ün kullandığı uydu sayısı (GPS_RAW_INT mesajı).\n3D: konum ve yükseklik var. HDOP küçüldükçe konum kesinleşir.\n"
            + "Turuncu: 6'dan az uydu ya da HDOP 2,5'ten büyük; kırmızı:\n3D konum yok (PX4'ün GPS'i kullanma sınırları)."
            + (sim ? "\n\nSimde GPS benzetilmiştir: hep 3D ve 10 uydu." : "")
        var none = function (why) { return { name: c.name, value: "—", unit: "", below: why, tip: tip } }
        if (fromRecord && notLogged !== "") return none(notLogged)
        if (!fromRecord && !mavlink.everConnected) return none("QGC'den MAVLink gelmiyor")
        var s = fromRecord ? logged.gps : mavlink.qgc.gps
        if (!s || !s.has) return none(fromRecord ? "PX4 kaydında bu an yok" : "PX4'ten GPS_RAW_INT gelmedi")
        if (!fromRecord && mavlink.connected && s.stale) return none("GPS bilgisi kesildi")
        return { name: c.name, value: s.text === "" ? "—" : s.text, unit: s.text === "" ? "" : "uydu", tip: tip,
                 valueColor: s.level === "bad" ? Theme.bad : s.level === "warn" ? Theme.warn : Theme.textPrimary,
                 below: !fromRecord && !mavlink.connected ? "PX4 sustu · son değer"
                        : s.fixText + (s.hdop !== "" ? " · HDOP " + s.hdop.replace(".", ",") : "") + (fromRecord ? " · kayıttan" : root.sim ? " · PX4 sim" : " · PX4") }
    }

    // is a follow mode flying, and what it does. The follow mode's own state (PASİF, TAKİP ...) comes from the PX4 bridge in
    // the sim and from the log in a playback; PX4 does not send it over MAVLink, so in real flight only "Açık"
    function followGauge(c) {
        var tip = "Takip modu uçuyor mu ve ne yapıyor.\nTAKİP: insanı izliyor. KAYIP_BEKLE: insan kayboldu, yerinde bekliyor.\n"
            + "HOLD isteği: insan bulunamadı, PX4'ten Hold istendi. PASİF: mod\ndaha devreye girmedi.\n\n"
            + "Gerçek uçuşta yalnız açık/kapalı görünür: PX4 modun iç durumunu\nMAVLink ile yollamıyor."
        var o = { name: c.name, value: "—", unit: "", below: "", tip: tip }
        var live = !fromRecord && root.sim && bridge.live && followInfo.output !== undefined && followInfo.output !== null
        var af = live ? followInfo.output.auto_follow : null
        var mode = fromRecord ? (root.replayValues.mode || "") : mavlink.connected ? mavlink.flightMode : live ? (followInfo.output.mode || "") : ""
        var state = mode !== "AUTO FOLLOW" ? -1 : fromRecord ? (logged.followState !== undefined ? logged.followState : -1)
                                                             : af && af.state_machine ? af.state_machine.state : -1
        if (mode === "") {
            o.below = fromRecord ? "kayıtta bu anın uçuş modu yok" : mavlink.everConnected ? "PX4 sustu" : "QGC'den MAVLink gelmiyor"
            return o
        }
        if (mode !== "AUTO FOLLOW" && mode !== "Follow Target") {
            o.value = "Kapalı"
            o.below = "uçuş modu: " + mode + (fromRecord ? " · kayıttan" : "")
            return o
        }
        o.value = state >= 0 ? bridge.stateTextOf(state) : "Açık"
        o.valueColor = state === 1 || state < 0 ? Theme.good : state >= 2 ? Theme.warn : Theme.textPrimary
        o.below = mode + (fromRecord ? " · kayıttan" : live && followInfo.status === "stopped" ? " · son değer"
                          : mode === "Follow Target" || state >= 0 ? "" : root.sim ? " · iç durum: köprü yok" : " · iç durum gelmiyor")
        return o
    }

    // the rows of the grid: GridLayout's flow puts each in the next free cell where all of it fits (the cells
    // under and beside a bigger one are taken)
    // The two instruments (attitude indicator, 3D view) take one column each, so that they stand side by side and their
    // pictures, about as wide as high, leave no empty sides; two columns only where one is too narrow to read. Two rows
    // where the rows are high enough for a square picture, else three.
    function isInstrument(id) { return id === "qgcAttitudeIndicator" || id === "attitude3d" }
    function spanOf(id, columns) {
        return isInstrument(id) ? { columns: Math.min(columns, instrumentColumns), rows: instrumentRows } : { columns: 1, rows: 1 }
    }
    readonly property int instrumentMinWidth: 209   // under it the ladder's numbers of the attitude indicator run into each other
    readonly property int instrumentText: 63        // the height of its name, grey line and margins
    readonly property real cellWidth: (flick.width - 10 - grid.columnSpacing * (columns - 1)) / columns   // 10: the scroll bar's place
    readonly property int instrumentColumns: cellWidth >= instrumentMinWidth ? 1 : 2
    readonly property int instrumentRows: {
        var rows = gridRows(shown, columns, 2)
        var high = 2 * rowHeightFor(rows) + grid.rowSpacing
        return high - instrumentText >= instrumentColumns * cellWidth - 24 ? 2 : 3
    }
    function rowHeightFor(rows) { return Math.max(gaugeMinHeight, Math.floor((flick.height - grid.rowSpacing * (rows - 1)) / rows)) }
    // high: the rows an instrument takes (instrumentRows when not given)
    function gridRows(ids, columns, high) {
        var taken = {}, row = 0, col = 0, rows = 1
        var free = function (r, c, sp) {
            if (c + sp.columns > columns) return false
            for (var i = 0; i < sp.rows; i++) for (var j = 0; j < sp.columns; j++) if (taken[(r + i) + ":" + (c + j)]) return false
            return true
        }
        for (var i = 0; i < ids.length; i++) {
            var sp = isInstrument(ids[i]) ? { columns: Math.min(columns, instrumentColumns), rows: high || instrumentRows }
                                          : { columns: 1, rows: 1 }
            while (!free(row, col, sp)) { if (++col >= columns) { col = 0; row++ } }
            for (var r = 0; r < sp.rows; r++) for (var k = 0; k < sp.columns; k++) taken[(row + r) + ":" + (col + k)] = true
            rows = Math.max(rows, row + sp.rows)
            if (++col >= columns) { col = 0; row++ }
        }
        return rows
    }

    // one object per number: name, value, unit, the grey line under it, the bar
    function gauge(id) {
        var entry = entryOf(id)
        if (entry && entry.qgc !== undefined) {
            var o = qgcGauge(entry)
            if (entry.key === "nextWaypointDistance") o.tip = nextWaypointTip
            return o
        }
        if (entry && entry.special === "attitude") return qgcAttitude(entry)
        if (entry && entry.instrument === "attitude3d") return attitude3d(entry)
        if (entry && entry.special === "battery") return qgcBattery(entry)
        if (entry && entry.special === "gps") return gpsGauge(entry)
        if (id === "followState") return followGauge(entry)
        switch (id) {
        case "ground":
            return { name: tahmin("Yerdeki uzaklık"), value: ground >= 0 ? Theme.num(ground, 1) : "—", unit: ground >= 0 ? "m" : "",
                     below: ground >= 0 ? "istenen " + Theme.num(Theme.wantedDistance, 0) + " · fark " + signed(ground - Theme.wantedDistance, 1)
                                        : (sim ? "Gazebo'da dron ya da insan yok" : "algılama ya da Altitude yok"),
                     bar: ground >= 0 ? ground / 25 : -1 }
        case "camera":
            var cam = ground >= 0 && drop > 0 ? Math.sqrt(ground * ground + drop * drop) : -1
            return { name: tahmin("Kameraya uzaklık"), value: cam >= 0 ? Theme.num(cam, 1) : "—", unit: cam >= 0 ? "m" : "",
                     below: "kameradan hedef noktasına düz çizgi", bar: cam >= 0 ? cam / 30 : -1 }
        case "bearing":
            var has = sim ? sc.personSeen && sc.droneSeen : est.valid
            var a = sim ? sc.bearing : (est.valid ? est.bearing : 0)
            return { name: tahmin("Sağ-sol açısı"), value: has ? Math.abs(Math.round(a)) + "°" : "—",
                     unit: !has ? "" : Math.round(a) === 0 ? "ortada" : a > 0 ? "sağda" : "solda",
                     below: "dronun baktığı yöne göre", bar: has ? 0.5 + a / Theme.hfov : -1 }
        case "down":
            var d = ground > 0 && drop > 0 ? Math.atan2(drop, ground) * 180 / Math.PI : -1
            return { name: tahmin("Aşağı bakış açısı"), value: d >= 0 ? Math.round(d) + "°" : "—", unit: "",
                     below: "kamera " + Theme.num(Theme.cameraTilt, 0) + "° aşağı bakıyor", bar: d >= 0 ? d / 90 : -1 }
        case "visible":
            if (!sim)
                return { name: "Confidence", value: vision.live ? "%" + Math.round(vision.bestConfidence * 100) : "—", unit: "",
                         below: vision.live ? "modelin bu karedeki confidence'ı" : "Vision durumu gelmiyor",
                         bar: vision.live ? vision.bestConfidence : -1, filled: true, barColor: vision.targetSeen ? Theme.good : Theme.bad }
            var b = root.simBadge
            return { name: "Görünen kısım", value: b ? "%" + Math.round(b.visible * 100) : "—", unit: "",
                     below: b ? (b.state === "KADRAJDA" ? "insanın tamamı görüntüde" : b.state === "KISMEN" ? "bir kısmı görüntüde"
                                 : "kayıp" + (b.edge !== "" ? " (" + b.edge + ")" : ""))
                              : fromRecord ? "kayıtta yok" : (sc.live ? "ground truth yayını çalışmıyor" : "Gazebo dinlenmiyor"),
                     bar: b ? b.visible : -1, filled: true, barColor: b && b.visible >= 0.5 ? Theme.good : Theme.bad }
        case "margin":
            var box = sim ? simBox : realBox
            var m = box ? geometry.edgeMargin(box, root.frameW, root.frameH) : null
            return { name: "Kenara uzaklık", value: m !== null ? Math.round(m) : "—", unit: m !== null ? "px" : "",
                     below: m === null ? (sim ? "ground truth yayını çalışmıyor" : "seçilen kutu yok")
                                       : m < 0 ? "kutu görüntünün dışına taşıyor" : "kutunun en yakın kenara uzaklığı (tam boy)",
                     bar: m !== null ? Math.max(0, m) / 400 : -1 }
        case "personSpeed":
            return { name: "İnsanın hızı", value: sim && sc.personSeen ? Theme.num(sc.personSpeed, 1) : "—",
                     unit: sim && sc.personSeen ? "m/s" : "", below: sim ? "yerde, sim saatiyle" : "bilinmiyor (gerçek uçuşta ölçülmüyor)",
                     bar: sim && sc.personSeen ? sc.personSpeed / 4 : -1 }
        case "droneSpeed":
            var v = sim ? (sc.droneSeen ? sc.droneSpeed : -1) : (mavlink.connected ? mavlink.groundSpeed : -1)
            return { name: "Dronun hızı", value: v >= 0 ? Theme.num(v, 1) : "—", unit: v >= 0 ? "m/s" : "",
                     below: fromRecord ? "yerde, kaydın konumlarından" : sim ? "yerde, Gazebo'nun konumlarından" : "PX4'ün yer hızı", bar: v >= 0 ? v / 8 : -1 }
        case "droneTilt":
            var t = sim ? (sc.droneSeen ? sc.droneTilt : -1)
                        : (mavlink.attitudeSeen ? Math.acos(Math.cos(mavlink.roll) * Math.cos(mavlink.pitch)) * 180 / Math.PI : -1)
            return { name: "Dronun eğimi", value: t >= 0 ? Math.round(t) + "°" : "—", unit: "",
                     below: "yataydan (roll ve pitch birlikte)", bar: t >= 0 ? t / 35 : -1 }
        case "height":
            var hgt = sim ? (sc.droneSeen ? sc.droneHeight : -1) : (mavlink.connected ? mavlink.altitude : -1)
            return { name: "Dronun Altitude'u", value: hgt >= 0 ? Theme.num(hgt, 1) : "—", unit: hgt >= 0 ? "m" : "",
                     below: fromRecord ? "yerden (kayıt)" : sim ? "yerden (Gazebo)" : "Takeoff yerinden (PX4)", bar: hgt >= 0 ? hgt / 20 : -1 }
        case "lastLoss":
            if (fromRecord) {   // the recording's losses up to that moment
                var rl = root.recordedLoss()
                return { name: "Son kayıp", value: rl.last < 0 ? "yok" : Math.round(root.replayTime - rl.last) + " sn",
                         unit: rl.last < 0 ? "" : "önce", below: "kayıtta bu ana dek " + rl.count + " kez" }
            }
            return { name: "Son kayıp", value: root.lastLossMs === 0 ? "yok" : Math.round((p.now - root.lastLossMs) / 1000) + " sn",
                     unit: root.lastLossMs === 0 ? "" : "önce", below: "bu açılışta " + root.lossCount + " kez" }
        case "lossCount":
            if (fromRecord) return { name: "Kayıp sayısı", value: String(root.recordedLoss().count), unit: "kez", below: "kayıtta bu ana dek" }
            return { name: "Kayıp sayısı", value: String(root.lossCount), unit: "kez", below: "arayüz açıldığından beri" }
        case "simSpeed":
            var s = fromRecord ? -1 : simStatus.speedAverage
            return { name: "RTF (sim hızı)", value: s >= 0 ? Theme.num(s, 2) : "—", unit: "",
                     below: fromRecord ? "kayıttan oynatmada yok (canlı simin hızı)" : "son 10 sn; 1 = gerçek zaman hızı",
                     bar: s >= 0 ? s : -1, filled: true, barColor: s >= 0.95 ? Theme.good : Theme.warn }
        }
        return { name: id, value: "—", unit: "", below: "" }
    }

    Flickable {
        id: flick
        objectName: "numbers_flick"
        anchors.fill: parent
        clip: true
        contentHeight: p.gridHeight
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: p.scrolls ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
        GridLayout {
            id: grid
            objectName: "numbers_grid"
            width: flick.width - (p.scrolls ? 10 : 0)
            // four or fewer stay two by two; more of them take as many columns as fit (QGC's bar: up to 4)
            columns: p.shown.length <= 4 ? 2 : Math.max(2, Math.min(4, Math.floor((flick.width + columnSpacing) / (p.gaugeMinWidth + columnSpacing))))
            readonly property int rows: p.gridRows(p.shown, columns)
            // not squeezed below its text (92, was 76): a scroll bar instead
            // whole pixels: the layout rounds each row up, fractions would add up to a scroll bar
            readonly property real rowHeight: p.rowHeightFor(rows)
            rowSpacing: 6
            columnSpacing: 6
            Repeater {
                model: p.shown
                Gauge {
                    readonly property var g: p.gauge(modelData)
                    readonly property var span: p.spanOf(modelData, grid.columns)
                    readonly property bool big: g.instrument !== undefined
                    objectName: "gauge_" + modelData
                    Layout.fillWidth: true
                    Layout.columnSpan: span.columns
                    Layout.rowSpan: span.rows
                    Layout.preferredHeight: span.rows * grid.rowHeight + (span.rows - 1) * grid.rowSpacing
                    instrument: big ? g.instrument : ""
                    live: g.live === true
                    hasValue: g.hasValue === true
                    roll: big ? g.roll : 0
                    pitch: big ? g.pitch : 0
                    recorded: g.recorded !== undefined ? g.recorded : null
                    valueColor: g.valueColor === undefined ? Theme.textPrimary : g.valueColor
                    tip: g.tip === undefined ? "" : g.tip
                    name: g.name
                    valueText: g.value
                    unit: g.unit
                    below: g.below
                    bar: g.bar === undefined ? -1 : g.bar
                    filled: g.filled === true
                    barColor: g.barColor === undefined ? Theme.good : g.barColor
                }
            }
        }
    }
    Text {
        visible: p.shown.length === 0
        anchors.centerIn: parent
        text: "Gösterge seçilmedi: ✎ Düzenle"
        color: Theme.textMuted
    }

    // ✎ Düzenle: tick to show, ▲ ▼ to order
    Popup {
        id: editor
        objectName: "numbers_editor"
        x: p.width - width - 8
        y: 34
        margins: 8   // kept inside the window: the panel is often at its bottom
        width: 300
        padding: 8
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 4 }
        // taller than the window (21 numbers; 24 items): it scrolls
        contentItem: Flickable {
            implicitWidth: list.implicitWidth
            implicitHeight: Math.min(list.implicitHeight, (p.root && p.root.height > 0 ? p.root.height : 700) - 40)
            contentHeight: list.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: list.implicitHeight > editor.availableHeight ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
            Column {
                id: list
                spacing: 2
                Text { text: "Göstergeler (işaretliler, bu sırayla)"; color: Theme.textMuted; font.pixelSize: 14; bottomPadding: 4 }
                Repeater {
                    // the chosen ones first, in their order, then the rest; QGC's (not chosen) under their own heading
                    model: p.selected.concat(p.catalog.filter(function (c) { return !p.isQgc(c) }).map(function (c) { return c.id })
                                                  .filter(function (id) { return p.selected.indexOf(id) < 0 }))
                            .filter(function (id) { return p.catalog.some(function (c) { return c.id === id && (!c.simOnly || p.root.sim) }) })
                    delegate: pickRow
                }
                Text { text: "QGC değerleri (PX4)"; color: Theme.textMuted; font.pixelSize: 14; topPadding: 8; bottomPadding: 2 }
                AfButton {
                    objectName: "numbers_add_qgc"
                    // QGC's flight screen: its bar's values, the attitude indicator and the battery
                    text: "QGC'deki değerleri ekle"
                    fontSize: 13
                    implicitHeight: 24
                    enabled: p.qgcMissing.length > 0
                    tip: "QGC'nin uçuş ekranındaki değerler: yer hızı, Altitude, eve uzaklık,\ntırmanma hızı, uçuş süresi, uçuş mesafesi, pitch, roll, yapay ufuk,\nBattery ve GPS; aynı PX4 mesajlarından, QGC ile aynı hesapla"
                    onClicked: p.addQgc()
                }
                Repeater { model: p.qgcUnpicked; delegate: pickRow }
            }
        }
    }
    Component {
        id: pickRow
        Row {
            spacing: 4
            readonly property bool on: p.selected.indexOf(modelData) >= 0
            Rectangle {
                objectName: "numbers_pick_" + modelData
                width: 210; height: 24; radius: 2
                color: pickArea.containsMouse ? "#3a3a3a" : "transparent"
                Text {
                    anchors { left: parent.left; leftMargin: 6; verticalCenter: parent.verticalCenter }
                    text: (parent.parent.on ? "☑  " : "☐  ") + p.catalog.filter(function (c) { return c.id === modelData })[0].name
                    color: parent.parent.on ? Theme.textPrimary : Theme.textSecondary
                    font.pixelSize: 14
                    width: parent.width - 8
                    elide: Text.ElideRight
                }
                MouseArea { id: pickArea; anchors.fill: parent; hoverEnabled: true; onClicked: p.toggle(modelData) }
            }
            AfButton { text: "▲"; implicitWidth: 28; implicitHeight: 22; fontSize: 13; visible: parent.on; onClicked: p.move(modelData, -1) }
            AfButton { text: "▼"; implicitWidth: 28; implicitHeight: 22; fontSize: 13; visible: parent.on; onClicked: p.move(modelData, 1) }
        }
    }
}
