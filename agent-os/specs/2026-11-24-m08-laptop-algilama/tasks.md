# Görev Listesi: m08 — Simülasyonda Hailo olmadan algılama

## Genel Bakış

- Spec: `spec.md` · Gereksinimler: `planning/requirements.md` · Görsel: `planning/visuals/01-dort-model-ornek-kutular.png`.
- Repo: `Vision`, dal `ozellik/m08-laptop-algilama` (m12 main'e girdikten sonra main'den; `../2026-11-24-m12-vision_zinciri/planning/karar.md` §4).
- Toplam: 4 görev grubu, 29 alt görev. Tahmini süre ~1,5 iş günü (GG1 0,5 · GG2 0,25 · GG3 0,25 · GG4 0,5).

### Başlamadan önce

- m12'nin sözleşmeleri, algılayıcı alt süreci, ayar kanalı ve `vision_ayar` main'de (ya da bu dalın tabanında).
- Model dosyaları `~/auto-follow-modeller/`'de (H9 önerisi; Claude kopyalar, repo dışı). `.pt` yolu için Vision `.venv`'e
  Ultralytics + torch kurmak **H8'e ve Ahmet'in onayına bağlı** (paket kurmak onay ister); karar gelene kadar 2. grup
  yalnız "paket yok" yolunu kurar ve sınar, `.pt` ölçümü `.venv-tez`'le yapılır.

### K11 (27.11)

- Tek insan olacak: hedef seçme yalnız güven eşiği + en güvenli kutu (`en_guvenli`); m11'in ayrıntılı seçicisi
  yapılmaz. Komut adları alt çizgili (`vision_zinciri`, `vision_ayar`). Ö5: `model` isteğinde isteğe bağlı `sinif`.

### Tüm görev grupları için geçerli kurallar

m12 `tasks.md`'deki kurallar aynen geçerli (Python 3.12 / 3.13, ruff, kural 7 ve 9, adlar öneri, "Varsayımlar"
işaretlemesi, 2–8 test, grup sonu doğrulaması ayrı satırlarda, grup başına commit
`2026-11-24-m08-laptop-algilama: Görev grubu <N> — ...`, dosyalar adıyla, push / amend / rebase yok, Kendin dene
kuralları ve görsel çıktı). Ek olarak:
- Model dosyası gerektiren testler CI'da atlanır (`pytest.mark.skipif`, dosya yoksa); CI'da yalnız ağsız testler
  (decode, sınıf kuralı, denetim sırası) koşar.
- Ultralytics gerektiren testler paket yoksa atlanır.

## Görev Listesi

### Algılayıcılar

#### Görev Grubu 1: `opencv_onnx` algılayıcısı, resmî ONNX dosyaları, model tarifleri
**Bağımlılıklar:** m12

- [x] 1.0 Varsayılan algılayıcıyı kur
  - [x] 1.1 2–8 odaklı test yaz (öneri `tests/test_algilama_onnx.py`)
    - Saf decode, tek sınıf: sentetik ağ çıktısı → letterbox geri alınmış tam çözünürlük kutuları (bilinen değerler)
    - COCO (80 sınıf): yalnız en iyi sınıfı insan olan adaylar kalır
    - NMS: aynı kişiye iki aday (IoU > 0,7) → tek kutu; ayrı iki kişi → iki kutu
    - Eşik değişimi: 0,25'te kalan kutu 0,5'te düşer; ağ nesnesi yeniden kurulmaz
    - Başka nc (ör. 3) ve `sinif` yok → Türkçe ret; çıkış biçimi (1, 4 + nc, N) değil → ret
    - Kırpma ve en az 1 px kuralı; çıktı güvene göre azalan
    - (Dosya varsa) `~/auto-follow-modeller/v0.2_384x640.onnx` gri karede çalışır, 0 kutu
  - [x] 1.2 Decode'u saf işlev olarak yaz (öneri `src/vision/algilama/yolo_cikti.py`): letterbox, eşik, sınıf, NMS,
    geri alma, kırpma; p1 `OnnxAlgilayici`'den
  - [x] 1.3 `opencv_onnx` türünü m12'nin algılayıcı alt sürecine ekle (öneri `src/vision/algilama/onnx_opencv.py`): ağı
    yükleme, `setNumThreads`, giriş boyu tariften, ısınma, `guven` ayarını alma
  - [x] 1.4 ONNX'leri resmî yolla üret (Claude, `.venv-tez`; spec gereksinim 7): v0.1, v0.2, v0.3, yolov8s; 384 × 640,
    opset 17, `simplify=False`; `onnx.checker`, `.pt` ile aynı karede kutu farkı; sha256 ve komut
    `implementation/karar-ve-olcum.md`'ye
  - [x] 1.5 Tarifleri yaz: `config/tarifler/v01_onnx.yaml`, `v02_onnx.yaml`, `v03_onnx.yaml`, `coco_onnx.yaml`,
    `pi_v02_onnx.yaml`; m12 profillerinde izinli algılayıcılara `opencv_onnx`'i ekle
  - [x] 1.6 Yalnız 1.1'deki testleri çalıştır
  - [x] 1.7 Grup sonu doğrulaması
  - [x] 1.8 Commit: `2026-11-24-m08-laptop-algilama: Görev grubu 1 — OpenCV DNN + ONNX algılayıcısı ve tarifler`

