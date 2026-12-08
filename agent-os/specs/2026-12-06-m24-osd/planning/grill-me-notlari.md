# m24 OSD — grill-me notları (2026-12-06)

> **Bu dosya ne için?** Yusuf Kurt'un OSD isteklerini Claude'la soru-cevap şeklinde netleştirdiği konuşmanın kaydı. Her soru için seçenekler, Claude'un önerisi, verilen cevap ve gerekçesi yazılıdır. Kod okumadan anlaşılacak şekilde yazılmıştır. Önceki konuşma: `on-konusma-notlari.md`. Bu notlar `shape-spec` aşamasının girdisidir.

## Kullanıcının istek listesi (başlangıç)

OSD'de görünmesi istenenler:

1. Batarya voltajı: toplam ve hücre başına
2. Uçuş süresi (fly time)
3. Hız
4. İrtifa
5. Uçuş modu
6. AUTO FOLLOW durum (state) bilgisi
7. Pusula: ekranın en üstünde ortada, Betaflight'taki gibi N / E / S / W şeridi (kullanıcı "N E D S" yazdı; doğrusu sonraki sorularda netleşecek)
8. Eve uzaklık (home distance)
9. GPS bilgisi (uydu sayısı vb.)
10. Görüntü işlemenin BBOX bilgisi ve confidence değeri (ekrana ayrıca kutu çizilmeyecek)
11. RSSI / bağlantı kalitesi
12. DEBUG çıktıları: azimut, elevation, hedefe mesafe, x y z, alpha-beta filtresi ve LOS çıktıları. Hangi frame'de gösterileceği (NED / body / kamera) **PX4 terminalinden (QGC MAVLink konsolu)** değiştirilebilmeli. Body ve kamera frame'deki x y z / LOS değerleri filtreye girmemiş (ham) hâliyle, NED ise filtre çıktısı olarak gösterilecek.

Bu iş bitince Ahmet'in hazırladığı simülasyon ortamında test edilecek.

## Kodda bulunanlar (soru 1'den önce)

- PX4 tarafındaki takip modülü (`auto_follow`) ve onun durum mesajı Autopilot reposunun **`main` dalında yok**. Yusuf'un `ozellik/m15-takip-kodu` dalında var (main'den 55 commit ileri). Ahmet'in sim dalı `deney/ekip-denemesi` m15'i içeriyor.
- Bu durum mesajında 6. ve 12. madde için gerekenlerin PX4 tarafı hazır: takip durumu (PASIF / TAKIP / KAYIP_BEKLE / HOLD_ISTENDI), Pi'den gelen ham LOS (body), NED'e çevrilmiş LOS, filtreye giren hedef konumu, alpha-beta filtresinin tahmini (hedef konumu ve hızı) ve hedefe yatay mesafe.
- Ancak bu bilgiler **Pi'ye gönderilmiyor**. PX4 yalnızca uyarı metinleri (STATUSTEXT) basıyor. Pi standart MAVLink mesajlarından 6. ve 12. maddenin PX4 tarafını alamaz.
- Kamera ve body frame'deki ham LOS'u zaten Pi hesaplıyor (m10). Filtreli NED değeri ve hedef mesafesi yalnızca PX4'te var.

## Soru 1 — PX4'ten gelecek veriler bu işin kapsamında mı?

