// "Sayılar": four numbers by default; "✎ Düzenle" picks and orders them from panel.md's twelve (and the sim speed).
// The choice is part of the layout of each mode (saved with it, "Varsayılan düzene dön" brings the four back).
// In the sim the numbers are the truth (Gazebo's poses, sim_kutu_paylas's box); in real flight they are estimates
// (the Vision chain's direction + PX4's attitude and height, flat ground) and say so ("tahmin").
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "."

Panel {
    id: p
    property var root
    readonly property var defaultChoice: ["ground", "bearing", "visible", "lastLoss"]
    property var selected: defaultChoice
    // every number this panel knows, in panel.md's order; simOnly ones are not offered in real flight
    readonly property var catalog: [
        { id: "ground", name: "Yerdeki uzaklık" }, { id: "camera", name: "Kameraya uzaklık" },
        { id: "bearing", name: "Sağ-sol açısı" }, { id: "down", name: "Aşağı bakış açısı" },
        { id: "visible", name: p.sim ? "Görünen kısım" : "Confidence" }, { id: "margin", name: "Kenar boşluğu" },
        { id: "personSpeed", name: "İnsanın hızı" }, { id: "droneSpeed", name: "Dronun hızı" },
        { id: "droneTilt", name: "Dronun eğimi" }, { id: "height", name: "Dronun yüksekliği" },
        { id: "lastLoss", name: "Son kayıp" }, { id: "lossCount", name: "Kayıp sayısı" },
        { id: "simSpeed", name: "RTF (sim hızı)", simOnly: true }
    ]
    readonly property var shown: selected.filter(function (id) { return id !== "simSpeed" || root.sim })

    heading: "Sayılar"
    subtitle: shown.length + " gösterge · " + (fromRecord ? "kayıttan · o uçuşun kaydı (ground truth)"
                                                : root.sim ? "ground truth (simin bildiği)" : "algılamadan tahmin")
    buttons: [ AfButton { objectName: "numbers_edit"; text: "✎ Düzenle"; fontSize: 12; implicitHeight: 24; chosen: editor.opened
                          tip: "Göstergeleri seç ve sırala (düzenle birlikte hatırlanır)"; onClicked: editor.opened ? editor.close() : editor.open() } ]

    function load() {
        var v = layoutStore.read(root.key("numbers"), "")
        selected = v === "" || v === undefined ? defaultChoice : String(v).split(",")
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

    property double now: Date.now()
    Timer { interval: 1000; running: p.visible; repeat: true; onTriggered: p.now = Date.now() }

    // the inputs of the numbers (sim: truth; real: estimate); a playback: the recording's truth (spec 14b)
    readonly property var est: root.estimate
    readonly property bool fromRecord: root.sceneFromRecord
    readonly property var sc: root.sceneNow
    readonly property bool sim: root.sim || fromRecord
    readonly property real ground: sim ? (sc.personSeen && sc.droneSeen ? sc.groundDistance : -1) : (est.valid ? est.ground : -1)
    readonly property real drop: (sim ? sc.droneHeight : mavlink.altitude) - 0.86
    readonly property var simBox: sim && sc.boxLive && sc.box.length >= 4 ? sc.box : null
    readonly property var realBox: !sim && vision.live && vision.selected >= 0 && vision.selected < vision.boxes.length ? vision.boxes[vision.selected] : null
    function tahmin(name) { return sim ? name : name + " (tahmin)" }
    function signed(v, digits) { return (v > 0 ? "+" : "") + Theme.num(v, digits) }

    // one object per number: name, value, unit, the grey line under it, the bar
    function gauge(id) {
        switch (id) {
        case "ground":
            return { name: tahmin("Yerdeki uzaklık"), value: ground >= 0 ? Theme.num(ground, 1) : "—", unit: ground >= 0 ? "m" : "",
                     below: ground >= 0 ? "istenen " + Theme.num(Theme.wantedDistance, 0) + " · fark " + signed(ground - Theme.wantedDistance, 1)
                                        : (sim ? "Gazebo'da dron ya da insan yok" : "algılama ya da PX4 yüksekliği yok"),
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
                              : fromRecord ? "kayıtta yok" : (sc.live ? "sim_kutu_paylas çalışmıyor" : "Gazebo dinlenmiyor"),
                     bar: b ? b.visible : -1, filled: true, barColor: b && b.visible >= 0.5 ? Theme.good : Theme.bad }
        case "margin":
            var box = sim ? simBox : realBox
            var m = box ? geometry.edgeMargin(box, root.frameW, root.frameH) : null
            return { name: "Kenar boşluğu", value: m !== null ? Math.round(m) : "—", unit: m !== null ? "px" : "",
                     below: m === null ? (sim ? "sim_kutu_paylas çalışmıyor" : "seçilen kutu yok")
                                       : m < 0 ? "kutu görüntünün dışına taşıyor" : "kutunun en yakın kenara uzaklığı (tam boy)",
                     bar: m !== null ? Math.max(0, m) / 400 : -1 }
        case "personSpeed":
            return { name: "İnsanın hızı", value: sim && sc.personSeen ? Theme.num(sc.personSpeed, 1) : "—",
                     unit: sim && sc.personSeen ? "m/sn" : "", below: sim ? "yerde, sim saatiyle" : "bilinmiyor (gerçek uçuşta ölçülmüyor)",
                     bar: sim && sc.personSeen ? sc.personSpeed / 4 : -1 }
        case "droneSpeed":
            var v = sim ? (sc.droneSeen ? sc.droneSpeed : -1) : (mavlink.connected ? mavlink.groundSpeed : -1)
            return { name: "Dronun hızı", value: v >= 0 ? Theme.num(v, 1) : "—", unit: v >= 0 ? "m/sn" : "",
                     below: fromRecord ? "yerde, kaydın konumlarından" : sim ? "yerde, Gazebo'nun konumlarından" : "PX4'ün yer hızı", bar: v >= 0 ? v / 8 : -1 }
        case "droneTilt":
            var t = sim ? (sc.droneSeen ? sc.droneTilt : -1)
                        : (mavlink.attitudeSeen ? Math.acos(Math.cos(mavlink.roll) * Math.cos(mavlink.pitch)) * 180 / Math.PI : -1)
            return { name: "Dronun eğimi", value: t >= 0 ? Math.round(t) + "°" : "—", unit: "",
                     below: "yataydan (yatış ve yunuslama birlikte)", bar: t >= 0 ? t / 35 : -1 }
        case "height":
            var hgt = sim ? (sc.droneSeen ? sc.droneHeight : -1) : (mavlink.connected ? mavlink.altitude : -1)
            return { name: "Dronun yüksekliği", value: hgt >= 0 ? Theme.num(hgt, 1) : "—", unit: hgt >= 0 ? "m" : "",
                     below: fromRecord ? "yerden (kayıt)" : sim ? "yerden (Gazebo)" : "kalkış yerinden (PX4)", bar: hgt >= 0 ? hgt / 20 : -1 }
        case "lastLoss":
            if (fromRecord) {   // r5 L: the recording's losses up to that moment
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
        anchors.fill: parent
        clip: true
        contentHeight: grid.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: flick.contentHeight > flick.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
        GridLayout {
            id: grid
            width: flick.width - (flick.contentHeight > flick.height ? 10 : 0)
            columns: 2
            rowSpacing: 6
            columnSpacing: 6
            Repeater {
                model: p.shown
                Gauge {
                    readonly property var g: p.gauge(modelData)
                    objectName: "gauge_" + modelData
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.max(76, (flick.height - 6 * (Math.ceil(p.shown.length / 2) - 1)) / Math.max(1, Math.ceil(p.shown.length / 2)))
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
        contentItem: Column {
            spacing: 2
            Text { text: "Göstergeler (işaretliler, bu sırayla)"; color: Theme.textMuted; font.pixelSize: 12; bottomPadding: 4 }
            Repeater {
                // the chosen ones first, in their order, then the rest
                model: p.selected.concat(p.catalog.map(function (c) { return c.id }).filter(function (id) { return p.selected.indexOf(id) < 0 }))
                        .filter(function (id) { return p.catalog.some(function (c) { return c.id === id && (!c.simOnly || p.root.sim) }) })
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
                            font.pixelSize: 13
                        }
                        MouseArea { id: pickArea; anchors.fill: parent; hoverEnabled: true; onClicked: p.toggle(modelData) }
                    }
                    AfButton { text: "▲"; implicitWidth: 28; implicitHeight: 22; fontSize: 10; visible: parent.on; onClicked: p.move(modelData, -1) }
                    AfButton { text: "▼"; implicitWidth: 28; implicitHeight: 22; fontSize: 10; visible: parent.on; onClicked: p.move(modelData, 1) }
                }
            }
        }
    }
}
