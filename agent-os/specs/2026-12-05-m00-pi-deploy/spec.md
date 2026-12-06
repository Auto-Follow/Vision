# Specification: m00 — Pi deploy aracı ve Hailo ile insan tespiti (önizleme, ham kayıt, açılışta başlama)

## Goal
Laptoptan tek komutla istenen Vision commit'ini Raspberry Pi 5'e kuran ve Pi'de testleri çalıştıran bir deploy aracı yazmak. Pi'de açılışta kendiliğinden başlayan bir program yazmak: Camera Module 3 görüntüsünde Hailo-8 + YOLOv8s ile yalnızca insanları tespit eder, HDMI ekranda kutulu önizleme gösterir, tespitleri JSON Lines'a yazar ve aynı kameradan `kamera-kayit` biçiminde ham kayıt alır.

## User Stories
- Vision geliştiricisi olarak laptoptan istediğim branch, commit veya `tez-*` tag'ini tek komutla Pi'ye kurmak ve Pi'deki test sonucunu görmek istiyorum. Böylece Pi'de hangi kodun çalıştığı her zaman bellidir.
- Ekip üyesi olarak Pi açıldığında ekranda insanların kutu ve `cx, cy, conf` ile işaretlendiğini görmek, aynı anda ham video kaydının alındığından emin olmak istiyorum. Böylece sahada ayrı bir kayıt servisine gerek kalmaz.
- Veri seti hazırlayan ekip üyesi (Aşama 8) olarak her tespit satırını ham kayıttaki parça dosyası ve kareyle birebir eşleştirebilmek istiyorum.

## Specific Requirements

**1. Deploy aracı: laptop tarafı**
- Yer: `pi/deploy/`, yalnızca standart kütüphane, Python 3.12 ve 3.13 uyumlu. Önerilen dosyalar: `deploy.py` (laptop komutu) ve `pi_tarafi.py` (Pi'de çalışan adımlar). Çalıştırma: `python3 pi/deploy/deploy.py [ref] [--host dronepi.local]`. Adlar öneridir.
- `ref` branch, commit veya `tez-*` tag olabilir; verilmezse laptoptaki mevcut HEAD kullanılır. Laptopta tam SHA'ya çözülür.
- Aşağıdaki durumlarda Pi'ye hiçbir şey yapılmadan, duruma özgü sıfır olmayan bir kodla durulur:
  - Laptop çalışma ağacı kirli (`git status --porcelain`, izlenmeyen dosyalar dahil).
  - `git fetch origin --tags` sonrasında SHA'ya hiçbir `origin/*` branch'inden veya origin'deki bir tag'den erişilemiyor.
- Pi'ye bağlantı: `ssh -o BatchMode=yes -o ConnectTimeout=<sn> <host>`. Kullanıcı adı koda yazılmaz; ssh ayarından ya da varsayılandan gelir.
- `pi_tarafi.py`'nin içeriği SSH stdin'i üzerinden Pi'nin sistem Python'una (`python3 - <argümanlar>`) verilir; argümanlar `shlex.quote` ile geçirilir. Gerekçe:
  - Pi'de çalışan adımlar laptoptaki aracın sürümüyle aynı olur; eski bir commit deploy edilse bile.
  - Pi'de önceden araç dosyası gerekmez.
  - Adımlar Python olduğu için CI'da test edilebilir.
- Pi çıktısı terminale canlı aktarılır. Uzak çıkış kodu aracın çıkış kodu olur; SSH hatası ayrı bir kod alır. Çıkış kodları tablosu README'ye yazılır.
- Araç Pi'deki tespit servisinin durumunu yalnızca okur (`systemctl --user is-active`). Servis çalışıyorsa "servis eski kodla çalışıyor, yeni kod için yeniden başlatın" hatırlatmasını basar. Servisi başlatmaz, durdurmaz.

**2. Deploy aracı: Pi tarafı (klon, ortam, test, log)**
- Klon yolu `$HOME/Desktop/Projects/Auto-Follow/Vision`. Yoksa `git clone https://github.com/Auto-Follow/Vision.git` yapılır; adres argümanla değiştirilebilir. Klasör varsa ama git deposu değilse ya da origin'i farklıysa araç durur.
- Pi çalışma ağacında değişmiş izlenen dosya veya ignore edilmeyen izlenmeyen dosya varsa durur, hiçbir şeyin üzerine yazmaz.
- `git fetch --tags origin` yapılır; commit Pi'de bulunamazsa durur (örnek: squash merge'den sonra silinmiş branch). Bulunursa `git checkout --detach <SHA>` yapılır. Gerekçe: Pi her zaman tam bir SHA'da olur ve yerel branch ayrışması oluşmaz.
- venv yoksa `python3 -m venv --system-site-packages .venv` ile oluşturulur.
- `requirements/` altındaki tüm dosyaların birleşik sha256'sı, `.venv` içinde saklanan son başarılı değerle karşılaştırılır:
  - Aynıysa pip atlanır.
  - Farklıysa `pip install -r requirements/pi-test.txt` yapılır. Bu yeni bir dosyadır (ad öneri): `-r pi.txt` + `pytest==9.1.1`.
  - Uygulamada: `requirements/pi-test.txt` eklendi. Bu dosyadan önceki commit'ler deploy aracıyla kurulamaz, pip adımı 18 koduyla durur.
  - Hash venv içinde durduğu için venv silinirse kurulum kendiliğinden tekrarlanır.
