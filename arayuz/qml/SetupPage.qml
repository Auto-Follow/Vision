// Kurulum (spec 3b, kararlar K14): what QGC keeps under Vehicle Setup and its application settings. At the left the
// settings (once a window), at the right the setup check (spec 13, task group 4B: m06's sim_kur --denetle; the interface
// only runs it and never repairs anything).
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "."

Item {
    id: page
    property var root
    readonly property alias settingsForm: settingsContent   // not "settings": that name is the AppSettings everywhere

    RowLayout {
        anchors.fill: parent
        spacing: 8
        SettingsContent {
            id: settingsContent
            root: page.root
            Layout.fillHeight: true
            Layout.preferredWidth: Math.max(520, Math.min(780, page.width * 0.48))
        }
        Rectangle {
            objectName: "setup_check"
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: Theme.card
            radius: 4
            border.color: "#303030"
            Column {
                x: 16; y: 16
                width: parent.width - 32
                spacing: 6
                Text { text: "Kurulum denetimi"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 15 }
                Text {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: "PX4'ün derlemesi, kur.sh'ın bağladıkları, Gazebo eklentileri, kısa komutlar, Python ortamı ve disk: "
                          + "m06'nın sim_kur --denetle'si ✓ / uyarı / HATA satırlarıyla ve ne yapılması gerektiğiyle söyler. "
                          + "Arayüz yalnız çalıştırır, hiçbir şeyi düzeltmez."
                    color: Theme.textSecondary
                    font.pixelSize: 12
                }
                Text {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: "Bu bölüm bir sonraki görev grubunda (4B) dolar."
                    color: Theme.textMuted
                    font.pixelSize: 12
                }
            }
        }
    }
}
