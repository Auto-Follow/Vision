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
