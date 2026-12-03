// Sağlık (spec 11; sa's design 02_saglik_paneli.png): PX4's own vibration measures, the EKF's test ratios and flags,
// and the telemetry link, side by side. Every value says how old it is and how often it comes on this link; an old one
// turns grey and gives no colour. "nasıl hesaplandı ▸" tells which message, which field, how PX4 computes it and where
// the threshold comes from. Values come five times a second from the MAVLink thread (MavlinkSource.health).
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "."

Item {
    id: hc
    property var root
    readonly property var h: mavlink.health || ({})
    readonly property var vib: h.vibration || ({})
    readonly property var ekf: h.ekf || ({})
    readonly property var link: h.link || ({})
    readonly property var radio: h.radio || ({})

    function has(x) { return x !== undefined && x !== null }
    function levelColor(name) { return name === "good" ? Theme.good : name === "warn" ? Theme.warn : name === "bad" ? Theme.bad : Theme.grey }
    function ago(a) { return a === undefined ? "" : a < 1 ? "az önce" : Theme.num(a, 0) + " sn önce" }
    function every(n) { return n === undefined ? "" : "bu bağlantıda " + (n < 1 ? Theme.num(n, 1) : Theme.num(n, 0)) + " sn'de bir gelir" }
    function sci(x) {
        if (x === undefined || x === null || !isFinite(x)) return "—"
        if (x === 0) return "0"
        var e = Math.floor(Math.log(Math.abs(x)) / Math.LN10)
        return Theme.num(x / Math.pow(10, e), 1) + "e" + (e < 0 ? "−" + (-e) : e)
    }
    // the largest coning / gyro value of the last 2 min: their bars' scale (PX4 gives them no threshold)
    property var history: []
    readonly property real coningMax: { var m = 0; for (var i = 0; i < history.length; i++) m = Math.max(m, history[i].c); return m }
    readonly property real gyroMax: { var m = 0; for (var i = 0; i < history.length; i++) m = Math.max(m, history[i].g); return m }
    readonly property real vibAge: vib.age !== undefined ? vib.age : -1
    onVibChanged: {
        if (!vib.seen) return
        var now = Date.now(), arrived = now - vib.age * 1000
        var keep = history.filter(function (s) { return now - s.t < 120000 })
        if (keep.length === 0 || Math.abs(keep[keep.length - 1].t - arrived) > 500) keep.push({ t: arrived, c: vib.coning, g: vib.gyro })
        history = keep
    }

    component Card: Rectangle {
        property string title
        property string note
        property bool stale: false
        default property alias content: inner.data
        height: Math.max(inner.implicitHeight + 16, 250)
        color: "#2b2b2b"
        radius: 4
        border.color: "#363636"
        Column {
            id: inner
            x: 10; y: 8
            width: parent.width - 20
            spacing: 4
            opacity: parent.stale ? 0.45 : 1
            Row {
                spacing: 8
                Text { text: title; color: Theme.textPrimary; font.bold: true; font.pixelSize: 14 }
                Text { text: note; color: Theme.textMuted; font.pixelSize: 13; anchors.baseline: parent.children[0].baseline }
            }
        }
    }
    // a vertical bar on a 0..max scale with optional warning lines
    component Bar: Column {
        property string label
        property string unit
        property string valueText
        property real value: 0
        property real max: 1
        property var lines: []          // [{v, color, text}]
        property color fill: Theme.accent
        property bool absent: false
        spacing: 2
        width: 62
        Rectangle {
            width: 54; height: 104
            anchors.horizontalCenter: parent.horizontalCenter
            color: "#242424"; border.color: "#3a3a3a"
            Rectangle {
                visible: !parent.parent.absent
                anchors.bottom: parent.bottom
                width: parent.width; height: Math.max(1, parent.height * Math.min(1, parent.parent.max > 0 ? parent.parent.value / parent.parent.max : 0))
                color: parent.parent.fill
            }
            Repeater {
                model: parent.parent.absent ? [] : parent.parent.lines
                Rectangle {
                    y: parent.height * (1 - modelData.v / parent.parent.max) - 1
                    width: parent.width; height: 2
                    color: modelData.color
                    Text { y: -12; x: 2; text: modelData.text; color: modelData.color; font.pixelSize: 13 }
                }
            }
            Text {
                visible: parent.parent.absent
                anchors.centerIn: parent
                width: parent.width - 4
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: "kullanılmıyor"
                color: Theme.textMuted
                font.pixelSize: 13
            }
        }
        Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: parent.valueText; color: Theme.textPrimary; font.bold: true; font.pixelSize: 14 }
        Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; text: parent.label; color: Theme.textSecondary; font.pixelSize: 13 }
        Text { visible: parent.unit !== ""; width: parent.width; horizontalAlignment: Text.AlignHCenter; text: parent.unit; color: Theme.textMuted; font.pixelSize: 13 }
    }
    component Age: Text {
        width: parent ? parent.width : 100
        wrapMode: Text.WordWrap
        color: Theme.textMuted
        font.pixelSize: 13
    }
    component How: Column {
        property string text
        property bool open: false
        width: parent ? parent.width : 100
        Text {
            text: (parent.open ? "nasıl hesaplandı ▾" : "nasıl hesaplandı ▸")
            color: Theme.accent
            font.pixelSize: 13
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: parent.parent.open = !parent.parent.open }
        }
        Text { visible: parent.open; width: parent.width; wrapMode: Text.WordWrap; text: parent.text; color: Theme.textSecondary; font.pixelSize: 13 }
    }

    Flickable {
        anchors.fill: parent
        clip: true
        contentHeight: cards.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        // the three boxes side by side; on a narrow dock (1366 × 768) the third goes under the first two
        Flow {
            id: cards
            width: parent.width
            spacing: 8

            // ---- Titreşim ------------------------------------------------------------------------------------------
            Card {
                objectName: "health_vibration"
                width: 330
                title: "Titreşim"
                note: "PX4'ün ölçüleri (X/Y/Z değil)"
                stale: hc.vib.seen === true && hc.vib.stale === true
                Row {
                    visible: hc.vib.seen === true
                    spacing: 4
                    Bar { label: "Coning"; unit: "rad²"; valueText: hc.sci(hc.vib.coning); value: hc.vib.coning || 0; max: Math.max(hc.coningMax, 1e-12) }
                    Bar { label: "Gyro titreşimi"; unit: "rad/s"; valueText: Theme.num(hc.vib.gyro || 0, 3); value: hc.vib.gyro || 0; max: Math.max(hc.gyroMax, 1e-6) }
                    Bar {
                        label: "İvmeölçer titreşimi"; unit: "m/s²"; valueText: Theme.num(hc.vib.accel || 0, 2); value: hc.vib.accel || 0; max: 15
                        fill: hc.vib.stale ? Theme.grey : hc.levelColor(hc.vib.accelLevel)
                        lines: [{ v: 4.905, color: Theme.warn, text: "4,9" }, { v: 9.81, color: Theme.bad, text: "9,8" }]
                    }
                }
                Text {
                    visible: hc.vib.seen === true
                    width: parent.width
                    wrapMode: Text.WordWrap
                    readonly property var c: hc.vib.clipping || [0, 0, 0]
                    readonly property var inc: hc.vib.increase || [null, null, null]
                    function part(i) { return "IMU " + i + ": " + Math.round(c[i]) + (inc[i] === null || inc[i] === undefined ? "" : " (+" + Math.round(inc[i]) + ")") }
                    text: "Clipping (birikimli, son mesajdan beri): " + part(0) + " · " + part(1) + " · " + part(2)
                    color: hc.vib.stale ? Theme.textMuted : hc.vib.clippingLevel === "good" ? Theme.textSecondary : hc.levelColor(hc.vib.clippingLevel)
                    font.pixelSize: 13
                }
                Age {
                    text: hc.vib.seen ? "VIBRATION · " + hc.ago(hc.vib.age) + " · " + hc.every(hc.vib.nominal) + (hc.vib.stale ? " · bayat: renk verilmez" : "")
                                      : "veri yok: PX4'ten VIBRATION gelmedi (QGC'nin yönlendirmesi açık mı? PX4 bunu ~10 sn'de bir gönderir)"
                }
                How {
                    text: "PX4 v1.17 VIBRATION'ı ArduPilot'tan başka anlamla doldurur: vibration_x = coning ölçüsü [rad²], "
                          + "vibration_y = gyro yüksek frekans titreşimi [rad/s], vibration_z = ivmeölçer yüksek frekans titreşimi [m/s²] "
                          + "(seçili IMU; ardışık iki örnek farkının boyu, ~0,5 sn süzgeçle). Renk yalnız ivmede: PX4'ün log aracı Flight "
                          + "Review'un bantları (< 4,9 yeşil, 4,9–9,8 turuncu, > 9,8 kırmızı). Coning ve gyro için PX4'ün resmi sınırı yok: "
                          + "renksiz, çubuk ölçeği son 2 dk'nın en büyüğü. Clipping IMU başına birikimli; artış sarı, PX4'ün kendi \"Accel "
                          + "clipping, not safe to fly!\" uyarısı ya da EKF'in accel_error bayrağı kırmızı. Mission Planner'ın X/Y/Z ve 30/60 "
                          + "çizgileri ArduPilot'un ölçüsüdür, burada kullanılmaz."
                }
            }

            // ---- EKF durumu ----------------------------------------------------------------------------------------
            Card {
                objectName: "health_ekf"
                width: 500
                title: "EKF durumu"
                note: "innovation test ratio: 1 = ölçüm reddedilir"
                stale: hc.ekf.seen === true && hc.ekf.stale === true
                Row {
                    visible: hc.ekf.seen === true
                    spacing: 2
                    Repeater {
                        // counts, not the arrays: the health summary is new five times a second and an array model
                        // would build every bar and flag row again each time (spec 14a)
                        model: hc.ekf.seen ? Math.min(5, hc.ekf.ratios.length) : 0
                        Bar {
                            readonly property var ratio: hc.ekf.ratios[index] || ({})
                            readonly property var labels: ({ vel_ratio: "Hız", pos_horiz_ratio: "Yatay konum", pos_vert_ratio: "Yükseklik",
                                                             mag_ratio: "Pusula", hagl_ratio: "Yerden yükseklik" })
                            width: 56
                            label: labels[ratio.field] || ratio.field
                            unit: ""
                            absent: !hc.has(ratio.value)
                            valueText: absent ? "—" : Theme.num(ratio.value, 2)
                            value: absent ? 0 : ratio.value
                            max: 2
                            fill: hc.ekf.stale ? Theme.grey : hc.levelColor(ratio.level)
                            lines: [{ v: 0.5, color: Theme.warn, text: "0,5" }, { v: 1.0, color: Theme.bad, text: "1,0" }]
                        }
                    }
                    Column {
                        spacing: 0
                        leftPadding: 6
                        Repeater {
                            model: hc.ekf.seen ? hc.ekf.flags.length : 0
                            Row {
                                readonly property var flag: hc.ekf.flags[index] || ({})
                                spacing: 5
                                readonly property bool needed: ["attitude", "velocity_horiz", "velocity_vert", "pos_horiz_rel", "pos_horiz_abs", "pos_vert_abs"].indexOf(flag.name) >= 0
                                readonly property bool bad: (flag.name === "gps_glitch" || flag.name === "accel_error") ? flag.on
                                                            : (hc.ekf.inAir && ((needed && !flag.on) || (flag.name === "const_pos_mode" && flag.on)))
                                Rectangle { width: 7; height: 7; radius: 4; y: 4; color: hc.ekf.stale ? Theme.grey : parent.bad ? Theme.bad : flag.on ? Theme.good : "#555" }
                                Text { width: 112; text: flag.name; color: Theme.textSecondary; font.pixelSize: 13; elide: Text.ElideRight }
                                Text { text: flag.on ? "On" : "Off"; color: parent.bad ? Theme.bad : Theme.textSecondary; font.pixelSize: 13 }
                            }
                        }
                    }
                }
                Text {
                    visible: hc.ekf.seen === true
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: (hc.ekf.problems && hc.ekf.problems.length > 0 ? "Sorun: " + hc.ekf.problems.join(", ") + " · " : "")
                          + (hc.ekf.inAir ? "havada" : "yerde")
                          + " · konum belirsizliği: yatay ±" + (hc.has(hc.ekf.posHorizAccuracy) ? Theme.num(hc.ekf.posHorizAccuracy, 1) : "—")
                          + " m · dikey ±" + (hc.has(hc.ekf.posVertAccuracy) ? Theme.num(hc.ekf.posVertAccuracy, 1) : "—") + " m"
                    color: hc.ekf.problems && hc.ekf.problems.length > 0 && !hc.ekf.stale ? Theme.bad : Theme.textSecondary
                    font.pixelSize: 13
                }
                Age {
                    text: hc.ekf.seen ? "ESTIMATOR_STATUS · " + hc.ago(hc.ekf.age) + " · " + hc.every(hc.ekf.nominal) + " · hava hızı (tas) multicopter'da yok: gizli"
                                        + (hc.ekf.stale ? " · bayat: renk verilmez" : "")
                                      : "veri yok: PX4'ten ESTIMATOR_STATUS gelmedi (PX4 bunu ~2 sn'de bir gönderir)"
                }
                How {
                    text: "ESTIMATOR_STATUS, PX4'ün birincil EKF'inden. Her oran: ölçümün tahminden farkı (innovation), kapının (gate) "
                          + "ve beklenen dağılımın oranı: √|süzgeç(işaret · fark² / (kapı² · varyans))|, süzgeç 0,5 sn. 1,0 = kapıda: üstü "
                          + "ölçüm reddedilir. PX4 belgesi: normalde < 0,5. NaN = o ölçüm kullanılmıyor (\"kullanılmıyor\" yazar, 0 "
                          + "gösterilmez). Yükseklik oranı etkin kaynakların ortalamasıdır; PX4 bıraktığı kaynağı MAVLink'le bildirmez. "
                          + "Ölçek Mission Planner'la aynı (karekökün yolları), ama çizgiler PX4'ün: sarı 0,5, kırmızı 1,0. Bayraklar "
                          + "ESTIMATOR_STATUS_FLAGS (Mission Planner'daki adlar): havadayken konum ve hız bayrakları kapalıysa ya da "
                          + "const_pos_mode açıksa kırmızı; gps_glitch, accel_error her zaman kırmızı. Havada mı: EXTENDED_SYS_STATE."
                }
            }

            // ---- Telemetri bağlantısı ------------------------------------------------------------------------------
            Card {
                objectName: "health_link"
                width: Math.max(400, Math.min(520, cards.width - 330 - 500 - 16))
                title: "Telemetri bağlantısı"
                note: hc.root.sim && !hc.radio.seen ? "simde telsiz yok" : ""
                Row {
                    spacing: 8
                    Item {
                        width: 34; height: 30
                        Repeater {
                            model: 3
                            Rectangle {
                                x: index * 11
                                anchors.bottom: parent.bottom
                                width: 8; height: 12 + index * 9
                                color: (hc.link.quality === undefined || hc.link.quality < 0) ? "transparent" : index < hc.link.bars ? (hc.root.linkUnsure ? Theme.textMuted : Theme.good) : "#4a4a4a"
                                border.color: (hc.link.quality === undefined || hc.link.quality < 0) ? Theme.grey : "transparent"
                            }
                        }
                    }
                    Text {
                        objectName: "health_link_percent"
                        text: hc.link.quality === undefined || hc.link.quality < 0 ? "—" : "%" + hc.link.quality
                        color: hc.link.quality === 0 ? Theme.bad : hc.root.linkUnsure ? Theme.textMuted : Theme.textPrimary
                        font.pixelSize: 24; font.bold: true
                    }
                }
                GridLayout {
                    width: parent.width
                    columns: 2
                    columnSpacing: 12
                    rowSpacing: 1
                    // the labels stay; one binding makes the eight values and only the value texts follow it (spec 14a)
                    readonly property var labels: [
                        "Yakın geçmiş (Mission Planner yöntemi)",
                        "Kayıp / gelen (azalan sayaçlar)",
                        "Bağlantı açıldığından beri kayıp (QGC yöntemi)",
                        "Son paket",
                        "Boşluk · geç gelen paket",
                        "Telsiz sinyali yerel / uzak",
                        "Pay (fade margin) yerel / uzak",
                        "Tampon boş · hata · düzeltilen"
                    ]
                    readonly property var values: [
                        hc.link.quality === undefined || hc.link.quality < 0 ? "—" : "%" + hc.link.quality,
                        hc.link.received !== undefined ? Math.round(hc.link.lost) + " / " + Math.round(hc.link.received) : "—",
                        "%" + Theme.num(hc.link.qgcPercent || 0, 1),
                        hc.link.lastAgo >= 0 ? Theme.num(hc.link.lastAgo, 1) + " sn önce" : "—",
                        (hc.link.gaps || 0) + " · " + (hc.link.late || 0),
                        hc.radio.seen ? (hc.has(hc.radio.localDbm) ? hc.radio.localDbm : "—") + " / " + (hc.has(hc.radio.remoteDbm) ? hc.radio.remoteDbm : "—") + " dBm" : hc.root.sim ? "telsiz yok (sim)" : "RADIO_STATUS yok",
                        hc.radio.seen ? (hc.has(hc.radio.localMargin) ? Theme.num(hc.radio.localMargin, 0) : "—") + " / " + (hc.has(hc.radio.remoteMargin) ? Theme.num(hc.radio.remoteMargin, 0) : "—") + " dB" : "—",
                        hc.radio.seen ? "%" + hc.radio.txbuf + " · " + hc.radio.rxErrors + " · " + hc.radio.fixed : "—"
                    ]
                    Repeater {
                        model: parent.labels.length * 2
                        Text {
                            Layout.fillWidth: index % 2 === 0
                            text: index % 2 === 0 ? parent.labels[index / 2] : parent.values[(index - 1) / 2]
                            color: index % 2 === 0 ? Theme.textSecondary : Theme.textPrimary
                            font.pixelSize: 13
                            elide: Text.ElideRight
                        }
                    }
                }
                Age { text: "Ölçülen yol: dron → telsiz → QGC → arayüz (QGC iletirken sıra numarasını korur)" }
                How {
                    text: "Mission Planner'ın yöntemi (master): her gönderen (sistem, bileşen) için 8 bitlik sıra numarası izlenir; "
                          + "atlanan numaralar kayıp, 64 pakete kadar geç gelen bir paket deliği kapatır, aynı numara kayıp değildir. "
                          + "5 sn'de bir iki sayaç da ×0,8 (eski kayıplar unutulur). Yüzde = gelen / (gelen + kayıp), 10 sn paket gelmezse "
                          + "%0 ve kırmızı çarpı. Her tam çerçeve sayılır, arayüzün tanımadığı mesajlar da. Sınır: sıra numarası 8 bit; "
                          + "256 paketten uzun bir kesinti 256'ya bölümünden kalan kadar sayılır (uzun kesintiyi 10 sn kuralı gösterir). "
                          + "Çubuklar: %20, %50, %80'in üstü. QGC'nin yüzdesi bağlantı açıldığından beri birikir, unutmaz. Gerçekte "
                          + "SiK telsizinin RADIO_STATUS'u: dBm = ham / 1,9 − 127 (QGC gibi), pay = (sinyal − gürültü) / 2."
                }
            }
        }
    }
}