- Her deploy'da `pip install -e . --no-deps` yapılır. Ardından venv Python'uyla import kontrolü yapılır: numpy `2.4.6`, cv2 `5.0.0`, `picamera2` ve `hailo_platform` import edilebilmeli. Kontrol başarısızsa araç durur.
- Her deploy'da `.venv/bin/python -m pytest -q` çalışır; passed/failed/skipped sayıları ayrıştırılır. FAIL'de geri alma yapılmaz: Pi yeni commit'te kalır, çıkış kodu sıfır değildir.
- Log: `$HOME/auto-follow-kayitlar/deploy.log`, yalnızca sona eklenir. Pi'ye ulaşılan her deneme bir satırdır; durma da dahil.
  - Biçim tek satır `anahtar=deger`.
  - Alanlar: sıra no (son satır + 1, dört hane), Pi saati, SHA, ref, `req=degisti|ayni|kurulamadi`, pytest özeti, Python sürümü, `sonuc=TAMAM|FAIL|DURDU:<sebep>`.
- Pi tarafı servise, kameraya, model dosyasına ve tespit programına dokunmaz; model indirmez.

**3. Model, HEF doğrulaması ve ayarlar**
- Ayarlar repodaki bir YAML dosyasındadır (öneri `config/tespit/pi.yaml`, `src/` dışında). Bölümler:
  - `model`: seçili ad ve `modeller` sözlüğü (yolov8s ve yolov8n için yol, sha256, indirme adresi).
  - `tespit`: sınıf 0, eşik 0.4, JSONL klasörü.
  - `kamera`: ana akış 1920x1080, çıkarım akışı 640x360, 30 FPS, sensör modu 2304x1296, lens 0, tampon sayısı.
    - Uygulamada `dondur_180` eklendi (`6c822fb`): kamera ters takılıysa görüntüyü 180° döndürür; varsayılan `false`.
    - Masadaki test düzeneğinde kamera ters takılı; elle testlerde `--ayarla kamera.dondur_180=true` kullanıldı.
  - `kayit`: etkin, kök `~/kayitlar`, kalite 75, parça 60 s, en az boş alan 500 MB, durum aralığı 30 s.
  - `ekran`: otomatik/açık/kapalı, Wayland bekleme süresi, soket adı, pencere ve overlay boyutu.
- Varsayılan model Model Zoo v2.18.0 Hailo-8 `yolov8s.hef` (sha256 `69540ff8…c17ec43b`). `--model yolov8n` ile yolov8n seçilir (sha256 `eebaf6e4…751917`).
  - YAML ve README'de "geçici/deneme, madde 7 kararı değil" notu yazılır.
  - `/usr/share/hailo-models/` altındaki dosyalar kullanılmaz.
- Yükleme `yaml.safe_load` ile yapılır, `~` genişletilir. Değerler frozen dataclass'ta tutulur (m10 deseni).
- Eksik anahtar, yanlış tip veya bilinmeyen anahtar hangi alanın hatalı olduğunu söyleyen bir `ValueError` üretir.
- Komut satırı:
  - `--ayar <yol>`.
  - Sık kullanılan değerler için kısa bayraklar: `--model`, `--hef`, `--sha256`, `--esik`, `--ekran`, `--kayit/--kayitsiz`.
  - Her anahtar için genel `--ayarla bolum.anahtar=deger`; bu da aynı doğrulamadan geçer. Gerekçe: bütün ayarlar komut satırından değişebilir, argparse tanımları tekrarlanmaz.
- Başlangıçta HEF'in sha256'sı akışla hesaplanır. Dosya yoksa ya da sha256 tutmuyorsa program ayrı bir çıkış koduyla durur. Mesajda şunlar yazar:
  - yol, beklenen ve bulunan sha256
  - indirme adresi: `https://hailo-model-zoo.s3.eu-west-2.amazonaws.com/ModelZoo/Compiled/v2.18.0/hailo8/<model>.hef`
  - örnek `wget` ve `sha256sum` komutları
- `--hef` ile listede olmayan bir dosya verilirse `--sha256` de verilmek zorundadır.
- Etkin ayarların tamamı JSONL başlığına ve `kayit.log`'un `BASLA` satırına yazılır.

**4. Kamera: tek picamera2 örneği, iki akış**
- Tek `Picamera2` örneği ve `create_video_configuration` kullanılır:
  - Ana akış 1920x1080 YUV420: kayıt ve önizleme.
  - lores akışı 640x360: çıkarım.
  - İki akış aynı request'ten gelir, yani aynı kare ve aynı görüş alanıdır. Gerekçe: kamerayı aynı anda tek süreç açabilir. Küçültmeyi ISP yapar, CPU'da 1920x1080 küçültme olmaz. 640x360'tan 640x640 letterbox yalnızca dolgudur.
- Tam görüş açısı için sensör `output_size` 2304x1296 istenir. Çalışma anında sensör modu ve `ScalerCrop` loglanır. Kod istenen değerleri değil, `camera_configuration()`'dan okunan gerçek boyutları kullanır (hizalama boyutu değiştirebilir).
- Kontroller: `FrameDurationLimits` 33333 µs (30 FPS), `AfMode` manuel, `LensPosition` 0 (sonsuz).
- Kanal sırası: model RGB bekler. picamera2'de `"BGR888"` biçimi bellekte R,G,B sırasını, `"RGB888"` ise B,G,R sırasını verir (kaynak kodda okundu).
  - Bu yüzden lores `"BGR888"` istenir.
  - Pi 5'te lores RGB desteklenmezse YUV420 alınır ve `cv2.cvtColor` ile çevrilir.
  - m02 örneği `"RGB888"` kullanmıştı; kanallar ters verilmiş olabilir. Pi'de doğrulanır.
  - **Doğrulandı (2026-12-05/06):**
    - Pi 5 lores'ta `BGR888`'i kabul ediyor; bellekte R,G,B sırası var.
    - m02'nin `RGB888`'i modele ters kanal veriyordu.
    - Aynı karelerde kişi skoru medyanı doğru sırada 0.906, ters sırada 0.872 (`implementation/pi-dogrulama.md`).
