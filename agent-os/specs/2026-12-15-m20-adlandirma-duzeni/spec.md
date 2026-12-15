# Adlandırma düzeni (Vision: arayüz ve zincir)

Yol haritası maddesi 20 (zincirdeki değişiklikler madde 12'yi de ilgilendirir). Autopilot'taki eşi: `2026-12-15-m06-adlandirma-duzeni`.

## Amaç

Arayüzün ve görüntü zincirinin kullandığı adlar tek düzene gelir. Bugün aynı şeyin birkaç adı var ("topic" / "konu", "preset" / "tarif"), bazı yazılar kişi adı ya da çalışma sırasında kullanılan geçici ad taşıyor ve arayüzü ilk kez açan biri bunlardan anlam çıkaramıyor.

## Kararlar

Ekip üyesi Ahmet Kazal'ın 14 ve 15 Aralık 2026 kararları. Yeni yazılan her metin ve ad da bunlara uyar.

| Konu | Karar |
|---|---|
| Uçuş terimleri | Hepsi QGroundControl'deki İngilizce adıyla: Takeoff, Land, Arm, Armed / Disarmed, Hold, Return, Altitude, Battery, heartbeat. Açıklama cümlesi Türkçe kalır. |
| Hitap | "sen": "Simi aç", "terminaldeki hatayı oku". Düğmelerde emir kökü. |
| Birimler | m/s, °/s; tek başına süre "sn" |
| İstatistik | "medyan"; 95. yüzdelik yerine açık cümle: "Ölçümlerin %95'i 24 ms'nin altında". Dar sütun başlığında "%95 sınırı", açıklaması ipucunda. |
| Gazebo ve PX4 kanalları | "topic" |
| Hazır ayar dosyaları | "preset" (dosya ve klasör adları değişmez) |
| Simülasyon / Gerçek uçuş seçicisi | "Ortam"; "mod" yalnız uçuş modu için kullanılır |
| Sekiz bloklu panel, çalışan program | "Pipeline", "Vision zinciri"; "boru" yerine "GStreamer hattı" |
| Blok kartındaki değişim satırı | "Değiştirince: …" |
| Kayıtlar sütunları | "Takip modu", "Takipten çıkış", "Yarı görünür kare %", "Kenara uzaklık" |
| AF_LOS | Bir ekranda ilk geçtiği yerde "hedef yönü (AF_LOS)", sonra AF_LOS |
| Pi'deki program | "Pi tespit programı (`insan_tespiti`)" |
| Üç boyutlu gösterge, değer bölümü | "Yönelim (3B)", "Değerler" |
| Büyük harf | Bölüm başlıkları büyük kalır; cümle içindeki büyük harfli vurgu kalkar |
| İnsanın hızı | Klavyede de rota panelindeki değerler: yürüyüş 1,4 m/s, koşu 3,5 m/s. Rota dosyalarının kendi hızları değişmez. |
| Rastgeleliğin tekrarı | Yazıda "tekrar numarası", seçenek `--seed` |
| Adsız kayıt | Klasör adının sonunda "_deneme" kalır |
| Gönderici yardımcılar | Ekranda işin adı, parantezde komut: "Konum gönderici (`sim_konum_paylas`)" |
| Kişi adları | Ekranda ve kayıtlı veride yok; kartın "Sorumlu" satırında kalır |

## Kabul ölçütleri

1. **Yazılar:** arayüzdeki bütün metinler, blok kartları (`config/bloklar/`), preset açıklamaları, zincirin iletileri, README ve spec'ler kararlara uyar. Bir test, kullanılmayacak sözcükleri kullanıcıya görünen metinlerde arar; izinli istisnalar listededir. Uzayan metin hiçbir görünümde taşmaz ve kesilmez (önce/sonra resimleriyle denetlenir).
2. **Klavye hızı:** yürüme 1,4 m/s, koşu 3,5 m/s; ekrandaki yazı aynı sabitten gelir.
3. **Kayıtlı veri:** `ortatepe_m10` → `govde_dogrultusu`; preset'ler `kusursuz…` → `ground_truth…`. Eski kayıtlar ve ekibin eski adla kaydettiği preset'ler açılmaya devam eder. Arayüz hem yeni hem eski kayıt, rota ve blok klasörünü okur; yeni kayıt `~/auto-follow-kayitlar`'a yazılır.
4. **Komutlar:** `vision_zinciri --hiz gercek / kare` → `--oynatma gercek / kare`; `--slot`, `--port`, `--video-portu`, `--istek-portu`. Uygulamanın tek adı `auto-follow-arayuz`. Ekibin ya da arayüzün kullandığı her eski ad (`af_arayuz` dahil) bir etiket süresince çalışır ve yenisini söyler.
5. **İç adlar:** dosya, sınıf, nesne ve test adlarında kişi adı ve geçici ad kalmaz (`KurtSettings.qml` → `FollowModeParams.qml` gibi).
6. **Yorumlar:** kişi adı, çalışma sırasında kullanılan geçici adlar, kişisel klasör yolları, konuşma alıntıları çıkar; gerekçenin kendisi kalır. Davranış değişmez.

## Kapsam dışı

- PX4, MAVLink, Gazebo ve QGroundControl'ün kendi adları; AUTO FOLLOW modunun (m15) ve Pi programının (m08, m10) kodu ve adları.
- Spec klasörü adları, commit geçmişi, push edilmiş etiketler, `arayuz.ini`'nin düzen anahtarları.
- Ortak sim dalının yeni adı ve ekip kılavuzu: bir sonraki push'ta.

## Varsayımlar

- Zincirle arayüz arasındaki durum mesajının alanları değişmez; yalnız ekrandaki karşılığı değişir.
- İki repodaki kayıt ve komut değişiklikleri aynı gün birleşir; arayüz eski adı yazan bir Autopilot'la da çalışır.