**Kabul Kriterleri:**
- 1.1'deki testler geçer; `vision_zinciri v02_onnx` simde insanı bulur.

**Kendin dene** (sim açık, dron 9 m'de; zincir gölgede)

1. Birinci terminal:
```
cd ~/Desktop/Projects/Auto-Follow/Autopilot
make px4_sitl gz_x500_kamera_35_duz_alan
```
2. QGC'yi Claude açar.
3. `pxh>` satırında: `commander takeoff`
4. İkinci terminal:
```
cd ~/Desktop/Projects/Auto-Follow/Vision
.venv/bin/vision_zinciri v02_onnx
```
Görürsün: `Algılayıcı hazır: v0.2_384x640.onnx@... (ilk çağrı .. ms)`, sonra her saniye
`.. kare/s   algılama 8x ms   kutu 1   hedef var`.
5. Üçüncü terminal: `sim-rota model_testi`
Görürsün: insan uzaklaştıkça (`yaklas` bölümünün başı) ya da kenarda yarım kalınca bazı satırlarda `kutu 0   hedef YOK`.
6. İkinci terminalde Ctrl+C; `pxh>` satırında `commander land`.

#### Görev Grubu 2: `ultralytics_pt` algılayıcısı (isteğe bağlı)
**Bağımlılıklar:** Görev Grubu 1; H8 (paketin yeri) ve Ahmet'in kurulum onayı yalnız `.pt`'nin Vision `.venv`'de
çalışması için

- [x] 2.0 `.pt` yolunu kur
  - [x] 2.1 2–8 odaklı test yaz (öneri `tests/test_algilama_pt.py`)
    - Paket yokken (içe aktarma hatası taklit edilir): Türkçe ret, eski algılayıcı sürer
    - Ortam değişkenleri içe aktarmadan önce kurulur (`ULTRALYTICS_SAFE_LOAD`, `YOLO_OFFLINE`, `YOLO_AUTOINSTALL`,
      `YOLO_CONFIG_DIR` ev klasörü değil)
    - Sınıf kuralı: tek sınıf "Persona" → 0; çok sınıfta "person"; "person" yoksa ret (sahte `names` ile)
    - (Paket ve dosya varsa) v0.2 `.pt` gri karede çalışır; aynı karede `.onnx` ile kutu farkı < 1 px
  - [x] 2.2 `ultralytics_pt` türünü yaz (öneri `src/vision/algilama/ultralytics_pt.py`; p1 `UltralyticsAlgilayici`):
    yalnız seçilince içe aktarma, iş parçacığı sınırı (her çağrıdan sonra), RGB → BGR, `classes`, `iou`, `conf`
  - [ ] 2.3 (AÇIK: H8 gelmedi; `implementation/karar-ve-olcum.md`) H8 kararına göre sabit sürümleri yaz (öneri `requirements/laptop-pt.txt`: `ultralytics==8.4.174`,
    `torch==2.14.1+cpu`, `torchvision==0.29.2+cpu`, PyTorch CPU dizini); kural 4 gereği aynı değişiklik Autopilot
    `VERSIONS.md` ile çatıdaki `docs/02-...` ve `tech-stack.md`'ye de girer (repo başına bir PR, PR'lar birbirine
    bağlanır; çatıyı repo sorumlusu günceller). H8 gelmediyse bu alt görev açık kalır ve
    `implementation/karar-ve-olcum.md`'de yazılır
  - [x] 2.4 `config/tarifler/v02_pt.yaml`; `sim` profilinde `ultralytics_pt` izinli
  - [x] 2.5 Yalnız 2.1'deki testleri çalıştır
  - [x] 2.6 Grup sonu doğrulaması
  - [x] 2.7 Commit: `2026-11-24-m08-laptop-algilama: Görev grubu 2 — Ultralytics + .pt algılayıcısı`

**Kabul Kriterleri:**
- 2.1'deki testler geçer (paket gerektirenler paket yoksa atlanır); paket yokken `.pt` Türkçe nedenle reddedilir.

