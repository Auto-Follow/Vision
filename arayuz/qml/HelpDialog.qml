// F1 (spec 1): what the lamps mean, the shortcuts, and the short terminal equivalent of every job the interface does
// (the interface never shows a long command line; whoever prefers the terminal types these).
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Popup {
    id: hp
    objectName: "helpDialog"
    property var root
    parent: Overlay.overlay
    x: (parent.width - width) / 2
    y: Math.max(20, (parent.height - height) / 2)
    width: Math.min(820, parent.width - 40)
    height: Math.min(body.implicitHeight + 36, parent.height - 40)
    padding: 18
    modal: true
    background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 6 }

    component Heading: Text { color: Theme.textPrimary; font.bold: true; font.pixelSize: 15; topPadding: 6 }
    component Pairs: Grid {
        property var pairs: []
        property int keyWidth: 260
        columns: 2
        columnSpacing: 16
        rowSpacing: 5
        Repeater {
            model: parent.pairs
            Text {
                width: index % 2 === 0 ? parent.keyWidth : hp.availableWidth - parent.keyWidth - 24
                text: modelData
                wrapMode: Text.WordWrap
                color: index % 2 === 0 ? "#9fd0f2" : Theme.textPrimary
                font.family: index % 2 === 0 ? Theme.monoFont : "Ubuntu"
                font.pixelSize: 14
            }
        }
    }

    contentItem: Flickable {
        clip: true
        contentHeight: body.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        Column {
            id: body
            width: hp.availableWidth - 12
            spacing: 8
            Row {
                spacing: 10
                Text { text: "Yardım"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 19 }
                Text { anchors.baseline: parent.children[0].baseline; text: "Esc ile kapanır"; color: Theme.textMuted; font.pixelSize: 14 }
            }
            // the introduction tour again (IntroTour): this window closes, the tour starts in Uçuş
            Row {
                spacing: 10
                AfButton { objectName: "help_tour"; text: "Tanıtım turunu başlat"; primary: true; onClicked: hp.root.startTour() }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "ekrandaki parçaları adım adım gösterir (~1 dk)"
                    color: Theme.textMuted
                    font.pixelSize: 14
                }
            }
            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                color: Theme.textSecondary
                text: "Bu arayüz simde ve gerçek uçuşta aynıdır; üst şeritte modu seçin (gerçek uçuşta sime özgü paneller ve "
                      + "düğmeler gizlenir). Arayüz çökerse sim, PX4, Vision zinciri ve kayıt sürer. Simde kapatırken bunlar "
                      + "çalışıyorsa sorar: Hepsini durdur ve kapat (sırayla kayıt, zincir, PX4, Gazebo ve sim yardımcıları), Açık "
                      + "bırak ve kapat ya da Vazgeç; arayüzü açtığınız terminal kapanırsa ya da orada Ctrl+C'ye basarsanız sormadan "
                      + "hepsini durdurup kapanır. Durum → Simi kapat da aynı sırayla durdurur. PX4 bilgisi QGC'nin MAVLink "
                      + "yönlendirmesinden okunur (QGC → Application Settings → "
                      + "Telemetry → MAVLink Forwarding: açın, adres localhost:14445; bir kez yapılır). Soldaki çubuk görünümü seçer "
                      + "(Ctrl+1…4): Uçuş (kamera, Üstten görünüm, Sayılar, Rota), Bloklar (pipeline ve blok ayrıntısı), Kayıtlar, "
                      + "Kurulum (Ayarlar ve Kurulum denetimi). Paneller ☰ Paneller menüsünden ya da başlıktaki × ile açılıp kapanır; "
                      + "düzen her mod ve görünüm için ayrı hatırlanır. Yazılar küçük ya da büyük gelirse: Kurulum → Ayarlar → "
                      + "Arayüz ölçeği (QGC'deki UI Scaling gibi; Uygula arayüzü yeniden açar, sim sürer)."
            }

            Heading { text: "Durum lambası" }
            Row {
                spacing: 18
                Repeater {
                    model: [[0, "iyi"], [2, "uyarı (ör. sim yavaş, QGC kapalı)"], [3, "arıza"], [1, "bilgi yok (sorun sayılmaz)"]]
                    Row {
                        spacing: 6
                        Rectangle { y: 4; width: 10; height: 10; radius: 5; color: Theme.levelColor(modelData[0]) }
                        Text { text: modelData[1]; color: Theme.textPrimary; font.pixelSize: 14 }
                    }
                }
            }
            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                color: Theme.textSecondary
                text: "Her şey iyiyse tek yeşil \"Durum\" yanar; değilse en kötü kalemin adı ve \"+n\" (kaç sorun daha) görünür. "
                      + "Üstüne gelince ayrıntı açılır: Sim (çalışıyor / duraklatıldı / hız: gerçek zamana oranı, 0,95'in altı sarı), "
                      + "PX4 (son 3 sn'de kalp atışı), Uçuş modu, Hedef bilgisi (yönü kim gönderiyor; simde Follow Target için insanın "
                      + "konumunu paylaşan sim_konum_paylas da sayılır, takipte etkin modun istediği yoksa turuncu), Motorlar (yükseklikle), "
                      + "Kamera (FPS); gerçek uçuşta ayrıca Batarya ve Telsiz. Bağlantı göstergesinin sağında dronun arm durumu, "
                      + "Mission Planner'daki gibi: DISARMED (motorlar kapalı) ya da ARMED (motorlar dönebilir; arm'dan sonraki 8 sn "
                      + "büyük); PX4'ün kalp atışı yokken gri \"—\"."
            }

            Heading { text: "Kısayollar" }
            Pairs {
                keyWidth: 120
                pairs: ["F1", "Bu pencere",
                        "Ctrl+D", "Ölçüm katmanı: arayüzün kendi hızı (pencere gecikmesi, kare süresi)",
                        "Ctrl+,", "Ayarlar",
                        "Ctrl+Q", "Arayüzü kapat (yalnız simde; arkada çalışanlar varsa önce sorar)",
                        "P", "Simi duraklat / sürdür (yalnız simde)",
                        "N", "Simi tek adım ilerlet (yalnız simde)",
                        "W A S D", "İnsanı yürüt (\"İnsanı klavyeyle yönet\" paneli açıkken; Shift koşu, bırakınca durur)",
                        "Esc", "Açık pencereyi kapat"]
            }

            Heading { text: "Simi aç" }
            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                color: Theme.textSecondary
                text: "Açmadan önce kurulum denetlenir (Kurulum denetimi'nin PX4, bağlar ve eklentiler kısmı). PX4 yeniden "
                      + "derlenmişse ya da git pull'la yeni bir dünya, model ya da eklenti geldiyse arayüz kur.sh'ı kendisi "
                      + "çalıştırır, sonra simi açar; Olaylar'da \"kur.sh çalıştırılıyor…\" ve \"kur.sh bitti\" görünür. kur.sh "
                      + "başarısızsa ya da PX4 hiç derlenmemişse sim açılmaz, Simi aç penceresi nedenini ve ne yapılacağını yazar. "
                      + "\"PX4 SITL\" terminali PX4 açılmadan (ya da açılır açılmaz) kapanırsa Simi aç penceresi yeniden açılır: "
                      + "kaç sn sonra kapandığı, çıkış kodu ve terminalin son satırları orada ve Olaylar'dadır. Terminalin tamamı "
                      + "~/auto_follow_kayitlar/arayuz/gunluk/sim_terminal_<tarih>.log dosyasındadır."
            }

            Heading { text: "Terminalde aynısı (kısa karşılıklar)" }
            Pairs {
                pairs: ["HEADLESS=1 make px4_sitl gz_x500_kamera_35_duz_alan", "Simi aç (Autopilot klasöründe; insan boyu için önüne INSAN_BOYU=1.85). "
                        + "HEADLESS=1 Gazebo'nun kendi penceresini açmaz: Simi aç'ta \"Gazebo penceresi\" kutusu boşken böyledir, "
                        + "pencere sonradan Paneller → Gazebo penceresini aç ile açılır",
                        "KAMERA_BOYUTU=2304x1296 make px4_sitl gz_x500_kamera_35_duz_alan", "Simi aç'ta Kamera çözünürlüğü 2304×1296 "
                        + "seçilince böyledir (HEADLESS=1 ve INSAN_BOYU ile birlikte yazılır). Varsayılan 1920×1080 gerçek kameradır: "
                        + "önüne bir şey yazılmaz",
                        "bash tez/sim/kur.sh", "PX4'ü yeniden derledikten (make px4_sitl) ya da git pull'dan sonra, Autopilot klasöründe "
                        + "(kısa komutu sim_kur). Simi aç gerekince bunu kendisi çalıştırır",
                        "commander takeoff", "Kalkış (pxh> satırında); iniş: commander land",
                        "commander mode ext1", "AUTO FOLLOW (pxh>); Hold: commander mode auto:loiter",
                        "sim_rota takip_testi", "Rotayı başlat (bölümden: sim_rota takip_testi duz); durdur: sim_dur",
                        "vision_zinciri <tarif>", "Vision zincirini bir tarif dosyasıyla başlat",
                        "vision_ayar gecikme 80", "Zincirin bir ayarını canlı değiştir",
                        "sim_px4_kopru, sim_kutu_paylas, sim_konum_paylas", "Simi aç bunları da başlatır; kartlarında Başlat / Durdur; arayüzün açtığı ya da kapattığı sim kapanınca durur",
                        "sim_kayit <ad>", "Denemeyi kaydet (Ctrl+C ile durur ve özeti yazar)",
                        "ozet <deneme>", "Bir denemenin özeti",
                        "karsilastir <d1> <d2>", "İki denemeyi karşılaştır (rapor, yan yana video, PlotJuggler)"]
            }
            AfButton { objectName: "help_close"; text: "Kapat"; onClicked: hp.close() }
        }
    }
}
