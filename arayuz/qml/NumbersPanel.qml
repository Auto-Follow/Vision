// "Sayılar": four numbers. In the sim they come from Gazebo's poses (the truth); in real flight they are estimates
// from the detection (the Vision chain's direction + PX4's height) and say so ("tahmin").
import QtQuick 2.15
import QtQuick.Layouts 1.15
import "."

Panel {
    id: p
    property var root
    heading: "Sayılar"
    subtitle: root.sim ? "4 gösterge · simin gerçek değerleri" : "4 gösterge · algılamadan tahmin"
    buttons: [ AfButton { text: "✎ Düzenle"; fontSize: 12; implicitHeight: 24; enabled: false
                        tip: "12 göstergeden seçmek (panel.md) bu iskelette yok" } ]

    // real flight: ground distance and left-right angle from the chain's direction (body FRD) and PX4's height
    readonly property bool hasDirection: vision.live && vision.direction.length === 3 && vision.targetSeen
    readonly property real estAngle: hasDirection ? Math.atan2(vision.direction[1], vision.direction[0]) * 180 / Math.PI : 0
    readonly property real estDistance: {
        if (!hasDirection || !mavlink.connected) return -1
        var down = Math.atan2(vision.direction[2], Math.sqrt(vision.direction[0] * vision.direction[0] + vision.direction[1] * vision.direction[1]))
        return down > 0.02 ? (mavlink.altitude - 0.86) / Math.tan(down) : -1   // 0.86 m = AF_TGT_HGT
    }
    readonly property real distance: root.sim ? (scene.personSeen ? scene.groundDistance : -1) : estDistance
    readonly property real angle: root.sim ? scene.bearing : estAngle
    readonly property bool hasAngle: root.sim ? scene.personSeen && scene.droneSeen : hasDirection

    property double now: Date.now()
    Timer { interval: 1000; running: true; repeat: true; onTriggered: p.now = Date.now() }

    GridLayout {
        anchors.fill: parent
        columns: 2
        rowSpacing: 6
        columnSpacing: 6

        Gauge {
            Layout.fillWidth: true; Layout.fillHeight: true
            name: p.root.sim ? "Yerdeki uzaklık" : "Yerdeki uzaklık (tahmin)"
            valueText: p.distance >= 0 ? Theme.num(p.distance, 1) : "—"
            unit: p.distance >= 0 ? "m" : ""
            below: p.distance >= 0 ? "istenen " + Theme.num(Theme.wantedDistance, 0) + " · fark " + (p.distance - Theme.wantedDistance >= 0 ? "+" : "")
                                  + Theme.num(p.distance - Theme.wantedDistance, 1)
                                : (p.root.sim ? "Gazebo'da dron ya da insan yok" : "algılama ya da PX4 yüksekliği yok")
            bar: p.distance >= 0 ? p.distance / 25 : -1
        }
        Gauge {
            Layout.fillWidth: true; Layout.fillHeight: true
            name: p.root.sim ? "Sağ-sol açısı" : "Sağ-sol açısı (tahmin)"
            valueText: p.hasAngle ? Math.abs(Math.round(p.angle)) + "°" : "—"
            unit: !p.hasAngle ? "" : Math.round(p.angle) === 0 ? "ortada" : p.angle > 0 ? "sağda" : "solda"
            below: "dronun baktığı yöne göre"
            bar: p.hasAngle ? 0.5 + p.angle / Theme.hfov : -1
        }
        Gauge {
            Layout.fillWidth: true; Layout.fillHeight: true
            name: p.root.sim ? "Kadrajda mı" : "Algılama güveni"
            valueText: p.root.sim ? (scene.personSeen && scene.droneSeen ? (p.root.targetVisible ? "evet" : "hayır") : "—")
                             : (vision.live ? "%" + Math.round(vision.bestConfidence * 100) : "—")
            below: p.root.sim ? "kaba: kalça noktasına göre" : "modelin bu karedeki puanı"
            bar: p.root.sim ? (p.root.targetVisible ? 1 : 0) : (vision.live ? vision.bestConfidence : -1)
            filled: true
            barColor: p.root.targetVisible ? Theme.good : Theme.bad
        }
        Gauge {
            Layout.fillWidth: true; Layout.fillHeight: true
            name: "Son kayıp"
            valueText: p.root.lastLossMs === 0 ? "yok" : Math.round((p.now - p.root.lastLossMs) / 1000) + " sn"
            unit: p.root.lastLossMs === 0 ? "" : "önce"
            below: "bu açılışta " + p.root.lossCount + " kez"
        }
    }
}
