# Pi kabul testi — Görev Grubu 12

Pi: `dronepi.local` (Raspberry Pi 5, Raspberry Pi OS Trixie, Python 3.13.5, Camera Module 3 / imx708, Hailo-8). Kök dosya sistemi: SanDisk Cruzer Blade USB flash bellek (`/dev/sda2`, ext4).

Durum (2026-12-06): kabul adımları 1–8 tamam. Kabul ölçümleri Vision `e564290` kodu ile yapıldı; Pi'deki son deploy `49394e5` (yalnız doküman farkı). Tespit döngüsü takılmaları kabul ölçümlerinden önce incelendi ve düzeltildi (aşağıda "Ön inceleme").

## Özet

| Kabul adımı | Sonuç |
|---|---|
| 1. Deploy, testler | Tamam: `deploy.log` no=0007, 123 passed, 1 skipped (servis Hailo'yu tutarken duman testi skip); "servis eski kodla çalışıyor" hatırlatması çıktı |
| 2. Açılışta servis, pencere ve overlay | Tamam: yeniden başlatmadan ~40 s sonra pencere ve overlay HDMI ekranda; log komutu düzeltildi (`5eeb589`) |
| 3. `stop` sonrası elle ~60 s | Tamam: 64 s, çıkış kodu 0 |
| 4. Kadrajdaki kişi | Tamam: ekranda kutu, `cx, cy, conf`, sağ üst liste ve FPS; JSONL'de 1918/1918 karede kişi |
| 5. Parça, pts, kare kaybı | Tamam: 2 parça, kare kaybı %0; JSONL ↔ `pts.txt` ↔ parça birebir eşleşti |
| 6. FPS, gecikme, CPU, sıcaklık, throttled, dmesg | Tamam: 30–31 FPS, çıkarım medyan 10.2 ms, en çok 73.6 °C, `0x0`; dmesg WARN yalnız açılışta |
| 7. HDMI'siz açılış, kamera meşgul | Tamam: HDMI'siz servis çalışır (labwc sanal çıkış); kamera meşgul → kod 4, döngü yok |
| 8. Varsayımlar | Aşağıda madde madde |

`buffer_count` = **8** (değişmedi): 8 ve 4'te kare kaybı yok; 8 yavaş diskteki takılmalara karşı pay bırakır.

## Ön inceleme: tespit döngüsü takılmaları (2026-12-06)

Grup 11'deki test videosunda tespit döngüsü 49 saniyenin 18'inde 29 FPS'in altına düşmüştü (`pi-dogrulama.md`). Grup 12'nin ölçümlerinden önce nedeni arandı.

### Yeniden üretme (`6c822fb`)

Komut (pencere ve kayıt açık, 60 s, başka iş yok):

```
timeout -s INT 60 .venv/bin/python -m vision.insan_tespiti --ayar config/tespit/pi.yaml --ekran acik --ayarla kamera.dondur_180=true
```

- **Tespit döngüsü:** 1763 kareden 1688'i işlendi; 55 özet saniyesinin 8'i 29 FPS'in altında (en düşük 10 FPS).
- **Ham kayıt:** `pts.txt` 1764 kare, en uzun aralık 33.3 ms, **kare kaybı yok**. Sorun yalnızca tespit döngüsünde.
- **Kare aralıkları:** JSONL'deki `sensor_ts_ns` aralıklarında 10 boşluk var (66–700 ms). Boşluktan sonraki karenin `kare_alma` süresi ~1 ms: kare zaten bekliyordu, yani döngü ölçülen aşamaların (kare alma, ön işleme, çıkarım, son işleme) **dışında** bloke oldu. Boşluklar düzenli olarak 93 karede bir geldi.
- **Yük ve kernel:** CPU ~%71 boşta, sıcaklık ~65 °C, `throttled=0x0`. `dmesg`'deki `hailo_vdma_buffer_map` → `find_vma` WARN'ları (17 adet) yalnızca açılışta, Hailo'nun ilk buffer eşlemesinde, aynı 15 ms içinde geliyor; takılmalarla ilgisiz.

### Neden (strace)

`strace -f -T` ile ana döngü iş parçacığında 30 ms'yi aşan çağrılar:

1. **JSONL `fsync`'i:** `tespit_kaydi.py` saniyede bir ana döngüde `flush` + `os.fsync` yapıyordu. USB bellekte bir çağrı 100–760 ms sürdü; 45 s'de toplam 5.4 s. A/B denemesi (repo dışı sarmalayıcıyla yalnız JSONL `fsync`'i kapatıldı): atlanan kare ~77 → ~30.
2. **Kilit çekişmesi:** `fsync` kapalıyken kalan takılmalarda ana iş parçacığı `futex`'te 70–270 ms bekledi. Bekleyişler, kayıt iş parçacığının 9–10 baytlık `pts.txt` `write`'larının bittiği anda (µs farkla) bitiyordu. `ParcaliMjpegYazici.kare_yaz` diske yazarken `_kilit`'i tutuyor, ana döngü de her karede `olaylari_al()` ile aynı kilidi bekliyordu.

Kök neden yavaş USB flash bellek. Kayıt ~1.7 MB/s yazıyor; bu bellekte tek bir `write` bile yüzlerce ms takılabiliyor.

### Düzeltme (`e564290`, kullanıcı kararı: "ikisini de düzelt")

- **`tespit_kaydi.py`:** Satırlar bellekte birikir ve saniyede bir tek blok halinde ayrı bir yazıcı iş parçacığına (`tespit-kaydi-yazici`) verilir. `write` + `flush` + `fsync` orada yapılır.
  - Güç kesintisinde en çok ~1 s'lik satır kaybı garantisi korunur.
  - `kayit` olayları beklemeden kuyruğa girer, böylece satır sırası korunur; `baslik` ve `bitis` diske inene kadar beklenir.
  - Yazıcıdaki `OSError` bir sonraki çağrıda ana iş parçacığında yükselir. Davranış önceki gibi ana döngüden "çalışma hatası" ile çıkmaktır.
- **`ham_kayit.py`:** Olay kuyruğu ayrı ve kısa tutulan `_olay_kilidi` ile korunur (kilit sırası `_kilit` → `_olay_kilidi`). `olaylari_al()` disk I/O'sunu beklemez.
- **Testler:** 3 yeni test eklendi (yavaş `fsync` döngüyü bekletmez ve sıra korunur; yazıcı hatası yükselir ve kapanış takılmaz; `olaylari_al` dosya kilidi tutulurken beklemez). Üçü de eski kodda başarısız oluyor. Laptopta 123 passed, 1 skipped; Pi deploy'u `no=0006`: 124 passed, skipped 0.

### Doğrulama (`e564290`)

| Ölçüm | `6c822fb` (60 s) | `e564290` (60 s) | `e564290` (150 s, 2 parça geçişi) |
|---|---|---|---|
| Tespit döngüsü kare / beklenen | 1688 / 1763 | 1764 / 1763 | 4461 / 4462 |
| 29 FPS altı özet saniyesi | 8 / 55 (en düşük 10) | 0 / 57 | 0 / 145 (en düşük 29) |
| 40 ms üstü kare aralığı | 10 (en uzun 700 ms) | 1 (66 ms, açılıştaki 2. kare) | 2 (66 ms, 133 ms) |
| Ham kayıt kare kaybı | 0 | 0 | 0 (4465 kare) |
| CPU (vmstat ort.) | us 13 / sy 3 / wa 5 | us 15 / sy 3 / wa 8 | — |
| Sıcaklık, throttled | 65 °C, 0x0 | — | 69.7 °C, 0x0 |

- **Kalan küçük gecikme:** 150 s'deki 133 ms'lik boşluk 30 s'lik `DURUM` satırıyla aynı anda geldi. `HamKayit.periyodik` ana döngüde `vcgencmd` çağırıyor, klasör boyutunu hesaplıyor ve `kayit.log`'u `flush` ediyor. 30 s'de bir ~1–4 kare kayıp; düzeltilmedi, açık nokta.
- **Parça geçişleri:** Geçişte eski parçanın `fsync`'i kodlayıcı iş parçacığında yapılıyor. Ana döngüyü bekletmedi, ham kayıtta da kare kaybı olmadı.
- **Donanım önerisi (karar repo sorumlusunda):** Kayıtların ve kök dosya sisteminin USB 2.0 flash bellek yerine daha hızlı bir ortamda (NVMe/SSD ya da A2 sınıfı microSD) olması bu tür takılmaları kökten azaltır.

Ölçüm betikleri repo dışında, Pi'de `~/auto-follow-araclar/` altında: `jsonl_analiz.py` (kare aralıkları), `fsyncsiz_calistir.py` (A/B sarmalayıcısı), `skor_karsilastir.py` (11.5).


## Kabul adımları (2026-12-06)

### 12.1 `kur.sh`

Önceki durum: `graphical.target`, lightdm `autologin-user=yusuf`, `autologin-session=rpd-labwc`, `Linger=no`, `kamera-kayit` enabled/inactive.

- **Birinci çalıştırma (kod 0):**
  - Açılış modu "Tamam": `raspi-config nonint do_boot_behaviour B4` **çalışmadı**, gerek yoktu.
  - `kamera-kayit` `disable --now` ile kapatıldı; `/etc/systemd/system/kamera-kayit.service` ve `~/ucus/` dosyaları duruyor.
  - Linger açıldı; unit kopyalanıp etkinleştirildi.
- **İkinci çalıştırma (kod 0):** Adımlar "zaten yapılmış" diye geçildi, unit yeniden kopyalandı. `kur.sh` tekrar çalıştırılabilir.
- **Kontrol:** `systemctl is-enabled kamera-kayit` → `disabled`; `loginctl show-user` → `Linger=yes`; `systemctl --user is-enabled insan-tespiti` → `enabled`.
- **Açık nokta:** B4 komutunun Trixie/labwc'de otomatik oturumu doğru kurduğu denenmedi; Pi zaten o durumdaydı. `sudo raspi-config nonint get_*` komutları SSH'ta takıldı (120 s'de bitmedi), süreç sonlandırıldı.

### 12.2 Kabul adımı 1: deploy

Servis çalışırken `python3 pi/deploy/deploy.py ozellik/m00-pi-deploy`:

```
[pi] deploy.log: no=0007 saat=2026-12-06T15:13:53+03:00 sha=49394e5… req=ayni pytest=passed:123,failed:0,skipped:1,errors:0 python=3.13.5 sonuc=TAMAM
[laptop] insan-tespiti.service çalışıyor: servis eski kodla çalışıyor, yeni kod için yeniden başlatın: ssh dronepi.local systemctl --user restart insan-tespiti.service
```

Skip edilen test Hailo duman testi: cihazı servis tutuyor (spec'teki beklenen davranış).

### 12.3 Kabul adımı 2: açılışta servis

- **Yeniden başlatma:** `sudo systemctl reboot`. Servis oturum açılmadan başladı.
  - `ekran: Wayland soketi bulundu: /run/user/1000/wayland-0; pencere açılıyor` → kayıt `BASLA` → `tespit döngüsü başladı`.
  - İlk saniye 17 FPS (açılış), sonra 28–31 FPS.
- **Ekran:** `grim` görüntüsünde 960x540 QtGL penceresi, yeşil kutu, `#1 cx, cy, conf` etiketi, sağ üstte FPS ve liste görünüyor. Servis YAML varsayılanıyla (`dondur_180: false`) çalıştığından masadaki ters kamerada görüntü ters.
- **Sorun → düzeltme (`5eeb589`):** `journalctl --user -u insan-tespiti` "No journal files were found" dedi. Raspberry Pi OS'ta journal kalıcı değil (`Storage=auto`, `/var/log/journal` yok), kullanıcı journal dosyası oluşmuyor. Doğru komut `journalctl --user-unit insan-tespiti`; README, unit yorumu ve `kur.sh` çıktısı güncellendi.

### 12.4–12.6 Kabul adımları 3–5: elle çalıştırma, tespit, kayıt

```
systemctl --user stop insan-tespiti
timeout -s INT 65 .venv/bin/python -m vision.insan_tespiti --ayar config/tespit/pi.yaml --ayarla kamera.dondur_180=true
```

- **Çalışma:** Oturum `oturum_0016_20261206_151631`, 64 s; `ekran: otomatik` Wayland'ı buldu; çıkış kodu 0 (SIGINT).
- **Tespit:** 1918 JSONL kare satırı, hepsinde kişi (conf ~0.80–0.88). Ekran görüntüsünde kutu kişinin üzerinde.
- **Ham kayıt:** `parca_0000.mjpeg` 104 MB (1801 kare), `parca_0001.mjpeg` 6.8 MB (118 kare), `pts.txt` 1919 satır.
  - Aralık medyanı 33.321 ms, en uzunu 33.343 ms → **kare kaybı %0**.
  - `kayit.log`: `BASLA`, 30 s'de bir `DURUM … fps=30.0`, `DURDUR (sinyal (SIGINT))`, `BITTI`.
- **Eşleştirme** (repo dışı `~/auto-follow-araclar/eslestir.py`, `vision.tespit_kaydi.pts_ms` ile):
  - 1918 kare satırının 1917'si `pts.txt`'de birebir bulundu. Bulunmayan kare 1: pts'i −33.324 ms, kayıt başlamadan önceki kare (spec'te tanımlı).
  - Elle örnek: `kare_no=1802`, `sensor_ts_ns=197632801000` → pts 60011.977 ms → `pts.txt` 1802. veri satırı → `parca_acildi` olayına göre `parca_0001.mjpeg`'in 1. karesi; kişi `cx=467.7 cy=533.9 conf=0.803`.

### 12.7 `mkv_yap.sh` ve `videolari_al.sh` (PR #9, Pi'deki kopyalar)

- **`~/ucus/mkv_yap.sh ~/kayitlar/oturum_0016_…`:** "2 parça birleştiriliyor" → `oturum_0016_….mkv`, 106 MB. `ffprobe`: mjpeg 1920x1080, 30/1, **1919 kare**, 63.966 s. Yeni oturumla çalışıyor.
- **`videolari_al.sh`:** Betiğin tamamı çalıştırılmadı; Pi'deki tüm `~/kayitlar` klasörünü (5.3 GB) laptopa çekeceği için izin denetiminde reddedildi.
  - Yerine betiğin `rsync` seçenekleriyle (`-a --partial -e "ssh -o BatchMode=yes"`) yeni oturumun `pts.txt`, `kayit.log` ve `parca_0001.mjpeg` dosyaları çekildi: 33 s, sha256'lar Pi'dekilerle aynı, `ffprobe` 118 kare.
  - Klasör yapısı eskiyle aynı olduğundan betik değişmeden çalışır.
- **Sorun (PR #9'a not):** `videolari_al.sh` devam eden oturumu atlamak için yalnızca `kamera-kayit`'in etkin olup olmadığına bakıyor. Artık kaydı `insan-tespiti` kullanıcı servisi yapıyor; betik bu haliyle yazılmakta olan oturumu da yarım kopyalar. `systemctl --user is-active insan-tespiti` kontrolü eklenmeli.
- **WiFi:** Aktarım hızı ~135–205 KB/s (2.4 GHz, kanal 1, sinyal −63 dBm); 212 MB'lık oturum ~20 dk sürüyor. Dünkü test videosunun yarım kalması da bundan. Büyük aktarımlar için USB/ethernet ya da 5 GHz önerilir.

### 12.8 Kabul adımı 6: performans

Pencere ve kayıt açık, `oturum_0016` (ilk 30 kare hariç), Hailo-8 + yolov8s:

| Aşama | Medyan [ms] | p95 [ms] | En çok [ms] |
|---|---|---|---|
| kare_alma | 17.94 | 18.25 | 38.83 |
| on_isleme | 0.29 | 0.42 | 0.56 |
| cikarim | 10.18 | 10.43 | 13.25 |
| son_isleme | 0.34 | 0.42 | 0.49 |
| overlay (özet satırı) | ~4.2–5.4 | ~4.5–5.5 | — |

- **FPS:** Özet saniyelerinin hepsi 30–31.
  - `kare_alma` kameranın 30 FPS'ini beklemeyi içerir; döngü kamerayla sınırlı.
  - Hailo çıkarımı ~10 ms, yani döngünün ~%30'u.
- **Kayıtlı/kayıtsız** (`--kayitsiz`, 60 s, `oturum_0017_…_kayitsiz`): FPS ikisinde de 30–31. Fark CPU'da:

  | vmstat ortalaması | us | sy | id | wa |
  |---|---|---|---|---|
  | Kayıtlı | 15.0 | 2.9 | 65.8 | 7.9 |
  | Kayıtsız | 9.5 | 2.3 | 82.0 | 0.1 |

  Ham kayıt (JpegEncoder q=75, 1080p30) ~6 puan CPU, ~8 puan iowait (USB bellek) getiriyor.
- **Sıcaklık ve throttled:** 70.8 → 73.6 °C (60 s), `throttled=0x0`. 150 s'lik testte 69.7 °C, `0x0`.
- **dmesg:** Her açılışta 17 adet `WARNING … find_vma … hailo_vdma_buffer_map` (hailo_pci, out-of-tree modül), aynı 15 ms içinde, model açılışında. Çalışma sırasında WARN yok.
- **Uçtan uca gecikme ve `buffer_count`/`queue`** (sensör zamanından JSONL kare satırının duvar saatine; `CLOCK_REALTIME − CLOCK_MONOTONIC` ofsetiyle; 40 s, pencere + kayıt):

  | Ayar | Tespit karesi | Ham kayıt kaybı | Gecikme medyan / p95 / en çok [ms] |
  |---|---|---|---|
  | `buffer_count` 8, `queue=True` (varsayılan) | 1918/1918 | 0 | 43 / 54 / 67 |
  | `buffer_count` 4, `queue=True` | 1169/1170 | 0 | 40 / 46 / 47 |
  | `buffer_count` 8, `queue=False` (repo dışı `queuesuz_calistir.py`) | 1167/1168 | 0 | 36 / 40 / 41 |

  - **Seçim:** `buffer_count` 8 kalır; hiçbir ayarda kayıp yok, fazla tampon yavaş diskteki takılmalara pay bırakır.
  - **Öneri:** `queue=False` gecikmeyi ~7 ms azaltıyor. Kod değişikliği gerektirir; m10'daki kontrol döngüsünde değerlendirilmeli (açık nokta).
  - **Ölçüm belirsizliği:** Taban koşusu 20 dk önce yapıldı; ofsetteki olası NTP kayması birkaç ms.

### 12.9 Kabul adımı 7: hata durumları

| Durum | Nasıl | Sonuç |
|---|---|---|
| HDMI takılı değilken açılış | Kullanıcı HDMI'yi çıkardı (`/sys/class/drm/…HDMI-A-1/status` = `disconnected`), `sudo systemctl reboot` | Servis başladı, `NRestarts=0`. labwc HDMI yokken de başlıyor ve `NOOP-1 "Headless output"` çıkışını açıyor, Wayland soketi var. Program pencereyi bu sanal çıkışa açtı (penceresiz yola düşmedi). Tespit + kayıt 30–31 FPS. Sıcak takma (16:08): kullanıcı kabloyu Pi'nin diğer micro-HDMI girişine taktı (`HDMI-A-2`, 1920x1080@60). Sanal çıkış kapandı, pencere ve overlay monitörde göründü (`grim`); servis yeniden başlamadı (`NRestarts=0`), 31 FPS |
| Kamera meşgul (servis çalışırken ikinci örnek) | `.venv/bin/python -m vision.insan_tespiti --ayar config/tespit/pi.yaml --ekran kapali` | **Çıkış kodu 4**. Mesaj eski servisi, tespit servisini ve `pgrep -af 'rpicam\|python'` komutunu listeliyor |
| 2–5 kodlarında yeniden başlatma döngüsü yok | `rpicam-hello -n -t 25000` kamerayı tutarken `systemctl --user start insan-tespiti` | `status=4/NOPERMISSION`, `Failed with result 'exit-code'`, **`NRestarts=0`**, servis `failed`'da kaldı (`RestartPreventExitStatus=2 3 4 5`) |
| Çökme → yeniden başlama (Qt penceresi açılırken çökmenin benzeri) | `kill -SEGV <MainPID>` | `code=killed, status=11/SEGV` → 3 s sonra `Scheduled restart job, restart counter is at 1` → yeniden başladı |
| Çökmede veri | Çöken oturum `oturum_0017_20261206_153100` (~16 s) | `pts.txt` 498 kare, parça 34.8 MB, JSONL 490 kare satırı, son satır tam; `bitis` ve `kayit.log` `DURUM`/`BITTI` yok. Bellekte bekleyen ≤1 s'lik JSONL satırı kayboldu (tasarım sınırı) |
| Disk eşiği, açılışta | `--ayarla kayit.en_az_bos_alan_mb=<boş+5000>` | `HATA: yetersiz disk alanı (13990 MB < 18991 MB), kayıt başlatılmadı`; tespit ve JSONL sürdü, 31 FPS, çıkış kodu 0 |
| Disk eşiği, çalışırken | `--ayarla kayit.en_az_bos_alan_mb=<boş−40>` (diski doldurmadan; kayıt ~1.7 MB/s) | 20. s'de `DURDUR (disk doluyor: 13950 MB)` → `DURUM` → `BITTI`; JSONL'de `kayit/durdu` olayı. Tespit 49 s boyunca sürdü (1479/1479 kare; kayıt dururken tek ~2 karelik boşluk, dosyaların `fsync`'i ana döngüde) |

Qt penceresi açılırken çökme olursa geçici çözüm penceresiz çalışmaktır. Çöken servis 3 s'de bir yeniden başlar (yukarıdaki SEGV denemesi). README'deki yol: `systemctl --user edit insan-tespiti` ile `ExecStart`'a `--ekran kapali` eklenir, geri almak için `systemctl --user revert insan-tespiti`. Pi'deki klondaki `pi.yaml` değiştirilmez, değiştirilirse deploy kirli ağaçta durur.

### 12.10 Kabul adımı 8: Varsayımlar (Vision `e564290`)

**Ortak spec'e ait (varsayım olarak kalır)**
- [x] Piksel kuralı ve kutu biçimi: overlay kutuları ekranda kişinin üzerine oturuyor; JSONL koordinatları 1920x1080 ana akış pikseli. Bu sistem içinde tutarlı; kural ortak spec yazılınca kesinleşir. m10 için 2304x1296 dönüşümü açık.
- [x] JSONL alanları ICD değil: değişmedi, `bicim_surumu: 1`.
- [x] `SensorTimestamp` monotonik: 11.8'de `CLOCK_MONOTONIC`'e ~20–55 ms (kare gecikmesi) yakın; bu açılışta BOOTTIME = MONOTONIC. Varsayım olarak kalır.

**Kullanıcı tarafından teyit edilenler**
- [x] Kayıt ham ve kutusuz, biçim `kamera-kayit` ile aynı: `parca_NNNN.mjpeg` + `pts.txt` (`# timecode format v2`) + `kayit.log`; `mkv_yap.sh` değişmeden birleştiriyor.
- [x] Yeni servis `kamera-kayit`'in yerini aldı: disabled, dosyaları duruyor.
- [x] JSONL `~/auto-follow-kayitlar/tespit/` altında.
- [x] YOLOv8s kullanılıyor (`model.secili: yolov8s`).
- [x] Disk eşiğinde kayıt duruyor, tespit sürüyor (12.9).

**Merge edilmemiş işlere bağımlılık (açık, repo sorumlusu)**
- [ ] PR #9 (`pi/kamera-kayit/`) main'de değil. Disable adımı PR #9'un Pi kurulumuna göre çalıştı. `videolari_al.sh`'a `insan-tespiti` kontrolü gerekiyor (12.7).
- [ ] Hailo sürüm PR'ları merge edilmedi.
- [ ] apt paketlerinin kural 4 kapsamında `VERSIONS.md` / `docs/02` / `tech-stack.md`'ye yazılması.

**Pi'de doğrulanacak**

| Madde | Sonuç |
|---|---|
| `MJPEGEncoder` → `LibavMjpegEncoder`; `JpegEncoder(q=75)` YUV420 1080p30 CPU ve kare kaybı | Doğrulandı (11.7; 12.8: ~6 puan CPU + iowait, kare kaybı 0) |
| QtGL'in YUV420 ana akışı göstermesi | Doğrulandı (11.8) |
| Lores `BGR888` desteği ve kanal sırası | Doğrulandı (11.5; bellekte RGB, skor 0.906 vs 0.872) |
| Kodlayıcı zaman damgası göreli µs, `firsttimestamp` mutlak; `outputframe` imzası | Doğrulandı (11.7) |
| `WAYLAND_DISPLAY` → `QT_QPA_PLATFORM=wayland` | Doğrulanamadı: `qtwayland5` kurulu değil, Qt abort ediyordu → `xcb` (XWayland) kullanılıyor (`c7b4116`). Soket adı `wayland-0`. HDMI'siz: labwc sanal çıkışla çalışıyor (12.9) |
| `set_overlay`'in ölçeklemesi ve maliyeti | Doğrulandı (11.8; 4–5.5 ms/kare) |
| `output_size` 2304x1296 tam görüş açısı, lores aynı alan | Doğrulandı (11.6) |
| Kamera ve Hailo meşgul istisnaları | Doğrulandı (11.9; 12.9 kod 4) |
| `buffer_count` ve `queue` etkisi | Ölçüldü (12.8): kayıp yok; `queue=False` −7 ms |
| Trixie/labwc'de `raspi-config nonint do_boot_behaviour B4` | Denenmedi: Pi zaten masaüstü + otomatik oturumdaydı (açık nokta) |

## Sorunlar ve açık noktalar (Grup 12)

- **Düzeltilenler:**
  - Tespit döngüsü takılmaları (`e564290`).
  - Log komutu (`5eeb589`).
- **Düzeltilmeyenler:**
  - 30 s'lik `DURUM` satırı ve kayıt durdurma `fsync`'i ana döngüde: 30 s'de bir ~1–4 kare.
  - `queue=False` önerisi (m10).
  - `raspi-config` B4.
  - `videolari_al.sh`'ın `insan-tespiti` kontrolü (PR #9).
- **Donanım ve ağ (repo sorumlusunun kararı):**
  - Kök FS ve kayıtlar USB 2.0 flash bellekte: yavaş ve iowait yüksek.
  - WiFi 2.4 GHz'de ~150 KB/s: kayıt aktarımı için yetersiz.
- **Masadaki kamera ters takılı:** Elle testlerde `--ayarla kamera.dondur_180=true` kullanıldı; servis YAML varsayılanıyla (`false`) ters görüntüyle çalışıyor. Drone'daki montaja göre `config/tespit/pi.yaml` ayarlanmalı.
