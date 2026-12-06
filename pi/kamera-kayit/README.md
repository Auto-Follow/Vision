# Pi kamera kaydı (uçuş öncesi hazırlık)

Raspberry Pi 5 + Camera Module 3 (standart açı) ile uçuşta görüntü kaydı. Pi açılınca kayıt kendiliğinden başlar.
Bu klasördeki dosyalar `src/` Python paketinden bağımsızdır; CI'da çalışmaz.

| Dosya | Nerede çalışır | Ne yapar |
|---|---|---|
| `kur.sh` | Pi (`sudo`) | Script'leri `~/ucus/`'a, servisi ve `sysctl` ayarını sisteme kurar, servisi açılışta etkinleştirir |
| `kamera_kayit.sh` | Pi (servis) | `rpicam-vid` ile MJPEG kayıt; oturum klasörü, parçalı kayıt, disk ve sıcaklık izleme |
| `kamera-kayit.service` | Pi | systemd servisi; hata olursa 3 sn sonra yeniden başlatır |
| `99-kamera-kayit.conf` | Pi | Flaşa yazma tamponu ayarı (güç kesilince az kayıp, anlık yavaşlamada kare kaçırmama) |
| `mkv_yap.sh` | Pi veya laptop | Oturumun `parca_*.mjpeg` dosyalarını yeniden kodlamadan tek `.mkv`'de birleştirir |
| `videolari_al.sh` | Laptop | Kayıtları WiFi ile (rsync) repo dışındaki `~/auto-follow-kayitlar/videolar`'a çeker |
| `KOMUTLAR.txt` | — | Pi'de sık kullanılan komutlar |

## Kurulum (Pi'de)

```bash
git clone <Vision repo> ~/Vision
sudo ~/Vision/pi/kamera-kayit/kur.sh
sudo systemctl start kamera-kayit
```

`kur.sh` kullanıcıyı `yusuf` ve yolları `/home/yusuf/...` olarak sabit yazar; başka bir kullanıcı adıyla kurulan Pi'de
`kur.sh`, `kamera-kayit.service` ve `videolari_al.sh` içindeki kullanıcı/yol değerleri değiştirilmelidir.

Ön koşul: Raspberry Pi OS Trixie'nin `rpicam-apps` paketi (`rpicam-vid`), `ffmpeg` (yalnızca `mkv_yap.sh` için).

## Kayıt ayarları

- 1920x1080, 30 FPS, MJPEG kalite 75.
- Tam görüş açısı: `rpicam-vid` 1920x1080 için sensörün 2304x1296 (2x2 binning, tam alan) modunu seçip ölçekler; kırpma yok.
- Odak sonsuza sabit (`--autofocus-mode manual --lens-position 0`): uçuşta otomatik odak devreye girmez.
- ~60 sn'lik parçalar (`parca_NNNN.mjpeg`); ani güç kesilmesinde en fazla son birkaç saniye kaybolur.
- Her açılış yeni bir `oturum_NNNN_<tarih>` klasörü açar. Pi'de saat pili yok; ağ yokken saat yanlış olabilir, bu yüzden
  sıra numarası esastır. Kare zaman damgaları `pts.txt`'ye (`timecode format v2`, ms) yazılır.
- Boş alan 500 MB'a inince kayıt düzgünce durur. Her 30 sn'de `kayit.log`'a parça sayısı, boyut, boş alan, sıcaklık ve
  `throttled` durumu yazılır.

## Boyut ve kapasite

- Dakikada ~172 MB; 60 dk ≈ 10 GB (detaylı dış mekân zemininde 13-15 GB olabilir).
- 32 GB USB flaşta ~20 GB boş alan ≈ 2 saat kayıt.

## Test sonuçları (iç mekân, 2026-12-05)

- 5 dakikalık testte karelerin tamamı kaydedildi (açılış anında kısa takılmalar, %99.6).
- Flaşın yazma kapasitesinin yaklaşık üçte biri kullanıldı.
- Sıcaklık en fazla 61 °C; düşük voltaj veya yavaşlatma (`throttled`) uyarısı yok.

## Kayıtları alma

- WiFi ile `videolari_al.sh` (yavaş, ~0.5-1 MB/s). Kayıt sürüyorsa durdurmayı veya devam eden oturumu atlamayı sorar.
- En hızlısı: Pi'yi `sudo poweroff` ile kapatıp flaşı bilgisayara takmak (1 GB ~30 sn).
- Videolar hiçbir repoya girmez (kural 9); `.gitignore` `*.mjpeg`, `*.mkv`, `*.mp4` ve `videolar/`'ı dışarıda tutar.

## Uçuştan önce yapılacaklar

1. Masaüstünü açılışta kapatmak (açılıştaki kısa takılmaları azaltmak için).
2. Pi'de fan/soğutucu yoksa 15-20 dakikalık sıcaklık testi yapmak.
3. Pi'yi mümkünse `sudo poweroff` ile kapatmak.
