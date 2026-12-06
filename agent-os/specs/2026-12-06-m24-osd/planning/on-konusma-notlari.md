# m24 OSD — ön konuşma notları (2026-12-06)

> **Bu dosya ne için?** Spec yazılmadan önce Yusuf Kurt ile Claude arasında yapılan konuşmanın özeti. Burada **kod yok, spec yok**; yalnızca o güne kadar konuşulanlar, kararlar ve açık sorular var. Sıradaki adım: kullanıcı `/grill-me` ile işin ayrıntısını kendisi anlatacak, sonra Agent OS adımları (`shape-spec` → `write-spec` → `create-tasks` → uygulama) gelecek. Bu klasör o spec'in klasörü olarak kullanılacak.
>
> **Durum:** dal `ozellik/m24-osd`, `origin/main`'den (`f7e74f6`, PR #11 pi-deploy merge'ü) açıldı. Push yok, upstream yok. Dal adındaki `osd` geçicidir; kullanıcı değiştirebilir.

## 1. İş ne?

Pilotun yerde gördüğü analog videonun üstüne **OSD** (on-screen display: batarya, irtifa, mod, yapay ufuk, takip bilgisi…) çizmek. Örnek alınan görüntü: Betaflight Configurator'ın OSD sekmesi (kullanıcının masaüstündeki `~/Desktop/images.jpeg`): sürükle-bırak ile eleman yerleşimi, sol listede eleman seçimi.

- **Yol haritası:** madde **24** "Yer istasyonuna görüntü aktarımı" (Vision). Kullanıcı m24'e bağlamayı kabul etti (dal adı buna göre).
- **Çatı ürün planındaki durum:** görüntü aktarım donanımı ve yöntemi `../agent-os/product/tech-stack.md:31, 102`'de **"Karar bekliyor"**; `docs/02-ortak-yazilim-surumleri.md:55`'te "henüz seçilmedi". OSD repoda hiç geçmiyordu.

## 2. Kullanıcının verdiği kabul (spec'te "Varsayımlar" altında yazılmalı)

- Görüntü aktarımı **analog** olacak. Görüntü **Raspberry Pi 5'in kompozit video çıkışından** VTX'e verilip aşağıya iletilecek.
- VTX'in **tam marka/modeli sonra girilecek**; şimdilik bilinmiyor.
- Ayrı bir FPV kamera yok; görüntünün kaynağı Pi (Camera Module 3).

## 3. Neden OSD FC'de (Pixhawk) değil, Pi'de?

