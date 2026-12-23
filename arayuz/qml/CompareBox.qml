// Karşılaştır, in the card of İnsanı bul, Hedefi seç, Pikselden yön and Gecikme / gürültü (spec 8b; Vision m12
// §24–§26, ko): A = the option that runs, B = another one; on the recorded frames (the trial that plays, else the one
// chosen in Kayıtlar) or live (the cheap slots only). The progress comes from the chain's "karsilastirma" status; the
// result from the comparison folder's metrikler.json (TrialTimeline, worker thread): the table, section by section,
// and the frames B missed and A found (red on the playback's time line).
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "."

Column {
    id: c
    property var root
    property string slot
    property string currentOption
    property var card: ({})
    // the requests go to the chain: it runs (the process finder) or its status comes (a playback)
    readonly property bool chainThere: root.chainRunning || vision.live
    readonly property bool liveAllowed: slot === "hedef_secici" || slot === "pikselden_yon" || slot === "bozucu"
    // the options of B: the catalogue's, then the chain's built-in kinds (ko's list); not the one that runs
    readonly property var choices: {
        var out = []
        var opts = card && card.options ? card.options : []
        for (var i = 0; i < opts.length; i++) if (opts[i].option !== currentOption) out.push({ key: opts[i].option, text: opts[i].name })
        var builtIn = ({ algilayici: ["kusursuz_kutu"], hedef_secici: ["en_guvenli"], pikselden_yon: ["govde_dogrultusu", "sim_gercek_yon"],
                         bozucu: ["kapali"] })[slot] || []
        for (var j = 0; j < builtIn.length; j++) {
            if (builtIn[j] === currentOption || out.some(function (o) { return o.key === builtIn[j] })) continue
            out.push({ key: builtIn[j], text: pipeline.optionTextOf(slot, builtIn[j]) })
        }
        return out
    }
    readonly property var k: root.comparison || ({})
    readonly property bool mine: root.comparison !== null && (k.yuva === undefined || k.yuva === slot)
    readonly property bool liveRun: mine && k.tur === "canli"
    readonly property var result: timeline.compare
    // r5 A: a recorded comparison's result belongs to its trial (metrikler.json's "deneme"): shown only while that
    // trial plays or is chosen in Kayıtlar
    readonly property string trialFolder: root.replaying ? root.replayFolder : root.chosenTrial
    readonly property bool forThisTrial: result.trial !== undefined && timeline.compareIsFor(trialFolder)
    readonly property bool hasResult: result.rows !== undefined && (result.slot === undefined || result.slot === slot) && forThisTrial
    // task group 12 (r6 N9): "another trial's" only while a trial plays or is chosen; with none there is no "this trial"
    readonly property bool otherTrialsResult: result.rows !== undefined && (result.slot === undefined || result.slot === slot) && !forThisTrial
                                              && trialFolder !== ""
    readonly property string trialName: root.replaying ? (root.replay.deneme || "") : root.chosenTrial !== ""
                                                          ? root.chosenTrial.substring(root.chosenTrial.lastIndexOf("/") + 1) : ""
    width: parent ? parent.width : 300
    spacing: 4

    // r5 S: "%100" only for all of it, "%0" only for none (the same rule as the pipeline's)
    function pct(v) { return v === undefined || v === null ? "—" : v >= 1 ? "%100" : v <= 0 ? "%0" : v >= 0.9995 ? ">%99,9"
                             : v < 0.0005 ? "<%0,1" : "%" + Theme.num(v * 100, 1) }
    function val(v, unit) {
        if (v === undefined || v === null) return "uygulanmaz"
        return unit === "%" ? pct(v) : unit === "°" ? Theme.num(v, 1) + "°" : unit === "ms" ? Theme.num(v, 0) + " ms"
             : Math.abs(v) >= 100 ? Theme.num(v, 0) : Theme.num(v, 2)
    }
    function diff(v, unit) {
        if (v === undefined || v === null) return "—"
        var s = v > 0 ? "+" : v < 0 ? "−" : ""
        var a = Math.abs(v)
        return s + (unit === "%" ? Theme.num(a * 100, 1) : unit === "°" ? Theme.num(a, 1) + "°" : unit === "ms" ? Theme.num(a, 0) + " ms"
                    : a >= 100 ? Theme.num(a, 0) : Theme.num(a, 2))
    }
    function phase(e) { return e === "a" ? "A çalışıyor" : e === "b" ? "B çalışıyor" : e === "metrikler" ? "metrikler hesaplanıyor" : (e || "") }
    function minutes(s) {
        if (s === undefined || s === null || s < 0) return ""
        var m = Math.floor(s / 60)
        return "kalan ~" + (m > 0 ? m + " dk " : "") + Math.round(s % 60) + " sn"
    }

    Text { text: "KARŞILAŞTIR (aynı kareler, iki seçenek)"; color: Theme.textMuted; font.pixelSize: 13; font.bold: true; topPadding: 8 }
    Text {
        width: c.width; wrapMode: Text.WordWrap
        text: "A: " + (c.currentOption !== "" ? c.currentOption : "—") + " (şimdi çalışan) · kareler: "
              + (c.root.replaying ? "oynayan deneme (" + c.trialName + ")" : c.trialName !== "" ? "Kayıtlar'da seçili deneme (" + c.trialName + ")"
                 : "Kayıtlar'da bir deneme seç ya da kayıttan oynat")
        color: Theme.textSecondary; font.pixelSize: 14
    }
    Row {
        spacing: 6
        Text { text: "B:"; color: Theme.textSecondary; font.pixelSize: 14; height: 28; verticalAlignment: Text.AlignVCenter }
        AfComboBox {
            id: bChoice
            objectName: "compare_b"
            width: Math.min(260, c.width - 30)
            implicitHeight: 28
            font.pixelSize: 14
            model: c.choices
            textRole: "text"
            enabled: !c.root.comparing
        }
    }
    Flow {
        width: c.width
        spacing: 6
        AfButton {
            objectName: "compare_recorded"
            text: "Kayıttan karşılaştır"
            fontSize: 14; implicitHeight: 26
            enabled: c.chainThere && !c.root.comparing && bChoice.currentIndex >= 0 && c.currentOption !== ""
                     && (c.root.replaying || c.root.chosenTrial !== "")
            tip: "A ve B aynı kayıtlı karelerde sırayla çalışır; PX4'e hiçbir şey gitmez"
            onClicked: c.root.startCompare(c.slot, c.currentOption, c.choices[bChoice.currentIndex].key, false)
        }
        AfButton {
            objectName: "compare_live"
            visible: c.liveAllowed
            text: "Canlı karşılaştır"
            fontSize: 14; implicitHeight: 26
            enabled: c.chainThere && !c.root.comparing && bChoice.currentIndex >= 0
            tip: "B, A'nın yanında shadow mode'da her karede çalışır (yalnız hafif bloklar)"
            onClicked: c.root.startCompare(c.slot, c.currentOption, c.choices[bChoice.currentIndex].key, true)
        }
        AfButton {
            objectName: "compare_stop"
            visible: c.root.comparing
            text: "Durdur"
            danger: true
            fontSize: 14; implicitHeight: 26
            onClicked: c.root.stopCompare()
        }
    }
    Text {
        visible: !c.chainThere
        width: c.width; wrapMode: Text.WordWrap
        text: "Zincir çalışmıyor: karşılaştırma zincirin içinde çalışır (önce kayıttan oynat ya da bir preset başlat)"
        color: Theme.textMuted; font.pixelSize: 13
    }

    // progress of a recorded comparison
    Column {
        objectName: "compare_progress"
        visible: c.mine && c.root.comparing && !c.liveRun
        width: c.width
        spacing: 3
        Rectangle {
            width: c.width; height: 8; radius: 4; color: "#1e1e1e"; border.color: Theme.line
            Rectangle { width: parent.width * Math.max(0, Math.min(1, (c.k.yuzde || 0) / 100)); height: parent.height; radius: 4; color: Theme.accent }
        }
        Text {
            text: "%" + Math.round(c.k.yuzde || 0) + " · " + c.minutes(c.k.kalan_s) + " · " + c.phase(c.k.evre)
                  + (c.k.kare !== undefined && c.k.toplam ? " · kare " + c.k.kare + " / " + c.k.toplam : "")
            color: Theme.textSecondary; font.pixelSize: 14
        }
    }
    // a live comparison: the newest frame's two outputs and the last 30 s
    Column {
        objectName: "compare_live_view"
        visible: c.liveRun
        width: c.width
        spacing: 2
        Text { text: "canlı · B shadow mode'da çalışıyor"; color: Theme.good; font.pixelSize: 14 }
        Text {
            width: c.width; wrapMode: Text.WordWrap
            readonly property var son: c.k.son || ({})
            text: "son kare: A " + JSON.stringify(son.a !== undefined ? son.a : "—") + " · B " + JSON.stringify(son.b !== undefined ? son.b : "—")
                  + (son.fark_deg !== undefined && son.fark_deg !== null ? " · fark " + Theme.num(son.fark_deg, 1) + "°" : "")
            color: Theme.textPrimary; font.pixelSize: 14; font.family: Theme.monoFont
        }
        Repeater {
            model: c.k.metrikler ? Object.keys(c.k.metrikler) : []
            Text {
                text: pipeline.metricLabelOf(modelData) + ": " + JSON.stringify(c.k.metrikler[modelData])
                color: Theme.textSecondary; font.pixelSize: 14
            }
        }
    }
    Text {
        visible: c.mine && (c.k.durum === "hata" || c.k.durum === "durduruldu")
        width: c.width; wrapMode: Text.WordWrap
        text: c.k.durum === "hata" ? "karşılaştırma yarıda kaldı: " + (c.k.mesaj || c.k.neden || "zincirin günlüğüne bak") : "karşılaştırma durduruldu"
        color: c.k.durum === "hata" ? Theme.bad : Theme.textMuted; font.pixelSize: 14
    }

    Text {
        objectName: "compare_other_trial"
        visible: c.otherTrialsResult && !c.root.comparing
        width: c.width; wrapMode: Text.WordWrap
        text: "Son karşılaştırma başka bir denemenin (" + (c.result.trial || "denemesi bilinmiyor") + "): bu denemede karşılaştırılmadı"
        color: Theme.textMuted; font.pixelSize: 14
    }
    // the result: A, B, B − A; section by section; the frames B missed
    Column {
        objectName: "compare_result"
        visible: c.hasResult
        width: c.width
        spacing: 3
        Text {
            width: c.width; wrapMode: Text.WordWrap
            text: (c.root.comparing ? "Önceki sonuç: A " : "Sonuç: A ") + (c.result.a || "") + " ↔ B " + (c.result.b || "") + (c.result.routeName ? " · rota " + c.result.routeName : "")
                  + (c.result.frames ? " · " + c.result.frames + " kare" : "")
            color: Theme.textPrimary; font.pixelSize: 14; font.bold: true; topPadding: 4
        }
        GridLayout {
            width: c.width
            columns: 4
            columnSpacing: 10
            rowSpacing: 2
            Text { text: "ölçü"; color: Theme.textMuted; font.pixelSize: 13; Layout.fillWidth: true }
            Text { text: "A"; color: Theme.textMuted; font.pixelSize: 13 }
            Text { text: "B"; color: Theme.textMuted; font.pixelSize: 13 }
            Text { text: "B − A"; color: Theme.textMuted; font.pixelSize: 13 }
            Repeater {
                model: c.hasResult ? c.result.rows.length * 4 : 0
                Text {
                    readonly property var row: c.result.rows[Math.floor(index / 4)]
                    readonly property int col: index % 4
                    // a lower share is better for false alarms, a higher one for the rest
                    readonly property bool better: row.diff !== undefined && row.diff !== null && row.diff !== 0
                                                   && ((row.key === "false_alarm" || row.key.indexOf("err_") === 0 || row.key === "model_ms" || row.key === "decision_age_ms") ? row.diff < 0 : row.diff > 0)
                    Layout.fillWidth: col === 0
                    text: col === 0 ? row.label : col === 1 ? c.val(row.a, row.unit) : col === 2 ? c.val(row.b, row.unit) : c.diff(row.diff, row.unit)
                    color: col === 3 && row.diff !== undefined && row.diff !== null && row.diff !== 0 ? (better ? Theme.good : Theme.warn)
                           : (col > 0 && (col === 1 ? row.a : row.b) === null) ? Theme.textMuted : Theme.textPrimary
                    font.pixelSize: 14
                    elide: Text.ElideRight
                }
            }
        }
        Text {
            visible: c.result.why !== undefined && c.result.why !== ""
            width: c.width; wrapMode: Text.WordWrap
            text: "yön: " + c.result.why
            color: Theme.textMuted; font.pixelSize: 13
        }
        Text { visible: c.hasResult && c.result.sections.length > 0; text: "Bölüm bölüm bulma oranı (A üstte, B altta)"; color: Theme.textMuted; font.pixelSize: 13; topPadding: 4 }
        Repeater {
            model: c.hasResult ? c.result.sections : []
            Row {
                spacing: 6
                Text { width: 64; text: modelData.name; color: Theme.textSecondary; font.pixelSize: 13; elide: Text.ElideRight }
                Column {
                    spacing: 1
                    anchors.verticalCenter: parent.verticalCenter
                    readonly property real w: c.width - 64 - 6 - 90
                    Rectangle { width: parent.w * Math.max(0, modelData.a || 0); height: 5; color: Theme.accent }
                    Rectangle { width: parent.w * Math.max(0, modelData.b || 0); height: 5; color: "#b48ad6" }
                }
                Text {
                    text: c.pct(modelData.a) + " · " + c.pct(modelData.b)
                    color: modelData.b !== null && modelData.a !== null && modelData.b < modelData.a - 0.02 ? Theme.warn : Theme.textSecondary
                    font.pixelSize: 13
                }
            }
        }
        Text {
            objectName: "compare_missed"
            visible: c.result.missedByB !== undefined && c.result.missedByB >= 0
            width: c.width; wrapMode: Text.WordWrap
            text: "B'nin kaçırıp A'nın bulduğu kare: " + c.result.missedByB
                  + (c.result.missedByA >= 0 ? " (A'nın kaçırıp B'nin bulduğu: " + c.result.missedByA + ")" : "")
                  + (c.root.replaying ? " · zaman çizgisinde kırmızı; tıklayınca o kare" : " · kayıttan oynatınca zaman çizgisinde kırmızı")
            color: Theme.textPrimary; font.pixelSize: 14; topPadding: 2
        }
        AfButton {
            objectName: "compare_folder"
            text: "Klasörü aç"
            fontSize: 13; implicitHeight: 24
            onClicked: c.root.openPath(timeline.compareFolder, "Karşılaştırma klasörü")
        }
    }
}
