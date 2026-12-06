# Görev Listesi: m00 — Pi deploy aracı ve Hailo ile insan tespiti

Spec: `spec.md` · Gereksinimler: `planning/requirements.md` · Görsel yok (`planning/visuals/` boş).
Branch: `ozellik/m00-pi-deploy` · Commit öneki: `2026-12-05-m00-pi-deploy:`

## Genel Bakış

- Görev grubu sayısı: 13 (10'u laptop/CI, 2'si yalnızca Pi'de elle, 1'i dokümantasyon ve son kontrol)
- Toplam alt görev: 105 (13 üst görevin altında)
- Yeni CI testleri: grup başına 2–8; boşluk analizinde en çok 10 ek test. Hepsi donanımsızdır.

### Çalışma yeri işaretleri

| İşaret | Anlamı |
|---|---|
| **[Laptop/CI]** | Laptopta yazılır ve doğrulanır. Testler CI'da (`ci (3.12)`, `ci (3.13)`) da çalışır. `picamera2`, `libcamera`, `hailo_platform`, kamera veya Hailo cihazı **gerektirmez**. |
| **[Pi, elle]** | Yalnızca gerçek Pi'de (`dronepi.local`) yapılır ve doğrulanır. Adımları kullanıcıyla birlikte yürütülür. Sonuçlar `implementation/` notlarına yazılır. |

### Bütün gruplar için ortak kurallar

- **Branch kontrolü:** Her commit'ten önce `git -C /home/yusuf/Desktop/Projects/Auto-Follow/Vision rev-parse --show-toplevel` ve `git branch --show-current` ile Vision reposunda ve `ozellik/m00-pi-deploy` branch'inde olunduğu doğrulanır. `main`'deysen commit atılmaz.
- **Dosyalar adıyla eklenir:** `git add <dosya> <dosya> ...`. `git add -A` ve `git add .` kullanılmaz. İşe ait olmayan değişiklikler commit'e katılmaz. Her commit'e `tasks.md`'deki işaretlemeler de eklenir.
- **Doğrulama ve commit kapısı ayrıdır:**
  - Grubun doğrulama adımı yalnızca o grubun yeni testlerini çalıştırır.
  - Commit öncesinde ise proje kuralı gereği (Vision `CLAUDE.md`) tam kontrol çalışır: `.venv/bin/ruff format . && .venv/bin/ruff check . && .venv/bin/pytest -q`.
- **Push, amend, rebase, `reset --hard` ve branch silme** kullanıcı istemeden yapılmaz. Pi'ye deploy için commit'in origin'de olması gerekir (spec madde 1). Bu yüzden Pi grupları (11, 12) başlamadan önce branch'in push edilmesi **kullanıcıdan istenir**.
- **Kod kuralları:** Python 3.12 ve 3.13 uyumludur; 3.13'e özgü söz dizimi yoktur. Ruff kuralları geçerlidir: 100 sütun, `py312`, `ANN` (testlerde muaf). Herkese açık fonksiyonlarda tip ipucu ve docstring zorunludur. Mesajlar Türkçedir. Boş `except` yazılmaz; istisnalar `logging` ile loglanır. Kodda `if simulation:` dalı olmaz.
- **Bağımlılıklar:** Yeni pip paketi eklenmez; CI workflow'u (`.github/workflows/ci.yml`) değişmez. Saf modüller yalnızca standart kütüphane, NumPy, OpenCV ve PyYAML kullanır. `pi/deploy/` yalnızca standart kütüphane kullanır.
- **Repo dışında kalanlar:** `src/` ve `pi/` asla `../` yoluna başvurmaz. HEF, video, JSONL ve log dosyaları repoya girmez (kural 9).
- **Test üslubu:** Düz pytest fonksiyonları, Türkçe `snake_case` adlar ve dosya başında docstring kullanılır (`tests/test_ortam.py` deseni).
- **Varsayımlar:** Spec'teki "Varsayımlar" bölümü (piksel kuralı, JSONL alanları, `SensorTimestamp`, merge edilmemiş PR'lar) varsayım olarak kalır. Kod yorumlarında ve README'de kesinleşmiş arayüz gibi sunulmaz. JSONL biçimi ICD değildir (madde 5).

---

## Görev Listesi

### Deploy aracı

#### Görev Grubu 1: Deploy aracı — Pi tarafı adımları (`pi_tarafi.py`) [Laptop/CI]
**Bağımlılık:** Yok

