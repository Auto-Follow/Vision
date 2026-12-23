// The small window of a second opening: the interface is already open, nothing else was started.
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Window 2.15
import "."

ApplicationWindow {
    id: w
    visible: true
    width: 460
    height: column.height + 40
    minimumWidth: width; maximumWidth: width
    minimumHeight: height; maximumHeight: height
    title: "Auto-Follow arayüzü"
    color: Theme.card
    Shortcut { sequences: ["Escape", "Return", "Enter"]; onActivated: w.close() }
    Column {
        id: column
        x: 20; y: 20
        width: w.width - 40
        spacing: 12
        Text { text: "Arayüz zaten açık"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 18 }
        Text {
            width: column.width
            wrapMode: Text.WordWrap
            text: "İkinci pencere açılmadı: ikisi birden çalışırsa ilkine canlı değerler gelmez.\n"
                  + "Açık olan pencereye geç. Göremiyorsan onu kapatıp yeniden aç."
            color: Theme.textSecondary
            font.pixelSize: 14
        }
        AfButton { objectName: "already_open_ok"; text: "Tamam"; primary: true; onClicked: w.close() }
    }
}