- Ana döngü `capture_request()` ile request'i alır, lores dizisini kopyalar ve request'i hemen bırakır; çıkarım bundan sonra yapılır. Gerekçe: request tutulursa tampon havuzu boşalır ve kayıt kare kaçırır.
- `buffer_count` ayardan okunur (başlangıç önerisi 8). Kesin değer kabul testinde, `pts.txt` aralıklarından ölçülen kare kaybına göre seçilir.
  - **Seçilen: 8.** Kabul testinde 8 ve 4 ile kare kaybı 0 ölçüldü; 8, yavaş diskteki takılmalara pay bırakır.
  - picamera2 `queue=False` gecikmeyi ~7 ms azaltıyor (medyan 43 → 36 ms); uygulanmadı, m10'da değerlendirilir (`implementation/kabul-testi.md`).
- Kodlayıcı her kareyi picamera2'nin kendi iş parçacığında alır. Tespit döngüsü kare atlayabilir; kayıt atlamamalıdır.
- Kamera başka bir süreçte açıksa program açık bir mesajla ve kendi çıkış koduyla durur. Mesaj olası sahipleri (`kamera-kayit`, tespit servisi) ve durdurma komutunu söyler. Program servisi kendisi durdurmaz.

**5. Ön işleme, çıkarım ve çıktı ayrıştırma**
- Letterbox (saf fonksiyon):
  - Ölçek `min(640/w, 640/h)`; gerekirse `cv2.resize` yapılır.
  - Dolgu ortalanır; dolgu değeri 114'tür ve ayardan değiştirilebilir.
  - Çıktı UINT8 NHWC 640x640x3 dizi ve parametreler (ölçek, dolgu x/y). 640x360 girişte ölçek 1, üst ve alt dolgu 140 px'tir.
- Çıkarım m02'deki sırayla yapılır: `VDevice`, HEF, `InferVStreams`. Bunlar döngü boyunca bir kez açık kalır. Çıkarım eşzamanlıdır, kare başına bir `infer`. Giriş ve çıkış adları HEF'ten okunur; tek çıkış beklenir, değilse açık hata verilir.
- Ayrıştırma (saf fonksiyon):
  - Girdi "HAILO NMS BY CLASS" çıktısıdır: 80 sınıf, her biri (N, 5) = `y_min, x_min, y_max, x_max, skor`, 640x640'a göre normalize.
  - Yapı beklenenden farklıysa açık hata verilir.
  - Yalnızca sınıf 0 alınır ve `skor ≥ eşik` olanlar tutulur. Kare başına kutu sınırı yoktur (HEF en çok 100 verir).
- Geri dönüşüm (saf fonksiyon):
  - Zincir: normalize → 640 px → dolgu çıkarılır, ölçeğe bölünür → lores pikseli → ana akış/lores oranıyla çarpılır → 1920x1080 kayıt pikseli.
  - Kutular görüntü sınırına kırpılır; alanı sıfır olan kutular atılır.
  - Çıktı: `x1, y1, x2, y2, cx, cy, conf`, conf'a göre azalan sırada.
- HEF'in içindeki NMS eşikleri (skor/IoU) `hailortcli parse-hef` ile okunup notlara yazılır. 0.4 eşiği bunların üstüne uygulanır.
  - Okunan değerler (yolov8s): skor 0.200, IoU 0.70; sınıf başına en çok 100 kutu.
- Aşama süreleri `time.perf_counter_ns` ile ölçülür: kare alma, ön işleme, çıkarım, son işleme. Overlay süresi ayrıca ölçülür.

**6. Ekran: önizleme ve overlay**
- Pencereyi picamera2 `Preview.QTGL` ile açar; pencere ana akışı gösterir. Overlay `set_overlay(RGBA dizi)` ile verilir. Kodlayıcı ham ana akışı aldığı için overlay kayda girmez.
  - Uygulamada (`c7b4116`): Pi'de `qtwayland5` kurulu değil ve Qt `wayland` eklentisini bulamayınca süreç abort ediyordu.
  - Program pencere açarken `QT_QPA_PLATFORM=xcb` ve `DISPLAY=:0` ayarlar (labwc'nin XWayland'ı); kullanıcının verdiği değer korunur.
  - Kullanıcı kararı: `qtwayland5` kurulmaz.
- Overlay çizimi saf bir fonksiyondur, OpenCV headless ile çizilir ve CI'da test edilir:
  - Şeffaf RGBA katman, ayarlı boyutta (öneri 960x540); koordinatlar bu boyuta ölçeklenir.
  - Her insan için kutu ve kutunun altında `cx, cy, conf`. Koordinatlar 1920x1080 kayıt pikseli cinsindendir.
  - Sağ üstte FPS ve bütün tespitlerin listesi; satır sınırı aşılırsa "+N" yazılır.
  - Metin okunur olsun diye koyu kenarlı çizilir.
- `ekran: otomatik` modunda:
  - `WAYLAND_DISPLAY` tanımlı değilse `$XDG_RUNTIME_DIR/<soket>` (varsayılan `wayland-0`) ayarlı süre boyunca beklenir (öneri 30 s).
  - Soket bulunursa ortam değişkeni program içinde ayarlanır ve pencere açılır.
  - Bulunamazsa program `Preview.NULL` ile penceresiz devam eder.
  - Pi'de gözlenen (kabul testi 12.9): HDMI takılı değilken de labwc sanal bir çıkışla (`NOOP-1`) başlar ve soketi oluşturur. Program pencereyi bu çıkışa açar; tespit ve kayıt sürer.
