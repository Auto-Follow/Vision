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
        text: "Bloklar paneli (pipeline) açık bloklar tasarımına göre geliyor: Kamera → İnsanı bul → Hedefi seç → "
              + "Pikselden yön → Gecikme / gürültü → PX4'e gönder → Takip modu → Dron; her slot'ta seçenekler."
        color: Theme.textMuted
        font.pixelSize: 13
    }
}
