# m02 — Hailo yazılım yığınının Pi OS Trixie üzerinde kurulumu ve doğrulanması

Yol haritası madde 2. Branch `ozellik/m02-hailo-kurulum`.
Bu dosya 2026-12-05'te Pi üzerinde yapılan **kurulum ve ilk doğrulamanın kaydıdır**. Agent OS `shape-spec`/`write-spec`
sürecinden geçmedi. Madde 2'nin kapanması için gereken sürüm sabitleme (kural 4) henüz yapılmadı; bkz. "Açık konular".

## Ortam

| | |
|---|---|
| Donanım | Raspberry Pi 5 (8 GB, Model B Rev 1.1) + Camera Module 3 standart (imx708) + Hailo modülü (PCIe, `1e60:2864`) |
| Hailo çipi | `hailortcli fw-control identify`: **Board Name: Hailo-8**, Device Architecture: HAILO8 |
| OS | Raspberry Pi OS Trixie (Debian 13), imaj "Raspberry Pi reference 2026-12-05", Python 3.13.5 |
| Çekirdek | `6.18.65+rpt-rpi-2712` (`linux-image-rpi-2712 1:6.18.65-1+rpt1`) |
| Bootloader EEPROM | 2025/12/08; `rpi-eeprom-update` yeni sürüm olduğunu söylüyor, **güncellenmedi** |
| Depolama | 32 GB USB flaş; kurulum sonrası 18 GB boş |

Not: Ürün planı ve CLAUDE.md "Hailo AI Kit" diyor. AI Kit Hailo-8L (13 TOPS) içerir; takılı modül ise kendini Hailo-8
olarak tanıtıyor (26 TOPS sınıfı, ör. AI HAT+ 26T). Modelin `*_h8.hef` sürümü kullanılmalı. Ürün planındaki ifadenin
düzeltilmesi repo sorumlusunun kararı.

## Kurulum

Raspberry Pi'nin apt deposundan, tek komutla:

```bash
sudo apt update
sudo apt install hailo-all        # Hailo-8/8L meta paketi (Hailo-10 için hailo-h10-all; ikisi çakışır)
sudo reboot
```

