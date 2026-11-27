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
    readonly property bool lockedNow: !root.sim && (mavlink.armed || !mavlink.connected)

    heading: box ? box.order + " · " + box.name : "Blok"
    subtitle: box ? box.codeName + (box.owner === "ortatepe" ? " · Ortatepe'nin" : box.owner === "kurt" ? " · Kurt'un" : box.owner === "px4" ? " · PX4'ün" : "") : ""
    locked: lockedNow
    bodyMargin: 10

    // texts when the catalogue has no card yet (m12's catalogue files come with its next group)
    readonly property var builtinWhat: ({
        kare_kaynagi: "Kameradan kareyi alır; yalnız en yeni kare işlenir.",
        algilayici: "Kameranın her karesinde insanı arar, çevresine kutu çizer, kutuya confidence verir.",
        hedef_secici: "Kutulardan takip edilecek tek kutuyu seçer ya da \"hedef yok\" der.",
        pikselden_yon: "Seçilen kutunun ortasından dronun gövdesine göre yönü (ileri, sağ, aşağı) hesaplar.",
        bozucu: "Yönü bilerek geciktirir ya da seyreltir (yalnız simde, deneme için); kapalıyken olduğu gibi geçirir.",
        gonderici: "Yönü AF_LOS mesajıyla PX4'e verir; shadow mode'da göndermez, yalnız sayar.",
        takip_modu: "PX4'ün içindeki takip modu: yönden hız isteği üretir (AUTO FOLLOW Kurt'un, Follow Target PX4'ün).",
        dron: "PX4'ün uçuş denetimi: hız isteğini eğime ve motorlara çevirir. Değiştirilemez, yalnız izlenir."
    })

    function show(v) {
        if (v === undefined || v === null) return "—"
        if (typeof v === "number") return Number.isInteger(v) ? String(v) : Theme.num(v, Math.abs(v) < 0.01 ? 4 : 2)
        if (typeof v === "boolean") return v ? "evet" : "hayır"
        return typeof v === "object" ? JSON.stringify(v) : String(v)
    }
    function metricValue(key, v, unit) {
        if (v === null || v === undefined) return "—"
        if (unit === "%") return "%" + Theme.num(v * 100, 1)
        return show(v) + (unit ? " " + unit : "")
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
            Line { text: p.hasCard ? p.card.what : (p.builtinWhat[p.slot] || ""); color: Theme.textSecondary }
            Text {
                visible: !p.hasCard
                width: column.width
                wrapMode: Text.WordWrap
                text: "Katalog kartı yok (" + (catalog.problems.length > 0 ? catalog.problems[0] : "yükleniyor") + "): yalnız canlı değerler."
                color: Theme.textMuted
                font.pixelSize: 11
            }

            Heading { text: "GİREN → ÇIKAN (canlı)" }
            Line {
                text: (p.hasCard && p.card.input ? p.card.input.text : "giren") + ": " + p.show(p.info.input)
                      + "\n" + (p.hasCard && p.card.output ? p.card.output.text : "çıkan") + ": " + p.show(p.info.output)
                visible: !p.px4Side
                font.family: Theme.monoFont
                font.pixelSize: 11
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
                    readonly property bool current: modelData.option === p.info.option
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
                text: "Değiştirmek (Model yükle…, preset'ler) sonraki adımda; takas türü: " + (p.hasCard && p.card.swap === "live" ? "canlı" : "yeniden başlar (~1–2 sn)")
                color: Theme.textMuted
                font.pixelSize: 11
            }

            Heading { text: "AYARLAR" }
            // İnsanı bul: the confidence threshold, live (m12 requirement 8; at most 5 requests a second)
            Column {
                visible: p.slot === "algilayici"
                width: column.width
                spacing: 2
                readonly property real current: channel.settings.guven !== undefined ? channel.settings.guven
                                              : (p.info.settings && p.info.settings.guven !== undefined ? p.info.settings.guven : 0.25)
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
                model: p.info.settings ? Object.keys(p.info.settings).filter(function (k) { return p.slot !== "algilayici" || k !== "guven" }) : []
                Line {
                    readonly property var def: p.hasCard && p.card.settings ? p.card.settings[modelData] : undefined
                    text: (def ? def.name : modelData) + ": " + p.show(p.info.settings[modelData])
                          + (def ? " (" + p.show(def.min) + "–" + p.show(def.max) + (def.swap === "live" ? ", canlı" : "") + ")" : "")
                }
            }
            Line { visible: !p.info.settings || Object.keys(p.info.settings).length === 0; text: "—"; color: Theme.textMuted }

            Heading { text: "DURUM" }
            Line {
                text: p.box ? (p.box.live + (p.info.reason && p.info.reason !== p.box.live ? "\n" + p.info.reason : "")) : "—"
                color: p.box ? Theme.levelColor(p.box.level === 1 ? 1 : p.box.level) : Theme.textMuted
            }

            Heading { text: "KODUN YERİ VE SAHİBİ" }
            Repeater {
                model: p.hasCard ? (p.card.options || []).filter(function (o) { return o.option === p.info.option }) : []
                Line { text: (modelData.code || "—") + "\n" + (modelData.owner || "") + (modelData.item ? " · " + modelData.item : ""); font.pixelSize: 11 }
            }
            Line {
                visible: !p.hasCard
                text: p.px4Side ? (p.slot === "takip_modu" ? "Kurt'un dalı: src/modules/auto_follow/ (dokunulmaz)" : "PX4 v1.17 (kilitli)")
                                : "Vision src/vision/zincir/ (katalog kartı gelince ayrıntı)"
                font.pixelSize: 11
            }

            Heading { text: p.root.sim ? "METRİKLER (◆ ground truth'a göre, son 30 sn)" : "METRİKLER (ground truth yok)" }
            Repeater {
                model: p.info.metrics ? Object.keys(p.info.metrics).filter(function (k) { return k !== "window_s" && k !== "frames" }) : []
                Column {
                    width: column.width
                    readonly property var def: p.hasCard && p.card.metrics ? p.card.metrics[modelData] : undefined
                    property bool open: false
                    Row {
                        spacing: 6
                        Text {
                            width: column.width * 0.55
                            elide: Text.ElideRight
                            text: (parent.parent.def && parent.parent.def.ground_truth ? "◆ " : "") + (parent.parent.def ? parent.parent.def.name : modelData)
                            color: parent.parent.def && parent.parent.def.ground_truth ? "#c58cff" : Theme.textSecondary
                            font.pixelSize: 12
                        }
                        Text {
                            text: p.metricValue(modelData, p.info.metrics[modelData], parent.parent.def ? parent.parent.def.unit : "")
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
                visible: !p.info.metrics
                text: p.px4Side ? "PX4 köprüsü gelince (Kurt'un auto_follow_status'u)" : "zincir metrik bildirmiyor"
                color: Theme.textMuted
            }
        }
    }
}
