// "Dronun kamerası": the newest camera frame (KameraOgesi, one texture), with two switches that start off:
// "Yardımcı çizgiler" (picture centre, thirds) and "Modelin gördüğü" (the boxes the Vision chain found). No box is
// drawn around the person by default (Ahmet's earlier request). The badge says whether the person is in the frame:
// in the sim from Gazebo's poses (rough: hip point only), in real flight from the detection.
import QtQuick 2.15
import QtQuick.Controls 2.15
import AutoFollow 1.0
import "."

Panel {
    id: p
    property var root
    property bool showGuides: false
    property bool showBoxes: false

    heading: "Dronun kamerası"
    subtitle: root.sim ? (camera.live ? (camera.path === "gz" ? "Gazebo" : camera.path) + " · 35° aşağı · " + camera.frameWidth + " × " + camera.frameHeight + " · "
                                         + Theme.num(camera.frameRate, 0) + " kare/sn"
                                       : "örnek kare: kamera akmıyor (" + (appInfo.gz ? "sim kapalı ya da dron yok" : "Gazebo dinlenmiyor") + ")")
                       : "Pi kamerası · görüntü aktarımı m24'te (karar bekliyor) · örnek kare"
    bodyMargin: 8

    buttons: [
        AfButton { text: "Yardımcı çizgiler"; chosen: p.showGuides; fontSize: 12; implicitHeight: 24; onClicked: p.showGuides = !p.showGuides },
        AfButton { text: "Modelin gördüğü"; chosen: p.showBoxes; fontSize: 12; implicitHeight: 24
                tip: "Vision zincirinin bulduğu kutular (durum paketlerinden)"; onClicked: p.showBoxes = !p.showBoxes }
    ]

    CameraItem {
        id: video
        anchors.fill: parent
    }

    // the picture's place inside the item (black bars around it)
    readonly property rect area: video.imageArea
    // boxes are in full-size pixels of the camera; real flight: Pi Camera Module 3 at the same 2304 x 1296
    readonly property real srcW: camera.live && camera.frameWidth > 0 ? camera.frameWidth : 2304
    readonly property real srcH: camera.live && camera.frameHeight > 0 ? camera.frameHeight : 1296

    Item {
        id: guides
        visible: p.showGuides
        x: p.area.x; y: p.area.y; width: p.area.width; height: p.area.height
        Repeater {
            model: [1 / 3, 2 / 3]
            Rectangle { x: guides.width * modelData; width: 1; height: guides.height; color: "#60ffffff" }
        }
        Repeater {
            model: [1 / 3, 2 / 3]
            Rectangle { y: guides.height * modelData; height: 1; width: guides.width; color: "#60ffffff" }
        }
        Rectangle { anchors.centerIn: parent; width: 24; height: 2; color: "#c0ffffff" }
        Rectangle { anchors.centerIn: parent; width: 2; height: 24; color: "#c0ffffff" }
        Text {
            x: guides.width / 2 + 8; y: guides.height / 2 + 6
            text: "görüntünün ortası"; color: "#d0ffffff"; font.pixelSize: 11
            style: Text.Outline; styleColor: "#80000000"
        }
    }

    Item {
        id: boxes
        visible: p.showBoxes
        x: p.area.x; y: p.area.y; width: p.area.width; height: p.area.height
        Repeater {
            model: vision.live ? vision.boxes : []
            Rectangle {
                readonly property var k: modelData
                x: k[0] / p.srcW * boxes.width
                y: k[1] / p.srcH * boxes.height
                width: (k[2] - k[0]) / p.srcW * boxes.width
                height: (k[3] - k[1]) / p.srcH * boxes.height
                color: "transparent"
                border.width: 2
                border.color: index === vision.selected ? Theme.good : "#ffd34d"
                Text {
                    y: -18
                    text: (index === vision.selected ? "seçilen · " : "") + "%" + Math.round(k[4] * 100)
                    color: "white"; font.pixelSize: 11; font.bold: true
                    style: Text.Outline; styleColor: "black"
                }
            }
        }
        Text {
            visible: !vision.live
            anchors { left: parent.left; top: parent.top; margins: 10 }
            text: "Modelin gördüğü: Vision zincirinden durum gelmiyor (kapı " + vision.port + ")"
            color: "white"; font.pixelSize: 12
            style: Text.Outline; styleColor: "black"
        }
    }

    // never let a fixed picture pass for a live one
    Rectangle {
        visible: !camera.live
        x: p.area.x + 10
        y: p.area.y + p.area.height - height - 10
        width: sampleText.implicitWidth + 16
        height: 24
        radius: 2
        color: "#d0141414"
        border.color: Theme.warn
        Text { id: sampleText; anchors.centerIn: parent; text: "ÖRNEK KARE · canlı değil"; color: "#ffcf8a"; font.pixelSize: 12; font.bold: true }
    }

    // badge: in the frame or not
    Rectangle {
        id: badge
        readonly property bool hasInfo: p.root.sim ? (scene.droneSeen && scene.personSeen) : vision.live
        readonly property bool good: p.root.targetVisible
        visible: hasInfo
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: Math.max(10, p.area.y + 10) }
        width: badgeText.implicitWidth + 28
        height: 30
        radius: 3
        color: "#d0141414"
        border.width: 2
        border.color: good ? Theme.good : Theme.bad
        Text {
            id: badgeText
            anchors.centerIn: parent
            text: p.root.sim ? (badge.good ? "✓  KADRAJDA" : "✕  KADRAJ DIŞINDA")
                            : (badge.good ? "✓  ALGILANDI · %" + Math.round(vision.bestConfidence * 100) : "✕  ALGILANAMADI")
            color: "white"
            font.pixelSize: 14
            font.bold: true
        }
    }

    // bottom right: how old the picture is and how fast the window draws
    Rectangle {
        anchors { right: parent.right; bottom: parent.bottom; margins: 10 }
        width: latency.implicitWidth + 16
        height: 22
        radius: 2
        color: "#c0141414"
        Text {
            id: latency
            anchors.centerIn: parent
            text: (camera.live && camera.simDelayMs >= 0 ? "gecikme " + Math.round(camera.simDelayMs) + " ms · " : "")
                  + (metrics.frameRate < 1 ? "arayüz boşta (çizecek değişiklik yok)" : "arayüz " + Math.round(metrics.frameRate) + " kare/sn")
            color: Theme.textSecondary
            font.pixelSize: 12
        }
    }

    // "Hız ölçümü" (Ctrl+D): the interface's own numbers of the last half second, like a game engine's stats overlay
    Rectangle {
        visible: p.root.isShown("metrics")
        anchors { left: parent.left; top: parent.top; margins: 10 }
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
                    ["Ekran yenileme", Math.round(metrics.frameRate) + " kare/sn"],
                    ["Kare aralığı ortanca / en kötü", Theme.num(metrics.frameGapMedian, 1) + " / " + Theme.num(metrics.frameGapWorst, 1) + " ms"],
                    ["Bir karenin işi (ortanca)", Theme.num(metrics.frameWorkMedian, 2) + " ms"],
                    ["Pencere gecikmesi (en kötü)", Theme.num(metrics.windowLatencyWorst, 1) + " ms"],
                    ["Kamera karesi ekrana (ortanca)", camera.live ? Theme.num(metrics.cameraWaitMedian, 1) + " ms" : "—"],
                    ["Kamera kare hızı · atlanan", Theme.num(camera.frameRate, 1) + " kare/sn · " + camera.skipped],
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