- `ekran: acik` modunda pencere açılamazsa hata verilir. `ekran: kapali` modunda hiç pencere açılmaz. Karar fonksiyonu saf olarak yazılır ve sahte soketle test edilir.
- Gerekçe: systemd kullanıcı servisi masaüstü oturumunun ortam değişkenlerini almaz. Soketi doğrudan aramak, labwc'nin ortamı systemd'ye aktarmasına bağımlı kalmayı önler.
- Qt penceresi açılırken süreç çökerse (Qt eklentisi yoksa vb.) servis yeniden başlar. Bu durumda geçici çözüm `ekran: kapali`dır. Pi'de doğrulanır.
  - **Doğrulandı (2026-12-06):** `SIGSEGV` ile öldürülen servis 3 s sonra yeniden başladı.
  - Geçici çözüm README'de: `systemctl --user edit insan-tespiti` ile `--ekran kapali`. Pi'deki klonun `pi.yaml`'i değiştirilmez.
- Overlay güncelleme sıklığı ayardan okunur (varsayılan: işlenen her kare). Maliyeti kabul testinde ölçülür.

**7. Tespit kaydı (JSON Lines) ve ham kayıtla eşleştirme**
- Dosya `<tespit klasörü>/<oturum_adı>.jsonl`; klasörün varsayılanı `~/auto-follow-kayitlar/tespit/`. Oturum adı ham kayıt klasörünün adıyla aynıdır (`oturum_NNNN_<tarih>`). Gerekçe: iki kök kullanıcının kararıyla ayrı kalır; eşleşme adla kurulur.
- Satır türleri (`tur` alanı):
  - `baslik`: program sürümü, Vision commit SHA'sı (bulunamazsa "bilinmiyor"), Python sürümü, model adı/yolu/sha256, etkin ayarlar, kamera yapılandırması ve `ScalerCrop`, oturum klasörü yolu, başlangıç duvar saati.
  - `kayit`: olay satırları. Kayıt başladı (pts sıfırı = ilk kayıt karesinin mutlak sensör zamanı), parça açıldı (parça no, ilk karenin pts'i), kayıt durdu (sebep).
  - `kare`: her işlenen kare için bir satır (aşağıda).
  - `bitis`: durma sebebi, kare sayısı.
- `kare` satırının alanları:
  - `kare_no`: işlenen kare sayacı.
  - `sensor_ts_ns`: libcamera `SensorTimestamp`.
  - `duvar_saati`.
  - `sureler_ms`: `kare_alma`, `on_isleme`, `cikarim`, `son_isleme`.
  - `insanlar`: `[{x1, y1, x2, y2, cx, cy, conf}]`; piksel değerleri 1 ondalık, conf 3 ondalık. Liste boşsa da yazılır.
- Eşleştirme:
  - Bir kayıt karesinin pts'i (ms) = (`sensor_ts_ns` // 1000 − pts sıfırı // 1000) / 1000. Bu değerle `pts.txt`'deki satır birebir bulunur.
    - İki zaman kodlayıcının yaptığı gibi önce µs'ye kesilir (`vision.ham_kayit.kare_pts_us`, `vision.tespit_kaydi.pts_ms`).
    - İlk yazılan `(sensor_ts_ns − pts sıfırı) / 1e6` formülü son hanede kayabiliyordu; Grup 10'da düzeltildi.
    - Pi'de doğrulandı: 1918 kare satırının 1917'si birebir bulundu. Bulunmayan, kayıttan önceki karedir (pts negatif).
  - Parça olaylarından o karenin hangi parça dosyasında ve parçanın kaçıncı karesi olduğu çıkarılır.
  - Duvar saati yalnızca bilgi içindir; Pi'de saat pili yok.
- Satırlar tamponlu yazılır, saniyede bir `flush` edilir; güç kesilirse en çok ~1 s kaybolur.
  - Uygulamada (`e564290`): satırlar bellekte birikir ve saniyede bir ayrı bir yazıcı iş parçacığına verilir. `write` + `flush` + `os.fsync` orada yapılır.
  - Gerekçe: Pi'nin kök dosya sistemi USB flash bellekte ve ana döngüdeki `fsync` 100–760 ms sürüp tespit döngüsünü takıyordu.
  - Yazıcıdaki hata sonraki çağrıda ana iş parçacığında yükselir.
- Saniyede bir terminale ve journal'a özet yazılır: FPS, kişi sayısı, aşama gecikmelerinin medyan/p95 değeri (son 1 s). Özet saf bir yardımcıyla hesaplanır.
- Bu biçim deneme biçimidir, ICD değildir (madde 5).

**8. Ham kamera kaydı (kamera-kayit biçiminde)**
- Kodlayıcı picamera2 `JpegEncoder(q=75)`'tir (simplejpeg, çok iş parçacıklı) ve ana akışı YUV420 olarak doğrudan kodlar. Gerekçe (picamera2 0.3.39 kaynağından okundu, Pi'de doğrulandı 2026-12-05):
  - Pi 5'te donanım kodlayıcı yok.
  - `MJPEGEncoder` Pi 5'te yazılım tabanlı `LibavMjpegEncoder`'a eşlenir ve kaliteyi qp ile ayarlar.
  - `JpegEncoder`'ın 1–100 kalite ölçeği `rpicam-vid --quality 75` ile aynıdır.
