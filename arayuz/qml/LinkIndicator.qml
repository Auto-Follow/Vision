// The telemetry link quality in the top strip, right of Durum, in both modes (spec 11; Mission Planner's HUD: three
// bars above 20, 50, 80 % and the whole percentage; 0 % with a red cross after 10 s without a packet; grey and "—"
// before any MAVLink came; the last value in grey from 3 s without a heartbeat until that 0 %, and of two
// PX4 with one number: root.linkUnsure). Hovering shows the details, a click opens the Sağlık tab of the Uçuş view.
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Rectangle {
    id: li
    objectName: "link_quality"
    property var root
    readonly property var l: mavlink.health.link || ({})
    readonly property int q: l.quality !== undefined ? l.quality : -1
    readonly property int bars: l.bars !== undefined ? l.bars : 0
    readonly property bool none: q < 0
    readonly property bool unsure: root.linkUnsure
    width: row.implicitWidth + 22
    height: 30
    radius: 2
    color: area.containsMouse ? "#3b3b3b" : Theme.raised
    border.color: !none && !unsure && (q === 0 || bars <= 1) ? Theme.bad : Theme.line

    function num(x) { return Math.round(x).toLocaleString(Qt.locale("tr_TR"), "f", 0) }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 7
        Item {
            width: 16
            height: 17
            anchors.verticalCenter: parent.verticalCenter
            Repeater {
                model: 3
                Rectangle {
                    x: index * 6
                    width: 4
                    height: 7 + index * 5
                    anchors.bottom: parent.bottom
                    color: li.none ? "transparent" : index < li.bars ? (li.unsure ? Theme.textMuted : Theme.good) : "#4a4a4a"
                    border.color: li.none ? Theme.grey : "transparent"
                }
            }
        }
        Item {
            anchors.verticalCenter: parent.verticalCenter
            width: label.implicitWidth
            height: label.implicitHeight
            Text {
                id: label
                objectName: "link_quality_text"
                text: li.none ? "—" : "%" + li.q
                color: li.none || li.unsure ? Theme.textMuted : Theme.textPrimary
                font.pixelSize: 14
                font.bold: true
            }
            // Mission Planner's red cross over 0 %
            Canvas {
                visible: !li.none && li.q === 0
                onVisibleChanged: requestPaint()
                anchors.fill: parent
                anchors.margins: -2
                onPaint: {
                    var c = getContext("2d")
                    c.reset()
                    c.strokeStyle = "#f32836"
                    c.lineWidth = 2
                    c.beginPath(); c.moveTo(0, 0); c.lineTo(width, height); c.moveTo(width, 0); c.lineTo(0, height); c.stroke()
                }
            }
        }
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        onClicked: li.root.openHealth()
    }
    ToolTip.visible: area.containsMouse
    ToolTip.delay: 300
    ToolTip.text: li.none ? (li.l.seen ? "Bağlantı kalitesi: PX4'ün kalp atışı henüz gelmedi" : "Bağlantı kalitesi: QGC'den hiç MAVLink gelmedi (yönlendirme açık mı?)")
                          : (li.root.linkOld ? "Kalp atışı yok: son değer, 10 sn'de %0 olur\n" : li.unsure ? "Aynı numarada iki araç: yüzde anlamsız\n" : "")
                            + "Bağlantı kalitesi %" + li.q + " (Mission Planner yöntemi; " + li.bars + " çubuk)\n"
                            + "kayıp / gelen (azalan sayaçlar): " + li.num(li.l.lost) + " / " + li.num(li.l.received) + "\n"
                            + "bağlantı açıldığından beri kayıp: %" + Theme.num(li.l.qgcPercent || 0, 1) + " (QGC yöntemi)\n"
                            + "son paket " + Theme.num(Math.max(0, li.l.lastAgo), 1) + " sn önce · boşluk " + li.l.gaps
                            + " · geç gelen " + li.l.late + "\n"
                            + "tıkla: Sağlık"
}
