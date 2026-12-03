// Yeni blok (spec 12; Vision m12 §27–29, y7), in the cards of İnsanı bul, Hedefi seç and Pikselden yön:
// "Şablondan başla" copies the slot's template to ~/auto_follow_bloklar/ (the chain answers with its path and card);
// "Kendi .py dosyam…" (Ubuntu's file window, or a file dropped here) reads the file's card without running it;
// "Tak" sends it to the chain, which tests it while the old block runs on: refused → red with the chain's reason.
// The running file block's AYARLAR are sliders (the chain's "ayar" request, sent when the slider is let go).
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Rectangle {
    id: nb
    property var root
    property string slot
    property var info: ({})
    property bool locked: false
    readonly property var work: root.blockWork[slot] || ({})
    readonly property string path: work.yol || ""
    // the reader keeps each file's card on its own (spec 14e): reading the chosen file never hides the running one's
    // sliders; revision makes these bindings follow the reader
    readonly property bool mine: path !== "" && work.state !== "template"
    readonly property bool reading: mine && (blockFile.revision, blockFile.readingOf(path))
    readonly property string readError: mine ? (blockFile.revision, blockFile.errorOf(path)) : ""
    readonly property var fileCard: path !== "" ? (blockFile.revision, blockFile.cardOf(path)) : ({})
    // the card to show: the file's own as read here (also a template's copy once it is read: r5 N, the user edits it
    // and its card must follow), else the template's from the chain's answer
    readonly property var card: fileCard.yazan !== undefined ? fileCard : work.state === "template" && work.kart ? work.kart : null
    // the file block that runs now (status: its path, author, what; its AYARLAR values in the slot's settings)
    readonly property var runningFile: info && info.file ? info.file : null
    readonly property bool chainThere: root.chainRunning || vision.live
    implicitHeight: col.implicitHeight + 12
    radius: 3
    color: drop.containsDrag ? "#24384a" : "transparent"
    border.color: drop.containsDrag ? Theme.accent : "transparent"

    function fileName(p) { return p ? p.substring(p.lastIndexOf("/") + 1) : "" }
    function folderOf(p) { return p ? p.substring(0, p.lastIndexOf("/")) : "" }

    DropArea {
        id: drop
        anchors.fill: parent
        keys: ["text/uri-list"]
        onDropped: function (d) {
            if (!d.hasUrls) return
            var f = decodeURIComponent(String(d.urls[0]).replace("file://", ""))
            nb.root.blockFileChosen(nb.slot, f)
        }
    }

    Column {
        id: col
        x: 4; y: 6
        width: parent.width - 8
        spacing: 4
        Text { text: "YENİ BLOK (kendi kodun; Kurt'un ve Ortatepe'nin dosyaları değişmez)"; color: Theme.textMuted; font.pixelSize: 13; font.bold: true }
        Flow {
            width: parent.width
            spacing: 6
            AfButton {
                objectName: "block_template"
                text: "Şablondan başla"
                fontSize: 14; implicitHeight: 26
                enabled: nb.chainThere
                tip: "Bu slotun kısa, çalışan, açıklamalı şablonu ~/auto_follow_bloklar/'a kopyalanır (var olanın üstüne yazılmaz)"
                onClicked: nb.root.startFromTemplate(nb.slot)
            }
            AfButton {
                objectName: "block_own_file"
                text: "Kendi .py dosyam…"
                fontSize: 14; implicitHeight: 26
                tip: "Ubuntu'nun dosya penceresi; ya da dosyayı bu kutuya sürükle"
                onClicked: nb.root.chooseBlockFile(nb.slot)
            }
            Text { text: "ya da .py dosyasını buraya sürükle"; color: Theme.textMuted; font.pixelSize: 13; height: 26; verticalAlignment: Text.AlignVCenter }
        }
        // the file: its path, the folder, its card
        Column {
            visible: nb.path !== ""
            width: parent.width
            spacing: 2
            Row {
                spacing: 6
                Text { text: "Dosya:"; color: Theme.textSecondary; font.pixelSize: 14; height: 24; verticalAlignment: Text.AlignVCenter }
                Text {
                    objectName: "block_path"
                    width: nb.width - 190
                    elide: Text.ElideMiddle
                    text: settings.shortPath(nb.path)
                    color: Theme.textPrimary; font.pixelSize: 14; font.family: Theme.monoFont
                    height: 24; verticalAlignment: Text.AlignVCenter
                }
                AfButton { objectName: "block_folder"; text: "Klasörü aç"; fontSize: 13; implicitHeight: 24; onClicked: nb.root.openPath(nb.folderOf(nb.path), "Blok klasörü") }
            }
            Text {
                visible: nb.work.state === "template" && nb.path !== ""
                width: parent.width; wrapMode: Text.WordWrap
                text: "Dosyayı bir metin düzenleyicide değiştir (YAZAN'a adını yaz), kaydet, sonra \"Tak\"."
                color: Theme.textMuted; font.pixelSize: 13
            }
            Text { visible: nb.reading; text: "dosyanın başı okunuyor (çalıştırılmadan)…"; color: Theme.textMuted; font.pixelSize: 13 }
            Text {
                visible: nb.readError !== ""
                width: parent.width; wrapMode: Text.WordWrap
                text: "Dosyanın başı okunamadı: " + nb.readError
                color: Theme.bad; font.pixelSize: 14
            }
            Text {
                visible: nb.card !== null
                width: parent.width; wrapMode: Text.WordWrap
                text: nb.card ? "YAZAN: " + (nb.card.yazan || "—") + "\nNE_YAPAR: " + (nb.card.ne_yapar || "—") : ""
                color: Theme.textPrimary; font.pixelSize: 14
            }
            Repeater {
                model: nb.card && nb.card.ayarlar ? Object.keys(nb.card.ayarlar) : []
                Text {
                    readonly property var a: nb.card.ayarlar[modelData]
                    text: "AYAR " + modelData + ": " + Theme.num(a.varsayilan, 2) + " (" + Theme.num(a.en_az, 2) + " … " + Theme.num(a.en_cok, 2) + ", adım " + Theme.num(a.adim, 2) + ")"
                    color: Theme.textSecondary; font.pixelSize: 13; font.family: Theme.monoFont
                }
            }
            Row {
                spacing: 8
                AfButton {
                    objectName: "block_attach"
                    text: nb.work.state === "testing" ? "Sınanıyor…" : "Tak"
                    primary: nb.work.state !== "testing"
                    fontSize: 14; implicitHeight: 26
                    enabled: nb.chainThere && !nb.locked && nb.work.state !== "testing" && nb.readError === ""
                    tip: "Zincir dosyayı sınar; o arada eski blok çalışmayı sürdürür"
                    onClicked: {
                        blockFile.read(nb.path, settings.visionDir)   // the card as the file is now (r5 N)
                        nb.root.attachBlock(nb.slot, nb.path)
                    }
                }
                AfButton {
                    objectName: "block_builtin"
                    text: "Preset'in kendi bloğuna dön"
                    fontSize: 14; implicitHeight: 26
                    visible: nb.runningFile !== null
                    enabled: nb.chainThere && !nb.locked && nb.work.state !== "testing"
                    onClicked: nb.root.attachBlock(nb.slot, "yerlesik")
                }
            }
        }
        // the chain's answer to "Tak" (and a refused template)
        Rectangle {
            objectName: "block_result"
            visible: nb.work.state === "ok" || nb.work.state === "refused" || nb.work.state === "testing"
            width: parent.width
            height: resultText.implicitHeight + 10
            radius: 3
            color: nb.work.state === "refused" ? "#4d1a1e" : nb.work.state === "ok" ? "#173d22" : "#2e2e2e"
            border.color: nb.work.state === "refused" ? Theme.bad : "transparent"
            Text {
                id: resultText
                x: 6; y: 5
                width: parent.width - 12
                wrapMode: Text.WordWrap
                text: nb.work.state === "refused" ? "Takılmadı: " + (nb.work.mesaj || "") + " · eski blok çalışmayı sürdürüyor"
                      : nb.work.mesaj || ""
                color: nb.work.state === "refused" ? "#ffb3b8" : Theme.textPrimary
                font.pixelSize: 14
            }
        }
        // the running file block's settings: one slider each (limits from its card, value from the status)
        Column {
            visible: nb.runningFile !== null
            width: parent.width
            spacing: 2
            Text {
                width: parent.width; wrapMode: Text.WordWrap
                text: nb.runningFile ? "Çalışan dosya: " + settings.shortPath(nb.runningFile.path || "") + (nb.runningFile.author ? " · " + nb.runningFile.author : "")
                                       + (nb.runningFile.sha256 ? " · " + String(nb.runningFile.sha256).substring(0, 12) : "") : ""
                color: Theme.textSecondary; font.pixelSize: 13
            }
            Repeater {
                // the limits come from the running file's card (read once, kept while other files are read)
                model: nb.runningSettings.length
                Column {
                    width: parent.width
                    readonly property string name: nb.runningSettings[index] || ""
                    readonly property var a: nb.runningCard.ayarlar ? nb.runningCard.ayarlar[name] || ({}) : ({})
                    readonly property real current: nb.info.ayarlar && nb.info.ayarlar[name] !== undefined ? nb.info.ayarlar[name] : a.varsayilan
                    Text { text: parent.name + ": " + Theme.num(slider.value, 2); color: Theme.textPrimary; font.pixelSize: 14 }
                    AfSlider {
                        id: slider
                        objectName: "block_setting_" + parent.name
                        width: parent.width
                        from: parent.a.en_az; to: parent.a.en_cok; stepSize: parent.a.adim
                        value: parent.current
                        enabled: !nb.locked
                        onPressedChanged: if (!pressed) nb.root.setBlockSetting(nb.slot, parent.name, value)
                    }
                }
            }
        }
    }
    // the running file's card, for its sliders' limits: read once when it is not the file read last
    readonly property string runningPath: runningFile && runningFile.path ? runningFile.path : ""
    readonly property var runningCard: runningPath !== "" ? (blockFile.revision, blockFile.cardOf(runningPath)) : ({})
    // the setting names as text: the window gives a new status five times a second, the sliders stay (spec 14a)
    readonly property string runningSettingsText: runningCard.ayarlar ? Object.keys(runningCard.ayarlar).join("\n") : ""
    readonly property var runningSettings: runningSettingsText === "" ? [] : runningSettingsText.split("\n")
    onRunningPathChanged: if (runningPath !== "" && blockFile.cardOf(runningPath).yazan === undefined && !blockFile.readingOf(runningPath)
                              && blockFile.errorOf(runningPath) === "")
                              blockFile.read(runningPath, settings.visionDir)
}
