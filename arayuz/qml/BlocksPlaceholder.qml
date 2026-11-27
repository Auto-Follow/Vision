// The place of the Bloklar panel. The block design is being written again (27.11: every stage, with its input,
// output, settings, alternatives, code and owner, as a block of its own); until it is, this panel only keeps its
// place in the layout and says so. Nothing here shows or changes the chain.
import QtQuick 2.15
import "."

Panel {
    id: p
    property var root
    heading: "Bloklar"
    subtitle: "yeni blok tasarımı bekleniyor"

    Text {
        anchors.centerIn: parent
        width: parent.width - 40
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        text: "Bloklar paneli, blokların yeni tasarımı yazılınca gelir: her aşama (kare alma, kutu bulma, seçme, yön, "
              + "bozma, gönderme) girdisi, çıktısı, ayarları ve alternatifleriyle ayrı bir blok olacak."
        color: Theme.textMuted
        font.pixelSize: 13
    }
}
