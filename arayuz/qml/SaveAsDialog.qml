// "Farklı kaydet…" (spec 12; Vision m12 §31, y7): the preset under a name of one's own, into
// ~/auto_follow_kayitlar/tarifler/. The chain checks the name (git's names are not free; letters, digits, _ and -) and
// answers with a suggestion; a name already used asks "Üstüne yazılsın mı?" (main.qml, ConfirmDialog).
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Popup {
    id: d
    objectName: "saveAsDialog"
    property var root
    parent: Overlay.overlay
    x: (parent.width - width) / 2
    y: Math.max(20, (parent.height - height) / 3)
    width: 500
    padding: 18
    modal: true
    background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 6 }
    readonly property var answer: root.saveAsAnswer
    property bool sent: false

    function ask(defaultName) { nameField.text = defaultName; noteField.text = ""; sent = false; open(); nameField.selectAll(); nameField.forceActiveFocus() }
    function accept() {
        if (nameField.text.trim() === "") return
        sent = true
        root.savePresetAs(nameField.text.trim(), noteField.text.trim(), false)
    }
    // the chain's answer: saved → close; refused → its reason and its suggestion stay here
    onAnswerChanged: {
        if (!sent || answer.tamam === undefined) return
        if (answer.tamam === true || answer.var === true) close()
        else if (answer.oneri) nameField.text = answer.oneri
    }

    contentItem: Column {
        spacing: 10
        Text { text: "Preset'i farklı kaydet"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 18 }
        Text {
            width: d.availableWidth
            wrapMode: Text.WordWrap
            text: "Şimdi çalışan blokların seçenekleri ve ayarları kendi adınla ~/auto_follow_kayitlar/tarifler/'e yazılır "
                  + "(\"senin\"); git'teki preset'ler (\"herkeste aynı\") değişmez. Açmak: vision_zinciri <ad>."
            color: Theme.textSecondary
            font.pixelSize: 14
        }
        Text { text: "Ad (harf, rakam, _ ve -)"; color: Theme.textSecondary; font.pixelSize: 14 }
        AfTextField {
            id: nameField
            objectName: "save_as_name"
            width: d.availableWidth
            refused: d.sent && d.answer.tamam === false && d.answer.var !== true
            onAccepted: d.accept()
        }
        Text { text: "Açıklama (isteğe bağlı, tek satır)"; color: Theme.textSecondary; font.pixelSize: 14 }
        AfTextField { id: noteField; objectName: "save_as_note"; width: d.availableWidth; onAccepted: d.accept() }
        Text {
            visible: d.sent
            width: d.availableWidth
            wrapMode: Text.WordWrap
            text: d.answer.mesaj ? d.answer.mesaj : "zincire soruluyor…"
            color: d.answer.tamam === false ? "#ff8a92" : Theme.textMuted
            font.pixelSize: 14
        }
        Row {
            spacing: 8
            AfButton { objectName: "save_as_yes"; text: "Kaydet"; primary: true; enabled: nameField.text.trim() !== ""; onClicked: d.accept() }
            AfButton { objectName: "save_as_no"; text: "Vazgeç"; onClicked: d.close() }
        }
    }
}
