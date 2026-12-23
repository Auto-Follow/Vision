// "Rota" (sim only): which route the person walks. The sections come from the route file (tez/sim's rotalar, read
// only); the one the person is in comes from the plugin (/model/insan/bolum). A click on a section starts there, as
// "sim_rota <route> <section>" does. The person's height is shown (it is set when the sim opens).
// Hız (05.12, Ahmet: walking and running): the speed of every "git" line of the routes, chosen live, as sim_rota --hiz
// does (/model/insan/hiz): Rotadaki gibi (the lines' own), Yürüyüş 1,4 m/s, Koşu 3,5 m/s or Özel (0,3–6 m/s). It holds
// for the route being walked and every route started after it, until the sim is opened again. What is shown is what the
// plugin says is in force (the box Rota's ayarlar.secilen_hiz_m_s), not only what was asked: a speed the plugin did not
// take is not shown as taken.
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "."

Item {
    id: r
    property var root
    property string chosen: scene.routes.indexOf("takip_testi") >= 0 ? "takip_testi" : (scene.routes.length > 0 ? scene.routes[0] : "")
    readonly property var sections: chosen !== "" ? scene.sections(chosen) : []
    readonly property bool isThisRoute: scene.route === chosen
    // the speed in force as the plugin tells it: [m/s], 0 = the route's own, -1 = not told (no sim, or a plugin built
    // before the speed could be chosen: oldPlugin). Read five times a second with the SİM row (messageOf is no binding).
    readonly property var rotaMessage: r.root.simChips.length >= 0 ? simBlocks.messageOf("rota") : ({})
    readonly property bool oldPlugin: rotaMessage.slot === "rota" && !(rotaMessage.ayarlar && "secilen_hiz_m_s" in rotaMessage.ayarlar)
    readonly property real speedTold: rotaMessage.ayarlar && "secilen_hiz_m_s" in rotaMessage.ayarlar
                                      ? (rotaMessage.ayarlar.secilen_hiz_m_s || 0) : -1
    readonly property var speedChoices: [{label: "Rotadaki gibi", speed: 0}, {label: "Yürüyüş " + Theme.num(simControl.walkSpeed, 1) + " m/s", speed: simControl.walkSpeed},
                                          {label: "Koşu " + Theme.num(simControl.runSpeed, 1) + " m/s", speed: simControl.runSpeed}, {label: "Özel…", speed: -1}]
    property real speedAsked: -1     // the last speed asked, shown until the plugin tells it (at most 2 s)
    property real speedAskedAt: 0    // [ms] when
    property bool customOpen: false  // Özel chosen: the box for m/s is shown
    readonly property bool speedWaiting: speedAsked >= 0 && speedTold !== speedAsked && rotaMessage && Date.now() - speedAskedAt < 2000
    readonly property real speedShown: speedWaiting ? speedAsked : speedTold
    readonly property int speedIndex: customOpen || speedShown > 0 && speedShown !== simControl.walkSpeed && speedShown !== simControl.runSpeed ? 3
                                      : speedShown === simControl.walkSpeed ? 1 : speedShown === simControl.runSpeed ? 2 : 0
    function speedWords(v) { return v > 0 ? Theme.num(v, Math.abs(Math.round(v * 10) - v * 10) < 1e-6 ? 1 : 2) + " m/s" : "rotadaki gibi" }
    // sent to the plugin; shown as asked until the plugin tells it, at most 2 s (then what the plugin tells: a speed
    // that was not taken is not shown as taken)
    function askSpeed(v) {
        scene.setRouteSpeed(v)
        r.speedAsked = v
        r.speedAskedAt = Date.now()
        r.root.logEvent("İnsanın hızı: " + r.speedWords(v) + (v > 0 ? " (rotanın git hızları yerine)" : ""), 1)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            // the hint is the part that gives way on a narrow window: the buttons stay whole
            Text {
                Layout.fillWidth: true
                Layout.maximumWidth: implicitWidth
                text: r.root.small ? "bölüme tıklayınca oradan başlar" : "insan ne yapsın · bir bölüme tıklayınca oradan başlar"
                color: Theme.textMuted
                font.pixelSize: 14
                elide: Text.ElideRight
            }
            Text {
                objectName: "route_height"
                Layout.fillWidth: true
                Layout.maximumWidth: Math.ceil(implicitWidth)   // a whole number: rounded down, the last word was cut to "…"
                elide: Text.ElideRight
                text: scene.personHeight > 0 ? "· insanın boyu " + Theme.num(scene.personHeight, 2) + " m (değiştirmek: simi yeniden aç)"
                      : r.root.simHeightText !== "" ? "· insanın boyu " + r.root.simHeightText + " m (simi açarken)" : ""
                color: Theme.textMuted
                font.pixelSize: 14
                ToolTip.visible: truncated && heightTip.containsMouse; ToolTip.text: text
                MouseArea { id: heightTip; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
            }
            Item { Layout.fillWidth: true }
            Text {
                text: scene.routeText === "" ? (appInfo.gz ? "rota bilgisi gelmiyor" : "Gazebo dinlenmiyor")
                      : r.isThisRoute && scene.percent >= 0 ? "rotanın %" + scene.percent + "'i bitti" : "eklenti: " + scene.routeText
                color: Theme.textMuted
                font.pixelSize: 14
            }
            AfComboBox {
                Layout.preferredWidth: 160
                implicitHeight: 26
                model: scene.routes
                currentIndex: scene.routes.indexOf(r.chosen)
                onActivated: r.chosen = scene.routes[index]
            }
            AfButton {
                text: "▶ Baştan başlat"
                implicitHeight: 26
                fontSize: 14
                enabled: simStatus.running && r.chosen !== ""
                tip: "sim_rota " + r.chosen
                onClicked: { scene.startRoute(r.chosen); r.root.logEvent("Rota başlatıldı: " + r.chosen, 1) }
            }
            AfButton {
                text: "■ Durdur"
                implicitHeight: 26
                fontSize: 14
                danger: true
                enabled: simStatus.running
                tip: "sim_dur: insan durur"
                onClicked: { scene.stopPerson(); r.root.logEvent("İnsan durduruldu", 1) }
            }
            // an own route file (k6): checked first by m06's sim_rota --denetle, sent only without errors
            AfButton {
                objectName: "route_own"
                text: setupCheck.routeRunning && r.root.pendingOwnRoute !== "" ? "Denetleniyor…" : "Rota dosyası seç…"
                implicitHeight: 26
                fontSize: 14
                enabled: simStatus.running && !(setupCheck.routeRunning && r.root.pendingOwnRoute !== "")
                tip: "Ubuntu'nun dosya penceresi; dosya önce satır satır denetlenir (sim_rota --denetle), hata yoksa insan onu yürür"
                onClicked: r.root.chooseOwnRoute()
            }
        }

        // the sections, and at their right the speed of the routes (Hız): the row above is full on a small window
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 32
            spacing: 8
            Row {
                id: strip
                Layout.fillWidth: true
                Layout.preferredHeight: 32
                spacing: 3
                Repeater {
                    model: r.sections
                    Rectangle {
                        objectName: "section_" + modelData
                        readonly property bool isCurrent: r.isThisRoute && scene.section === modelData
                        readonly property int order: index
                        readonly property int currentIdx: r.isThisRoute ? r.sections.indexOf(scene.section) : -1
                        width: (strip.width - (r.sections.length - 1) * 3) / Math.max(1, r.sections.length)
                        height: 32
                        radius: 2
                        color: isCurrent ? Theme.accent : (currentIdx > order ? "#24502f" : (sectionArea.containsMouse ? "#2a5a80" : "#1f4f70"))
                        Text {
                            anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter; right: parent.right }
                            text: modelData + (parent.isCurrent && scene.percent >= 0 ? " · %" + scene.percent : "")
                            color: "white"
                            font.pixelSize: 14
                            font.bold: parent.isCurrent
                            elide: Text.ElideRight
                        }
                        MouseArea {
                            id: sectionArea
                            anchors.fill: parent
                            hoverEnabled: true
                            enabled: simStatus.running
                            onClicked: { scene.startRoute(r.chosen, modelData); r.root.logEvent("Rota: " + r.chosen + " · " + modelData + " bölümünden", 1) }
                        }
                    }
                }
                Text {
                    visible: r.sections.length === 0
                    width: strip.width
                    elide: Text.ElideMiddle
                    text: "Rota dosyası bulunamadı: " + scene.routeFolder
                    color: Theme.textMuted
                }
            }
            Text {
                text: "hız"
                color: Theme.textMuted
                font.pixelSize: 14
            }
            AfComboBox {
                id: speedBox
                objectName: "route_speed"
                Layout.preferredWidth: 150
                implicitHeight: 26
                enabled: r.speedTold >= 0
                model: r.speedChoices.map(function (c) { return c.label })
                currentIndex: r.speedIndex
                displayText: r.speedTold < 0 ? (r.oldPlugin ? "eski eklenti" : "—")
                             : r.speedIndex === 3 && !r.customOpen ? "Özel " + r.speedWords(r.speedShown) : currentText
                onActivated: {
                    if (index === 3) { r.customOpen = true; speedField.text = r.speedShown > 0 ? Theme.num(r.speedShown, 1) : ""; speedField.forceActiveFocus(); return }
                    r.customOpen = false
                    r.askSpeed(r.speedChoices[index].speed)
                }
                ToolTip.visible: hovered
                ToolTip.delay: 500
                ToolTip.text: r.oldPlugin ? "Eklenti hız seçimini bilmiyor (eski derleme): PX4'ü derleyip kur.sh, simi yeniden aç"
                              : r.speedTold < 0 ? "sim açık değil (eklentiden Rota durumu gelmiyor)"
                              : "insanın rotalardaki hızı; hemen geçerli, yürünen rotada da · şu an: " + r.speedWords(r.speedTold)
                                + " · terminal: sim_rota --hiz kosu"
            }
            AfTextField {
                id: speedField
                objectName: "route_speed_custom"
                visible: r.customOpen
                Layout.preferredWidth: 64
                implicitHeight: 26
                placeholderText: "m/s"
                ToolTip.visible: (hovered || refused) && visible
                ToolTip.text: refused ? "0,3 ile 6 m/s arası bir sayı yaz (ör. 2,5)" : "m/s, 0,3–6; Enter ile uygula"
                onTextEdited: refused = false
                onAccepted: {
                    var v = scene.parseSpeed(text)
                    refused = v < 0
                    if (refused) return
                    r.customOpen = false
                    r.askSpeed(v)
                }
                Keys.onEscapePressed: { refused = false; r.customOpen = false }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 4
            color: "#3a3a3a"
            Rectangle {
                width: parent.width * (r.isThisRoute && scene.percent >= 0 ? scene.percent / 100 : 0)
                height: parent.height
                color: Theme.good
            }
        }
        // the last own route that was refused: its errors with line numbers
        Text {
            objectName: "route_errors"
            visible: setupCheck.routeResult.ok === false && setupCheck.routeResult.own === true
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            elide: Text.ElideRight
            text: "Gönderilmedi (" + settings.shortPath(setupCheck.routeResult.file || "") + "): "
                  + (setupCheck.routeResult.errors || []).map(function (e) { return "satır " + e.line + ": " + e.text }).join(" · ")
            color: Theme.bad
            font.pixelSize: 14
        }
    }
}
