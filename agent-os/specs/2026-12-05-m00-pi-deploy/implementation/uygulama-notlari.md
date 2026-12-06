# Uygulama notları — 2026-12-05-m00-pi-deploy

Her görev grubu bittiğinde o gruptaki kararlar, gerekçeler, test sonuçları ve sorunlar buraya eklenir (kural 11). Grup 13 bu dosyayı toparlar.

## Görev Grubu 1 — Deploy aracının Pi tarafı (`pi/deploy/pi_tarafi.py`)

Commit: `9e5259b`. Tam kontrol: 19 passed (grubun 14 testi + mevcut 5).

### Kararlar

- **Çıkış kodları 10–20.** 1 ve 2, Python'un kendi hata kodlarıyla karışmasın diye kullanılmadı. Laptop aracının kodları (Grup 2) bu aralık ve SSH'nin 255'i dışında kalmalı.

  | Kod | Durum | `sonuc=` |
  |---|---|---|
  | 0 | TAMAM | `TAMAM` |
  | 10 | pytest başarısız (Pi yeni commit'te kalır) | `FAIL` |
  | 11 | argüman hatası | `DURDU:arguman` |
  | 12 | klasör var ama depo kökü değil | `DURDU:depo_degil` |
  | 13 | origin farklı | `DURDU:origin_farkli` |
  | 14 | Pi çalışma ağacı kirli | `DURDU:agac_kirli` |
  | 15 | commit Pi'de yok | `DURDU:commit_yok` |
  | 16 | git komutu başarısız | `DURDU:clone_basarisiz` / `fetch_basarisiz` / `status_basarisiz` / `checkout_basarisiz` |
  | 17 | venv oluşturulamadı | `DURDU:venv_kurulamadi` |
  | 18 | pip başarısız | `DURDU:pip_kurulamadi` / `DURDU:editable_kurulamadi` |
  | 19 | import kontrolü başarısız | `DURDU:import_hatasi` |
  | 20 | beklenmeyen hata | `DURDU:beklenmeyen_hata` |

- **Argümanlar:** `python3 - <sha> <ref> [<klon_adresi>]`. SHA tam 40 hex olmalı (değilse 11). `--help` log'a satır yazmaz.
- **Log satırı:** `no=0001 saat=<ISO, saniye, saat dilimli> sha=... ref=... req=degisti|ayni|kurulamadi|- pytest=passed:N,failed:N,skipped:N,errors:N python=<sürüm> sonuc=...`
  - Bilinmeyen alan `-`; pytest özeti okunamazsa `pytest=ayristirilamadi`.
  - `errors` alanı eklendi: toplama hatasında `failed:0` görünüp yanıltmasın diye.
  - Son satırdaki `no=` okunamazsa sıra no "satır sayısı + 1".
- **Pip hatası durdurur** (kod 18, `req=kurulamadi`, hash saklanmaz). Spec "durur" demiyordu; eksik bağımlılıkla test çalıştırmamak için seçildi.
- **pytest çıkış kodu sıfır değilse FAIL** ("no tests ran", kod 5, dahil).
- **Requirements hash'i** `.venv/auto-follow-requirements.sha256` dosyasında; dosya adı + içerik, ada göre sıralı; checkout'tan sonraki `requirements/` klasöründen hesaplanır.
- venv `sys.executable -m venv --system-site-packages` ile (SSH'de sistem `python3`).
- Kirli ağaç kontrolü `git status --porcelain --untracked-files=normal` (Pi'deki git ayarı izlenmeyenleri gizleyemesin).
- Origin karşılaştırmasında sondaki `/` ve `.git` atılır.
- Alt süreçler stdin kapalı, `GIT_TERMINAL_PROMPT=0`, `PYTHONUNBUFFERED=1`; çıktı satır satır akar.
- Beklenen sürümler sabit: `BEKLENEN_NUMPY = "2.4.6"`, `BEKLENEN_OPENCV = "5.0.0"`. Kural 4 gereği sürüm değişirse `pi_tarafi.py` de güncellenir.

### Denemeler

- Git adımları yerel bir bare kopyayla gerçek git üzerinden denendi (pip, venv, pytest sahte): clone, temiz/kirli ağaç, olmayan commit, farklı origin, argüman hatası, iki kez TAMAM (`req=degisti` sonra `req=ayni`).
- `python -I -S - --help` ile stdin'den, site-packages olmadan çalıştığı test edildi.

### Açık noktalar

- `requirements/pi-test.txt`'den önceki commit'ler bu araçla deploy edilemez (pip adımı 18 ile durur). Spec'e not düşülmesi gerekebilir.
- Pi'deki pytest Grup 8'in Hailo duman testini de çalıştırır; servis Hailo'yu tutarken bu test `skip` etmeli.
- argparse'ın kendi hata mesajları İngilizce; log'a yalnızca `DURDU:arguman` yazılır.

## Görev Grubu 2 — Deploy aracının laptop komutu (`pi/deploy/deploy.py`)

Tam kontrol: 37 passed (grubun 18 testi, 8 test fonksiyonunda + mevcut 19).

### Kararlar

- **Laptop çıkış kodları 30–36 ve 130.** Pi tarafının 0 ve 10–20'si, Python'un 1/2'si ve ssh'ın 255'i ile çakışmaz (testle kontrol edilir). Uzak çıkış kodu değiştirilmeden geçirilir; yalnızca 255 → 35 eşlenir.

  | Kod | Durum | Pi'ye gidildi mi |
  |---|---|---|
  | 0, 10–20 | Pi tarafının kodu (Grup 1 tablosu) | evet |
  | 30 | argüman hatası | hayır |
  | 31 | laptopta git status / fetch / ls-remote / for-each-ref başarısız | hayır |
  | 32 | laptop çalışma ağacı kirli | hayır |
  | 33 | ref bir commit'e çözülemedi | hayır |
  | 34 | SHA'ya origin'deki hiçbir branch'ten veya tag'den erişilemiyor | hayır |
  | 35 | SSH hatası (ssh 255: bağlanılamadı ya da bağlantı koptu) | bağlantı koptuysa kısmen |
  | 36 | laptopta beklenmeyen hata (ör. `pi_tarafi.py` okunamadı) | hayır |
  | 130 | Ctrl-C | olabilir |
  | diğer | Pi'de `python3` veya kabuk hatası (ör. 127, 1); olduğu gibi geçer | evet |

  Bütün kodların Türkçe açıklaması `CIKIS_ACIKLAMALARI` sözlüğündedir; araç sonunda `Çıkış kodu N: <açıklama>` basar. README tablosu (Grup 9) buradan yazılabilir.
- **Argümanlar:** `deploy.py [ref] [--host dronepi.local] [--klon-adresi <adres>] [--baglanti-zaman-asimi 10]`. `ref` verilmezse `HEAD`; Pi log'una `ref=HEAD` yazılır. argparse hatası 2 yerine 30 ile çıkar (Pi tarafındaki gibi).
- **Ref çözümü:** `git rev-parse --verify --quiet <ref>^{commit}`; laptopta yerel branch yoksa `origin/<ref>` denenir (ekip arkadaşının branch'ini yerel branch açmadan deploy etmek için). Yerel branch origin'in önündeyse yerel SHA seçilir ve 34 ile durur; bu bilinçli.
- **Origin erişilebilirliği:** `git for-each-ref --contains <sha> refs/remotes/origin refs/tags` adayları verir; her aday `git ls-remote origin` çıktısıyla karşılaştırılır (annotated tag'de `^{}` satırı). Böylece:
  - origin'de silinmiş ama laptopta kalmış `origin/<branch>` (squash merge sonrası) sayılmaz,
  - push edilmemiş yerel tag sayılmaz,
  - laptopta `--prune` gerekmez; kullanıcının ref'leri değiştirilmez.
  Spec'teki `git fetch origin --tags` aynen yapılır; ls-remote ek bir ağ çağrısıdır.
- **SSH:** `ssh -o BatchMode=yes -o ConnectTimeout=<sn> <host> "python3 - <sha> <ref> <klon_adresi>"`; argümanlar `shlex.quote` ile, `pi_tarafi.py` içeriği stdin'e. Kullanıcı adı yok. ssh'ın stdout'u yakalanmaz, Pi çıktısı terminale canlı akar.
- **Servis durumu:** Pi'ye ulaşıldıysa (kod 255 değilse) ayrı bir ssh ile `systemctl --user is-active insan-tespiti.service` okunur; çıktı `active` ise "servis eski kodla çalışıyor, yeni kod için yeniden başlatın" uyarısı ve `systemctl --user restart` komutu basılır. Bu ikinci ssh stdin kapalı çalışır. Okunamazsa yalnızca uyarı verilir, çıkış kodu değişmez. Pi tarafı `systemctl` çağırmadığı için kontrol laptoptadır.
- **Servis adı `insan-tespiti.service`:** Grup 9 henüz yazılmadı; ad spec madde 9'daki öneriden (`pi/insan-tespiti/insan-tespiti.service`) alındı. Grup 9 adı değiştirirse `deploy.TESPIT_SERVISI` de değişir.
- **Pi log'u:** Laptop tarafında duran deploy Pi'ye bağlanmaz, `deploy.log`'a satır yazılmaz (docstring'de yazılı). Bağlantı kurulamazsa (255) da satır yoktur; bağlantı Pi tarafı başladıktan sonra koparsa Pi satır yazmış olabilir.
- `deploy.py`, `pi_tarafi.py`'yi hem stdin'e gönderilecek dosya olarak okur hem de sabitleri (`VARSAYILAN_KLON_ADRESI`, `TAM_SHA_DESENI`, Pi çıkış kodları) için import eder. `python3 pi/deploy/deploy.py` betiğin klasörünü `sys.path`'e eklediği için çalışır; `python -I`/`PYTHONSAFEPATH` ile çalışmaz.

### Denemeler

- Grup testleri: `.venv/bin/pytest -q tests/test_deploy_laptop.py` → 18 passed (sahte komut çalıştırıcı; gerçek git, ssh, ağ yok). `python -S deploy.py --help` ile tek başına, yalnızca standart kütüphaneyle çalıştığı test edildi.
- Elle duman testi: yerel bare depo origin olarak, `PATH`'e konan sahte `ssh` betiğiyle gerçek git üzerinden: origin'deki annotated tag (0), origin'deki branch (0), push edilmemiş HEAD ve yerel tag (34), origin'de silinmiş ama laptopta kalmış `origin/ozellik/y` (34), kirli ağaç (32), olmayan ref (33), sahte ssh 255 (35), uzak 15 (15 geçti), `--baglanti-zaman-asimi 0` (30). Gerçek Pi'ye bağlanılmadı.

### Açık noktalar

- Laptop origin'i ile `--klon-adresi` karşılaştırılmaz. Laptop bir fork'a bakıyorsa erişilebilirlik kontrolü fork'a göre yapılır, Pi ise `--klon-adresi`'nden çeker; bu durumda Pi 15 ile durur.
- Gerçek ssh ile deneme (BatchMode, ConnectTimeout, canlı çıktı, `systemctl --user is-active`'in SSH oturumunda kullanıcı bus'ına erişmesi) Grup 11'de Pi'de yapılır.
- Ctrl-C'de ssh kapanır; Pi'deki adımların yarıda kesilip kesilmediği ve log satırı Pi'de denenmedi.

## Görev Grubu 3 — Tespit ayarları ve HEF doğrulaması (`src/vision/tespit_ayarlari.py`, `config/tespit/pi.yaml`)

Tam kontrol: 54 passed (grubun 17 testi, 8 test fonksiyonunda + mevcut 37). Grup testleri: `.venv/bin/pytest -q tests/test_tespit_ayarlari.py` → 17 passed. Testler `HOME`'u `tmp_path`'e çevirir; sha256 testleri `tmp_path`'teki küçük sahte dosyalarla yapılır, gerçek HEF yok.

### Kararlar

- **Adlar (spec'te öneri olanlar):** ayar dosyası `config/tespit/pi.yaml`, modül `src/vision/tespit_ayarlari.py`. Kök dataclass `TespitAyarlari`; bölümler `ModelBolumu`, `TespitBolumu`, `KameraBolumu`, `KayitBolumu`, `EkranBolumu`; `ModelTanimi` (listedeki bir model) ve `EtkinModel` (yüklenecek HEF).
- **YAML anahtarları** (sonraki gruplar bu adları kullanır):

  | Bölüm | Anahtarlar |
  |---|---|
  | `model` | `secili`, `modeller.<ad>.{yol, sha256, adres}`, `hef`, `sha256` |
  | `tespit` | `sinif`, `esik`, `jsonl_klasoru`, `letterbox_dolgu` |
  | `kamera` | `ana_genislik`, `ana_yukseklik`, `lores_genislik`, `lores_yukseklik`, `fps`, `sensor_genislik`, `sensor_yukseklik`, `lens_konumu`, `buffer_count` |
  | `kayit` | `etkin`, `kok`, `kalite`, `parca_suresi_s`, `en_az_bos_alan_mb`, `durum_araligi_s`, `disk_kontrol_araligi_s` |
  | `ekran` | `mod`, `wayland_bekleme_s`, `soket`, `pencere_genislik`, `pencere_yukseklik`, `overlay_genislik`, `overlay_yukseklik`, `overlay_her_n_kare` |

  Boyutlar liste yerine ayrı tam sayılardır: `--ayarla kamera.lores_genislik=...` kabuk tırnağı gerektirmez. `buffer_count` picamera2 adıyla bırakıldı (spec ve görev 8.3/12.6 bu adı kullanıyor). Grup 12.9'daki disk eşiği denemesi: `--ayarla kayit.en_az_bos_alan_mb=<değer>`.
- **Şema dataclass'ların kendisidir.** Yükleyici alanları ve tip ipuçlarını `dataclasses.fields` / `typing.get_type_hints` ile okur: eksik ve bilinmeyen anahtar bundan bulunur, değer kontrolleri her bölümün `__post_init__`'indedir (m10 deseni). Ayrı bir şema tablosu yoktur; yeni anahtar yalnızca dataclass'a ve YAML'e eklenir.
- **Tek doğrulama yolu:** Dosya önce tek başına doğrulanır (hata dosya adıyla). Sonra `--ayarla` ve kısa bayraklar YAML'den okunan ham sözlüğe yazılır ve sözlük aynı fonksiyonla yeniden doğrulanır (hata `komut satırı değişiklikleri (...)` önekiyle). Kısa bayraklar `--ayarla`'nın takma adıdır (`--model` → `model.secili`, `--hef` → `model.hef`, `--sha256` → `model.sha256`, `--esik` → `tespit.esik`, `--ekran` → `ekran.mod`, `--kayit/--kayitsiz` → `kayit.etkin`). argparse yalnızca metin toplar; `--ekran` için `choices` bile verilmez ki hata mesajı tek yerden gelsin.
- **Sıra:** dosya → `--ayarla` (verildiği sırayla) → kısa bayraklar. Aynı anahtar ikisinde de verilirse kısa bayrak kazanır.
- **Değer okuma:** Hedef alan metin/yol ise komut satırı değeri aynen alınır, değilse YAML skaler olarak okunur (`0.5`, `10`, `false`). Gerekçe: tamamı rakamdan oluşan bir sha256 ya da adı sayıya benzeyen bir yol sayıya dönmesin. Seçimlik alanlarda (`model.hef`, `model.sha256`) boş değer ya da `null` değeri kaldırır.
- **`model.hef` / `model.sha256` YAML'e eklendi** (varsayılan `null`); `--hef`/`--sha256` bunların kısa bayrağıdır. Kurallar:
  - `hef` listedeki bir modelin yoluysa (`Path.resolve()` ile karşılaştırılır) o modelin sha256'sı ve adresi kullanılır; seçili model önce denenir.
  - `hef` listede değilse `sha256` zorunludur; model adı dosya adının gövdesidir, indirme adresi yoktur (`adres=None`) ve hata mesajı bunu söyler.
  - `sha256` tek başına (`hef` olmadan) verilirse hata. Seçili modelin beklenen değerini değiştirmek için `--ayarla model.modeller.<ad>.sha256=...` kullanılır.
- **Tipler katıdır:** `bool` yalnızca `true/false` (0/1 değil); tam sayı alanına `8.5` ya da `true` girmez; sayılar sonlu olmalıdır; sha256 64 haneli onaltılıktır ve küçük harfe çevrilir; `adres` `https://` ile başlar; `ekran.soket` `/` içermez; lores ana akıştan büyük olamaz (picamera2 kısıtı); `tespit.sinif` 0..79, `tespit.esik` 0..1, `letterbox_dolgu` 0..255, `kayit.kalite` 1..100. `fps` ve süreler float'a çevrilir (YAML'deki `30` → `30.0`).
- **Ayar dosyası okunamazsa da `ValueError`** (m10'da `OSError` geçiyordu). Gerekçe: ana program bütün ayar hatalarını tek tipte yakalayıp 2'ye eşlesin.
- **HEF:** `hef_dogrula(EtkinModel)` dosyayı 1 MiB'lık parçalarla okuyup sha256 hesaplar (`dosya_sha256`). Hata `HefHatasi` istisnasıdır; `ValueError`'dan türemez, böylece ana program ayar hatasını (2) ve HEF hatasını (3) ayırır. Çıkış kodu sabitleri burada tanımlanmaz, Grup 8'de `insan_tespiti.py`'de tek yerde tanımlanır. Mesaj: yol, beklenen sha256, bulunan sha256 (dosya yoksa `yok (dosya yok)`), indirme adresi ve `mkdir -p`, `wget -O <yol> <adres>`, `sha256sum <yol>` komutları; yollar `shlex.quote` ile.
- **`ayarlar_sozlugu(ayarlar)`** JSON'a çevrilebilir sözlük döndürür (yollar metin, model eşlemi sözlük). Sonuç `ayarlari_dogrula` ile aynı ayarlara geri yüklenir (testte kontrol edilir). Etkin modelin adı/yolu/sha256'sı bu sözlükte ayrı alan değildir; JSONL başlığı (Grup 5) bunları `ayarlar.model.etkin_model()`'den alır.
- `modeller` eşlemi `types.MappingProxyType` ile salt okunurdur: ayarlar frozen ve gerçekten değişmez. Sonuç: `TespitAyarlari` `copy.deepcopy` ve `hash` ile kullanılamaz; değişiklik için `dataclasses.replace` kullanılır.

### Spec ile görev listesi arasındaki fark

- Görev 3.2 `ekran` bölümünde yalnızca overlay boyutunu sayıyor; spec madde 3 "pencere ve overlay boyutu" diyor. Spec'e uyuldu: `pencere_genislik`/`pencere_yukseklik` (960x540) eklendi (`Preview.QTGL` pencere boyutu).
- `kamera.lens_konumu` (dioptri, 0 = sonsuz) ve `ekran.overlay_her_n_kare` (1 = her işlenen kare) adları uygulamada seçildi; spec'te yalnızca "lens 0" ve "overlay güncelleme sıklığı" yazıyor.

### Açık noktalar

- `ekran.pencere_*` varsayılanı (960x540) HDMI ekranda denenmedi; Grup 12'de pencere boyutu ve `set_overlay` ölçeklemesiyle birlikte gözden geçirilir.
- `config/tespit/pi.yaml`'deki HEF sha256 değerleri `planning/requirements.md`'den alındı; Pi'de indirilen dosyalarla karşılaştırma Grup 11.1'de yapılır.
- `--hef` ile listede olmayan bir dosyada indirme adresi bilinmez; ileride kendi eğittiğimiz model (madde 7, 28) için `modeller` listesine yeni bir girdi eklenmesi beklenir.

## Görev Grubu 4 — Letterbox, NMS ayrıştırma ve koordinat dönüşümü (`src/vision/letterbox.py`, `src/vision/yolo_nms.py`)

Tam kontrol: 73 passed (grubun 19 testi, 7 test fonksiyonunda + mevcut 54). Grup testleri: `.venv/bin/pytest -q tests/test_letterbox.py tests/test_yolo_nms.py` → 19 passed. Hailo çıktısı testte sentetik üretilir (80 sınıflı liste, float32 `(N, 5)`); Pi, kamera, `hailo_platform` veya HEF gerekmez.

### Kararlar

- **Arayüz (sonraki gruplar bunu kullanır):**

  | Ad | Yer | Ne |
  |---|---|---|
  | `letterbox(kare, dolgu_degeri, giris_boyutu=640) -> (giris, LetterboxParametreleri)` | `letterbox.py` | HxWx3 uint8 → bitişik 640x640x3 uint8 (HWC) |
  | `LetterboxParametreleri` | `letterbox.py` | frozen: `olcek`, `dolgu_x`, `dolgu_y`, `icerik_genislik/yukseklik`, `kaynak_genislik/yukseklik`, `giris_boyutu`; `olcek_x`, `olcek_y`, `kaynaga_cevir(x, y)` |
  | `MODEL_GIRIS_BOYUTU = 640` | `letterbox.py` | |
  | `nms_ayristir(cikti, sinif, esik) -> np.ndarray` | `yolo_nms.py` | tek karenin 80'lik listesi → `(K, 5)` float64, Hailo sütun düzeni, girdi sırası |
  | `ana_akisa_donustur(tespitler, letterbox, ana_boyut) -> list[Kutu]` | `yolo_nms.py` | normalize → ana akış pikseli, kırpma, süzme, conf'a göre azalan sıra |
  | `Kutu` | `yolo_nms.py` | frozen: `x1, y1, x2, y2, cx, cy, conf` (float) — Grup 5 ve 7'nin "kutu veri tipi" |
  | `NmsBicimHatasi(ValueError)` | `yolo_nms.py` | yapı beklenenden farklı |

  Ana döngüde (Grup 8) kullanım: `giris, lb = letterbox(lores, ayarlar.tespit.letterbox_dolgu)` → `infer({ad: giris[np.newaxis]})` → `nms_ayristir(sonuc[cikis_adi][0], ayarlar.tespit.sinif, ayarlar.tespit.esik)` → `ana_akisa_donustur(tespitler, lb, (ana_genislik, ana_yukseklik))`. Ana boyut `camera_configuration()`'dan okunan gerçek değerdir; lores boyutu `lb`'deki gerçek kare boyutundan alınır.
- **Letterbox çıktısı HWC'dir** (640x640x3). Spec "UINT8 NHWC 640x640x3" diyor; toplu boyutu (`N`) çağıran `giris[np.newaxis]` ile ekler (kopyasız). Gerekçe: saf fonksiyon tek kareyle çalışır, test ve overlay için doğal şekil HWC'dir.
- **Dolgu bölünmesi:** toplam dolgu tekse küçük yarı üstte/solda (`dolgu_y = toplam // 2`), büyük yarı altta/sağdadır (640x361 → 139 / 140). `dolgu_x`/`dolgu_y` sol ve üst dolgudur; geri dönüşte yalnızca bunlar gerekir.
- **Ölçek:** `olcek = min(640/w, 640/h)` (spec). İçerik boyutu `round(w * olcek)`'tur; yuvarlama olan boyutlarda geri dönüş gerçekleşen eksen ölçeklerini (`olcek_x = icerik_genislik / kaynak_genislik`) kullanır. `cv2.resize` kenar koordinatını tam bu oranla taşıdığı için böylesi kesindir; 640x360 ve 1920x1080'de `olcek_x = olcek_y = olcek`. Spec'teki "dolgu çıkarılır, ölçeğe bölünür" adımı budur.
- **Enterpolasyon `cv2.INTER_LINEAR`** (Ultralytics YOLOv8 ön işlemesiyle aynı). Pi'de lores 640x360 olduğu için `resize` çağrılmaz; kare yalnızca dolgulanır. Ölçek 1'den büyükse (küçük kare) spec formülü gereği büyütülür.
- **Dolgu `cv2.copyMakeBorder` ile;** çıktı her zaman yeni ve bitişik bir dizidir (kamera dizisinin adım/stride'lı görünümü de kabul edilir). Dolgu değeri zorunlu argümandır; varsayılan 114 yalnızca ayarda (`tespit.letterbox_dolgu`) durur.
- **Girdi doğrulaması:** kare HxWx3 uint8 değilse ya da boşsa `ValueError`. Kanal sırası değiştirilmez (RGB/BGR kararı Grup 8 ve 11.5'te).
- **NMS yapısı katıdır** (spec: "yapı beklenenden farklıysa açık hata"): uzunluk tam 80 olmalı, her eleman 2 boyutlu, 5 sütunlu ve kayan noktalı olmalı. Toplu boyutu ayıklanmamış çıktı (`[[80 dizi]]`, uzunluk 1), `(80, 5)` dizi, tam sayı (nicemlenmiş) dizi reddedilir. Yalnızca sınıf 0 kullanılsa da 80 elemanın hepsi doğrulanır: yanlış HEF ilk karede yakalanır. Hata `NmsBicimHatasi`'dır; mesaj sınıf indeksini, şekli ve tipi söyler.
- **Eşik karşılaştırması çıktının kendi tipinde** (float32) yapılır: `skor >= float32(esik)`. Gerekçe: `float32(0.7) = 0.69999999…` float64'te 0.7'nin altında kalır ve eşiğe eşit skor atılırdı. Test 0.4 ve 0.7 eşikleriyle bunu kontrol eder.
- **Sonlu olmayan satırlar** (NaN/Inf) sessizce atılır (doğrulama standardı: geçersiz veri kullanılmaz). Hailo float32 NMS çıktısında beklenmez; sayılıp loglanmaz.
- **Geri dönüşte kırpma** `[0, genişlik] x [0, yükseklik]` aralığınadır: köşeler sürekli koordinattır, `i` numaralı piksel `[i, i + 1)`'i kaplar (Ultralytics ile aynı). Kırpma sonrası `x2 <= x1` ya da `y2 <= y1` olan kutu atılır (tamamen dolguda kalan ve ters köşeli kutular). `cx, cy` kırpılmış kutunun merkezidir. Sıralama `conf`'a göre azalan, eşitlerde girdi sırası korunur (`argsort(kind="stable")`).
- **Yuvarlama yok:** `Kutu` alanları tam float'tır; JSONL'deki 1/3 ondalık yuvarlaması Grup 5'in işidir.
- **`COCO_SINIF_SAYISI` `tespit_ayarlari.py`'den import edilir** (tek kaynak; Grup 3'te bu amaçla tanımlanmıştı). Bunun sonucu `yolo_nms` dolaylı olarak PyYAML'i de import eder; spec saf modüllere PyYAML'e izin verir.
- **`NmsBicimHatasi` `ValueError`'dan türer** (yapı hatası, girdi değeri hatasıdır). Ruff N818 için önceki gruplardaki gibi `noqa` yorumu var.
- Piksel kuralı ve "lores ile ana akış aynı görüş alanını gösterir" kabulü her iki modülün docstring'inde **varsayım** olarak yazılıdır (ortak spec madde 3, 4, 5 yazılmadı).

### Açık noktalar

- **Grup 8'de çıkış koduna eşleme:** `NmsBicimHatasi` bir `ValueError`'dır. Grup 8 ayar hatalarını (2) yalnızca ayar yükleme adımında yakalamalı; döngüdeki `NmsBicimHatasi` 2'ye düşmemeli (servis yeniden başlamaz) ya da bilinçli olarak 2/1 seçilip notlara yazılmalı.
- **HailoRT 4.23.0 çıktı yapısı Pi'de doğrulanacak** (Grup 8.2 duman testi, Grup 11). Spec'teki biçim uygulandı; aşağıdakiler kesin değil:
  - `InferVStreams.infer` sonucunun `{çıkış_adı: [kare][sınıf] -> (N, 5) float32}` olduğu, yani ayrıştırıcıya `sonuc[ad][0]` verileceği.
  - Boş sınıfların `(0, 5)` şeklinde geldiği. `(0,)` ya da başka bir şekil gelirse ayrıştırıcı her karede `NmsBicimHatasi` verir; duman testi (sıfır kare → büyük olasılıkla bütün sınıflar boş) bunu ilk denemede gösterir. O durumda spec'e not düşülüp boş eleman kuralı genişletilir.
  - Sütun sırasının `y_min, x_min, y_max, x_max, skor` ve koordinatların letterbox'lı 640x640'a göre normalize olduğu (`planning/requirements.md` HEF notlarından). Giriş/çıkış biçimi 11.4'te `hailortcli parse-hef` ile okunur; kutunun ekrandaki yeri kabul testinde (12.5) bilinen bir kişiyle kontrol edilir.
- HEF içindeki NMS skor/IoU eşikleri (`hailortcli parse-hef`) henüz okunmadı (spec madde 5, Pi'de). `tespit.esik` bunların üstüne uygulanır; HEF eşiği 0.4'ten yüksekse ayar etkisiz kalır.
- m10'un piksel → body frame dönüşümü 2304x1296 profilini kullanıyor; bağlandığında `Kutu` koordinatlarına bir ölçek dönüşümü gerekecek (spec Varsayımlar).

## Görev Grubu 5 — Tespit kaydı (JSON Lines) ve saniyelik özet (`src/vision/tespit_kaydi.py`)

Tam kontrol: 81 passed (grubun 8 testi + mevcut 73). Grup testleri: `.venv/bin/pytest -q tests/test_tespit_kaydi.py` → 8 passed. Dosyalar `tmp_path`'e yazılır; monotonik saat ve duvar saati sahtedir, testler beklemez. Commit SHA testi `tmp_path`'te geçici bir git deposu açar (CI runner'ında ve Pi'de `git` var).

### Kararlar

- **Arayüz (Grup 6 ve 8 bunu kullanır):**

  | Ad | Ne |
  |---|---|
  | `tespit_kaydi_ac(klasor, oturum_adi, *, saat, duvar_saati, flush_araligi_s=1.0, fsync=True) -> TespitKaydi` | Klasörü oluşturur, `<klasor>/<oturum_adi>.jsonl`'i **yeni dosya** olarak açar (`"x"`); varsa `FileExistsError` |
  | `TespitKaydi.baslik_yaz(*, ayarlar, kamera_yapilandirmasi, scaler_crop, oturum_klasoru, commit_sha, python_surumu=None)` | İlk satır, bir kez |
  | `kayit_basladi_yaz(pts_sifiri_ns)`, `parca_acildi_yaz(parca_no, dosya, ilk_kare_pts_ms)`, `kayit_durdu_yaz(sebep)` | `kayit` olayları |
  | `kare_yaz(sensor_ts_ns, sureler_ms, insanlar) -> kare_no` | `insanlar`: `list[Kutu]` (Grup 4) |
  | `bitis_yaz(sebep)`, `zamani_geldiyse_flush()`, `kapat()`, `kare_sayisi`, `yol`; `with` desteği | |
  | `vision_commit_sha(repo_klasoru=None) -> str` | `git -C <paket klasörü> rev-parse HEAD`; olmazsa `"bilinmiyor"` (`COMMIT_BILINMIYOR`) |
  | `pts_ms(sensor_ts_ns, pts_sifiri_ns) -> float` | `(sensor_ts_ns − pts_sifiri_ns) / 1e6` |
  | `jsonl_yolu(klasor, oturum_adi) -> Path` | Ad doğrulamasıyla |
  | `KareOlcumu(zaman_s, kisi_sayisi, sureler_ms)`, `ozet_hesapla(olcumler, simdi_s, pencere_s=1.0) -> Ozet`, `ozet_metni(ozet) -> str`, `SaniyelikOzet(baslangic_s).ekle(...)/.hazirsa_ozet(simdi_s)` | Saniyelik özet |
  | `ASAMALAR = ("kare_alma", "on_isleme", "cikarim", "son_isleme")`, `BICIM_SURUMU = 1` | |

  Ana döngüde (Grup 8): her karede `kaydi.kare_yaz(...)`, `ozet.ekle(KareOlcumu(simdi, len(kutular), {**sureler, "overlay": ...}))`, `o = ozet.hazirsa_ozet(simdi)` → `logger.info(ozet_metni(o))`. Kare gelmeyen turlarda `kaydi.zamani_geldiyse_flush()` çağrılabilir.
- **Satır türleri ve alanları** (deneme biçimi, ICD değil; modül docstring'inde de yazılı). JSON sıkışık (`,` `:` ayırıcı), UTF-8, `ensure_ascii=False`, katı (NaN/Inf reddedilir), satır başına bir nesne:

  | `tur` | Alanlar |
  |---|---|
  | `baslik` | `bicim_surumu`, `program_surumu` (`vision.__version__`), `vision_commit`, `python_surumu`, `model{ad, yol, sha256}` (`etkin_model()`'den), `ayarlar` (`ayarlar_sozlugu`), `kamera{yapilandirma, scaler_crop}`, `oturum_klasoru` (kayıt yoksa `null`), `baslangic_duvar_saati` |
  | `kayit` | `olay=basladi`: `duvar_saati`, `pts_sifiri_ns` · `olay=parca_acildi`: `duvar_saati`, `parca_no`, `dosya`, `ilk_kare_pts_ms` · `olay=durdu`: `duvar_saati`, `sebep` |
  | `kare` | `kare_no` (1'den), `sensor_ts_ns`, `duvar_saati`, `sureler_ms{kare_alma, on_isleme, cikarim, son_isleme}` (3 ondalık), `insanlar[{x1, y1, x2, y2, cx, cy, conf}]` (piksel 1, conf 3 ondalık; boşsa `[]`) |
  | `bitis` | `duvar_saati`, `sebep`, `kare_sayisi` |

  Örnek `kare` satırı: `{"tur":"kare","kare_no":1,"sensor_ts_ns":5033333000,"duvar_saati":"2026-12-05T10:15:00.123+03:00","sureler_ms":{"kare_alma":1.235,"on_isleme":2.0,"cikarim":12.5,"son_isleme":0.25},"insanlar":[]}`.
- **Spec'e eklenen alanlar:** `bicim_surumu` (okuyan araçlar biçim değişince ayırt etsin diye), `kayit` olaylarında `duvar_saati`, `parca_acildi`'da `dosya` (parça numaralama başlangıcı 11.10'da kesinleşene kadar eşleştirme dosya adıyla yapılabilsin diye). Spec'teki alanların hepsi var.
- **`pts_sifiri_ns` nanosaniyedir** (`sensor_ts_ns` ile aynı birim, formül doğrudan uygulanır). picamera2 `encoder.firsttimestamp`'in birimi (µs olabilir) Grup 8'de çevrilir ve Pi'de doğrulanır.
- **Duvar saati** ISO 8601, milisaniye ve saat dilimiyle (`2026-12-05T10:15:00.123+03:00`); yalnızca bilgi içindir.
- **Sıra zorunludur:** `baslik`'tan önce ve `bitis`'ten sonra satır yazılırsa `RuntimeError`. `baslik` iki kez yazılamaz. `kapat` `bitis` yazmaz; `bitis`'i ana program sebebiyle yazar.
- **Flush:** Kare satırları 64 KiB'lık io tamponunda bekler; son flush'tan bu yana 1 s geçince `flush` + `os.fsync`. `baslik`, `kayit` ve `bitis` hemen yazılır. **Spec'ten fark:** spec yalnızca `flush` diyor, ama gerekçesi ("güç kesilirse en çok ~1 s kaybolur") ancak `fsync` ile sağlanır (yalnız `flush` veri sayfa önbelleğinde ~30 s kalabilir). `fsync=False` ile kapatılabilir; SD karttaki maliyeti Grup 12'de ölçülür. Tampon ~1 s'lik kare satırından büyük tutuldu ki satırlar saniyede bir, satır sınırında yazılsın.
- **Doğrulama:** `sureler_ms` tam olarak dört aşamayı içermeli, değerler sonlu ve ≥ 0 (değilse `ValueError`, satır yazılmaz). `sensor_ts_ns`, `pts_sifiri_ns`, `parca_no` negatif olmayan tam sayı. Oturum adı tek dosya adı olmalı (boş, `/`, `\`, `.` ile başlayan reddedilir); `oturum_NNNN_...` deseni zorunlu tutulmadı (kayıt kapalıyken adı Grup 8 seçer).
- **Kamera yapılandırması** JSON'a çevrilirken bilinmeyen tipler (libcamera `Transform`, `ColorSpace` vb.) `str()` ile metne, NumPy değerleri sayıya, tuple'lar listeye çevrilir. Grup 8 `camera_configuration()` sonucunu doğrudan verebilir.
- **Commit SHA:** `git -C <src/vision klasörü> rev-parse HEAD`, 5 s zaman aşımı, stdin kapalı. Pi'de `pip install -e .` olduğu için paket klasörü depo içindedir. git yoksa, depo değilse ya da çıktı 40/64 haneli onaltılık değilse uyarı loglanır ve `"bilinmiyor"` döner. Çalışma ağacının kirli olup olmadığı yazılmaz.
- **Özet:** Pencere `(simdi − 1 s, simdi]`; `fps = kare_sayisi / 1 s`; kişi sayısı iki değerdir: son kare (`kisi_son`) ve penceredeki en çok (`kisi_en_cok`). Gecikmeler NumPy `median` ve `percentile(95)` (doğrusal ara değer). Aşamalar `KareOlcumu.sureler_ms`'te ne varsa odur; böylece overlay süresi (spec madde 5: "ayrıca ölçülür") ve istenirse toplam süre özete JSONL biçimini değiştirmeden eklenir. `SaniyelikOzet` yalnızca son pencerenin ölçümlerini tutar. Log satırı: `fps=29.8 kare=30 kisi=1 (en çok 2) | medyan/p95 ms: kare_alma=1.2/3.4 ...`.
- `tespit_kaydi.py` `vision.tespit_ayarlari` (ayarlar ve `ayarlar_sozlugu`) ve `vision.yolo_nms.Kutu`'yu import eder; standart kütüphane ve NumPy dışında bağımlılık yoktur.

### Açık noktalar

- `.gitignore`'a `*.jsonl` eklenmesi Grup 9'dadır; o zamana kadar testler yalnızca `tmp_path`'e yazar.
- Saniyede bir `fsync`'in SD kartta ana döngüyü ne kadar beklettiği Pi'de (Grup 12, aşama süreleri) ölçülmeli; gerekirse `fsync=False` ya da ayrı iş parçacığı düşünülür.
- `kare_no` JSONL'in kendi sayacıdır (yazılan her kare satırı); ana programın ayrı bir kare sayacı tutması gerekmez. Kayıttaki kare sırası `pts` ile bulunur, `kare_no` ile değil (tespit kare atlayabilir).
- Kayıt kapalıyken (`kayit.etkin: false` ya da disk eşiği) oturum adının nasıl seçileceği Grup 6/8'in kararıdır.

## Görev Grubu 6 — Ham kayıt: oturum, parçalı MJPEG yazıcı, `pts.txt`, `kayit.log` (`src/vision/ham_kayit.py`)

Tam kontrol: 88 passed (grubun 7 testi + mevcut 81). Grup testleri: `.venv/bin/pytest -q tests/test_ham_kayit.py` → 7 passed. Dosyalar `tmp_path`'e yazılır; JPEG baytları, monotonik saat, duvar saati, boş alan ve `vcgencmd` sahtedir. Modül picamera2'yi import etmez. `fsync` testi `/proc/self/fd` ile dosya adını okur (Linux; CI ve Pi Linux).

Elle deneme (laptop, `scratchpad`): OpenCV ile kodlanmış 75 gerçek JPEG yazıcıdan geçirildi (1 s parça → 3 parça), sonra `mkv_yap.sh`'deki komutla birleştirildi: `cat parca_*.mjpeg | ffmpeg -f mjpeg -framerate 30 -i - -c copy x.mkv` → `ffprobe` 75 kare. Pi'deki `mkv_yap.sh` / `videolari_al.sh` denemesi Grup 12.7'de.

### Kararlar

- **Arayüz (Grup 8 bunu kullanır):**

  | Ad | Ne |
  |---|---|
  | `HamKayit(ayarlar.kayit, *, ana_boyut, fps, pts_sifiri_ns_oku, etkin_ayarlar=None, saat, duvar_saati, bos_alan_mb, sistem_durumu, ilk_parca_no)` | Oturum klasörünü açar, boş alanı denetler; yeterliyse `BASLA` yazar ve `.yazici`'yı oluşturur, değilse `HATA` yazar (kayıt yok). `kayit.etkin` false ise `ValueError` |
  | `.oturum`, `.oturum_adi`, `.yazici`, `.kayit_ediyor`, `.durma_sebebi` | JSONL adı `oturum_adi`'dır; `oturum` JSONL `baslik`'ındaki `oturum_klasoru` |
  | `.kodlayici_durdurucusunu_ayarla(fn)` | Kayıt dururken dosyalardan **önce** çağrılır (spec kapanış sırası: kodlayıcı → dosyalar) |
  | `.periyodik()` | Ana döngüden sık çağrılır: disk denetimi (5 s), `DURUM` (30 s), yazıcı kendini durdurduysa kapanış |
  | `.olaylari_al() -> list[KayitOlayi]` | `KayitBasladi(pts_sifiri_ns)`, `ParcaAcildi(parca_no, dosya, ilk_kare_pts_ms)`, `KayitDurdu(sebep)`; JSONL'deki `kayit_basladi_yaz` / `parca_acildi_yaz` / `kayit_durdu_yaz` ile birebir |
  | `.durdur(sebep)`, `.kapat(sebep)` | `kapat` ikinci kez çağrılırsa bir şey yapmaz; `finally` bloğunda güvenle çağrılır |
  | `ParcaliMjpegYazici(oturum, *, parca_suresi_s, pts_sifiri_ns_oku, ilk_parca_no)` | `.kare_yaz(jpeg, zaman_us)` (kodlayıcı iş parçacığından), `.durdur(sebep)`, `.olaylari_al()`, `.durdu`, `.durma_sebebi`, `.kare_sayisi`, `.parca_sayisi`, `.atlanan_kare_sayisi` |
  | `kodlayici_zamani_ns(zaman_us) -> int` | **Birim çevriminin tek yeri:** picamera2 kodlayıcı zamanı [µs] → JSONL `pts_sifiri_ns` [ns] |
  | `pts_metni(zaman_us)`, `sonraki_oturum_adi(kok, an)`, `oturum_olustur(kok, an)`, `sistem_durumu_oku()`, `vcgencmd_oku(...)`, `bos_alan_olc_mb(yol)`, `klasor_boyutu_mb(klasor)` | Saf yardımcılar |
  | `ILK_PARCA_NO = 0`, `PTS_BASLIGI`, `PTS_DOSYASI`, `KAYIT_LOGU`, `PARCA_DOSYA_BICIMI`, `YOK` | Sabitler |

  Grup 8'de kullanım: `kodlayici = JpegEncoder(q=ayarlar.kayit.kalite)` → `kayit = HamKayit(ayarlar.kayit, ana_boyut=<gerçek ana akış>, fps=..., pts_sifiri_ns_oku=lambda: kodlayici_zamani_ns(kodlayici.firsttimestamp), etkin_ayarlar=ayarlar_sozlugu(ayarlar))` → `kayit.yazici` varsa picamera2 `Output` bağdaştırıcısı `outputframe(frame, keyframe, timestamp, ...)` içinde `yazici.kare_yaz(frame, timestamp)` çağırır → `start_encoder` → `kayit.kodlayici_durdurucusunu_ayarla(picam2.stop_encoder)`. Döngüde her turda `kayit.periyodik()` ve olaylar JSONL'e. Kapanışta `kayit.kapat("sinyal")`.
- **`kamera_kayit.sh` ile biçim eşleşmesi:**

  | Öğe | `kamera_kayit.sh` / `rpicam-vid` | `ham_kayit.py` |
  |---|---|---|
  | Oturum adı | `oturum_${NO}_$(date +%Y%m%d_%H%M%S)`, `NO=printf %04d` | `oturum_{no:04d}_{an:%Y%m%d_%H%M%S}` (yerel saat) |
  | Numara | `ls -1 \| grep -E '^oturum_[0-9]{4}' \| sort \| tail -1 \| cut -c8-11` + 1 | adı `oturum_` + 4 rakamla başlayan girdilerin en büyüğü + 1 (dosya/klasör ayrımı yok, script gibi); başka adlar yok sayılır; boş kök → `0001` |
  | Parça adı | `-o parca_%04d.mjpeg` | `parca_{:04d}.mjpeg`, ilk no `ILK_PARCA_NO = 0` |
  | Bölme | `FileOutput`: `timestamp_us / 1000 - file_start_time_ms_ > segment` (tam ms, kesin büyük) | aynı tam sayı kuralı: 60 000,999 ms aynı parçada kalır, 60 001 ms'de yeni parça (testte) |
  | `pts.txt` | `# timecode format v2`, sonra `%ld.%03ld` (µs/1000, µs%1000), oturum boyunca tek dosya, zaman ilk kareye göre | aynı başlık, `f"{us // 1000}.{us % 1000:03d}"` (kayan nokta yok) |
  | Log satırı | `$(date '+%F %T') $*` | `YYYY-mm-dd HH:MM:SS <mesaj>`, ayrıca `logging` ile journal'a (script'teki `tee`) |
  | `BASLA` | `BASLA 1920x1080@30 kalite=75 parca=60000ms bos=NMB` | aynı + sonda `ayarlar=<tek satır JSON>` (spec: etkin ayarlar `BASLA` satırına) |
  | `DURUM` | `DURUM parca=N toplam=NMB bos=NMB temp=48.3'C throttled=0x0` | aynı + `fps=`; `vcgencmd` yoksa `temp=yok throttled=yok` |
  | Başlangıçta disk az | `HATA: yetersiz disk alanı (X MB < 500 MB), kayıt başlatılmadı`, oturum klasörü açılmış | aynı satır ve klasör; program çıkmaz, tespit sürer |
  | Durma | `DURDUR (sinyal)` / `DURDUR (disk doluyor: X MB)` → rpicam durur → `DURUM` → `sync` → `BITTI` | `DURDUR (...)` → kodlayıcı → dosyalar (`flush` + `fsync`) → `DURUM` → `kayit.log` `fsync` → `BITTI` |
- **`ILK_PARCA_NO = 0`:** rpicam-apps `FileOutput`'taki sayaç (`count_`) 0'dan başlar; bu kaynak koddan hatırlanan değerdir, bu oturumda okunmadı. Pi'de eski bir oturumla doğrulanır (Görev 11.10); farklıysa yalnızca sabit değişir.
- **Birim çevrimi:** `pts.txt` ve parça bölme kodlayıcının göreli µs zaman damgasıyla, JSONL ns ile çalışır. µs → ns çevrimi yalnızca `kodlayici_zamani_ns`'tedir; `encoder.firsttimestamp`'in µs olduğu varsayımdır (spec "Pi'de doğrulanacak"). Yazıcı `pts_sifiri_ns_oku`'yu ilk karede, kodlayıcı iş parçacığında bir kez çağırır; o anda `firsttimestamp` atanmış olur.
- **İş parçacıkları:** `kare_yaz` kodlayıcı iş parçacığından, geri kalanı ana döngüden çağrılır; yazıcının durumu bir kilitle korunur. Olaylar kuyrukta bekler, ana döngü `olaylari_al` ile alıp JSONL'e yazar (`TespitKaydi` iş parçacığı güvenli değil).
- **Kayıt durunca program sürer (6.5):** Disk eşiği, yazma hatası ya da başlangıçta yetersiz alan `KayitDurdu(sebep)` olayıyla bildirilir; istisna atılmaz. Başlangıçta alan yetersizse olay kuyruğunda yalnızca `KayitDurdu("yetersiz disk alanı (X MB < Y MB)")` olur; JSONL'de `basladi` olmadan `durdu` satırı yazılır.
- **Yazma hatası** (`OSError`, ör. disk doldu) kodlayıcı iş parçacığına istisna olarak geçmez: `logging.exception` ile loglanır, yazıcı `yazma hatası: ...` sebebiyle kendini durdurur; sonraki `periyodik()` `DURDUR`/`DURUM`/`BITTI` yazar ve kodlayıcıyı durdurur.
- **Geçersiz kare atlanır:** zaman damgası tam sayı değilse, negatifse, öncekinden büyük değilse ya da veri boşsa kare yazılmaz, `atlanan_kare_sayisi` artar; uyarı yalnızca ilkinde loglanır (30 FPS'te log seli olmasın). Gerekçe: `pts.txt` artan olmalı (mkvmerge v2 zaman kodu).
- **Diske aktarma:** Kapanışta parça ve `pts.txt` `flush` + `os.fsync`, ardından oturum klasörü `fsync` (yeni dosya girdileri için; script'teki `sync`). Ek olarak her parça değişiminde eski parça `fsync` edilir (dakikada bir; tamamlanan parça güç kesintisinde kaybolmasın). `pts.txt` satır tamponludur: her pts satırı kareyle birlikte işletim sistemine gider, ikisi aynı hızda ilerler.
- **`DURUM` alanları:** `parca` = klasördeki `parca_*.mjpeg` sayısı (script'teki `ls \| wc -l`); `toplam` = klasör ve dosyalarının disk blokları, MiB'e yukarı yuvarlı (`du -sm`'e yakın); `bos` = `shutil.disk_usage(kok).free // MiB` (`df -Pm`'nin "Available" sütunu; `df` yukarı yuvarlar, biz aşağı: fark ≤ 1 MB, eşik karşılaştırmasında güvenli taraf); `fps` = son `DURUM`'dan bu yana yazılan kare / geçen süre (kapanıştaki son `DURUM`'da da aynı aralık). `temp`/`throttled` `vcgencmd` çıktısındaki değerdir (`temp=48.3'C` → `48.3'C`); komut yoksa, sıfır olmayan kodla dönerse ya da çıktı beklenen önekle başlamazsa `yok`. Komut yoksa `debug`, bozuk çıktıda `warning` loglanır.
- **Zaman kaynakları enjekte edilir:** monotonik `saat` (aralıklar), `duvar_saati` (oturum adı ve log satırı), `bos_alan_mb(kok)`, `sistem_durumu()`.

### Spec ile görev listesi arasındaki fark

- Görev 6.7'deki `git add` listesinde bu notlar dosyası yok; kural 11 gereği commit'e eklendi.
- Spec "`kayit.log` satırları aynı biçimdedir" diyor; `BASLA` satırının sonuna `ayarlar=<JSON>` eklendi (spec madde 3 ve görev 8.5: etkin ayarlar `BASLA` satırına yazılır). Önek alanları script ile aynı kaldı.

### Açık noktalar

- **pts eşleştirmesinde yuvarlama (Grup 5'in `pts_ms`'i):** picamera2 `firsttimestamp`'i ve kare zamanını `SensorTimestamp`'ten µs'ye **keserek** hesaplıyorsa (Pi'de doğrulanacak), `pts.txt`'deki değer `sensor_ts_ns // 1000 − pts_sifiri_ns // 1000` µs'dir. `pts_ms` ise kesmeden `(sensor_ts_ns − pts_sifiri_ns) / 1e6` verir; fark 1 µs'den azdır ama 3 ondalığa **yuvarlanırsa** son hanede +0,001 ms kayabilir. Eşleştirme araçları µs'ye aşağı kesmeli ya da ±0,001 ms toleransla aramalı; `tespit_kaydi.pts_ms` docstring'indeki "aynı yuvarlama" ifadesi Grup 13'te buna göre düzeltilmeli.
- `ILK_PARCA_NO` Görev 11.10'da Pi'de doğrulanır.
- `vcgencmd` 30 s'de bir iki kez, ana döngüden çağrılır (her biri birkaç ms, en çok 2 s zaman aşımı). Ana döngüdeki etkisi Grup 12'de aşama sürelerinden bakılır; gerekirse ayrı iş parçacığına alınır.
- Güç kesintisinde parça dosyasının son kısmı işletim sistemi önbelleğinde kalabilir (rpicam-vid'deki gibi düzenli `fsync` yok; yalnızca parça değişiminde ve kapanışta). Kayıp en çok son parçanın yazılmamış kısmıdır; gerekirse ana döngüden periyodik `fsync` eklenebilir (SD kart maliyeti Grup 12'de).
- Kayıt kapalıyken (`kayit.etkin: false`) JSONL için oturum adı Grup 8'in kararı. Seçenek: `sonraki_oturum_adi(ayarlar.kayit.kok, an)` klasör açmadan ad verir (sonraki gerçek oturum aynı numarayı farklı saatle alır).
- `pts_sifiri_ns_oku`'nun kendi istisnası ya da negatif/tam sayı olmayan değeri kodlayıcı iş parçacığına geçer (bağlantı hatasıdır, sessizce yutulmaz); Grup 8'in `Output` bağdaştırıcısı bunu loglamalı.
- `DURUM`'daki `fps` yazılan kare hızıdır; kare kaybı oranı kabul testinde `pts.txt` aralıklarından hesaplanır (Grup 12.6).

## Görev Grubu 7 — Overlay çizimi ve ekran kararı (`src/vision/overlay.py`)

Tam kontrol: 96 passed (grubun 8 testi + mevcut 88). Grup testleri: `.venv/bin/pytest -q tests/test_overlay.py` → 8 passed. Overlay NumPy dizisine OpenCV ile çizilir; Qt, picamera2, Wayland ve ekran gerekmez. Ekran kararı sahte saat/uykuyla sınanır (testler beklemez); Wayland soketi `tmp_path`'te gerçek bir Unix soketi olarak oluşturulur (Linux; CI ve Pi Linux).

Elle deneme (laptop, `scratchpad`): 11 kutulu örnek katman gri zemine bindirilip PNG olarak gözle kontrol edildi (kutu, etiket, sağ üst liste, `+4`). Süre (laptop, 960x540): 0, 1 ve 11 kutuda kare başına ~1,2–1,7 ms. Pi'deki süre Grup 12.8'de ölçülür.

### Kararlar

- **Ekran kararının yeri:** ayrı modül açılmadı, `overlay.py` içinde (görev 7.3 uygulayana bırakıyordu). İkisi de önizlemeye ait ve saf; Grup 8 tek modül import eder.
- **Arayüz (Grup 8 bunu kullanır):**

  | Ad | Ne |
  |---|---|
  | `overlay_ciz(kutular, fps, *, ana_boyut, overlay_boyutu, en_cok_satir=LISTE_EN_COK_SATIR) -> np.ndarray` | `(H, W, 4)` uint8 RGBA, her çağrıda yeni dizi; çizilmeyen yerde alfa 0 |
  | `liste_satirlari(kutular, fps, en_cok_satir=8) -> list[str]` | Sağ üst listenin satırları (saf, test edilen yardımcı) |
  | `ekran_karari(mod, ortam, *, soket, bekleme_s, saat=time.monotonic, uyku=time.sleep, soket_var_mi=wayland_soketi_var_mi) -> EkranKarari` | Pencere kararı; ortamı değiştirmez |
  | `EkranKarari` | frozen: `pencere: bool` (True → `Preview.QTGL`, False → `Preview.NULL`), `wayland_display: str \| None` (çağıranın `os.environ`'a yazacağı değer; `None` → dokunma), `sebep: str` (log için) |
  | `EkranHatasi(RuntimeError)` | `ekran: acik` ama soket yok |
  | `wayland_soketi_var_mi(yol) -> bool` | `stat.S_ISSOCK`; normal dosya soket sayılmaz |
  | `LISTE_EN_COK_SATIR = 8`, `KUTU_RENGI`, `SOKET_KONTROL_ARALIGI_S = 0.5` | Sabitler |

  Grup 8'de kullanım:
  ```python
  karar = ekran_karari(ayarlar.ekran.mod, os.environ, soket=ayarlar.ekran.soket,
                       bekleme_s=ayarlar.ekran.wayland_bekleme_s)
  logger.info(karar.sebep)
  if karar.wayland_display is not None:
      os.environ["WAYLAND_DISPLAY"] = karar.wayland_display   # kamera/önizleme açılmadan önce
  # karar.pencere → Preview.QTGL (pencere_genislik/yukseklik) ya da Preview.NULL
  ...
  if karar.pencere and kare_no % ayarlar.ekran.overlay_her_n_kare == 0:
      katman = overlay_ciz(kutular, son_ozet_fps, ana_boyut=<gerçek ana akış boyutu>,
                           overlay_boyutu=(ayarlar.ekran.overlay_genislik,
                                           ayarlar.ekran.overlay_yukseklik))
      picam2.set_overlay(katman)
  ```
  `fps` Grup 5'in `Ozet.fps`'idir (ilk saniyede `None` → `FPS -`). Penceresiz modda overlay çizilmemeli (boşa ~1–2 ms).
- **Ekran kararı kuralları** (spec madde 6):
  - `kapali` → pencere yok, beklenmez.
  - `WAYLAND_DISPLAY` tanımlı ve boş değilse (`otomatik` ya da `acik`) → pencere, `wayland_display=None`: masaüstünden elle başlatmada ortam zaten doğrudur.
  - Tanımlı değilse `$XDG_RUNTIME_DIR/<soket>` 0,5 s aralıkla en çok `bekleme_s` beklenir. Bulunursa pencere ve `wayland_display=<soket>`. Bulunamazsa `otomatik` → penceresiz, `acik` → `EkranHatasi` (mesajda yol, bekleme süresi ve `--ekran otomatik|kapali` önerisi).
  - `XDG_RUNTIME_DIR` yoksa beklenmez (yol kurulamaz); `otomatik` penceresiz, `acik` hata. systemd kullanıcı servisinde bu değişken tanımlıdır.
  - **`acik` da bekler.** Spec yalnızca otomatik için bekleme yazıyor; `acik` açılışta servisten başlatılırsa masaüstü birkaç saniye sonra gelebilir, hemen hata vermek gereksiz yeniden başlatmaya yol açardı.
  - Fonksiyonun tek yan etkisi bekleme başlarken bir `logging.info` satırıdır (açılıştaki ~30 s gecikme journal'da görünsün diye); ortamı değiştirmez.
  - Soketin dinlenip dinlenmediğine bakılmaz (bağlanma denemesi yok): compositor çöktüyse kalan eski soket "var" görünür; pencere açılırken Qt hatası olur (spec: servis yeniden başlar, geçici çözüm `ekran: kapali`).
  - Yalnızca Wayland bakılır; X11 `DISPLAY` dikkate alınmaz (Pi OS Trixie masaüstü labwc/Wayland).
- **Overlay içeriği:**
  - Kutu: yeşil, tam opak, 540 px yükseklikte 2 px; koordinatlar `overlay/ana` oranıyla ölçeklenir, katman sınırına kırpılır.
  - Etiket: kutunun altında `#<sıra> cx, cy, conf` (`cx, cy` ana akış pikseli, tam sayıya yuvarlı; conf 2 ondalık). Alta sığmazsa katmanın alt kenarına yaslanır (kutunun içine girer); sağa sığmazsa sola kaydırılır. `#<sıra>` spec'e eklendi: kutuyu sağ üst listedeki satırla eşleştirmek için.
  - Sağ üst: `FPS 29.8 | kisi 2` satırı (kişi sayısı spec'e eklendi; `+N` varken toplamı gösterir), altında tespitler kutuların verildiği sırada (conf'a göre azalan). Tespit sayısı `en_cok_satir`'ı (8) aşarsa ilk 7 tespit + `+N` (N = yazılmayan sayı); liste hiçbir zaman 1 + 8 satırı geçmez. Satır sınırı ayar değil, modül sabitidir (yeni YAML anahtarı Grup 3'ün şemasını değiştirirdi); gerekirse `ekran` bölümüne eklenir.
  - Yazı ve çizgi ölçüleri 540 px yüksekliğe göredir ve katman yüksekliğiyle orantılı büyür; `overlay_*` değişirse pencerede aynı görünür.
- **Koyu kenarlı metin maskeyle yapılır:** bütün metin tek kanallı bir maskeye (beyaz, `LINE_AA`) çizilir; kenar maskenin 2 px `cv2.dilate`'idir; renk = maske değeri, alfa = genişletilmiş maske. Gerekçe: aynı metni önce kalın siyah sonra ince beyaz çizmek OpenCV 5.0.0'da işe yaramadı: kalınlık harf aralığını da büyütüyor, kenar metinden sağa kayıyor (örnek görüntüde görüldü).
- **Bindirme kanal kanal `np.copyto(where=...)` ile:** maske indeksli atama (`katman[maske, :3] = ...`) 960x540'ta ~8,5 ms sürüyordu, kanal kanal tam dizi işlemi ~0,7 ms.
- **Metin ASCII** (`kisi`): OpenCV 5.0.0'ın yerleşik yazı tipi Türkçe harfleri çiziyor (denendi), ama overlay yazı tipi kapsamına bağlı kalmasın diye ASCII tutuldu; test bunu kontrol eder.
- **Her çağrıda yeni dizi:** önizleme iş parçacığı önceki katmanı okurken üzerine yazılmasın diye katman yeniden kullanılmaz (`np.zeros` 960x540x4 ~0,15 ms).
- **Overlay kayda girmez:** fonksiyon kareyi almaz, yalnızca ayrı RGBA katman üretir; kodlayıcı ham ana akışı alır.
- Girdi doğrulaması: `ana_boyut` / `overlay_boyutu` pozitif tam sayı çifti, `en_cok_satir` ≥ 1, `bekleme_s` sonlu ve ≥ 0, `mod` `EKRAN_MODLARI`'ndan (yoksa `ValueError`). Kutuların sonlu olduğu `ana_akisa_donustur` sözleşmesine bırakıldı.

### Spec ile görev listesi arasındaki fark

- Görev 7.1 "tespit yokken alfa kanalı (FPS metni dışında) sıfırdır" diyor; FPS satırına kişi sayısı da yazıldı (`FPS 29.8 | kisi 0`). Test bu satırın sağ üstte kaldığını ve başka her yerin saydam olduğunu kontrol eder.
- Görev 7.5'teki `git add` listesinde bu notlar dosyası yok; kural 11 gereği commit'e eklendi.

### Açık noktalar

- **`EkranHatasi`'nın çıkış kodu Grup 8'in kararı.** Spec madde 9'da ekran için kod yok. Öneri: 1 (çalışma hatası; masaüstü sonradan açılabilir, servis yeniden dener). 2 (ayar) seçilirse `RestartPreventExitStatus` yüzünden servis yeniden başlamaz. `acik` elle kullanım içindir; servis `otomatik` ile çalışır.
- **Pi'de doğrulanacak (Görev 11.8, 12.3, 12.5):** `set_overlay`'in RGBA kanal sırası ve 960x540 katmanı pencereye ölçeklemesi; yazının HDMI ekranda okunurluğu (ölçek 0,5, kenar 2 px); labwc'deki soket adı (`wayland-0`); `WAYLAND_DISPLAY` program içinde ayarlandığında `QT_QPA_PLATFORM=wayland` seçimi; overlay çizimi + `set_overlay`'in Pi'deki süresi (`overlay_her_n_kare` gerekirse artırılır).
- Yarı opak arka plan (liste ya da etiketin arkasında) yok; açık renkli sahnede okunurluk Pi'de kötü çıkarsa eklenebilir.
- Yoğun kalabalıkta kutu etiketleri üst üste binebilir (örnek görüntüde görüldü); sağ üst liste her zaman okunur kalır. Gerekirse etiket yalnızca `#<sıra>`'ya indirilebilir.

## Görev Grubu 8 — Donanım katmanı, ana program ve Hailo duman testi (`src/vision/pi_donanim.py`, `src/vision/insan_tespiti.py`)

Tam kontrol: 109 passed, 1 skipped (grubun 13 testi, 7 test fonksiyonunda — çıkış kodları testi 7 durumla parametreli — + mevcut 96; atlanan Hailo duman testi). Grup testleri: `.venv/bin/pytest -q tests/test_insan_tespiti.py tests/test_hailo_duman.py` → 13 passed, 1 skipped (`hailo_platform yok (CI/laptop); Pi'de çalışır`). Testler sahte kamera ve sahte modelle gerçek `HamKayit`/`ParcaliMjpegYazici`/`TespitKaydi`'yı `tmp_path`'te çalıştırır; HEF `tmp_path`'te sahte bir dosyadır (`--hef` + `--sha256`). picamera2, libcamera, hailo_platform, kamera ve Hailo gerekmez; Pi'de de (deploy'un `pytest -q`'su) gerçek kamera ve Hailo'ya dokunmazlar.

Elle deneme (laptop, `scratchpad`, commit'lenmedi): `picamera2`, `libcamera` ve `hailo_platform` yerine sahte modüller `sys.modules`'a konup `kamera_ac`, `PiKamera.kaydi_baslat/kare_al/kaydi_durdur/kapat` ve `hailo_ac/cikar/kapat` bir kez çalıştırıldı: lores yedeğine düşme, `start_encoder` → bağdaştırıcı → `pts.txt` (`0.000`, `33.333`) ve `KayitBasladi(pts_sifiri_ns=firsttimestamp·1000)`, `stop_encoder`'ın bir kez çağrılması, Hailo'nun `activate` → `InferVStreams` → `VDevice` sırasıyla bırakılması görüldü. Komut satırından `--esik 3` → 2, HEF yokken → 3 (mesajda `wget`/`sha256sum`).

### Kararlar

- **Çıkış kodları tek yerde:** `insan_tespiti.CikisKodu(IntEnum)`. Spec madde 9 ile birebir; Grup 9'un `RestartPreventExitStatus=2 3 4 5` testi bu sabitleri okur.

  | Kod | Ad | Ne zaman | Eşlenen istisna |
  |---|---|---|---|
  | 0 | `NORMAL` | SIGINT/SIGTERM ile durma; `--help` | — |
  | 1 | `CALISMA_HATASI` | Beklenmeyen hata, döngüdeki `NmsBicimHatasi`, kamera meşgul olmayan nedenle açılamadı (`KameraHatasi`), `ekran: acik` ama Wayland soketi yok (`EkranHatasi`) | `Exception` (yalnızca donanım açılışı ve döngü etrafında) |
  | 2 | `AYAR` | Ayar dosyası, `--ayarla`, kısa bayrak hatası; argparse hatası | `ValueError` **yalnızca** `ayarlari_argumanlardan_yukle` etrafında; argparse `SystemExit(2)` |
  | 3 | `HEF` | HEF yok / sha256 tutmuyor; HEF yüklenemiyor ya da tek giriş (640x640x3) / tek çıkış değil | `HefHatasi`, `HefUyumsuzHatasi` |
  | 4 | `KAMERA_MESGUL` | Kamera başka süreçte | `KameraMesgulHatasi` |
  | 5 | `HAILO` | Hailo cihazı yok/meşgul, ağ etkinleştirilemedi, `hailo_platform` yok | `HailoHatasi` |

- **Grup 4'ten devreden nokta 1 (`NmsBicimHatasi` bir `ValueError`):** `ValueError` yalnızca ayar yükleme adımında 2'ye eşlenir. Döngüdeki biçim hatası genel `Exception` dalına düşer → 1 (servis yeniden başlatır), JSONL'e `bitis` (`hata: NmsBicimHatasi: ...`) yazılır. Test `nms_bicimi_bozuk` durumu bunu kontrol eder. Sonuç: HEF çıktı biçimi gerçekten farklıysa servis 3 s'de bir yeniden başlar; bunu duman testi (Grup 11.2) deploy sırasında yakalar.
- **Grup 7'den devreden nokta 2 (`EkranHatasi`):** 1'e eşlendi (masaüstü sonradan açılabilir, systemd yeniden denesin). `acik` elle kullanım içindir; servis `otomatik` ile çalışır. **Grup 9 / README için:** çıkış kodları tablosunda 1'in açıklamasına "`ekran: acik` ve Wayland soketi yok" eklenmeli.
- **`HefUyumsuzHatasi` → 3 (spec'e ek):** spec 3'ü "HEF yok ya da sha256 tutmuyor" diye tanımlar; sha256'sı doğrulanmış ama yapısı uyumsuz bir HEF (yalnızca `--hef` ile verilen listede olmayan dosyada olası) da HEF sorunudur ve yeniden başlatma düzeltmez, bu yüzden 3. `HEF()` yükleme hatası da buna dahildir.
- **Hata eşleme sezgileri (`pi_donanim`, Pi'de 11.9'da doğrulanacak):**
  - Kamera: `Picamera2()` ya da yapılandırma/başlatma sırasında gelen istisnanın **bütün zinciri** (`__cause__`/`__context__`) taranır; tip adı ya da metin `busy` veya `failed to acquire` içeriyorsa `KameraMesgulHatasi`, değilse `KameraHatasi` (mesajda `rpicam-hello --list-cameras` önerisi). Gerekçe: picamera2 libcamera'nın `Failed to acquire camera: Device or resource busy` hatasını `Camera __init__ sequence did not complete.` ile sarar.
  - Hailo: `VDevice()`, `configure`, `InferVStreams`, `activate` hataları `HailoHatasi`'dır. `mesgul` alanı: zincirde `OUT_OF_PHYSICAL_DEVICES` / `not enough free devices` / `busy` var **ve** `/dev/hailo*` mevcut. Cihaz yokken HailoRT'un aynı durumu verebileceği düşünülerek cihaz dosyasına bakılır. `mesgul` çıkış kodunu değiştirmez (ikisi de 5); yalnızca mesajı ve duman testinin `skip` kararını belirler.
  - Mesajlar ne yapılacağını söyler. Kamera meşgul: `sudo systemctl stop kamera-kayit`, `systemctl --user stop insan-tespiti`, `pgrep -af 'rpicam|python'`; "program servisleri kendisi durdurmaz". Hailo: `systemctl --user stop insan-tespiti`, `ls /dev/hailo0`, `hailortcli scan`.
- **Başlangıç sırası** (spec): ayarlar → HEF sha256 → ekran kararı (`WAYLAND_DISPLAY` gerekiyorsa ortama yazılır) → kamera → Hailo → ham kayıt → JSONL (`baslik` + bekleyen kayıt olayları). Ekran beklemesi (en çok 30 s) sırasında sinyal gelirse bekleme bitince kamera açılmadan 0 ile çıkılır (systemd `TimeoutStopSec=15`'te öldürse de açık kaynak yoktur).
- **Kapanış sırası** (`_Calisma.kapat`, her adım ayrı `try`; bir adımın hatası loglanır, sonrakiler yapılır):
  1. `HamKayit.kapat(sebep)`: `DURDUR (sebep)` → **kodlayıcı** (`stop_encoder`) → **dosyalar** (parça + `pts.txt` `flush` + `os.fsync`, klasör `fsync`) → `DURUM` → `BITTI`.
  2. Kalan kayıt olayları (`durdu`) JSONL'e.
  3. **Önizleme** (`stop_preview`) → **kamera** (`stop` + `close`; picamera2'nin kendi `close()` sırasıyla aynı).
  4. **Hailo** (`activate` → `InferVStreams` → `VDevice.release`, `ExitStack` ile ters sıra).
  5. JSONL **`bitis`** (sebep: `sinyal (SIGINT)` / `sinyal (SIGTERM)` / `hata: ...` / `kamera meşgul` vb.) ve dosyanın kapanışı (`flush` + `fsync`).
  Açılışta bir adım hata verirse yalnızca açılmış olanlar aynı sırayla kapanır (ör. Hailo meşgulken önizleme + kamera). Test `["kodlayici", "dosyalar", "onizleme", "kamera", "hailo"]` sırasını, "dosyalar"ı önizleme kapanırken `kayit.log`'un `BITTI` ile bitmesinden çıkararak kontrol eder.
- **Sinyaller:** `sinyalleri_bagla(durma)` SIGINT ve SIGTERM'ü `DurmaIstegi`'ne bağlar, eski işleyicileri geri yükleyen fonksiyonu döndürür; yalnızca `main()` kurar (`calistir` testlerde sinyal kurmaz). İşleyici log yazmaz (logging kilidi), yalnızca bayrağı işaretler; döngü bir sonraki karede görür. Kamera takılırsa (`capture_request` dönmezse) döngü bayrağı göremez; systemd 15 s sonra öldürür (bilinen kamera zaman aşımı sorunu, m02).
- **Grup 6'dan devreden nokta 4 (`pts_sifiri_ns_oku` hatası):** bağlantı `pts_sifiri_ns_oku=lambda: kodlayici_zamani_ns(kamera.kodlayici_ilk_zaman_us())` (`PiKamera.kodlayici_ilk_zaman_us` = `encoder.firsttimestamp`, kodlayıcı yoksa `None` → `ValueError`). `Output` bağdaştırıcısı kareyi `pi_donanim.kareyi_yaziciya_ilet` ile verir: yazıcının istisnası kodlayıcı iş parçacığına geçmez, `logging.exception` ile loglanır ve kayıt `kodlayıcı bağlantı hatası: <tip>: <mesaj>` sebebiyle durdurulur; ana döngü bunu `KayitDurdu` olarak JSONL'e yazar, tespit sürer. Sonraki kareler sessizce yok sayılır (tek traceback; testte kontrol edilir). Bağdaştırıcı sınıfı, `Output` fonksiyon içinde import edildiği için `_cikis_bagdastiricisi` fabrikasında tanımlıdır; iletme mantığı CI'da test edilebilsin diye ayrı fonksiyondur.
- **Grup 5/6'dan devreden nokta 5 (kayıt kapalıyken JSONL adı):** `sonraki_oturum_adi(kayit.kok, şimdi) + "_kayitsiz"` (`KAYITSIZ_EKI`), örnek `oturum_0007_20261205_101500_kayitsiz.jsonl`. Klasör açılmaz; `baslik.oturum_klasoru` `null`. Gerekçe: ad, ham kayıt oturumlarının sırasında nerede olduğunu gösterir; ek, karşılık gelen bir kayıt klasörü olmadığını açıkça söyler (sonraki gerçek oturum aynı numarayı farklı saatle alır, ek olmadan aynı numaralı iki JSONL karıştırılabilirdi). Spec madde 7'deki "oturum adı ham kayıt klasörünün adıyla aynıdır" kuralı yalnızca kayıt açıkken geçerlidir.
- **Başlangıçta disk azsa:** `HamKayit` oturum klasörünü açar, `kayit.log`'a `HATA: yetersiz disk alanı (...)` yazar, kodlayıcı başlatılmaz. JSONL adı bu klasörün adıdır, `baslik.oturum_klasoru` bu klasördür (içinde yalnızca `kayit.log`). Kayıt olayı olarak yalnızca `{"olay":"durdu","sebep":"yetersiz disk alanı (X MB < Y MB)"}` yazılır, `basladi` yoktur; okuyan araç "`basladi` olmadan `durdu` = kayıt hiç başlamadı" diye yorumlar. Testte kontrol edilir. Kapanışta `kayit.kapat` bir şey yazmaz (kayıt hiç başlamadı).
- **Grup 4'ten devreden nokta 6 (lores kanal sırası):** seçim yalnızca `pi_donanim.py`'nin başındaki iki sabittedir: `LORES_BICIMI = "BGR888"` ve `LORES_BELLEK_SIRASI = "RGB"` (o biçimin bellekte verdiği sıra; yorumda "PI'DE DOĞRULANACAK (Görev 11.5)"). `lores_rgb_yap` kareyi modelin beklediği RGB'ye getirir: bellek sırası `"BGR"` ise `cv2.COLOR_BGR2RGB`, yedek `YUV420` ise `cv2.COLOR_YUV2RGB_I420`. 11.5'te ölçüm farklı çıkarsa yalnızca bu iki sabit değişir; başka yerde kanal değiştirilmez. Ayar (YAML) anahtarı yapılmadı: Grup 3'ün şemasını değiştirirdi ve bu bir kullanıcı seçimi değil donanım gerçeğidir.
- **Lores yedeği:** `configure` `BGR888` lores ile hata verirse uyarı loglanır ve aynı yapılandırma lores `YUV420` ile denenir. Hangi biçimin seçildiği `camera_configuration()["lores"]["format"]`'tan okunur (`PiKamera.lores_bicimi`), başlangıç log'unda ve JSONL başlığındaki kamera yapılandırmasında görünür. YUV420'de satır adımı genişliğe eşit olmalı (640 hizalı); değilse açık hata.
- **Kamera yapılandırması:** ana `YUV420` (`ANA_BICIM` sabiti; QtGL gösteremezse 11.8'de `XBGR8888` yapılır), `sensor={"output_size": ...}`, `buffer_count` ayardan, `FrameDurationLimits = round(1e6 / fps)` (30 → 33333 µs), `AfMode = libcamera.controls.AfModeEnum.Manual`, `LensPosition` ayardan, `display="main"`, `encode="main"`. Önizleme `configure`'dan sonra, `start()`'tan önce açılır: `Preview.QTGL` (`width/height = ekran.pencere_*`) ya da `Preview.NULL`. Başlangıçta bir kez `capture_metadata()["ScalerCrop"]` okunur (okunamazsa `null` + uyarı). Gerçek boyutlar, sensör yapılandırması, `ScalerCrop` ve `buffer_count` tek satırda loglanır.
- **Kare alma:** `capture_request()` → `make_array("lores")` açıkça kopyalanır (`np.array(..., copy=True)`; `make_array` zaten kopya döndürür ama sürüm farkına karşı) → `SensorTimestamp` → `release()` (`finally`). Kanal/biçim çevrimi request bırakıldıktan sonradır.
- **Kodlayıcı:** `JpegEncoder(q=kayit.kalite)`, `start_encoder(kodlayici, bağdaştırıcı, name="main")`. `kaydi_durdur` bir bayrakla tekrar çağrıya karşı korunur (disk durması ve kapanış ikisi de çağırabilir). `outputframe(frame, keyframe=True, timestamp=None, packet=None, audio=False)` imzası 0.3.x kaynağındandır.
- **Hailo:** m02 sırası, görev 8.3'teki gibi `VDevice` → `HEF` → `configure` → `InferVStreams` → `activate` (m02 örneğinde HEF `VDevice`'ten önce yükleniyordu; önce cihaz açılınca meşgul durumu HEF ayrıştırılmadan görülür). Giriş UINT8, çıkış FLOAT32. Giriş/çıkış adları `get_input_vstream_infos()` / `get_output_vstream_infos()`'tan; tek giriş `(640, 640, 3)` ve tek çıkış değilse `HefUyumsuzHatasi`. `cikar(giris)` = `infer({giris_adi: giris[np.newaxis]})[cikis_adi][0]`. `VDevice` m02'deki gibi parametresiz açılır.
- **Döngü:** kare alma → letterbox → `cikar` → `nms_ayristir` + `ana_akisa_donustur` (ana boyut kameranın gerçek değeri) → `kare_yaz` → (pencere varsa ve `kare_no % overlay_her_n_kare == 0`) `overlay_ciz` + `set_overlay` → özet → `kayit.periyodik()` + kayıt olayları JSONL'e. Overlay süresi JSONL'e girmez (`sureler_ms` dört aşamadır), saniyelik özete `overlay` aşaması olarak girer. Overlay'deki FPS son özetin FPS'idir (ilk saniye `-`). Penceresiz modda overlay çizilmez.
- **Protocol'ler** `insan_tespiti.py`'dedir (`Kamera`, `Model`); kare veri tipi `KameraKaresi` ve hata tipleri `pi_donanim.py`'dedir (döngüsel import olmasın diye). `calistir(argv, *, kamera_ac, model_ac, durma, ortam)` testte sahteleri alır; varsayılanlar `pi_donanim.kamera_ac` / `pi_donanim.hailo_ac` / `os.environ`. `main()` loglamayı (`%(levelname)s %(name)s: %(message)s`; zaman damgasını journal ekler) ve sinyalleri kurar.
- **Servis adı:** `TESPIT_SERVISI = "insan-tespiti"` (`insan_tespiti.py`), `pi/deploy/deploy.py`'deki `insan-tespiti.service` ile aynı unit. Grup 9 unit dosyası bu adla yazılmalı.

### Spec ile görev listesi / koordinatör notları arasındaki farklar

- **Duman testinde HEF yokken FAIL (spec ve görev 8.2'ye uyuldu).** Koordinatör notu "HEF yoksa da `skip`" diyordu; spec madde 10 ve görev 8.2 "HEF yoksa FAIL verir; mesajda indirme adresi yazar" diyor ve Grup 11.2 duman testinin **atlanmadan** çalışmasını bekliyor. Gerekçe: deploy, modelin indirilmediğini `sonuc=FAIL` ile göstermeli; `skip` olsaydı deploy `TAMAM` derdi ve servis açılışta 3 ile dururdu. Değiştirmek istenirse tek satırdır (`pytest.fail` → `pytest.skip`). Hailo meşgulse `skip`, `hailo_platform` yoksa (CI/laptop) modül `skip` olur.
- Duman testi HEF sha256'sını da doğrular (`hef_dogrula`); tutmuyorsa yine FAIL (aynı mesaj).
- Görev 8.8'deki `git add` listesinde bu notlar dosyası yok; kural 11 gereği commit'e eklendi.
- Grup 3–7 modüllerinde değişiklik yapılmadı.

### Açık noktalar (Grup 9 ve Grup 11 için)

- **Grup 9 / README:** çıkış kodu 1'in açıklamasına `ekran: acik` + soket yok ve kamera bulunamadı (`KameraHatasi`) eklenmeli; 3'ün açıklamasına "HEF yapısı uyumsuz". Unit adı `insan-tespiti`.
- **11.5 (lores):** `BGR888` Pi 5'te kabul ediliyor mu (değilse log'da "YUV420 + cv2.cvtColor yedeği" uyarısı görünür), bellek sırası gerçekten R,G,B mi. Sonuca göre `LORES_BICIMI`/`LORES_BELLEK_SIRASI` ve yorum "doğrulandı (tarih)" yapılır.
- **11.6:** başlangıç log satırındaki gerçek boyutlar, `sensor` ve `ScalerCrop`.
- **11.7:** `JpegEncoder`'ın YUV420'yi doğrudan kodlaması, `outputframe` imzası, `firsttimestamp`'in µs ve mutlak olması (JSONL `basladi.pts_sifiri_ns` = `firsttimestamp`·1000 ile ilk `kare.sensor_ts_ns` karşılaştırılır), `start_encoder(..., name="main")`'in kabul edilmesi.
- **11.8:** QtGL'in YUV420 ana akışı göstermesi, `set_overlay` maliyeti; `stop_preview` → `stop` → `close` sırasının hatasız olması.
- **11.9:** kamera meşgulken (`rpicam-hello -t 0`) ve Hailo meşgulken (servis ya da ikinci süreç) istisnaların tipi/metni; çıkış kodu 4 ve 5; duman testinin Hailo meşgulken `skip` etmesi (`mesgul` sezgisi `/dev/hailo*`'ya da bakar). Sezgi tutmazsa `_KAMERA_MESGUL_IPUCLARI` / `_HAILO_MESGUL_IPUCLARI` güncellenir.
- **Hailo `VDevice()` varsayılan parametreleri:** HailoRT 4.23'te varsayılan zamanlayıcı etkinse elle `activate` reddedilebilir; m02 örneği aynı sırayla Pi'de çalıştığı için böyle bırakıldı. Duman testi (11.2) ilk denemede gösterir.
- **NMS çıktı yapısı** (Grup 4 açık noktası): duman testi sıfır kareyle `nms_ayristir`'dan geçirir; boş sınıflar `(0, 5)` değilse burada FAIL olur.
- Kamera takılırsa (`capture_request` dönmezse) sinyal döngüde görülmez; kapanışı systemd'nin `TimeoutStopSec=15` SIGKILL'i yapar (ham kayıt dosyalarının son kısmı `fsync`'siz kalabilir). Gerekirse `capture_request` zaman aşımı Grup 12'de değerlendirilir.

## Görev Grubu 9 — Kullanıcı servisi, `kur.sh`, repo hijyeni ve README (`pi/insan-tespiti/`)

Tam kontrol: 113 passed, 1 skipped (grubun 4 testi + mevcut 109; atlanan Hailo duman testi). Grup testleri: `.venv/bin/pytest -q tests/test_servis_dosyalari.py` → 4 passed. Unit `configparser` ile (`interpolation=None`, `%h` yüzünden; `optionxform=str`) okunur; `kur.sh` yalnızca `bash -n` ile denetlenir, gerçek systemd'ye dokunulmaz.

Elle denemeler (laptop, commit'lenmedi):
- `shellcheck` 0.9.0 (laptopta apt'den kurulu; CI'ya ve `VERSIONS.md`'ye eklenmedi): uyarı yok. `bash -n`: hata yok.
- `systemd-analyze --user verify` (systemd 255, unit'in scratchpad'deki kopyasıyla): hata yok.
- `kur.sh`, `HOME` scratchpad'e çevrilip `systemctl`/`sudo`/`raspi-config` için `PATH`'e konan sahte komutlarla çalıştırıldı: dört adımın sırası, `multi-user.target` + autologin yokken B4 çağrısı ve yeniden başlatma uyarısı, `kamera-kayit` etkin/çalışırken `sudo systemctl disable --now`, kurulu değilken atlama, linger yokken `sudo loginctl enable-linger`, unit'in `~/.config/systemd/user/`'a kopyalanması; repo beklenen yolda değilken 1 ile durma görüldü. Laptoptaki gerçek `~/.config/systemd/user/` değişmedi.

### Kararlar

- **Unit (`pi/insan-tespiti/insan-tespiti.service`):** spec madde 9'daki ayarlar aynen: `WorkingDirectory=%h/Desktop/Projects/Auto-Follow/Vision`, `ExecStart=%h/.../.venv/bin/python -m vision.insan_tespiti --ayar config/tespit/pi.yaml` (göreli yol `WorkingDirectory`'ye göre), `KillSignal=SIGINT`, `TimeoutStopSec=15`, `Restart=on-failure`, `RestartSec=3`, `RestartPreventExitStatus=2 3 4 5`, `[Unit] StartLimitIntervalSec=0`, `WantedBy=default.target`. PR #9'daki `User=`/`Group=`/`SupplementaryGroups=video` (kullanıcı servisinde gereksiz/verilemez), `After=local-fs.target` (kullanıcı yöneticisinde yok) ve `Nice=-5` alınmadı.
  - Ek: `Environment=PYTHONUNBUFFERED=1` (log satırları journal'a gecikmeden düşsün). Spec'te yok, davranışı değiştirmez.
- **Servis adı üç yerde aynı** ve testle bağlı: unit dosya adı `insan-tespiti`, `vision.insan_tespiti.TESPIT_SERVISI`, `deploy.TESPIT_SERVISI` (`insan-tespiti.service`); `kur.sh` de `insan-tespiti.service` adını kullanır.
- **`RestartPreventExitStatus` testi** `CikisKodu.AYAR/HEF/KAMERA_MESGUL/HAILO` kümesiyle birebir karşılaştırır ve 1'in listede olmadığını kontrol eder.
- **`kur.sh`:** `set -euo pipefail`; root ile çalıştırılırsa durur. Ön kontroller (hiçbir şey değiştirmez): betik `~/Desktop/Projects/Auto-Follow/Vision` içinde mi (unit bu yolu kullanır), `.venv/bin/python` var mı (yoksa "önce deploy edin"), `systemctl --user` kullanıcı oturumuna ulaşıyor mu. Sonra spec sırası:
  1. `systemctl get-default` = `graphical.target` **ve** `/etc/lightdm/lightdm.conf` ya da `lightdm.conf.d/*.conf`'ta `autologin-user=<kullanıcı>` → atla; değilse `sudo raspi-config nonint do_boot_behaviour B4` ve sonda "yeniden başlatın" uyarısı. `raspi-config` yoksa durur.
  2. `systemctl cat kamera-kayit.service` başarılıysa: `disabled` ve çalışmıyorsa atla, değilse `sudo systemctl disable --now kamera-kayit.service`. Dosyaları silinmez.
  3. `/var/lib/systemd/linger/<kullanıcı>` varsa atla, yoksa `sudo loginctl enable-linger <kullanıcı>`. `sudo` ile: polkit SSH oturumunda parola isteyebilir; linger bir sistem ayarıdır.
  4. `install -D -m 644` ile `${XDG_CONFIG_HOME:-~/.config}/systemd/user/`'a kopyala, `systemctl --user daemon-reload`, `enable`; servis başlatılmaz, başlatma/durum/log komutları basılır.
  Yapılmış adımlar atlandığı için ikinci çalıştırma `sudo` istemez (12.1'de denenecek). Hata çıkış kodu 1; ayrıntılı kod tablosu yapılmadı (insan çalıştırır, mesaj Türkçe ve ne yapılacağını söyler).
- **`kur.sh`'ta ayrıca onay sorusu yok.** Spec ve görevler istemiyor; onay, kullanıcının betiği çalıştırmasıdır (Grup 12.1 "kullanıcı onayıyla"). Soru eklenseydi SSH üzerinden tty'siz çalıştırma takılırdı. Her adım ne yaptığını basar.
- **PR #9 dosyaları bu branch'e taşınmadı.** `kur.sh` `kamera-kayit`'i yalnızca systemd üzerinden tanır (Pi'deki kurulumu); PR #9'un dosyalarına başvurmaz.
- **`.gitignore`:** görevdeki `*.hef`, `*.mjpeg`, `*.jsonl`'e ek olarak `*.mkv` (`mkv_yap.sh` çıktısı), `oturum_*/`, `pts.txt`, `kayit.log`, `deploy.log` eklendi (kural 9; çıktılar varsayılan olarak repo dışında, ayarla repo içine yönlendirilirse diye). `git ls-files -ci --exclude-standard` boş: izlenen hiçbir dosya ignore olmadı. Etkisi: bu dosyalar Pi klonunda oluşsa bile deploy'un "kirli ağaç" kuralını (14) tetiklemez.
- **README "Raspberry Pi 5" bölümü:** mevcut elle kurulum korunup deploy aracının bu adımları yaptığı not edildi. Yeni alt bölümler: Deploy (kullanım, Pi adımları, `deploy.log`, deploy'dan sonra elle yeniden başlatma, çıkış kodları), Model dosyası (HEF; `wget` + `sha256sum`, tam sha256'lar `config/tespit/pi.yaml`'den, "geçici/deneme, madde 7 kararı değil"), İnsan tespiti programı (elle çalıştırma, çıktı yerleri, JSONL'in ICD olmadığı, program çıkış kodları), Açılışta otomatik başlama (`kur.sh`, `systemctl --user` / `journalctl --user`, PR #9 masaüstü önerisinin yerine geçme notu), Eski `kamera-kayit` servisine geri dönüş. Bağımlılık tablosuna `requirements/pi-test.txt` satırı eklendi. Hailo sürüm satırı yazılmadı (bu branch'te yok; Hailo sürüm PR'ının işi).
  - **Deploy kodu tablosu `deploy.CIKIS_ACIKLAMALARI`'ndan üretildi**; test her `| <kod> | <açıklama> |` satırını, program tablosu için her `| <kod> | \`<CikisKodu adı>\` |` satırını README'de arar. Açıklama kodda değişirse test README'yi güncellemeyi hatırlatır.
  - Program kodu 1'in açıklamasında Grup 8'in istediği durumlar var (NMS biçim hatası, `KameraHatasi`, `ekran: acik` + soket yok); 3'te "yüklenemiyor ya da yapısı uyumsuz".
  - Qt çökmesi için geçici çözüm (`ekran: kapali`) README'de `systemctl --user edit` drop-in'iyle anlatıldı: Pi klonundaki `config/tespit/pi.yaml`'i değiştirmek deploy'u 14 ile durdururdu. Geri alma `systemctl --user revert`.

### Spec ile görev listesi arasındaki fark

- Yok. Görev 9.7'deki `git add` listesinde bu notlar dosyası yok; kural 11 gereği commit'e eklendi.

### Açık noktalar (Grup 12 için)

- 12.1: Trixie/labwc'de autologin'in hâlâ `/etc/lightdm/lightdm.conf`'ta `autologin-user=` ile tutulduğu ve B4'ün bunu ayarladığı varsayıldı (spec "Pi'de doğrulanacak"). Değilse `kur.sh` her çalıştırmada B4'ü yeniden çağırır (zararsız ama gereksiz); kontrol buna göre düzeltilir.
- 12.1: `kamera-kayit` Pi'de `/etc/systemd/system/` altında; `systemctl cat` ile bulunması ve `disable --now` sonrası `/home/yusuf/ucus/` dosyalarının durduğu kontrol edilir.
- 12.1: SSH oturumunda `systemctl --user` erişimi (`XDG_RUNTIME_DIR`); linger açılmadan önceki ilk çalıştırmada da çalışmalı (SSH oturumu kullanıcı yöneticisini başlatır).
- 12.3: Linger ile servis masaüstünden önce başlar; Wayland soketi beklemesi (30 s) açılışta yetiyor mu, journal'dan bakılır.
- `shellcheck` CI'da çalışmıyor (görev "yeni araç eklenmez"); yalnızca `bash -n` testi var.

## Görev Grubu 10 — Test gözden geçirme ve boşluk analizi

Tam kontrol: 118 passed, 1 skipped (5 yeni test + mevcut 113; atlanan Hailo duman testi). Özelliğin testleri (görev 10.5 listesi): 113 passed, 1 skipped (önce 108 + 1). Test fonksiyonu sayısı (`test_ortam.py` hariç) 66 → 71; parametreli durumlarla 108 → 113. Yeni testler donanımsızdır (Pi, kamera, Hailo, ağ yok); Pi'deki deploy pytest'inde de kameraya ve Hailo'ya dokunmazlar.

### Gözden geçirme: spec madde 10 CI listesi ↔ testler

| Spec madde 10 | Test (dosya) | Durum |
|---|---|---|
| Letterbox gidiş-dönüş: 640x360, 1920x1080, tek sayılı dolgu | `test_letterbox.py` (3 fonksiyon, parametreli) | var |
| NMS: sınıf süzgeci, eşik sınırı, boş çıktı, bozuk yapı | `test_yolo_nms.py` (4) | var |
| Ayar doğrulama ve komut satırı override'ı | `test_tespit_ayarlari.py` (eksik/yanlış/bilinmeyen anahtar, `--ayarla`, kısa bayraklar) | var |
| sha256 doğrulaması ve mesajda indirme adresi | `test_tespit_ayarlari.py` (`hef_hatasi_...`, `hef_sha256_akisla...`) | var |
| JSONL satır biçimi ve özet istatistikleri | `test_tespit_kaydi.py` (8) | var; **pts eşleştirme kuralı eksikti** → yeni test 3 |
| Oturum numaralama | `test_ham_kayit.py` | var |
| Parçalı yazıcı: 60 s bölme, pts biçimi, disk eşiği | `test_ham_kayit.py` | var |
| Overlay: şekil, alfa, kutu pikselleri | `test_overlay.py` | var |
| Ekran kararı (sahte soket) | `test_overlay.py` (5) | var |
| Sahte döngü: JSONL içeriği ve çıkış kodları | `test_insan_tespiti.py` | var; **gerçekçi zamanla uçtan uca eşleşme ve döngü ortasında disk durması eksikti** → yeni test 1, 2. Servisin gerçek giriş noktası (`main()`, `python -m`) hiç çalıştırılmıyordu → yeni test 5 |
| Deploy: durma kuralları, log ve sıra no, requirements hash'i, pytest özeti | `test_deploy_pi_tarafi.py`, `test_deploy_laptop.py` | var; **import kontrolü durması (19) ve Pi'de çalışan kontrol kodu test edilmiyordu** → yeni test 4 |

Mevcut uçtan uca test (`test_kisa_dongu_jsonl_kayit_ve_overlay`) pts eşleşmesini sınıyordu, ama sensör zamanları 1000 ns'nin katıydı (`KARE_ARALIGI_NS = 33_333_000`, yorumu: "µs'ye tam bölünür") ve beklenen değer `pts_ms` ile değil testte elle hesaplanıyordu; bu yüzden aşağıdaki hata görünmüyordu.

### Eklenen testler (5)

1. `test_insan_tespiti.py::test_jsonl_karesi_pts_txt_satiri_ve_parca_icindeki_kareyle_birebir_eslesir`: Görev 10.3'ün ilk maddesi. Sahte `KayitliKamera` picamera2 kodlayıcısı gibi çalışır: her sensör karesini `int(SensorTimestamp / 1000)` µs ile ve ilk kareye göre farkla yazıcıya verir, tespite yalnızca her 2. kareyi verir (tespit kare atlar, kayıt atlamaz). Sensör zamanları 1000'in katı değildir ve ns kısmı 000–999 arasında dolaşır. `kayit.parca_suresi_s=0.1` ile 12 tespit karesi, 24 kayıt karesi ve 6 parça oluşur. Her JSONL `kare` için:
   - `pts_ms(sensor_ts_ns, basladi.pts_sifiri_ns)` değerinin `pts.txt`'de tam bir satıra karşılık geldiği,
   - `parca_acildi` olaylarından dosya ve parça içi sıranın bulunduğu,
   - o dosyadaki o sıradaki JPEG'in gerçekten bu kare olduğu (sahte JPEG sensör zamanını taşır)
   kontrol edilir. Sonuç: JSONL `kare_no`'su değil, pts eşleşir (tespit kare atladığı için).
2. `test_insan_tespiti.py::test_kayit_disk_nedeniyle_durunca_tespit_ve_jsonl_surer`: Görev 10.3'ün ikinci maddesi. `insan_tespiti.HamKayit`, sahte saat ve sahte boş alanla kurulacak şekilde `monkeypatch` ile sarılır. 4. tespit karesinden sonra disk eşiğin altına iner. Kontrol edilenler:
   - JSONL'de tek `durdu` (`disk doluyor: 100 MB`) satırı vardır; ondan önce 4, sonra 6 `kare` satırı gelir; `bitis` 10 kare ile yazılır.
   - Kodlayıcı bir kez durur; kapanışta ikinci kez durdurulmaz.
   - `pts.txt`'de 8 kare vardır.
   - `kayit.log`'da tek `DURDUR (disk doluyor: 100 MB)` satırı vardır ve dosya `BITTI` ile biter.
   - Çıkış kodu 0'dır.
3. `test_tespit_kaydi.py::test_pts_ms_kodlayici_gibi_mikrosaniyeye_keser_ve_pts_txt_satirini_verir`: Eşleştirme kuralının birim testi. ns kısmı 0, 1, 499, 500 ve 999 iken `kare_pts_us`, picamera2'nin `int(ts / 1000) − firsttimestamp`'ine eşittir. `f"{pts_ms:.3f}"` de `pts_metni(...)` ile aynıdır. Kayıt başlamadan önceki karenin pts'i negatiftir.
4. `test_deploy_pi_tarafi.py::test_import_kontrolu_basarisizsa_durur_ve_kontrol_kodu_surumleri_denetler`:
   - Sahte komutla: import kontrolü başarısızsa çıkış kodu `CIKIS_IMPORT_HATASI` (19) olur, log'a `DURDU:import_hatasi` yazılır ve pytest çalışmaz.
   - Gerçek alt süreçle: Pi'de venv Python'unun çalıştırdığı `IMPORT_KONTROL_KODU`, `PYTHONPATH`'teki boş sahte `picamera2` ve `hailo_platform` modülleriyle çalıştırılır. Doğru sürümlerle 0 döner. Yanlış numpy sürümünde sıfır olmayan kodla çıkar ve `numpy X (beklenen Y)` yazar. Bu kod yalnızca Pi'de çalışıyordu; içindeki bir hata her deploy'u 19 ile durdururdu.
5. `test_servis_dosyalari.py::test_unit_komutu_gercek_giris_noktasindan_calisir_hef_yokken_3_ile_cikar`: Unit'teki `ExecStart` aynen çalıştırılır (`python -m vision.insan_tespiti --ayar config/tespit/pi.yaml`, `WorkingDirectory` = repo). Yalnızca yorumlayıcı bu ortamınkidir ve `HOME` boş bir klasöre çevrilir. Kontrol edilenler:
   - Çıkış kodu 3'tür.
   - stderr'de HEF yolu, `wget` ve `sha256sum` vardır.
   - Ev klasöründe dosya oluşmaz; HEF doğrulanmadan kamera, kayıt ve JSONL açılmaz.
   Böylece `main()` (loglama kurulumu, sinyal bağlama/geri alma, `sys.exit(int(kod))`) ve `python -m` giriş noktası ilk kez test edilmiş olur.

### Bulunan ve düzeltilen hata: JSONL ↔ `pts.txt` eşleşmesi (Grup 6 açık noktası)

- **Belirti:** Yeni test 1, düzeltmeden önce şu hatayla FAIL verdi: `AssertionError: (1, 33.334511)`. `pts_ms` 33.334511 verdi; 3 ondalığa yuvarlanınca `33.335` oluyor, `pts.txt`'te ise `33.334` var.
- **Sebep:** `pts.txt`'i yazan picamera2 kodlayıcısı mutlak sensör zamanını önce µs'ye **keser** (`int(ns / 1000)`, picamera2 `Encoder._timestamp`; GitHub `main` kaynağından okundu, 0.3.x ile aynı olduğu varsayıldı), sonra `firsttimestamp`'ten çıkarır. `pts_ms` ise farkı ns'de alıp 1e6'ya bölüyordu. Sonuç 3 ondalığa yuvarlanınca, `SensorTimestamp`'in ns kısmı ≥ 500 olan karelerde (yaklaşık yarısı) son hane +0,001 ms kayıyordu. `pts_sifiri_ns` hep 1000'in katıdır (`kodlayici_zamani_ns`), bu yüzden sorun çıkarma sırasında değil, yuvarlama ile kesme farkındadır.
- **Düzeltme** (en küçük değişiklik; JSONL alan adları ve `pts.txt` biçimi değişmedi):
  - `ham_kayit.kare_pts_us(sensor_ts_ns, pts_sifiri_ns) -> int` eklendi: `sensor_ts_ns // 1000 − pts_sifiri_ns // 1000`. Yeri `kodlayici_zamani_ns` ve `pts_metni`'nin yanıdır, çünkü µs kuralı orada. `pts_metni(kare_pts_us(...))` `pts.txt` satırını birebir verir.
  - `tespit_kaydi.pts_ms` artık `kare_pts_us(...) / 1000` döndürür, yani tam µs. `f"{pts_ms:.3f}"` satırın aynısıdır.
  - `pts_ms`'in docstring'i ("eşleştirmede aynı yuvarlama kullanılır") ve modül docstring'indeki formül düzeltildi: `pts (ms) = (sensor_ts_ns // 1000 − pts_sifiri_ns // 1000) / 1000`.
  - Yan etki: `pts_ms` artık negatif ya da tam sayı olmayan girdide `ValueError` verir (`_tam_sayi`). `src/`'de çağıranı yok; JSONL'den okunan değerler tam sayıdır.
  - `tespit_kaydi` artık `vision.ham_kayit`'ı import eder. Döngüsel import yoktur; `ham_kayit` yalnızca `tespit_ayarlari`'nı import eder.
- **Grup 13 için:** spec madde 7'deki "pts (ms) = (`sensor_ts_ns` − pts sıfırı) / 1e6" formülü ve görev 5.5'teki aynı ifade bu kurala göre güncellenmeli: µs'ye aşağı kesilir, yuvarlanmaz. Bu grupta spec'e dokunulmadı. Kesme kuralı Pi'de 11.7'de doğrulanır: ilk `kare.sensor_ts_ns` // 1000 = `firsttimestamp` olmalı ve bir JSONL karesi `pts.txt`'de bulunmalı.

### Bilinçli olarak bırakılan boşluklar

- **Yazma hatasıyla (`OSError`, ör. ENOSPC) kaydın durması ana döngüde test edilmedi.** Yazıcı birimi bunu `KayitDurdu` olayına çeviriyor, JSONL tarafı da disk durmasıyla aynı yolu izliyor (test 2). İstisnai kenar durumu sayıldı (görev 10.4).
- **Ekran beklemesi sırasında sinyal** gelince kamera açılmadan 0 ile çıkılması test edilmedi. Kısa bir dal; Pi'de açılış denemesinde (12.3) görülür.
- **`DURUM` satırının döngü içinde 30 s'de bir yazılması** ana döngü üzerinden test edilmedi; `HamKayit` biriminde var.
- **Deploy `venv` oluşturma hatası (17) ve `pip install -e` hatası (18)** ayrı test edilmedi. Aynı `DeployDurdu` yolunu izliyorlar; pip hatası (18) ve import hatası (19) testleri bu yolu kapsıyor.
- **Laptop ↔ Pi uçtan uca deploy** (gerçek ssh, git, pip) CI'da yok. Grup 2'de yerel bare depo ve sahte ssh ile elle denendi; gerçeği Grup 11.2'de yapılacak.
- **Donanım katmanının gerçek davranışı** (picamera2 `Output` imzası, `firsttimestamp` birimi, lores kanal sırası, hata eşleme sezgileri) CI'da test edilemez. Bunlar Grup 11'de Pi'de doğrulanacak. Yeni test 1'in sahte kodlayıcısı picamera2 kaynağındaki kuralı modeller; kural Pi'de farklı çıkarsa yalnızca `kare_pts_us` ile bu sahte değişir.

### Spec ile görev listesi arasındaki fark

- Görev 10.6 "yalnızca değişen/eklenen test dosyaları ve `tasks.md`" diyor. Hata düzeltmesi için `src/vision/ham_kayit.py` ve `src/vision/tespit_kaydi.py` de commit'e girdi; kural 11 gereği bu notlar dosyası da eklendi.

## Görev Grubu 11 — Pi'de deploy ve donanım doğrulamaları [Pi, ana oturum, kullanıcıyla]

Ayrıntılı sonuçlar: [`pi-dogrulama.md`](pi-dogrulama.md). Commit'ler: `c7b4116`, `16cf392`, `6c822fb`, `1f17c23`, `5f38764`.

### Kararlar

- **Önizleme Qt'si XWayland (`c7b4116`):** Pi'de `qtwayland5` kurulu değil. Qt `wayland` eklentisini seçince süreç 134 koduyla abort ediyordu; serviste 3 s'de bir yeniden başlama döngüsü olurdu.
  - Pencere açılırken program `QT_QPA_PLATFORM=xcb` ve `DISPLAY=:0` ayarlar; kullanıcının verdiği değer korunur.
  - Kullanıcı kararı: `qtwayland5` kurulmaz (yeni apt paketi ve kural 4 yükü getirirdi).
- **`hailort.log` ignore (`16cf392`):** HailoRT çalışma klasörüne (repo kökü) log yazıyor. Pi'deki ağaç kirli sayılıyor ve deploy 14 koduyla duruyordu.
- **`kamera.dondur_180` (`6c822fb`):** Masadaki kamera ters takılı. Varsayılan `false`; kullanıcı "sadece şu anlık" dedi, testlerde `--ayarla` ile açıldı. Drone'daki montaja göre YAML'de ayarlanmalı.
- **Lores biçimi `BGR888` (bellekte RGB) korundu:** Korelasyonla ölçüldü; aynı karede skor doğru sırada 0.906, ters sırada 0.872.
- **`ILK_PARCA_NO = 0` korundu:** Eski `kamera-kayit` oturumları `parca_0000` ile başlıyor.
- **Hata eşleme sezgileri değişmedi:** Kamera meşgul → 4, Hailo meşgul (`HAILO_OUT_OF_PHYSICAL_DEVICES`, 74) → 5.

### Sorunlar

- İlk deploy'da `hailort.log` eski commit'in `.gitignore`'unda yoktu; dosya elle `/tmp`'ye taşındı.
- Test videosundaki FPS takılmaları Grup 12'de incelendi.

## Görev Grubu 12 — Servis kurulumu ve Pi kabul testi [Pi, ana oturum, kullanıcıyla]

Ayrıntılı sonuçlar: [`kabul-testi.md`](kabul-testi.md). Commit'ler: `e564290`, `49394e5`, `5eeb589`, `f089847`.

### Kararlar

- **Tespit döngüsü disk I/O'sunu beklemez (`e564290`, kullanıcı kararı: "ikisini de düzelt"):**
  - Kök neden Pi'nin kök dosya sisteminin USB flash bellek olması.
  - Döngü ~3 s'de bir 66–700 ms takılıyordu; ham kayıtta kayıp yoktu.
  - JSONL `fsync`'i ayrı bir yazıcı iş parçacığına taşındı; ham kayıt yazıcısının olay kuyruğu ayrı bir kilide alındı.
  - Sonuç: 150 s'de 4461/4462 kare, 29 FPS altı saniye 0.
- **`buffer_count` 8 kaldı:** 8 ve 4'te ham kayıt kaybı 0. Fazla tampon yavaş diske pay bırakır.
- **`queue=True` kaldı:** `queue=False` gecikmeyi 43'ten 36 ms'ye indiriyor ama kod değişikliği; m10'a bırakıldı.
- **Log komutu `journalctl --user-unit` (`5eeb589`):** Raspberry Pi OS'ta journal kalıcı değil; `journalctl --user -u` "No journal files were found" diyor.

### Sorunlar

- **Ana döngüde kalan küçük takılmalar (düzeltilmedi):**
  - 30 s'lik `DURUM` satırı (`vcgencmd`, klasör boyutu, `kayit.log` flush): 30 s'de bir ~1–4 kare.
  - Kayıt dururken dosyaların `fsync`'i: tek seferlik ~2 kare.
- **Bir komutun reddedilmiş görünüp yine de çalışması:** 12.9'daki çökme ve kamera meşgul denemesi araçta "reddedildi" göründü ama Pi'de çalışmıştı; journal'dan anlaşıldı. Sonuçlar journal'dan okunup belgelendi.
- **`videolari_al.sh`'ın tamamı çalıştırılmadı:** Pi'deki 5.3 GB'lık kayıtları çekeceği için izin denetiminde reddedildi. Aynı `rsync` seçenekleriyle yeni oturumun küçük dosyaları çekildi.
  - Betik `insan-tespiti`'yi bilmiyor (PR #9'a not).
  - WiFi ~150 KB/s.
- **`raspi-config nonint get_*` SSH'ta takıldı:** Süreç sonlandırıldı. Açılış durumu lightdm ayarından okundu.
- **HDMI sıcak takma çalışıyor:** HDMI'siz açılıştan sonra kablo takılınca pencere monitöre geldi, servis yeniden başlamadı. Kablo bu kez `HDMI-A-2` girişindeydi; iki giriş de çalışıyor.

## Görev Grubu 13 — Dokümantasyon ve son kontrol

`orchestration.yml` bu grubu `implementer` alt ajanına veriyor. Ana oturumda yapıldı, çünkü Grup 11–12 bulguları ve kullanıcı kararları bu oturumdaydı; devretmek ayrıntı kaybettirirdi.

- `spec.md` güncellendi:
  - Uygulamadaki farklar: `pi-test.txt` notu, `dondur_180`, XWayland, pts formülü, JSONL yazıcı iş parçacığı, olay kilidi, `hailort.log`, journal komutu, seçilen `buffer_count`, HEF NMS eşikleri.
  - "Pi'de doğrulanacak" maddelerinin sonuçları ve `pi-dogrulama.md` / `kabul-testi.md` / bu dosyaya bağlantılar eklendi.
  - Kapsam değişmedi.
- Spec'teki öneri adların hepsi uygulamada aynen kullanıldı; ad güncellemesi gerekmedi.

## Özet: kararlar (bütün gruplar)

| Konu | Karar |
|---|---|
| Dosya ve modül adları | Spec önerileri aynen: `pi/deploy/{deploy,pi_tarafi}.py`, `requirements/pi-test.txt`, `config/tespit/pi.yaml`, `src/vision/{letterbox,yolo_nms,tespit_ayarlari,tespit_kaydi,ham_kayit,overlay,pi_donanim,insan_tespiti}.py`, `pi/insan-tespiti/{insan-tespiti.service,kur.sh}` |
| Program çıkış kodları | 0 normal, 1 çalışma hatası (servis yeniden başlatır), 2 ayar, 3 HEF, 4 kamera meşgul, 5 Hailo; unit'te `RestartPreventExitStatus=2 3 4 5` |
| Deploy çıkış kodları | Pi tarafı 0 ve 10–20; laptop 30–36, ssh hatası 255 → 35, Ctrl-C 130 |
| Ekran kararının yeri | Saf `overlay.ekran_karari` (sahte soketle test edilir). `insan_tespiti` kamerayı açmadan önce çağırır; pencere açılacaksa Qt ortamı (`QT_ORTAMI`: `xcb`, `DISPLAY=:0`) da orada ayarlanır |
| Parça numarası başlangıcı | `ILK_PARCA_NO = 0` (Pi'de eski oturumla doğrulandı) |
| `buffer_count` | 8 (kabul testi) |
| Lores biçimi | `BGR888` = bellekte RGB (Pi'de doğrulandı); yedek YUV420 + `cv2.cvtColor` |
| JSONL yazımı | Saniyede bir toplu, ayrı iş parçacığında `fsync`; ≤1 s kayıp |

## Test sayıları ve CI

- **Laptop tam kontrolü** (`ruff format`, `ruff check`, `pytest -q`): 123 passed, 1 skipped (Hailo duman testi `hailo_platform` olmadığı için skip). Grup 12'deki düzeltme 3 test ekledi (120 → 123).
- **Pi:**
  - Son kod deploy'u `deploy.log` no=0006 (`e564290`): 124 passed, skipped 0; duman testi çalıştı.
  - no=0007 (`49394e5`): 123 passed, 1 skipped; servis Hailo'yu tuttuğu için duman testi skip.
- **CI:** `ci (3.12)` ve `ci (3.13)`, branch'in bütün push'larında yeşil (son kontrol: `49394e5`, run 47648053346).

## Açık noktalar

**Repo sorumlusunun kararı**
- Kullanılan apt paketlerinin (`python3-picamera2`, `python3-pyqt5`, `python3-opengl`, `python3-kms++`, `python3-simplejpeg`, Hailo paketleri) kural 4 kapsamında `VERSIONS.md` / `docs/02` / `tech-stack.md`'ye yazılması. Sürümler `requirements/pi.txt` yorumunda.
- PR #9 (`ozellik/m00-pi-ucus-hazirligi`) ve Hailo sürüm PR'larıyla (Vision #10 vb.) merge sırası.
  - PR #9 README'sindeki "masaüstünü açılışta kapat" önerisi, iki PR'dan sonra merge edilen PR'da düzeltilir.
  - PR #9'daki `videolari_al.sh`'a `systemctl --user is-active insan-tespiti` kontrolü eklenmeli; yoksa yazılmakta olan oturumu yarım kopyalar.
- Donanım ve ağ:
  - Kök dosya sistemi ve kayıtlar USB 2.0 flash bellekte (yavaş, iowait ~%8); NVMe/SSD ya da A2 microSD önerilir.
  - WiFi 2.4 GHz'de ~150 KB/s, kayıt aktarımı için yetersiz.
- Kameranın drone'daki montajına göre `kamera.dondur_180` varsayılanı.

**Sonraki işler**
- m10 bağlandığında 2304x1296 (m10 kamera profili) ↔ 1920x1080 (bu spec'in kayıt pikseli) ölçek dönüşümü.
- m10'daki kontrol döngüsü için picamera2 `queue=False` (gecikme −7 ms).
- Ortak spec'ler (madde 3, 4, 5) yazılınca bu spec'in varsayımları güncellenir: piksel kuralı, JSONL alanları, zaman damgası.
- Ana döngüde kalan küçük takılmalar: 30 s'lik `DURUM` satırı ve kayıt durdurma `fsync`'i.

**Pi'de denenmeyenler**
- `raspi-config nonint do_boot_behaviour B4`'ün Trixie/labwc'de otomatik oturumu kurması (Pi zaten o durumdaydı).
- `videolari_al.sh`'ın tam çalıştırılması.
