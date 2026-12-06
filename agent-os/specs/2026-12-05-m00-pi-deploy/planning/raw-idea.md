# Ham Fikir: Vision kodunun Raspberry Pi 5'e deploy edilmesi

Yol haritası maddesi: m00 (plana uymayan iş, kullanıcı onayıyla)
Tarih: 2026-12-05
Branch: `ozellik/m00-pi-deploy`

## Konu

Vision kodunun laptop'tan Raspberry Pi 5'e deploy edilmesi ve m10 (piksel -> body frame dönüşümü) kodunun Pi'de çalıştırılıp doğrulanması.

## Bağlam

- Pi: Raspberry Pi 5 8 GB, Raspberry Pi OS Trixie (imaj 2026-12-05), Python 3.13.5, hostname `dronepi.local`, kullanıcı `yusuf`, anahtarla SSH, şifresiz sudo. Camera Module 3 standart; Hailo takılı değil.
- Pi'de `kamera-kayit` systemd servisi açılışta MJPEG kaydı başlatıyor (ayrı branch `ozellik/m00-pi-ucus-hazirligi`, `pi/kamera-kayit/`).
- Vision reposu (GitHub Auto-Follow/Vision, public) Pi'ye henüz klonlanmadı. Kural: Pi'ye sadece Vision reposu klonlanır; `src/` `../` yoluna başvurmaz.
- `requirements/pi.txt`: common.txt + opencv-python-headless==5.0.0.93; venv `--system-site-packages` (picamera2 apt'den gelir). pi.txt'deki imaj tarihi (2026-09-15) Pi'dekiyle (2026-12-05) uyuşmuyor.
- m10 kodu (`src/vision/kamera_modeli.py`, `gorus_dogrultusu.py`, `config/kamera/`) branch `ozellik/m10-piksel-body-frame`'de; henüz main'e merge edilmedi, PR açılmadı.

## Öneriler (Claude'un önerisi; kullanıcı henüz onaylamadı, karar değil)

1. **Laptop'ta deploy script'i:** İstenen ref'i (branch / commit / `tez-*` tag) SSH üzerinden `git push` ile Pi'deki `~/Vision` klonuna gönderir ve Pi'de o commit'e geçer. Gerekçe: sahada internet olmadan çalışır, Pi'de çalışan commit izlenebilir, Pi'de GitHub kimlik bilgisi gerekmez. Commit origin'de yoksa veya çalışma ağacı kirliyse uyarıp durur.
2. **Pi ortamı:** Pi'de `.venv --system-site-packages` ve `pip install -r requirements/pi.txt`; requirements değişmediyse atlanır. İlk kurulum internet ister; çevrimdışı wheel taşıma sonraya bırakılır.
3. **Deploy sonrası doğrulama:** Deploy sonunda Pi'de `pytest -q`; commit, tarih ve test sonucu bir deploy log'una yazılır.
4. **m10 doğrulaması:** m10 branch'i bu yolla Pi'ye gönderilip testler Pi'de (Python 3.13 + aarch64 OpenCV wheel) çalıştırılır ve dönüşümün Pi'de çağrı başına süresi ölçülür. Canlı kameradan kare alıp vektör üretmek kapsam dışı önerildi (Pi profili yer tutucu; kayıt 1920x1080, profil 2304x1296).
5. **Script yeri:** `pi/deploy/` önerildi (isimleri işi yapan kişi belirler).

## Açık noktalar

- Yukarıdaki 1-5 numaralı öneriler kullanıcı tarafından henüz onaylanmadı; gereksinim aşamasında netleştirilecek.
- `requirements/pi.txt` içindeki imaj tarihinin (2026-09-15) Pi'dekiyle (2026-12-05) uyumlandırılması gerekebilir.

## Kapsam değişikliği 2026-12-05

Yukarıdaki ilk fikir ve öneriler tarihçe olarak bırakıldı. Kapsam kullanıcı kararıyla değişti.

Kullanıcının sözleri (birebir):

> "bu özellik şu an için sadece model tespiti yapan bir deploy kodu olarak dursun sonrasında m10 main'e merge edilince oradan devam edebiliriz"

> "burada kastım şuydu yolov8'in nano veya small modellerinin birinde .hef uzantılı yani hailonun çalıştırabileceği bir modeli internetten bul daha sonrasında (resmi reposunda vardır muhtemelen), Pi'de sadece insan tespiti yapan bir deploy kodu yazalım"

### Yeni kapsam

1. **Deploy aracı:** Laptoptan çalışır, SSH ile Pi'de komut çalıştırır; Pi kodu GitHub'dan (public, HTTPS) `git clone`/`git fetch` ile alır.
2. **İnsan tespiti programı:** Pi'de Camera Module 3'ten kare alır, Hailo-8 üzerinde YOLOv8 (`.hef`) ile çıkarım yapar ve **yalnızca insan** (COCO sınıf 0, `person`) tespitlerini verir.

### Kapsamdan çıkanlar

- m10 (piksel → body frame) dönüşümünün Pi'de doğrulanması ve süre ölçümü. m10 ayrı PR (#8) ile main'e merge edildikten sonra ayrı bir işte ele alınacak. Bu branch main'den açıldı ve m10'dan bağımsızdır.
- `requirements/pi.txt` / README imaj tarihi uyumu: m02 PR'larında yapıldı (Vision #10, Autopilot #17, çatı #12).

### Bağlam (doğrulanmış)

- Pi'de Hailo-8 çalışıyor: `hailo-all` 5.1.1, HailoRT 4.23.0, `hailo_platform` 4.23.0 (apt, sistem site-packages); çekirdek ve Hailo paketleri `apt-mark hold`. Ayrıntı: branch `ozellik/m02-hailo-kurulum`, `agent-os/specs/2026-12-05-m02-hailo-kurulum/kurulum-notlari.md`. Bu spec Hailo kurmaz.
- Resmi HEF'ler (Hailo Model Zoo v2.18.0, Hailo-8, HailoRT 4.23.0 için), Pi'de `~/auto-follow-modeller/hailo-model-zoo-v2.18.0/hailo8/` altında:
  - `yolov8n.hef`: sha256 `eebaf6e491f8c182c095d2a2fd38d8fc6efbc55d595be1bbec75338f55751917`, 5.1 MB, COCO mAP 37.0 / 36.4 (quantized), hailortcli 431 FPS, 3.35 ms.
  - `yolov8s.hef`: sha256 `69540ff855740371d229f4caca1ab908635a72fec55fdc1541e73f2fc17ec43b`, 11.3 MB, mAP 44.6 / 44.0, 491 FPS, 5.83 ms.
  - Giriş UINT8 NHWC 640x640x3; çıkış `yolov8_nms_postprocess` FLOAT32 "HAILO NMS BY CLASS" (80 sınıf, sınıf başına ≤100 kutu; kutu = y_min, x_min, y_max, x_max, skor, normalize).
  - Model dosyaları repoya girmez (kural 9).
- Pi'de kanıtlanan Python yolu: venv `--system-site-packages` + pip numpy 2.4.6 / OpenCV 5.0.0.93 + apt `hailo_platform` + `picamera2`; 640x640 RGB888 kare → `InferVStreams`, eşzamanlı çıkarım medyan 9.9 ms. pip uyarısı: hailort metadata `numpy<2` istiyor; numpy 2.4.6 ile çalıştı.
- `hailo_platform` ve `picamera2` CI'da (x86) yok; `src/` içinde koşulsuz import edilemez. Test edilebilir saf kısım (çıktı ayrıştırma, sınıf filtresi, koordinat dönüşümü) ayrılmalı.
- `kamera-kayit` servisi (PR #9) açılışta kamerayı tutar; deploy servise dokunmaz.
- Algılama modeli seçimi ürün planında "Karar bekliyor" (madde 7). Bu spec'teki model seçimi **geçici / deneme** niteliğindedir, madde 7 kararı değildir.

### Önceki cevaplardan geçerli kalanlar

- Pi kodu GitHub'dan çeker; commit origin'de olmalı (`--yerel` yok); laptopta kirli çalışma ağacı veya Pi'de elle değişiklik varsa deploy durur.
- Pi yolu: `~/Desktop/Projects/Auto-Follow/Vision`.
- Çevrimdışı wheel yok; pip kurulumu Pi'de internetle; requirements hash'i değişmediyse atlanır; `pip install -e . --no-deps`.
- Testler her deploy'da çalışır (`--testsiz` yok); ayrı Pi test requirements (pi.txt + `pytest==9.1.1`); FAIL'de geri alma yok.
- Deploy log'u Pi'de `~/auto-follow-kayitlar/deploy.log`; laptopta kopya yok.
- Deploy servislere dokunmaz; kamerayı boşaltma seçeneği yok.
- Tek Pi / tek kullanıcı; varsayılan host `dronepi.local`, `--host` ile değiştirilebilir.
- Deploy aracı: Python, yalnızca standart kütüphane, `pi/deploy/` altında, pytest ile test edilir.
- Kapsam dışı: çevrimdışı wheel, Pi'de otomatik başlayan Vision servisi, `tez-*` tag'inin otomatik açılması, GitHub Actions ile deploy, birden çok Pi.