- [x] 1.0 Pi tarafı adımlarını tamamla
  - [x] 1.1 `tests/test_deploy_pi_tarafi.py` için 2–8 odaklı test yaz (sahte komut çalıştırıcı ve `tmp_path` kullanılır, gerçek `git`, `pip` veya `ssh` çağrılmaz):
    - Pi çalışma ağacı kirliyse (değişmiş izlenen dosya veya ignore edilmeyen izlenmeyen dosya) durur ve `sonuc=DURDU:<sebep>` satırı yazar. Hiçbir komut üzerine yazmaz.
    - Klasör var ama git deposu değilse ya da origin farklıysa durur.
    - `git fetch --tags origin` sonrasında commit Pi'de bulunamıyorsa durur.
    - `requirements/` birleşik sha256'sı aynıysa pip atlanır (`req=ayni`). Farklıysa `pip install -r requirements/pi-test.txt` çağrılır (`req=degisti`). Pip başarısızsa `req=kurulamadi` yazılır ve hash saklanmaz.
    - Log satırı tek satır `anahtar=deger` biçimindedir. Sıra no son satır + 1'dir ve dört hanelidir; dosya yoksa `0001` ile başlar.
    - pytest özet satırından passed/failed/skipped sayıları ayrıştırılır. Örnekler: yalnız passed, karışık, "no tests ran".
  - [x] 1.2 `requirements/pi-test.txt` dosyasını oluştur: `-r pi.txt` + `pytest==9.1.1`. Ad öneridir; değişirse spec ve README'de de güncellenir.
  - [x] 1.3 `pi/deploy/pi_tarafi.py` dosyasını yaz. Yalnızca standart kütüphane kullanır. Pi'de sistem Python'una SSH stdin'i üzerinden `python3 - <argümanlar>` ile verilir; tek dosya olarak bağımsız çalışır ve repodaki başka bir modülü import etmez.
    - Argümanlar: SHA, ref, klon adresi (varsayılan `https://github.com/Auto-Follow/Vision.git`).
    - Klon yolu `$HOME/Desktop/Projects/Auto-Follow/Vision`. Yoksa `git clone` yapılır. Varsa git deposu mu ve origin aynı mı diye kontrol edilir.
    - Pi çalışma ağacının temizliği kontrol edilir. Sonra `git fetch --tags origin`, ardından `git checkout --detach <SHA>` yapılır.
    - venv yoksa `python3 -m venv --system-site-packages .venv` ile oluşturulur.
    - `requirements/*` dosyalarının birleşik sha256'sı hesaplanır (dosya adına göre sıralı). Son başarılı değer `.venv` içinde bir dosyada saklanır ve yalnızca pip başarılı olunca yazılır.
    - Her deploy'da `pip install -e . --no-deps` yapılır.
    - venv Python'uyla import kontrolü yapılır: numpy `2.4.6`, cv2 `5.0.0`, `picamera2`, `hailo_platform`. Başarısızsa durur.
    - `.venv/bin/python -m pytest -q` çalıştırılır ve özet ayrıştırılır. FAIL'de geri alma yapılmaz.
    - Çıktı canlı olarak stdout'a akar.
  - [x] 1.4 Deploy log'unu yaz: `$HOME/auto-follow-kayitlar/deploy.log`, yalnızca sona eklenir. Pi'ye ulaşılan her deneme bir satırdır; durma da dahildir.
    - Alanlar: sıra no, Pi saati, SHA, ref, `req=`, pytest özeti, Python sürümü, `sonuc=TAMAM|FAIL|DURDU:<sebep>`.
  - [x] 1.5 Durumlara özgü sıfır olmayan çıkış kodlarını sabit olarak tanımla. Laptop aracı bu kodları geçirecek; README tablosu Grup 9'da yazılır.
  - [x] 1.6 Pi tarafının servise, kameraya, model dosyasına ve tespit programına dokunmadığını gözden geçir. `systemctl` yalnızca okuma için kullanılabilir (bkz. 2.5).
  - [x] 1.7 `pyproject.toml` dosyasında `[tool.pytest.ini_options]` altına `pythonpath = ["pi/deploy"]` ekle.
  - [x] 1.8 Yalnızca bu grubun testlerini çalıştır: `.venv/bin/pytest -q tests/test_deploy_pi_tarafi.py`.
  - [x] 1.9 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add pi/deploy/pi_tarafi.py requirements/pi-test.txt pyproject.toml tests/test_deploy_pi_tarafi.py agent-os/specs/2026-12-05-m00-pi-deploy/tasks.md`
    - Mesaj: `2026-12-05-m00-pi-deploy: Görev grubu 1 — deploy aracının Pi tarafı adımları`

**Kabul Kriterleri:**
- 1.1'deki testler geçer. Testler gerçek ağ, `git` klonu veya Pi gerektirmez.
- Bütün durma kuralları log'a `DURDU:<sebep>` satırı yazar ve hiçbir şeyin üzerine yazmaz.
- `pi_tarafi.py` tek dosya olarak `python3 -` ile çalıştırılabilir (yalnızca standart kütüphane).

#### Görev Grubu 2: Deploy aracı — laptop komutu (`deploy.py`) [Laptop/CI]
**Bağımlılık:** Görev Grubu 1

- [x] 2.0 Laptop komutunu tamamla
  - [x] 2.1 `tests/test_deploy_laptop.py` için 2–8 odaklı test yaz (sahte komut çalıştırıcı kullanılır):
    - Çalışma ağacı kirliyse (`git status --porcelain`, izlenmeyen dosyalar dahil) Pi'ye hiçbir komut gitmeden durur ve kendi koduyla çıkar.
    - SHA hiçbir `origin/*` branch'inden veya origin'deki bir tag'den erişilemiyorsa durur.
    - `ref` verilmezse HEAD tam SHA'ya çözülür.
    - SSH komutu `ssh -o BatchMode=yes -o ConnectTimeout=<sn> <host>` biçimindedir. Argümanlar `shlex.quote` ile verilir, `pi_tarafi.py` içeriği stdin'e gider ve kullanıcı adı komutta geçmez.
    - Uzak çıkış kodu aracın çıkış kodu olur. SSH hatası (ssh'ın kendi kodu 255) ayrı bir koda eşlenir.
    - Servis `active` ise "servis eski kodla çalışıyor, yeni kod için yeniden başlatın" hatırlatması basılır.
  - [x] 2.2 `pi/deploy/deploy.py` dosyasını yaz. Yalnızca standart kütüphane kullanır. Çalıştırma: `python3 pi/deploy/deploy.py [ref] [--host dronepi.local]`. Klon adresi argümanla değiştirilebilir.
    - Laptopta `git fetch origin --tags` yapılır, ref tam SHA'ya çözülür ve origin erişilebilirliği kontrol edilir.
    - Pi çıktısı terminale canlı aktarılır.
  - [x] 2.3 Laptop tarafındaki durma kodlarını (kirli ağaç, origin'de yok, SSH hatası) sabit olarak tanımla. Pi tarafının kodlarıyla çakışmamalıdır.
  - [x] 2.4 Laptop kodunun Pi'ye ulaşmadan durduğu durumlarda Pi log'una satır yazılmadığını ve bunun Pi'ye ulaşılamamasından kaynaklandığını docstring'de belirt.
  - [x] 2.5 Tespit servisinin durumunu yalnızca okuyarak al (`systemctl --user is-active <servis>`). Servis adı Grup 9'daki unit adıyla aynı olmalıdır. Araç servisi başlatmaz ve durdurmaz.
  - [x] 2.6 Yalnızca bu grubun testlerini çalıştır: `.venv/bin/pytest -q tests/test_deploy_laptop.py`.
  - [x] 2.7 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add pi/deploy/deploy.py tests/test_deploy_laptop.py agent-os/specs/2026-12-05-m00-pi-deploy/tasks.md`
    - Mesaj: `2026-12-05-m00-pi-deploy: Görev grubu 2 — deploy aracının laptop komutu`

**Kabul Kriterleri:**
- 2.1'deki testler geçer.
- Laptop tarafındaki durma kurallarında Pi'ye hiçbir komut gitmez.
- Çıkış kodları birbirinden ayrıdır ve README tablosuna hazırdır.

### İnsan tespiti — saf modüller

#### Görev Grubu 3: Ayarlar, komut satırı override'ı ve HEF doğrulaması [Laptop/CI]
**Bağımlılık:** Yok (Grup 1–2 ile paralel yapılabilir)

- [x] 3.0 Ayar katmanını tamamla
  - [x] 3.1 `tests/test_tespit_ayarlari.py` için 2–8 odaklı test yaz:
    - Repodaki `config/tespit/pi.yaml` hatasız yüklenir ve `~` genişletilir.
    - Eksik anahtar, yanlış tip ve bilinmeyen anahtar, alanın adını söyleyen bir `ValueError` üretir.
    - `--ayarla bolum.anahtar=deger` aynı doğrulamadan geçer; hatalı değer reddedilir.
    - Kısa bayraklar (`--model yolov8n`, `--esik`, `--kayitsiz` vb.) doğru alanı değiştirir.
    - Listede olmayan bir `--hef` yolu `--sha256` olmadan verilirse hata verilir.
    - sha256 tutmuyorsa ya da dosya yoksa üretilen hata mesajında şunlar bulunur: yol, beklenen ve bulunan sha256, `https://hailo-model-zoo.s3.eu-west-2.amazonaws.com/ModelZoo/Compiled/v2.18.0/hailo8/<model>.hef` adresi, örnek `wget` ve `sha256sum` komutları. Testte `tmp_path`'te küçük sahte bir dosya kullanılır.
  - [x] 3.2 `config/tespit/pi.yaml` dosyasını oluştur (`src/` dışında). Bölümler:
    - `model`: seçili ad (`yolov8s`) ve `modeller` sözlüğü. yolov8s ve yolov8n için yol, tam sha256 ve indirme adresi bulunur. Tam sha256 değerleri `planning/requirements.md`'den alınır. Varsayılan yol `~/auto-follow-modeller/hailo-model-zoo-v2.18.0/hailo8/<model>.hef`.
    - `tespit`: sınıf 0, eşik 0.4, JSONL klasörü `~/auto-follow-kayitlar/tespit/`, letterbox dolgu değeri 114.
    - `kamera`: ana akış 1920x1080, lores 640x360, 30 FPS, sensör 2304x1296, lens 0, `buffer_count` 8.
    - `kayit`: etkin, kök `~/kayitlar`, kalite 75, parça 60 s, en az boş alan 500 MB, durum aralığı 30 s, disk kontrol aralığı 5 s.
    - `ekran`: `otomatik|acik|kapali`, Wayland bekleme süresi 30 s, soket `wayland-0`, overlay 960x540, overlay güncelleme sıklığı.
    - "Geçici/deneme, madde 7 kararı değil" notu yorum olarak yazılır. `/usr/share/hailo-models/` kullanılmaz.
  - [x] 3.3 `src/vision/tespit_ayarlari.py` dosyasını yaz (m10 deseni). Yükleme `yaml.safe_load` ile yapılır, değerler frozen dataclass'larda tutulur ve alan adını söyleyen `ValueError` verilir. Yollar argümanla gelir.
  - [x] 3.4 Komut satırı yardımcılarını yaz: `--ayar`, kısa bayraklar (`--model`, `--hef`, `--sha256`, `--esik`, `--ekran`, `--kayit/--kayitsiz`) ve genel `--ayarla bolum.anahtar=deger`. Argparse tanımları tekrarlanmaz; bütün override'lar tek doğrulamadan geçer.
  - [x] 3.5 HEF sha256 doğrulamasını yaz. Hash akışla (parça parça) hesaplanır. Hata, ana programın çıkış kodu 3'e eşleyeceği ayrı bir istisna tipiyle bildirilir.
  - [x] 3.6 Etkin ayarları JSON'a çevrilebilir bir sözlük olarak döndüren bir yardımcı yaz. JSONL başlığı ve `kayit.log` `BASLA` satırı bunu kullanır.
  - [x] 3.7 Yalnızca bu grubun testlerini çalıştır: `.venv/bin/pytest -q tests/test_tespit_ayarlari.py`.
  - [x] 3.8 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add config/tespit/pi.yaml src/vision/tespit_ayarlari.py tests/test_tespit_ayarlari.py agent-os/specs/2026-12-05-m00-pi-deploy/tasks.md`
    - Mesaj: `2026-12-05-m00-pi-deploy: Görev grubu 3 — tespit ayarları ve HEF doğrulaması`

**Kabul Kriterleri:**
- 3.1'deki testler geçer.
- Her ayar YAML'den ve komut satırından değiştirilebilir; hatalar alan adını söyler.
- HEF hata mesajı indirme adresini ve komutları içerir.

#### Görev Grubu 4: Letterbox, NMS ayrıştırma ve koordinat geri dönüşümü [Laptop/CI]
**Bağımlılık:** Yok (paralel yapılabilir)

- [x] 4.0 Görüntü işleme çekirdeğini tamamla
  - [x] 4.1 `tests/test_letterbox.py` ve `tests/test_yolo_nms.py` için toplam 2–8 odaklı test yaz:
    - 640x360 girişte ölçek 1, üst ve alt dolgu 140 px'tir; çıktı UINT8 640x640x3 ve dolgu değeri 114'tür.
    - 1920x1080 ve tek sayılı dolgu üreten bir boyutta gidiş-dönüş yapılır: bilinen bir kutu letterbox'a, oradan geri çevrilir ve 1 px içinde aynı çıkar.
    - Sentetik "HAILO NMS BY CLASS" çıktısında yalnızca sınıf 0 alınır. `skor == eşik` tutulur, eşiğin altı atılır.
    - Boş çıktı boş liste verir. Bozuk yapı (sınıf sayısı ≠ 80, eleman şekli ≠ (N, 5)) açık bir hata verir.
    - Geri dönüşümde kutular görüntü sınırına kırpılır, alanı sıfır olan kutular atılır, sonuç conf'a göre azalan sıradadır ve `cx, cy` doğrudur.
  - [x] 4.2 `src/vision/letterbox.py` dosyasını yaz (saf fonksiyon):
    - Ölçek `min(640/w, 640/h)`; gerekirse `cv2.resize` yapılır.
    - Dolgu ortalanır; dolgu değeri parametredir.
    - Çıktı dizi ve parametrelerdir (ölçek, dolgu x/y).
  - [x] 4.3 `src/vision/yolo_nms.py` dosyasına ayrıştırıcıyı yaz:
    - Girdi 80 sınıflı listedir; her eleman (N, 5) = `y_min, x_min, y_max, x_max, skor` biçimindedir ve normalize edilmiştir.
    - Kare başına kutu sınırı yoktur. Yapı beklenenden farklıysa açık hata verilir.
  - [x] 4.4 Geri dönüşümü yaz (saf fonksiyon). Zincir: normalize → 640 px → dolgu çıkarılır, ölçeğe bölünür → lores pikseli → ana akış/lores oranıyla çarpılır → ana akış pikseli.
    - Oran, sabit değerler yerine parametre olarak gelen **gerçek** akış boyutlarından hesaplanır (spec madde 4).
    - Çıktı alanları `x1, y1, x2, y2, cx, cy, conf`'tur. Piksel kuralı varsayımdır (OpenCV: sol üst orijin); docstring'de böyle belirtilir.
  - [x] 4.5 Yalnızca bu grubun testlerini çalıştır: `.venv/bin/pytest -q tests/test_letterbox.py tests/test_yolo_nms.py`.
  - [x] 4.6 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add src/vision/letterbox.py src/vision/yolo_nms.py tests/test_letterbox.py tests/test_yolo_nms.py agent-os/specs/2026-12-05-m00-pi-deploy/tasks.md`
    - Mesaj: `2026-12-05-m00-pi-deploy: Görev grubu 4 — letterbox, NMS ayrıştırma ve koordinat dönüşümü`

**Kabul Kriterleri:**
- 4.1'deki testler geçer.
- Fonksiyonlar saftır: donanım, dosya veya global durum kullanmazlar.

#### Görev Grubu 5: Tespit kaydı (JSON Lines) ve saniyelik özet [Laptop/CI]
**Bağımlılık:** Görev Grubu 4 (kutu veri tipi)

- [x] 5.0 Tespit kaydını tamamla
  - [x] 5.1 `tests/test_tespit_kaydi.py` için 2–8 odaklı test yaz (`tmp_path` ve sahte saat kullanılır):
    - Dosya adı `<tespit klasörü>/<oturum_adı>.jsonl` biçimindedir.
    - `baslik`, `kayit`, `kare` ve `bitis` satırları beklenen alanlara sahiptir. Commit SHA'sı bulunamazsa `"bilinmiyor"` yazılır.
    - `kare` satırında piksel değerleri 1, conf 3 ondalıklıdır. `insanlar` boşken de satır yazılır. `sureler_ms` dört aşamayı içerir.
    - Satırlar tamponlu yazılır; sahte saat 1 s ilerleyince `flush` olur.
    - Özet yardımcısı son 1 s'lik pencereden FPS, kişi sayısı ve aşama başına medyan/p95 değerlerini doğru hesaplar.
  - [x] 5.2 `src/vision/tespit_kaydi.py` dosyasını yaz. JSONL yazıcısı şu satırları üretir:
    - `baslik`: program sürümü (`vision.__version__`), Vision commit SHA'sı, Python sürümü, model adı/yolu/sha256, etkin ayarlar, kamera yapılandırması ve `ScalerCrop`, oturum klasörü yolu, başlangıç duvar saati.
    - `kayit` olayları: kayıt başladı (pts sıfırı), parça açıldı (parça no, ilk karenin pts'i), kayıt durdu (sebep).
    - `kare` satırları: `kare_no`, `sensor_ts_ns`, `duvar_saati`, `sureler_ms`, `insanlar`.
    - `bitis`: durma sebebi, kare sayısı.
    - Saniyede bir `flush` yapılır.
  - [x] 5.3 Vision commit SHA'sını okuyan yardımcıyı yaz: repo klasöründe `git rev-parse HEAD`, başarısızsa `"bilinmiyor"`. Repo dışındaki bir yola başvurmaz.
  - [x] 5.4 Saniyelik özet yardımcısını yaz (saf): FPS, kişi sayısı, aşama gecikmelerinin medyan/p95 değeri. Ana program bunu `logging` ile terminale ve journal'a yazar.
  - [x] 5.5 Modül docstring'ine "deneme biçimi, ICD değil (madde 5)" notunu ve pts eşleştirme formülünü yaz: pts (ms) = (`sensor_ts_ns` − pts sıfırı) / 1e6.
  - [x] 5.6 Yalnızca bu grubun testlerini çalıştır: `.venv/bin/pytest -q tests/test_tespit_kaydi.py`.
  - [x] 5.7 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add src/vision/tespit_kaydi.py tests/test_tespit_kaydi.py agent-os/specs/2026-12-05-m00-pi-deploy/tasks.md`
    - Mesaj: `2026-12-05-m00-pi-deploy: Görev grubu 5 — JSON Lines tespit kaydı ve özet`

**Kabul Kriterleri:**
- 5.1'deki testler geçer.
- JSONL satırları tek satırlık geçerli JSON'dur. Biçim varsayım olarak işaretlidir.

#### Görev Grubu 6: Ham kayıt — oturum, parçalı MJPEG yazıcı, `pts.txt`, `kayit.log` [Laptop/CI]
**Bağımlılık:** Görev Grubu 3 (kayıt ayarları)

- [x] 6.0 Ham kayıt saf katmanını tamamla
  - [x] 6.1 `tests/test_ham_kayit.py` için 2–8 odaklı test yaz (`tmp_path`, sahte JPEG baytları, sahte saat ve sahte boş alan fonksiyonu kullanılır):
    - Oturum numaralama: `oturum_NNNN_<YYYYmmdd_HHMMSS>` biçimindedir ve numara en büyük mevcut numara + 1'dir. Başka adlı klasörler yok sayılır; boş kökte `0001` ile başlar.
    - Kodlayıcı zaman damgası 60 s'yi geçince yeni `parca_NNNN.mjpeg` kare sınırında açılır. Parça açıldı olayı (parça no, ilk karenin pts'i) üretilir.
    - `pts.txt` oturum boyunca tek dosyadır. İlk satır `# timecode format v2`'dir, sonra kare başına ms değeri (3 ondalık) gelir.
    - Boş alan eşiğin altına inince kayıt düzgünce durur ve dosyalar kapanır. Başlangıçta eşiğin altındaysa kayıt başlamaz ve uyarı verilir.
    - `kayit.log` satırları (`BASLA`, `DURUM parca= toplam=MB bos=MB temp= throttled= fps=`, `DURDUR`, `BITTI`) `kamera_kayit.sh` ile aynı biçimdedir. `vcgencmd` yoksa `yok` yazılır.
  - [x] 6.2 `src/vision/ham_kayit.py` dosyasına oturum klasörü oluşturmayı yaz. Ad biçimi ve numaralama PR #9'daki `kamera_kayit.sh` ile aynıdır: `git show origin/ozellik/m00-pi-ucus-hazirligi:pi/kamera-kayit/kamera_kayit.sh`.
  - [x] 6.3 `ParcaliMjpegYazici` saf yazıcısını yaz (ad öneri):
    - Her kare bağımsız bir JPEG'dir ve etkin parçaya eklenir.
    - 60 s'de kare sınırında bölünür.
    - pts kodlayıcının göreli zaman damgasından hesaplanır (µs → ms).
    - Kapanışta `flush` + `os.fsync` yapılır.
    - Parça numaralamasının başlangıç değeri tek bir sabitte tutulur. Kesin değer Pi'de eski bir oturumdan kontrol edilir (Görev 11.10).
  - [x] 6.4 `kayit.log` satır biçimleyicilerini ve durum bilgisi okumayı yaz:
    - Boş alan, oturum boyutu ve `vcgencmd measure_temp` / `get_throttled` okunur; komut yoksa `yok` yazılır.
    - Disk kontrol aralığı 5 s, durum aralığı 30 s'dir (ayardan).
    - Zaman kaynağı enjekte edilebilir olmalıdır.
  - [x] 6.5 Kayıt durduğunda tespitin ve JSONL'in devam edebileceği bir arayüz tasarla: yazıcı "durdu" durumunu ve sebebini bildirir, programı sonlandırmaz.
  - [x] 6.6 Yalnızca bu grubun testlerini çalıştır: `.venv/bin/pytest -q tests/test_ham_kayit.py`.
  - [x] 6.7 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add src/vision/ham_kayit.py tests/test_ham_kayit.py agent-os/specs/2026-12-05-m00-pi-deploy/tasks.md`
    - Mesaj: `2026-12-05-m00-pi-deploy: Görev grubu 6 — parçalı MJPEG ham kayıt yazıcısı`

**Kabul Kriterleri:**
- 6.1'deki testler geçer.
- Çıktı klasör yapısı, `pts.txt` ve `kayit.log` biçimi `kamera_kayit.sh` ile uyumludur; `mkv_yap.sh` ile birleştirilebilir olması hedeflenir (Pi'de 12.7'de denenir).
- Yazıcı picamera2'ye bağımlı değildir.

#### Görev Grubu 7: Overlay çizimi ve ekran kararı [Laptop/CI]
**Bağımlılık:** Görev Grubu 4 (kutu veri tipi)

- [x] 7.0 Overlay ve ekran kararını tamamla
  - [x] 7.1 `tests/test_overlay.py` için 2–8 odaklı test yaz:
    - Overlay çıktısı ayarlı boyutta (ör. 960x540) ve `uint8` RGBA'dır. Tespit yokken alfa kanalı (FPS metni dışında) sıfırdır.
    - 1920x1080 cinsinden verilen bir kutunun kenar pikselleri ölçeklenmiş konumda opaktır.
    - Satır sınırı aşılınca sağ üstteki liste "+N" satırı içerir. Bu, liste metnini üreten saf bir yardımcıyla test edilir.
    - Ekran kararı:
      - `kapali` → penceresiz.
      - `otomatik` + `WAYLAND_DISPLAY` tanımlı → pencere.
      - `otomatik` + bekleme sırasında `tmp_path`'te sahte soket oluşuyor → pencere, ortam değişkeni değeri döner.
      - `otomatik` + soket yok → penceresiz (`Preview.NULL`).
      - `acik` + soket yok → hata.
    - Bekleme sahte saat/uyku ile yapılır; testler 30 s beklemez.
  - [x] 7.2 `src/vision/overlay.py` dosyasını yaz. OpenCV ile çizer (headless'te çalışır) ve şeffaf RGBA katman üretir:
    - Her insan için kutu çizilir, kutunun altına `cx, cy, conf` yazılır. Koordinatlar 1920x1080 kayıt pikseli cinsindendir.
    - Sağ üstte FPS ve bütün tespitlerin listesi bulunur; satır sınırı aşılırsa "+N" yazılır.
    - Metin koyu kenarlı çizilir.
  - [x] 7.3 Ekran karar fonksiyonunu saf olarak yaz:
    - Girdiler: mod, ortam değişkenleri, `XDG_RUNTIME_DIR`, soket adı, bekleme süresi, saat/uyku fonksiyonları.
    - Çıktı: pencere açılsın mı ve ayarlanacak `WAYLAND_DISPLAY`. Ortamı fonksiyon değiştirmez, çağıran ayarlar.
    - Yeri `overlay.py` içinde ya da ayrı küçük bir modülde olabilir; uygulayan belirler ve 13.2'deki notlara yazar.
  - [x] 7.4 Yalnızca bu grubun testlerini çalıştır: `.venv/bin/pytest -q tests/test_overlay.py`.
  - [x] 7.5 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add src/vision/overlay.py tests/test_overlay.py agent-os/specs/2026-12-05-m00-pi-deploy/tasks.md` (ayrı modül açıldıysa o dosya da adıyla eklenir)
    - Mesaj: `2026-12-05-m00-pi-deploy: Görev grubu 7 — overlay çizimi ve ekran kararı`

**Kabul Kriterleri:**
- 7.1'deki testler geçer ve CI'da `opencv-python-headless` ile çalışır.
- Overlay hiçbir zaman kayda giden kareye çizilmez; yalnızca ayrı bir RGBA katmandır.

### İnsan tespiti — donanım katmanı ve ana program

#### Görev Grubu 8: `pi_donanim.py`, `insan_tespiti.py` ve Hailo duman testi [Laptop/CI; duman testi yalnızca Pi]
**Bağımlılık:** Görev Grupları 3–7

- [x] 8.0 Donanım katmanını ve ana programı tamamla
  - [x] 8.1 `tests/test_insan_tespiti.py` için 2–8 odaklı test yaz (sahte kamera ve sahte model kullanılır; `Protocol` arayüzüne uyarlar):
    - `vision.pi_donanim` CI'da `picamera2`, `libcamera` ve `hailo_platform` olmadan import edilebilir.
    - Birkaç karelik kısa ana döngü sonunda JSONL'de `baslik`, kare sayısı kadar `kare` satırı ve `bitis` satırı bulunur.
    - HEF yoksa çıkış kodu 3, geçersiz `--ayarla` için çıkış kodu 2 döner.
    - Sahte kamera "meşgul" hatası verirse çıkış kodu 4, sahte model "cihaz yok/meşgul" hatası verirse çıkış kodu 5 döner. Program servisi durdurmaz.
    - Durma isteği (SIGINT/SIGTERM yerine geçen bayrak) gelince kapanış sırası kodlayıcı → dosyalar → önizleme → kamera → Hailo'dur. Sonunda `bitis` yazılır.
    - `kayit.etkin: false` ile kayıt dosyası oluşmaz, tespit sürer.
  - [x] 8.2 `tests/test_hailo_duman.py` dosyasını yaz (**Pi'de çalışır, CI'da atlanır**):
    - `pytest.importorskip("hailo_platform")` kullanılır.
    - Cihaz açılır, varsayılan HEF yüklenir, sıfırlarla dolu 640x640x3 kareyle `infer` yapılır ve çıktı `yolo_nms` ayrıştırıcısından geçirilir. Kamera kullanılmaz.
    - HEF yoksa FAIL verir ve mesajda indirme adresi yazar.
    - Hailo cihazı başka bir süreç (servis) tarafından tutuluyorsa sebebi yazarak `skip` eder.
    - Not: Dosya yazıldı ve laptopta/CI'da `skip` olduğu görüldü. Pi'de çalıştığı (atlanmadığı) 11.2'de, meşgulken `skip` ettiği 11.9'da doğrulanır.
  - [x] 8.3 `src/vision/pi_donanim.py` dosyasını yaz. `picamera2`, `libcamera` ve `hailo_platform` yalnızca fonksiyon/sınıf içinde import edilir; tip ipuçlarında `Any` ya da `TYPE_CHECKING` kullanılır. İçerik:
    - **Kamera:**
      - Tek `Picamera2` örneği ve `create_video_configuration` kullanılır.
      - Ana akış 1920x1080 YUV420, lores 640x360 `"BGR888"`, sensör `output_size` 2304x1296.
      - `buffer_count` ayardan okunur.
      - Kontroller: `FrameDurationLimits` 33333 µs, `AfMode` manuel, `LensPosition` 0.
      - Gerçek akış boyutları `camera_configuration()`'dan okunur. Sensör modu ve `ScalerCrop` loglanır.
      - Lores RGB desteklenmezse YUV420 + `cv2.cvtColor` yedeği kullanılır.
      - Bu dosyadaki kanal sırası seçimi Pi'de 11.5'te doğrulanana kadar yorumla "Pi'de doğrulanacak" diye işaretlenir.
    - **Kare alma:** `capture_request()` ile request alınır, lores dizisi kopyalanır, `SensorTimestamp` okunur ve request hemen bırakılır.
    - **Kodlayıcı:**
      - `JpegEncoder(q=75)` ana akışı YUV420 olarak kodlar.
      - picamera2 `Output`'tan türeyen ince bağdaştırıcı `ParcaliMjpegYazici`'ya kare ve zaman damgası verir. Sınıf, import fonksiyon içinde kaldığı için bir fabrika fonksiyonunda tanımlanır.
      - pts sıfırı `encoder.firsttimestamp`'ten okunur.
    - **Önizleme:** `Preview.QTGL` ya da `Preview.NULL` kullanılır; overlay `set_overlay` ile verilir.
    - **Hailo:** m02 sırası izlenir: `VDevice` → HEF → `configure` → `InferVStreams` → `activate`; döngü boyunca açık kalır. Giriş/çıkış adları HEF'ten okunur; tek çıkış beklenir, değilse açık hata verilir.
    - **Hata eşleme:** Kamera meşgul ve Hailo yok/meşgul istisnaları programın kendi istisna tiplerine çevrilir. İlk sürüm makul bir sezgiyle yazılır; kesin istisna tipleri ve mesajları Pi'de 11.9'da doğrulanır.
  - [x] 8.4 `src/vision/insan_tespiti.py` dosyasını yaz (`python -m vision.insan_tespiti --ayar <yol>`):
    - Kamera ve modeli `Protocol` arayüzleri üzerinden alır.
    - Başlangıç sırası: ayarlar → HEF sha256 → ekran kararı → kamera → Hailo → kayıt (boş alan kontrolüyle) → JSONL.
    - Döngü: kare alma → letterbox → `infer` → ayrıştırma → geri dönüşüm → JSONL → overlay. Aşama süreleri `time.perf_counter_ns` ile ölçülür; overlay süresi ayrıca ölçülür.
    - Kayıt durursa tespit sürer.
    - Saniyelik özet `logging` ile yazılır.
  - [x] 8.5 Çıkış kodlarını tek bir yerde sabit olarak tanımla: 0 normal, 1 çalışma hatası, 2 ayar/argüman, 3 HEF, 4 kamera meşgul, 5 Hailo.
    - Mesajlar Türkçedir ve ne yapılacağını söyler. Kamera meşgul mesajı olası sahipleri (`kamera-kayit`, tespit servisi) ve durdurma komutunu söyler.
    - Etkin ayarlar JSONL başlığına ve `kayit.log` `BASLA` satırına yazılır.
  - [x] 8.6 SIGINT/SIGTERM işleyicisini ve sıralı kapanışı yaz. Disk ya da sinyal nedeniyle kapanışta parça ve pts dosyalarına `flush` + `os.fsync` uygulanır. Kutulu görüntü hiçbir zaman kaydedilmez.
  - [x] 8.7 Yalnızca bu grubun testlerini çalıştır: `.venv/bin/pytest -q tests/test_insan_tespiti.py tests/test_hailo_duman.py`. Laptopta duman testinin `skipped` göründüğü kontrol edilir.
  - [x] 8.8 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add src/vision/pi_donanim.py src/vision/insan_tespiti.py tests/test_insan_tespiti.py tests/test_hailo_duman.py agent-os/specs/2026-12-05-m00-pi-deploy/tasks.md`
    - Mesaj: `2026-12-05-m00-pi-deploy: Görev grubu 8 — donanım katmanı, ana program ve Hailo duman testi`

**Kabul Kriterleri:**
- 8.1'deki testler laptopta ve CI'da geçer. Duman testi CI'da `skip` olur.
- `pi_donanim.py` CI'da import edilebilir. Pi kütüphaneleri yalnızca fonksiyon içinde import edilir.
- Çıkış kodları spec madde 9'daki tabloyla birebir aynıdır.

### Servis, kurulum ve dokümantasyon

#### Görev Grubu 9: systemd kullanıcı servisi, `kur.sh`, repo hijyeni ve README [Laptop/CI]
**Bağımlılık:** Görev Grubu 8 (çıkış kodları), Görev Grupları 1–2 (deploy çıkış kodları)

- [x] 9.0 Servis dosyalarını ve dokümantasyonu tamamla
  - [x] 9.1 `tests/test_servis_dosyalari.py` için 2–4 odaklı test yaz:
    - `pi/insan-tespiti/insan-tespiti.service` `configparser` ile okunur ve şunlar kontrol edilir:
      - `ExecStart` `%h/Desktop/Projects/Auto-Follow/Vision/.venv/bin/python -m vision.insan_tespiti --ayar ...` biçimindedir.
      - `/home/yusuf` sabit yazılmamıştır.
      - `KillSignal=SIGINT`, `TimeoutStopSec=15`, `Restart=on-failure`, `RestartSec=3`, `StartLimitIntervalSec=0` ve `WantedBy=default.target` vardır; `Nice` yoktur.
    - `RestartPreventExitStatus` değerleri `insan_tespiti.py`'deki 2, 3, 4, 5 çıkış kodu sabitleriyle aynıdır.
    - `bash -n pi/insan-tespiti/kur.sh` sözdizimi hatası vermez. Yeni araç eklenmez.
  - [x] 9.2 `pi/insan-tespiti/insan-tespiti.service` dosyasını yaz (kullanıcı servisi). `WorkingDirectory` repo klasörüdür. Desen PR #9'daki `kamera-kayit.service`'ten alınır, sabit `/home/yusuf` yerine `%h` kullanılır.
  - [x] 9.3 `pi/insan-tespiti/kur.sh` dosyasını yaz. Kullanıcı olarak çalışır, `sudo`'yu yalnızca sistem adımlarında kullanır ve tekrar çalıştırılabilir. Sırası:
    1. `systemctl get-default` = `graphical.target` ve lightdm autologin kontrol edilir; değilse `sudo raspi-config nonint do_boot_behaviour B4` çalışır.
    2. `kamera-kayit.service` varsa `sudo systemctl disable --now kamera-kayit` yapılır; dosyaları silinmez.
    3. `loginctl enable-linger` yapılır.
    4. Unit `~/.config/systemd/user/` altına kopyalanır, `systemctl --user daemon-reload` ve `enable` yapılır, başlatma komutu basılır.
  - [x] 9.4 `.gitignore` dosyasına `*.hef`, `*.mjpeg` ve `*.jsonl` ekle.
  - [x] 9.5 README "Raspberry Pi 5" bölümünü güncelle:
    - Deploy kullanımı ve laptop/Pi çıkış kodları tablosu.
    - HEF indirme (`wget`) ve `sha256sum` doğrulaması; varsayılan yol ve "geçici/deneme, madde 7 kararı değil" notu.
    - Servis kurulumu (`kur.sh`), elle kontrol (`systemctl --user start/stop/status`, `journalctl --user -u ...`).
    - Eski `kamera-kayit` servisine geri dönüş komutları.
    - "Ekranlı açılış kararı, PR #9 README'sindeki masaüstünü kapatma önerisinin yerine geçer; masaüstü kapatılırsa program penceresiz çalışır" notu.
    - Deploy'dan sonra servisin elle yeniden başlatılması gerektiği.
    - `requirements/pi-test.txt` satırı bağımlılık tablosuna eklenir.
    - Hailo sürüm satırlarına dokunulmaz; Hailo sürüm sabitleme PR'ları (Vision #10 vb.) merge edilince farklı olabilir (spec "Varsayımlar").
  - [x] 9.6 Yalnızca bu grubun testlerini çalıştır: `.venv/bin/pytest -q tests/test_servis_dosyalari.py`.
  - [x] 9.7 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add pi/insan-tespiti/insan-tespiti.service pi/insan-tespiti/kur.sh .gitignore README.md tests/test_servis_dosyalari.py agent-os/specs/2026-12-05-m00-pi-deploy/tasks.md`
    - Mesaj: `2026-12-05-m00-pi-deploy: Görev grubu 9 — kullanıcı servisi, kur.sh ve README`

**Kabul Kriterleri:**
- 9.1'deki testler geçer.
- Unit dosyası ile programın çıkış kodları tutarlıdır.
- README deploy, HEF, servis ve geri dönüş adımlarını ve çıkış kodları tablosunu içerir.

### Test gözden geçirme

#### Görev Grubu 10: Test gözden geçirme ve boşluk analizi [Laptop/CI]
**Bağımlılık:** Görev Grupları 1–9

- [x] 10.0 Testleri gözden geçir ve yalnızca kritik boşlukları doldur
  - [x] 10.1 Grup 1–9'da yazılan testleri gözden geçir. Beklenen toplam yaklaşık 30–60 testtir.
  - [x] 10.2 Spec madde 10'daki CI test listesini tek tek eşleştir: letterbox gidiş-dönüş, NMS, ayarlar ve override, sha256 ve adres, JSONL ve özet, oturum numaralama, parçalı yazıcı, overlay, ekran kararı, sahte döngü ve çıkış kodları, deploy. Eksik kalanları belirle.
  - [x] 10.3 Uçtan uca akış boşluklarına öncelik ver:
    - Sahte kamera + sahte model + gerçek `ParcaliMjpegYazici` ile kısa döngü: JSONL `kare.sensor_ts_ns`'ten hesaplanan pts'in `pts.txt`'deki bir satırla birebir eşleşmesi ve parça olaylarından parça no / parça içi kare sırasının çıkarılabilmesi.
    - Kayıt disk nedeniyle durduktan sonra JSONL'in devam etmesi.
  - [x] 10.4 En çok 10 ek test yaz. Yalnızca bu spec'in gereksinimleri için yazılır; performans, erişilebilirlik ve istisnai kenar durumları yazılmaz.
  - [x] 10.5 Yalnızca bu özelliğin testlerini çalıştır: `.venv/bin/pytest -q tests/test_deploy_pi_tarafi.py tests/test_deploy_laptop.py tests/test_tespit_ayarlari.py tests/test_letterbox.py tests/test_yolo_nms.py tests/test_tespit_kaydi.py tests/test_ham_kayit.py tests/test_overlay.py tests/test_insan_tespiti.py tests/test_hailo_duman.py tests/test_servis_dosyalari.py` ve yeni eklenen dosyalar.
  - [x] 10.6 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - Yalnızca değişen/eklenen test dosyaları ve `tasks.md` adıyla eklenir.
    - Mesaj: `2026-12-05-m00-pi-deploy: Görev grubu 10 — test boşluk analizi ve ek testler`

**Kabul Kriterleri:**
- Özelliğe ait bütün testler laptopta geçer; Hailo duman testi `skip` olur.
- En çok 10 ek test eklenmiştir.
- Kamera → çıkarım → JSONL → ham kayıt eşleşmesi donanımsız olarak test edilmiştir.

### Gerçek Pi doğrulaması

> Bu iki grup **yalnızca Pi'de (`dronepi.local`) ve kullanıcıyla birlikte** yapılır. CI'da karşılığı yoktur.
> Ön koşul: Grup 1–10 commit'lenmiştir ve branch **kullanıcının onayıyla** origin'e push edilmiştir. Deploy aracı origin'de olmayan commit'i reddeder.
> Pi'de sistem değiştiren adımlar (`kamera-kayit`'i durdurmak, `kur.sh`, açılış modu) kullanıcıya sorulmadan çalıştırılmaz.
> Ham bulgular `implementation/pi-dogrulama.md` (Grup 11) ve `implementation/kabul-testi.md` (Grup 12) dosyalarına yazılır.

#### Görev Grubu 11: Pi'de ilk deploy ve donanım doğrulamaları [Pi, elle]
**Bağımlılık:** Görev Grupları 1–10, branch'in push edilmesi (kullanıcı onayı)

- [x] 11.0 Pi'de deploy et ve spec'teki "Pi'de doğrulanacak" maddelerini kontrol et
  - [x] 11.1 (Pi, elle) HEF'leri indir ve doğrula. `~/auto-follow-modeller/hailo-model-zoo-v2.18.0/hailo8/` altına `yolov8s.hef` ve `yolov8n.hef` `wget` ile indirilir, `sha256sum` YAML'deki değerlerle karşılaştırılır. Deploy aracı bunu yapmaz.
  - [x] 11.2 (Laptop → Pi) `python3 pi/deploy/deploy.py ozellik/m00-pi-deploy` ile deploy et.
    - Pi testlerinin geçtiği ve Hailo duman testinin **çalıştığı** (atlanmadığı) görülür.
    - `deploy.log` satırı kontrol edilir.
    - Durma kuralları en az bir kez denenir: laptopta kirli ağaç ve olmayan ref. Sonuç kodları not edilir.
  - [x] 11.3 (Pi, elle) `kamera-kayit` servisini kullanıcı onayıyla geçici olarak durdur (`sudo systemctl stop kamera-kayit`). Bu grupta disable edilmez; disable Grup 12'de `kur.sh` ile yapılır.
  - [x] 11.4 (Pi, elle) `hailortcli parse-hef <yolov8s.hef>` ile HEF içindeki NMS skor/IoU eşiklerini, giriş/çıkış adlarını ve biçimlerini oku; notlara yaz.
  - [x] 11.5 (Pi, elle) **Lores kanal sırasını doğrula** (bilinen açık nokta, spec madde 4):
    - Pi 5'te lores için `"BGR888"` ve `"RGB888"` biçimlerinin kabul edilip edilmediğini dene.
    - Kadraja düz renkli (ör. kırmızı) bir nesne tutulur ve her iki biçimde lores dizisinin ilgili bölgesinde hangi kanal indeksinin baskın olduğu ölçülür. Beklenen: `"BGR888"` → bellekte R,G,B (indeks 0 kırmızı); `"RGB888"` → B,G,R.
    - Aynı sahnede bir kişinin tespit skorları iki biçimle karşılaştırılır.
    - Lores RGB desteklenmiyorsa YUV420 + `cv2.cvtColor` yedeğinin doğru renk verdiği kontrol edilir.
    - m02 örneğinin `"RGB888"` ile kanalları ters vermiş olup olmadığı not edilir.
    - Sonuca göre `pi_donanim.py` düzeltilir ya da "Pi'de doğrulanacak" yorumu "doğrulandı (tarih)" olarak güncellenir.
  - [x] 11.6 (Pi, elle) Kamera yapılandırmasını doğrula:
    - `output_size` 2304x1296 ile seçilen sensör modu, `ScalerCrop` değeri ve tam görüş açısı kontrol edilir.
    - Lores'un ana akışla aynı görüş alanını gösterdiği, aynı nesnenin iki akışta orantılı konumda olmasıyla kontrol edilir.
    - `camera_configuration()`'dan okunan gerçek boyutlar not edilir.
  - [x] 11.7 (Pi, elle) Kodlayıcıyı doğrula:
    - Pi 5'te `MJPEGEncoder` → `LibavMjpegEncoder` eşlemesi kontrol edilir.
    - `JpegEncoder(q=75)`'in YUV420 ana akışı doğrudan kodladığı kontrol edilir.
    - `Output.outputframe(frame, keyframe, timestamp, packet, audio)` imzası doğrulanır.
    - Zaman damgasının ilk kareye göre göreli µs olduğu ve `encoder.firsttimestamp`'in mutlak sensör zamanı olduğu kontrol edilir.
  - [x] 11.8 (Pi, elle) Zaman ve önizlemeyi doğrula:
    - `SensorTimestamp`'in açılıştan beri sayan monotonik saat olduğu varsayımı kontrol edilir (`time.clock_gettime_ns(CLOCK_BOOTTIME)` / `CLOCK_MONOTONIC` ile karşılaştırılır). Spec'te varsayım olarak kalır; sonuç notlara yazılır.
    - `Preview.QTGL`'in YUV420 ana akışı gösterip göstermediği kontrol edilir; gösteremezse ana akış XBGR8888 yapılır ve not edilir.
    - `WAYLAND_DISPLAY` varken `QT_QPA_PLATFORM=wayland` seçildiği, labwc'deki soket adı ve `qtwayland5`'in kurulu olduğu kontrol edilir.
    - `set_overlay`'in RGBA katmanı pencereye ölçeklediği ve her karede çağrılmasının maliyeti ölçülür.
  - [x] 11.9 (Pi, elle) Hata yollarını doğrula:
    - Kamera başka süreçte açıkken (ör. `rpicam-hello -t 0` çalışırken) ve Hailo cihazı başka süreçteyken atılan istisnaların tipi ve mesajı not edilir.
    - Programın 4 ve 5 çıkış kodlarını verdiği doğrulanır.
    - Gerekirse `pi_donanim.py`'deki eşleme düzeltilir.
    - Hailo meşgulken duman testinin `skip` ettiği görülür.
  - [x] 11.10 (Pi, elle) Eski bir `~/kayitlar/oturum_*` klasöründe parça numaralamasının başlangıcını (`parca_0000` mı, `parca_0001` mi) kontrol et. `ham_kayit.py`'deki sabit buna göre ayarlanır.
  - [x] 11.11 (Pi, elle) Kullanılan apt paketlerinin sürümlerini oku: `dpkg-query -W python3-picamera2 python3-pyqt5 python3-opengl python3-kms++ python3-simplejpeg qtwayland5` (ve Hailo paketleri). Sürümler `requirements/pi.txt` yorumuna yazılır.
    - `VERSIONS.md`, `docs/02` ve `tech-stack.md`'ye yazılıp yazılmayacağı repo sorumlusunun kararıdır (kural 4). Bu görevde bu dosyalara dokunulmaz; karar bekleyen nokta olarak notlara yazılır.
  - [x] 11.12 (Laptop) 11.5–11.10'daki bulgular kod değişikliği gerektirdiyse:
    - Değişikliği yakalayan bir CI testi eklenir ya da güncellenir.
    - Yalnızca ilgili testler çalıştırılır.
    - Değişiklik tekrar deploy edilir. Bunun için push gerekir; kullanıcıya sorulur.
  - [x] 11.13 Bulguları `implementation/pi-dogrulama.md` dosyasına yaz: her doğrulama maddesi, komut/ölçüm, sonuç, varsa yapılan düzeltme ve Vision commit SHA'sı.
  - [x] 11.14 Yalnızca ilgili testleri çalıştır. Laptopta değişen modüllerin testleri, Pi'de deploy aracının pytest çıktısı (duman testi dahil) kontrol edilir.
  - [x] 11.15 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add requirements/pi.txt agent-os/specs/2026-12-05-m00-pi-deploy/implementation/pi-dogrulama.md agent-os/specs/2026-12-05-m00-pi-deploy/tasks.md` ve düzeltme yapıldıysa ilgili `src/vision/...` ve `tests/...` dosyaları adıyla eklenir.
    - Kod düzeltmesi ayrı bir commit'te olabilir.
    - Mesaj: `2026-12-05-m00-pi-deploy: Görev grubu 11 — Pi'de deploy ve donanım doğrulamaları`

**Kabul Kriterleri:**
- Deploy aracı Pi'de testleri çalıştırır; duman testi geçer.
- Lores kanal sırası ölçümle doğrulanmış ve koda yansıtılmıştır.
- "Pi'de doğrulanacak" listesindeki her madde için bir sonuç notu vardır.
- `requirements/pi.txt` apt sürüm yorumunu içerir.

#### Görev Grubu 12: Servis kurulumu ve kabul testi [Pi, elle]
**Bağımlılık:** Görev Grubu 11

- [x] 12.0 Servisi kur ve spec madde 10'daki kabul testini yap
  - [x] 12.1 (Pi, elle) Kullanıcı onayıyla `pi/insan-tespiti/kur.sh` çalıştır.
    - Açılış modu kontrolü sonucu not edilir. `raspi-config nonint do_boot_behaviour B4` çalıştıysa Trixie/labwc'de autologin'i doğru ayarlayıp ayarlamadığı kontrol edilir.
    - `kamera-kayit`'in disable edildiği ve dosyalarının durduğu, `enable-linger` ve `systemctl --user is-enabled` kontrol edilir.
    - `kur.sh` ikinci kez çalıştırılır ve tekrar çalıştırılabilir olduğu doğrulanır.
  - [x] 12.2 (Pi, elle) Kabul adımı 1: Deploy edilir ve testler geçer. Deploy çıktısında "servis eski kodla çalışıyor" hatırlatmasının çıktığı görülür.
  - [x] 12.3 (Pi, elle) Kabul adımı 2: Pi yeniden başlatılır. Servis kendiliğinden başlar; pencere ve overlay HDMI ekranda görünür. `journalctl --user -u insan-tespiti` özet satırları kontrol edilir.
  - [x] 12.4 (Pi, elle) Kabul adımı 3: `systemctl --user stop insan-tespiti` yapılır, ardından program elle ~60 s çalıştırılır (`.venv/bin/python -m vision.insan_tespiti --ayar config/tespit/pi.yaml`).
  - [x] 12.5 (Pi, elle) Kabul adımı 4: Kadrajdaki kişinin tespit edildiği ekranda (kutu, `cx, cy, conf`, sağ üst liste ve FPS) ve JSONL'de görülür.
  - [x] 12.6 (Pi, elle) Kabul adımı 5: Parça ve `pts.txt` dosyaları oluşur. pts aralıklarından kare kaybı oranı hesaplanır.
    - `buffer_count` için bu ölçüme göre bir değer seçilir. Değer değişirse `config/tespit/pi.yaml` güncellenir.
    - Bir JSONL kare satırı pts üzerinden `pts.txt` satırı ve parça dosyasıyla elle eşleştirilir.
  - [x] 12.7 (Pi, elle) `mkv_yap.sh` ve `videolari_al.sh`'ın (PR #9, Pi'deki kopyaları) yeni oturumla çalıştığı denenir.
  - [x] 12.8 (Pi, elle) Kabul adımı 6: FPS, aşama gecikmeleri (medyan/p95), CPU yükü, sıcaklık, `throttled` ve `dmesg` WARN (ör. `hailo_vdma_buffer_map`) kaydedilir. Overlay maliyeti ve kayıtlı/kayıtsız (`--kayitsiz`) FPS farkı not edilir.
  - [x] 12.9 (Pi, elle) Kabul adımı 7, hata durumları:
    - HDMI takılı değilken açılış: program penceresiz devam etmeli.
    - Kamera meşgul hatası: servis çalışırken ikinci bir örnek başlatılır, çıkış kodu 4 ve mesaj kontrol edilir.
    - Servisin 2–5 kodlarında yeniden başlatma döngüsüne girmediği görülür.
    - Qt penceresi açılırken çökme olursa servisin yeniden başladığı ve `ekran: kapali` geçici çözümü not edilir.
    - Disk eşiği davranışı (kayıt durur, tespit sürer) gerçek diski doldurmadan, `--ayarla kayit.<en az boş alan anahtarı>=<mevcut boştan büyük>` ile denenir.
  - [x] 12.10 (Pi, elle) Kabul adımı 8: Spec "Varsayımlar" bölümündeki doğrulama maddeleri tek tek işaretlenir ve Vision commit SHA'sı yazılır. Bu bir mAP ölçümü değildir.
  - [x] 12.11 Sonuçları `implementation/kabul-testi.md` dosyasına yaz: ölçüm tabloları, komutlar, kare kaybı oranı, seçilen `buffer_count`, sorunlar ve Vision commit SHA'sı.
  - [x] 12.12 Ayar değişikliği yapıldıysa yalnızca ilgili testleri çalıştır (`tests/test_tespit_ayarlari.py`).
  - [x] 12.13 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add agent-os/specs/2026-12-05-m00-pi-deploy/implementation/kabul-testi.md agent-os/specs/2026-12-05-m00-pi-deploy/tasks.md`; değiştiyse `config/tespit/pi.yaml` de eklenir.
    - Mesaj: `2026-12-05-m00-pi-deploy: Görev grubu 12 — servis kurulumu ve Pi kabul testi`

**Kabul Kriterleri:**
- Servis açılışta kendiliğinden başlar; pencere ve overlay görünür, ham kayıt oluşur.
- Kabul testinin 8 adımı da `implementation/kabul-testi.md`'de sonuçlarıyla yazılıdır.
- Kare kaybı oranı ölçülmüş ve `buffer_count` gerekçesiyle seçilmiştir.

### Dokümantasyon ve son kontrol

#### Görev Grubu 13: Sonuçların, kararların ve sorunların spec klasörüne yazılması, son kontrol [Laptop]
**Bağımlılık:** Görev Grupları 1–12

- [ ] 13.0 Spec dokümantasyonunu koda yetiştir ve son kontrolü yap
  - [ ] 13.1 `implementation/` altına uygulama notu yaz (ör. `implementation/uygulama-notlari.md`):
    - Her görev grubunda verilen kararlar ve gerekçeleri: dosya/modül adları, çıkış kodu numaraları, ekran kararının yeri, parça numarası başlangıcı, seçilen `buffer_count`, lores biçimi.
    - Karşılaşılan sorunlar ve çözümleri.
    - Test sayıları ve CI sonucu.
  - [ ] 13.2 `pi-dogrulama.md` ve `kabul-testi.md`'ye spec'ten bağlantı ver. "Pi'de doğrulanacak" maddelerinin sonuçlarını özetle. Doğrulananları "doğrulandı (tarih, commit)", doğrulanamayanları açık nokta olarak işaretle.
    - Ortak spec'e ait varsayımlar (piksel kuralı, JSONL alanları, zaman damgası) varsayım olarak kalır; bu notlarda kesinleşmiş gibi yazılmaz.
  - [ ] 13.3 Spec'teki öneri adlar uygulamada değiştiyse `spec.md`'yi güncelle (ör. `pi-test.txt`, modül adları, `config/tespit/pi.yaml`). Kapsam değişikliği yapılmaz.
  - [ ] 13.4 Açık kalan noktaları listele:
    - Apt paketlerinin kural 4 kapsamında `VERSIONS.md` / `docs/02` / `tech-stack.md`'ye yazılması (repo sorumlusu kararı).
    - PR #9 ve Hailo sürüm PR'larıyla merge sırası; PR #9 README'sindeki masaüstü önerisinin sonra merge edilen PR'da düzeltilmesi.
    - m10 bağlandığında 2304x1296 ↔ 1920x1080 ölçek dönüşümü.
    - Ortak spec'ler (madde 3, 4, 5) yazılınca bu spec'in güncellenmesi.
  - [ ] 13.5 Tam proje kontrolünü çalıştır: `.venv/bin/ruff format . && .venv/bin/ruff check . && .venv/bin/pytest -q`. Bütün testlerin geçtiği, duman testinin laptopta `skip` olduğu ve repoda `*.hef`, `*.mjpeg`, `*.jsonl` ya da log dosyası bulunmadığı (`git status`) kontrol edilir.
  - [ ] 13.6 Commit:
    - `git add agent-os/specs/2026-12-05-m00-pi-deploy/implementation/uygulama-notlari.md agent-os/specs/2026-12-05-m00-pi-deploy/tasks.md`; değiştiyse `agent-os/specs/2026-12-05-m00-pi-deploy/spec.md` de eklenir.
    - Mesaj: `2026-12-05-m00-pi-deploy: Görev grubu 13 — uygulama notları ve son kontrol`
  - [ ] 13.7 PR için kullanıcıya hatırlat: başlık `[M00] Pi deploy aracı ve Hailo ile insan tespiti`. CI `ci (3.12)` ve `ci (3.13)` yeşil olmalı ve en az 1 onay gerekir. Uyumlu bir sürüm SITL/uçuşta kullanılacaksa `tez-*` tag'i kullanıcı tarafından açılır; araç otomatik açmaz. Push ve PR açma kullanıcı isteyince yapılır.

**Kabul Kriterleri:**
- Kararlar, gerekçeler, test sonuçları ve sorunlar spec klasöründe yazılıdır; doküman koddan geri kalmamıştır.
- Tam proje kontrolü geçer.
- Açık noktalar ve repo sorumlusunun kararına kalanlar açıkça listelenmiştir.

---

## Yürütme Sırası

1. Görev Grubu 1 — Deploy aracı: Pi tarafı [Laptop/CI]
2. Görev Grubu 2 — Deploy aracı: laptop komutu [Laptop/CI]
3. Görev Grubu 3 — Ayarlar ve HEF doğrulaması [Laptop/CI] (1–2 ile paralel olabilir)
4. Görev Grubu 4 — Letterbox, NMS, koordinat dönüşümü [Laptop/CI] (paralel olabilir)
5. Görev Grubu 5 — JSONL tespit kaydı ve özet [Laptop/CI]
6. Görev Grubu 6 — Ham kayıt yazıcısı [Laptop/CI]
7. Görev Grubu 7 — Overlay ve ekran kararı [Laptop/CI]
8. Görev Grubu 8 — Donanım katmanı, ana program, duman testi [Laptop/CI; duman testi Pi]
9. Görev Grubu 9 — Servis, `kur.sh`, `.gitignore`, README [Laptop/CI]
10. Görev Grubu 10 — Test boşluk analizi [Laptop/CI]
11. *(Kullanıcı onayıyla push)*
12. Görev Grubu 11 — Pi'de deploy ve donanım doğrulamaları [Pi, elle]
13. Görev Grubu 12 — Servis kurulumu ve kabul testi [Pi, elle]
14. Görev Grubu 13 — Dokümantasyon ve son kontrol [Laptop]