- Çıktıyı kendi parçalayan sınıfımız yazar: saf bir yazıcı (öneri `ParcaliMjpegYazici`) ve picamera2 `Output`'tan türeyen ince bir bağdaştırıcı.
  - Her kare bağımsız bir JPEG'dir ve etkin parçaya eklenir.
  - Kodlayıcı zaman damgasına göre 60 s dolunca, kare sınırında yeni bir `parca_NNNN.mjpeg` açılır.
  - Uygulamada (`e564290`): olay kuyruğu dosya kilidinden ayrı, kısa tutulan bir kilitle korunur.
  - Gerekçe: kodlayıcı iş parçacığı yavaş diske yazarken ana döngü kilidi 70–280 ms bekliyordu; artık beklemiyor.
- `pts.txt`: oturum boyunca tek dosya; ilk satır `# timecode format v2`, sonra kare başına ms (3 ondalık). Bu, rpicam-vid ile aynı biçimdir ve mevcut `mkv_yap.sh` ile uyumludur.
- Gerekçe (picamera2 `SplittableOutput` yerine kendi sınıfımız): `SplittableOutput` bölmeyi ayrı iş parçacığından bloklayan bir çağrıyla yapar ve pts dosyasını çıktı başına tutar. Kendi sınıfımız tek bir pts dosyası tutar ve mantığı CI'da test edilir.
- Oturum klasörü `~/kayitlar/oturum_NNNN_<YYYYmmdd_HHMMSS>`; NNNN en büyük mevcut numara + 1. Numaralama ve ad biçimi `kamera_kayit.sh` ile aynıdır, eski oturumların sırası sürer. Parça numaralamasının başlangıcı eski bir oturumdan kontrol edilip aynı yapılır. Eski oturumlar `parca_0000` ile başlıyor; `ILK_PARCA_NO = 0`.
- Oturum klasöründeki `kayit.log` satırları aynı biçimdedir:
  - `BASLA` (ayarlar), `DURDUR` (sebep), `BITTI`.
  - Her 30 s'de bir `DURUM parca= toplam=MB bos=MB temp= throttled=`; ek olarak `fps=`.
  - Sıcaklık ve throttled `vcgencmd` ile okunur; komut yoksa `yok` yazılır.
- Disk:
  - Boş alan her 5 s'de bir kontrol edilir.
  - 500 MB'ın altına inince kayıt düzgünce durur (kodlayıcı durur, dosyalar kapanır); tespit ve JSONL devam eder.
  - Başlangıçta boş alan zaten eşiğin altındaysa kayıt başlamaz, uyarı yazılır, tespit çalışır.
- Kapanışta (sinyal veya disk) parça ve pts dosyaları `flush` + `os.fsync` edilir. Kutulu görüntü hiçbir zaman kaydedilmez. Elle denemeler için `kayit.etkin: false` ile kayıt kapatılabilir.

**9. Çıkış kodları, sinyaller ve açılışta otomatik başlama**
- Çıkış kodları:
  - 0: normal durma
  - 1: çalışma hatası (servis yeniden başlatır)
  - 2: ayar veya argüman hatası
  - 3: HEF yok ya da sha256 tutmuyor
  - 4: kamera meşgul
  - 5: Hailo cihazı yok ya da meşgul

  Mesajlar Türkçedir ve ne yapılması gerektiğini söyler. Boş `except` yazılmaz; istisnalar `logging` ile loglanır.
- SIGINT ve SIGTERM'de kapanış sırası: kodlayıcı, dosyalar, önizleme, kamera, Hailo. Sonunda `bitis` satırı yazılır.
- Servis systemd **kullanıcı** servisidir (öneri `pi/insan-tespiti/insan-tespiti.service`, `~/.config/systemd/user/` altına kurulur). `loginctl enable-linger` sayesinde açılışta oturumdan bağımsız başlar. Unit ayarları:
  - `ExecStart=%h/Desktop/Projects/Auto-Follow/Vision/.venv/bin/python -m vision.insan_tespiti --ayar <config yolu>`; `WorkingDirectory` repo klasörü.
  - `KillSignal=SIGINT`, `TimeoutStopSec=15`, `Restart=on-failure`, `RestartSec=3`, `StartLimitIntervalSec=0`.
  - `RestartPreventExitStatus=2 3 4 5`: yeniden başlatmanın düzeltemeyeceği hatalarda döngüye girmemesi için.
  - `WantedBy=default.target`.
  - `Nice=-5` kullanıcı servisinde verilemez, bu yüzden kaldırılır.
- Gerekçe (labwc autostart yerine): yeniden başlatma, SIGINT ile durdurma, journal ve `systemctl --user start/stop` ile elle kontrol yalnızca systemd'de var. Servis masaüstü kapalıyken de başlar; pencere için gereken soketi madde 6'daki bekleme bulur. System servisine göre avantajı: kullanıcı oturumunun soketine doğal erişim ve `sudo`suz kontrol.
- Kurulum script'i (öneri `pi/insan-tespiti/kur.sh`): kullanıcı olarak çalışır, gerekeni `sudo` ile yapar, tekrar çalıştırılabilir. Sırasıyla:
  1. Açılış modunu kontrol eder: `systemctl get-default` = `graphical.target` ve lightdm autologin. Değilse `raspi-config nonint do_boot_behaviour B4` çalıştırır.
  2. `kamera-kayit.service` varsa `sudo systemctl disable --now` yapar; dosyaları silmez.
  3. `enable-linger`.
  4. Unit dosyasını kopyalar, `daemon-reload` ve `enable` yapar, başlatma komutunu basar.

  Pi'de (2026-12-06):
  - İki kez çalıştırıldı, tekrar çalıştırılabilir.
  - Pi zaten masaüstü ve otomatik oturumdaydı; adım 1'deki B4 komutu çalışmadı ve denenmedi.
  - Log komutu `journalctl --user-unit insan-tespiti`: Raspberry Pi OS'ta journal kalıcı değil, `journalctl --user -u` dosya bulamıyor.

  Eski servise geri dönüş komutları README'ye yazılır.
