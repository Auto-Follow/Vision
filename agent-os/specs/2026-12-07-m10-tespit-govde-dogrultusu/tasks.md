# Görev Listesi: m10 — Tespit çıktısının body frame görüş doğrultusuna dönüştürülmesi

Spec: `spec.md` · Gereksinimler: `planning/requirements.md` · Görsel yok (`planning/visuals/` boş).
Branch: `ozellik/m10-tespit-govde-dogrultusu` · Commit öneki: `2026-12-07-m10-tespit-govde-dogrultusu:` · PR başlığı: `[M10] ...`

Bu belgede `<spec>` = `agent-os/specs/2026-12-07-m10-tespit-govde-dogrultusu` (Vision reposunun kökünden).

## Genel Bakış

- Görev grubu sayısı: 10. Bunların 8'i laptopta/CI'da, 1'i Pi'de kullanıcıyla yapılır; 1'i uygulama notları ve son kontroldür.
- Toplam alt görev: 92 (10 üst görevin altında).
- Yeni ya da güncellenen CI testleri: Grup 1–7'de grup başına 2–8 test, boşluk analizinde (Grup 8) en çok 10 ek test. Hepsi donanımsızdır.
- Madde 10 bu işle tamamlanmış olmaz: m10'un SITL doğrulaması kapsam dışıdır (spec "Out of Scope").

### Önerilen sıradan sapmalar ve gerekçeleri

1. **JSONL v2 ile döngü entegrasyonu aynı grupta (Grup 7).** `ASAMALAR`'a `donusum` eklenince `kare_yaz` beş aşama ister. Bunun tek çağıranı `_Calisma.dongu`'dur. İkisi ayrı commit'lere bölünürse aradaki commit'te `tests/test_insan_tespiti.py` kırılır. Kural 10 her commit'in çalışan bir durum olmasını, yani önceki commit'e dönülebilmesini ister.
2. **Ana program iki gruba ayrıldı.** Grup 6 açılışı yapar: profil, eğim, ölçek, görüş alanı ve çıkış kodu 2. Grup 7 kare başına çıktıyı yapar. Açılış, JSONL biçimine dokunmadan bitirilip commit'lenebilir.
3. **Önizleme (Grup 5) entegrasyondan önceye alındı.** Saf bir değişikliktir; Grup 7 onu yalnızca çağırır.
4. **README, test boşluk analiziyle aynı grupta (Grup 8).** Agent OS şablonundaki test gözden geçirme grubu buraya kondu; tam kontrol ve push isteği de bu gruptadır.

### Çalışma yeri işaretleri

| İşaret | Anlamı |
|---|---|
| **[Laptop/CI]** | Laptopta yazılır ve doğrulanır. Testler CI'da (`ci (3.12)`, `ci (3.13)`) da çalışır. `picamera2`, `libcamera`, `hailo_platform`, kamera ya da Hailo cihazı **gerektirmez**. |
| **[Pi, ana oturum, kullanıcıyla]** | Gerçek Pi'de (`dronepi.local`) ana Claude oturumu tarafından, kullanıcıyla birlikte yürütülür; alt ajana verilmez. Pi'de sistem değiştiren adımlar kullanıcıya sorulmadan yapılmaz. |
| **(Kullanıcı, fiziksel)** | Kullanıcının elle yapması gereken adımdır: Pi'yi açmak, kadraja girmek, mesafe ölçmek, kamerayı yatay koymak, HDMI takmak ya da çıkarmak. Claude bu adımda kullanıcıya ne yapacağını açıkça söyler ve "hazır" demesini bekler. |

### Bütün gruplar için ortak kurallar

- **Branch kontrolü:** Her commit'ten önce `git -C /home/yusuf/Desktop/Projects/Auto-Follow/Vision rev-parse --show-toplevel` ve `git -C /home/yusuf/Desktop/Projects/Auto-Follow/Vision branch --show-current` çalıştırılır. Vision reposunda ve `ozellik/m10-tespit-govde-dogrultusu` branch'inde olunduğu doğrulanır. `main`'deysen commit atılmaz.
- **Dosyalar adıyla eklenir:** `git add <dosya> <dosya> ...` kullanılır; `git add -A` ve `git add .` kullanılmaz. İşe ait olmayan değişiklikler commit'e katılmaz. Her commit'e `<spec>/tasks.md`'deki işaretlemeler ve `<spec>/implementation/uygulama-notlari.md` eklenir.
- **Doğrulama ve commit kapısı ayrıdır:**
  - Grubun doğrulama adımı yalnızca o grubun testlerini çalıştırır.
  - Commit'ten önce proje kuralı gereği (Vision `CLAUDE.md`) tam kontrol çalışır: `.venv/bin/ruff format . && .venv/bin/ruff check . && .venv/bin/pytest -q` (Vision kökünde). Her commit bütün test takımını yeşil bırakır.
  - Commit mesajı biçimi: `2026-12-07-m10-tespit-govde-dogrultusu: Görev grubu <N> — <ne yapıldı>`.
- **Kullanıcı istemeden yapılmayanlar:** push, amend, rebase, `reset --hard` ve branch silme. Pi grubu (9) için push gerekir. Deploy aracı origin'de olmayan commit'i reddeder (`pi/deploy/deploy.py` adım 3, çıkış kodu 34) ve laptop çalışma ağacı kirliyse durur (kod 32). Push bu yüzden Grup 8'in sonunda **kullanıcıdan istenir**.
- **Doküman koddan geri kalmaz:** `<spec>/implementation/uygulama-notlari.md` Grup 1'de açılır. Her grup kendi kararlarını ve gerekçelerini, karşılaşılan sorunları ve test sayısını aynı commit'te bu dosyaya ekler. Öneri adlardan farklı bir ad seçilirse not edilir; `spec.md` Grup 10'da güncellenir. Pi sonuçları `<spec>/implementation/pi-dogrulama.md`'ye yazılır.
- **Kod kuralları:**
  - Kod Python 3.12 ve 3.13 uyumludur; 3.13'e özgü söz dizimi yoktur.
  - Ruff kuralları geçerlidir: 100 sütun, `py312`, `ANN` (testlerde muaf).
  - Herkese açık fonksiyonlarda tip ipucu ve docstring zorunludur.
  - Mesajlar Türkçedir ve ne yapılacağını söyler. Boş `except` yazılmaz; istisnalar `logging` ile loglanır. Kodda `if simulation:` dalı olmaz.
- **Üslup:**
  - `kamera_modeli.py` ve `gorus_dogrultusu.py`: mevcut ASCII Türkçe üslup (Türkçe karakter yok).
  - Yeni `tespit_donusumu.py` ve m00 modülleri (`insan_tespiti.py`, `tespit_kaydi.py`, `tespit_ayarlari.py`, `overlay.py`, `pi_donanim.py`): tam Türkçe karakterli.
  - Overlay'e çizilen metin ASCII kalır.
- **Değişmeyenler:**
  - `pikselden_govde_dogrultusu` ve `kamera_modeli_yukle` imzaları değişmez.
  - `config/kamera/sitl.yaml` değişmez.
  - Servis unit'i (`pi/insan-tespiti/insan-tespiti.service`) ve deploy aracı (`pi/deploy/`) değişmez.
  - Model girdisi (lores 640x360 → letterbox 640x640) değişmez.
- **Bağımlılıklar:** Yeni pip paketi eklenmez; CI workflow'u değişmez. `src/` hiçbir yerde `../` kullanmaz (kural 7). `../kamera/pi.yaml` yalnızca config verisinde geçer ve Vision reposunun içinde kalır. JSONL, video, `.ulg` ve log dosyaları repoya girmez (kural 9).
- **Test üslubu:**
  - Düz pytest fonksiyonları, Türkçe `snake_case` adlar ve dosya başında docstring kullanılır.
  - Uyarılar `caplog` ile, saatler sahte saatle test edilir.
  - Mevcut yardımcılar kullanılır: `SahteKamera`, `SahteModel`, `INSAN`, `calistir_sahteyle`, `model_olustur`, `ILIMLI_DISTORSIYON`.
- **Varsayımlar:** Spec'teki "Varsayımlar" bölümü kod yorumlarında, docstring'lerde ve README'de kesinleşmiş gibi yazılmaz. Bu bölüm şunları kapsar:
  - piksel kuralı ve −0.5 kaydırması;
  - frame'ler, orijin ve attitude'suz saf gövde FRD;
  - JSONL'in ICD olmaması, `secilen`'in hedef vektörü olmaması ve seçim kuralının geçiciliği;
  - görüş alanı, nominal iç parametreler ve montaj;
  - `SensorTimestamp` = CLOCK_MONOTONIC.

---

## Görev Listesi

### Saf geometri ve ayarlar

#### Görev Grubu 1: İç parametre ölçeği, montaj eğimi ve gövde açıları (m10 modüllerine ek) [Laptop/CI]
**Bağımlılık:** Yok (Grup 2 ve 3 ile paralel yapılabilir)