Kullanıcı başta "OSD çizimi FC tarafında yapılıyor" diye biliyordu (Betaflight'ta öyle). PX4 v1.17.0 kaynağı ve dokümanlarıyla incelendi (`Autopilot/` reposu):

1. Betaflight kartlarında FC'nin üstünde **AT7456E/MAX7456 OSD çipi** var; analog video FC'den geçer, çip üstüne yazar. **Pixhawk 6C'de OSD çipi ve video giriş/çıkışı yok** (PX4 dokümanında 6C sayfasında OSD geçmiyor; çipli kart örneği `docs/en/flight_controller/radiolink_pix6.md:28` "AT7456E OSD").
2. PX4'ün `atxxxx` sürücüsü yalnızca çipi kartında olan FC'ler için (`docs/en/modules/modules_driver.md:115`, Omnibus F4 SD). Betaflight'taki gibi yerleşim editörü de yok.
3. PX4'ün `msp_osd` sürücüsü **dijital** sistemler için (DJI/Caddx Vista, `docs/en/frames_plane/reptile_dragon_2.md:340-341`); analogda işe yaramaz. 6C derlemesinde kapalı; 6C flash'ı ~%98,6 dolu.
4. Bizde video FC'den hiç geçmiyor: Pi → VTX.

Seçenekler konuşuldu:
- **A. OSD'yi Pi çizer** (yazılım OSD'si): ek donanım yok, PX4'e dokunulmaz, takip bilgisi (bbox vb.) zaten Pi'de, yerleşim serbestçe tasarlanır. Eksi: Pi'ye ek yük; Pi çökerse OSD gider (ama video da Pi'den geldiği için zaten gider).
- **B. Araya harici analog OSD kartı** (MinimOSD türü, MAVLink dinler; PX4'te `MAV_X_MODE = OSD` var, `docs/en/peripherals/mavlink_peripherals.md:36`): ek donanım ve boş Pixhawk portu gerekir (TELEM1 SiK, TELEM2 Pi), bu kartların yazılımları çoğunlukla ArduPilot'a göre; takip bilgisi karta ulaşmaz.

**Karar (kullanıcı): A — OSD Raspberry Pi'de çizilecek.**

## 4. Gecikme ve senkronizasyon (kullanıcının sorusu: "A ekstra ms getirmez mi, veri ile görüntü nasıl senkron olacak?")

**Gecikme:** Videonun asıl gecikmesi görüntünün Pi'den çıkmasından (kamera → Pi → kompozit); bu A'da da B'de de var. A'nın eklediği yalnızca çizim süresi. pi-deploy kabul testinde overlay çizimi **4–5,5 ms/kare** ölçüldü.

Gösterilecek kare için iki yol:
- **A1:** algılamadan çıkan kare (bbox ile tam eşleşik) → video algılama süresi kadar gecikir; FPV için kötü.
- **A2:** kameranın en yeni karesi algılamayı beklemeden gösterilir, OSD her karede eldeki son bilgiyi çizer (Betaflight OSD de böyle: "en son bilinen değer"). **Öneri A2.** (Karar kullanıcınındır; konuşmada öneri olarak kaldı. pi-deploy'un mevcut önizlemesi zaten A2 yapısında, bkz. 6.)

**Senkronizasyon iki türlü:**
- **Uçuş verisi** (batarya, irtifa, mod, ufuk): hiçbir OSD kareyle eşleştirmez; en son değer gösterilir. PX4'ün Pi bağlantısı **Onboard** modundaysa hızlar (`Autopilot/src/modules/mavlink/mavlink_main.cpp`, Onboard bölümü): `ATTITUDE` 100 Hz, `GLOBAL_POSITION_INT` 50 Hz, `VFR_HUD` 10 Hz, `SYS_STATUS` 5 Hz, `BATTERY_STATUS` 0,5 Hz, `GPS_RAW_INT` sınırsız. **Yapay ufuk en hassas eleman:** karenin çekim anına (`SensorTimestamp`) en yakın `ATTITUDE` ile çizilebilir (±5 ms). Pixhawk saatiyle eşleme yok; Pi mesajın **varış anını** kullanır (gerekirse MAVLink TIMESYNC var, OSD için gerekmez diye düşünüldü).
- **Algılama sonucu** (bbox): N. karede hesaplanır, A2'de N+k. karede çizilir (k ≈ algılama süresi / 33 ms). Her sonuç, hesaplandığı karenin `SensorTimestamp`'iyle etiketlenir → OSD bbox'ın kaç ms eski olduğunu bilir. Yollar: (1) olduğu gibi çiz, (2) yaşını göster / eskiyince söndür, (3) ileri kestir (m13'teki gecikme telafisine benzer). Öneri: önce 1+2.
- Bu, Pixhawk'a giden `AF_LOS` mesajındaki **yaş** (`data[3]` = gönderim anı − karenin çekim anı, Pi'nin aynı saatiyle) ile aynı mekanizma; OSD'deki bbox ile `AF_LOS` aynı karenin sonucu olur.

**Dikkat:** kamera 30 fps; kompozit **NTSC (720x480, 29,97 Hz)** olmalı, PAL (25 Hz) kare atlatır. VTX ve gözlük/ekranın NTSC desteği marka/model belli olunca kontrol edilir. Gerçek gecikme **glass-to-glass** testiyle ölçülmeli (m24 doğrulama şartıyla örtüşüyor).