- Deploy aracı ve pytest servise dokunmaz. Deploy'dan sonra servis eski kodla çalışmayı sürdürür; yeniden başlatma elle yapılır.
- Ekranlı açılış kararı, PR #9 README'sindeki "uçuştan önce masaüstünü açılışta kapat" önerisinin yerine geçer. Bu README'de açıkça yazılır: masaüstü kapatılırsa program penceresiz çalışır.

**10. Kod yerleşimi, testler ve kabul testi**
- Saf modüller `src/vision/` altındadır (öneri: `letterbox.py`, `yolo_nms.py`, `tespit_ayarlari.py`, `tespit_kaydi.py`, `ham_kayit.py`, `overlay.py`). Yalnızca standart kütüphane, NumPy, OpenCV ve PyYAML kullanırlar.
- Donanım katmanı tek modüldedir (öneri `pi_donanim.py`). `picamera2`, `libcamera` ve `hailo_platform` yalnızca fonksiyon ya da sınıf içinde import edilir, bu yüzden modül CI'da import edilebilir. Tip ipuçlarında `Any` veya `TYPE_CHECKING` kullanılır.
- Ana program (öneri `insan_tespiti.py`, `python -m` ile çalışır) kamerayı ve modeli bir `Protocol` arayüzü üzerinden alır.
- CI testleri (pytest, 3.12 ve 3.13, donanımsız):
  - Letterbox gidiş-dönüş: 640x360, 1920x1080 ve tek sayılı dolgu.
  - NMS ayrıştırma (sentetik çıktı): sınıf süzgeci, eşik sınırı, boş çıktı, bozuk yapı.
  - Ayar doğrulama ve komut satırı override'ı.
  - sha256 doğrulaması ve hata mesajında indirme adresinin bulunması.
  - JSONL satır biçimi ve özet istatistikleri.
  - Oturum numaralama.
  - Parçalı yazıcı (`tmp_path`): 60 s'de bölme, pts biçimi, disk eşiği.
  - Overlay: çıktı şekli, alfa kanalı, kutu pikselleri.
  - Ekran kararı (sahte soketle).
  - Sahte kamera ve sahte modelle kısa ana döngü: JSONL içeriği ve çıkış kodları.
  - Deploy aracı (sahte komut çalıştırıcıyla): durma kuralları, log satırı ve sıra no, requirements hash'i, pytest özetinin ayrıştırılması.
- `pi/deploy/` testleri `tests/` altında durur; pyproject'teki pytest ayarına `pythonpath = ["pi/deploy"]` eklenir.
- Pi duman testi: `pytest.importorskip("hailo_platform")`. Test cihazı açar, varsayılan HEF'i yükler, sıfırlarla dolu bir kareyle `infer` yapar ve çıktıyı ayrıştırıcıdan geçirir. Kamera kullanmaz.
  - HEF yoksa FAIL verir; mesajda indirme adresi yazar.
  - Hailo cihazını başka bir süreç (servis) tutuyorsa sebebi yazarak `skip` eder.
- Repo hijyeni ve dokümantasyon:
  - `.gitignore`'a `*.hef`, `*.mjpeg`, `*.jsonl` eklenir. Uygulamada `hailort.log` da eklendi: HailoRT çalışma klasörüne (repo kökü) log yazıyor ve Pi'deki ağacı kirletiyordu.
  - README "Raspberry Pi 5" bölümü güncellenir: deploy kullanımı ve çıkış kodları, HEF indirme ve sha256, servis kurulumu ve geri dönüş.
  - Kullanılan apt paketlerinin Pi'deki sürümleri `requirements/pi.txt` yorumuna yazılır.
  - Yeni pip paketi eklenmez; CI workflow'u değişmez.
- Kabul testi Pi'de yapılır, sonuçlar `implementation/` notlarına yazılır:
  1. Deploy edilir, testler geçer.
  2. Açılışta servis kendiliğinden başlar; pencere ve overlay görünür.
  3. `systemctl --user stop` sonrasında program elle ~60 s çalıştırılır.
  4. Kadrajdaki kişi tespit edilir.
  5. Parça ve pts dosyaları oluşur; pts'den kare kaybı oranı hesaplanır.
  6. FPS, aşama gecikmeleri (medyan/p95), CPU, sıcaklık, `throttled` ve `dmesg` WARN kaydedilir.
  7. HDMI takılı değilken açılış ve kamera meşgul hatası denenir.
  8. Varsayımlar'daki doğrulama maddeleri tek tek işaretlenir; Vision commit'i yazılır.

  Bu bir mAP ölçümü değildir.

  **Sonuçlar (2026-12-06, Vision `e564290`):** 8 adım da tamam.
  - Pi doğrulamaları: [`implementation/pi-dogrulama.md`](implementation/pi-dogrulama.md).
  - Kabul testi: [`implementation/kabul-testi.md`](implementation/kabul-testi.md).
  - Kararlar ve sorunlar: [`implementation/uygulama-notlari.md`](implementation/uygulama-notlari.md).

## Varsayımlar
Ortak spec'ler (madde 3, 4, 5) yazılmadığı için aşağıdakiler bu spec'e özgü varsayımlardır, kesinleşmiş değildir.

