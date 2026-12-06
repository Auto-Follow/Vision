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

## Bağımlılıklar (sabit sürümler)
| Dosya | Nerede |
|---|---|
| `requirements/common.txt` | Her yerde: NumPy 2.4.6, pymavlink, pyserial, PyYAML |
| `requirements/laptop.txt` | Laptop: + OpenCV (GUI), pytest, ruff, MAVProxy |
| `requirements/pi.txt` | Pi: + OpenCV (headless) |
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
