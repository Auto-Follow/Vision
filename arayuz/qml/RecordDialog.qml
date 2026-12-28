// "● Kayıt" (spec 8): the trial's name, then sim_kayit <name> runs in a session of its own and writes the trial into
// ~/auto-follow-kayitlar/denemeler/<date>_<time>_<name>/. Pressing "■" on the strip again stops it with Ctrl+C.
// An optional purpose goes to sim_kayit's --amac, onto the trial's card (Kayıtlar shows it on the name);
// empty at every opening, no option when it is empty.
// The camera's video: the options of the catalogue's Kayıt card (sim_kayit --video), the stream at every opening.
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Popup {
    id: d
    objectName: "recordDialog"
    property var root
    parent: Overlay.overlay
    x: (parent.width - width) / 2
    y: Math.max(20, (parent.height - height) / 3)
    width: 480
    padding: 18
    modal: true
    background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 6 }

    readonly property string clean: records.cleanName(nameField.text)
    readonly property string purpose: purposeField.text.trim()
    readonly property var videoOptions: root && root.catalogCards.kayit && root.catalogCards.kayit.options ? root.catalogCards.kayit.options : []
    property string video: "yayin"
    function ask(defaultName) { nameField.text = defaultName; purposeField.text = ""; video = "yayin"; open(); nameField.selectAll(); nameField.forceActiveFocus() }
    function accept() { if (clean === "") return; close(); root.startRecording(clean, purpose, video) }

    contentItem: Column {
        spacing: 10
        Text { text: "Denemeyi kaydet"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 18 }
        Text {
            width: d.availableWidth
            wrapMode: Text.WordWrap
            text: "PX4'ün kaydı (ULog), ground truth, kamera videosu ve olaylar tek klasöre yazılır. Durdurmak için şeritteki ■'e bas "
                  + "(Ctrl+C ile aynı); özeti sim_kayit yazar. Arayüzü kapatırken kayıt sürüyorsa sorulur; Simi kapat önce kaydı durdurur."
            color: Theme.textSecondary
            font.pixelSize: 14
        }
        Text { text: "Denemenin adı"; color: Theme.textSecondary; font.pixelSize: 14 }
        AfTextField {
            id: nameField
            objectName: "record_name"
            width: d.availableWidth
            refused: d.clean === ""
            onAccepted: d.accept()
        }
        Text {
            width: d.availableWidth
            wrapMode: Text.WordWrap
            text: "Klasör: " + settings.shortPath(records.root) + "/<tarih>_<saat>_" + (d.clean !== "" ? d.clean : "…")
                  + (d.clean !== nameField.text.trim() && d.clean !== "" ? "   (yalnız harf, rakam, _ ve -)" : "")
            color: Theme.textMuted
            font.pixelSize: 14
        }
        Text { text: "Amaç (isteğe bağlı; kayıt kartına yazılır)"; color: Theme.textSecondary; font.pixelSize: 14 }
        AfTextField {
            id: purposeField
            objectName: "record_purpose"
            width: d.availableWidth
            placeholderText: "ör. FLW_TGT_MAX_VEL 5 ile"
            placeholderTextColor: Theme.textMuted
            onAccepted: d.accept()
        }
        Text { visible: videoBox.visible; text: "Kamera videosu"; color: Theme.textSecondary; font.pixelSize: 14 }
        AfComboBox {
            id: videoBox
            objectName: "record_video"
            visible: d.videoOptions.length > 0   // no catalogue read: sim_kayit's own default
            width: d.availableWidth
            model: d.videoOptions.map(function (o) { return o.name })
            currentIndex: d.videoOptions.findIndex(function (o) { return o.option === d.video })
            onActivated: d.video = d.videoOptions[index].option
        }
        Text {
            objectName: "record_video_note"
            visible: d.video === "yok"
            width: d.availableWidth
            wrapMode: Text.WordWrap
            text: "Bu deneme kayıttan oynatılamaz, karşılaştırmada yan yana videosu olmaz."
            color: Theme.warn; font.pixelSize: 14
        }
        Text {
            width: d.availableWidth
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText // a purpose with <b> is shown as it was typed
            text: "Terminalde: sim_kayit " + d.clean + (d.purpose !== "" ? " --amac=" + d.root.terminalWord(d.purpose) : "")
                  + (d.video !== "yayin" ? " --video=" + d.video : "")
            color: Theme.textMuted; font.family: Theme.monoFont; font.pixelSize: 14
        }
        Row {
            spacing: 8
            AfButton { objectName: "record_dialog_yes"; text: "● Kaydet"; danger: true; enabled: d.clean !== ""; onClicked: d.accept() }
            AfButton { objectName: "record_dialog_no"; text: "Vazgeç"; onClicked: d.close() }
        }
    }
}
