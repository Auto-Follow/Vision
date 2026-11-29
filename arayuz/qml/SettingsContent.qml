// "Ayarlar…" (under the Paneller menu, spec 1): the Autopilot folder, QGroundControl and PlotJuggler (found first in
// ~/Applications and ~/Desktop), the ports and addresses the interface listens on, and the video source of the real
// flight mode. A value is checked and saved when the field is left (Enter or Tab); a refused value keeps the old one.
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Popup {
    id: sd
    objectName: "settingsDialog"
    property var root
    parent: Overlay.overlay
    x: (parent.width - width) / 2
    y: Math.max(20, (parent.height - height) / 2)
    width: Math.min(780, parent.width - 40)
    height: Math.min(form.implicitHeight + 2 * padding + 4, parent.height - 40)   // the form scrolls when the window is small
    padding: 18
    modal: true
    background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 6 }

    // name, label, note; "path" fields show "~/"
    readonly property var fields: [
        { name: "autopilotDir", label: "Autopilot klasörü", path: true,
          note: "Simi açmak (make), px4-commander ve rota dosyaları buradan. Worktree de seçilebilir." },
        { name: "visionDir", label: "Vision klasörü", path: true,
          note: "Blok kartları (config/bloklar) ve preset'ler (config/tarifler) buradan; yerel kopya da seçilebilir. Yeniden açınca." },
        { name: "chainCommand", label: "Zinciri başlatan komut", path: false,
          note: "Preset'le çalıştırılır: <komut> <preset> (varsayılan vision_zinciri)." },
        { name: "qgcPath", label: "QGroundControl", path: true,
          note: "\"QGC'yi aç\" bunu çalıştırır. Önce ~/Applications, sonra ~/Desktop'ta aranır." },
        { name: "plotJugglerPath", label: "PlotJuggler", path: true, note: "Kayıtlar panelinin \"PlotJuggler'da aç\"ı." },
        { name: "mavlinkPort", label: "QGC'nin MAVLink yönlendirmesi (port)", path: false,
          note: "QGC'de: Uygulama Ayarları → MAVLink → MAVLink yönlendirme, localhost:<bu port>." },
        { name: "visionStatusPort", label: "Vision zincirinin durumu (port)", path: false, note: "Zincirin durum paketleri (UDP JSON)." },
        { name: "visionCommandAddress", label: "Vision zincirinin ayar kanalı", path: false, note: "<ip>:<port>; confidence eşiği, model ve blok istekleri." },
        { name: "bridgePort", label: "PX4 köprüsünün mesajı (port)", path: false, note: "sim_px4_kopru'nun Takip modu ve Dron mesajları (UDP JSON; yalnız sim)." },
        { name: "bridgeRequestAddress", label: "PX4 köprüsünün istek kanalı", path: false, note: "<ip>:<port>; Follow Target isteği." },
        { name: "realVideoPort", label: "Gerçek uçuş görüntüsü (H.264 UDP portu)", path: false,
          note: "Varsayım: Pi'den H.264/RTP gelir (m24 yazılınca güncellenecek)." },
        { name: "world", label: "Gazebo dünyası", path: false, note: "Simdeki dünyanın adı (topic'lerin başı)." },
        { name: "droneModel", label: "Dronun Gazebo'daki adı", path: false, note: "Kameranın topic'i bundan kurulur." }
    ]
    property var errors: ({})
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

    contentItem: Flickable {
        clip: true
        contentHeight: form.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: form.implicitHeight > sd.availableHeight ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
        Column {
            id: form
            width: sd.availableWidth - 12
            spacing: 6
            Text { text: "Ayarlar"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 17 }
            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                text: "Alandan çıkınca (Enter ya da Tab) denetlenir ve kaydedilir; geçmeyen değerde eskisi kalır. Portlar ve "
                      + "adlar arayüz yeniden açılınca geçerli olur."
                color: Theme.textSecondary
                font.pixelSize: 12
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
                            width: 270
                            height: 28
                            verticalAlignment: Text.AlignVCenter
                            text: modelData.label
                            color: Theme.textPrimary
                            font.pixelSize: 13
                            elide: Text.ElideRight
                        }
                        AfTextField {
                            objectName: "setting_" + modelData.name
                            width: fieldRow.width - 280
                            text: { sd.revision; return sd.shown(modelData.name, modelData.path) }
                            refused: fieldRow.reason !== ""
                            enabled: !settings.isOverridden(modelData.name)
                            onEditingFinished: if (text !== sd.shown(modelData.name, modelData.path)) sd.save(modelData.name, text)
                        }
                    }
                    Text {
                        x: 280
                        width: fieldRow.width - 280
                        wrapMode: Text.WordWrap
                        text: fieldRow.reason !== "" ? fieldRow.reason
                              : settings.isOverridden(modelData.name) ? "Bu açılışta komut satırından verildi (kaydedilmez)."
                              : modelData.note
                        color: fieldRow.reason !== "" ? "#ff8a92" : Theme.textMuted
                        font.pixelSize: 11
                    }
                }
            }
            Text {
                topPadding: 6
                width: parent.width
                elide: Text.ElideMiddle
                text: "Dosya: " + settings.shortPath(appInfo.layoutFile)
                color: Theme.textMuted
                font.pixelSize: 11
                font.family: Theme.monoFont
            }
            AfButton { objectName: "settings_close"; text: "Kapat"; onClicked: sd.close() }
        }
    }
}
