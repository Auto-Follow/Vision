// A block's details (open blocks, kararlar K12; spec requirement 7, design §2 and §4.3): what it does, what goes in and
// what comes out (live), its options, its settings (İnsanı bul's confidence threshold is a live slider), its status,
// where its code is and whose it is, and its metrics (◆ = against the ground truth, "nasıl hesaplandı ▸"). The fixed
// texts come from the block catalogue; without a catalogue file the card shows the live values only and says so. The
// camera panel draws only this block's output while this card is open. Real flight with the motors running (or their
// state unknown): locked, nothing can be changed.
import QtQuick 2.15
import QtQuick.Controls 2.15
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
    // SİM row and the position line (m06's blocks; their live part is /auto_follow/sim_durum, m06 Adım 51)
    readonly property bool simSide: card.row === "sim" || card.row === "konum" || simBlocks.isSimSlotOf(slot)
    // the option that runs: the chain says it for its slots; Takip modu's is PX4's flight mode
    readonly property string currentOption: slot === "takip_modu" ? ({ "AUTO FOLLOW": "auto_follow", "Follow Target": "follow_target",
                                                                       "Hold": "hold" })[mavlink.flightMode] || ""
                                            : (info.option || "")
    // the running option's PX4 parameters (Takip modu: Kurt's AF_*, Follow Target's FLW_TGT_*): name and one line from
    // the catalogue; their values and limits come with the PX4 bridge (the build's parameters.json)
    readonly property var px4Params: {
        var opts = hasCard ? (card.options || []).filter(function (o) { return o.option === currentOption && o.params }) : []
        if (opts.length === 0) return []
        return Object.keys(opts[0].params).map(function (k) { return { name: k, what: opts[0].params[k] } })
    }
    readonly property bool lockedNow: root.lockedNow

    heading: box ? box.order + " · " + box.name : hasCard ? (card.order ? card.order + " · " : "") + card.name : "Blok"
    subtitle: simSide ? (card.code_name || (box ? box.codeName : "")) + " · yalnız simde"
              : !box && hasCard ? (card.code_name || "") : box ? box.codeName + (box.owner === "ortatepe" ? " · Ortatepe'nin" : box.owner === "kurt" ? " · Kurt'un" : box.owner === "px4" ? " · PX4'ün" : "") : ""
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
    function metricValue(key, v, unit) {
        if (v === null || v === undefined) return "—"
        if (unit === "-" || unit === undefined || unit === null) unit = pipeline.metricUnitOf(key) // a share: as %
        if (unit === "%" || unit === "pay") return "%" + Theme.num(v * 100, 1)                    // a share 0–1
        if (unit === "°") return show(v) + "°"
        return show(v) + (unit ? " " + unitText(unit) : "")
    }
    // the catalogue's units as they are written in Turkish (s -> sn, 1/s -> /sn)
    function unitText(unit) {
        return ({ "s": "sn", "1/s": "/sn", "°/s": "°/sn", "m/s": "m/sn" })[unit] || unit
    }
    function settingValue(v, def) {
        if (v === null || v === undefined) return "—"
        if (def && def.unit === "pay" && typeof v === "number") return "%" + Theme.num(v * 100, 0)
        return show(v) + (def && def.unit ? " " + unitText(def.unit) : "")
    }
    // what changing an option or a setting costs (design §3 "Değişince")
    function swapText(swap) {
        return ({ live: "canlı: hemen uygulanır", restart: simSide ? "betik yeniden başlar" : "yeniden başlar (~1–2 sn)",
                  sim_restart: "sim yeniden açılır", build: "derleme (PX4)", recipe: "preset'le" })[swap] || "yeniden başlar (~1–2 sn)"
    }

    component Heading: Text { color: Theme.textMuted; font.pixelSize: 11; font.bold: true; topPadding: 8; bottomPadding: 2 }
    component Line: Text { width: column.width; wrapMode: Text.WordWrap; color: Theme.textPrimary; font.pixelSize: 12 }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.implicitHeight + 10
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: flick.contentHeight > flick.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }

        Column {
            id: column
            width: flick.width - 12
            spacing: 2

            Text {
                visible: p.lockedNow
                width: column.width
                wrapMode: Text.WordWrap
                text: "Motorlar çalışıyor ya da durumu bilinmiyor: değişiklik yapılmaz (yalnız izleme)."
                color: Theme.warn
                font.bold: true
                font.pixelSize: 12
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
                font.pixelSize: 11
            }

            Heading { text: "GİREN → ÇIKAN (canlı)" }
            // design r2: the frame that went in and what the model saw (its input size, scale and grey band from the model
            // card, m08), twice a second; the frame is the one the boxes belong to while frame matching is on
            property int previewTick: 0
            Timer { interval: 500; repeat: true; running: p.visible && p.slot === "algilayici" && vision.live; onTriggered: column.previewTick++ }
            Row {
                visible: p.slot === "algilayici" && vision.live
                spacing: 8
                readonly property real w: (column.width - 8) / 2
                readonly property var model: p.info.model || null
                Column {
                    spacing: 2
                    Text { text: "Giren: bu kare"; color: Theme.textMuted; font.pixelSize: 11 }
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
                        text: parent.input ? "Modelin gördüğü: " + parent.input[1] + " × " + parent.input[0] + " (ölçek " + Theme.num(parent.parent.model.scale, 3) + ")"
                                           : "Modelin gördüğü: giriş bilgisi yok"
                        color: Theme.textMuted; font.pixelSize: 11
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
                            model: modelView.input ? vision.boxes : []
                            Rectangle {
                                readonly property var m: p.info.model || ({})
                                readonly property rect r: geometry.toModelInput(modelData, m.scale || 0, m.offset ? m.offset[0] : 0, m.offset ? m.offset[1] : 0)
                                x: r.x * modelView.k; y: r.y * modelView.k; width: r.width * modelView.k; height: r.height * modelView.k
                                color: "transparent"; border.width: 1.5; border.color: "#ffd34d"
                            }
                        }
                    }
                }
            }
            Line {
                objectName: "block_flow"
                text: p.simSide || vision.live ? p.root.blockFlow : "Giren: —\nÇıkan: — (zincirden durum gelmiyor)"
                visible: !p.px4Side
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
                    model: p.slot === "kayit" ? simBlocks.recordFilesOf(p.info) : []
                    Text {
                        text: (modelData.present ? "✓ " : "— ") + modelData.name + (modelData.present ? " · " + Theme.num(modelData.mb, 2) + " MB" : " · yok")
                        color: modelData.present ? Theme.textPrimary : Theme.textMuted
                        font.pixelSize: 12
                        font.family: Theme.monoFont
                    }
                }
                Line {
                    text: "süre " + (parent.out.duration_s !== undefined && parent.out.duration_s !== null ? simBlocks.clockTextOf(parent.out.duration_s) : "—")
                          + " (sim saatiyle) · duvar saatiyle " + (parent.out.wall_s !== undefined && parent.out.wall_s !== null ? simBlocks.clockTextOf(parent.out.wall_s) : "—")
                          + " · RTF " + (parent.out.rtf !== undefined && parent.out.rtf !== null ? Theme.num(parent.out.rtf, 2) : "—")
                          + " · video " + (parent.out.video || "—")
                    color: Theme.textSecondary
                }
                Line {
                    text: "~/auto_follow_kayitlar/denemeler/" + (parent.out.folder || "") + "/"
                    color: Theme.textMuted
                    font.pixelSize: 11
                }
                Repeater {
                    model: p.slot === "kayit" && p.info.warnings ? p.info.warnings : []
                    Line { objectName: "record_warning_" + index; text: "⚠ " + modelData; color: Theme.warn }
                }
            }
            Line {
                visible: p.px4Side
                text: p.slot === "takip_modu"
                      ? "uçuş modu: " + (mavlink.connected ? mavlink.flightMode : "—") + "\niç durum (TAKİP / KAYIP, uzaklık tahmini, hız isteği): PX4 köprüsü gelince (H24, H27)"
                      : "eğim " + Theme.num(root.tiltDeg, 1) + "° · yükseklik " + Theme.num(mavlink.altitude, 1) + " m · yer hızı " + Theme.num(mavlink.groundSpeed, 1) + " m/sn"
            }

            Heading { text: "SEÇENEKLER" }
            Repeater {
                model: p.hasCard ? p.card.options || [] : []
                Line {
                    readonly property bool current: modelData.option === p.currentOption
                    text: (current ? "● " : "○ ") + modelData.name + (modelData.only === "sim" ? " (yalnız sim)" : "")
                          + (modelData.owner ? " · " + modelData.owner : "") + (modelData.item ? " · " + modelData.item : "")
                    color: current ? Theme.textPrimary : Theme.textSecondary
                    font.bold: current
                }
            }
            Line {
                visible: !p.hasCard
                text: p.box ? "● " + p.box.optionText : "—"
            }
            Text {
                width: column.width
                wrapMode: Text.WordWrap
                text: "Takas türü: " + p.swapText(p.hasCard ? p.card.swap : "")
                      + (p.simSide ? " · seçenek betiğin kısa komutuyla değişir (Yardım: F1)" : " · seçenekler preset'le değişir (Pipeline → Preset ▾)")
                color: Theme.textMuted
                font.pixelSize: 11
            }
            // İnsanı bul: another model file (Ubuntu's file window; the first bytes checked here, the rest by the chain)
            Row {
                visible: p.slot === "algilayici"
                spacing: 8
                topPadding: 4
                AfButton {
                    objectName: "model_load"
                    text: "Model yükle…"
                    enabled: !p.lockedNow && vision.live
                    tip: ".onnx ya da .pt (simde); Ubuntu'nun dosya penceresi açılır"
                    onClicked: portal.chooseFile("Model dosyası seç", "Model (.onnx, .pt)", ["*.onnx", "*.pt"])
                }
            }
            Text {
                objectName: "model_error"
                visible: p.slot === "algilayici" && p.root.modelError !== ""
                width: column.width
                wrapMode: Text.WordWrap
                text: p.root.modelError + " · önceki model çalışmayı sürdürüyor"
                color: Theme.bad
                font.pixelSize: 12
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
                visible: p.slot === "gonderici" || p.slot === "algilayici"
                width: column.width
                wrapMode: Text.WordWrap
                text: channel.waiting ? "deneniyor…" : channel.message !== "" ? "zincir: " + channel.message : ""
                color: channel.message === "zincir cevap vermiyor" ? Theme.bad : Theme.textMuted
                font.pixelSize: 11
            }

            Heading { text: "AYARLAR" }
            // İnsanı bul: the confidence threshold, live (m12 requirement 8; at most 5 requests a second)
            Column {
                visible: p.slot === "algilayici"
                width: column.width
                spacing: 2
                readonly property real current: channel.settings.guven !== undefined ? channel.settings.guven
                                              : (p.info.ayarlar && p.info.ayarlar.guven !== undefined ? p.info.ayarlar.guven : 0.25)
                Text {
                    text: "Confidence eşiği: " + Theme.num(confidence.value, 2) + " · canlı: hemen uygulanır"
                    color: Theme.textPrimary
                    font.pixelSize: 12
                }
                AfSlider {
                    id: confidence
                    objectName: "confidence_slider"
                    width: parent.width
                    from: 0.05; to: 0.95; stepSize: 0.05
                    enabled: !p.lockedNow && vision.live
                    Binding on value { value: confidence.parent.current; when: !confidence.pressed } // the chain's answer
                    onMoved: channel.setLive("guven", value)
                    onPressedChanged: if (!pressed) channel.commit("guven", value)
                }
                Text {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: !vision.live ? "zincir çalışmıyor: eşik değiştirilemez"
                          : channel.waiting ? "deneniyor…" : channel.message !== "" ? "zincir: " + channel.message : ""
                    color: channel.message === "zincir cevap vermiyor" ? Theme.bad : Theme.textMuted
                    font.pixelSize: 11
                }
            }
            Repeater {
                model: p.orderedKeys(p.info.ayarlar, "ayarlar", p.slot === "algilayici" ? ["guven"] : [])
                Column {
                    width: column.width
                    readonly property var def: p.hasCard && p.card.ayarlar ? p.card.ayarlar[modelData] : undefined
                    property bool open: false
                    Line {
                        objectName: "setting_" + modelData
                        text: (parent.def ? parent.def.name : pipeline.settingLabelOf(modelData)) + ": " + p.settingValue(p.info.ayarlar[modelData], parent.def)
                              + (parent.def ? " (" + p.settingValue(parent.def.min, parent.def) + "–" + p.settingValue(parent.def.max, parent.def)
                                              + (parent.def.swap ? ", " + p.swapText(parent.def.swap).split(":")[0] : "") + ")" : "")
                              + (parent.def && parent.def.what ? (parent.open ? "  ▾" : "  ne? ▸") : "")
                        MouseArea { anchors.fill: parent; enabled: parent.parent.def !== undefined && parent.parent.def.what !== undefined; onClicked: parent.parent.open = !parent.parent.open }
                    }
                    Text {
                        visible: parent.open
                        width: column.width
                        wrapMode: Text.WordWrap
                        text: parent.def && parent.def.what ? parent.def.what : ""
                        color: Theme.textMuted
                        font.pixelSize: 11
                    }
                }
            }
            Column {
                objectName: "px4_params"
                visible: p.px4Params.length > 0
                width: column.width
                spacing: 3
                property bool all: false
                Text {
                    readonly property var opt: p.hasCard ? (p.card.options || []).filter(function (o) { return o.option === p.currentOption })[0] : undefined
                    text: "PX4 parametreleri (" + (opt ? opt.name : p.currentOption) + ") · canlı değer: PX4 köprüsü gelince"
                    color: Theme.textMuted; font.pixelSize: 11
                }
                Repeater {
                    model: parent.all ? p.px4Params : p.px4Params.slice(0, 8)
                    Row {
                        spacing: 8
                        Text {
                            width: column.width - 90
                            wrapMode: Text.WordWrap
                            text: "<b>" + modelData.name + "</b> — " + modelData.what
                            textFormat: Text.StyledText
                            color: Theme.textPrimary; font.pixelSize: 12
                        }
                        Text { text: "köprü gelince"; color: Theme.textMuted; font.pixelSize: 11 }
                    }
                }
                Text {
                    objectName: "px4_params_more"
                    visible: p.px4Params.length > 8
                    text: parent.all ? "daha az ▴" : "+" + (p.px4Params.length - 8) + " parametre daha ▸"
                    color: Theme.accent; font.pixelSize: 12
                    MouseArea { anchors.fill: parent; onClicked: parent.parent.all = !parent.parent.all }
                }
            }
            Line { visible: (!p.info.ayarlar || Object.keys(p.info.ayarlar).length === 0) && p.px4Params.length === 0; text: "—"; color: Theme.textMuted }

            Heading { text: "DURUM" }
            Line {
                text: p.box ? (p.box.live + (p.info.reason && p.info.reason !== p.box.live ? "\n" + p.info.reason : "")) : "—"
                color: p.box ? Theme.levelColor(p.box.level === 1 ? 1 : p.box.level) : Theme.textMuted
            }

            Heading { text: "KODUN YERİ VE SAHİBİ" }
            Repeater {
                model: p.hasCard ? (p.card.options || []).filter(function (o) { return o.option === p.currentOption }) : []
                Column {
                    width: column.width
                    property bool all: false
                    Text {
                        width: column.width
                        wrapMode: Text.WordWrap
                        maximumLineCount: parent.all ? 100 : 2
                        elide: Text.ElideRight
                        text: modelData.code || "—"
                        color: Theme.textPrimary; font.pixelSize: 11
                        MouseArea { anchors.fill: parent; onClicked: parent.parent.all = !parent.parent.all }
                    }
                    Text {
                        text: (modelData.owner || "") + (modelData.item ? " · " + modelData.item : "")
                              + ((modelData.code || "").length > 140 ? (parent.all ? "  · daha az ▴" : "  · tamamı ▸") : "")
                        color: Theme.textSecondary; font.pixelSize: 11
                        MouseArea { anchors.fill: parent; onClicked: parent.parent.all = !parent.parent.all }
                    }
                }
            }
            Line {
                visible: !p.hasCard
                text: p.px4Side ? (p.slot === "takip_modu" ? "Kurt'un dalı: src/modules/auto_follow/ (dokunulmaz)" : "PX4 v1.17 (kilitli)")
                                : p.simSide ? "Autopilot tez/sim/ (katalog kartı gelince ayrıntı)" : "Vision src/vision/zincir/ (katalog kartı gelince ayrıntı)"
                font.pixelSize: 11
            }

            Heading { text: !p.root.sim ? "METRİKLER (ground truth yok)" : p.anyTruthMetric ? "METRİKLER (◆ ground truth'a göre, son 30 sn)" : "METRİKLER (son 30 sn)" }
            Repeater {
                model: p.orderedKeys(p.info.metrikler, "metrikler", ["window_s", "frames", "messages"])
                Column {
                    width: column.width
                    readonly property var def: p.hasCard && p.card.metrikler ? p.card.metrikler[modelData] : undefined
                    property bool open: false
                    Row {
                        spacing: 6
                        Text {
                            width: column.width * 0.55
                            elide: Text.ElideRight
                            text: (parent.parent.def && parent.parent.def.gercek ? "◆ " : "") + (parent.parent.def ? parent.parent.def.name : pipeline.metricLabelOf(modelData))
                            color: parent.parent.def && parent.parent.def.gercek ? "#c58cff" : Theme.textSecondary
                            font.pixelSize: 12
                        }
                        Text {
                            text: p.metricValue(modelData, p.info.metrikler[modelData], parent.parent.def ? parent.parent.def.unit : pipeline.metricUnitOf(modelData))
                            color: Theme.textPrimary; font.pixelSize: 12; font.family: Theme.monoFont
                        }
                        Text {
                            visible: parent.parent.def !== undefined && parent.parent.def.how !== undefined
                            text: parent.parent.open ? "▾" : "nasıl hesaplandı ▸"
                            color: Theme.accent
                            font.pixelSize: 11
                            MouseArea { anchors.fill: parent; onClicked: parent.parent.parent.open = !parent.parent.parent.open }
                        }
                    }
                    Text {
                        visible: parent.open
                        width: column.width
                        wrapMode: Text.WordWrap
                        text: parent.def && parent.def.how ? parent.def.how : ""
                        color: Theme.textMuted
                        font.pixelSize: 11
                    }
                }
            }
            Line {
                visible: !p.info.metrikler || Object.keys(p.info.metrikler).length === 0
                text: p.px4Side ? "PX4 köprüsü gelince (Kurt'un auto_follow_status'u)"
                      : p.simSide ? (p.slot === "dunya_insan" || p.slot === "rota" ? "bu kutunun metriği yok" : "metrik yok: " + simBlocks.programOfSlot(p.slot) + " çalışmıyor")
                      : "zincir metrik bildirmiyor"
                color: Theme.textMuted
            }
        }
    }
}