**Ortak spec'e ait**
- Piksel kuralı OpenCV'ninkidir: orijin sol üst, x sağa, y aşağı. Kutu biçimi `x1, y1, x2, y2` + merkez `cx, cy`'dir. Koordinatlar kaydedilen ana akışın (1920x1080) pikseli cinsindendir.
  - m10'un Pi kamera profili 2304x1296 olduğu için m10 bağlandığında bir ölçek dönüşümü gerekecek.
- JSONL alanları, "hedef yok" gösterimi ve zaman damgası seçimi ICD değildir (madde 5). PX4 ile zaman eşleşmesi yapılmaz.
- `SensorTimestamp`'in açılıştan beri sayan monotonik bir saat olduğu varsayılır; Pi'de doğrulanır.
  - Pi'de ölçüldü (2026-12-05): `CLOCK_MONOTONIC`'e ~20–55 ms yakın (kare gecikmesi). Askıya alma olmadığı için BOOTTIME ile MONOTONIC farkı ölçülemedi. Varsayım olarak kalır.

**Kullanıcı tarafından teyit edildi (2026-12-05, "hepsini onaylıyorum")**
- Kayıt ham (kutusuz) kamera görüntüsüdür; biçim mevcut `kamera-kayit` ile aynıdır.
- Yeni servis `kamera-kayit`'in yerini alır; eski servis disable edilir, dosyaları silinmez.
- JSONL'in varsayılan yeri `~/auto-follow-kayitlar/tespit/`'tir (kullanıcı onayı). Oturum klasörüne koymak eşleştirmeyi ve `videolari_al.sh` ile taşımayı kolaylaştırırdı; bu ayardan değiştirilebilir.
- YOLOv8s ve yolov8n seçimi geçicidir; madde 7 kararı değildir.
- Boş alan 500 MB'ın altına inince kayıt durur; tespit ve JSONL devam eder (eski script tamamen çıkıyordu).
- Teyit edilenler: ham kayıt, `kamera-kayit`'in yerini alma, JSONL varsayılan yeri, disk dolunca davranış, apt paketlerinin kural 4 kararının repo sorumlusuna bırakılması, PR #9 README çelişkisinin sonra merge edilen PR'da düzeltilmesi.

