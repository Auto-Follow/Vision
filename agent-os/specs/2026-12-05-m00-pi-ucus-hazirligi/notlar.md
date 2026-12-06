# m00 — Pi uçuş hazırlığı

Yol haritası dışı iş (`m00`, kullanıcı onayıyla 2026-12-05). Branch `ozellik/m00-pi-ucus-hazirligi`.
Amaç: Raspberry Pi 5'i uçuşa hazırlamak için yapılan kurulum ve script'leri repoya almak, sonraki geliştirmeleri
buradan sürdürmek. Bu klasör Agent OS `shape-spec`/`write-spec` sürecinden geçmedi; kararlar ve durum burada tutulur.

Not: Madde 26 (uçuşta veri toplama) ile örtüşür, ama kullanıcı kararıyla şimdilik o madde kapsamında ilerlenmiyor.
Uçuş bilgisi (irtifa, attitude) kaydı, kaydın algılama FPS'ine etkisi ve kişi izni gibi madde 26 gereksinimleri
burada **yapılmadı**.

## Pi durumu (2026-12-05)

| | |
|---|---|
| Donanım | Raspberry Pi 5 (8 GB) + Camera Module 3 standart (imx708); Hailo AI Kit takılı değil |
| Depolama | 32 GB SanDisk USB flaş (OS + kayıtlar), `/dev/sda2` |
| OS | Raspberry Pi OS Trixie (Debian 13), imaj "Raspberry Pi reference 2026-12-05"; çekirdek 6.18.65+rpt-rpi-2712; açılış hedefi `graphical.target` |
| Python | 3.13.5 |
| Paketler (apt) | rpicam-apps 1.15.0-1 · libcamera0.8 0.8.0+rpt20261104-1 · python3-picamera2 0.3.39-1 · ffmpeg 8:7.1.5-0+deb13u1+rpt2 · python3-numpy 1:2.2.4+ds-1 |
| Erişim | Hostname `dronepi` (`dronepi.local`), kullanıcı `yusuf`, anahtarla SSH, şifresiz sudo (`/etc/sudoers.d/010_yusuf-nopasswd`) |
| Vision reposu | Pi'ye henüz klonlanmadı |

## Repoya alınanlar

Kaynak: repo dışındaki `~/Desktop/ucus_hazirlik/` klasörü. Pi'de kurulu dosyalarla (`~/ucus/`, `~/ucus_kurulum/`,
`/etc/systemd/system/`, `/etc/sysctl.d/`) md5 ile karşılaştırıldı; hepsi birebir aynıydı.

Yer: `pi/kamera-kayit/` (`src/` dışında; CI ve Python paketi etkilenmez). Ayrıntı: `pi/kamera-kayit/README.md`.

Kopyalanırken yapılan değişiklikler:
- `videolari_al.sh`: varsayılan hedef, script'in yanındaki `videolar/` yerine repo dışındaki
  `~/auto-follow-kayitlar/videolar` oldu (script repoda olduğu için videolar repo klasörüne inmesin). `--hedef <klasör>`
  seçeneği ve `KAYIT_HEDEF` ortam değişkeni eklendi.
- `kur.sh`: `mkv_yap.sh`'yi de `~/ucus/`'a kuruyor (Pi'de bu dosya elle kopyalanmıştı).
- `.gitignore`: `*.mjpeg`, `*.mkv`, `videolar/` eklendi.

Diğer dosyalar (`kamera_kayit.sh`, `kamera-kayit.service`, `99-kamera-kayit.conf`, `mkv_yap.sh`, `KOMUTLAR.txt`)
Pi'dekiyle aynı. Repoya alınmayanlar: `videolar/` (videolar, kural 9), `BILGILENDIRME.txt` (içeriği README'ye taşındı),
Pi'deki `~/sudo_ac.sh` (aynı komut `KOMUTLAR.txt`'de açık yazılı).

## Kontroller

- `shellcheck` 0.9.0: yalnızca bilinçli bırakılan uyarılar var. SC2010/SC2012 (`ls | grep`, `ls | wc`; oturum ve parça
  adlarını script kendisi üretiyor) ve SC2054 (`--info=progress2,stats1` içindeki virgül rsync'in kendi söz dizimi).
- `ruff format`, `ruff check`, `pytest -q`: değişmeyen Python kodu için çalıştırıldı (bkz. commit).
- Test kaydı `oturum_0001` (5 dk): 9396 kare (`pts.txt`), BILGILENDIRME.txt'ye göre %99.6; en yüksek 61 °C, `throttled=0x0`.

## Bulgular

- `rpicam-vid` 1920x1080 isteğinde sensörün 2304x1296 (tam alan, 2x2 binning) modunu seçip ölçekliyor: görüş açısı m10
  Pi profilindeki nominal 2304x1296 ile aynı; 1920x1080'de fx/fy, cx/cy 1920/2304 oranında küçülür (madde 9 için not).
- Pi'de saat pili yok. 2026-12-05 açılışında saat yaklaşık 2 saat 15 dk geriden başladı, ağa bağlanınca düzeldi
  (`oturum_0002` adı 14:46, kaydın bitişi 17:02 ama yalnızca ~4 parça). Uçuşta ağ yoksa dosya tarihleri güvenilmez;
  script oturum sırasını numarayla tutuyor.
- `kamera-kayit` servisi `enabled`; Pi her açılışta kayda başlar ve kamerayı meşgul eder. Geliştirme sırasında
  `sudo systemctl stop kamera-kayit` ile durdurulmalı (2026-12-05'te durduruldu, `enabled` bırakıldı).

## Açık konular

- **Sürüm sabitliği (kural 4):** rpicam-apps, libcamera, ffmpeg (Pi) ve Pi OS imajı henüz `Autopilot/tez/env/VERSIONS.md`,
  `docs/02-ortak-yazilim-surumleri.md` ve `agent-os/product/tech-stack.md`'de yok. Yukarıdaki sürümler oraya
  eklenmeli (ayrı repolarda ayrı PR; repo sorumlusunun kararı).
- `kur.sh`, servis ve `videolari_al.sh` kullanıcı adı `yusuf` ve `/home/yusuf` yollarını sabit yazıyor.
- Uçuştan önce: masaüstünü açılışta kapatmak, soğutucu yoksa 15-20 dk sıcaklık testi.
