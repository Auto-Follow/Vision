# Pi doğrulaması — Görev Grubu 11

Tarih: 2026-12-05, 2026-12-06 · Pi: `dronepi.local` (Raspberry Pi 5, Raspberry Pi OS Trixie, Python 3.13.5, Camera Module 3 / imx708, Hailo-8)
Doğrulanan Vision commit'leri: `5a1f037` (ilk deploy), `c7b4116`, `16cf392`, `6c822fb` (son deploy).

Durum: 11.1–11.12 tamam (11.5 skor karşılaştırması ve 11.8 overlay ölçeklemesi 2026-12-06'da `6c822fb` ile kapatıldı). Grup 12'ye geçilmedi.

## Sonuçlar

| Madde | Komut / ölçüm | Sonuç | Düzeltme |
|---|---|---|---|
| 11.1 HEF | `sha256sum ~/auto-follow-modeller/hailo-model-zoo-v2.18.0/hailo8/*.hef` | yolov8s `69540ff8…ec43b`, yolov8n `eebaf6e4…51917`; `pi.yaml` ile aynı | — |
| 11.2 deploy | `python3 pi/deploy/deploy.py ozellik/m00-pi-deploy` | İlk deploy: klon + venv + pip, 119 passed, duman testi **çalıştı** (skipped 0), kod 0. `deploy.log` satırı `no=0001 … req=degisti … sonuc=TAMAM`. Laptopta olmayan ref → 33, kirli ağaç → 32 | — |
| 11.3 kamera-kayit | `systemctl is-active/is-enabled kamera-kayit` | `inactive` / `enabled`: kamera boştu, durdurmaya gerek olmadı. Açılışta yine başlar (Grup 12'de `kur.sh` disable eder) | — |
| 11.4 HEF içeriği | `hailortcli parse-hef yolov8s.hef` | Giriş `yolov8s/input_layer1` UINT8 NHWC 640x640x3; çıkış `yolov8s/yolov8_nms_postprocess` FLOAT32 HAILO NMS BY CLASS (80 sınıf, sınıf başına en çok 100 kutu). HEF içi NMS: skor eşiği **0.200**, IoU **0.70**. `tespit.esik` (0.4) HEF eşiğinden yüksek → etkili | — |
| 11.5 lores kanal sırası | Ana akış (YUV420 → RGB, 640x360'a küçültülmüş) ile lores kanalları arasında korelasyon | `BGR888` kabul edildi: lores[0]↔R 0.999, lores[2]↔B 0.999 → **bellekte R,G,B**. `RGB888` kabul edildi: lores[0]↔B 0.998, lores[2]↔R 0.999 → bellekte B,G,R. Koddaki seçim (`LORES_BICIMI="BGR888"`, `LORES_BELLEK_SIRASI="RGB"`) doğru. m02 örneği `RGB888` kullandığından modele **ters kanal** veriyordu. Test videosunda renkler doğal. **Skor karşılaştırması (2026-12-06):** aynı 150 lores karesi hem doğru sırayla (RGB) hem kanalları ters çevrilerek (`RGB888` seçilseydi modele gidecek B,G,R) modele verildi, tek kişi kadrajda: doğru sıra medyan **0.906** (0.887–0.918), ters sıra medyan **0.872** (0.822–0.895); 150 karenin hepsinde doğru sıra daha yüksek (ortalama fark +0.036). İkisinde de her karede 1 kutu, ≥0.4 oranı 1.00: ters kanal tespiti bozmuyor ama skoru sistematik düşürüyor. Betik repo dışı: Pi'de `~/auto-follow-araclar/skor_karsilastir.py` | `pi_donanim.py` yorumu "doğrulandı (2026-12-05)" (`c7b4116`) |
| 11.6 kamera yapılandırması | `sensor_modes`, `camera_configuration()`, `ScalerCrop` | Modlar: 1536x864@120, **2304x1296@56** (seçilen), 4608x2592@14. `ScalerCrop` = `ScalerCropMaximum` = (16, 24, 4608, 2592): tam görüş alanı. Ana 1920x1080 YUV420 stride 1920; lores 640x360, stride 1920; raw `BGGR_PISP_COMP1` 2304x1296. "Camera configuration has been adjusted!" uyarısı zararsız (boyutlar istenenle aynı). Hepsi 16:9 → ana ve lores aynı görüş alanı | — |
| 11.7 kodlayıcı | `MJPEGEncoder` sınıfı, `inspect.signature(Output.outputframe)`, sahte `Output` ile ilk 5 kare | `MJPEGEncoder` → `LibavMjpegEncoder`. `JpegEncoder(q=75)` YUV420 ana akışı doğrudan kodluyor (kareler `ffd8` ile başlıyor). İmza `(self, frame, keyframe=True, timestamp=None, packet=None, audio=False)`. `timestamp` 0'dan başlayan göreli µs (0, 33321, 66643, …); `encoder.firsttimestamp` mutlak µs (11057286594) | — |
| 11.8 saat | `SensorTimestamp` ile `CLOCK_BOOTTIME`/`CLOCK_MONOTONIC` | SensorTimestamp ≈ monotonik saat (fark ~20–55 ms, kare gecikmesi); bu açılışta BOOTTIME ≈ MONOTONIC (askıya alma yok). SensorTimestamp değerleri 1000 ns'nin katı (µs çözünürlük) | Varsayım olarak kalır |
| 11.8 önizleme | `--ekran otomatik` | **Sorun:** Pi'de `qtwayland5` kurulu değil; Qt `wayland` eklentisini seçince süreç abort etti (kod 134; servis olsaydı 3 s'de bir yeniden başlama döngüsü). XWayland soketi var (`/tmp/.X11-unix/X0`, labwc). `QT_QPA_PLATFORM=xcb DISPLAY=:0` ile QtGL pencere açıldı, YUV420 ana akış gösteriliyor, 30 FPS, overlay 4–5 ms. **Overlay ölçeklemesi (2026-12-06, `grim` ekran görüntüsü):** varsayılan overlay 960x540 = pencere 960x540 (1:1), kutu kişiyle hizalı, overlay medyan 4.2 ms. `--ayarla ekran.overlay_genislik=640 --ayarla ekran.overlay_yukseklik=360` ile RGBA katman pencereyi tam doldurdu ve kutu yine hizalı kaldı → `set_overlay` katmanı pencereye ölçekliyor; büyütülen yazı ve çizgiler bulanıklaşıyor, overlay 3.9 ms (kazanç ~0.3 ms). Varsayılan 960x540 korunur | Pencere açılırken program `QT_QPA_PLATFORM=xcb`, `DISPLAY=:0` ayarlar (kullanıcı değeri korunur), test eklendi (`c7b4116`). Kullanıcı kararı: qtwayland5 kurulmaz |
| 11.9 hata yolları | `rpicam-hello -n -t 0` açıkken program; ayrı süreç `VDevice()` tutarken program ve duman testi | Kamera meşgul: `RuntimeError: Camera __init__ sequence did not complete. <- RuntimeError: Failed to acquire camera: Device or resource busy` → **kod 4**, mesaj doğru. Hailo meşgul: `hailo_platform.pyhailort.pyhailort.HailoRTException: libhailort failed with error: 74 (HAILO_OUT_OF_PHYSICAL_DEVICES)` ← `HailoRTStatusException: 74` → **kod 5**. Duman testi Hailo meşgulken **skip** | Eşleme sezgileri tuttu, değişiklik yok |
| 11.10 parça numarası | `ls ~/kayitlar/oturum_000*/` | Eski `kamera-kayit` oturumları `parca_0000.mjpeg` ile başlıyor → `ILK_PARCA_NO = 0` doğru | — |
| 11.11 apt sürümleri | `dpkg-query -W …` | `requirements/pi.txt` yorumuna yazıldı. `qtwayland5` kurulu değil (aday 5.15.15-3), `wf-recorder` kurulu değil (aday 0.5.0-2) | VERSIONS.md / docs/02 / tech-stack.md kararı repo sorumlusunda |
| 11.12 düzeltmeler | — | (1) xcb önizleme `c7b4116`; (2) `hailort.log` ignore `16cf392`: HailoRT çalışma klasörüne (repo kökü) log yazıyor, Pi deploy'u ağacı kirli sayıp 14 ile duruyordu. İlk seferde dosya eski commit'in `.gitignore`'unda olmadığından elle `/tmp`'ye taşındı; (3) `kamera.dondur_180` ayarı `6c822fb` (masadaki kamera ters takılı; varsayılan false, testte `--ayarla kamera.dondur_180=true`). Her biri testli, push + deploy edildi | — |

## Ek gözlemler

- **SSH oturumunda `systemctl --user` çalışıyor** (`is-active insan-tespiti` → `inactive`): Grup 2/9'un açık sorusu kapandı.
- **Normal çalışma (ekransız, kayıtsız):** 30 FPS; medyan kare_alma 22 ms, ön işleme 0.3 ms, çıkarım 10.5 ms, son işleme 0.3 ms.
- **Pencere + kayıt açık:** 30 FPS'e yakın; kare_alma ~18 ms, overlay 4–5 ms.

- 2026-12-06: Pi açılışında `kamera-kayit` yine başladı ve kamerayı tuttu (`oturum_0007`); kullanıcı onayıyla `sudo systemctl stop kamera-kayit` yapıldı. Açılışta başlaması Grup 12'de `kur.sh` ile kapanır.
- **11.14 testler:** 2026-12-06'da kod değişmedi; laptopta ilgili modül testleri `6c822fb`'de geçmişti. Pi'de son deploy (`deploy.log` no=0005, `6c822fb`): 121 passed, skipped 0 → Hailo duman testi çalıştı.

## Test videosu (kullanıcı kadrajda)

- Komut: `timeout -s INT 60 .venv/bin/python -m vision.insan_tespiti --ayar config/tespit/pi.yaml --ekran acik --ayarla kamera.dondur_180=true` (nohup, arka planda; görüntü Pi ekranında da açık).
- Oturum `oturum_0006_20261205_214819`: ham kayıt 1764 kare, `kayit.log` son DURUM `fps=29.6 temp=71.9'C throttled=0x0`, çıkış kodu 0.
- Overlay'li video repo dışı betikle üretildi: Pi'de `~/auto-follow-araclar/overlay_video.py` (Vision venv'iyle; `pts_metni(kare_pts_us(...))` ile kare↔tespit eşleşmesi, `overlay_ciz` ile çizim, mp4v 30 FPS). Çıktı `~/auto-follow-kayitlar/test-videolari/oturum_0006_20261205_214819_overlay.mp4` (89.6 MB, sha256 `53fc6f45dec9f6d20e5daeb62576bf74167c964ebbc54742d5e26e01a67ab834`), laptopta `~/Videos/auto-follow/`. Video repoya girmez (kural 9).
- **Bulgu (Grup 12'de incelendi ve düzeltildi, `e564290`; ayrıntı `kabul-testi.md`):** Tespit döngüsü 49 özet saniyesinin 18'inde 29 FPS'in altına düştü, ikisinde 1 FPS'e indi; kayıt karelerinin %86'sı (1516/1764) bir tespit satırıyla eşleşti. Kayıt sürerken bir kez video betiği de çalıştırıldı, takılmaların bir kısmı ondan olabilir. 12.6/12.8'de (kare kaybı, `buffer_count`, CPU, `dmesg`) ayrıca ölçülecek.
- Önceki kısa denemede (`oturum_0005`, kamera ters) gövde bir kez ayrı kişi olarak (0.49) işaretlendi; döndürülmüş görüntüde bakılacak.

## Açık kalanlar

- Grup 12 başlamadı: `kur.sh` (kullanıcı onayıyla), yeniden başlatma, kabul ölçümleri, FPS takılmalarının nedeni.