- 229 yeni paket, 379 MB indirme (WiFi'da ~130 KB/s, yaklaşık 40 dk). Kurulum hatasız bitti (`RC=0`).
- Kurulum sırasında: `Failed to install PCIe driver to the DKMS tree. Trying to install PCIe driver without DKMS`.
  Sürücü `/lib/modules/6.18.65+rpt-rpi-2712/kernel/drivers/misc/hailo_pci.ko.xz` olarak yalnızca **bu çekirdek için**
  kopyalandı; dosya dpkg tarafından izlenmiyor. Bkz. Sorun 1.
- Yan etki: `hailo-all`, apt'den `python3-opencv 4.10.0+dfsg-5` ve çok sayıda `-dev` paketi (GStreamer, OpenCV, cmake)
  getirdi. Vision `.venv`'i (`--system-site-packages`) pip'teki `opencv-python-headless==5.0.0.93`'ü kullanır; venv
  paketi sistem paketinin önüne geçtiği için sorun beklenmiyor, ama ikisi yan yana durur.
- `/boot/firmware/config.txt` değiştirilmedi; PCIe kendiliğinden Gen3 (8.0 GT/s) çalışıyor.

## Kurulan sürümler

| Paket | Sürüm |
|---|---|
| `hailo-all` | 5.1.1 |
| `hailort` | 4.23.0 |
| `hailort-pcie-driver` (sürücü modülü `hailo_pci` 4.23.0, firmware 4.23.0) | 4.23.0 |
| `python3-hailort` (`hailo_platform` 4.23.0) | 4.23.0-1 |
| `hailo-tappas-core` | 5.1.0 |
| `python3-hailo-tappas` | 0:5.1.0 |
| `rpicam-apps-hailo-postprocess` | 1.15.0-1 |
| `hailo-models` | 1.0.0-2 |
| `python3-opencv` (yan etki) | 4.10.0+dfsg-5 |

Mevcut kamera yığını: rpicam-apps 1.15.0-1, libcamera0.8 0.8.0+rpt20261104-1, python3-picamera2 0.3.39-1.

## Doğrulama (2026-12-05)

1. **Sürücü ve cihaz:** yeniden başlatmadan sonra `hailo_pci` yüklü, `/dev/hailo0` var. dmesg:
   `Firmware loaded successfully`, `FW loaded, took 258 ms`, `Added board 1e60-2864, /dev/hailo0`.
2. **PCIe bağlantısı:** `LnkCap 8GT/s x4`, `LnkSta 8GT/s x1 (downgraded)`. Pi 5'in PCIe konnektörü tek hatlı (x1)
   olduğu için "downgraded" beklenen durum; hız Gen3.
3. **Kamerasız benchmark** (`hailortcli benchmark --time-to-run 10`):

   | Model (`/usr/share/hailo-models/`) | FPS (hw_only) | FPS (streaming) | HW gecikme |
   |---|---|---|---|
   | `yolov8s_h8.hef` | 309.6 | 309.8 | 6.66 ms |
   | `yolov6n_h8.hef` | 586.2 | 586.2 | 3.18 ms |

   Ölçüm sonrası CPU 63.7 °C, `throttled=0x0`. Pi'de fan/soğutucu durumu kaydedilmedi.
4. **Kamera + Hailo (rpicam-apps):** `rpicam-hello -t 10000 -n --post-process-file
   /usr/share/rpi-camera-assets/hailo_yolov8_inference.json --width 1280 --height 720 --framerate 30` → kesintisiz
   **30.01 FPS** (kamera hızı; darboğaz Hailo değil). JSON yolov8s_h8, 640x640 lores, eşik 0.4 kullanır.
5. **Tespit çıktısı:** aynı post-process ile `rpicam-vid` (4 sn, MJPEG) kaydında kutular çizildi: "person %52-58".
   Sahne çok yakın ve alttan çekilmiş bir insan; her karede tespit yok. Bu sayısal bir doğruluk ölçümü **değildir**.
   Test görüntüleri bir kişinin yüzünü içerdiği için silindi; repoya girmedi (kural 9).

Not: Kayıt servisi `kamera-kayit` (branch `ozellik/m00-pi-ucus-hazirligi`) açılışta kamerayı tutar; testlerden önce
`sudo systemctl stop kamera-kayit` ile durduruldu.

## Karşılaşılan sorunlar

1. **Sürücü DKMS'siz kuruldu.** Çekirdek güncellenirse (`apt full-upgrade` ile yeni `linux-image-rpi-2712`) sürücü yeni
   çekirdekte olmaz ve `/dev/hailo0` kaybolur. DKMS hatasının nedeni araştırılmadı (çekirdek başlıkları kurulu değil
   olabilir). Öneri: çekirdek paketlerini `apt-mark hold` ile sabitlemek; **henüz yapılmadı** (kullanıcı kararı).
2. **Çekirdek uyarısı (WARN).** Hailo post-process'li `rpicam-vid` başlarken 43 kez:
   `WARNING: ... at include/linux/rwsem.h:80 find_vma+0x6c/0x80`, `lr : hailo_vdma_buffer_map+0x8c/0x620 [hailo_pci]`,
   çekirdek `Tainted: W O`. Süreç çökmedi, tespit çalıştı. `hailortcli benchmark` ve `rpicam-hello` sırasında görülmedi.
   Büyük ihtimalle sürücü 4.23.0 ile çekirdek 6.18'in mmap kilidi kontrolü arasındaki uyumsuzluk (doğrulanmadı).
   Uzun koşularda izlenmeli.
3. **`rpicam-still` + Hailo post-process:** `Camera frontend has timed out!` ile takıldı (`timeout` 60 sn → kod 124).
   Hemen ardından post-process'siz `rpicam-still` ve post-process'li `rpicam-vid` çalıştı; kablo sorunu değil. Video akışı
   kullanılacağı için şimdilik engel değil.

## Açık konular (madde 2'nin kapanması için)

- **Sürüm sabitleme (kural 4):** yukarıdaki sürümler `Autopilot/tez/env/VERSIONS.md`, `Vision/requirements/pi.txt`
  (yorum olarak; apt paketleri), çatıdaki `docs/02-ortak-yazilim-surumleri.md` ve `agent-os/product/tech-stack.md`'ye
  yazılmalı. tech-stack'teki "Hailo yazılım yığını ve sürümleri (Pi OS Trixie uyumu doğrulanmadı)" maddesi bu kayıtla
  güncellenebilir (repo sorumlusu).
- Çekirdek ve Hailo paketlerinin `apt-mark hold` ile sabitlenmesi (Sorun 1).
- Hailo-8 / AI Kit (8L) ifadesinin ürün planında düzeltilmesi.
- Python API (`hailo_platform`) ile Vision kodundan çıkarım: venv `--system-site-packages` ile `hailo_platform` görünür
  mü, NumPy 2.4.6 (pip) ile çalışır mı — denenmedi.
- Kendi modelimiz (`.pt` → `.hef` dönüşümü, Dataflow Compiler) madde 7'nin konusu; burada yalnızca hazır modeller denendi.
- Bootloader EEPROM güncellemesi yapılsın mı (yapılmadı).