**Merge edilmemiş işlere bağımlılık**
- `pi/kamera-kayit/` (PR #9) main'de değil. Kayıt biçimi ve disable adımı, PR #9'un Pi'deki kurulumuna dayanır. PR #9 README'sindeki masaüstü önerisini, iki PR'dan sonra merge edilen düzeltir.
- Hailo sürüm sabitleme PR'ları (Vision #10 vb.) merge edilmeden `requirements/pi.txt` ve README'nin Hailo satırları farklı olabilir.
- Kullanılan apt paketlerinin (`python3-pyqt5`, `python3-opengl`, `python3-kms++`, `python3-simplejpeg`, `qtwayland5`) `VERSIONS.md`, `docs/02` ve `tech-stack.md`'ye yazılması gerekip gerekmediğine (kural 4) repo sorumlusu karar verir. `qtwayland5` kullanılmıyor (madde 6).
- PR #9'daki `videolari_al.sh` devam eden oturumu yalnız `kamera-kayit`'e bakarak atlıyor. Kaydı artık `insan-tespiti` yapıyor; betiğe `systemctl --user is-active insan-tespiti` kontrolü eklenmeli (kabul testi 12.7).

**Pi'de doğrulanacak (picamera2 0.3.39 kaynak kodundan okundu); sonuçlar 2026-12-05/06**
Ayrıntı: `implementation/pi-dogrulama.md` (11.x) ve `implementation/kabul-testi.md` (12.x).
- Pi 5'te `MJPEGEncoder` → `LibavMjpegEncoder` eşlemesi. `JpegEncoder(q=75)`'in YUV420 ana akışla 1080p30'da CPU yükü ve kare kaybı.
  - **Doğrulandı.** Eşleme ve YUV420'yu doğrudan kodlama 11.7'de doğrulandı.
  - Kayıt ~6 puan CPU ve ~8 puan iowait getiriyor (USB bellek); kare kaybı 0 (`e564290`).
- QtGL önizlemenin YUV420 ana akışı göstermesi. Gösteremezse ana akış XBGR8888 yapılır.
  - **Doğrulandı:** YUV420 gösteriliyor; XBGR8888'e gerek yok.
- Pi 5'te lores `"BGR888"` desteği ve kanal sırası. Renkli bir nesneyle ve tespit skoruyla doğrulanır.
  - **Doğrulandı:** bellekte R,G,B. Skor medyanı doğru sırada 0.906, ters sırada 0.872.
- Kodlayıcı zaman damgasının ilk kareye göre göreli µs olması ve mutlak sıfırın `encoder.firsttimestamp`'ten okunması. `Output.outputframe(frame, keyframe, timestamp, packet, audio)` imzası.
  - **Doğrulandı.**
- `Preview.QTGL`'in `WAYLAND_DISPLAY` varsa `QT_QPA_PLATFORM=wayland` seçmesi.
  - Kontrol edilecekler: labwc'de soket adı, Qt Wayland eklentisinin (`qtwayland5`) kurulu olması, HDMI takılı değilken davranış.
  - **Doğrulanamadı → değiştirildi:** `qtwayland5` kurulu değil ve Qt abort ediyordu. Program XWayland (`xcb`, `DISPLAY=:0`) kullanıyor (`c7b4116`).
  - Soket adı `wayland-0`. HDMI'siz açılışta labwc sanal çıkışla çalışıyor.
  - HDMI sonradan takılınca (sıcak takma) pencere monitöre geliyor; servis yeniden başlamıyor (2026-12-06).
- `set_overlay`'in RGBA katmanı pencereye ölçeklemesi ve her karede çağrılmasının maliyeti.
  - **Doğrulandı:** 640x360 katman 960x540 pencereyi dolduruyor; maliyet 4–5.5 ms/kare.
- `output_size` 2304x1296 ile tam görüş açısı (`ScalerCrop`) ve lores'un ana akışla aynı görüş alanını göstermesi.
  - **Doğrulandı:** `ScalerCrop` (16, 24, 4608, 2592) = en büyük değer.
- Kamera meşgulken ve Hailo cihazı meşgulken atılan istisnaların tipi ve mesajı. `buffer_count` ve `queue` ayarlarının gecikmeye ve kare kaybına etkisi.
  - **Doğrulandı:** kamera meşgulken kod 4, Hailo meşgulken kod 5; servis 4'te döngüye girmiyor.
  - `buffer_count` 8 ve 4'te kayıp 0; `queue=False` −7 ms.
- Trixie/labwc'de `raspi-config nonint do_boot_behaviour B4` komutunun masaüstü autologin'i ayarlaması.
  - **Denenmedi (açık):** Pi zaten `graphical.target` ve lightdm autologin (`rpd-labwc`) durumundaydı.

## Existing Code to Leverage

**`pi/kamera-kayit/` (branch `ozellik/m00-pi-ucus-hazirligi`, PR #9)**
- `kamera_kayit.sh`: oturum numaralama, `oturum_NNNN_<tarih>` adı, 60 s parça, `pts.txt`, 500 MB eşiği, 5 s / 30 s aralıkları ve `kayit.log` satır biçimi (`BASLA`, `DURUM`, `DURDUR`, `BITTI`). Bunlar Python'da aynen korunur.
- `kamera-kayit.service`: `Restart=on-failure`, `RestartSec=3`, `KillSignal=SIGINT`, `TimeoutStopSec=15`, `StartLimitIntervalSec=0` deseni kullanıcı servisine taşınır. Sabit `/home/yusuf` yerine `%h` kullanılır.
- `kur.sh`: Pi'de kurulum deseni. Yeni `kur.sh` kullanıcı olarak çalışır, `sudo`'yu yalnızca sistem adımlarında kullanır.
- `README.md`: kayıt ayarları ve kapasite (~172 MB/dk). `mkv_yap.sh` ve `videolari_al.sh` yeni kayıtlarla da çalışmalıdır.

**m02 Hailo kurulum notları ve Pi'de çalışmış örnek**
- `agent-os/specs/2026-12-05-m02-hailo-kurulum/kurulum-notlari.md` (branch `ozellik/m02-hailo-kurulum`): sürümler (HailoRT 4.23.0, `hailo_platform` apt), venv uyumu, numpy<2 uyarısı, bilinen kernel WARN ve kamera zaman aşımı sorunları.
- `requirements.md`'deki örnekteki `VDevice` → `configure` → `InferVStreams` → `activate` çağrı sırası donanım katmanında kullanılır. Kanal sırası farklıdır (madde 4).

**Vision iskeleti (`pyproject.toml`, `tests/test_ortam.py`, `.github/workflows/ci.yml`)**
- Yeni modüller mevcut `vision` paketine eklenir. Ruff kuralları geçerlidir: 100 sütun, `py312`, `ANN`; testlerde `ANN` muaf.
- Test üslubu: düz pytest fonksiyonları, Türkçe `snake_case` adlar, dosya başında docstring.
- CI `ci (3.12)` / `ci (3.13)` yeni testleri değişiklik gerekmeden çalıştırır.

**m10 spec'indeki config deseni (branch `ozellik/m10-piksel-body-frame`)**
- YAML `src/` dışında durur, `safe_load` ile okunur, frozen dataclass'a doldurulur. Alan adını söyleyen `ValueError` verilir, yollar argümanla gelir. Tespit ayarları da aynı desende yazılır.

**README "Raspberry Pi 5" bölümü**
- Pi yolu, `--system-site-packages` venv ve `pip install -e . --no-deps` adımları deploy aracının Pi tarafında otomatikleştirilir.

## Out of Scope
- m10 dönüşümünün (piksel → body frame) Pi'de doğrulanması ve süre ölçümü; m10 PR #8 merge edildikten sonra ayrı bir iş.
- Hedef seçimi ve takip (madde 11), MAVLink gönderimi (madde 12), haberleşme yöntemi ve ICD (madde 4, 5).
- Kutulu kare/video kaydı ve yer istasyonuna görüntü aktarımı (madde 24).
- Kendi modelimizi eğitmek veya `.hef`'e dönüştürmek, kesin model seçimi (madde 7, 28) ve doğruluk (mAP) ölçümü.
- Asenkron çıkarım pipeline'ı ve laptopta Hailo'suz tespit (madde 8).
- Deploy aracının model indirmesi, servis başlatması veya durdurması, kamerayı boşaltması; `--yerel` ve `--testsiz` seçenekleri.
- Çevrimdışı wheel taşıma, GitHub Actions ile deploy, birden çok Pi veya kullanıcı, `tez-*` tag'inin otomatik açılması.
- Hailo yazılımının kurulumu veya güncellenmesi (m02'de yapıldı) ve yeni pip paketi eklemek.
- Uçuş bilgisi (irtifa, attitude) kaydı, kaydın uçuşta FPS'e etkisinin madde 26 kapsamında raporlanması ve kişi izni süreci.
