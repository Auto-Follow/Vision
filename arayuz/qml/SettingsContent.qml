// Ayarlar, on the Kurulum page (spec 1, 3b; once a window under the Paneller menu): the Autopilot folder, QGroundControl
// and PlotJuggler (found first in ~/Applications and ~/Desktop), the ports and addresses the interface listens on, and
// the video source of the real flight mode. A value is checked and saved when the field is left (Enter or Tab); a
// refused value keeps the old one. Arayüz ölçeği (ol, as QGC's UI Scaling) is chosen and saved with "Uygula", which
// opens the interface again: Qt scales the whole window only when it opens (ui_scale.h).
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Rectangle {
    id: sd
    objectName: "settings_content"
    property var root
    color: Theme.card
    radius: 4
    border.color: "#303030"
    readonly property int padding: 16
    readonly property int labelW: Math.min(270, Math.round(form.width * 0.42))   // narrower on a small screen

    // name, label, note; "path" fields show "~/"
    readonly property var fields: [
        { name: "autopilotDir", label: "Autopilot klasörü", path: true,
          note: "Simi açmak (make), px4-commander ve rota dosyaları buradan. Worktree de seçilebilir." },
        { name: "visionDir", label: "Vision klasörü", path: true,
          note: "Blok kartları (config/bloklar) ve preset'ler (config/tarifler) buradan; yerel kopya da seçilebilir. Arayüz yeniden açılınca geçerli olur." },
        { name: "chainCommand", label: "Zinciri başlatan komut", path: false,
          note: "Preset'le çalıştırılır: <komut> <preset> (varsayılan vision_zinciri)." },
        { name: "qgcPath", label: "QGroundControl", path: true,
          note: "\"QGC'yi aç\" bunu çalıştırır. Önce ~/Applications, sonra ~/Desktop'ta aranır." },
        { name: "plotJugglerPath", label: "PlotJuggler", path: true, note: "Kayıtlar panelinin \"PlotJuggler'da aç\"ı." },
        { name: "mavlinkPort", label: "QGC'nin MAVLink yönlendirmesi (port)", path: false,
          note: "QGC'de: Application Settings → Telemetry → MAVLink Forwarding, localhost:<bu port>." },
        { name: "visionStatusPort", label: "Vision zincirinin durumu (port)", path: false, note: "Zincirin durum paketleri (UDP JSON)." },
        { name: "visionCommandAddress", label: "Vision zincirinin ayar kanalı", path: false, note: "<ip>:<port>; confidence eşiği, model ve blok istekleri." },
        { name: "bridgePort", label: "PX4 köprüsünün mesajı (port)", path: false, note: "sim_px4_kopru'nun Takip modu ve Dron mesajları (UDP JSON; yalnız sim)." },
        { name: "bridgeRequestAddress", label: "PX4 köprüsünün istek kanalı", path: false, note: "<ip>:<port>; Follow Target isteği." },
        { name: "realVideoPort", label: "Gerçek uçuş görüntüsü (H.264 UDP portu)", path: false,
          note: "Varsayım: Pi'den H.264/RTP gelir. Gerçek uçuşta görüntü aktarımı henüz yok." },
        { name: "world", label: "Gazebo dünyası", path: false, note: "Simdeki dünyanın adı (topic'lerin başı)." },
        { name: "droneModel", label: "Dronun Gazebo'daki adı", path: false, note: "Kameranın topic'i bundan kurulur." }
    ]
    property var errors: ({})
    // Arayüz ölçeği: the chosen percent, the reason a choice was refused, the row's note
    readonly property alias scaleBox: scaleBox
    readonly property alias scaleApply: scaleApply
    readonly property int chosenScale: scaleBox.currentIndex >= 0 ? uiScale.percents[scaleBox.currentIndex] : uiScale.selected
    property string scaleError: ""
    readonly property string screenText: Qt.application.screens.length > 1 ? "Bağlı ekranların en küçüğüne" : "Bu ekrana"
    readonly property string scaleNote: scaleError !== "" ? scaleError
        : uiScale.source === "komut" ? "Bu açılışta komut satırından verildi (--olcek; kaydedilmez)."
          + (uiScale.applied < uiScale.selected ? " " + screenText + " en çok %" + uiScale.largest + " sığar: %" + uiScale.applied + " uygulandı." : "")
        : uiScale.source === "ortam" ? "QT_SCALE_FACTOR ortam değişkeni verildi (%" + uiScale.applied + "); bu ayar kullanılmıyor."
        : (uiScale.largest > 0 && chosenScale > uiScale.largest
           ? screenText + " en çok %" + uiScale.largest + " sığar: %" + chosenScale + " seçilince %" + uiScale.largest
             + " uygulanır (daha büyük ekranda %" + chosenScale + "). " : "")
          + "Yazı, düğme ve paneller birlikte büyür ya da küçülür (QGC'deki UI Scaling gibi). Ölçek yalnız açılışta "
          + "uygulanabilir: Uygula arayüzü kapatıp yeniden açar; sim, zincir ve kayıt sürer."
    function applyScale() {
        var percent = chosenScale
        var reason = settings.set("uiScale", percent)
        if (reason === "") {
            reason = uiScale.restart()
            if (reason !== "") reason = "Kaydedildi (yeniden açılınca geçerli), ama: " + reason
        }
        scaleError = reason
        if (reason !== "") { sd.root.logEvent("Arayüz ölçeği: " + reason, 2); return }
        sd.root.logEvent("Arayüz ölçeği %" + percent + ": arayüz yeniden açılıyor (sim, zincir ve kayıt sürer)", 1)
        sd.root.closeKeepingAll()   // a restart: no question, everything goes on
    }
    property int revision: 0      // re-reads the values after a save
    function shown(name, isPath) {
        var v = settings.value(name)
        return isPath ? settings.shortPath(String(v)) : String(v)
    }
    function save(name, text) {
        var reason = settings.set(name, text)
        var e = Object.assign({}, errors)
        e[name] = reason
        errors = e
        revision++
        if (reason === "") {
            sd.root.logEvent("Ayar kaydedildi: " + name + (settings.needsRestart(name) ? " (arayüz yeniden açılınca geçerli)" : ""), 1)
        }
    }

    Flickable {
        id: flick
        anchors { fill: parent; margins: sd.padding }
        clip: true
        contentHeight: form.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: form.implicitHeight > flick.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
        Column {
            id: form
            width: flick.width - 12
            spacing: 6
            Text { text: "Ayarlar"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 17 }
            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                text: "Alandan çıkınca (Enter ya da Tab) denetlenir ve kaydedilir; geçmeyen değerde eskisi kalır. Portlar ve "
                      + "adlar arayüz yeniden açılınca geçerli olur."
                color: Theme.textSecondary
                font.pixelSize: 14
            }
            Column {
                width: form.width
                spacing: 2
                Row {
                    spacing: 10
                    Text {
                        width: sd.labelW
                        height: 28
                        verticalAlignment: Text.AlignVCenter
                        text: "Arayüz ölçeği"
                        color: Theme.textPrimary
                        font.pixelSize: 14
                        elide: Text.ElideRight
                    }
                    AfComboBox {
                        id: scaleBox
                        objectName: "setting_uiScale"
                        width: 110
                        implicitHeight: 28
                        model: uiScale.percents.map(function (p) { return "%" + p })
                        currentIndex: uiScale.percents.indexOf(uiScale.selected)
                        displayText: currentIndex >= 0 ? currentText : "%" + uiScale.selected
                        enabled: uiScale.source === "ayar"
                        onActivated: sd.scaleError = ""
                    }
                    AfButton {
                        id: scaleApply
                        objectName: "setting_uiScale_apply"
                        text: "Uygula"
                        primary: enabled
                        enabled: scaleBox.enabled && sd.chosenScale !== uiScale.selected
                        onClicked: sd.applyScale()
                    }
                }
                Text {
                    x: sd.labelW + 10
                    width: parent.width - sd.labelW - 10
                    wrapMode: Text.WordWrap
                    text: sd.scaleNote
                    color: sd.scaleError !== "" ? "#ff8a92" : Theme.textMuted
                    font.pixelSize: 13
                }
            }
            // the introduction tour again (IntroTour; it opens by itself only at the first opening in the sim)
            Column {
                width: form.width
                spacing: 2
                Row {
                    spacing: 10
                    Text {
                        width: sd.labelW
                        height: 28
                        verticalAlignment: Text.AlignVCenter
                        text: "Tanıtım turu"
                        color: Theme.textPrimary
                        font.pixelSize: 14
                        elide: Text.ElideRight
                    }
                    AfButton { objectName: "setting_tour"; text: "Turu başlat"; onClicked: sd.root.startTour() }
                }
                Text {
                    x: sd.labelW + 10
                    width: parent.width - sd.labelW - 10
                    wrapMode: Text.WordWrap
                    text: "Ekrandaki parçaları adım adım gösterir (~1 dk). Simde ilk açılışta bir kez kendiliğinden açılır; "
                          + "Yardım (F1) içinden de açılır."
                    color: Theme.textMuted
                    font.pixelSize: 13
                }
            }
            Repeater {
                model: sd.fields
                Column {
                    id: fieldRow
                    width: form.width
                    spacing: 2
                    readonly property string reason: sd.errors[modelData.name] || ""
                    Row {
                        spacing: 10
                        Text {
                            width: sd.labelW
                            height: 28
                            verticalAlignment: Text.AlignVCenter
                            text: modelData.label
                            color: Theme.textPrimary
                            font.pixelSize: 14
                            elide: Text.ElideRight
                        }
                        AfTextField {
                            objectName: "setting_" + modelData.name
                            width: fieldRow.width - sd.labelW - 10
                            text: { sd.revision; return sd.shown(modelData.name, modelData.path) }
                            refused: fieldRow.reason !== ""
                            enabled: !settings.isOverridden(modelData.name)
                            onEditingFinished: if (text !== sd.shown(modelData.name, modelData.path)) sd.save(modelData.name, text)
                        }
                    }
                    Text {
                        x: sd.labelW + 10
                        width: fieldRow.width - sd.labelW - 10
                        wrapMode: Text.WordWrap
                        text: fieldRow.reason !== "" ? fieldRow.reason
                              : settings.isOverridden(modelData.name) ? "Bu açılışta komut satırından verildi (kaydedilmez)."
                              : modelData.note
                        color: fieldRow.reason !== "" ? "#ff8a92" : Theme.textMuted
                        font.pixelSize: 13
                    }
                }
            }
            Text {
                topPadding: 6
                width: parent.width
                elide: Text.ElideMiddle
                text: "Dosya: " + settings.shortPath(appInfo.layoutFile)
                color: Theme.textMuted
                font.pixelSize: 13
                font.family: Theme.monoFont
            }
        }
    }
}