**Kendin dene** (sim gerekmez)
```
cd ~/Desktop/Projects/Auto-Follow/Vision
.venv/bin/vision_zinciri v02_pt
```
Görürsün: paket kurulu değilse `HATA: Ultralytics kurulu değil: .pt yerine aynı modelin .onnx'ini seçin`; kuruluysa
(H8 sonrası) `Algılayıcı hazır: person_detection_model_v0.2.pt@...` ve sim kapalı olduğu için `kare bekleniyor`.
Ctrl+C ile çık.

### Model yükle ve güven eşiği

#### Görev Grubu 3: "Model yükle" denetimi, model takası ve canlı güven eşiği
**Bağımlılıklar:** Görev Grubu 1 (2 isteğe bağlı)

- [x] 3.0 Çalışan zincirde model ve eşik değişsin
  - [x] 3.1 2–8 odaklı test yaz (öneri `tests/test_model_yukle.py`)
    - Uzantı kuralı: `.txt` → ret; `sim`'de `.hef` → ret; `pi`'de `.pt` → ret (Türkçe nedenler spec'teki gibi)
    - Bozuk `.onnx` (rastgele baytlar) → HATA, eski model ve alt süreci sürer, durumda eski adı
    - Geçerli takas (iki küçük test ağı ya da sahte algılayıcı türü): yeni ad ve sha256 kare sınırında durumda;
      eski alt süreç kapanır; takas olayı `olaylar.txt`'de
    - `guven 0.5` kabul, sonraki karede geçerli, alt süreç kimliği aynı; `guven 0.99` ve `guven -1` ret
    - Açılışta tarifteki model geçmezse zincir 2 ile çıkar
    - Ö5 (K11): sınıf belirsiz modelde `sinif` yoksa ret ve cevapta `siniflar`; `sinif` verilince kabul
  - [x] 3.2 Model denetimini yaz (öneri `src/vision/algilama/model_denetimi.py`): spec gereksinim 4'teki sıra, profil
    kuralları, zip imzası, görev ve sınıf, süre sınırı
  - [x] 3.3 Ayar kanalına `model` ve `ayar guven` isteklerini ekle; m12'nin blok değiştirme yolunu kullanarak kare
    sınırında süreç takası; kaybedilen kare ve süre olayı
  - [x] 3.4 `vision_ayar`'a `model <dosya>` ve `guven <değer>` kısa adlarını ekle
  - [x] 3.5 Yalnız 3.1'deki testleri çalıştır
  - [x] 3.6 Grup sonu doğrulaması
  - [x] 3.7 Commit: `2026-11-24-m08-laptop-algilama: Görev grubu 3 — Model yükle ve canlı güven eşiği`

**Kabul Kriterleri:**
- 3.1'deki testler geçer; yanlış dosyada zincir hiç durmaz, eski model sürer.

**Kendin dene** (1. gruptaki 1–4. adımlar: sim, QGC'yi Claude açar, kalkış, `vision_zinciri v02_onnx`; insan 13 m önde dururken)

Üçüncü terminal:
```
cd ~/Desktop/Projects/Auto-Follow/Vision
.venv/bin/vision_ayar guven 0.9
```
Görürsün: `Tamam: güven eşiği 0,90 (sonraki kareden)`; zincir satırlarında `kutu 0   hedef YOK` (v0.2'nin güveni 0,69–0,80).
```
.venv/bin/vision_ayar guven 0.25
```
Görürsün: kutu yeniden bulunur.
```
.venv/bin/vision_ayar model ~/auto-follow-modeller/v0.3_384x640.onnx
```
Görürsün: `Tamam: model v0.3_384x640.onnx@... (.. s'de yüklendi ve sınandı)`; zincirin satırı kesilmeden sürer.
```
.venv/bin/vision_ayar model ornek_bloklar/yon_bozuk.py
```
Görürsün: `HATA: model dosyası .onnx ya da .pt olmalı`; zincir v0.3 ile sürer.

### Doğrulama

#### Görev Grubu 4: Test gözden geçirme, simde ölçüm ve karar belgesi
**Bağımlılıklar:** Görev Grupları 1–3

- [x] 4.0 m08'in doğrulamasını yap ve kararı belgele
  - [x] 4.1 1–3. grupların testlerini gözden geçir (~15–20 test); kritik boşluklar için en çok 10 ek test
  - [x] 4.2 (v0.3 simde canlı koşulmadı: yalnız kayıttan ve takas koşusunda; `implementation/karar-ve-olcum.md` §12) Gölge ölçümü (Claude, yalıtılmış penceresiz deneme simi, `model_testi`): `v01_onnx`, `v02_onnx`, `v03_onnx`,
    `coco_onnx`, `v02_pt`; algılama oranı, yanlış alarm, IoU, yön hatası, model süresi, kare hızı, yaş, RTF, işlemci;
    kırılım (bölüm, uzaklık, görünürlük, bakış); örnek kare resmi `planning/visuals/01-dort-model-ornek-kutular.png`'nin
    renkleriyle yeniden çizilir
  - [x] 4.3 İki yolun eşitliği: aynı kayıtlı videonun her karesinde (`her_kare: true`) v0.2 `.onnx` ↔ `.pt`; p1'deki
    %60,7 / %68,6 farkının nedeni yazılır
  - [x] 4.4 Eşik ve takas: v0.3 için 0,25 ve 0,5; koşu sırasında canlı model takası (süre, kaybedilen kare); RTF için
    iş parçacığı 2 ve 4
  - [x] 4.5 `implementation/karar-ve-olcum.md`: laptop yönteminin kararı ve gerekçesi, ölçüm tabloları ("Ölçütler"
    satırları), Pi + Hailo karşılaştırmasının nerede ve nasıl yapılacağı (m07 / m23; aynı tarif ve aynı kayıtlı videoyla),
    sınırlar (sim → uçuş), `tech-stack.md` için Hüseyin'e öneri metni, Ortatepe'ye notlar
  - [x] 4.6 Bütün takım: ruff format, ruff check, pytest; `git status` temiz
  - [x] 4.7 Commit: `2026-11-24-m08-laptop-algilama: Görev grubu 4 — ölçüm ve karar belgesi`

**Kabul Kriterleri:**
- Bu spec'in testleri geçer; en çok 10 ek test.
- Simdeki algılama gerçek değerlere karşı ölçülmüş, laptop yönteminin kararı gerekçesiyle yazılmıştır (m08'in
  doğrulaması; Pi + Hailo farkı m07 / m23'e devredilmiş olarak açıkça yazılı).

**Kendin dene** (ölçümü Claude yapar; Ahmet sonucu görür)

Claude karşılaştırma resmini ve tabloyu `implementation/karar-ve-olcum.md`'ye koyar ve Ahmet'e gösterir: dört modelin
bölüm bölüm algılama oranı çubukları ve aynı iki karede kutular (görseldeki renklerle). Ahmet'in kendisi denemek isterse
1. gruptaki adımlar `v02_onnx` yerine `coco_onnx` ve `v03_onnx` ile tekrarlanır.

### Açık bloklar (K12, 28.11)

#### Görev Grubu 5: Model kartı (durum mesajı sürüm 2'nin İnsanı bul slotu)
**Bağımlılıklar:** Görev Grupları 1–4; m12 Görev Grubu 7 (slotlar). Dal `deney/m12-acik-bloklar` (m12 ile aynı yerel dal).

- [x] 5.0 Model kartını algılayıcı sürecinden durum mesajına taşı (spec gereksinim 9)
  - [x] 5.1 2–8 odaklı test yaz (öneri `tests/test_model_karti.py`; sahte ONNX ile)
    - `opencv_onnx`: sürecin hazır mesajında sınıflar, insan sınıfı ve giriş; karenin boyundan ölçek ve kenar (2304 × 1296 →
      384 × 640: 0,2778 ve [0, 12])
    - Uzun sınıf listesi kırpılır (100 ad, 32 harf); model olmayan algılayıcıda `model: null`
    - Model takasından sonra kart yeni modelinki
  - [x] 5.2 `OnnxAlgilayici.kart()`, `UltralyticsAlgilayici.kart()`; süreç hazır mesajına kartı ekler; ana sürecin
    `SurecAlgilayici.kart`'ı
  - [x] 5.3 Yalnız 5.1'in testleri, grup sonu doğrulaması; m10 dosyaları `91cf65a` ile aynı
  - [ ] 5.4 Commit: `2026-11-24-m08-laptop-algilama: Görev grubu 5 — model card in the status (K12)`

Uygulandı (vb, 28.11): `OnnxAlgilayici.kart()` (`nc` ilk karede), `UltralyticsAlgilayici.kart()` (`input` `null`,
`imgsz`; v0.2 `.pt` ile `.venv-tez`'de denendi: `['Person']`, sınıf 0), sürecin hazır mesajı 4 öğe, `SurecAlgilayici.kart`;
ölçek ve kenarı m12'nin `Zincir.model_karti()`'sı karenin boyundan hesaplar, sınıfları 100 ad / 32 harfe kırpar. 3 test.

Algılama metrikleri m12'nin 10. grubunda yazılır (aynı pencere, bütün slotlar); bu spec'in tanımlarıyla.

## Uygulama Sırası

1. Görev Grubu 1
2. Görev Grubu 2 (H8 beklenirken paket yok yolu)
3. Görev Grubu 3
4. Görev Grubu 4
5. Görev Grubu 5 (açık bloklar; m12 GG7'den sonra)