**Seçenekler:**
- (a) Tek iş: Vision'daki OSD ve Autopilot'taki "takip durumunu Pi'ye gönder" değişikliği birlikte yapılır. Takip modülü main'e girmeden bitemez.
- (b) İki aşama: önce OSD çatısı ve bugün alınabilen veriler (standart MAVLink + Pi'nin kendi verisi). 6. madde ve 12'nin NED/filtre kısmı yeri hazır ama "veri yok" gösteren eleman olarak kalır; PX4 tarafı sonra bağlanır.
- (c) 6. madde yalnızca uçuş modundan ("AUTO FOLLOW aktif mi") alınır, gerisi (b) gibi.

**Claude'un önerisi:** (b). Ahmet'in sim testi PX4 dalının durumuna takılmaz.

**Karar:** (b)'nin bir çeşidi. PX4'ün Pi'ye göndereceği veriler, takip modülü main'e girmesi beklenmeden **`ozellik/m15-takip-kodu` dalına eklenir**. OSD bu verileri oradan (m15'li PX4 ile) alır.

**Gerekçe ve sonuçlar:**
- Takip modülü zaten m15 dalında. Gönderim kodu onun yanına eklenince main'i beklemeye gerek kalmıyor.
- Autopilot'taki değişiklik m15 dalına commit olur; Vision'daki OSD bu dalda (`ozellik/m24-osd`) kalır. İki repo, iki ayrı dal (çatı kuralı).
- Ahmet'in sim dalı m15'i içeriyor. Yeni gönderim kodunun simde görünmesi için m15'teki bu commit'lerin Ahmet'in dalına da alınması gerekecek (sim testi konuşulurken netleşecek).
- Pi ↔ Pixhawk mesaj içeriği ortak spec konusu (yol haritası 3–5). Bu yüzden spec'te **"Varsayımlar"** altında yazılır.

## Soru 2 — Debug frame'i PX4 konsolundan nasıl seçilecek?

**Bilinmesi gereken:** Kamera frame'indeki ham LOS yalnızca Pi'de var (Pi, PX4'e LOS'u body frame'de gönderir; PX4 kamera frame'ini görmez). Body frame'deki ham LOS iki tarafta da var. NED filtre çıktısı ise yalnızca PX4'te. Seçimi PX4 yapsa bile Pi'nin o anki seçimi öğrenmesi gerekir.

**Seçenekler:**
- (a) PX4 parametresi: tek parametre, örneğin 0 = debug kapalı, 1 = kamera, 2 = body, 3 = NED. Konsoldan `param set` ile ya da QGC'nin parametre ekranından değişir. PX4 bu değeri Pi'ye gönderdiği verinin içine koyar; Pi kamera ve body değerlerini kendi hesabından, NED değerlerini PX4'ten alıp basar. Artısı: standart PX4 yolu, kalıcı, konsoldan ve QGC'den değişir. Eksisi: kalıcı olduğu için açık unutulabilir.
- (b) Modüle konsol komutu (ör. `auto_follow osd ned`): yeniden başlatınca sıfırlanır. Eksisi: modüle komut ayrıştırma kodu eklenir, QGC parametre ekranında görünmez.
- (c) Seçim Pi'de (YAML ya da kumanda kanalı): "PX4 konsolundan" isteğine uymaz.

**Claude'un önerisi:** (a), tek parametre, 0 = kapalı. Kapalıyken debug bloğu hiç çizilmez; normal uçuşta ekran temiz kalır.

**Karar:** (a). Parametrenin adı spec aşamasında konacak (PX4 kuralı: büyük harf, en fazla 16 karakter).

## Soru 3 — PX4 takip verisini Pi'ye hangi mesajla gönderecek?

**Kodda bulunanlar:**
- PX4, Pi bağlantısında (Onboard modu) `DEBUG_FLOAT_ARRAY` mesajını zaten 10 Hz ile gönderiyor. Bu mesaj PX4'ün içindeki `debug_array` kanalından okunur. Pi'nin gönderdiği `AF_LOS` da PX4'e gelince aynı kanala yazılır; yani PX4 bugün `AF_LOS`'u Pi'ye geri yolluyor. Bu zararsızdır, Pi mesajları adına bakarak ayırır.
- `debug_array` kanalı tek kayıtlıktır. Takip modülü çıktısını bu kanala yazarsa aynı kanala gelen `AF_LOS` örnekleri ezilebilir ve takip bozulur.

**Seçenekler:**
- (a) PX4'ün MAVLink modülüne yeni bir gönderici (stream): takip durumunu okur, standart `DEBUG_FLOAT_ARRAY` mesajıyla kendine ait bir adla Pi'ye yollar (58 sayıya kadar). Yeni mesaj tanımı gerekmez, sabit sürümlü `pymavlink` zaten çözüyor; `AF_LOS` girişine dokunmaz. Eksisi: PX4'ün `mavlink` modülündeki dosyalar değişir.
- (b) Takip modülü doğrudan `debug_array` kanalına yazar: ezilme sorunu yüzünden önerilmedi.
- (c) Her değer ayrı `NAMED_VALUE_FLOAT` ile: o kanal da tek kayıtlık ve 10 Hz; değerler birbirini ezer.
- (d) Yeni özel MAVLink mesajı: en temizi ama PX4'te ve Pi'deki `pymavlink`'te mesaj tanımı yeniden üretilmeli; sürüm sabitliği açısından ağır.

**Claude'un önerisi:** (a), 10 Hz.

**Karar:** (a), 10 Hz.

**Pin kontrolü:** `tez/pin/allowed-paths.txt` yalnızca `tez/*`, `agent-os/*` gibi yollara izin veriyor. m15 dalı zaten `src/modules/auto_follow` ve `msg/` altını değiştiriyor; yani `verify_pin.sh` m15'te bugün de hata vermeli (koda bakılarak söylendi, çalıştırılıp doğrulanmadı). (a) listeye `src/modules/mavlink` dosyalarını da ekletir.
**Karar:** izinli yol listesi **m15 PR'ında** güncellenecek (takip modülü, `msg/` ve `mavlink` yollarıyla birlikte, PR'da açıkça görünecek şekilde).

## Soru 4 — Standart MAVLink'ten gelecek öğelerin kaynağı ve gösterimi

Claude her öğe için kaynak ve gösterim önerdi; kullanıcı önerileri onayladı ve üç noktayı netleştirdi.

| # | Öğe | Kaynak mesaj (PX4'ün Onboard modundaki gönderim hızı) | Karar |
|---|---|---|---|
| 1 | Batarya | `SYS_STATUS.voltage_battery` (5 Hz) | Toplam V ve hücre V. Hücre = toplam / hücre sayısı; hücre sayısını Pi açılışta PX4'ün `BAT1_N_CELLS` parametresinden okur (tek doğru kaynak). |
| 2 | Uçuş süresi | `HEARTBEAT` (1 Hz) içindeki arm bayrağı | Süreyi Pi sayar; her arm'da sıfırlanır, disarm'da son değer ekranda kalır; `mm:ss`. |
| 3 | Hız | `VFR_HUD.groundspeed` (10 Hz) | Yere göre yatay hız, **m/s**. |
| 4 | İrtifa | `GLOBAL_POSITION_INT.relative_alt` (50 Hz) | Home'a göre irtifa, metre. |
| 5 | Uçuş modu | `HEARTBEAT.custom_mode` + `AVAILABLE_MODES` (mod adları) | Mod adı metin olarak; AUTO FOLLOW harici mod olduğu için adı `AVAILABLE_MODES`'tan. |
| 7 | Pusula | `ATTITUDE.yaw` (100 Hz) | En üstte ortada kayan şerit, harfler **N E S W** (Betaflight gibi). |
| 8 | Eve uzaklık | `HOME_POSITION` (0,5 Hz) + `GLOBAL_POSITION_INT` | Yatay mesafe, metre, **yanında eve doğru ok**. |
| 9 | GPS | `GPS_RAW_INT` (her yeni GPS verisinde) | Uydu sayısı ve fix tipi; 3D fix yoksa yanıp söner. |

**Kenar durumları (onaylandı):**
- Bir mesaj belirli süre (öneri 2 s, kesin değer spec'te) gelmezse değerin yerine `--` yazılır; donmuş değer "canlı gibi" görünmez.
- Home yoksa (GPS fix yok) eve uzaklık `--`.

### Hızlar (Hz) neye göre? (kullanıcının sorusu)

Tablodaki hızları **biz seçmedik**. Bunlar PX4 v1.17.0'ın, Pi'ye bağlı portu "Onboard" modunda açınca kendiliğinden kullandığı varsayılan gönderim hızlarıdır (`src/modules/mavlink/mavlink_main.cpp`, Onboard bölümü). Tabloya yalnızca "bu bilgi Pi'ye ne sıklıkla geliyor" diye yazıldı.

- OSD her kareyi (30 fps) çizer ve her öğe için **eldeki son değeri** kullanır. Mesaj seyrek gelse bile ekran her karede yeniden çizilir; yalnızca değer o sıklıkta değişir.
- Çoğu öğe için varsayılan hız yeterli: batarya 5 Hz, hız 10 Hz, irtifa 50 Hz, pusula 100 Hz. Home konumu uçuşta değişmediği için 0,5 Hz sorun değil.
- Değiştirmek gerekirse PX4 koduna dokunmadan iki yol var: Pi açılışta PX4'ten MAVLink `SET_MESSAGE_INTERVAL` komutuyla istediği mesajı daha sık isteyebilir (PX4'ün alıcı kodu bu komutu destekliyor), ya da PX4 tarafında SD karttaki başlangıç ayarıyla (`mavlink stream`).
- **Seyrek olan tek önemli mesaj `HEARTBEAT` (1 Hz):** arm/disarm ve uçuş modu buradan geliyor; yani ekrandaki değişiklik en çok ~1 s gecikebilir (bkz. soru 5).

## İstek listesine eklenen madde

13. **Arm / disarm durumu** — kesinlikle olacak (kullanıcı soru 4'ün cevabında ekledi).

## Soru 5 — Arm/disarm nasıl gösterilsin, `HEARTBEAT`'in 1 Hz'i yeterli mi?

**Gösterim (Claude'un önerisi, onaylandı):** Disarm'dayken sabit `DISARMED` yazısı. Arm olunca ekranın ortasında ~2 s büyük `ARMED` yazısı, sonra küçük bir göstergeye döner (Betaflight gibi). Normal uçuşta ekranın ortası temiz kalır.

**Hız seçenekleri:**
- (a) Varsayılan 1 Hz: arm/disarm ve mod değişikliği ekrana en çok ~1 s gecikmeyle yansır.
- (b) Pi açılışta PX4'ten `HEARTBEAT`'i `SET_MESSAGE_INTERVAL` ile 5 Hz ister: gecikme ~0,2 s. PX4 koduna dokunulmaz; maliyeti hatta saniyede birkaç küçük mesaj.

**Claude'un önerisi:** (b). Pilot arm'ı kumandadan verip ekranda hemen görmek ister; disarm'ın anında görünmesi güvenlik açısından önemli.

**Karar:** (b), 5 Hz. Aynı istek mod değişikliğini de hızlandırır (uçuş modu da `HEARTBEAT`'ten). PX4'ün bu isteği kabul ettiği simde doğrulanacak.

## Soru 6 — 10. madde: BBOX bilgisi ekranda ne olacak?

**Kodda bulunanlar:** pi-deploy'dan gelen mevcut overlay (`overlay_ciz`) her tespit edilen insan için kutu çiziyor, kutunun altına `#<sıra> cx, cy, conf` yazıyor, sağ üstte `FPS | kisi <sayı>` satırı ve bütün tespitlerin listesini gösteriyor. `main`'de birden çok insan varken hangisinin hedef olduğunu seçen kod yok (m11/m12 tarafı).

**Claude'un ilk anlayışı ve önerisi:** "Harici BBOX çizimi yok" = kutu çizilmez, yalnızca sayı/metin. Yalnızca hedef kişinin conf, merkez ve boyutu, kişi sayısı, yaşı gösterilsin; hedef yoksa `HEDEF YOK`.

**Kullanıcının cevabı (düzeltme):** Görüntü işleme insanı algıladığında zaten kutu içine alıyor; OSD **o kutuyu kullanacak**. "Harici çizim yok" = OSD ayrıca ikinci bir kutu çizme mekanizması kurmayacak; mevcut algılama kutusu ekranda kalacak.

**Sonuç:** Kutu ekranda görünür; kaynağı mevcut overlay çizimi. Kutunun yanındaki yazılar ve sağ üstteki liste soru 7'de netleşir.

## Soru 7 — Ekran yerleşimi (layout)

**Ne oldu:** Claude önce mevcut test overlay'inden neyin kalacağını sorup kendi yerleşimini çizdi. Kullanıcı itiraz etti: yerleşim ona sorulmadan çizilmişti ve önerilen tasarımlar uygun değildi. Yerleşimi kullanıcı tarif etti, Claude terminal önizlemesi çizdi, kullanıcı birkaç turda düzeltti.

**Kullanıcının tarifi:**
- Sol üst: RSSI, hemen altında GPS.
- Sol kenar, alt alta: batarya (toplam ve hücre ayrı satırda), AUTO FOLLOW durumu, uçuş modu, arm/disarm.
- Üst orta: pusula.
- Sağ kenar, alt alta: uçuş süresi, hız, irtifa, eve uzaklık.
- Alt kenar: debug çıktıları, **tam genişlik**.
- Ortada algılama kutusu ve altında conf.

**Düzeltmeler:** Debug tam genişlik; batarya toplam ve hücre alt alta; sembol eklendi. Hızda sembol yerine `SPD`, irtifada `ALT` yazısı. AUTO FOLLOW durumu, uçuş modu ve ARMED sembolsüz düz metin. Sembol yalnızca RSSI, GPS, batarya, uçuş süresi, eve uzaklık ve pusula yön işaretinde.

**Onaylanan önizleme** (4:3, 720x480 kompozit ekranı temsilen; değerler örnek; terminal çizimidir, gerçek ekranda semboller Betaflight'taki gibi küçük ikon olarak çizilecek, nasıl çizileceği spec'te):

```
+--------------------------------------------------------------------+
|                                                                    |
|  ▂▄▆█ 92%          W . . NW . . N . . NE . . E                     |
|  ⊕ 14 3D                      ▲ 015°                               |
|                                                                    |
|                                                                    |
|                                                                    |
|                                                                    |
|  ▮ 16.4V                    +--------+                             |
|  ▯ 4.10V                    |        |                    ◷ 03:12  |
|  TAKIP                      |  kisi  |                SPD 3.2 m/s  |
|  AUTO FOLLOW                |        |                 ALT 12.0 m  |
|  ARMED                      +--------+                   ⌂ 45 m ↗  |
|                                87%                                 |
|                                                                    |
|                                                                    |
|                                                                    |
|                                                                    |
|                                                                    |
|                                                                    |
|  DBG NED     az 12.3°     el -25.1°     R 18.4 m     lat 52 ms     |
|  x 15.2         y 3.1         z 8.0                                |
|                                                                    |
+--------------------------------------------------------------------+
```

Sembol tablosu: `▂▄▆█` RSSI, `⊕` GPS, `▮` toplam batarya, `▯` hücre, `◷` uçuş süresi, `⌂` eve uzaklık (yanındaki ok eve doğru döner), `▲` pusulada burnun gösterdiği yön. Disarm'da `DISARMED` yazar.

**Mevcut test overlay'inden sonuç:** Algılama kutuları kalır (soru 6). Kutu etiketi yalnızca conf (`87%`); `#sıra cx, cy` kalkar. Sağ üstteki tespit listesi ve `FPS | kisi` satırı kalkar (kullanıcının yerleşiminde yok). Hedef seçimi (m11/m12) gelince hedefin kutusu ayırt edilebilir; o zamana kadar bütün kutular aynı çizilir (Varsayımlar).

### 12. madde — debug değerleri her frame'de ne anlama geliyor?

Kullanıcı ilk debug satırının kendi tarifine uymadığını söyledi (Claude listede olmayan filtre hızı `vx vy` eklemişti). Claude her değeri frame frame açıkladı:

| Frame | x y z | az / el | Mesafe (R) |
|---|---|---|---|
| Kamera (x sağ, y aşağı, z optik eksen; m10 varsayımı) | Kameradan hedefe birim yön vektörü (metre değil), Pi'nin m10 hesabı, ham | Kamera eksenine göre sağ-sol / yukarı-aşağı açı, Pi hesaplar | Kamera tek başına bilemez → PX4'ün ham geometrik mesafesi (`range_meas`) |
| Body FRD (x burun, y sağ, z aşağı) | Gövdeden hedefe birim yön vektörü (`AF_LOS` ile gönderilen değer), ham | Buruna göre sağ-sol / gövde yatayına göre aşağı açı, Pi hesaplar | PX4'ün ham geometrik mesafesi (`range_meas`) |
| NED (x kuzey, y doğu, z aşağı) | Alpha-beta filtre çıktısından drone→hedef vektörü (x y), z için bkz. B | Kuzeye göre yön / drone'dan hedefe aşağı bakış açısı, filtreli konumdan | Filtreli yatay mesafe (`range_est`) |

**Kararı gerektiren üç sorun ve Claude'un önerileri:**
- **A. Kamera/body'de mesafe:** Görüntüden yalnızca yön çıkar. PX4 mesafeyi irtifa ve bakış açısından (düz yer varsayımı) filtreden önce hesaplıyor. Öneri: kamera/body seçiliyken bu ham mesafe, NED'de filtreli mesafe; ham/filtreli ayrımı mesafede de korunur.
- **B. NED'de z:** Alpha-beta filtresi yalnızca x ve y'yi tahmin ediyor (hedef yerde varsayılıyor); filtreden z gelmez. Öneri: z yerine drone ile hedef arasındaki yükseklik farkı (PX4 `height_diff`, ham); alternatif z'yi hiç göstermemek.
- **C. NED x y neye göre:** Filtre hedef konumunu yerel başlangıç noktasına göre verir (drone'a göre değil). Öneri: drone→hedef vektörü (hedef konumu − drone konumu), kamera/body ile karşılaştırılabilir olsun.

**`lat` nedir (kullanıcının sorusu):** "latency". PX4'ün bir hedef bilgisini kullandığı anda o bilginin yaşı: Pi'nin ölçtüğü kısım (kare çekimi → `AF_LOS` gönderimi, mesajın `data[3]`'ü) + PX4'ün ölçtüğü kısım (varış → işleme). PX4 bunu durum mesajında `latency` olarak hesaplıyor. Örnek: `lat 52 ms`, hedef 3 m/s ise PX4 hedefi ~15 cm geride görür. Uçuşta birden yükselirse takip geride kalır; m13 gecikme telafisiyle ilgili.

**Karar:** Kullanıcı "tamam, şu an okey bu tasarım" dedi. Bu cevap yukarıdaki önizlemeyi (sol grup sol kenarın ortasında, `lat` debug'da) ve A, B, C için Claude'un önerilerini kapsayan onay olarak yazıldı. A, B, C'ye **tek tek açık cevap verilmedi**; spec aşamasında teyit edilecek. Filtre hızı (`vx vy`) debug'dan çıkarıldı.

## Soru 8 — 11. madde: RSSI hangi bağlantının kalitesini gösterecek?

**Bilinmesi gereken:** Drone'da üç telsiz bağlantısı var; Pi yalnızca birinin kalitesini görebilir.

| Bağlantı | Kalitesi Pi'ye ulaşır mı? |
|---|---|
| RC (kumanda alıcısı) | Evet: PX4 alıcının RSSI'sini `RC_CHANNELS.rssi` ile Pi'ye 20 Hz gönderiyor (Onboard modunda açık). |
| Telemetri radyosu (SiK, TELEM1 → QGC) | Hayır: radyonun durum mesajı QGC hattında kalır; geçirmek için PX4'te ek yönlendirme ayarı gerekir. |
| Analog video (VTX → gözlük) | Hayır: kaliteyi yalnızca yerdeki alıcı ölçebilir. |

**Claude'un önerisi:** RC RSSI, yüzde olarak (Betaflight'taki RSSI de kumanda bağlantısıdır).

**Karar:** RC RSSI, yüzde.

**Varsayımlar / notlar:**
- RC alıcısının modeli "karar bekliyor" (`tech-stack.md`). Her alıcı RSSI vermez; vermiyorsa ya da RC bağlı değilse `--` gösterilir. Simde RC olmadığı için orada `--` beklenir.
- ELRS/CRSF türü alıcılarda "link quality" (LQ) daha anlamlı. PX4 bunu içeride tutuyor ama MAVLink'le Pi'ye göndermiyor; alıcı seçilince yeniden bakılır.

## Soru 9 — Ekrana hangi kamera karesi gelecek? (ön konuşmadaki A1/A2)

**Bilinmesi gereken:** Kamera 30 kare/s çekiyor; insan algılama bir kareyi ~43 ms'de bitiriyor (pi-deploy ölçümü, medyan; p95 54 ms).

**Seçenekler:**
- A1 — algılanmış kareyi göster: kutu insanın üstüne tam oturur, ama bütün görüntü algılama süresi kadar (~45–55 ms) geç gelir; algılama takılırsa görüntü donar.
- A2 — en yeni kareyi hemen göster: kamera karesi algılamayı beklemeden ekrana çıkar, OSD her karede eldeki son bilgiyi çizer. Kutu ~1–2 kare geriden gelir; görüntü gecikmesi en düşüktür, algılama takılsa da video ve telemetri akar.

**Claude'un önerisi:** A2 (pilot için görüntü gecikmesi kutunun milimetrik oturmasından önemli; Betaflight da "son bilinen değer" mantığıyla çalışır; pi-deploy önizlemesi zaten bu yapıda).

**Karar:** A2.

**Ek karar — eskiyen kutu:** Algılama sonucu belirli bir süreden (öneri 300 ms, kesin değer spec'te) eskiyse kutu ve conf ekrandan **silinir**. Algılama durduğunda ekranda donmuş kutu kalmaz.

## Soru 10 — Pixhawk ile tek MAVLink bağlantısını kim açacak? Tek hat darboğaz olur mu?

**Bilinmesi gereken:** Pi ile Pixhawk arasında tek bir seri kablo var (TELEM2 ↔ Pi GPIO UART, Linux'ta `/dev/ttyAMA0`). Bu kapıyı aynı anda yalnızca bir program açabilir; iki program açarsa gelen mesajlar ikisine bölünür ve ikisi de bozuk veri görür. OSD telemetriyi okuyacak, m12 `AF_LOS`'u gönderecek. Simde bağlantı PX4 SITL'in UDP 14540 portudur.

**Seçenekler:**
- (a) Tek program, tek bağlantı: Pi'deki algılama programının içinde bir MAVLink bileşeni kapıyı açan tek yer olur; gelen mesajlardan "son değerler" tablosu tutar, OSD oradan okur; m12 `AF_LOS`'u aynı bileşenden gönderir. Yeni araç yok. Program çökerse OSD, algılama ve gönderim birlikte gider (video da bu programdan geldiği için zaten gider).
- (b) Araya `mavlink-router`: seri portu bu araç açar, UDP ile programlara dağıtır. Yeni araç; sabit sürüm, Trixie doğrulaması, ayrı servis gerekir.
- (c) Ayrı programlar, kendi aralarında haberleşme: gereksiz karmaşık.

**Claude'un önerisi:** (a); m24'te bileşen okuma tarafıyla yazılır, m12'nin gönderimi ekleyebileceği şekilde kurulur.

**Kullanıcının sorusu:** Tek hattan hem veri alınıp hem verilecek; darboğaz olur mu, AUTO FOLLOW'a giden verinin gecikmesi (ms) artar mı?

**Claude'un cevabı (mesaj boyutları ve hızlar PX4 kodundan; toplamlar kaba tahmin, ölçülmedi):**
1. UART'ta iki ayrı tel var (Pixhawk→Pi ve Pi→Pixhawk); ikisi aynı anda, birbirinden bağımsız çalışır. OSD'nin okuduğu her şey Pixhawk→Pi telinden gelir; `AF_LOS` öteki telden gider. OSD'nin Pi→Pixhawk teline eklediği tek şey açılışta bir kez giden iki küçük istektir. **Kablo seviyesinde OSD, takip moduna giden verinin gecikmesini artırmaz.**
2. Doluluk (TELEM2 baud'u PX4 varsayılanı 921600 kabul edildi; her tel ~92 kB/s):
   - Pi→Pixhawk: `AF_LOS` 30 Hz × en çok ~264 bayt ≈ 8 kB/s, ~%9.
   - Pixhawk→Pi: Onboard modunun varsayılan mesajları + yeni takip durumu mesajı (10 Hz, ~2,5 kB/s) ≈ 35 kB/s. PX4 bu porttan varsayılan olarak en çok ~46 kB/s gönderir (`MAV_1_RATE` = 0 → baud/20); ~%75. Aşılırsa PX4 bekletmez, bazı mesajları kendiliğinden seyreltir.
   - Baud 57600 gibi düşük seçilirse tablo değişir: Pixhawk→Pi teli dolar, tek bir `AF_LOS` kablodan ~45 ms'de geçer.
3. Asıl risk kabloda değil Pi'deki programda: (a)'da okuma ve gönderim aynı Python programında; Python'da aynı anda tek iş parçacığı Python kodu çalıştırır. Okuma saniyede ~1500 mesajı çözerken `AF_LOS` gönderimi birkaç ms sıra bekleyebilir (Python'un varsayılan sıra değiştirme aralığı 5 ms). Önlem önerileri: OSD'nin kullanmadığı ağır mesajları (`ODOMETRY`, `HIGHRES_IMU`, `ATTITUDE_QUATERNION`) PX4'ten kapattırmak/seyreltmek; simde OSD açık/kapalı iki koşuda PX4'ün `lat` değerini karşılaştırmak ve bunu kabul testine yazmak.

**Karar:** Bu konuda burada **karar verilmez**. Pi ↔ FC mesajlarını (iki yönde de: hangi mesaj, hangi hız, baud, bağlantının paylaşımı) **ICD'yi yazan ekip arkadaşı** belirleyecek; bu onun işi. Yukarıdaki (a) önerisi, darboğaz hesabı ve önlemler ICD'ye **girdi** olarak bırakılır. Aynı şekilde soru 3'teki "yeni stream + `DEBUG_FLOAT_ARRAY`" kararı ve soru 5'teki `HEARTBEAT` 5 Hz isteği de kesin değil, ICD'ye **öneri** olarak okunmalıdır. Spec'te bunlar "Varsayımlar" altında yazılır; ICD gelince güncellenir.

## ICD için: OSD'nin FC → Pi ihtiyaç listesi

> ICD'yi yazan arkadaş için özet. "Ne lazım ve en az ne sıklıkla" OSD'nin ihtiyacıdır; "PX4 varsayılanı", Pi portu Onboard modundayken PX4 v1.17.0'ın bugün kendiliğinden gönderdiği hızdır. Mesaj seçimi ve hızlar ICD'nin kararıdır.

### Standart MAVLink mesajları (PX4'te değişiklik gerektirmez)

| OSD öğesi | Mesaj (alan) | OSD için en az | PX4 varsayılanı (Onboard) |
|---|---|---|---|
| 1 Batarya (toplam, hücre) | `SYS_STATUS.voltage_battery` | 1–2 Hz | 5 Hz |
| 1 Hücre sayısı | `BAT1_N_CELLS` parametresi (açılışta bir kez okunur) | bir kez | istek üzerine |
| 2 Uçuş süresi, 13 Arm/disarm, 5 Uçuş modu | `HEARTBEAT` (`base_mode` arm bayrağı, `custom_mode`) | 5 Hz istendi (soru 5) | 1 Hz |
| 5 Mod adları (AUTO FOLLOW harici mod) | `AVAILABLE_MODES` | açılışta / mod listesi değişince | 0,3 Hz |
| 3 Hız | `VFR_HUD.groundspeed` | 5 Hz | 10 Hz |
| 4 İrtifa | `GLOBAL_POSITION_INT.relative_alt` | 5 Hz | 50 Hz |
| 7 Pusula | `ATTITUDE.yaw` | 10 Hz (akıcı şerit için 20–30 Hz iyi) | 100 Hz |
| 8 Eve uzaklık ve ok | `HOME_POSITION` + `GLOBAL_POSITION_INT` (lat, lon) | home: değişince; konum 5 Hz | 0,5 Hz / 50 Hz |
| 9 GPS | `GPS_RAW_INT` (`satellites_visible`, `fix_type`) | 1 Hz | her yeni GPS verisinde |
| 11 RSSI | `RC_CHANNELS.rssi` | 2 Hz | 20 Hz |

### PX4'e eklenecek takip durumu mesajı (m15 dalında; soru 1 ve 3)

Önerilen taşıyıcı: yeni bir stream ile `DEBUG_FLOAT_ARRAY` (kendi adıyla), 10 Hz. Kaynak: PX4'ün `auto_follow_status` uORB mesajı. OSD'nin ihtiyaç duyduğu alanlar:

| OSD öğesi | Alan | Not |
|---|---|---|
| 6 AUTO FOLLOW durumu | `state` (PASIF / TAKIP / KAYIP_BEKLE / HOLD_ISTENDI) | |
| 12 Debug frame seçimi | debug frame parametresinin değeri (0 kapalı, 1 kamera, 2 body, 3 NED; adı spec'te) | soru 2 |
| 12 NED x y (filtreli) | drone→hedef vektörü: `target_est_ned` − drone yerel konumu | soru 7-C; farkı PX4 alıp göndermesi önerilir (aynı anın değerleri) |
| 12 NED z | `height_diff` (ham) | soru 7-B |
| 12 Mesafe (filtreli, NED) | `range_est` | soru 7-A |
| 12 Mesafe (ham, kamera/body) | `range_meas` | soru 7-A |
| 12 `lat` | `latency` | soru 7 |

Kamera ve body frame'indeki x y z, az, el Pi'nin kendi verisidir (m10); FC'den mesaj gerekmez. NED az/el, yukarıdaki alanlardan Pi'de hesaplanır.

### Pi → FC (OSD'nin isteği; ICD'ye öneri)

- Açılışta `SET_MESSAGE_INTERVAL`: `HEARTBEAT` 5 Hz (soru 5); gerekirse OSD'nin kullanmadığı ağır mesajların seyreltilmesi (soru 10).
- Açılışta parametre okuma: `BAT1_N_CELLS`, debug frame parametresi (değişince PX4 zaten takip durumu mesajında gönderir).

### ICD'nin karar vereceği açık konular

- TELEM2 baud (PX4 varsayılanı 921600 varsayıldı) ve `MAV_1_RATE`.
- Pi'de bağlantının paylaşımı (OSD okuma + m12 `AF_LOS` gönderimi; öneri: tek program, tek bağlantı).
- Onboard modunun varsayılan mesajlarından hangilerinin kapatılacağı/seyreltileceği.
- Takip durumu mesajının taşıyıcısı ve adı (öneri: yeni stream + `DEBUG_FLOAT_ARRAY`).
