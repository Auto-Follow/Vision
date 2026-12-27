// "Rota" (sim only): which route the person walks. The sections come from the route file (tez/sim's rotalar, read
// only); the one the person is in comes from the plugin (/model/insan/bolum). A click on a section starts there, as
// "sim_rota <route> <section>" does. The person's height is shown (it is set when the sim opens).
// Hız (walking and running): the speed of every "git" line of the routes, chosen live, as sim_rota --hiz
// does (/model/insan/hiz): Rotadaki gibi (the lines' own), Yürüyüş 1,4 m/s, Koşu 3,5 m/s or Özel (0,3–6 m/s). It holds
// for the route being walked and every route started after it, until the sim is opened again. What is shown is what the
// plugin says is in force (the box Rota's ayarlar.secilen_hiz_m_s), not only what was asked: a speed the plugin did not
// take is not shown as taken.
// The list also has the user's own routes (~/auto-follow-rotalar) and "Kalıp…": a simple shape and its size, written as
// a route file by sim_kalip; from then on it is a route like the others. The bar under the sections is the way walked,
// section by section; dragging it and letting go starts there ("sim_rota <route> <section> <percent>").
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "."

Item {
    id: r
    objectName: "route_panel"
    property var root
    // what Gazebo tells (the scenarios, which have none, set these)
    property bool simOn: simStatus.running
    property string routeNow: scene.route
    property string sectionNow: scene.section
    property int percentNow: scene.percent
    property string routeText: scene.routeText
    property string chosen: firstRoute
    readonly property string firstRoute: scene.routes.indexOf("takip_testi") >= 0 ? "takip_testi" : (scene.routes.length > 0 ? scene.routes[0] : "")
    readonly property var names: scene.routes.concat(scene.ownRoutes)
    readonly property int listIndex: shapeOpen ? names.length : names.indexOf(chosen)   // the row the list shows
    property bool shapeOpen: false   // "Kalıp…" is chosen: the shape and its size are shown
    readonly property var shape: setupCheck.shapes[shapeBox.currentIndex] || null
    readonly property var sections: chosen !== "" ? scene.sections(chosen) : []
    readonly property bool isThisRoute: routeNow === chosen
    // the speed in force as the plugin tells it: [m/s], 0 = the route's own, -1 = not told (no sim, or a plugin built
    // before the speed could be chosen: oldPlugin). Read five times a second with the SİM row (messageOf is no binding).
    readonly property var rotaMessage: r.root.simChips.length >= 0 ? simBlocks.messageOf("rota") : ({})
    // what the plugin says of the route being walked (null: an older plugin, or on the way to where it begins)
    readonly property var walked: rotaMessage.output || ({})
    readonly property bool canStartInside: !rotaMessage.output || "section_percent" in rotaMessage.output
    readonly property int sectionPercent: isThisRoute && typeof walked.section_percent === "number" ? walked.section_percent : -1
    readonly property string timeLeft: isThisRoute && typeof walked.remaining_s === "number" ? durationWords(walked.remaining_s) : ""
    function durationWords(s) { return s < 60 ? s + " sn" : Math.floor(s / 60) + " dk " + (s % 60 < 10 ? "0" : "") + s % 60 + " sn" }
    function start(section, percent) {
        scene.startRoute(r.chosen, section || "", percent || 0)
        r.root.logEvent(!section ? "Rota başlatıldı: " + r.chosen : "Rota: " + r.chosen + " · " + section + (percent > 0 ? " bölümünün %" + percent + " noktasından" : " bölümünden"), 1)
    }
    function makeShape() {
        if (!r.shape) return
        var size = parseInt(shapeSize.text)
        if (isNaN(size)) { size = r.shape.varsayilan; shapeSize.text = size }
        setupCheck.makeShape(settings.autopilotDir, r.shape.ad, size)
    }
    Component.onCompleted: { scene.readOwnRoutes(); setupCheck.readShapes(settings.autopilotDir) }
    Connections {
        target: setupCheck
        function onShapeMade(route, ok) {
            if (!r.shapeOpen || !ok) return
            r.chosen = ""   // the same name with another content: its sections are read again
            r.chosen = route
        }
    }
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
            AfComboBox {
                objectName: "route_list"
                Layout.preferredWidth: 160
                implicitHeight: 26
                model: scene.routes.concat(scene.ownRoutes.map(function (n) { return n + "  (kendi)" })).concat(setupCheck.shapes.length > 0 ? ["Kalıp…"] : [])
                currentIndex: r.listIndex
                // Qt goes to the first row whenever the list changes (the shapes and the own routes come later)
                onModelChanged: currentIndex = Qt.binding(function () { return r.listIndex })
                onPressedChanged: if (pressed) scene.readOwnRoutes()
                onActivated: {
                    r.shapeOpen = index >= r.names.length
                    if (!r.shapeOpen) { r.chosen = r.names[index]; return }
                    if (shapeSize.text === "" && r.shape) shapeSize.text = r.shape.varsayilan
                    r.makeShape()
                }
            }
            // Kalıp…: which shape, how large; what it does, or why it was not written, beside them
            AfComboBox {
                id: shapeBox
                objectName: "route_shape"
                visible: r.shapeOpen
                Layout.preferredWidth: 140
                implicitHeight: 26
                model: setupCheck.shapes.map(function (s) { return s.ad })
                onActivated: { shapeSize.text = setupCheck.shapes[index].varsayilan; r.makeShape() }
            }
            AfTextField {
                id: shapeSize
                objectName: "route_shape_size"
                visible: r.shapeOpen
                refused: setupCheck.shapeError !== ""
                Layout.preferredWidth: 44
                implicitHeight: 26
                ToolTip.visible: hovered && visible
                ToolTip.text: r.shape ? r.shape.boyut + ", " + r.shape.en_az + "–" + r.shape.en_cok + " " + r.shape.birim + "; Enter ile uygula" : ""
                onEditingFinished: if (r.shapeOpen) r.makeShape()
            }
            Text {
                objectName: "route_shape_words"
                visible: r.shapeOpen
                Layout.fillWidth: true
                Layout.maximumWidth: Math.ceil(implicitWidth)
                // out of its limits: only what is allowed (the size's box is red), whole in a small window as well
                readonly property int size: parseInt(shapeSize.text)
                readonly property bool outside: r.shape !== null && !isNaN(size) && (size < r.shape.en_az || size > r.shape.en_cok)
                text: setupCheck.shapeError !== "" ? (outside ? r.shape.en_az + "–" + r.shape.en_cok + " " + r.shape.birim + " olmalı" : setupCheck.shapeError) : r.shape ? r.shape.birim + " " + (r.shape.birim === "m" ? r.shape.boyut : "") + " · " + r.shape.aciklama : ""
                color: setupCheck.shapeError !== "" ? Theme.bad : Theme.textMuted
                font.pixelSize: 14
                elide: Text.ElideRight
                clip: true   // a text of no width is not shortened but drawn whole, over its neighbour
                ToolTip.visible: (truncated || setupCheck.shapeError !== "") && shapeTip.containsMouse
                ToolTip.text: setupCheck.shapeError !== "" ? setupCheck.shapeError : text
                MouseArea { id: shapeTip; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
            }
            AfButton {
                objectName: "route_start"
                text: "▶ Baştan başlat"
                implicitHeight: 26
                fontSize: 14
                enabled: r.simOn && r.chosen !== ""
                tip: "sim_rota " + r.chosen
                onClicked: r.start()
            }
            AfButton {
                text: "■ Durdur"
                implicitHeight: 26
                fontSize: 14
                danger: true
                enabled: r.simOn
                tip: "sim_dur: insan durur"
                onClicked: { scene.stopPerson(); r.root.logEvent("İnsan durduruldu", 1) }
            }
            // an own route file: checked first by m06's sim_rota --denetle, sent only without errors
            AfButton {
                objectName: "route_own"
                text: setupCheck.routeRunning && r.root.pendingOwnRoute !== "" ? "Denetleniyor…" : "Rota dosyası seç…"
                implicitHeight: 26
                fontSize: 14
                enabled: r.simOn && !(setupCheck.routeRunning && r.root.pendingOwnRoute !== "")
                tip: "Ubuntu'nun dosya penceresi; dosya önce satır satır denetlenir (sim_rota --denetle), hata yoksa insan onu yürür"
                onClicked: r.root.chooseOwnRoute()
            }
            // the hint is the part that gives way on a narrow window (a section's own tip says the same)
            Text {
                objectName: "route_hint"
                Layout.fillWidth: true
                Layout.maximumWidth: Math.ceil(implicitWidth)
                visible: !r.shapeOpen && (!r.root.small || r.root.replaying)
                // a playback: the panel stays the running sim's, not the recording's
                text: r.root.replaying ? "canlı simin rotası (kaydın değil)" : "bölüme tıkla: oradan başlar"
                color: Theme.textMuted
                font.pixelSize: 14
                elide: Text.ElideRight
            }
            Item { Layout.fillWidth: true }
            Text {
                objectName: "route_state"
                visible: !(r.shapeOpen && r.root.small)   // a small window has room for one of the two
                text: r.routeText === "" ? (appInfo.gz ? "rota bilgisi gelmiyor" : "Gazebo dinlenmiyor")
                      : r.isThisRoute && r.percentNow >= 0 ? "rota %" + r.percentNow + (r.timeLeft !== "" ? " · kalan " + r.timeLeft : "") : "eklenti: " + r.routeText
                color: Theme.textMuted
                font.pixelSize: 14
            }
            Text {
                objectName: "route_height"
                visible: !r.shapeOpen && !(r.root.small && r.root.replaying)
                Layout.fillWidth: true
                Layout.maximumWidth: Math.ceil(implicitWidth)   // a whole number: rounded down, the last word was cut to "…"
                elide: Text.ElideRight
                readonly property string metres: scene.personHeight > 0 ? Theme.num(scene.personHeight, 2) : r.root.simHeightText
                text: metres === "" ? "" : (r.root.small ? "" : "· ") + "insanın boyu " + metres + " m"
                color: Theme.textMuted
                font.pixelSize: 14
                ToolTip.visible: text !== "" && heightTip.containsMouse
                ToolTip.text: text.replace("· ", "") + " · simi açarken seçilir; değiştirmek için simi yeniden aç"
                MouseArea { id: heightTip; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
            }
        }

        // the sections, and at their right the speed of the routes (Hız): the row above is full on a small window
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 42
            spacing: 8
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 42
            Row {
                id: strip
                width: parent.width
                height: 32
                spacing: 3
                Repeater {
                    model: r.sections
                    Rectangle {
                        objectName: "section_" + modelData
                        readonly property bool isCurrent: r.isThisRoute && r.sectionNow === modelData
                        readonly property int order: index
                        readonly property int currentIdx: r.isThisRoute ? r.sections.indexOf(r.sectionNow) : -1
                        width: (strip.width - (r.sections.length - 1) * 3) / Math.max(1, r.sections.length)
                        height: 32
                        radius: 2
                        color: isCurrent ? Theme.accent : (currentIdx > order ? "#24502f" : (sectionArea.containsMouse ? "#2a5a80" : "#1f4f70"))
                        Text {
                            anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter; right: parent.right }
                            text: modelData + (parent.isCurrent && r.percentNow >= 0 ? " · %" + (r.sectionPercent >= 0 ? r.sectionPercent : r.percentNow) : "")
                            color: "white"
                            font.pixelSize: 14
                            font.bold: parent.isCurrent
                            elide: Text.ElideRight
                        }
                        MouseArea {
                            id: sectionArea
                            anchors.fill: parent
                            hoverEnabled: true
                            enabled: r.simOn
                            onClicked: r.start(modelData)
                            ToolTip.visible: containsMouse
                            ToolTip.delay: 500
                            ToolTip.text: modelData + " · tıkla: rota buradan başlar"
                        }
                    }
                }
                Text {
                    visible: r.sections.length === 0
                    width: strip.width
                    elide: Text.ElideMiddle
                    text: r.chosen === "" ? "" : scene.routeFile(r.chosen) !== "" ? "bu rotanın bölümü yok" : "Rota dosyası bulunamadı: " + scene.routeFolder
                    color: Theme.textMuted
                }
            }
            // the way walked, section by section (each as wide as its box above); dragged, it starts inside a section
            Item {
                id: seek
                objectName: "route_seek"
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                height: 9
                visible: r.sections.length > 0
                readonly property real cell: (width - (r.sections.length - 1) * 3) / Math.max(1, r.sections.length)
                readonly property int at: r.isThisRoute ? r.sections.indexOf(r.sectionNow) : -1
                readonly property real walkedX: at < 0 ? 0 : at * (cell + 3) + cell * Math.max(0, r.sectionPercent) / 100
                readonly property bool usable: r.simOn && r.canStartInside
                function sectionAt(x) { return Math.max(0, Math.min(r.sections.length - 1, Math.floor(x / (cell + 3)))) }
                function percentAt(x) { return Math.max(0, Math.min(99, Math.round(100 * (x - sectionAt(x) * (cell + 3)) / cell))) }
                Rectangle { y: 3; width: parent.width; height: 4; radius: 2; color: "#3a3a3a" }
                Rectangle { y: 3; width: seekArea.pressed ? seekArea.x0 : seek.walkedX; height: 4; radius: 2; color: seekArea.pressed ? Theme.accent : Theme.good }
                Rectangle {
                    visible: seek.usable && (seekArea.containsMouse || seekArea.pressed || seek.at >= 0)
                    x: Math.max(0, Math.min(seek.width - width, (seekArea.pressed ? seekArea.x0 : seek.walkedX) - width / 2))
                    width: 9; height: 9; radius: 4.5
                    color: "white"
                }
                MouseArea {
                    id: seekArea
                    anchors { fill: parent; topMargin: -1; bottomMargin: -3 }
                    hoverEnabled: true
                    enabled: seek.usable
                    preventStealing: true
                    readonly property real x0: Math.max(0, Math.min(seek.width, mouseX))
                    onReleased: r.start(r.sections[seek.sectionAt(x0)], seek.percentAt(x0))
                    ToolTip.visible: containsMouse || pressed
                    ToolTip.text: r.sections.length > 0 ? r.sections[seek.sectionAt(x0)] + " · %" + seek.percentAt(x0) + (pressed ? " · bırakınca buradan başlar" : " · tıkla ya da sürükle: buradan başlar") : ""
                }
            }
            }
            Text {
                Layout.alignment: Qt.AlignTop
                Layout.topMargin: 7
                text: "hız"
                color: Theme.textMuted
                font.pixelSize: 14
            }
            AfComboBox {
                id: speedBox
                objectName: "route_speed"
                Layout.alignment: Qt.AlignTop
                Layout.topMargin: 3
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
                Layout.alignment: Qt.AlignTop
                Layout.topMargin: 3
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