- [x] 1.0 Saf geometri fonksiyonlarını tamamla
  - [x] 1.1 `tests/test_kamera_modeli.py` ve `tests/test_gorus_dogrultusu.py` için toplam 2–8 odaklı test yaz:
    - **Ölçek:** Nominal 2304x1296 profil (fx = fy = 1773.925033, cx = 1152, cy = 648) 1920x1080'e ölçeklenir.
      - Beklenen: fx' = fy' ≈ 1478.271, cx' ≈ 959.917, cy' ≈ 539.917 (mutlak tolerans 1e-3).
      - Genişlik/yükseklik 1920/1080 olur, distorsiyon aynen kalır.
    - **Eşdeğerlik:** Köşelerde, kenar ortalarında ve merkezde aynı fiziksel nokta alınır (u₂ = (u₁ + 0.5)·s − 0.5; v için de aynı).
      - Ölçeklenmiş model ile 2304x1296 modeli aynı doğrultuyu vermelidir.
      - Distorsiyonsuz profilde fark < 1e-9 rad olmalıdır.
      - `ILIMLI_DISTORSIYON` ile fark yakınsama toleransı mertebesindedir. Eşik testte gerekçesiyle yazılır (ör. < 1e-6 rad).
    - **En-boy toleransı:** 1920x1081 kabul edilir (göreli fark ~9.3e-4). 1920x1082 (~1.9e-3) ve 1920x1088 (~7.4e-3) `ValueError` verir. Mesaj iki boyutu ve toleransı söyler.
    - **Eğim:** Montaj açıları 0 olan bir profilde principal point şu doğrultuları verir:
      - 0° → (1, 0, 0), 35° → (0.819, 0, 0.574), 45° → (0.707, 0, 0.707), 90° → (0, 0, 1).
      - Roll, yaw ve öteleme aynen kalır.
    - **Geçersiz eğim:** −0.1, 90.1, NaN, inf, `True` ve `"35"` `ValueError` verir.
    - **Açılar:**
      - (1, 0, 0) → (0, 0).
      - (1, 1, 0)/√2 → azimut +45; y < 0 olan vektörün azimutu negatiftir.
      - 35° aşağı eğik principal point doğrultusunun yükselişi ≈ −35'tir.
  - [x] 1.2 `src/vision/kamera_modeli.py`'ye `EN_BOY_ORANI_TOLERANSI: float = 1e-3` sabitini ve `ic_parametreleri_olcekle(ic, genislik, yukseklik) -> KameraIcParametreleri` fonksiyonunu ekle (öneri adlar):
    - s_x = genislik / ic.genislik, s_y = yukseklik / ic.yukseklik. |s_x − s_y| / s_x toleransı aşarsa `ValueError` verilir.
    - Her eksen kendi ölçeğini kullanır: fx' = fx·s_x, cx' = (cx + 0.5)·s_x − 0.5; fy' = fy·s_y, cy' = (cy + 0.5)·s_y − 0.5.
    - Distorsiyon katsayıları aynen kalır. Yeni nesne kurulur; boyut doğrulaması mevcut `__post_init__`'te yapılır.
    - Docstring'e şunlar yazılır: piksel-merkezi kuralı (varsayım), distorsiyonun normalize koordinatta tanımlı olduğu ve toleransın gerekçesi (1080 satırda ~1 pikselden az; 1920x1088 gibi hizalama farkını yakalar, yuvarlamaya takılmaz).
  - [x] 1.3 `montaj_egimini_ayarla(montaj, egim_der) -> KameraMontaji` fonksiyonunu ekle (öneri ad):
    - pitch = −radyan(egim_der) olur; roll, yaw ve öteleme aynen kalır.
    - Bool, sayı olmayan, sonlu olmayan ya da [0, 90] dışındaki değer `ValueError` verir.
    - Docstring'e şunlar yazılır: aşağı eğim pozitiftir; pozitif pitch optik ekseni yukarı kaldırır (varsayım, ortak spec madde 3).
  - [x] 1.4 `src/vision/gorus_dogrultusu.py`'ye `govde_acilari_der(govde) -> tuple[float, float]` fonksiyonunu ekle (öneri ad):
    - azimut = derece(atan2(y, x)), sağ pozitif.
    - yükseliş = derece(atan2(−z, √(x² + y²))), yukarı pozitif.
    - 3 elemanlı sonlu bir vektör değilse `ValueError` verir (modül üslubu).
    - Docstring: açılar gövdeye göredir, yere göre değil; attitude kullanılmaz (seçenek a).
  - [x] 1.5 Gözden geçir:
    - Üç fonksiyon yalnızca m10 dataclass'larını, NumPy'ı ve standart kütüphaneyi kullanır; tespit ya da donanım modülü import etmez. SITL tarafı (madde 8, 18) bunları tespit yığını olmadan kullanabilmelidir.
    - Mevcut imzalar değişmemiştir.
  - [x] 1.6 `<spec>/implementation/uygulama-notlari.md` dosyasını aç. Grup 1'in kararlarını yaz: seçilen adlar ve distorsiyonlu eşdeğerlik testindeki eşiğin gerekçesi. Test sayısını da ekle.
  - [x] 1.7 Yalnızca bu grubun testlerini çalıştır: `.venv/bin/pytest -q tests/test_kamera_modeli.py tests/test_gorus_dogrultusu.py`.
  - [x] 1.8 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add src/vision/kamera_modeli.py src/vision/gorus_dogrultusu.py tests/test_kamera_modeli.py tests/test_gorus_dogrultusu.py <spec>/implementation/uygulama-notlari.md <spec>/tasks.md`
    - Mesaj: `2026-12-07-m10-tespit-govde-dogrultusu: Görev grubu 1 — iç parametre ölçeği, montaj eğimi ve gövde açıları`

**Kabul Kriterleri:**
- 1.1'deki testler geçer; spec madde 10'daki ölçek, eşdeğerlik ve eğim beklenen değerleri sağlanır.
- Mevcut m10 testleri değişmeden geçer; `pikselden_govde_dogrultusu` ve `kamera_modeli_yukle` imzaları aynıdır.
- Yeni fonksiyonların tespit ya da donanım bağımlılığı yoktur.

#### Görev Grubu 2: `donusum` ayar bölümü, profil yolu kuralı ve config notları [Laptop/CI]
**Bağımlılık:** Yok (Grup 1 ve 3 ile paralel yapılabilir)

- [x] 2.0 Ayar katmanını ve config dosyalarını tamamla
  - [x] 2.1 `tests/test_tespit_ayarlari.py` için 2–8 odaklı test yaz (`ev` fixture'ı kullanılır):
    - **Repodaki `config/tespit/pi.yaml`:**
      - `donusum.kamera_profili` = `<repo>/config/kamera/pi.yaml` olur: mutlak ve normalize (`..` kalmaz).
      - `donusum.kamera_egimi_der` = 35.0 olur.
      - `monkeypatch.chdir(tmp_path)` ile çalışma klasörü değişince sonuç aynı kalır.
      - Ayar dosyası göreli yolla verildiğinde de (`chdir(<repo>)` + `config/tespit/pi.yaml`) sonuç mutlaktır.
    - **Yol kuralı:**
      - `--ayarla donusum.kamera_profili=../kamera/sitl.yaml` → `<repo>/config/kamera/sitl.yaml`.
      - `~/profil.yaml` → `<ev>/profil.yaml`.
      - Mutlak bir `tmp_path` yolu aynen kalır.
      - Ayar dosyası `tmp_path`'e kopyalanınca YAML'deki `../kamera/pi.yaml` `tmp_path`'e göre çözülür. Profilin var olup olmadığına burada bakılmaz; o kontrol açılışta yapılır (Grup 4, 6).
    - **Eğim:** 0, 90 ve 37.5 kabul edilir. −0.1, 90.1, `.nan`, `NaN`, `otuz` ve `true` `ValueError` verir; mesajda `donusum.kamera_egimi_der` geçer.
    - **Eksik/bilinmeyen anahtar:** `donusum` bölümü eksikse, `donusum.kamera_egimi_der` eksikse ya da `donusum.egim` gibi bilinmeyen bir anahtar varsa alan adlı `ValueError` verilir. Mevcut parametreli teste satır eklenir.
    - **JSON gidiş-dönüşü:** Mevcut test `donusum`'u da kapsar; mutlak yol geri yüklemede değişmez.
  - [x] 2.2 `src/vision/tespit_ayarlari.py`'ye `DonusumBolumu` frozen dataclass'ını ekle (öneri ad):
    - Alanlar: `kamera_profili: Path`, `kamera_egimi_der: float`.
    - `__post_init__`'te mevcut `_yol` ve `_sayi(..., en_az=0, en_cok=90)` kullanılır. `_sayi` bool'u, metni ve sonlu olmayan değeri zaten reddeder.
    - `TespitAyarlari`'na `donusum` alanı eklenir. Modül docstring'i ve `TespitAyarlari` docstring'i güncellenir.
    - `--ayarla` yol alanını YAML'den geçirmeden metin olarak alır (`_metin_alani_mi`); bunun yeni alanda da böyle çalıştığı kontrol edilir.
  - [x] 2.3 Yol kuralını `ayarlari_yukle`'ye ekle:
    - Değişiklikler uygulandıktan sonra tek bir yardımcıda çözülür; değişiklik olmasa da aynı yardımcı çalışır.
    - Göreli `donusum.kamera_profili`, ayar dosyasının mutlak yolunun klasörüne göre çözülür. `~` genişletilir; mutlak yol olduğu gibi kullanılır.
    - Sonuç mutlak ve normalizedir. `os.path.normpath` mı `Path.resolve` mu kullanıldığı (sembolik bağ davranışı) notlara yazılır.
    - Kural yalnızca bu alan için geçerlidir; HEF, JSONL ve kayıt kökü yollarının davranışı değişmez.
    - `ayarlari_yukle` ve `ayarlari_dogrula` docstring'lerine kural yazılır. Dosya bağlamı olmayan `ayarlari_dogrula` göreli yolu çözmez; bu da docstring'e yazılır.
  - [x] 2.4 `config/tespit/pi.yaml`'a `donusum` bölümünü ekle:
    - Değerler: `kamera_profili: ../kamera/pi.yaml`, `kamera_egimi_der: 35`.
    - Yoruma üç şey yazılır:
      - Montaj kademeleri 30/35/40/45°'dir; uçuştan önce takılan kademe yazılır ya da `--ayarla donusum.kamera_egimi_der=40` ile verilir.
      - Kamera yönü kuralı: kod kameranın düz takılı olduğunu (roll 0) varsayar. Kamera ters takılıysa `kamera.dondur_180: true` yapılmalıdır. Yapılmazsa y ve z işaretleri ters çıkar ve yazılım bunu tespit edemez. Masa testinde `--ayarla kamera.dondur_180=true` kullanılır.
      - Yol kuralı: göreli yol ayar dosyasının klasörüne göre çözülür, `--ayarla` için de. Repo kökünden düşünülerek yazılan `config/kamera/sitl.yaml` yanlış çözülür; yerine `../kamera/sitl.yaml` ya da mutlak yol yazılır.
    - `kamera.dondur_180: false` kalır; satır yorumu bu kurala gönderme yapar.
  - [x] 2.5 `config/kamera/pi.yaml`'daki montaj notunu dosyanın ASCII üslubuyla güncelle:
    - Not: 35 derece basili mount (30/35/40/45 kademeli), ekip karari; araca takilmadi, olculmedi.
    - Tespit programında `pitch` alanı `donusum.kamera_egimi_der` ile geçersiz kılınır; bu da nota yazılır.
    - İki bölümde de `yer_tutucu: true` kalır. Sayısal değerler değişmez. `cx` yarım piksel kaymasına dokunulmaz (madde 9). `sitl.yaml` değişmez.
  - [x] 2.6 Ayarları kullanan diğer testlerin yeni bölümle geçtiğini kontrol et; gerekirse güncelle: `tests/test_kamera_profili.py`, `tests/test_tespit_kaydi.py`, `tests/test_insan_tespiti.py`, `tests/test_ham_kayit.py` (`BASLA` satırındaki ayar sözlüğü) ve `tests/test_hailo_duman.py`.
  - [x] 2.7 Grup 2'nin kararlarını notlara ekle: bölüm ve alan adları, normalize yöntemi, yol kuralının yeri. Test sayısını da yaz.
  - [x] 2.8 Yalnızca bu grubun testlerini çalıştır: `.venv/bin/pytest -q tests/test_tespit_ayarlari.py tests/test_kamera_profili.py`.
  - [x] 2.9 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add src/vision/tespit_ayarlari.py config/tespit/pi.yaml config/kamera/pi.yaml tests/test_tespit_ayarlari.py <spec>/implementation/uygulama-notlari.md <spec>/tasks.md` (2.6'da değişen test dosyaları da adıyla eklenir)
    - Mesaj: `2026-12-07-m10-tespit-govde-dogrultusu: Görev grubu 2 — donusum ayar bölümü ve profil yolu kuralı`

**Kabul Kriterleri:**
- 2.1'deki testler geçer. Göreli profil yolu, çalışma klasöründen bağımsız olarak ayar dosyasının klasörüne göre çözülür.
- Hatalı eğim alan adını söyleyen bir `ValueError` üretir. Ana program bunu zaten çıkış kodu 2'ye eşler; bu Grup 6'da doğrulanır.
- `config/tespit/pi.yaml` yorumunda kademeler, kamera yönü kuralı ve yol kuralı yazılıdır. `config/kamera/pi.yaml` montaj notu güncellenmiştir, sayısal değerler aynıdır.

### Donanım katmanı

#### Görev Grubu 3: `ScalerCropMaximum` okuma ve `Kamera` arayüzü [Laptop/CI; kaynak Pi'de Grup 9'da doğrulanır]
**Bağımlılık:** Yok (Grup 1 ve 2 ile paralel yapılabilir)

- [x] 3.0 Donanım katmanını genişlet
  - [x] 3.1 `tests/test_insan_tespiti.py`'ye, mevcut `pi_donanim` yardımcı testlerinin yanına 2–4 odaklı test yaz. Sahte `camera_properties`/`camera_controls` kullanılır; picamera2 gerekmez.
    - `camera_properties["ScalerCropMaximum"]` varsa değer int demeti olarak, kaynak `camera_properties` olarak döner.
    - Bu değer yoksa ya da okuma hata verirse `camera_controls["ScalerCrop"]` (min, max, varsayılan) üçlüsünün en büyük değeri döner, kaynak `camera_controls` olur.
    - İkisi de okunamazsa None döner, WARNING yazılır (`caplog`) ve istisna yükselmez.
    - `SahteKamera.scaler_crop_maximum()` bir değer döndürür. `vision.pi_donanim` picamera2 olmadan import edilebilir (mevcut test).
  - [x] 3.2 `src/vision/insan_tespiti.py`'deki `Kamera` Protocol'üne `scaler_crop()`'un yanına `scaler_crop_maximum(self) -> Sequence[int] | None` ekle (libcamera adı). Docstring: tam görüş alanı dikdörtgeni (x, y, genişlik, yükseklik) [sensör pikseli]; okunamadıysa None.
  - [x] 3.3 `src/vision/pi_donanim.py`'ye okuma yardımcısını ekle (öneri `scaler_crop_maximum_oku(picam2) -> tuple[tuple[int, ...] | None, str]`):
    - Değer `configure`'dan sonra bir kez okunur.
    - Okuma hatasında `ScalerCrop`'taki desen izlenir: uyarı yazılır, değer None olur.
    - Değer `PiKamera`'ya geçirilir ve `scaler_crop_maximum()` onu döndürür.
    - Kaynak seçimi yorumda "Pi'de doğrulanacak (Grup 9)" diye işaretlenir.
  - [x] 3.4 `kamera_ac` logu `ScalerCropMaximum` değerini ve kaynağını da içersin.
  - [x] 3.5 Testlerdeki sahte kameraları genişlet: `SahteKamera.scaler_crop_maximum()`, `scaler_crop()` ile aynı değeri (0, 0, 4608, 2592) döndürür. Böylece mevcut döngü testleri Grup 6'daki görüş alanı kontrolünden sonra da geçer. `KayitliKamera` gibi alt sınıflar bunu miras alır.
  - [x] 3.6 Grup 3'ün kararlarını notlara ekle: yardımcının adı, okuma anı, yedek kaynak, "Pi'de doğrulanacak" işareti. Test sayısını da yaz.
  - [x] 3.7 Yalnızca bu grubun testlerini çalıştır: `.venv/bin/pytest -q tests/test_insan_tespiti.py`.
  - [x] 3.8 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add src/vision/insan_tespiti.py src/vision/pi_donanim.py tests/test_insan_tespiti.py <spec>/implementation/uygulama-notlari.md <spec>/tasks.md`
    - Mesaj: `2026-12-07-m10-tespit-govde-dogrultusu: Görev grubu 3 — ScalerCropMaximum okuma`

**Kabul Kriterleri:**
- 3.1'deki testler geçer. `pi_donanim` CI'da picamera2 olmadan import edilir.
- Okuma hatası programı durdurmaz; uyarı yazılır ve değer None olur.
- Kaynak seçimi kodda "Pi'de doğrulanacak" diye işaretlidir.

### Bağlantı modülü ve önizleme

#### Görev Grubu 4: Tespit-dönüşüm bağlantı modülü (`src/vision/tespit_donusumu.py`) [Laptop/CI]
**Bağımlılık:** Görev Grubu 1 (geometri fonksiyonları), Görev Grubu 2 (`DonusumBolumu`)

- [x] 4.0 Bağlantı modülünü tamamla
  - [x] 4.1 `tests/test_tespit_donusumu.py` için 2–8 odaklı test yaz. Testler donanımsızdır; repodaki `config/kamera/pi.yaml`, `tmp_path`'te kurulan profiller ve `caplog` kullanılır.
    - **Profil hazırlama:**
      - Repodaki Pi profili ve eğim 35 ile montaj pitch'i = −radyan(35) olur; roll, yaw ve öteleme profilden gelir.
      - Yer tutucu profil reddedilmez; `vision.kamera_modeli`'nin uyarısı görülür.
      - Profil sha256'sı `dosya_sha256` ile aynıdır.
    - **Profil hataları:** Dosya yoksa (`OSError`) ya da profil geçersizse (`ValueError`, ör. bilinmeyen anahtar) `DonusumAyarHatasi` verilir. Mesajda çözülmüş yol, yol kuralı ve ne yapılacağı yazar.
    - **Ölçek:** Ana boyut 1920x1080 ise beklenen fx', cx' ve cy' çıkar. 1920x1088 `DonusumAyarHatasi` verir; mesajda profil boyutu ve ana boyut yazar.
    - **Görüş alanı:**
      - `ScalerCrop` ile `ScalerCropMaximum` eşitse kontrol geçer.
      - Farklıysa `DonusumAyarHatasi` verilir ve iki değer mesajda yazar.
      - Biri None ise WARNING yazılır ve kontrol geçer.
    - **Seçim ve kaydırma:**
      - Conf'a göre azalan üç kutudan yalnızca ilki (`sira` 0) dönüştürülür.
      - `pikselden_govde_dogrultusu` (cx − 0.5, cy − 0.5) ile tam bir kez çağrılır (`monkeypatch` ile sayılır).
      - Sonuç, doğrudan çağrının sonucuna ve `govde_acilari_der`'e eşittir.
      - Kutu yoksa `secilen` None olur ve hata sayılmaz.
    - **Kenar kutular:**
      - Kenarlara değen kutular (x1 = 0, x2 = 1920, y1 = 0, y2 = 1080) ve uç merkezler (cx ∈ {0, 1920}, cy ∈ {0, 1080}) `ValueError` vermez; sonuç sonlu bir birim vektördür.
      - Eğim 0'da sağ kenar orta satır (cx = 1920, cy = 540) azimut ≈ +33° (HFOV/2) verir. Hesaplanan değer ~32.99°'dir; tolerans testte gerekçesiyle yazılır.
    - **Null durumları ve uyarı:**
      - Güçlü distorsiyonlu bir test profili seçilen pikselde None verir.
      - Elle kurulmuş aralık dışı merkezli bir `Kutu` (ör. cx = 2000) `ValueError` üretir; hata yakalanır.
      - İki durumda da `secilen` None olur ve hata türü ayrı döner.
      - Her tür için piksel değeriyle tek bir WARNING yazılır; tekrarlar uyarı yazmaz.
    - **Başlık bilgisi ve açılış logu:**
      - `donusum` bloğunun anahtarları: `kamera_profili`, `profil_sha256`, `profil_boyutu`, `ana_boyut`, `olcek` {x, y}, `ic` {genislik, yukseklik, fx, fy, cx, cy, distorsiyon}, `montaj` {roll, pitch, yaw, oteleme}, `kamera_egimi_der`, `ic_yer_tutucu`, `montaj_yer_tutucu`, `secim_kurali` = `"en_yuksek_conf_gecici"`.
      - Blok `json.dumps` ile yazılabilir.
      - Açılış logu metni spec madde 4'teki bütün bilgileri içerir.
  - [x] 4.2 `src/vision/tespit_donusumu.py` modülünü aç (m00 üslubu, tam Türkçe karakter). Modül docstring'ine şunlar yazılır:
    - amaç;
    - **geçici seçim kuralı (en yüksek conf), madde 11'de tartışılacak**;
    - `Kutu`'nun sürekli koordinatından m10'un piksel-merkezi kuralına −0.5 geçişi (varsayım, ortak spec madde 3);
    - `secilen` ICD'deki hedef vektörü değildir; "hedef yok" için ICD karşılığı tanımlanmaz;
    - kullanılan bağımlılıklar.
  - [x] 4.3 `DonusumAyarHatasi` istisnasını tanımla (öneri ad; `# noqa: N818` deseni):
    - Açılış hatalarını taşır; ana program bunu `CikisKodu.AYAR`'a eşler.
    - `ValueError`'dan türetilmez: döngüdeki `ValueError` çalışma hatası (1) olarak kalır (spec madde 4).
    - Mesajlar Türkçedir ve ne yapılacağını söyler.
  - [x] 4.4 Profil hazırlamayı yaz (öneri `profili_hazirla(donusum: DonusumBolumu)`):
    - Profil `kamera_modeli_yukle` ile yüklenir. `OSError` ya da `ValueError` `DonusumAyarHatasi`'na çevrilir; mesajda çözülmüş yol ve yol kuralı yazar.
    - Eğim `montaj_egimini_ayarla` ile uygulanır. Profilin geçersiz kılınan pitch'i açılış logu için saklanır.
    - sha256 `dosya_sha256` ile hesaplanır.
  - [x] 4.5 Ana akışa ölçeklemeyi yaz (öneri `ana_akisa_olcekle(profil, ana_boyut)`):
    - Kameradan okunan gerçek `ana_boyut` kullanılır. `ic_parametreleri_olcekle`'nin `ValueError`'ı `DonusumAyarHatasi`'na çevrilir.
    - s_x ve s_y saklanır.
  - [x] 4.6 Görüş alanı kontrolünü saf bir fonksiyon olarak yaz (öneri `gorus_alanini_dogrula(scaler_crop, scaler_crop_maximum)`).
  - [x] 4.7 Seçim ve dönüşümü yaz (öneri: durumlu `TespitDonusturucu.donustur(kutular)`):
    - İlk kutu seçilir (`sira` 0). Kodda ve docstring'de bu "geçici seçim kuralı (en yüksek conf), madde 11'de tartışılacak" diye işaretlenir.
    - Piksel: u = cx − 0.5, v = cy − 0.5. `bbox_merkezi` ayrıca çağrılmaz.
    - `pikselden_govde_dogrultusu` kare başına en çok bir kez çağrılır; vektörize sürüm yazılmaz.
    - Sonuç `secilen` (sira, govde, azimut, yukselis) ya da None'dır. None ise hata türü de döner (öneri `cozum_yok` / `gecersiz_girdi`).
    - Her hata türü için ilk seferde piksel değeri ve sebeple bir WARNING yazılır. Sonrakiler yalnızca sonuçta işaretlenir; özet sayacı Grup 7'dedir.
  - [x] 4.8 Başlık bilgisini (JSONL `donusum` bloğu) ve açılış logu metnini üreten yardımcıları yaz. Açılış logu spec madde 4'teki bilgileri içerir:
    - çözülmüş profil yolu ve sha256'sı;
    - profil boyutu ve ana akış boyutu;
    - s_x ve s_y;
    - ölçeklenmiş fx, fy, cx, cy;
    - eğim, profilin geçersiz kılınan pitch'i, roll, yaw ve öteleme;
    - iki `yer_tutucu` bayrağı ve seçim kuralı.
  - [x] 4.9 Grup 4'ün kararlarını notlara ekle: modül ve tip adları, istisnanın taban sınıfı, hata türü adları, test profilinin distorsiyon katsayıları. Test sayısını da yaz.
    - Not: `INSAN` kutusunun merkezi (720, 540) ölçeklenmiş modelde normalize yarıçapı ~0.16 olan bir noktadır. `test_gorus_dogrultusu.py`'deki k1 = −1 profili orada çözüm **verir**. Bu yüzden None test profili seçilen pikselde None verecek şekilde seçilir (ör. daha büyük |k1| ya da kenara yakın kutu) ve testte önce doğrudan çağrıyla doğrulanır.
  - [x] 4.10 Yalnızca bu grubun testlerini çalıştır: `.venv/bin/pytest -q tests/test_tespit_donusumu.py`.
  - [x] 4.11 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add src/vision/tespit_donusumu.py tests/test_tespit_donusumu.py <spec>/implementation/uygulama-notlari.md <spec>/tasks.md`
    - Mesaj: `2026-12-07-m10-tespit-govde-dogrultusu: Görev grubu 4 — tespit-dönüşüm bağlantı modülü`

**Kabul Kriterleri:**
- 4.1'deki testler geçer.
- Modül donanımsız test edilir. m10 modülleri tespit modüllerini import etmez; bağımlılık yalnızca bu modülden m10'a doğrudur.
- Geçici seçim kuralı kodda ve docstring'de işaretlidir.

#### Görev Grubu 5: Önizlemede seçilen kişi, merkez artısı ve açı metni (`overlay.py`) [Laptop/CI]
**Bağımlılık:** Görev Grubu 4 (seçilen sonucun tipi)

- [ ] 5.0 Önizlemeyi genişlet
  - [ ] 5.1 `tests/test_overlay.py` için 2–4 odaklı test yaz:
    - `secilen` verilmezse ya da None ise katman bugünküyle bit bit aynıdır (`np.array_equal`).
    - Seçilen kutunun kenar pikselleri `SECILEN_KUTU_RENGI` (255, 255, 0, 255) olur; diğer kutu `KUTU_RENGI` kalır.
    - Kutu merkezinde artı vardır: 960x540 katmanda merkezden ~±6 px yatay ve dikey kol pikselleri opaktır, kolların dışındaki köşegen noktalar saydamdır.
    - Açı metni:
      - Yardımcı (öneri `aci_metni`) (12.34, −20.06) için `"az +12.3 yk -20.1"`, (0, 5) için `"az +0.0 yk +5.0"` üretir.
      - Metin ASCII'dir (`str.isascii()`).
      - Etiketin altındaki satır bölgesinde, `secilen`'siz çizime göre ek opak piksel vardır.
  - [ ] 5.2 `overlay_ciz`'e isteğe bağlı, anahtar kelimeli `secilen` argümanını ekle. Tipi Grup 4'teki sonuç tipidir; varsayılan None'dır.
  - [ ] 5.3 `KUTU_RENGI`'nin yanına `SECILEN_KUTU_RENGI` sabitini ekle; seçilen kutu bu renkle çizilir.
    - Diğer kutular, etiketleri ve sağ üst liste değişmez.
    - `secilen` None ise bütün kutular normal çizilir.
  - [ ] 5.4 Merkez artısını çiz. Merkez ana akış pikselinden katman ölçeğine çevrilir. Kol uzunluğu 540 px katmanda ~6 px'tir; `_TEMEL_YUKSEKLIK` oranıyla ölçeklenir ve adlandırılmış bir sabitte tutulur.
  - [ ] 5.5 Açı satırını etiketin altına yaz:
    - Biçim 1 ondalıktır ve işaret her zaman yazılır (`+`/`-` ASCII). `°` ve Unicode eksi yazılmaz.
    - Mevcut maske + koyu kenar metin düzeni kullanılır.
    - Katmana sığmazsa etiketle birlikte mevcut kenara yaslama kuralına uyar.
  - [ ] 5.6 Modül docstring'indeki katman içeriği listesine seçilen kutuyu, artıyı ve açı satırını ekle. ASCII kuralını ve `°` yazılmamasının gerekçesini yaz.
  - [ ] 5.7 Grup 5'in kararlarını notlara ekle: sabit adları, artı boyu, açı satırının yerleşimi. Test sayısını da yaz.
  - [ ] 5.8 Yalnızca bu grubun testlerini çalıştır: `.venv/bin/pytest -q tests/test_overlay.py`.
  - [ ] 5.9 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add src/vision/overlay.py tests/test_overlay.py <spec>/implementation/uygulama-notlari.md <spec>/tasks.md`
    - Mesaj: `2026-12-07-m10-tespit-govde-dogrultusu: Görev grubu 5 — önizlemede seçilen kişi ve açılar`

**Kabul Kriterleri:**
- 5.1'deki testler geçer; mevcut overlay testleri değişmeden geçer.
- Argüman verilmeyen çizim bugünküyle aynıdır. Overlay metni ASCII'dir.

### Ana program

#### Görev Grubu 6: Açılışta profil, eğim, ölçek ve görüş alanı kontrolü; çıkış kodu 2 [Laptop/CI]
**Bağımlılık:** Görev Grupları 2, 3, 4

- [ ] 6.0 Açılış adımlarını ana programa bağla
  - [ ] 6.1 `tests/test_insan_tespiti.py` için 2–8 odaklı test yaz (`calistir_sahteyle` ve `kamera_yap` ile sahte kameralar kullanılır):
    - **Parametreli çıkış kodu 2, kamera açılmadan:** Kamera açılmaz (`kamera_ac` çağrılmaz) ve mesaj ne yapılacağını söyler (`caplog`). Durumlar:
      - profil yok (`--ayarla donusum.kamera_profili=<tmp>/yok.yaml`);
      - geçersiz profil (`tmp_path`'te bozuk YAML ya da bilinmeyen anahtar);
      - eğim −0.1, 90.1, `.nan`, `NaN`, metin ya da `true`.
    - **Parametreli çıkış kodu 2, kamera açıldıktan sonra:** Durumlar:
      - en-boy uyumsuz (sahte kamera `ana_boyut` 1920x1088);
      - `ScalerCrop` ≠ `ScalerCropMaximum`.
      - Beklenen: `model_ac` çağrılmaz; `kayitlar/` altında oturum klasörü ve `tespit/` altında JSONL oluşmaz; kapanış olayları yalnızca `["onizleme", "kamera"]` olur.
    - **Sıra:** HEF yok ve profil yok ise çıkış kodu 2'dir, 3 değil (profil HEF'ten önce kontrol edilir).
    - **Görüş alanı okunamadı:** `ScalerCrop` ya da `ScalerCropMaximum` None ise WARNING yazılır, program sürer ve çıkış kodu 0 olur.
    - **Açılış logu (`caplog`, INFO):** spec madde 4'teki bilgilerin hepsi yazılır:
      - çözülmüş profil yolu ve sha256;
      - 2304x1296 ve 1920x1080, s_x ve s_y;
      - ölçeklenmiş fx, fy, cx, cy;
      - eğim 35, profilin pitch'i (−0.610865), roll, yaw ve öteleme;
      - iki `yer_tutucu` bayrağı ve seçim kuralı.
      - Yer tutucu profil yalnızca uyarı verir.
    - Mevcut çıkış kodu testleri değişmeden geçer: döngüdeki NMS biçim hatası 1, HEF yok 3, kamera meşgul 4, Hailo 5.
  - [ ] 6.2 `_ayarlarla_calistir`'da açılış sırasını spec madde 4'e göre kur: ayarlar → **profil + eğim** → HEF → ekran → kamera → **ölçek + görüş alanı kontrolü** → Hailo → ham kayıt → JSONL.
    - Profil + eğim, HEF kontrolünden önce ve kamera açılmadan yapılır; hatası doğrudan `CikisKodu.AYAR` döndürür (HEF deseniyle aynı).
    - Ölçek + görüş alanı kontrolü kameranın gerçek `ana_boyut`'unu, `scaler_crop()` ve `scaler_crop_maximum()` değerlerini kullanır.
  - [ ] 6.3 `except DonusumAyarHatasi` dalını ekle:
    - `CikisKodu.AYAR`'a eşlenir ve sebep yazılır.
    - `_Calisma.kapat` açılmış kaynakları (önizleme, kamera) sıralı kapatır. JSONL açılmadığı için `bitis` yazılmaz.
    - Döngüdeki `ValueError`'ın 1 sayılması değişmez. Servis unit'i değişmez; `RestartPreventExitStatus` 2'yi zaten içerir.
  - [ ] 6.4 Hazırlanmış dönüşümü `_Calisma`'da tut; Grup 7'de döngü ve JSONL başlığı onu kullanır. Açılış logu Grup 4'teki metinle INFO düzeyinde yazılır.
  - [ ] 6.5 Modül docstring'ini güncelle: başlangıç sırası ve çıkış kodu 2'nin yeni sebepleri (profil, eğim, en-boy oranı, ScalerCrop).
  - [ ] 6.6 Grup 6'nın kararlarını notlara ekle: hata dallarının yeri, kapanış davranışı. Test sayısını da yaz.
  - [ ] 6.7 Yalnızca bu grubun testlerini çalıştır: `.venv/bin/pytest -q tests/test_insan_tespiti.py tests/test_tespit_donusumu.py`.
  - [ ] 6.8 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add src/vision/insan_tespiti.py tests/test_insan_tespiti.py <spec>/implementation/uygulama-notlari.md <spec>/tasks.md`
    - Mesaj: `2026-12-07-m10-tespit-govde-dogrultusu: Görev grubu 6 — açılışta profil, eğim, ölçek ve görüş alanı kontrolü`

**Kabul Kriterleri:**
- 6.1'deki testler geçer.
- Profil ve eğim hataları kamera açılmadan, ölçek ve görüş alanı hataları Hailo/kayıt/JSONL açılmadan çıkış kodu 2 verir. Oturum klasörü oluşmaz.
- Mevcut çıkış kodu davranışı (1, 3, 4, 5) değişmez.

#### Görev Grubu 7: JSONL `bicim_surumu` 2, FRD süreleri ve döngü entegrasyonu [Laptop/CI]
**Bağımlılık:** Görev Grupları 4, 5, 6

- [ ] 7.0 Kare başına çıktıyı tamamla
  - [ ] 7.1 Toplam 2–8 odaklı test yaz. Önce mevcut testler yeni şemaya güncellenir: `SURELER`'e `donusum` eklenir, "dört aşama" testi beş aşama olur, `baslik_yaz`/`kare_yaz` çağrılarına yeni argümanlar verilir, döngü testindeki aşama kümesi güncellenir.
    - `tests/test_tespit_kaydi.py`:
      - **Başlık v2:**
        - `bicim_surumu` 2'dir.
        - `donusum` bloğu verilen sözlükle aynıdır.
        - `kamera.scaler_crop_maximum` bir liste ya da null'dır.
      - **Kare satırı:**
        - `sureler_ms` tam beş aşamadır; eksik ya da fazla aşama `ValueError` verir.
        - `tespit_frd_ms` ve `sensorden_frd_ms` 3 ondalıklı ya da null'dır.
        - Negatif `sensorden_frd_ms` reddedilmez, olduğu gibi yazılır. Mevcut `_ms` negatifi reddettiği için bu alan ayrı doğrulanır.
        - `secilen` ya `{sira, govde (6 ondalık), aci_der: {azimut, yukselis} (3 ondalık)}` biçimindedir ya da null'dır.
        - `insanlar` değişmez.
      - **Özet:**
        - `tespit_frd` ve `sensorden_frd`'nin medyan ve p95'i yalnızca FRD'li karelerden hesaplanır.
        - `frd=N` ve `donusum_hata=M` sayaçları doğrudur ve `ozet_metni` ikisini de içerir.
    - `tests/test_insan_tespiti.py`:
      - **Kısa döngü:**
        - Başlıkta `bicim_surumu` 2, `donusum` bloğu ve `scaler_crop_maximum` vardır.
        - Her karede `secilen.sira` 0'dır.
        - `govde` ve `aci_der`, m10 fonksiyonlarıyla **bağımsız** hesaplanan değere (yuvarlanmış) eşittir. Zincir: profil yüklenir → `montaj_egimini_ayarla(35)` → `ic_parametreleri_olcekle(1920, 1080)` → `pikselden_govde_dogrultusu(model, 720 − 0.5, 540 − 0.5)` → `govde_acilari_der`.
        - NMS çıktısında düşük conf'lu ikinci kişi önce verilse de en yüksek conf'lu kişi seçilir.
        - `sureler_ms` beş aşamadır ve `tespit_frd_ms` ≥ `sureler_ms.donusum`'dur.
      - **Sahte monotonik saat:**
        - `sensorden_frd_ms` = (saat − `sensor_ts_ns`) / 1e6 birebir tutar.
        - Saat sensörün gerisindeyse negatif değer yazılır, döngü durmaz ve WARNING bir kez yazılır.
      - **Döngüde null durumları:**
        - Kişi yoksa `secilen` null, FRD süreleri null ve `insanlar` boştur.
        - Güçlü distorsiyonlu test profiliyle (`--ayarla donusum.kamera_profili=<tmp>/...`) `secilen` null olur, `insanlar` doludur ve özet sayacı `donusum_hata`'yı sayar.
        - `pikselden_govde_dogrultusu` `ValueError` verecek şekilde `monkeypatch` edilince de aynı olur.
        - Her türde WARNING tektir ve çıkış kodu 0'dır.
      - **Overlay:** Pencere açıkken overlay `secilen` ile çizilir; sahte kameranın aldığı katmanda sarı piksel vardır.
  - [ ] 7.2 `src/vision/tespit_kaydi.py`'yi v2'ye çevir:
    - `BICIM_SURUMU` = 2 olur. `ASAMALAR`'a `"donusum"` eklenir; `_sureler` docstring'i beş aşamaya göre düzeltilir.
    - `baslik_yaz`'a `scaler_crop_maximum` ve `donusum` (Grup 4'teki başlık bilgisi) eklenir.
    - `kare_yaz` yeni alanları alır: `tespit_frd_ms`, `sensorden_frd_ms` (float ya da None) ve `secilen`. Yuvarlama sabitleri adlandırılır (`govde` 6, açılar 3 ondalık).
    - Modül docstring'i v2 alanlarıyla güncellenir:
      - "Deneme biçimi, ICD değil" notu kalır.
      - `secilen` ICD'deki hedef vektörü değildir ve seçim kuralı geçicidir.
      - "Kişi yok" ile "dönüşüm sonuç vermedi" durumları `insanlar`'ın boş olup olmadığından ayırt edilir; ayrı alan eklenmez.
  - [ ] 7.3 Özeti genişlet:
    - `KareOlcumu`'na FRD üretilip üretilmediği ve dönüşüm hatası bilgisi eklenir (öneri alanlar).
    - `Ozet`'e FRD kare sayısı ve dönüşüm hatası sayısı eklenir; `ozet_hesapla` ve `ozet_metni` bunları yazar (`frd=N donusum_hata=M`).
    - FRD süreleri ölçüme yalnızca değer varsa konur. Böylece "yalnızca değeri olan karelerden" kuralı mevcut medyan hesabıyla kendiliğinden sağlanır.
  - [ ] 7.4 `_Calisma.dongu`'ya dönüşümü ve süre noktalarını ekle (spec madde 7):
    - `sureler_ms.donusum`: t4'ten (`ana_akisa_donustur` bitişi) FRD vektörü hazır olana kadar; kişi yoksa seçimin bitişine kadar. `perf_counter_ns` ile her karede ölçülür.
    - `tespit_frd_ms`: t1'den (letterbox başı, `kare_al` dönüşü) FRD vektörü hazır olana kadar, `perf_counter_ns` ile. Yalnızca FRD üretildiyse yazılır, yoksa null.
    - `sensorden_frd_ms` = (`monotonik_ns()` − `sensor_ts_ns`) / 1e6.
      - FRD vektörü hazır olduğu anda okunur ve `perf_counter_ns` ile karıştırılmaz.
      - İlk negatif değerde saat varsayımının bozulduğunu söyleyen bir WARNING yazılır; değer olduğu gibi yazılır.
    - Saat enjekte edilebilir: `calistir`'a anahtar kelimeli bir saat parametresi eklenir (öneri `monotonik_ns`, varsayılan `time.monotonic_ns`).
    - JSONL `kare_yaz` yeni alanlarla çağrılır. Overlay'e `secilen` verilir. Özet ölçümüne FRD süreleri ve sayaçlar eklenir.
  - [ ] 7.5 `jsonl_ac`'ta başlığa `donusum` bloğunu ve `kamera.scaler_crop_maximum()` değerini ver.
  - [ ] 7.6 `insan_tespiti.py` modül docstring'indeki döngü açıklamasını güncelle: dönüşüm adımı, geçici seçim kuralı, yeni süreler ve FRD yokken null kuralı.
  - [ ] 7.7 Grup 7'nin kararlarını notlara ekle: alan sırası, `sensorden_frd_ms` doğrulaması, saat parametresinin adı, sayaç adları. Test sayısını da yaz.
  - [ ] 7.8 Yalnızca bu grubun ve bağlı grupların testlerini çalıştır: `.venv/bin/pytest -q tests/test_tespit_kaydi.py tests/test_insan_tespiti.py tests/test_tespit_donusumu.py tests/test_overlay.py`.
  - [ ] 7.9 Commit:
    - Önce tam proje kontrolü çalıştırılır.
    - `git add src/vision/tespit_kaydi.py src/vision/insan_tespiti.py tests/test_tespit_kaydi.py tests/test_insan_tespiti.py <spec>/implementation/uygulama-notlari.md <spec>/tasks.md` (`tespit_donusumu.py` ya da `overlay.py` değiştiyse onlar da adıyla eklenir)
    - Mesaj: `2026-12-07-m10-tespit-govde-dogrultusu: Görev grubu 7 — JSONL v2, FRD süreleri ve döngü entegrasyonu`

**Kabul Kriterleri:**
- 7.1'deki testler ve güncellenen mevcut testler geçer.
- Kişi yoksa ya da dönüşüm sonuç vermezse `secilen` ve FRD süreleri null olur, döngü durmaz.
- `secilen` m10 fonksiyonlarıyla bağımsız hesaplanan değere eşittir. `sensorden_frd_ms` sahte saatle doğrulanmıştır.
- Saniyelik özet satırında `frd=` ve `donusum_hata=` sayaçları ve FRD sürelerinin medyan/p95'i vardır.

### Test gözden geçirme ve dokümantasyon

#### Görev Grubu 8: Test boşluk analizi, README ve tam kontrol [Laptop/CI]
**Bağımlılık:** Görev Grupları 1–7

- [ ] 8.0 Testleri gözden geçir, README'yi güncelle, tam kontrolü yap
  - [ ] 8.1 Grup 1–7'de yazılan ve güncellenen testleri gözden geçir. Beklenen toplam yaklaşık 30–45 testtir.
  - [ ] 8.2 Spec madde 10'daki laptop test listesini tek tek eşleştir ve eksikleri notlara tablo olarak yaz:

    | Konu | Kapsanması gerekenler |
    |---|---|
    | Ölçek | beklenen değerler, eşdeğerlik, en-boy uyumsuzluğu |
    | Kaydırma | −0.5, kenar kutular, +33° |
    | Eğim | 0/35/45/90 doğrultuları; geçersiz değerlerde çıkış kodu 2 |
    | Profil yolu | YAML, `--ayarla`, `~`, mutlak yol; yok/geçersiz → 2; yer tutucu yalnızca uyarı |
    | ScalerCrop | eşit, farklı → 2, None → uyarı |
    | Null durumları | kişi yok, None, `ValueError`; FRD null, uyarı bir kez, sayaçlar, medyan |
    | JSONL v2 | başlık ve kare alanları |
    | Overlay | renk, artı, metin |
    | Sahte döngü | `secilen` ve `sensorden_frd_ms` |
  - [ ] 8.3 En çok 10 ek test yaz; yalnızca bu spec'in boşlukları için. Uçtan uca akışa öncelik ver. Örnekler:
    - `--ayarla donusum.kamera_egimi_der=0` ile döngüde principal point yakınındaki kişinin azimutu ≈ 0 olur;
    - `kayit.log` `BASLA` satırında çözülmüş profil yolu yazar.
    - Performans ve istisnai kenar durumları yazılmaz.
  - [ ] 8.4 README'nin "İnsan tespiti programı" bölümünü güncelle:
    - `donusum` ayarı: iki anahtar, 30/35/40/45° kademeleri ve `--ayarla donusum.kamera_egimi_der=40` örneği.
    - Yol kuralı: yanlış örnek (`config/kamera/sitl.yaml`) ve doğru örnek (`../kamera/sitl.yaml` ya da mutlak yol).
    - Kamera yönü kuralı ve masa testi komutu: `.venv/bin/python -m vision.insan_tespiti --ayar config/tespit/pi.yaml --ayarla kamera.dondur_180=true`, gerekirse `--kayitsiz`.
    - JSONL maddesi: `bicim_surumu` 2 ve `secilen`. Seçim kuralının geçici olduğu ve alanın ICD olmadığı yazılır; frame/piksel kuralı varsayım olarak kalır.
    - Çıkış kodu tablosunda 2 satırına yeni sebepler eklenir: kamera profili yok ya da geçersiz, eğim aralık dışında, profil ile ana akışın en-boy oranı uyumsuz, ScalerCrop tam görüş alanı değil.
  - [ ] 8.5 Yalnızca bu özelliğin testlerini çalıştır: `.venv/bin/pytest -q tests/test_kamera_modeli.py tests/test_gorus_dogrultusu.py tests/test_kamera_profili.py tests/test_tespit_ayarlari.py tests/test_tespit_donusumu.py tests/test_overlay.py tests/test_tespit_kaydi.py tests/test_insan_tespiti.py`. 8.3'te yeni dosya eklendiyse o da çalıştırılır.
  - [ ] 8.6 Tam proje kontrolünü çalıştır: `.venv/bin/ruff format . && .venv/bin/ruff check . && .venv/bin/pytest -q`.
    - Hailo duman testi laptopta `skip` olur.
    - `git status`'ta `*.jsonl`, `*.mjpeg`, `*.hef` ya da log dosyası olmadığı kontrol edilir.
    - Laptopta yalnızca 3.12 vardır; 3.13 uyumu CI'da ve Grup 9'da Pi'de doğrulanır.
  - [ ] 8.7 Grup 8'i notlara ekle: eşleştirme tablosu, eklenen testler ve toplam test sayısı.
  - [ ] 8.8 Commit:
    - `git add README.md <spec>/implementation/uygulama-notlari.md <spec>/tasks.md` ve 8.3'te değişen/eklenen test dosyaları adıyla.
    - Mesaj: `2026-12-07-m10-tespit-govde-dogrultusu: Görev grubu 8 — test boşluk analizi, README ve tam kontrol`
  - [ ] 8.9 **Push isteği:**
    - Kullanıcıdan `git -C /home/yusuf/Desktop/Projects/Auto-Follow/Vision push -u origin ozellik/m10-tespit-govde-dogrultusu` için onay iste. Gerekçe: deploy aracı origin'de olmayan commit'i reddeder (kod 34).
    - Push edilince CI her branch push'unda çalışır; `ci (3.12)` ve `ci (3.13)` sonucu izlenir (`gh run list --branch ozellik/m10-tespit-govde-dogrultusu`).
    - Kırmızıysa Grup 9'a geçilmez: düzeltilir, yeni commit atılır, yeniden push için onay istenir.

**Kabul Kriterleri:**
- Özelliğe ait bütün testler laptopta geçer. En çok 10 ek test eklenmiştir.
- README `donusum` ayarını, yol kuralını, masa testi komutunu ve çıkış kodu 2'nin yeni sebeplerini içerir.
- Branch kullanıcı onayıyla push edilmiştir ve CI `ci (3.12)`, `ci (3.13)` yeşildir.

### Gerçek Pi doğrulaması

> Bu grup **yalnızca Pi'de (`dronepi.local`)**, ana oturumda ve kullanıcıyla birlikte yapılır; CI'da karşılığı yoktur.
> `insan-tespiti` servisi kullanıcı isteğiyle disabled ve durdurulmuş durumdadır (2026-12-07). Bu iş servisi etkinleştirmez ve başlatmaz; testler komut satırından çalıştırılır.
> Pi'deki komutlar `~/Desktop/Projects/Auto-Follow/Vision` klasöründe çalıştırılır. Masada kamera ters durduğu için her çalıştırmada `--ayarla kamera.dondur_180=true` verilir.

#### Görev Grubu 9: Pi masa testi, işaret ve bilinen açı testleri, süre ölçümleri [Pi, ana oturum, kullanıcıyla]
**Bağımlılık:** Görev Grubu 8. Branch push edilmiş olmalı (kullanıcı onayı) ve CI yeşil olmalı.

- [ ] 9.0 Pi'de deploy et ve spec madde 10'daki Pi masa testini yap
  - [ ] 9.1 Ön koşulları kontrol et:
    - Grup 1–8 commit'lenmiştir ve laptop çalışma ağacı temizdir (deploy kod 32 vermemeli).
    - Branch push edilmiştir (kod 34 vermemeli).
    - **(Kullanıcı, fiziksel)** Pi açıktır, kamera masadadır (ters). HDMI'nin takılı olup olmadığı ve açılışta mı sonradan mı takıldığı not edilir (Follow-up 5).
  - [ ] 9.2 Servis durumunu yalnızca okuyarak kontrol et: `ssh dronepi.local systemctl --user is-enabled insan-tespiti` → `disabled`, `is-active` → `inactive`.
    - Değilse kullanıcıya sorulur; servis kendiliğinden durdurulmaz.
    - `kamera-kayit` de çalışmamalıdır, yoksa kamera meşgul olur (kod 4).
  - [ ] 9.3 Laptopta Vision kökünden deploy et: `python3 pi/deploy/deploy.py ozellik/m10-tespit-govde-dogrultusu`.
    - Pi'de pytest Python 3.13 ile geçer; Hailo duman testi çalışır (atlanmaz).
    - `~/auto-follow-kayitlar/deploy.log` son satırı (`sonuc=TAMAM`, SHA) not edilir.
  - [ ] 9.4 Açılışı doğrula. Komut: `.venv/bin/python -m vision.insan_tespiti --ayar config/tespit/pi.yaml --ayarla kamera.dondur_180=true --kayitsiz` (~10 s, sonra Ctrl-C/SIGINT).
    - Açılış logunda şunlar görülür:
      - çözülmüş profil yolu ve sha256'sı (laptoptaki `sha256sum config/kamera/pi.yaml` ile aynı);
      - 2304x1296 → 1920x1080, s_x = s_y ≈ 0.8333;
      - fx' ≈ 1478.271, cx' ≈ 959.917, cy' ≈ 539.917;
      - eğim 35, profil pitch'i −0.610865, roll, yaw ve öteleme;
      - `yer_tutucu` bayrakları, seçim kuralı ve yer tutucu uyarısı.
    - `ScalerCropMaximum`:
      - Hangi kaynaktan okunduğu (`camera_properties` ya da yedek `camera_controls`) ve değeri not edilir.
      - `dondur_180=true` iken `ScalerCrop` = `ScalerCropMaximum` olmalıdır (m00'da (16, 24, 4608, 2592) ölçüldü) ve kontrol geçer.
      - İsteğe bağlı: `dondur_180=false` ile de bir kez karşılaştırılır.
    - JSONL başlığında (`~/auto-follow-kayitlar/tespit/`) `bicim_surumu` 2, `donusum` bloğu ve `kamera.scaler_crop_maximum` vardır.
    - Çıkış kodu 2 yolu bir kez denenir: `--ayarla donusum.kamera_profili=../kamera/yok.yaml` ile kod 2 alınır, mesaj çözülmüş yolu söyler ve kamera açılmaz.
  - [ ] 9.5 (Laptop) `ScalerCropMaximum` kaynağı doğrulandıysa `pi_donanim.py` yorumunu "doğrulandı (tarih)" yap. Yedeğe düştüyse kodu ve yorumu buna göre düzelt.
    - Değişikliği yakalayan test güncellenir; yalnızca ilgili testler çalıştırılır.
    - Ayrı commit atılır. Yeniden deploy için push kullanıcıya sorulur.
  - [ ] 9.6 İşaret testi (varsayılan eğim 35; masada eğim gerçek değil ama işaretler için önemsiz). Komut: `... --ayarla kamera.dondur_180=true --kayitsiz`.
    - **(Kullanıcı, fiziksel)** Kadraja girer ve sırayla şunları yapar: görüntünün sağ tarafında durur, sonra sol tarafında durur, sonra çömelir ya da kameraya yaklaşır (kutu merkezi görüntüde aşağı iner). Her konumda birkaç saniye bekler ve Claude'a söyler.
    - Kontrol:
      - Sağdayken `secilen.govde[1]` > 0 (azimut > 0), soldayken < 0 olmalıdır.
      - `insanlar[sira].cy` arttıkça `govde[2]` artmalıdır (yükseliş azalır).
      - Monitör takılıysa ekranda sarı kutu, merkez artısı ve `az`/`yk` satırı görülür.
    - Kullanılan kare aralıkları ve değerler not edilir.
  - [ ] 9.7 Bilinen açı testi. Komut: `... --ayarla kamera.dondur_180=true --ayarla donusum.kamera_egimi_der=0 --kayitsiz`.
    - **(Kullanıcı, fiziksel)** Hazırlık ve ölçüm:
      - Kamerayı optik ekseni yatay olacak şekilde koyar (ters duruş kalabilir).
      - Şerit metreyle kameranın baktığı doğrultu boyunca 3 m ileri ve 1 m sağdaki noktayı işaretler.
      - Gövdesinin orta hattı o noktada olacak şekilde ~5 s durur.
      - Kamera yüksekliğini ve ölçülen mesafeleri söyler.
    - Hesap: O aralıktaki karelerin `secilen.aci_der.azimut` medyanı alınır. Beklenen atan(1/3) ≈ 18.43°'dir; |hata| ≤ 3° olmalıdır.
    - Önerilen ek ölçümler:
      - Aynı mesafede tam karşıda (0 m sağ) bir ölçüm. Bu, kameranın yaw hizalama hatasını nominal iç parametre hatasından ayırır.
      - İsteğe bağlı: solda simetrik bir nokta (≈ −18.4°).
    - Hata 3°'yi aşarsa olası sebep (hizalama ya da kalibrasyonsuz iç parametreler) not edilir. Kalibrasyon kapsam dışıdır (madde 9).
  - [ ] 9.8 Süreleri ve FPS'i **monitörlü** ölç.
    - **(Kullanıcı, fiziksel)** HDMI takılıdır ve kullanıcı koşu boyunca kadrajda durur, FRD üretilsin.
    - Koşu: ~60 s, `--ayarla kamera.dondur_180=true`.
    - Kayıt koşulu m00 kabulüyle aynı seçilir (kayıtlı). Kullanıcı kayıt istemezse `--kayitsiz` ile ölçülür ve m00'un kayıtsız ölçümüyle karşılaştırılır; m00 kabulünde ikisi de 30–31 FPS idi.
    - Kaydedilenler:
      - Özet satırlarından FPS (medyan ve en düşük) ve aşama medyan/p95'leri (`donusum` ve `overlay` dahil).
      - JSONL'den bütün koşu için `tespit_frd_ms` ve `sensorden_frd_ms` medyan/p95.
      - `frd` ve `donusum_hata` sayıları.
  - [ ] 9.9 Aynı ölçümü **monitörsüz** tekrarla.
    - **(Kullanıcı, fiziksel)** HDMI'yi çıkarır. `/sys/class/drm/*HDMI*/status` = `disconnected` kontrol edilir.
    - Koşu aynı komutla ve aynı sürede yapılır. labwc'nin sanal çıkışa pencere açıp açmadığı not edilir (m00 12.9).
  - [ ] 9.10 Kabul kontrolü:
    - `donusum` medyanı ≤ 1 ms olmalıdır. Aşarsa vektörize sürüm ayrı bir iş olarak notlara yazılır; bu işte yapılmaz.
    - Medyan FPS m00 kabul değerinin (özet saniyeleri 30–31) altına düşmemelidir. Karşılaştırma aynı koşulda (monitörlü/monitörsüz, kayıtlı/kayıtsız) yapılır.
    - Monitörlü overlay süresi (~22 ms bulgusu) bu işte düzeltilmez, yalnızca ölçülür.
  - [ ] 9.11 Koşuların oluşturduğu `~/kayitlar/oturum_*` klasörlerini ve JSONL dosyalarını not et. Silinip silinmeyeceği kullanıcının kararıdır; hiçbiri repoya girmez.
  - [ ] 9.12 Sonda servis durumunu yeniden kontrol et: `disabled` ve `inactive` olmalıdır.
  - [ ] 9.13 Sonuçları `<spec>/implementation/pi-dogrulama.md` dosyasına yaz:
    - her doğrulama maddesi için komut, ölçüm ve sonuç;
    - monitörlü/monitörsüz süre ve FPS tablosu;
    - bilinen açı ölçüm geometrisi ve hata;
    - `ScalerCropMaximum` kaynağı;
    - Vision commit SHA'sı (`deploy.log`);
    - JSONL'den medyan/p95 hesaplamak için kullanılan komut. Bu komut belgeye yazılır; repoya script eklenmez.
  - [ ] 9.14 Kod değiştiyse laptopta yalnızca ilgili testleri çalıştır; Pi'de deploy aracının pytest çıktısını kontrol et.
  - [ ] 9.15 Commit:
    - Kod düzeltmesi varsa ayrı commit'te, dosyaları adıyla eklenir.
    - Önce tam proje kontrolü çalıştırılır.
    - `git add <spec>/implementation/pi-dogrulama.md <spec>/implementation/uygulama-notlari.md <spec>/tasks.md`
    - Mesaj: `2026-12-07-m10-tespit-govde-dogrultusu: Görev grubu 9 — Pi masa testi ve süre ölçümleri`

**Kabul Kriterleri:**
- Pi'de pytest geçer; Hailo duman testi çalışır.
- Açılış logu ve JSONL başlığı beklenen değerleri içerir. `ScalerCropMaximum` kaynağı doğrulanmış ve koda yansıtılmıştır. `dondur_180=true` iken kontrol geçer.
- İşaret testi geçer. Bilinen açı testinde azimut hatası ≤ 3°'dir ya da sapmanın sebebi notlarda yazılıdır.
- `donusum` medyanı ≤ 1 ms'dir ve FPS m00 kabul değerinin altına düşmemiştir. Monitörlü ve monitörsüz ölçümler ayrı ayrı `pi-dogrulama.md`'dedir.
- Servis disabled ve durdurulmuş kalmıştır.

### Dokümantasyon ve son kontrol

#### Görev Grubu 10: Uygulama notları, spec güncellemesi, son kontrol ve PR hazırlığı [Laptop]
**Bağımlılık:** Görev Grupları 1–9

- [ ] 10.0 Spec dokümantasyonunu koda yetiştir ve PR'ı hazırla
  - [ ] 10.1 `<spec>/implementation/uygulama-notlari.md`'yi tamamla:
    - Grup başına kararlar ve gerekçeler: öneri adların gerçek adları, normalize yöntemi, `DonusumAyarHatasi`'nın taban sınıfı, `ScalerCropMaximum` kaynağı, saat parametresi, sayaç adları.
    - Karşılaşılan sorunlar ve çözümleri.
    - Test sayıları (laptop ve Pi) ve CI sonucu.
  - [ ] 10.2 `spec.md`'yi güncelle:
    - "Pi'de doğrulanacak" maddeleri "doğrulandı (tarih, commit)" olarak işaretlenir; doğrulanamayanlar açık nokta olarak kalır. `implementation/pi-dogrulama.md`'ye bağlantı verilir.
    - Öneri adlar uygulamada değiştiyse spec'te düzeltilir.
    - "Değişiklik kaydı"na bir satır eklenir.
    - Kapsam değiştirilmez. Ortak spec'e ait varsayımlar varsayım olarak kalır.
  - [ ] 10.3 Açık noktaları notlarda listele:
    - monitörlü overlay ~22 ms, picamera2 `queue=False` ve DURUM satırının döngüyü takması (ayrı işler);
    - m10'un SITL doğrulaması (madde 10 tamamlanmadı);
    - kalibrasyon (madde 9) programın kullandığı `dondur_180` yönüyle yapılmalı; profildeki `cx`/`cy` yarım piksel kayması;
    - ortak spec'ler (madde 3, 4, 5) yazılınca piksel kuralı, frame'ler, JSONL ve `secilen`'in güncellenmesi;
    - madde 11'de seçim kuralı;
    - `SensorTimestamp` saat varsayımı;
    - dönüşüm medyanı 1 ms'yi aştıysa vektörize iş.
  - [ ] 10.4 Tam proje kontrolünü çalıştır: `.venv/bin/ruff format . && .venv/bin/ruff check . && .venv/bin/pytest -q`. `git status`'ta repo dışında kalması gereken dosya olmadığını kontrol et.
  - [ ] 10.5 Commit:
    - `git add <spec>/implementation/uygulama-notlari.md <spec>/spec.md <spec>/tasks.md`
    - Mesaj: `2026-12-07-m10-tespit-govde-dogrultusu: Görev grubu 10 — uygulama notları ve son kontrol`
  - [ ] 10.6 PR için kullanıcıya hatırlat; push ve PR açma kullanıcı onayıyla yapılır.
    - Önerilen başlık: `[M10] Tespit çıktısının body frame görüş doğrultusuna dönüştürülmesi`.
    - Açıklamada şunlar yer alır: spec bağlantısı, değişiklik özeti, test sonuçları, Pi doğrulama özeti ve "madde 10 bu PR'la tamamlanmış olmaz (SITL doğrulaması açık)" notu.
    - Merge koşulu: CI `ci (3.12)` ve `ci (3.13)` yeşil, en az 1 onay, squash merge.
    - Bu sürüm SITL'de ya da uçuşta kullanılacaksa `tez-*` tag'ini kullanıcı iki repoda aynı adla açar; araç otomatik açmaz.

**Kabul Kriterleri:**
- Kararlar, gerekçeler, test sonuçları ve sorunlar spec klasöründe yazılıdır; doküman koddan geri kalmamıştır.
- "Pi'de doğrulanacak" maddelerinin her biri için bir sonuç ya da açık nokta notu vardır.
- Tam proje kontrolü geçer. PR başlığı ve açıklaması hazırdır.

---

## Yürütme Sırası

1. Görev Grubu 1 — İç parametre ölçeği, montaj eğimi ve gövde açıları [Laptop/CI]
2. Görev Grubu 2 — `donusum` ayar bölümü ve profil yolu kuralı [Laptop/CI] (1 ile paralel olabilir)
3. Görev Grubu 3 — `ScalerCropMaximum` okuma [Laptop/CI] (1–2 ile paralel olabilir)
4. Görev Grubu 4 — Tespit-dönüşüm bağlantı modülü [Laptop/CI] (1 ve 2'den sonra)
5. Görev Grubu 5 — Önizlemede seçilen kişi ve açılar [Laptop/CI]
6. Görev Grubu 6 — Açılışta profil, eğim, ölçek ve görüş alanı kontrolü [Laptop/CI]
7. Görev Grubu 7 — JSONL v2, FRD süreleri ve döngü entegrasyonu [Laptop/CI]
8. Görev Grubu 8 — Test boşluk analizi, README ve tam kontrol [Laptop/CI]
9. *(Kullanıcı onayıyla push; CI yeşil)*
10. Görev Grubu 9 — Pi masa testi ve süre ölçümleri [Pi, ana oturum, kullanıcıyla]
11. Görev Grubu 10 — Uygulama notları, spec güncellemesi, son kontrol ve PR hazırlığı [Laptop]
