# Vision

Auto-Follow tezi: **Raspberry Pi 5** üzerinde çalışan görüntü işleme ve Pixhawk 6C ile iletişim yazılımı.

PX4 tarafı ayrı repodadır: [`Auto-Follow/Autopilot`](https://github.com/Auto-Follow/Autopilot) (PX4 v1.17.0, kilitli).

> **Durum:** İskelet. Görüntü işleme yöntemi ve Pi ↔ Pixhawk arayüzü (ICD) **henüz kesinleşmedi**. Özellikler Agent OS spec'leriyle eklenecek.

## Hedef ortamlar
| Ortam | Python | Not |
|---|---|---|
| Laptop (Ubuntu 24.04) | 3.12 | Geliştirme + Gazebo Harmonic simülasyonu |
| Raspberry Pi 5 | 3.13 | Raspberry Pi OS (64-bit) masaüstlü, Debian 13 Trixie — imaj `2026-12-05-raspios-trixie-arm64.img.xz` + Hailo-8 |

Kod **Python 3.12 ve 3.13**'te çalışacak şekilde yazılır (3.13'e özgü söz dizimi kullanılmaz); CI iki sürümü de test eder.

## Kurulum
### Laptop
Klasör yapısı herkeste aynıdır: `~/Desktop/Projects/Auto-Follow/{Autopilot,Vision}`. Üç repo birlikte, çatı repodan kurulur ([`Auto-Follow/Auto-Follow`](https://github.com/Auto-Follow/Auto-Follow); Autopilot kurulumu: [`TEZ_README.md`](https://github.com/Auto-Follow/Autopilot/blob/main/TEZ_README.md)).
```bash
mkdir -p ~/Desktop/Projects && cd ~/Desktop/Projects
git clone https://github.com/Auto-Follow/Auto-Follow.git
cd Auto-Follow && ./kurulum.sh && cd Vision      # Autopilot + Vision + Agent OS
python3 -m venv --system-site-packages .venv      # Gazebo Python bağları (apt) görünsün diye
.venv/bin/pip install -r requirements/laptop.txt
.venv/bin/pip install -e . --no-deps
.venv/bin/pytest -q
```
Gazebo kamera erişimi için (bir kere): `sudo apt install python3-gz-transport13 python3-gz-msgs10`

### Raspberry Pi 5
İşletim sistemi: **Raspberry Pi OS (64-bit), masaüstlü** — `2026-12-05-raspios-trixie-arm64.img.xz`
(sha256 `0b5d3ac0d6119826ea196635b6a79a155ebe54fed1196519cc03093e67bd2f5a`; indirme:
`https://downloads.raspberrypi.com/raspios_arm64/images/raspios_arm64-2026-12-05/`). Raspberry Pi Imager'da listeden
değil **"Use custom"** ile bu dosya yazılır. Python 3.13.5, çekirdek 6.18.65 imajla gelir.

Hailo-8 yazılımı (Raspberry Pi apt deposundan; sürümler `requirements/pi.txt` içinde yazılı) ve sürüm dondurma:
```bash
sudo apt update && sudo apt install -y hailo-all    # hailo-all 5.1.1 / HailoRT 4.23.0
sudo apt-mark hold linux-image-rpi-2712 linux-image-rpi-v8 linux-image-6.18.65+rpt-rpi-2712 \
  linux-image-6.18.65+rpt-rpi-v8 linux-headers-rpi-2712 linux-headers-rpi-v8 \
  linux-headers-6.18.65+rpt-rpi-2712 linux-headers-6.18.65+rpt-rpi-v8 linux-headers-6.18.65+rpt-common-rpi \
  linux-kbuild-6.18.65+rpt raspi-firmware hailo-all hailort hailort-pcie-driver python3-hailort \
  hailo-tappas-core python3-hailo-tappas rpicam-apps-hailo-postprocess hailo-models
sudo reboot
hailortcli fw-control identify                      # Board Name: Hailo-8, Firmware Version: 4.23.0
```
Hailo sürücüsü DKMS'siz yalnızca kurulu çekirdeğe kopyalanır: çekirdek güncellenirse Hailo çalışmaz, bu yüzden
dondurulur. `sudo apt full-upgrade` yapma.

Vision kodu:
```bash
sudo apt install -y python3-picamera2 git     # imajda zaten var; Pi kamera kütüphanesi apt'den (pip ile değil)
mkdir -p ~/Desktop/Projects/Auto-Follow && cd ~/Desktop/Projects/Auto-Follow   # laptopla aynı yol
git clone https://github.com/Auto-Follow/Vision.git && cd Vision
python3 -m venv --system-site-packages .venv   # picamera2 ve hailo_platform (apt) görünsün diye
.venv/bin/pip install -r requirements/pi.txt
.venv/bin/pip install -e . --no-deps
```
Klon, venv ve pip adımlarını (apt hariç) deploy aracı da yapar; ilk kurulumda apt adımı yeterlidir.
Hailo AI Kit yazılımı (HailoRT, `hailo_platform`) apt ile kurulu olmalıdır (yol haritası m02); deploy aracı
`picamera2` ve `hailo_platform` import edilemezse durur.

#### Deploy (laptoptan)
Laptoptaki bir commit'i Pi'ye kurar ve Pi'de testleri çalıştırır. Laptopta `ssh dronepi.local` şifre sormadan
çalışmalıdır (`BatchMode`; gerekirse `ssh-copy-id dronepi.local`).
```bash
python3 pi/deploy/deploy.py                          # laptoptaki HEAD
python3 pi/deploy/deploy.py ozellik/m00-pi-deploy    # branch, commit ya da tez-* tag
python3 pi/deploy/deploy.py tez-ucus-1 --host dronepi.local
```
- Laptop çalışma ağacı temiz olmalı ve commit origin'de olmalıdır (önce push).
- Pi'de: `~/Desktop/Projects/Auto-Follow/Vision` klonlanır ya da güncellenir, `git checkout --detach <SHA>`,
  `requirements/` değiştiyse `pip install -r requirements/pi-test.txt`, `pip install -e . --no-deps`,
  import kontrolü ve `.venv/bin/python -m pytest -q` (Hailo duman testi dahil; HEF yoksa FAIL).
- Pi'ye ulaşılan her deneme `~/auto-follow-kayitlar/deploy.log`'a bir satır yazar.
- Araç servisi başlatmaz ve durdurmaz. **Deploy'dan sonra servis eski kodla çalışmayı sürdürür**; yeni kod için
  Pi'de elle yeniden başlatın: `systemctl --user restart insan-tespiti`. Servis çalışıyorsa araç bunu hatırlatır.
- Pi'deki klonda dosya değiştirmeyin: çalışma ağacı kirliyse deploy durur (14).

Çıkış kodları (Pi tarafı 0 ve 10–20, laptop tarafı 30–36 ve 130):

| Kod | Anlamı | Ne yapılır |
|---|---|---|
| 0 | tamam: kuruldu ve testler geçti | Servis çalışıyorsa yeniden başlatın |
| 10 | Pi: pytest başarısız (Pi yeni commit'te kaldı) | Pi çıktısındaki testlere bakın; duman testi HEF yoksa da FAIL verir (aşağıda HEF) |
| 11 | Pi: argüman hatası | Pi çıktısındaki mesaja bakın |
| 12 | Pi: klon klasörü var ama depo kökü değil | Pi'de `~/Desktop/Projects/Auto-Follow/Vision` klasörünü kontrol edin |
| 13 | Pi: klonun origin'i farklı | Pi'de `git remote -v`; gerekirse `--klon-adresi` |
| 14 | Pi: çalışma ağacı kirli | Pi'de `git status`; elle yapılan değişiklikleri kaldırın |
| 15 | Pi: commit fetch sonrasında bulunamadı | Commit origin'de artık yok (ör. silinmiş branch); başka bir ref seçin |
| 16 | Pi: git komutu başarısız | Pi'nin ağ/GitHub erişimini kontrol edin |
| 17 | Pi: venv oluşturulamadı | Pi'de `python3 -m venv --system-site-packages .venv` hatasına bakın |
| 18 | Pi: pip başarısız | Pi'nin internet erişimini ve pip çıktısını kontrol edin |
| 19 | Pi: import kontrolü başarısız | numpy/OpenCV sürümü ya da apt paketleri (`python3-picamera2`, Hailo) |
| 20 | Pi: beklenmeyen hata | Pi çıktısındaki hata kaydına bakın |
| 30 | laptop: argüman hatası | `python3 pi/deploy/deploy.py --help` |
| 31 | laptop: git komutu başarısız | Laptopta `git fetch origin --tags` çalışıyor mu |
| 32 | laptop: çalışma ağacı kirli | Commit'leyin ya da değişiklikleri kaldırın (izlenmeyen dosyalar dahil) |
| 33 | laptop: ref commit'e çözülemedi | Ref adını kontrol edin |
| 34 | laptop: commit origin'de yok | Branch'i ya da tag'i origin'e push edin |
| 35 | SSH bağlantı hatası (Pi'ye ulaşılamadı ya da bağlantı koptu) | Pi açık ve aynı ağda mı; `ssh dronepi.local` şifresiz çalışıyor mu |
| 36 | laptop: beklenmeyen hata | Laptop çıktısındaki hata kaydına bakın |
| 130 | kullanıcı durdurdu (Ctrl-C) | — |
| diğer | Pi'de `python3` ya da kabuk hatası (ör. 127), olduğu gibi geçer | Pi çıktısına bakın |

#### Model dosyası (HEF)
Varsayılan model Hailo Model Zoo v2.18.0 Hailo-8 `yolov8s.hef`, alternatif `yolov8n.hef` (`--model yolov8n`).
**Bu seçim geçici/denemedir, madde 7 kararı değildir.** HEF repoya girmez; Pi'de bir kez elle indirilir
(deploy aracı model indirmez). Yol ve sha256 değerleri `config/tespit/pi.yaml`'dedir.
```bash
d=~/auto-follow-modeller/hailo-model-zoo-v2.18.0/hailo8 && mkdir -p $d
for m in yolov8s yolov8n; do
  wget -O $d/$m.hef https://hailo-model-zoo.s3.eu-west-2.amazonaws.com/ModelZoo/Compiled/v2.18.0/hailo8/$m.hef
done
sha256sum $d/*.hef
# yolov8s: 69540ff855740371d229f4caca1ab908635a72fec55fdc1541e73f2fc17ec43b
# yolov8n: eebaf6e491f8c182c095d2a2fd38d8fc6efbc55d595be1bbec75338f55751917
```
Program başlangıçta sha256'yı kontrol eder; tutmazsa 3 koduyla durur ve indirme komutlarını yazar.

#### İnsan tespiti programı
Camera Module 3 + Hailo-8 ile insan tespiti, seçilen kişinin gövde (FRD) görüş doğrultusu, HDMI ekranda kutulu
önizleme, tespit kaydı ve ham kayıt.
Elle çalıştırma (önce servis durdurulur; kamerayı aynı anda tek süreç açabilir):
```bash
systemctl --user stop insan-tespiti
cd ~/Desktop/Projects/Auto-Follow/Vision
.venv/bin/python -m vision.insan_tespiti --ayar config/tespit/pi.yaml   # Ctrl-C ile durur
#   --model yolov8n  --esik 0.5  --ekran otomatik|acik|kapali  --kayitsiz  --ayarla bolum.anahtar=deger
```
- Tespit kaydı (JSON Lines): `~/auto-follow-kayitlar/tespit/<oturum_adı>.jsonl`. Biçim denemedir, ICD değildir
  (madde 5); alanlar ve piksel kuralı ortak spec'ler yazılınca değişebilir. `bicim_surumu` 2'dir (m10):
  - Başlıkta `donusum` bloğu (çözülmüş profil yolu ve sha256'sı, ölçek, ölçeklenmiş iç parametreler, montaj,
    eğim, seçim kuralı) ve `kamera.scaler_crop_maximum` vardır.
  - Her `kare` satırında `secilen` (`{sira, govde: [x, y, z], aci_der: {azimut, yukselis}}`), `tespit_frd_ms`
    (letterbox başından gövde doğrultusu hazır olana kadar) ve `sensorden_frd_ms` (sensör zaman damgasından
    doğrultu hazır olana kadar) vardır; `sureler_ms`'te `donusum` aşaması da yazılır.
  - Kişi yoksa ya da dönüşüm sonuç vermezse bu üç alan `null`'dır. İki durum `insanlar`'ın boş olup
    olmadığından ayırt edilir.
  - `secilen` ICD'deki hedef vektörü değildir. **Seçim kuralı geçicidir** (en yüksek conf, madde 11'de
    tartışılacak).
  - Gövde frame'i (PX4 FRD), optik frame ve piksel kuralı **varsayımdır** (ortak spec madde 3 henüz yazılmadı);
    açılar gövdeye göredir, yere göre değil. `sensorden_frd_ms` sensör zaman damgasının monotonik saatle aynı
    olduğu varsayımına dayanır: negatif çıkarsa olduğu gibi yazılır ve bir kez uyarı loglanır.
- Saniyelik özet satırı (`özet: fps=... kare=... kisi=... frd=N donusum_hata=M | medyan/p95 ms: ...`): `frd`
  gövde doğrultusu üretilen kare sayısı, `donusum_hata` dönüşümün sonuç vermediği kare sayısıdır. `tespit_frd`
  ve `sensorden_frd` medyan/p95'i yalnızca doğrultu üretilen karelerden hesaplanır.
- Ham kayıt: `~/kayitlar/oturum_NNNN_<tarih>/` (`parca_NNNN.mjpeg`, `pts.txt`, `kayit.log`), `kamera-kayit` ile
  aynı biçim. Boş alan 500 MB'ın altına inince kayıt durur, tespit sürer.

Gövde doğrultusu (m10): her karede en yüksek conf'lu kişinin kutu merkezi, kamera profiliyle gövde FRD birim
görüş doğrultusuna ve azimut/yükseliş açılarına [derece] çevrilir (azimut sağa, yükseliş yukarı pozitif).
Önizlemede seçilen kişi sarı kutu, merkez artısı ve `az +12.3 yk -20.1` satırıyla çizilir. Ayarlar
`config/tespit/pi.yaml`'daki `donusum` bölümündedir:

| Anahtar | Değer | Anlamı |
|---|---|---|
| `kamera_profili` | `../kamera/pi.yaml` | Kamera profili (iç parametreler + montaj). Pi profili yer tutucudur (kalibre edilmedi, madde 9; montaj ölçülmedi): açılışta uyarı yazar, reddedilmez |
| `kamera_egimi_der` | `35` | Montaj eğimi [derece], aşağı pozitif, [0, 90]; profildeki `montaj.pitch`'i geçersiz kılar |

- **Montaj kademeleri 30/35/40/45°.** Uçuştan önce takılan kademe ayar dosyasına yazılır ya da komut satırından
  verilir: `--ayarla donusum.kamera_egimi_der=40`.
- **Yol kuralı:** göreli `kamera_profili`, ayar dosyasının (`--ayar`) bulunduğu klasöre göre çözülür; `--ayarla`
  ile verildiğinde de böyledir, çalışma klasörüne göre değil. `~` genişletilir, mutlak yol olduğu gibi kullanılır.
  Kural yalnızca bu alan içindir: HEF, JSONL ve kayıt kökü yolları göreli verilirse çalışma klasörüne göredir.
  ```bash
  --ayarla donusum.kamera_profili=../kamera/sitl.yaml      # doğru: config/tespit/ → config/kamera/sitl.yaml
  --ayarla donusum.kamera_profili=/tam/yol/profil.yaml     # doğru: mutlak yol
  --ayarla donusum.kamera_profili=config/kamera/sitl.yaml  # YANLIŞ: config/tespit/config/kamera/sitl.yaml olur, kod 2
  ```
  Çözülmüş yol açılış logunda, JSONL başlığında ve `kayit.log`'un `BASLA` satırında yazar.
- **Kamera yönü:** kod kameranın düz takılı olduğunu (roll 0) varsayar. Kamera ters takılıysa
  `kamera.dondur_180: true` yapılmalıdır; yapılmazsa y ve z işaretleri ters çıkar ve yazılım bunu tespit edemez.
  Masa testi (kamera masada ters duruyor):
  ```bash
  .venv/bin/python -m vision.insan_tespiti --ayar config/tespit/pi.yaml --ayarla kamera.dondur_180=true
  #   ham kayıt gerekmiyorsa sonuna --kayitsiz
  ```
- Açılışta profil (yol ve sha256), ana akışa ölçek, ölçeklenmiş iç parametreler ve montaj INFO olarak loglanır.
  Ana akışın sensörün tam görüş alanını gösterdiği `ScalerCrop` = `ScalerCropMaximum` ile denetlenir; değerlerden
  biri okunamazsa uyarı yazılır ve program sürer.

Çıkış kodları (`vision.insan_tespiti.CikisKodu`; servis 2–5'te yeniden başlatılmaz):

| Kod | Ad | Anlamı | Ne yapılır |
|---|---|---|---|
| 0 | `NORMAL` | SIGINT/SIGTERM ile durma (`systemctl --user stop`, Ctrl-C) | — |
| 1 | `CALISMA_HATASI` | Beklenmeyen hata; döngüde NMS çıktı biçimi hatası; kamera meşgul olmayan bir nedenle açılamadı; `ekran: acik` ama Wayland soketi yok | Servis 3 s sonra yeniden başlatır; `journalctl --user-unit insan-tespiti` |
| 2 | `AYAR` | Ayar dosyası, `--ayarla` ya da argüman hatası; montaj eğimi (`donusum.kamera_egimi_der`) sayı değil ya da [0, 90] dışında; kamera profili (`donusum.kamera_profili`) yok, okunamıyor ya da geçersiz; profil ile kameranın ana akışı arasında en-boy oranı uyumsuz; `ScalerCrop` ≠ `ScalerCropMaximum` (ana akış tam görüş alanı değil) | Mesajdaki alanı düzeltin; mesaj ne yapılacağını söyler. Profil hatasında mesajdaki çözülmüş yola ve yol kuralına bakın |
| 3 | `HEF` | HEF yok, sha256 tutmuyor, yüklenemiyor ya da yapısı uyumsuz | HEF'i indirin ve doğrulayın (yukarıda) |
| 4 | `KAMERA_MESGUL` | Kamera başka bir süreçte açık | `sudo systemctl stop kamera-kayit`, `systemctl --user stop insan-tespiti`, `pgrep -af 'rpicam\|python'` |
| 5 | `HAILO` | Hailo-8 cihazı yok ya da meşgul, ağ etkinleştirilemedi, `hailo_platform` yok | Cihazı tutan süreci durdurun; `ls /dev/hailo0`, `hailortcli scan` |

2–5'ten sonra sorun giderilince servis elle başlatılır: `systemctl --user restart insan-tespiti`.

#### Açılışta otomatik başlama (servis)
Program systemd **kullanıcı** servisi olarak çalışır (`pi/insan-tespiti/insan-tespiti.service`). Kurulum Pi'de,
kullanıcı olarak yapılır (sudo'suz başlatılır; gereken adımlarda kendisi `sudo` kullanır) ve tekrar çalıştırılabilir:
```bash
bash ~/Desktop/Projects/Auto-Follow/Vision/pi/insan-tespiti/kur.sh
```
`kur.sh` sırasıyla: açılışı masaüstü + otomatik oturum yapar (değilse `raspi-config nonint do_boot_behaviour B4`),
eski `kamera-kayit` servisini devre dışı bırakıp durdurur (dosyaları silinmez), `loginctl enable-linger` yapar,
unit'i `~/.config/systemd/user/`'a kopyalayıp etkinleştirir. Servisi başlatmaz.

```bash
systemctl --user start insan-tespiti       # başlat (stop / restart / status)
journalctl --user-unit insan-tespiti -f    # log ve saniyelik özet (FPS, kişi, frd=, donusum_hata=, gecikmeler)
systemctl --user disable insan-tespiti     # açılışta başlamasın
```
- Log için `journalctl --user -u ...` değil `--user-unit` kullanılır: Raspberry Pi OS'ta journal kalıcı değildir
  (`/var/log/journal` yok), kullanıcı journal dosyası oluşmaz ve `--user` "No journal files were found" der.
- **Ekranlı açılış kararı, PR #9 README'sindeki "uçuştan önce masaüstünü açılışta kapat" önerisinin yerine geçer.**
  Masaüstü kapatılırsa program penceresiz çalışır (Wayland soketini 30 s bekler, bulamazsa penceresiz devam eder);
  tespit ve kayıt sürer.
- Qt penceresi açılırken program çöküyorsa geçici çözüm penceresiz çalışmaktır. Pi'deki klon değiştirilmez
  (deploy kirli ağaçta durur); servisin argümanı `systemctl --user edit insan-tespiti` ile değiştirilir:
  ```ini
  [Service]
  ExecStart=
  ExecStart=%h/Desktop/Projects/Auto-Follow/Vision/.venv/bin/python -m vision.insan_tespiti --ayar config/tespit/pi.yaml --ekran kapali
  ```
  Geri almak için: `systemctl --user revert insan-tespiti`.

#### Eski `kamera-kayit` servisine geri dönüş
İki servis kamerayı aynı anda açamaz; biri kapatılmadan diğeri açılmaz.
```bash
systemctl --user disable --now insan-tespiti       # yeni servis: durdur, açılışta başlamasın
sudo systemctl enable --now kamera-kayit           # eski servis: açılışta başlasın ve şimdi başlasın
# Yeniden yeni servise geçmek:
sudo systemctl disable --now kamera-kayit && systemctl --user enable --now insan-tespiti
```

## Bağımlılıklar (sabit sürümler)
| Dosya | Nerede |
|---|---|
| `requirements/common.txt` | Her yerde: NumPy 2.4.6, pymavlink, pyserial, PyYAML |
| `requirements/laptop.txt` | Laptop: + OpenCV (GUI), pytest, ruff, MAVProxy |
| `requirements/pi.txt` | Pi: + OpenCV (headless) |
| `requirements/pi-test.txt` | Pi'de deploy aracının kurduğu: `pi.txt` + pytest (Pi'de testler için) |
| `requirements/ci.txt` | GitHub Actions |

Yeni paket: sabit sürümle eklenir; hem **Python 3.12/x86_64** (laptop) hem **Python 3.13/aarch64** (Pi) için hazır paketi olmalı.

## Kurallar
- `main`'e doğrudan push yok: branch → PR → en az 1 onay → squash merge.
- CI (ruff + pytest, Python 3.12 ve 3.13) yeşil olmadan birleştirilmez.
- Commit öncesi: `.venv/bin/ruff format . && .venv/bin/ruff check . && .venv/bin/pytest -q`
- Video, log, veri seti, model ağırlığı repoya girmez.

## Agent OS v2.1.1
Kurulu: `agent-os/` (standartlar, bu repoya ait spec'ler) + `.claude/` — profil `auto-follow-repo`.
Komutlar Claude Code'da `/agent-os:` önekiyle görünür: `/agent-os:shape-spec`, `/agent-os:write-spec`, `/agent-os:create-tasks`, `/agent-os:implement-tasks`, `/agent-os:orchestrate-tasks`.

**Ürün planı, ortak spec'ler (Pi ↔ Pixhawk arayüzü vb.) ve Agent OS profilleri çatı repodadır:** [`Auto-Follow/Auto-Follow`](https://github.com/Auto-Follow/Auto-Follow), bu klasörün bir üstü (`../`).
Bu repodaki komutlar ürün planını `../agent-os/product/`'tan okur; `/agent-os:plan-product` burada çalışmaz.
`../agent-os/product/roadmap.md`'yi sadece repo sorumlusu günceller.

Standart değiştirmek / yeniden derlemek: çatı repodaki `README.md`.