## 5. FC'den Pi'ye gelecekler / Pi'nin kendisinden gelecekler

- **FC → Pi (MAVLink, `AF_LOS`'un gittiği aynı hat, TELEM2):** `ATTITUDE` (ufuk), `GLOBAL_POSITION_INT` (irtifa, eve uzaklık), `VFR_HUD` (hız), `SYS_STATUS` / `BATTERY_STATUS` (voltaj, akım, kalan), `GPS_RAW_INT` (uydu, fix), `HEARTBEAT` (arm, uçuş modu — AUTO FOLLOW dahil), `STATUSTEXT` (uyarılar). Gerçek Pixhawk'ta Pi portu `MAV_1_MODE` = Onboard olmalı.
- **Pi'nin kendisinden:** bbox, hedef var/yok, FPS, algılama gecikmesi.
- **Tek seri bağlantı:** `AF_LOS`'u gönderecek kod (m12) ile OSD'nin dinleyen kodu aynı MAVLink bağlantısını paylaşmalı; port iki kez açılamaz.
- AUTO FOLLOW'a özel neler gösterileceği (takip durumu PASIF/TAKIP/KAYIP_BEKLE, hedef mesafesi, "hedef yok" uyarısı…) **açık**. Not: AUTO FOLLOW'un iç durumu (`auto_follow_status`) şu an MAVLink'le Pi'ye gönderilmiyor; yalnızca uçuş modu `HEARTBEAT`'ten okunabilir.

## 6. pi-deploy (PR #11) analizi — Vision arkadaşının "m00-pi-deploy'un altına branch aç" önerisi

- `ozellik/m00-pi-deploy` **2026-12-06 17:44'te squash merge edildi** (`f7e74f6`, Hüseyin), uzak dal silindi; `origin/main` ile dalın son hâli **birebir aynı**. Bu yüzden yeni dal `origin/main`'den açıldı (aynı içerik, squash sonrası geçmiş sorunu yok).
- Spec: `agent-os/specs/2026-12-05-m00-pi-deploy/` (spec.md, `implementation/kabul-testi.md`, `uygulama-notlari.md`). **Hepsini okumaya gerek yok**; gerekirse ilgili bölüm.

**OSD için hazır olanlar:**
| Ne | Nerede | Faydası |
|---|---|---|
| Tek Picamera2, iki akış aynı request'ten: ana 1920x1080 YUV420 (önizleme + kayıt), lores 640x360 (çıkarım) | `src/vision/pi_donanim.py`, spec madde 4 | A2 yapısının temeli |
| `Preview.QTGL` penceresi kamerayı algılamayı beklemeden gösterir; overlay `set_overlay(RGBA)` ile ayrı katman, kayda girmez | `src/vision/insan_tespiti.py`, `src/vision/overlay.py` | A2 hazır |
| `overlay_ciz`: saf fonksiyon, OpenCV headless, CI testli; bugün bbox, `cx, cy, conf`, FPS, liste çiziyor (metin ASCII) | `src/vision/overlay.py`, `tests/test_overlay.py` | OSD bunun genişletilmesi |
| Ölçümler: overlay 4–5,5 ms/kare; sensör → tespit sonucu medyan 43 / p95 54 ms; 30–31 FPS; `queue=False` −7 ms (uygulanmadı) | `implementation/kabul-testi.md` | Gecikme bütçesi |
| Her kare `SensorTimestamp` (JSONL `kare` satırı) | `src/vision/tespit_kaydi.py` | Senkron mekanizması |
| `config/tespit/pi.yaml` `ekran` bölümü (pencere/overlay boyutu 960x540, `overlay_her_n_kare`) | `src/vision/tespit_ayarlari.py` | OSD yerleşimi için `osd` bölümü eklenebilir (Betaflight editörünün karşılığı) |
| systemd kullanıcı servisi, deploy aracı, Pi testleri | `pi/insan-tespiti/`, `pi/deploy/` | Kurulum/dağıtım hazır |
| Kamera ve model `Protocol` arayüzleri | `insan_tespiti.py:108, 153` | Sim'de başka kamera kaynağı takılabilir |

**Eksikler (bu işte yapılacaklar, karar kullanıcının):**
1. **MAVLink yok** (pi-deploy kapsam dışı bırakmış). `pymavlink==2.4.50` zaten `requirements/common.txt`'te; yeni paket gerekmiyor (kural 4).
2. **Ekran HDMI'ye göre** (labwc + XWayland, `QT_QPA_PLATFORM=xcb`, 960x540 pencere). Kompozit için: Pi 5'te kompozit çıkışın açılması (config.txt display ayarı, NTSC) — **Trixie'de doğrulanmadı**; Pi 5'te kompozit 3,5 mm jak yerine kart üstü lehim noktalarından olabilir (doğrulanacak); pencere **tam ekran** olmalı (masaüstü/görev çubuğu VTX'e gitmesin); 16:9 → 4:3 (bant mı kırpma mı) kararı.
3. Overlay yalnızca algılama döngüsünde güncelleniyor → algılama takılırsa OSD donar; telemetri bağımsız güncellenmeli ya da yaşı gösterilmeli.
4. **Sim:** QtGL ve picamera2 yalnızca Pi'de. `overlay_ciz` laptopta Gazebo kamera görüntüsüyle OpenCV penceresinde çalışabilir (`requirements/laptop.txt` GUI'li OpenCV); telemetri PX4 SITL **UDP 14540** (Onboard modu, `Autopilot/ROMFS/px4fmu_common/init.d-posix/px4-rc.mavlink:26`). Gazebo kamera kaynağı Ahmet'in `deney/ekip-denemesi` dalında (`src/vision/zincir/kaynaklar.py`), **main'de değil** — nasıl kullanılacağı konuşulmalı.
5. `requirements/pi.txt` ilk yorumu "uçuşta ekran yok → headless OpenCV"; OSD ile uçuşta kompozit ekran olacak. Çizim headless ile sorun değil ama yorum/varsayım güncellenmeli.

## 7. Kullanıcının planı (sıra)

1. Yeni oturumda **kullanıcı başlatınca** `/grill-me` ile OSD'nin nasıl yapılacağını ayrıntılı netleştirmek.
2. Sonra Agent OS: `/agent-os:shape-spec` → `write-spec` → `create-tasks` → uygulama. Spec klasörü **bu klasör** (`agent-os/specs/2026-12-06-m24-osd/`).
3. FC'den Pi'ye gelecekleri okuyup OSD'yi hazırlamak, **simde denemek**, sonra Pi'de ve donanımda.
4. Vision arkadaşına (Yusuf Emre Ortatepe) yöntem basitçe anlatıldı (mesaj taslağı konuşmada hazırlandı).

## 8. Açık sorular (grill-me / shape-spec'te konuşulacak)

- A1 mi A2 mi (öneri A2)?
- Ekranda hangi elemanlar, nerede, hangi MAVLink mesajından? AUTO FOLLOW'a özel elemanlar?
- Yerleşim nasıl ayarlanacak (YAML `osd` bölümü mü, başka bir şey mi)?
- Bbox yaşı nasıl gösterilecek (1/2/3)?
- Telemetri güncellemesi algılamadan bağımsız mı olacak?
- MAVLink bağlantısının paylaşımı (m12 `AF_LOS` göndericisiyle) nasıl tasarlanacak? m12 henüz yok.
- Kompozit: NTSC 720x480, tam ekran, 16:9 → 4:3; Pi 5 kompozit çıkışının doğrulanması.
- Sim'de görüntü kaynağı (Gazebo kamerası; Ahmet'in dalı main'de değil).
- VTX marka/modeli (gelince Varsayımlar güncellenir); glass-to-glass gecikme ölçümü.
- Dal adı (`ozellik/m24-osd`) kesin mi?
