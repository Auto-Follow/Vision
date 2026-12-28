// A block's details (open blocks, kararlar K12; spec requirement 7, design §2 and §4.3): what it does, what goes in and
// what comes out (live), its options, its settings (İnsanı bul's confidence threshold is a live slider), its status,
// where its code is and whose it is, and its metrics (◆ = against the ground truth; how each is worked out is its
// name's tip). The plain card: what it does, one line per end, options, settings, status and metrics; the rest
// under "Ayrıntılar ▸". The fixed texts come from the block catalogue; without a catalogue file the card shows the live
// values only and says so. The camera panel draws only this block's output while this card is open. Real flight with
// the motors running (or their state unknown): locked, nothing can be changed.
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQml 2.15   // after QtQuick: Binding.restoreMode
import "."

Panel {
    id: p
    property var root
    readonly property string slot: root.selectedBlock
    readonly property var card: catalog.cards[slot] || ({})
    readonly property bool hasCard: card.name !== undefined
    readonly property var info: root.blockInfo                    // the slot of the newest status (5 a second)
    readonly property var box: root.boxOf(slot)
    readonly property bool px4Side: slot === "takip_modu" || slot === "dron"
    // a playback: Takip modu and Dron show the flight's record at that moment (spec 8b), not a live stream
    readonly property bool replayPx4: px4Side && root.replaying
    // … and the SİM row's cards nothing of the sim that runs now: it is another flight
    readonly property bool replayOther: root.replaying && (px4Side || simSide)
    readonly property bool compareSlot: slot === "algilayici" || slot === "hedef_secici" || slot === "pikselden_yon" || slot === "bozucu"
    // SİM row and the position line (m06's blocks; their live part is /auto_follow/sim_durum, m06 Adım 51)
    readonly property bool simSide: card.row === "sim" || card.row === "konum" || simBlocks.isSimSlotOf(slot)
    // Takip modu and Dron: the PX4 bridge's message (sim, m06 Adım 52); without it QGC's forwarding
    readonly property bool bridgeNow: px4Side && info.output !== undefined && info.output !== null
    readonly property bool listenerOnly: bridgeNow && info.output.source === "px4_listener"
    // the bridge says "stopped" (3 s without anything from PX4: the sim paused or PX4 closed) and goes on sending its last
    // values. The card keeps them (PX4's clock stands too: they are that frozen moment's); its top line says they are not
    // live, in orange; the reason is in DURUM
    readonly property bool bridgeStopped: bridgeNow && info.status === "stopped"
    // where Takip modu's and Dron's live values come from (design §5.6): the bridge in the sim, QGC otherwise
    readonly property string px4SourceText: replayPx4 ? "kayıttan oynatma · o uçuşun kaydı (denemenin dosyaları: olaylar.txt, gercek_degerler.csv)"
                                            : bridgeNow ? (bridgeStopped ? "durdu · son değerler: PX4'ten yeni değer gelmiyor (nedeni DURUM'da)"
                                                          : listenerOnly ? "canlı akış yok: px4-listener, saniyede ~5 (yalnız takip modunun topic'i)"
                                                          : "canlı · PX4'ün ULog akışı (sim_px4_kopru) · yalnız sim")
                                            : root.sim ? "canlı akış yok: " + root.bridgeSilence + " · uçuş modu ve eğim QGC'den"
                                            : "gerçek uçuş: uçuş modu, hız isteği, eğim canlı (QGC'den); iç durum uçuştan sonra ULog'dan"
    readonly property var follow: bridgeNow && slot === "takip_modu" && info.output.auto_follow ? info.output.auto_follow : null
    // the option that runs: the chain says it for its slots; Takip modu's is PX4's flight mode (the bridge names it as the
    // catalogue does); Dron has one option
    readonly property string currentOption: slot === "dron" ? "px4"
                                            : slot === "takip_modu" ? (bridgeNow && info.option ? info.option
                                                                       : ({ "AUTO FOLLOW": "auto_follow", "Follow Target": "follow_target",
                                                                            "Hold": "hold" })[replayPx4 ? root.replayValues.mode : mavlink.flightMode] || "")
                                            : (info.option || "")
    // the running option's PX4 parameters (Takip modu: the follow mode's AF_*, Follow Target's FLW_TGT_*): the names
    // and lines of the catalogue, then those beginning with its param_prefix that PX4 has (Px4Params.cardRows); their
    // values come with the PX4 bridge (PX4's ULog), the names it gives as one text (its message comes five times a second)
    readonly property string bridgeNamesText: bridgeNow && info.ayarlar ? Object.keys(info.ayarlar).sort().join("\n") : ""
    readonly property var px4Params: hasCard ? params.cardRows(card, currentOption, bridgeNamesText === "" ? [] : bridgeNamesText.split("\n")) : []
    readonly property bool lockedNow: root.lockedNow
    // the card's input and output (BlockIo: from the catalogue's formats and the messages the interface
    // already gets), five times a second while the card shows
    readonly property var ends: root.blockEnds || []
    readonly property var inputEnd: ends.length > 0 ? ends[0] : null
    readonly property var outputEnd: ends.length > 1 ? ends[1] : null
    // the GİRDİ → ÇIKTI heading says what its values are: live while a message of one of its ends comes,
    // the frozen moment's while the bridge says "stopped", nothing live when no message comes; a card whose ends have no
    // live place, and a playback (the card's values are the record's), add nothing
    readonly property bool endsMessage: ends.some(function (e) { return e.ageMs >= 0 })
    readonly property bool endsListened: ends.some(function (e) { return e.fresh !== -1 })
    // a Vision chain that gets no frame (a paused sim): its status comes, its values are the last frame's
    readonly property bool endsStalled: ends.some(function (e) { return !!e.stalled })
    readonly property string ioHeadingText: "GİRDİ → ÇIKTI" + (replayOther ? " (kayıttan oynatma: canlı değer gösterilmez)"
                                                             : endsMessage ? (bridgeStopped ? " (durdu · son değerler)"
                                                                              : endsStalled ? " (kare gelmiyor · son değerler)" : " (canlı)")
                                                             : endsListened ? " (mesaj gelmiyor)" : "")
    // "Ayrıntılar ▸" (the plain card): the live values and formats of the ends, the rates, where they come from and
    // go to, the live numbers and graphs of Takip modu and Dron, a new block, the comparison, the swap, the code's place and
    // owner; closed at first, kept while the window is open. Warnings and what runs now stay outside it.
    property bool ioOpen: false
    // the old one-line flow (Pipeline / SimBlocks / the bridge: "Giren: …\nÇıkan: …"), its half for each end
    readonly property bool flowLive: simSide || (px4Side && bridgeNow) || (!px4Side && vision.live)
    function flowPart(prefix) {
        if (!flowLive) return ""
        var lines = (root.blockFlow || "").split("\n"), out = [], on = false
        for (var i = 0; i < lines.length; i++) {
            var l = lines[i]
            if (l.indexOf("Giren: ") === 0) on = prefix === "Giren: "
            else if (l.indexOf("Çıkan: ") === 0) on = prefix === "Çıkan: "
            if (on) out.push(l.indexOf(prefix) === 0 ? l.substring(prefix.length) : l)
        }
        var t = out.join("\n")
        return t === "—" ? "" : t
    }
    function freshColor(f) { return f === 0 ? Theme.good : f === 1 ? Theme.warn : Theme.grey }
    function escaped(t) { return String(t).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;") }
    // The card's lists change their items only when the list itself changes: the window gives a new array five times a
    // second and a Repeater would make all its items anew for each (measured: up to 5 ms more a frame under load). Key
    // lists go through their text; lists of values are Repeaters over a count, the values read by index.
    readonly property string settingKeysText: (px4Side ? [] : orderedKeys(info.ayarlar, "ayarlar", slot === "algilayici" ? ["guven"] : [])).join("\n")
    readonly property var settingKeys: settingKeysText === "" ? [] : settingKeysText.split("\n")
    readonly property string metricKeysText: orderedKeys(info.metrikler, "metrikler", ["window_s", "frames", "messages"]).join("\n")
    readonly property var metricKeys: metricKeysText === "" ? [] : metricKeysText.split("\n")
    readonly property var recordFiles: slot === "kayit" ? simBlocks.recordFilesOf(info) : []
    readonly property var recordWarnings: slot === "kayit" && info.warnings ? info.warnings : []
    // what only Ayrıntılar shows is worked out only while it is open (the closed card's values change five times a second)
    readonly property var droneLines: ioOpen && slot === "dron" && bridgeNow ? bridge.droneLinesOf(info) : []
    // Takip modu: the mode that flies, as the bridge names it (auto_follow, follow_target, hold, yok); the follow
    // mode's four steps while his mode or no takip mode runs, PX4's own Follow Target topics while that flies
    readonly property string flying: slot === "takip_modu" && bridgeNow ? (info.option || "") : ""
    readonly property bool moduleSteps: slot === "takip_modu" && root.sim && !root.replaying && flying !== "follow_target" && flying !== "hold"
    readonly property var followTargetLines: ioOpen && flying === "follow_target" ? bridge.followTargetLinesOf(info) : []
    // The follow mode's auto_follow_status fields that the bridge places in no step (output.auto_follow.other, a new
    // one, 06.12): "name = value" by name, none when there is none
    readonly property var otherFields: follow ? bridge.otherFieldsOf(info) : []
    readonly property var followSteps: ioOpen && moduleSteps
                                       ? bridge.stepBoxesOf(info, scene.live ? scene.groundDistance : -1, scene.live ? scene.personSpeed : -1) : []

    // why the follow mode refuses AF_LOS ("" when it takes it or there is no target), said closed too; the shown line
    // stays 2 s after the last refused sample, so one refused now and then does not make the card jump
    readonly property string rejectNow: moduleSteps ? bridge.rejectTextOf(info) : ""
    property string rejectShown: ""
    onRejectNowChanged: if (rejectNow !== "") { rejectShown = rejectNow; rejectHold.stop() } else rejectHold.restart()
    Timer { id: rejectHold; interval: 2000; onTriggered: p.rejectShown = "" }

    heading: box ? box.order + " · " + box.name : hasCard ? (card.order ? card.order + " · " : "") + card.name : "Blok"
    subtitle: simSide ? (card.code_name || (box ? box.codeName : "")) + " · yalnız simde"
              : !box && hasCard ? (card.code_name || "") : box ? box.codeName + (box.owner === "vision" ? " · Vision (algılama)" : box.owner === "follow" ? " · Takip modülü" : box.owner === "px4" ? " · PX4" : "") : ""
    locked: lockedNow
    bodyMargin: 10

    // a card's settings or metrics in the catalogue file's order (then what the file does not name, ground truth first)
    function orderedKeys(obj, kind, skip) {
        if (!obj) return []
        var order = hasCard && card.__order__ && card.__order__[kind] ? card.__order__[kind] : []
        var defs = hasCard && card[kind] ? card[kind] : ({})
        var keys = Object.keys(obj).filter(function (k) { return skip.indexOf(k) < 0 })
        function rank(k) { var i = order.indexOf(k); return i >= 0 ? i : 1000 + (defs[k] && defs[k].gercek ? 0 : 500) }
        return keys.sort(function (a, b) { return rank(a) - rank(b) || (a < b ? -1 : a > b ? 1 : 0) })
    }
    readonly property bool anyTruthMetric: info.gercek === true || (hasCard && card.metrikler !== undefined
                                           && Object.keys(card.metrikler).some(function (k) { return card.metrikler[k].gercek === true }))
    function show(v) {
        if (v === undefined || v === null) return "—"
        if (typeof v === "number") return Number.isInteger(v) ? String(v) : Theme.num(v, Math.abs(v) < 0.01 ? 4 : 2)
        if (typeof v === "boolean") return v ? "evet" : "hayır"
        return typeof v === "object" ? JSON.stringify(v) : String(v)
    }
    // unit: the card's ("%" = already a percent, "pay" or "-" = a share 0–1 for the shares' names), undefined = by the name
    function metricValue(key, v, unit) {
        if (v === null || v === undefined) return "—"
        if (unit === "%") return "%" + Theme.num(v, 1)
        if (unit === "pay" || unit === "-" || unit === undefined || unit === null) {
            var derived = unit === "pay" ? "%" : pipeline.metricUnitOf(key)
            if (derived === "%") return "%" + Theme.num(v * 100, 1)
            unit = derived
        }
        if (unit === "°") return show(v) + "°"
        return show(v) + (unit ? " " + unitText(unit) : "")
    }
    // The follow mode's state colours: TAKİP green, KAYIP_BEKLE orange, HOLD isteği red, PASİF grey
    function stateColor(state) { return state === 1 ? Theme.good : state === 2 ? Theme.warn : state === 3 ? Theme.bad : Theme.grey }
    function count(key) { var c = root.followTransitions[key]; return c === undefined ? 0 : c }
    // the catalogue's units as they are written in Turkish (s -> sn, 1/s -> /sn)
    function unitText(unit) {
        return ({ "s": "sn", "1/s": "/sn" })[unit] || unit
    }
    function settingValue(v, def) {
        if (v === null || v === undefined) return "—"
        if (def && def.unit === "pay" && typeof v === "number") return "%" + Theme.num(v * 100, 0)
        return show(v) + (def && def.unit && def.unit !== "-" ? " " + unitText(def.unit) : "")   // "-": a number without a unit
    }
    // what changing an option or a setting costs (design §3 "Değişince")
    function swapText(swap) {
        return ({ live: "canlı: hemen uygulanır", restart: simSide ? "betik yeniden başlar" : "yeniden başlar (~1–2 sn)",
                  sim_restart: "sim yeniden açılır", build: "derleme (PX4)", recipe: "preset'le" })[swap] || "yeniden başlar (~1–2 sn)"
    }

    // the scenarios' pictures of a long card (Takip modu): its lower part
    function scrollTo(y) { flick.contentY = Math.max(0, Math.min(y, flick.contentHeight - flick.height)) }
    function scrollToCompare() { scrollTo(compareBox.y - 8) }
    function yOf(name) {   // where a named part of the card is, for scrollTo
        function find(it) {
            if (it.objectName === name) return it
            for (var i = 0; i < it.children.length; i++) { var f = find(it.children[i]); if (f) return f }
            return null
        }
        var part = find(column)
        return part ? part.mapToItem(column, 0, 0).y - 80 : 0
    }
    readonly property bool newBlockSlot: slot === "algilayici" || slot === "hedef_secici" || slot === "pikselden_yon"
    // Ayrıntılar opened at the new block box; the column places its rows in the next frame, so the scroll waits for it
    function openNewBlock() { ioOpen = true; newBlockScroll.restart() }
    Timer { id: newBlockScroll; interval: 50; onTriggered: p.scrollTo(newBlockBox.y - 8) }
    property alias followParams: followParams   // The follow mode's AF_ settings: the scenarios read its texts

    component Heading: Text { color: Theme.textMuted; font.pixelSize: 13; font.bold: true; topPadding: 6; bottomPadding: 2 }
    property string settingRefusal: ""   // the refusal a setting's own row shows (chain_answer does not repeat it)
    component Line: Text { width: column.width; wrapMode: Text.WordWrap; color: Theme.textPrimary; font.pixelSize: 13 }
    // one end of the block (the plain card): one line, its lamp, the data's name and how
    // it travels ("hedef yönü (AF_LOS) · MAVLink 2 DEBUG_FLOAT_ARRAY, UDP 14540"), as PX4's architecture diagram labels
    // its arrows (a card of before: its text); a format that does not fit, in red. "Ayrıntılar ▸" opens the rest: the
    // live values and whether they fit, the expected and measured rate, the blocks it comes from / goes to (a click
    // opens that card), how it travels in the sim and in the real flight, the fields' table, how the chain changes it
    // on the way and what the code checks. Lists are Repeaters over a count (the values read by index), so the five
    // refreshes a second change texts, never items.
    component FreshLamp: Item {
        property var owner: null
        readonly property bool ok: owner !== null && owner.ok
        property string baseName: ""
        visible: ok && owner.end.fresh >= 0 && !p.replayOther
        width: lampRow.implicitWidth; height: 22
        Row {
            id: lampRow
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4
            Rectangle {
                objectName: parent.parent.baseName === "" ? "" : parent.parent.baseName + "_lamp"
                anchors.verticalCenter: parent.verticalCenter
                width: 9; height: 9; radius: 4.5
                color: parent.parent.ok ? p.freshColor(parent.parent.owner.end.fresh) : Theme.grey
            }
            Text {
                objectName: parent.parent.baseName === "" ? "" : parent.parent.baseName + "_fresh"
                text: parent.parent.ok ? parent.parent.owner.end.freshText : ""
                color: parent.parent.ok ? p.freshColor(parent.parent.owner.end.fresh) : Theme.grey
                font.pixelSize: 13; font.bold: true
            }
        }
        MouseArea { id: lampArea; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
        ToolTip.visible: lampArea.containsMouse && ok && owner.end.freshTip !== ""
        ToolTip.text: ok ? owner.end.freshTip : ""
        ToolTip.delay: 300
    }
    // a block an end comes from or goes to; a click opens its card
    component PeerChip: Rectangle {
        property var peer: ({})
        property string baseName: ""
        readonly property bool canOpen: peer.known === true || p.root.boxOf(peer.slot || "") !== null
        readonly property string extra: [peer.when || "", peer.via || ""].filter(function (x) { return x !== "" }).join(" · ")
        objectName: baseName + "_peer_" + (peer.slot || "")
        width: peerText.implicitWidth + 14; height: 22; radius: 11
        color: peerArea.containsMouse && canOpen ? Theme.accentDark : Theme.card
        border.color: canOpen ? Theme.accent : Theme.line
        Text {
            id: peerText
            anchors.centerIn: parent
            text: (parent.peer.name || "") + (parent.peer.when ? " *" : "")
            color: parent.canOpen ? Theme.textPrimary : Theme.textMuted; font.pixelSize: 13
        }
        MouseArea {
            id: peerArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: parent.canOpen ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: if (parent.canOpen) p.root.openBlock(parent.peer.slot)
        }
        ToolTip.visible: peerArea.containsMouse && extra !== ""
        ToolTip.text: extra
        ToolTip.delay: 300
    }
    component IoEnd: Rectangle {
        id: io
        property var end: null
        property string flow: ""
        readonly property bool ok: end !== null && end !== undefined
        readonly property bool open: p.ioOpen
        // the card names this end's data (signal): the new first line; otherwise the line of before
        readonly property bool labelled: ok && !!end.signal
        // the real flight's carrier when the interface is not on the sim and the card writes one
        readonly property bool realCarrier: labelled && !root.sim && !!end.linkReal
        readonly property int peerCount: ok && end.peers ? end.peers.length : 0
        readonly property int fieldCount: ok && end.fields ? end.fields.length : 0
        readonly property real cw: width - 16
        width: column.width
        height: ok ? ioColumn.implicitHeight + 10 : 0
        visible: ok
        color: Theme.raised
        radius: 4
        border.color: Theme.line
        Column {
            id: ioColumn
            x: 8; y: 5
            width: io.cw
            spacing: 2
            // GİRDİ  kutular (u0, v0, u1, v1, confidence) · aynı programda      ● geliyor
            Item {
                width: parent.width
                height: Math.max(22, labelText.implicitHeight)
                Text {
                    id: labelTitle
                    text: io.ok ? io.end.title : ""
                    color: Theme.accent; font.bold: true; font.pixelSize: 13
                    height: 22; verticalAlignment: Text.AlignVCenter
                }
                Text {
                    id: labelText
                    objectName: io.objectName + "_label"
                    x: labelTitle.implicitWidth + 8
                    width: parent.width - x - (labelLamp.visible ? labelLamp.width + 8 : 0)
                    topPadding: 3
                    wrapMode: Text.WordWrap
                    textFormat: Text.StyledText
                    readonly property string carrier: !io.labelled ? "" : io.realCarrier ? io.end.linkReal : io.end.link
                    text: !io.ok ? "" : io.labelled ? "<b>" + p.escaped(io.end.signal) + "</b>" + (carrier ? " · " + p.escaped(carrier) : "")
                                                    : p.escaped(io.end.text || "")
                    color: Theme.textPrimary; font.pixelSize: 13
                }
                FreshLamp {
                    id: labelLamp
                    owner: io
                    baseName: io.objectName
                    anchors.right: parent.right
                }
            }
            // the live values in one short line, and whether they fit
            Text {
                objectName: io.objectName + "_summary"
                visible: io.open && io.ok && (io.end.summary !== "" || io.end.fit === 1)
                width: parent.width; wrapMode: Text.WordWrap
                textFormat: Text.StyledText
                text: io.ok ? p.escaped(io.end.summary) + (io.end.fit === 1 ? (io.end.summary ? "&nbsp;&nbsp;" : "") + "<font color=\"" + Theme.good
                                                                                   + "\">✓&nbsp;" + p.escaped(io.end.fitText).replace(/ /g, "&nbsp;") + "</font>" : "") : ""
                color: io.ok && io.end.hasValue ? Theme.textPrimary : Theme.textMuted; font.pixelSize: 13
            }
            // a format that does not fit is always said in full, closed too; one that fits is the ✓ of the live values
            Text {
                objectName: io.objectName + "_fit"
                visible: io.ok && io.end.fit === 0
                width: parent.width; wrapMode: Text.WordWrap
                text: io.ok ? "✗ " + io.end.fitText : ""
                color: Theme.bad
                font.pixelSize: 13; font.bold: true
            }
            Text {
                visible: io.ok && io.end.note !== ""
                width: parent.width; wrapMode: Text.WordWrap
                text: io.ok ? io.end.note : ""
                color: Theme.bad; font.pixelSize: 13
            }
            // the format itself ("Ayrıntılar ▸"): made only while open, so a short card does not keep its bindings
            // hidden while closed: Qt 5's Loader keeps the implicit height of the item it no longer has, and the closed end
            // kept the room of the open one (seen in the pictures of 20.12)
            Loader {
                active: io.open
                visible: io.open
                width: parent.width
                sourceComponent: Component {
                    Column {
                        width: io.cw
                        spacing: 2
                        // Kimden / Kime: the blocks of this end, a click opens that card (on the closed card of before:
                        // its first line)
                        Flow {
                            width: parent.width
                            spacing: 5
                            Text {
                                text: io.ok && io.end.side === "input" ? "Kimden:" : "Kime:"
                                color: Theme.textMuted; font.pixelSize: 13
                                height: 22; verticalAlignment: Text.AlignVCenter
                            }
                            Repeater {
                                model: io.peerCount
                                PeerChip { peer: io.ok && io.end.peers[index] ? io.end.peers[index] : ({}); baseName: io.objectName }
                            }
                            Text {
                                visible: io.peerCount === 0
                                text: io.ok && io.end.side === "input" ? "— (dışarıdan: hiçbir blok vermez)" : "— (kataloglardaki hiçbir blok almıyor)"
                                color: Theme.textMuted; font.pixelSize: 13
                                height: 22; verticalAlignment: Text.AlignVCenter
                            }
                        }
                        Text {
                            visible: io.labelled && io.end.linkReal !== ""
                            width: parent.width; wrapMode: Text.WordWrap
                            text: io.labelled ? "Simde: " + io.end.link + "\nGerçek uçuşta: " + io.end.linkReal : ""
                            color: Theme.textSecondary; font.pixelSize: 13
                        }
                        Text { width: parent.width; wrapMode: Text.WordWrap; text: io.ok ? io.end.kind + ": " + io.end.text : ""; color: Theme.textSecondary; font.pixelSize: 13 }
                        Text {
                            visible: io.ok && io.end.freshTip !== ""
                            width: parent.width; wrapMode: Text.WordWrap
                            text: io.ok ? io.end.freshTip : ""
                            color: Theme.textMuted; font.pixelSize: 13
                        }
                        Repeater {
                            model: io.peerCount
                            Text {
                                readonly property var peer: io.ok && io.end.peers[index] ? io.end.peers[index] : ({})
                                readonly property string extra: [peer.when ? (peer.when.indexOf("yalnız") === 0 ? peer.when : "yalnız " + peer.when)
                                                                           : "", peer.via || ""].filter(function (x) { return x !== "" }).join(" · ")
                                visible: extra !== ""
                                width: io.cw; wrapMode: Text.WordWrap
                                text: "↳ " + (peer.name || "") + ": " + extra
                                color: Theme.textMuted; font.pixelSize: 13
                            }
                        }
                        Text {
                            visible: io.ok && io.end.carrier !== ""
                            width: parent.width; wrapMode: Text.WordWrap
                            text: io.ok ? "Taşıyan: " + io.end.carrier : ""
                            color: Theme.textSecondary; font.pixelSize: 13
                        }
                        Text {
                            visible: io.ok && io.end.formatFrom !== undefined
                            width: parent.width; wrapMode: Text.WordWrap
                            text: io.ok && io.end.formatFrom !== undefined ? "Biçim: " + io.end.formatFromName + " bloğunun çıktısı (okun biçimi onu üreten blokta yazılı)" : ""
                            color: Theme.textMuted; font.pixelSize: 13
                        }
                        Row {
                            visible: io.fieldCount > 0
                            spacing: 6
                            Text { width: io.cw * 0.22; text: "alan"; color: Theme.textMuted; font.pixelSize: 13 }
                            Text { width: io.cw * 0.13; text: "birim"; color: Theme.textMuted; font.pixelSize: 13 }
                            Text { width: io.cw * 0.25; text: "son değer"; color: Theme.textMuted; font.pixelSize: 13 }
                            Text { width: io.cw * 0.40 - 18; text: "anlamı"; color: Theme.textMuted; font.pixelSize: 13 }
                        }
                        Repeater {
                            model: io.fieldCount
                            Row {
                                readonly property var f: io.ok && io.end.fields[index] ? io.end.fields[index] : ({})
                                spacing: 6
                                Text { width: io.cw * 0.22; wrapMode: Text.WrapAnywhere; text: parent.f.name || ""; color: Theme.textPrimary; font.pixelSize: 13 }
                                Text { width: io.cw * 0.13; wrapMode: Text.WrapAnywhere; text: parent.f.unit || ""; color: Theme.textSecondary; font.pixelSize: 13 }
                                Text {
                                    width: io.cw * 0.25; wrapMode: Text.WrapAnywhere
                                    text: parent.f.value === undefined || parent.f.value === "" ? "—" : parent.f.value
                                    color: parent.f.inMessage === false ? Theme.textMuted : parent.f.value === "yok (beklenen alan gelmedi)" ? Theme.bad : Theme.textPrimary
                                    font.pixelSize: 13; font.bold: parent.f.inMessage !== false && parent.f.value !== ""
                                }
                                Text { width: io.cw * 0.40 - 18; wrapMode: Text.WordWrap; text: parent.f.what || ""; color: Theme.textMuted; font.pixelSize: 13 }
                            }
                        }
                        Text {
                            objectName: io.objectName + "_live"
                            visible: io.ok && io.end.liveText !== "" && !p.replayOther
                            width: parent.width; wrapMode: Text.WordWrap
                            text: io.ok ? io.end.liveText : ""
                            color: io.ok && io.end.hasValue ? Theme.textPrimary : Theme.textMuted; font.pixelSize: 13
                        }
                        Text {
                            visible: io.flow !== ""
                            width: parent.width; wrapMode: Text.WordWrap
                            text: "Kısaca: " + io.flow
                            color: Theme.textSecondary; font.pixelSize: 13
                        }
                        Text {
                            visible: io.ok && io.end.rule !== ""
                            width: parent.width; wrapMode: Text.WordWrap
                            text: io.ok ? "Denetim: " + io.end.rule : ""
                            color: Theme.textMuted; font.pixelSize: 13
                        }
                    }
                }
            }
        }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.implicitHeight + 10
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: flick.contentHeight > flick.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }

        Column {
            id: column
            objectName: "block_column"
            width: flick.width - 12
            spacing: 2

            Text {
                visible: p.lockedNow
                width: column.width
                wrapMode: Text.WordWrap
                text: "Motorlar çalışıyor ya da durumu bilinmiyor: değişiklik yapılmaz (yalnız izleme)."
                color: Theme.warn
                font.bold: true
                font.pixelSize: 13
            }
            Line { visible: p.hasCard; text: p.hasCard ? p.card.what : ""; color: Theme.textSecondary }
            Text {
                objectName: "block_no_card"
                visible: !p.hasCard
                width: column.width
                wrapMode: Text.WordWrap
                text: "Katalog kartı yok (" + (catalog.problems.length > 0 ? catalog.problems[0] : "yükleniyor")
                      + "): yalnız canlı değerler. Kartlar Vision config/bloklar ve Autopilot tez/sim/bloklar'dan okunur (Ayarlar → Vision klasörü)."
                color: Theme.textMuted
                font.pixelSize: 13
            }

            // what goes in and what comes out, at the top of the card; "Ayrıntılar ▸" opens the rest
            Item {
                width: column.width
                height: ioHeading.implicitHeight
                Heading { id: ioHeading; objectName: "io_heading"; text: p.ioHeadingText }
                Text {
                    objectName: "io_toggle"
                    anchors { right: parent.right; bottom: parent.bottom; bottomMargin: 2 }
                    text: p.ioOpen ? "Ayrıntılar ▾" : "Ayrıntılar ▸"
                    color: ioToggleArea.containsMouse ? Theme.textPrimary : Theme.accent
                    font.pixelSize: 13
                    MouseArea { id: ioToggleArea; anchors.fill: parent; anchors.margins: -4; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: p.ioOpen = !p.ioOpen }
                }
            }
            IoEnd { objectName: "io_input"; end: p.inputEnd; flow: p.flowPart("Giren: ") }
            // The follow mode refuses the direction: said closed too, the input's lamp stays green
            Line {
                objectName: "follow_reject"
                visible: p.moduleSteps && p.rejectShown !== ""
                text: "✗ AF_LOS reddediliyor: " + p.rejectShown
                color: Theme.bad
                font.bold: true
            }
            Item { width: 1; height: 2 }
            // the frame that went in and what the model saw (its input size, scale and grey band from the model
            // card, m08), twice a second; the frame is the one the boxes belong to while frame matching is on
            property int previewTick: 0
            Timer { interval: 500; repeat: true; running: p.visible && p.ioOpen && p.slot === "algilayici" && vision.live; onTriggered: column.previewTick++ }
            Row {
                visible: p.ioOpen && p.slot === "algilayici" && vision.live
                spacing: 8
                readonly property real w: (column.width - 8) / 2
                readonly property var model: p.info.model || null
                Column {
                    spacing: 2
                    Text { text: "Giren: bu kare"; color: Theme.textMuted; font.pixelSize: 13 }
                    Image {
                        objectName: "block_preview_in"
                        width: parent.parent.w; height: width * 9 / 16
                        fillMode: Image.PreserveAspectFit
                        cache: false
                        asynchronous: false
                        source: "image://kamera/" + column.previewTick
                    }
                }
                Column {
                    spacing: 2
                    readonly property var input: parent.model && parent.model.input ? parent.model.input : null   // [height, width]
                    Text {
                        // the scale is under the picture: with it the line does not fit the narrowest window
                        width: parent.parent.w; elide: Text.ElideRight
                        text: parent.input ? "Modelin gördüğü: " + parent.input[1] + " × " + parent.input[0] : "Modelin gördüğü: giriş yok"
                        color: Theme.textMuted; font.pixelSize: 13
                    }
                    Rectangle {
                        id: modelView
                        objectName: "block_preview_model"
                        readonly property var input: parent.input
                        readonly property real k: input ? parent.parent.w / input[1] : 1        // model px -> preview px
                        width: parent.parent.w
                        height: input ? input[0] * k : width * 9 / 16
                        color: "#727272"                                                     // the network's grey band
                        clip: true
                        Image {
                            visible: modelView.input !== null
                            readonly property var m: p.info.model || ({})
                            x: m.offset ? m.offset[0] * modelView.k : 0
                            y: m.offset ? m.offset[1] * modelView.k : 0
                            width: p.root.frameW * (m.scale || 0) * modelView.k
                            height: p.root.frameH * (m.scale || 0) * modelView.k
                            cache: false
                            source: "image://kamera/" + column.previewTick
                        }
                        Repeater {
                            model: p.ioOpen && modelView.input ? vision.boxes : []
                            Rectangle {
                                readonly property var m: p.info.model || ({})
                                readonly property rect r: geometry.toModelInput(modelData, m.scale || 0, m.offset ? m.offset[0] : 0, m.offset ? m.offset[1] : 0)
                                x: r.x * modelView.k; y: r.y * modelView.k; width: r.width * modelView.k; height: r.height * modelView.k
                                color: "transparent"; border.width: 1.5; border.color: "#ffd34d"
                            }
                        }
                    }
                    Text {
                        visible: parent.input !== null
                        text: visible ? "ölçek " + Theme.num(parent.parent.model.scale, 3) : ""
                        color: Theme.textMuted; font.pixelSize: 13
                    }
                }
            }
            Item { width: 1; height: 2 }
            IoEnd { objectName: "io_output"; end: p.outputEnd; flow: p.flowPart("Çıkan: ") }
            Line {
                objectName: "io_why"
                visible: p.ends.length > 0 && p.ioOpen
                topPadding: 2
                text: "Bloğun kodu değişebilir. Girdisi ve çıktısı bu biçimde kalırsa komşu bloklar etkilenmez."
                color: Theme.textSecondary
                font.italic: true
                font.pixelSize: 13
            }
            // without a catalogue (or before it is read): the old line
            Line {
                objectName: "block_flow"
                text: p.simSide || p.px4Side || vision.live ? p.root.blockFlow : "Giren: —\nÇıkan: — (zincirden durum gelmiyor)"
                visible: p.ends.length === 0 && (!p.px4Side || p.bridgeNow)
            }
            // Rota (spec 13): the route's lines from m06's route check (sim_rota --denetle; no sim needed), the line
            // the person walks highlighted (the plugin's Rota message: output.line), errors and warnings by line number
            Column {
                id: routeLines
                objectName: "route_lines"
                visible: p.slot === "rota"
                width: column.width
                spacing: 1
                readonly property var msg: p.slot === "rota" && !p.replayOther ? simBlocks.messageOf("rota") : ({})
                readonly property var out: msg.output || ({})
                // the route to check: an own file by its full path (the message's name), else the route's name
                readonly property string wanted: msg.option === "dosya" && msg.name ? msg.name.replace("~", appInfo.home)
                                                 : p.replayOther ? "" : out.route ? out.route : scene.route
                readonly property var res: setupCheck.route === wanted ? setupCheck.routeResult : ({})
                onWantedChanged: if (visible && wanted !== "" && setupCheck.route !== wanted) setupCheck.checkRoute(settings.autopilotDir, wanted)
                onVisibleChanged: if (visible && wanted !== "" && setupCheck.route !== wanted) setupCheck.checkRoute(settings.autopilotDir, wanted)
                Heading { text: "ROTANIN SATIRLARI" + (routeLines.res.route ? " · " + routeLines.res.route + (routeLines.res.own ? " (kendi dosyan)" : "") : "") }
                Line {
                    visible: routeLines.wanted === ""
                    text: p.replayOther ? "kayıttan oynatma: simin rotası gösterilmez" : "rota yok: insan bir rota yürümüyor (Uçuş → Rota'dan başlat)"
                    color: Theme.textMuted
                }
                Line { visible: setupCheck.routeRunning && setupCheck.route === routeLines.wanted; text: "denetleniyor (sim_rota --denetle)…"; color: Theme.textMuted }
                Line { visible: setupCheck.routeError !== "" && setupCheck.route === routeLines.wanted; text: setupCheck.routeError; color: Theme.bad }
                Repeater {
                    model: routeLines.res.errors || []
                    Line { text: "HATA satır " + modelData.line + ": " + modelData.text; color: Theme.bad }
                }
                Repeater {
                    model: routeLines.res.warnings || []
                    Line { text: "uyarı satır " + modelData.line + ": " + modelData.text; color: Theme.warn }
                }
                Repeater {
                    model: routeLines.res.jobs || []
                    Rectangle {
                        readonly property bool now: routeLines.out.line === modelData.line
                        width: column.width
                        height: 18
                        color: now ? Theme.accentDark : "transparent"
                        Text {
                            x: 4
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - 8
                            elide: Text.ElideRight
                            text: (parent.now ? "▶ " : "  ") + String(modelData.line).padStart(3, " ") + "  " + modelData.text + "   [" + modelData.section + "]"
                            color: parent.now ? "white" : Theme.textSecondary
                            font.family: Theme.monoFont
                            font.pixelSize: 13
                        }
                    }
                }
                Line {
                    visible: routeLines.res.jobs !== undefined
                    text: (routeLines.res.jobs || []).length + " iş · " + (routeLines.res.sections || []).length + " bölüm · "
                          + Theme.num(routeLines.res.length_m || 0, 0) + " m · beklenen süre " + Math.floor((routeLines.res.duration_s || 0) / 60) + " dk "
                          + Math.round((routeLines.res.duration_s || 0) % 60) + " sn"
                    color: Theme.textMuted
                }
                Line {
                    visible: routeLines.msg.status === "warning" && routeLines.msg.reason
                    text: "Son rota isteği reddedildi: " + (routeLines.msg.reason || "")
                    color: Theme.warn
                }
            }
            // Kayıt: the record's files, how long, how fast, and its warnings (m06 Adım 51)
            Column {
                objectName: "record_files"
                visible: p.slot === "kayit" && p.info.output !== undefined && p.info.output !== null
                width: column.width
                spacing: 1
                readonly property var out: p.info.output || ({})
                Heading { text: "DOSYALAR (" + (parent.out.recording ? "kayıt sürüyor" : "kayıt bitti") + ")" }
                Repeater {
                    model: p.recordFiles.length
                    Text {
                        readonly property var f: p.recordFiles[index] || ({})
                        text: (f.present ? "✓ " : "— ") + f.name + (f.present ? " · " + Theme.num(f.mb, 2) + " MB" : " · yok")
                        color: f.present ? Theme.textPrimary : Theme.textMuted
                        font.pixelSize: 13
                        font.family: Theme.monoFont
                    }
                }
                Line {
                    text: "süre " + (parent.out.duration_s !== undefined && parent.out.duration_s !== null ? simBlocks.clockTextOf(parent.out.duration_s) : "—")
                          + " (sim saatiyle) · gerçek saatle " + (parent.out.wall_s !== undefined && parent.out.wall_s !== null ? simBlocks.clockTextOf(parent.out.wall_s) : "—")
                          + " · RTF " + (parent.out.rtf !== undefined && parent.out.rtf !== null ? Theme.num(parent.out.rtf, 2) : "—")
                          + " · video " + (parent.out.video || "—")
                    color: Theme.textSecondary
                }
                Line {
                    // where it really is: an Autopilot from before 23.12.2026 writes under ~/auto_follow_kayitlar
                    text: settings.shortPath(records.trial(parent.out.folder || "").folder || records.root + "/" + (parent.out.folder || "")) + "/"
                    color: Theme.textMuted
                    font.pixelSize: 13
                }
                Repeater {
                    model: p.recordWarnings.length
                    Line { objectName: "record_warning_" + index; text: "⚠ " + p.recordWarnings[index]; color: Theme.warn }
                }
            }
            // Kamera: the stream GstCameraSystem sends to QGC and the record keeps (design §6, m06 Adım 53q; spec 14c)
            Column {
                objectName: "camera_stream"
                // information only: in Ayrıntılar (the plain card)
                visible: p.ioOpen && p.slot === "kare_kaynagi" && p.root.streamLines.length > 0
                width: column.width
                spacing: 1
                Heading { text: "YAYIN (QGC'ye giden ve kayda giren görüntü; yalnız bilgi)" }
                Repeater {
                    model: p.root.streamLines.length
                    Line {
                        objectName: "stream_line_" + index
                        text: p.root.streamLines[index] || ""
                        color: index === 0 ? Theme.textPrimary : Theme.textSecondary
                    }
                }
            }
            // where Takip modu's and Dron's live values come from (design §5.6): the bridge in the sim, QGC otherwise
            Text {
                objectName: "px4_source"
                // "canlı …" is information only: in Ayrıntılar; stopped, not live or a playback is always said
                visible: p.px4Side && (p.ioOpen || !p.bridgeNow || p.bridgeStopped || p.listenerOnly || p.replayPx4)
                width: column.width
                wrapMode: Text.WordWrap
                font.pixelSize: 13
                color: p.replayPx4 ? Theme.accent : p.bridgeNow && !p.listenerOnly && !p.bridgeStopped ? Theme.good : Theme.warn
                text: p.px4SourceText
            }
            // a playback: that moment of the recorded flight; the follow mode's inside is in the ULog (PlotJuggler
            // opens it)
            Column {
                objectName: "replay_record"
                visible: p.replayPx4
                width: column.width
                spacing: 1
                readonly property var v: p.root.replayValues
                function n(x, d, unit) { return x === undefined || x === null ? "—" : Theme.num(x, d) + unit }
                Heading { text: "O UÇUŞUN KAYDI · sim " + Theme.num(p.root.replay ? p.root.replay.t || 0 : 0, 1) + " sn" }
                Line { text: p.slot === "takip_modu" ? "uçuş modu: " + (parent.v.mode || "—") + (parent.v.section ? " · bölüm " + parent.v.section : "")
                                                     : "hız " + parent.n(parent.v.speed, 1, " m/s") + " · eğim " + parent.n(parent.v.tiltDeg, 0, "°") }
                Line { text: "insana uzaklık " + parent.n(parent.v.range, 1, " m") + " · görünen pay "
                             + (parent.v.visible === undefined || parent.v.visible === null ? "—" : "%" + Math.round(parent.v.visible * 100)) }
                // a missing file of the trial also after it was read, as the time line says
                Line { visible: !timeline.ready || timeline.problem !== ""
                       text: timeline.ready ? "denemede eksik: " + timeline.problem : "deneme okunuyor…"
                       color: timeline.ready ? Theme.warn : Theme.textMuted }
                Row {
                    spacing: 8
                    topPadding: 4
                    Text { objectName: "replay_ulog_name"; anchors.verticalCenter: parent.verticalCenter
                           text: "iç durum (auto_follow_status): " + p.root.ulogNow.name + "'de"
                           color: Theme.textSecondary; font.pixelSize: 13 }
                    AfButton { objectName: "replay_ulog"; text: "PlotJuggler'da aç"; fontSize: 13; implicitHeight: 24
                               onClicked: p.root.openUlog(p.root.replayFolder) }
                }
                Line { visible: p.root.ulogNow.count > 1; color: Theme.textMuted
                       text: p.root.ulogNow.known ? "bu anın ULog'u (denemede " + p.root.ulogNow.count + " ULog var: PX4'ün kaydedicisi yeniden başladı)"
                                                  : "denemede " + p.root.ulogNow.count + " ULog var; olaylar.txt hangisinin bu an olduğunu söylemiyor: ilki açılır" }
            }
            Line {
                visible: p.px4Side && !p.bridgeNow && !p.replayPx4 && (p.slot === "takip_modu" || p.ioOpen)
                text: p.slot === "takip_modu"
                      ? "uçuş modu: " + (mavlink.connected ? mavlink.flightMode : "—")
                      : "eğim " + Theme.num(root.tiltDeg, 1) + "° · Altitude " + (mavlink.connected && mavlink.qgc.altitude && mavlink.qgc.altitude.has ? Theme.num(mavlink.altitude, 1) + " m" : "—") + " · yer hızı " + Theme.num(mavlink.groundSpeed, 1) + " m/s"
            }
            // Dron: wanted ↔ measured speed, tilt, rate (the bridge's "dron")
            Repeater {
                model: p.droneLines.length
                Line { objectName: "drone_line_" + index; text: p.droneLines[index] || "" }
            }

            // Takip modu: the mode (AUTO FOLLOW and Hold with px4-commander, Follow Target through the PX4 bridge)
            Flow {
                objectName: "follow_mode_row"
                visible: p.slot === "takip_modu" && !p.replayPx4
                width: column.width
                spacing: 6
                topPadding: 4
                Text { text: "Mod:"; color: Theme.textMuted; font.pixelSize: 13; height: 24; verticalAlignment: Text.AlignVCenter }
                Repeater {
                    model: [{ name: "AUTO FOLLOW", label: "AUTO FOLLOW", option: "auto_follow" },
                            { name: "Follow Target", label: "Follow Target (PX4)", option: "follow_target" }, { name: "Hold", label: "Hold", option: "hold" }]
                    AfButton {
                        objectName: "follow_mode_" + index
                        text: modelData.label
                        fontSize: 13
                        implicitHeight: 24
                        chosen: mavlink.flightMode === modelData.name
                        enabled: p.root.sim && mavlink.connected && !p.lockedNow && mavlink.flightMode !== modelData.name
                                 && (modelData.name !== "Follow Target" || bridge.live)
                                 && (modelData.name !== "AUTO FOLLOW" || (mavlink.modes.length >= 0 && mavlink.hasMode("AUTO FOLLOW") && mavlink.isFirstExternalMode("AUTO FOLLOW")))
                        readonly property var option: p.hasCard ? (p.card.options || []).filter(function (o) { return o.option === modelData.option })[0] : undefined
                        tip: (option ? option.name + (option.owner ? " · " + option.owner : "") + (option.item ? " · " + option.item : "") + "\n" : "")
                             + (modelData.name === "Follow Target" ? "PX4 köprüsünün istek kanalından (MAV_CMD_DO_SET_MODE 1, 4, 8)"
                                                                   : "px4-commander ile (pxh>'teki commander mode)")
                        onClicked: p.root.askMode(modelData.name)
                    }
                }
                Text {
                    visible: !p.root.sim || bridge.answer !== ""
                    height: 24
                    verticalAlignment: Text.AlignVCenter
                    text: !p.root.sim ? "gerçek uçuşta mod QGC'den seçilir" : "Follow Target: " + bridge.answer
                    color: Theme.textMuted
                    font.pixelSize: 13
                }
            }

            // Takip modu: the four steps of the follow mode's code, with the values of its auto_follow_status (design
            // §4.9)
            Heading { visible: p.ioOpen && p.moduleSteps; text: "İÇİNDE NE OLUYOR (takip modülünün adımları)" }
            // Follow Target flies: PX4's own mode, its estimator and status (kilitli PX4; the follow mode waits)
            Heading {
                visible: p.ioOpen && p.flying === "follow_target"
                width: column.width
                wrapMode: Text.WordWrap
                text: "İÇİNDE NE OLUYOR (PX4'ün Follow Target'ı; kodu kilitli, değerler PX4'ün konularından)"
            }
            Rectangle {
                objectName: "follow_target_box"
                visible: p.ioOpen && p.flying === "follow_target"
                width: column.width
                height: ftColumn.implicitHeight + 10
                radius: 3
                color: "#2b2b2b"
                border.color: "#3a3a3a"
                Column {
                    id: ftColumn
                    x: 6; y: 5
                    width: parent.width - 12
                    spacing: 1
                    Repeater {
                        model: p.followTargetLines.length
                        Text {
                            objectName: "follow_target_line_" + index
                            width: ftColumn.width; wrapMode: Text.WordWrap
                            text: p.followTargetLines[index] || ""; color: Theme.textSecondary; font.pixelSize: 13
                        }
                    }
                    Text {
                        width: ftColumn.width; wrapMode: Text.WordWrap
                        text: "AUTO FOLLOW açık değil: aşağıdaki durum makinesi onun bekleyişi."
                        color: Theme.textMuted; font.pixelSize: 13
                    }
                }
            }
            Line {
                visible: p.flying === "hold"
                text: "Hold (PX4'ün kendi modu): dron yerinde bekler; AUTO FOLLOW açık değil."
                color: Theme.textSecondary
            }
            Grid {
                objectName: "follow_steps"
                visible: p.ioOpen && p.moduleSteps
                columns: 2
                spacing: 6
                Repeater {
                    model: p.followSteps.length
                    Rectangle {
                        id: stepBox
                        readonly property var d: p.followSteps[index] || ({ lines: [] })
                        objectName: "follow_step_" + d.key
                        width: (column.width - 6) / 2
                        height: stepColumn.implicitHeight + 10
                        radius: 3
                        color: "#2b2b2b"
                        border.color: d.level === 0 ? "#3a3a3a" : Theme.levelColor(d.level)
                        Column {
                            id: stepColumn
                            x: 6; y: 5
                            width: parent.width - 12
                            spacing: 1
                            Text { text: stepBox.d.title || ""; color: Theme.textMuted; font.pixelSize: 13 }
                            Text { text: stepBox.d.head || ""; color: Theme.textPrimary; font.pixelSize: 13; font.bold: true }
                            Repeater {
                                model: stepBox.d.lines ? stepBox.d.lines.length : 0
                                Text { width: stepColumn.width; wrapMode: Text.WordWrap; text: stepBox.d.lines[index] || ""; color: Theme.textSecondary; font.pixelSize: 13 }
                            }
                        }
                    }
                }
            }

            // Takip modu: the state machine (the mode's names) and how often each change happened. While Follow Target
            // flies it only waits: in Ayrıntılar, under the line that says so
            Column {
                id: machine
                objectName: "follow_states"
                visible: p.slot === "takip_modu" && p.root.sim && !p.replayPx4 && (p.ioOpen || p.flying !== "follow_target")
                width: column.width
                spacing: 3
                readonly property int now: p.follow && p.follow.state_machine ? p.follow.state_machine.state : -1
                readonly property var machine: p.follow && p.follow.state_machine ? p.follow.state_machine : ({})
                Heading { text: "DURUM MAKİNESİ (kenarı renkli: şimdiki)" }
                Row {
                    spacing: 2
                    Repeater {
                        model: [0, 1, 2, 3]
                        Row {
                            spacing: 2
                            Rectangle {
                                objectName: "follow_state_" + modelData
                                width: (column.width - 3 * 16 - 6) / 4
                                height: 26
                                radius: 3
                                color: "#2b2b2b"
                                border.width: machine.now === modelData ? 2 : 1
                                border.color: machine.now === modelData ? p.stateColor(modelData) : "#474747"
                                Text {
                                    anchors.centerIn: parent
                                    text: bridge.stateTextOf(modelData)
                                    color: Theme.textPrimary
                                    font.pixelSize: 13
                                    font.bold: machine.now === modelData
                                }
                            }
                            Text { visible: modelData < 3; text: "→"; color: Theme.textMuted; font.pixelSize: 13; width: 14; y: 4 }
                        }
                    }
                }
                Text {
                    objectName: "follow_transitions"
                    visible: p.ioOpen
                    width: column.width
                    wrapMode: Text.WordWrap
                    font.pixelSize: 13
                    color: Theme.textSecondary
                    text: "bu açılışta: mod seçildi " + p.count("0>1") + " · yön yok (TAKİP→KAYIP_BEKLE) " + p.count("1>2")
                          + " · yön döndü " + p.count("2>1") + " · Hold isteği " + p.count("2>3")
                          + " · mod bırakıldı " + (p.count("1>0") + p.count("2>0") + p.count("3>0"))
                }
                Text {
                    visible: p.ioOpen
                    width: column.width
                    wrapMode: Text.WordWrap
                    font.pixelSize: 13
                    color: Theme.textMuted
                    text: p.follow ? "son geçerli yönden beri " + p.show(parent.machine.time_since_valid) + " sn · kayıp sayacı "
                                     + p.show(parent.machine.lost_time) + " sn (AF_LOST_T'ye doğru) · Hold isteği " + p.show(parent.machine.hold_request_count)
                                   : "durum: PX4 köprüsü çalışınca"
                }
            }

            // Takip modu and Dron: the last 10 s of the speed request and the tilt (each sample of auto_follow_status)
            Column {
                visible: p.ioOpen && p.px4Side && p.root.sim && !p.replayPx4
                width: column.width
                spacing: 2
                Heading {
                    width: column.width
                    wrapMode: Text.WordWrap
                    text: "SON 10 SN: hız isteği (turuncu, m/s) · eğim (beyaz, °) · bant: KAYIP_BEKLE / HOLD isteği"
                }
                Canvas {
                    id: graph
                    objectName: "follow_graph"
                    width: column.width
                    height: 62
                    renderStrategy: Canvas.Cooperative
                    readonly property var data: p.root.followSeries
                    onDataChanged: if (visible) requestPaint()
                    onPaint: {
                        var c = getContext("2d")
                        c.reset()
                        var w = width, h = height, top = 6, bottom = h - 16
                        c.fillStyle = "#1e1e1e"; c.fillRect(0, 0, w, h)
                        var d = data || ({}), t = d.t || [], sp = d.speed || [], ti = d.tilt || [], st = d.state || []
                        function x(s) { return (s + 10) / 10 * (w - 60) + 30 }
                        var spMax = 5, tiMax = 30, i
                        for (i = 0; i < t.length; i++) {
                            if (sp[i] !== null && sp[i] > spMax) spMax = Math.ceil(sp[i])
                            if (ti[i] !== null && ti[i] > tiMax) tiMax = Math.ceil(ti[i] / 10) * 10
                        }
                        // the lost / hold stretches as bands
                        for (i = 0; i + 1 < t.length; i++) {
                            if (st[i] === 2 || st[i] === 3) {
                                c.fillStyle = st[i] === 2 ? "rgba(222,133,0,0.35)" : "rgba(243,40,54,0.35)"
                                c.fillRect(x(t[i]), top, Math.max(1, x(t[i + 1]) - x(t[i])), bottom - top)
                            }
                        }
                        c.strokeStyle = "#3a3a3a"; c.lineWidth = 1
                        c.beginPath(); c.moveTo(30, bottom); c.lineTo(w - 30, bottom); c.stroke()
                        function line(values, max, colour) {
                            c.strokeStyle = colour; c.lineWidth = 1.5; c.beginPath()
                            var started = false
                            for (var k = 0; k < t.length; k++) {
                                if (values[k] === null || values[k] === undefined) { started = false; continue }
                                var y = bottom - Math.max(0, Math.min(1, values[k] / max)) * (bottom - top)
                                if (!started) { c.moveTo(x(t[k]), y); started = true } else c.lineTo(x(t[k]), y)
                            }
                            c.stroke()
                        }
                        line(ti, tiMax, "#e6e6e6")
                        line(sp, spMax, "#e8833a")
                        c.font = "13px Ubuntu"
                        c.fillStyle = "#e8833a"; c.fillText(spMax + " m/s", 0, top + 8)
                        c.fillStyle = "#e6e6e6"; c.fillText(tiMax + "°", w - 26, top + 8)
                        c.fillStyle = "#8c8c8c"; c.fillText("-10 sn", 22, h - 3); c.fillText("şimdi", w - 54, h - 3)
                        if (t.length === 0) { c.fillStyle = "#8c8c8c"; c.fillText("veri yok: PX4 köprüsünün mesajı gelince çizilir", 40, h / 2) }
                    }
                }
            }

            // Takip modu: its options are the mode buttons above; the list (owner, item) is in Ayrıntılar
            readonly property bool optionsShown: p.ioOpen || p.slot !== "takip_modu"
            Heading { visible: column.optionsShown; text: "SEÇENEKLER" }
            Repeater {
                model: !column.optionsShown ? [] : p.hasCard ? p.card.options || [] : []
                Line {
                    readonly property bool current: modelData.option === p.currentOption
                    // one's own .py file is plugged in the new block box, in Ayrıntılar: a click goes there (review of
                    // 21.12, O1)
                    readonly property bool plug: modelData.option === "dosya" && p.newBlockSlot
                    objectName: "option_" + modelData.option
                    text: (current ? "● " : "○ ") + modelData.name + (plug ? " · tak ▸" : "") + (modelData.only === "sim" ? " (yalnız sim)" : "")
                          + (modelData.owner ? " · " + modelData.owner : "") + (modelData.item ? " · " + modelData.item : "")
                    color: plug ? (plugArea.containsMouse ? Theme.textPrimary : Theme.accent) : current ? Theme.textPrimary : Theme.textSecondary
                    font.bold: current
                    MouseArea {
                        id: plugArea
                        anchors.fill: parent
                        visible: parent.plug
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: p.openNewBlock()
                    }
                }
            }
            Line {
                visible: !p.hasCard
                text: p.box ? "● " + (p.box.optionText || p.box.option || "—") : "—"
            }
            // Yeni blok (spec 12): start from the template or one's own .py file; its card is read without running it,
            // "Tak" sends it to the chain (tested there: the old block runs on until the answer; refused: red, the reason)
            // In Ayrıntılar (the plain card), but a chosen file, its answer, a refused template and a running file's
            // settings always show
            NewBlockBox {
                id: newBlockBox
                objectName: "new_block"
                visible: p.newBlockSlot
                         && (p.ioOpen || newBlockBox.path !== "" || newBlockBox.runningFile !== null || newBlockBox.work.state === "refused")
                width: column.width
                root: p.root
                slot: p.slot
                info: p.info
                locked: p.lockedNow
            }
            // Karşılaştır (spec 8b): A = the running option, B = another; recorded or live. In Ayrıntılar, but one that runs
            // and its result always show
            CompareBox {
                id: compareBox
                objectName: "compare_box"
                visible: p.compareSlot && (p.ioOpen || compareBox.mine || compareBox.hasResult)
                width: column.width
                root: p.root
                slot: p.slot
                currentOption: p.currentOption
                card: p.card
            }
            Text {
                objectName: "swap_line"
                visible: p.ioOpen
                width: column.width
                wrapMode: Text.WordWrap
                text: "Değiştirince: " + p.swapText(p.hasCard ? p.card.swap : "")
                      + (p.simSide ? " · seçenek betiğin kısa komutuyla değişir (Yardım: F1)"
                         : p.slot === "dron" ? " · PX4 kilitli: yalnız izlenir"
                         : p.slot === "takip_modu" ? " · mod anında (Mod), takip modunun ayarları canlı (AYARLAR → PX4'e yaz), kodu derlemeyle"
                         : " · seçenekler preset'le değişir (Pipeline → Preset ▾)")
                color: Theme.textMuted
                font.pixelSize: 13
            }
            // İnsanı bul: another model file (Ubuntu's file window; the first bytes checked here, the rest by the chain)
            // ... or dropped here from the file manager; the five newest are kept (as file windows remember them)
            Rectangle {
                objectName: "model_drop"
                visible: p.slot === "algilayici"
                width: column.width
                height: modelRow.implicitHeight + 12
                radius: 3
                color: modelDrop.containsDrag ? "#24384a" : "transparent"
                border.color: modelDrop.containsDrag ? Theme.accent : "transparent"
                DropArea {
                    id: modelDrop
                    anchors.fill: parent
                    keys: ["text/uri-list"]
                    onDropped: function (drop) { if (drop.hasUrls && !p.lockedNow) p.root.loadModel(decodeURIComponent(String(drop.urls[0]).replace("file://", ""))) }
                }
                Flow {
                    id: modelRow
                    x: 4; y: 6
                    width: parent.width - 8
                    spacing: 8
                    AfButton {
                        objectName: "model_load"
                        text: "Model yükle…"
                        enabled: !p.lockedNow && vision.live
                        tip: ".onnx ya da .pt (simde); Ubuntu'nun dosya penceresi açılır ya da dosyayı buraya sürükle"
                        onClicked: { p.root.portalPurpose = "model"; portal.chooseFile("Model dosyası seç", "Model (.onnx, .pt)", ["*.onnx", "*.pt"]) }
                    }
                    Text { visible: p.root.recentModels.length > 0; text: "Son kullanılanlar:"; color: Theme.textMuted; font.pixelSize: 13; height: 28; verticalAlignment: Text.AlignVCenter }
                    Repeater {
                        model: p.root.recentModels
                        AfButton {
                            objectName: "model_recent_" + index
                            text: modelData.substring(modelData.lastIndexOf("/") + 1)
                            fontSize: 13; implicitHeight: 24
                            enabled: !p.lockedNow && vision.live
                            tip: modelData
                            onClicked: p.root.loadModel(modelData)
                        }
                    }
                    Text { text: "ya da dosyayı buraya sürükle"; color: Theme.textMuted; font.pixelSize: 13; height: 28; verticalAlignment: Text.AlignVCenter }
                }
            }
            Text {
                objectName: "model_error"
                visible: p.slot === "algilayici" && p.root.modelError !== ""
                width: column.width
                wrapMode: Text.WordWrap
                text: p.root.modelError + " · önceki model çalışmayı sürdürüyor"
                color: Theme.bad
                font.pixelSize: 13
            }
            // the chain refused a model because it cannot tell which of its classes is the person: chosen here, then the
            // model is loaded again with it. A likely name comes chosen; loading always waits for the click
            Rectangle {
                objectName: "model_classes"
                visible: p.slot === "algilayici" && p.root.modelClasses !== null
                width: column.width
                height: classColumn.implicitHeight + 16
                radius: 3
                color: "#2b2a22"
                border.color: Theme.warn
                Column {
                    id: classColumn
                    x: 8; y: 8
                    width: parent.width - 16
                    spacing: 6
                    readonly property var asked: p.root.modelClasses || ({ yol: "", names: [], guess: -1 })
                    Text {
                        width: parent.width
                        wrapMode: Text.WordWrap
                        textFormat: Text.PlainText
                        text: classColumn.asked.yol.substring(classColumn.asked.yol.lastIndexOf("/") + 1) + ": hangi sınıf insan? Dosyada "
                              + classColumn.asked.names.length + " sınıf var, hiçbirinin adı \"person\" değil. Seçene kadar önceki model çalışır."
                        color: Theme.textPrimary
                        font.pixelSize: 13
                    }
                    Row {
                        spacing: 8
                        AfComboBox {
                            id: classBox
                            objectName: "model_class"
                            width: 220
                            model: classColumn.asked.names
                            displayText: currentIndex >= 0 ? currentText : "sınıfı seç"
                            onModelChanged: currentIndex = classColumn.asked.guess
                        }
                        AfButton {
                            objectName: "model_class_load"
                            text: "Bu sınıfla yükle"
                            enabled: classBox.currentIndex >= 0 && !p.lockedNow && vision.live
                            onClicked: p.root.loadModel(classColumn.asked.yol, classBox.currentIndex)
                        }
                        AfButton { objectName: "model_class_cancel"; text: "Vazgeç"; onClicked: p.root.modelClasses = null }
                    }
                }
            }
            // PX4'e gönder: shadow / active mode (spec requirement 7)
            Row {
                visible: p.slot === "gonderici"
                spacing: 8
                topPadding: 4
                AfButton {
                    objectName: "mode_shadow"
                    text: "Shadow mode"
                    chosen: !p.root.chainActive
                    enabled: !p.lockedNow && vision.live && p.root.chainActive
                    tip: "Zincir yönü hesaplar ama PX4'e göndermez"
                    onClicked: p.root.setChainMode(false)
                }
                AfButton {
                    objectName: "mode_active"
                    text: "Active mode"
                    chosen: p.root.chainActive
                    enabled: !p.lockedNow && vision.live && !p.root.chainActive
                    tip: "Zincirin yönü PX4'e gider (14540'ta tek gönderici)"
                    onClicked: p.root.setChainMode(true)
                }
            }
            Text {
                objectName: "chain_answer"
                // the chain's last answer, but not where the card already shows it: in Yeni blok or under the setting it refused
                readonly property bool shownElsewhere: channel.message !== "" && (newBlockBox.visible && newBlockBox.work.mesaj === channel.message
                                                       || confidenceBox.visible && confidenceBox.refusal === channel.message
                                                       || p.settingRefusal === channel.message)
                visible: (p.slot === "gonderici" || p.slot === "algilayici") && !shownElsewhere
                width: column.width
                wrapMode: Text.WordWrap
                text: channel.waiting ? "deneniyor…" : channel.message !== "" ? "zincir: " + channel.message : ""
                color: channel.message === "zincir cevap vermiyor" ? Theme.bad : Theme.textMuted
                font.pixelSize: 13
            }

            Heading { text: "AYARLAR" }
            // İnsanı bul: the confidence threshold, live (m12 requirement 8; at most 5 requests a second)
            Column {
                id: confidenceBox
                objectName: "confidence_box"
                // not where the running option has no threshold (the ground truth box, one's own file without it): the slider would do nothing
                visible: p.slot === "algilayici" && (!vision.live || packetHas || answerFresh && channel.settings.guven !== undefined && channel.settings.guven !== null)
                width: column.width
                spacing: 2
                // what runs is the status packet's setting (fresh in every packet, also after the chain changed); the
                // channel's answer only bridges the moment between letting the slider go and the next packet showing it.
                // A ground truth box has no threshold: the chain says null
                property bool answerFresh: false
                property int askedNumber: -1   // the request sent when the slider was let go
                property string refusal: ""    // why the chain did not take it
                Connections {
                    target: channel
                    function onAnswered(number, ok, message) {
                        confidenceBox.answerFresh = true
                        confidenceAnswer.restart()
                        if (number === confidenceBox.askedNumber) confidenceBox.refusal = ok ? "" : message
                    }
                }
                Timer { id: confidenceAnswer; interval: 1500; onTriggered: confidenceBox.answerFresh = false }
                readonly property bool packetHas: p.info.ayarlar !== undefined && p.info.ayarlar !== null && p.info.ayarlar.guven !== undefined
                                                  && p.info.ayarlar.guven !== null
                readonly property real current: answerFresh && channel.settings.guven !== undefined && channel.settings.guven !== null ? channel.settings.guven
                                              : packetHas ? p.info.ayarlar.guven : 0.25
                Text {
                    text: "Confidence eşiği: " + Theme.num(confidence.value, 2) + " · canlı: hemen uygulanır"
                    color: Theme.textPrimary
                    font.pixelSize: 13
                }
                AfSlider {
                    id: confidence
                    objectName: "confidence_slider"
                    width: parent.width
                    from: 0.05; to: 0.95; stepSize: 0.05
                    enabled: !p.lockedNow && vision.live
                    Binding on value { value: confidenceBox.current; when: !confidence.pressed; restoreMode: Binding.RestoreNone } // what the chain runs
                    onMoved: channel.setLive("guven", value)
                    onPressedChanged: if (!pressed) { confidenceBox.refusal = ""; confidenceBox.askedNumber = channel.commit("guven", value) }
                }
                Text {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: !vision.live ? "zincir çalışmıyor: eşik değiştirilemez"
                          : confidenceBox.refusal !== "" ? "zincir: " + confidenceBox.refusal : ""   // a success is seen in the value
                    visible: text !== ""
                    color: vision.live ? Theme.bad : Theme.textMuted
                    font.pixelSize: 13
                }
            }
            Repeater {
                model: p.settingKeys
                Column {
                    width: column.width
                    id: settingRow
                    readonly property var def: p.hasCard && p.card.ayarlar ? p.card.ayarlar[modelData] : undefined
                    property bool open: false
                    // the chain's own live settings (vision_ayar gecikme, her, gorunen): a slider, its limits the card's
                    readonly property bool slides: ["gecikme_ms", "her", "gorunen_esigi"].indexOf(modelData) >= 0 && def !== undefined
                                                   && def.swap === "live" && typeof runs === "number"
                    readonly property var runs: p.info.ayarlar ? p.info.ayarlar[modelData] : undefined
                    // let go: what was asked stays shown until a packet tells it, or 1.5 s (refused: back to what runs)
                    property var asked: undefined
                    onRunsChanged: if (asked !== undefined && Math.abs(runs - asked) < 1e-6) asked = undefined
                    Timer { id: askedTimer; interval: 1500; onTriggered: settingRow.asked = undefined }
                    property int askedNumber: -1   // the request sent when the slider was let go
                    property string refusal: ""   // why the chain did not take it ("" once another one is asked)
                    onRefusalChanged: p.settingRefusal = refusal
                    Component.onDestruction: p.settingRefusal = ""
                    Connections {
                        target: channel
                        function onAnswered(number, ok, message) {
                            if (number !== settingRow.askedNumber) return
                            settingRow.refusal = ok ? "" : message
                            if (!ok) settingRow.asked = undefined
                        }
                    }
                    Line {
                        objectName: "setting_" + modelData
                        text: (parent.def ? parent.def.name : pipeline.settingLabelOf(modelData)) + ": " + p.settingValue(settingSlider.pressed ? settingSlider.value : parent.asked !== undefined ? parent.asked : parent.runs, parent.def)
                              + (parent.def ? " (" + p.settingValue(parent.def.min, parent.def) + "–" + p.settingValue(parent.def.max, parent.def)
                                              + (parent.def.swap ? ", " + p.swapText(parent.def.swap).split(":")[0] : "") + ")" : "")
                              + (parent.def && parent.def.what ? (parent.open ? "  ▾" : "  açıklama ▸") : "")
                        MouseArea { anchors.fill: parent; enabled: parent.parent.def !== undefined && parent.parent.def.what !== undefined; onClicked: parent.parent.open = !parent.parent.open }
                    }
                    Text {
                        visible: parent.open
                        width: column.width
                        wrapMode: Text.WordWrap
                        text: parent.def && parent.def.what ? parent.def.what : ""
                        color: Theme.textMuted
                        font.pixelSize: 13
                    }
                    AfSlider {
                        id: settingSlider
                        objectName: "slider_" + modelData
                        visible: settingRow.slides
                        width: column.width
                        from: settingRow.slides ? settingRow.def.min : 0
                        to: settingRow.slides ? settingRow.def.max : 1
                        stepSize: settingRow.slides ? settingRow.def.step : 0
                        enabled: settingRow.slides && !p.lockedNow && vision.live
                        Binding on value { value: settingRow.asked !== undefined ? settingRow.asked : settingRow.runs; when: settingRow.slides && !settingSlider.pressed; restoreMode: Binding.RestoreNone }
                        onMoved: channel.setLive(modelData, value)
                        onPressedChanged: if (!pressed && settingRow.slides) { settingRow.refusal = ""; settingRow.asked = value; askedTimer.restart(); settingRow.askedNumber = channel.commit(modelData, value) }
                    }
                    Text {
                        // why it was not taken; a success is seen in the value
                        visible: settingRow.slides && text !== ""
                        width: column.width
                        wrapMode: Text.WordWrap
                        text: !vision.live ? "zincir çalışmıyor: değiştirilemez" : settingRow.refusal !== "" ? "zincir: " + settingRow.refusal : ""
                        color: vision.live ? Theme.bad : Theme.textMuted
                        font.pixelSize: 13
                    }
                }
            }
            // Takip modu: the follow mode's AF_ settings, read from PX4 and written to it in the sim
            // (FollowModeParams.qml)
            FollowModeParams {
                id: followParams
                visible: p.slot === "takip_modu"
                width: column.width
                root: p.root
                card: p.card
                info: p.info
                bridgeNow: p.bridgeNow
                locked: p.lockedNow
            }
            // the running option's PX4 parameters when they are not the follow mode's (Follow Target's FLW_TGT_*): read
            // only
            Column {
                objectName: "px4_params"
                visible: p.px4Params.length > 0 && !(p.slot === "takip_modu" && p.currentOption === "auto_follow")
                width: column.width
                spacing: 3
                property bool all: false
                Text {
                    readonly property var opt: p.hasCard ? (p.card.options || []).filter(function (o) { return o.option === p.currentOption })[0] : undefined
                    width: parent.width; wrapMode: Text.WordWrap
                    text: "PX4 parametreleri (" + (opt ? opt.name : p.currentOption) + ")"
                          + (p.bridgeStopped && !p.listenerOnly ? " · değerler PX4'ün ULog'undan (durdu: son değerler)"
                             : p.bridgeNow && !p.listenerOnly ? " · değerler PX4'ün ULog'undan (canlı)" : " · değerler: PX4 köprüsü çalışınca")
                    color: Theme.textMuted; font.pixelSize: 13
                }
                Repeater {
                    model: parent.all ? p.px4Params : p.px4Params.slice(0, 8)
                    Row {
                        spacing: 8
                        Text {
                            width: column.width - 90
                            wrapMode: Text.WordWrap
                            text: "<b>" + modelData.name + "</b>" + (modelData.what ? " — " + modelData.what : "")
                                  + (modelData.missing ? " <i>(PX4'te yok)</i>" : "")
                            textFormat: Text.StyledText
                            color: Theme.textPrimary; font.pixelSize: 13
                        }
                        Text {
                            objectName: "px4_param_" + modelData.name
                            readonly property var v: p.bridgeNow && p.info.ayarlar ? p.info.ayarlar[modelData.name] : undefined
                            text: v !== undefined && v !== null ? p.show(v) : "—"
                            color: v !== undefined && v !== null ? Theme.textPrimary : Theme.textMuted
                            font.pixelSize: 13
                            font.family: Theme.monoFont
                        }
                    }
                }
                Text {
                    objectName: "px4_params_more"
                    visible: p.px4Params.length > 8
                    text: parent.all ? "daha az ▴" : "+" + (p.px4Params.length - 8) + " parametre daha ▸"
                    color: Theme.accent; font.pixelSize: 13
                    MouseArea { anchors.fill: parent; onClicked: parent.parent.all = !parent.parent.all }
                }
            }
            Line { visible: (!p.info.ayarlar || Object.keys(p.info.ayarlar).length === 0) && p.px4Params.length === 0 && p.slot !== "takip_modu"; text: "—"; color: Theme.textMuted }

            Heading { objectName: "durum_heading"; text: "DURUM" }
            Line {
                text: p.box ? (p.box.live + (p.info.reason && p.info.reason !== p.box.live ? "\n" + p.info.reason : "")) : "—"
                color: p.box ? Theme.levelColor(p.box.level === 1 ? 1 : p.box.level) : Theme.textMuted
            }
            // Takip modu: the follow mode's other fields as they come (no name of theirs in the code: a new one is
            // listed by itself)
            Column {
                objectName: "follow_other"
                visible: p.otherFields.length > 0
                width: column.width
                spacing: 1
                topPadding: 2
                Text {
                    objectName: "follow_other_head"
                    width: column.width
                    wrapMode: Text.WordWrap
                    text: "Takip modülünün öbür alanları (auto_follow_status'ta olup kartta yeri olmayan; köprüden canlı, birimi gelmez)"
                    color: Theme.textMuted
                    font.pixelSize: 13
                }
                Repeater {
                    // a count, the line read by index: the window's arrays change five times a second (the note above)
                    model: p.otherFields.length
                    Text {
                        objectName: "follow_other_" + index
                        width: column.width
                        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                        text: p.otherFields[index] || ""
                        color: Theme.textPrimary
                        font.pixelSize: 13
                        font.family: Theme.monoFont
                    }
                }
            }
            // the script behind this card: "Simi aç" starts it; here it is started again or stopped (sim only)
            Row {
                id: helperRow
                objectName: "helper_row"
                readonly property string kind: p.root.sim && !p.root.replaying ? simHelpers.kindOfSlot(p.slot) : ""
                readonly property bool on: kind !== "" && simHelpers.running.indexOf(kind) >= 0
                visible: kind !== ""
                spacing: 8
                topPadding: 2
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 8; height: 8; radius: 4
                    color: helperRow.on ? Theme.good : Theme.grey
                }
                Text {
                    objectName: "helper_state"
                    anchors.verticalCenter: parent.verticalCenter
                    text: helperRow.kind + (helperRow.on ? " çalışıyor" : " çalışmıyor")
                    color: helperRow.on ? Theme.textPrimary : Theme.textMuted
                    font.pixelSize: 13
                }
                AfButton {
                    objectName: "helper_button"
                    text: helperRow.on ? "Durdur" : "Başlat"
                    fontSize: 13
                    implicitHeight: 24
                    tip: helperRow.on ? "Ctrl+C (SIGINT) gönderir; sim açık kalır"
                                      : "arayüzden başlatır (günlüğü ~/auto-follow-kayitlar/arayuz/gunluk/'te); arayüzün açtığı sim kapanınca durur"
                    onClicked: helperRow.on ? simHelpers.stop(helperRow.kind) : simHelpers.start(helperRow.kind)
                }
            }
            // Konum kaynağı: the position error sim_konum_paylas starts with; a change restarts a running one
            Row {
                objectName: "position_error_row"
                visible: helperRow.kind === "sim_konum_paylas"
                spacing: 6
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Konum hatası:"
                    color: Theme.textSecondary
                    font.pixelSize: 13
                }
                Repeater {
                    model: ["gercekci", "hatasiz"]   // SimHelpers::POSITION_ERRORS
                    AfButton {
                        objectName: modelData === "hatasiz" ? "position_error_none" : "position_error_real"
                        text: simHelpers.positionErrorName(modelData)
                        chosen: simHelpers.positionErrorShown === modelData
                        enabled: !p.lockedNow
                        fontSize: 13
                        implicitHeight: 24
                        tip: "sim_konum_paylas " + simHelpers.argumentsOf("sim_konum_paylas", modelData).join(" ") + ": "
                             + (modelData === "hatasiz" ? "konum tam doğru; Follow Target'ın kendi davranışı, telefonun hatası olmadan"
                                                        : "telefonun GPS'i gibi ortalama ~3 m hata; tekrar numarası sabit: betik her başladığında aynı hata dizisi")
                             + (helperRow.on ? " · seçince çalışan betik durur ve bununla yeniden başlar (zaten bu ayardaysa başlamaz)" : "")
                        onClicked: p.root.askPositionError(modelData)
                    }
                }
            }
            Line {
                objectName: "position_error_note"
                visible: helperRow.kind === "sim_konum_paylas" && text !== ""
                text: simHelpers.positionErrorNote
                color: Theme.warn
            }

            Heading { objectName: "code_place"; visible: p.ioOpen; text: "KODUN YERİ VE SAHİBİ" }
            // Takip modu: the follow module in a read-only window (CodeViewer.qml)
            Row {
                visible: p.ioOpen && p.slot === "takip_modu"
                spacing: 8
                AfButton {
                    objectName: "code_open"
                    text: "Kodu aç"
                    fontSize: 13
                    implicitHeight: 26
                    tip: "Takip modülünün src/modules/auto_follow/ dosyaları ve msg/AutoFollowStatus.msg, arayüzün içinde salt okunur (değiştirilemez)"
                    onClicked: p.root.openCode()
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: column.width - x
                    wrapMode: Text.WrapAnywhere
                    text: "salt okunur · " + p.root.shortPath(p.root.px4TargetFolder)
                    color: Theme.textMuted
                    font.pixelSize: 13
                }
            }
            Repeater {
                model: p.hasCard && p.ioOpen ? (p.card.options || []).filter(function (o) { return o.option === p.currentOption }) : []
                Column {
                    width: column.width
                    Text {
                        width: column.width
                        wrapMode: Text.WordWrap
                        text: modelData.code || "—"
                        color: Theme.textPrimary; font.pixelSize: 13
                    }
                    Text {
                        text: (modelData.owner || "") + (modelData.item ? " · " + modelData.item : "")
                        color: Theme.textSecondary; font.pixelSize: 13
                    }
                }
            }
            Line {
                visible: p.ioOpen && !p.hasCard
                text: p.px4Side ? (p.slot === "takip_modu" ? "Takip modülü: src/modules/auto_follow/ (burada yalnız okunur)" : "PX4 v1.17 (kilitli)")
                                : p.simSide ? "Autopilot tez/sim/ (katalogda kartı yok)" : "Vision src/vision/zincir/ (katalogda kartı yok)"
                font.pixelSize: 13
            }

            Heading { text: !p.root.sim ? "METRİKLER (ground truth yok)" : p.anyTruthMetric ? "METRİKLER (◆ ground truth'a göre, son 30 sn)" : "METRİKLER (son 30 sn)" }
            // a metric: its name and value; how it is worked out is the name's tip (the plain card), a dim "?" says there
            // is one
            Repeater {
                model: p.metricKeys
                Row {
                    id: metricRow
                    readonly property var def: p.hasCard && p.card.metrikler ? p.card.metrikler[modelData] : undefined
                    readonly property string how: def && def.how ? def.how : ""
                    spacing: 6
                    Item {
                        width: column.width * 0.55
                        height: metricName.height
                        Text {
                            id: metricName
                            objectName: "metric_name_" + modelData
                            width: Math.min(implicitWidth, parent.width - (metricHow.visible ? metricHow.width + 4 : 0))
                            elide: Text.ElideRight
                            text: (metricRow.def && metricRow.def.gercek ? "◆ " : "") + (metricRow.def ? metricRow.def.name : pipeline.metricLabelOf(modelData))
                            color: metricRow.def && metricRow.def.gercek ? "#c58cff" : Theme.textSecondary
                            font.pixelSize: 13
                            ToolTip.visible: metricArea.containsMouse && metricRow.how !== ""
                            ToolTip.text: metricRow.how
                            ToolTip.delay: 300
                        }
                        Text {
                            id: metricHow
                            objectName: "metric_how_" + modelData
                            visible: metricRow.how !== ""
                            x: metricName.width + 4
                            text: "?"
                            color: metricArea.containsMouse ? Theme.textPrimary : Theme.textMuted
                            font.pixelSize: 13
                        }
                        MouseArea { id: metricArea; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
                    }
                    Text {
                        text: p.metricValue(modelData, p.info.metrikler[modelData], metricRow.def ? metricRow.def.unit : undefined)
                        color: Theme.textPrimary; font.pixelSize: 13; font.family: Theme.monoFont
                    }
                }
            }
            Line {
                objectName: "metrics_warning"
                visible: text !== ""
                text: p.box && p.box.metricsWarning ? p.box.metricsWarning : ""
                color: Theme.warn
            }
            Line {
                visible: !p.info.metrikler || Object.keys(p.info.metrikler).length === 0
                text: p.replayOther ? "kayıttan oynatma: canlı metrik gösterilmez"
                      : p.px4Side ? (p.root.sim ? "metrik yok: " + p.root.bridgeSilence : "gerçek uçuşta: uçuştan sonra ULog'dan (sim_ozet)")
                      : p.simSide ? (p.slot === "dunya_insan" || p.slot === "rota" ? "bu kutunun metriği yok" : "metrik yok: " + simBlocks.programOfSlot(p.slot) + " çalışmıyor")
                      : "zincir metrik bildirmiyor"
                color: Theme.textMuted
            }
        }
    }
}
