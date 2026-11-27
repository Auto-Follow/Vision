# Specification: m08 — Simülasyonda Hailo olmadan algılama

Yol haritası maddesi: **m08**. Dal `ozellik/m08-laptop-algilama`, PR `[M08] Laptop'ta Hailo'suz algılama`.
Kaynaklar: `planning/requirements.md` (çelişirse o geçerlidir), `../2026-11-24-m12-vision_zinciri/planning/karar.md`. **m12'ye bağlıdır**: sözleşmeler
(`Kare`, `Kutu`), algılayıcı alt süreci, blok sınayıcısı, ayar kanalı ve `vision_ayar` m12'de kurulur. Adlar öneridir.

## Goal

Laptop'ta (simde) Hailo olmadan insan algılamanın yolunu gerekçesiyle seçmek ve Vision zincirine uygulamak: varsayılan
OpenCV DNN + ONNX, isteğe bağlı Ultralytics + `.pt`; çalışan zincirde modeli dosya seçerek değiştirmek ve güven
eşiğini canlı ayarlamak; Ortatepe'nin modellerini simde gerçek değerlere karşı ölçmek.

## User Stories

- Ahmet olarak, çalışan zincire başka bir model dosyası vermek ve güven eşiğini değiştirmek istiyorum; böylece
  arayüzdeki "Model yükle" ve kaydırıcının arkasındaki işi bugünden terminalden deneyebileyim.
- Yusuf Ortatepe olarak, eğittiğim `.pt` ya da `.onnx` modelini simde, dron uçarken, gerçek kutuya karşı ölçmek
  istiyorum; böylece hangi modelin nerede kaçırdığını (uzaklık, kenar, bakış açısı) görebileyim.
- Tez yazarı olarak, laptop yönteminin neden seçildiğini ve Pi + Hailo'dan nasıl farklı olacağını ölçümlerle yazmak
  istiyorum.

## Specific Requirements

**1. Laptop yönteminin kararı**
- Varsayılan algılayıcı OpenCV DNN + ONNX. Gerekçe (K2, v1): aynı ağırlıkla Ultralytics'le birebir aynı kutular (4 model
  × 10 kare, IoU 1,000); hız farkı küçük (boş makinede 53–56 / 57–64 ms); Hailo'ya dönüştürülecek ONNX'in aynısı (sim tam
  o ağı çalıştırır); PyTorch ve pickle yok; Vision'a paket eklemez; Pi'de işlemci yedeği.
- Ultralytics + `.pt` isteğe bağlı ikinci yoldur: Ortatepe'nin ortamı, `.onnx`'e çevrilmemiş model için.
- Karar ve ölçümler `implementation/karar-ve-olcum.md`'ye yazılır; `tech-stack.md`'deki "Laptop'ta Hailo olmadan
  algılama: Karar bekliyor" satırı için Hüseyin'e öneri metni hazırlanır (çatıyı repo sorumlusu günceller).

**2. `opencv_onnx` algılayıcısı**
- m12'nin algılayıcı alt sürecinde bir tür olarak çalışır; `cv2.setNumThreads(is_parcacigi)`, varsayılan 4.
- Giriş: tarifteki `giris` [yükseklik, genişlik], varsayılan 384 × 640; gri (114) kenar dolgulu letterbox; ağ RGB
  bekler (çevrilmez).
- Çıkış YOLOv8 biçimi (1, 4 + nc, N): kutu ortası, en, boy (ağ pikseli) + sınıf skorları. Başka biçim (segmentasyon,
  poz) Türkçe nedenle reddedilir.
- Sınıf: nc = 1 → sınıf 0; nc = 80 → sınıf 0 (COCO "person") ve yalnız en iyi sınıfı insan olan adaylar; başka nc →
  tarifte `sinif` zorunlu, yoksa ret.
- Son işlem: eşik (güven) → NMS (IoU 0,7, sabit, ayar değil) → letterbox'ı geri alma → tam çözünürlükte kırpma → en az 1
  px kutular → güvene göre azalan. Saf bir işlevde (ağ çıktısı → kutular) toplanır ki ağsız test edilebilsin.
- Güven eşiği son işlemde uygulanır; değişince ağ yeniden yüklenmez.

**3. `ultralytics_pt` algılayıcısı (isteğe bağlı)**
- Yalnız seçilince içe aktarılır. İçe aktarmadan önce: `ULTRALYTICS_SAFE_LOAD=1`, `YOLO_OFFLINE=1`,
  `YOLO_AUTOINSTALL=0`, `YOLO_VERBOSE=0`, `YOLO_CONFIG_DIR` geçici bir klasör (ev klasörüne ve depoya yazmaz).
- `torch.set_num_threads(is_parcacigi)`; Ultralytics ilk çağrıda değiştirdiği için her çağrıdan sonra yeniden.
- Kare RGB'den BGR'ye çevrilir (Ultralytics NumPy kareyi OpenCV gibi BGR alır); `imgsz` 640, `classes=[sinif]`,
  `iou` 0,7, `conf` = güven eşiği, `device="cpu"`.
- Sınıf: `model.names` tek sınıfsa 0; çoksa adı "person" olan (büyük/küçük harf fark etmez); yoksa ret.
- Paket kurulu değilse: "Ultralytics kurulu değil: .pt yerine aynı modelin .onnx'ini seçin (sürüm kararı H8)"; zincir
  çökmez, eski model sürer.

**4. "Model yükle" (zincirin sağladığı yüz; düğme m20'de)**
- Ayar kanalında `model` isteği (`{"komut": "model", "yol": ..., "sinif": <isteğe bağlı tam sayı>}`; `sinif` s2'nin
  Ö5'i, K11) ve terminalde `vision_ayar model <dosya>`; tarifteki
  `algilayici.model` de açılışta aynı denetimden geçer (geçmezse zincir Türkçe hata ve 2 ile çıkar).
- Denetim sırası: (1) uzantı ve profil kuralı; (2) `.pt` ise zip imzası (`PK\x03\x04`); (3) yeni alt süreçte yükleme
  (güvenli yükleme); (4) görev algılama mı; (5) sınıf kuralı; (6) gri karede deneme çıkarımı, süre sınırlı (varsayılan
  20 s: torch'lu ilk yükleme ~2,5 s); (7) geçerse kare sınırında yeni sürece geçilir, eski süreç kapanır.
- Geçmezse eski model ve süreci sürer; cevap "HATA: <neden>"; hiçbir zaman sessizce modelsiz kalınmaz.
- **Ö5 (s2, K11):** sınıf belirsizse (ONNX'te 1 ya da 80 dışında nc; `.pt`'de "person" adı yok ve birden çok sınıf) ve
  istekte `sinif` yoksa ret cevabına `siniflar` alanı eklenir (`.pt`: adlar listesi; ONNX: sınıf sayısı); arayüz
  (m20) seçtirip isteği `sinif` ile yineler. `sinif` verilirse 0 ≤ sinif < nc olmalı.
- Takasta işlenemeyen kare sayısı ve süre ölçülür, olay olarak (`olaylar.txt`) ve durumda görünür; model adı ve sha256
  durumda, `tarif.yaml` kopyasında (açılış modeli) ve olaylarda (sonradan takılan).
- Takas kilidi m12'deki gibi: `pi` profilinde arm'lıyken ya da arm durumu bilinmezken ret.

**5. Canlı güven eşiği**
- `vision_ayar guven <değer>` ve ayar kanalında `ayar guven`; aralık 0,05–0,95; varsayılan 0,25; bir sonraki karede
  geçerli; alt süreç yeniden başlamaz (testte süreç kimliği aynı kalır).
- Kaydırıcının adımı (0,05) arayüzün işidir (m20); zincir aralıktaki her değeri kabul eder ve olduğu gibi kaydeder.
- Durumda `ayarlar.guven`; olaylarda eski → yeni değer.
- **K11 (27.11):** tek insan olduğu için güven eşiği hedef seçmenin tek ayarıdır (eşiği geçen kutulardan en güvenlisi
  seçilir); arayüzün kaydırıcısı bu değeri değiştirir.

**6. Profil kuralları, tarifler, model dosyaları**
- `sim`: `.onnx` → `opencv_onnx`, `.pt` → `ultralytics_pt`, `.hef` → ret ("Hailo modeli yalnız Pi'de çalışır; aynı
  modelin .onnx ya da .pt'sini seçin"), başka → ret.
- `pi`: `.onnx` → `opencv_onnx` (işlemci yedeği), `.pt` → ret ("önce .hef'e çevrilmeli"), `.hef` → ret ("Hailo bloğu
  henüz yok: m07 / m23"), başka → ret.
- Tarifler (hepsi `kip: golge`): `v01_onnx`, `v02_onnx`, `v03_onnx`, `coco_onnx`, `v02_pt` (sim) ve `pi_v02_onnx` (pi);
  seçici m12'nin `en_guvenli`'si. **K11 (27.11, Ahmet): simde ve uçuşta tek insan olacak** → hedef seçme yalnız
  güven eşiği + en güvenli kutu; m11'in ayrıntılı seçicisi (kilitlenme, çoklu kişi) yapılmaz, tarifler `en_guvenli`'de
  kalır.
- Model dosyaları depo dışında (kural 9); tarifler `~/auto-follow-modeller/<ad>` yolunu gösterir (H9 önerisi; klasör
  Ahmet'te var). Dosyaları oraya Claude koyar (kalıcı kopyalar `Follow/3_m06_Simulasyon/Deneme/modeller/`).

**7. ONNX dosyalarının resmî yolla üretilmesi** (zincirin dışında, Claude yapar)
- `.venv-tez`'deki Ultralytics'in kendi dışa aktarımıyla (`onnx` 1.17.0 orada sabit, Adım 43): 384 × 640 giriş, opset
  17, `simplify=False`; `YOLO_AUTOINSTALL=False`, `YOLO_OFFLINE=1`. a2'nin yamalı dosyaları yerine bunlar kullanılır.
- Her dosya için: `onnx.checker` temiz, çıkış biçimi, aynı karede `.pt` ile kutu farkı; sha256 ve dışa aktarma komutu
  karar belgesine yazılır. Çevirme zincire konmaz.

**8. Simde ölçüm**
- Gölge kipinde (`sim-yon` uçurmaz, dron 9 m'de Hold), `model_testi`, `gercek_degerler.py` ile birlikte; her tarif
  için aynı koşu düzeni; ayrıca bölüm, uzaklık bandı, tam / kısmi görünürlük ve bakış açısına göre kırılım (p1'in
  `--kirilim`'i).
- İki yolun eşitliği: aynı kayıtlı videonun her karesinde (m12 `video`, `her_kare: true`) v0.2 `.onnx` ile `.pt`; kutu
  çiftlerinin IoU'su ve güven farkı.
- Eşik denemesi: v0.3 için 0,25 ve 0,5; canlı model takasının süresi ve kaybedilen kare sayısı.
- Sonuçlar, commit'ler, sürümler ve ölçüm betiklerinin yeri `implementation/karar-ve-olcum.md`'ye.

**9. Açık bloklar (K12, 28.11): model kartı ve algılama metrikleri** (terimler K13; şema m12 spec'inin "Varsayımlar"ında)
- İnsanı bul slotunun (`algilayici`) durumu m12'nin durum mesajı sürüm 2'sindedir (m12 spec §12). m08'in payı **model
  kartı**: algılayıcı süreci hazır olunca modelin `classes` (sınıf adları, en çok 100, her biri en çok 32 harf),
  `classes_n`, `class` (insan sayılan sınıfın sırası, sınıf kuralı gereksinim 2) ve ağ girişini (`input` [Y, G]) ana
  sürece bildirir; ana süreç karenin boyundan `scale` ve `offset`'i (Ultralytics'in letterbox'ı, `yolo_cikti.letterbox_olcegi`)
  hesaplar. `ultralytics_pt`'de giriş ve ölçeği Ultralytics seçer: `input`, `scale`, `offset` `null`, `imgsz` yazılır.
  Kart model takasında yenilenir; model türü olmayan algılayıcıda `model: null`.
- Arayüz "modelin gördüğü kare"yi (tasarım §5.2) bu üç değerle çizer; model dosyası arayüzde yeniden açılmaz.
- **Algılama metrikleri** (canlı, son 30 s; m12 spec §15): `recall` (bulma oranı), `false_alarm`, `iou_median`,
  `ms_median`, `ms_p95`, `confidence_median`; tanımlar bu spec'in 8. gereksinimindeki ölçümün (p1 `degerlendir.py`)
  aynısı: görünür kare = görünen pay ≥ 0,5, bulundu = resme kırpılmış gerçek kutuyla IoU ≥ 0,3. Resmî sayılar yine
  kayıttan (`cevrimdisi.sh`) çıkar; canlı metrik izleme içindir.
- Confidence eşiğinin sınırları (0,05–0,95, `yolo_cikti.GUVEN_ARALIGI`) kataloğun `algilayici.yaml`'ındaki sınırla aynı
  (m12'nin katalog testi).

## Visual Design

**`planning/visuals/01-dort-model-ornek-kutular.png`**
- Dört modelin aynı iki karedeki kutuları ve simin doğru kutusu: ölçümün sorduğu şey (kaçırma, çift kutu, kutu ortasının
  kayması) bu resimde görünür; ölçüm grafikleri aynı renkleri kullanır (turuncu v0.1, kırmızı v0.2, mor v0.3, mavi COCO).

## Existing Code to Leverage

**p1 `algilayici.py` (`Follow/3_m06_Simulasyon/Bloklar_Arastirmasi/p1_prototip/`)**
- `OnnxAlgilayici` (letterbox, decode, çok sınıflıda "en iyi sınıf insan" kuralı, `NMSBoxes`), `UltralyticsAlgilayici`
  (ortam değişkenleri, iş parçacığı, BGR, sınıf kuralı); m12'nin alt sürecine tür olarak taşınır, decode saf işleve
  ayrılır.

**m12 (bu spec'in önkoşulu)**
- Algılayıcı alt süreci, blok sınayıcısı (ayrı süreç + süre sınırı), ayar kanalı ve `vision_ayar`, durum ve kayıt
  alanları; m08 yalnız iki tür, `model` ve `guven` isteklerini ekler.

**a2 betikleri (`Bloklar_Arastirmasi/a2_algilama/betikler/`)**
- `onnx_disa_aktar.py`, `olc.py`: dışa aktarma ve iki yolun karşılaştırması; resmî dışa aktarma ve eşitlik ölçümü için
  örnek.

**m06 Adım 43**
- `YOLO(...).export(format="onnx", opset=17, simplify=False)` 1,3 s; `onnx.checker` temiz; OpenCV + `.onnx` ile
  Ultralytics + `.pt` aynı karede < 0,6 px fark.

## Out of Scope

- Hailo `.hef` algılayıcısı, HailoRT, Pi'de koşu ve Pi + Hailo ile ölçülen farklar (m02, m07, m23).
- `.pt` → `.onnx` çevirmenin zincire ya da arayüze konması.
- Model eğitimi, veri seti, etiketleme (Aşama 8).
- Arayüzün dosya penceresi, sürükle-bırak, kaydırıcı ve sınıf listesinden seçtirme penceresi (m20).
- Ayrıntılı hedef seçici (kilitlenme, çoklu kişi) ve hedef kaybı toleransı (m11; K11: tek insan olduğu için
  ayrıntılı seçici yapılmaz).
- Modellerin "asıl" olanını seçmek (Ortatepe'nin kararı) ve v0.3'teki veri sızıntısı şüphesinin incelenmesi.
- İş parçacığı ve giriş boyu dışında hız iyileştirmeleri (ör. GPU, OpenVINO): yeni paket ister, ayrı karar.
- Model dosyalarının ortak saklama yerinin kurulması (H9).

## Varsayımlar

Ortak spec'ler (m03–m05) yazılmadı; m12'nin "Varsayımlar"ı aynen geçerli. Bu spec'e özgü olanlar:

- **Kutu kuralı.** Algılayıcıların çıkışı tam çözünürlükte, sol üst köşe orijinli sürekli piksel koordinatıdır (m12);
  letterbox geri alındıktan sonra görüntüye kırpılır.
- **Model biçimi.** YOLOv8 algılama başlığı (Ortatepe'nin üç modeli ve COCO yolov8s: 640 ile eğitilmiş YOLOv8s);
  başka mimari (ör. YOLOv11, RT-DETR) bu spec'te denenmedi, çıkış biçimi farklıysa reddedilir.
- **Sınıf adları.** ONNX'teki ad bilgisi OpenCV'den okunmaz; 1 ve 80 sınıf kuralı yukarıdaki gibi. Ultralytics'te
  `model.names`.
- **Eşik.** Varsayılan 0,25; NMS IoU 0,7. Hailo'da NMS eşiği derlemede gömülür (tasarım 4.4); Pi'de eşik yalnız onun
  üstüne çıkabilir: m07.
- **Sim ile gerçek.** Simdeki bulma oranları uçuşa taşınamaz (3B insan modeli, düz ışık, bulanıklık yok; tasarım 4.2);
  simin güçlü olduğu yer zincirin doğruluğu. INT8 Hailo modeli sim sonuçlarına göre iyimser sonuç verir.
- **Paketler** (H8): `ultralytics==8.4.174`, `torch==2.14.1+cpu`, `torchvision==0.29.2+cpu` bugün `.venv-tez`'de kurulu,
  hiçbir dosyada sabit değil.

## Ölçütler

Eşikler m01'in işi (**Karar bekliyor**). "Ön değer" p1'in 24.11 koşularındandır (`p1_prototip/olcumler/a_*/ozet.json`;
p1'in `olcumler.md` raporu henüz gelmedi), kesin değildir; bu spec'in ölçümü yerine geçmez.

| Ölçüt | Tanım | Ön değer (p1) |
|---|---|---|
| Algılama oranı | insanın en az yarısı görünürken IoU ≥ 0,3 kutu bulunan kare payı | v0.2 onnx %60,7 · v0.2 pt %68,6 · COCO onnx %99,0 |
| Yanlış alarm | insan görünmezken kutu bulunan kare payı; dakikadaki yanlış kutu | 0 |
| Yön hatası | seçilen kutunun ortasından m10 yönü ile gerçek yön arası açı (ortanca, p95, en çok) | v0.2 0,22° / 0,64° / 2,7° · COCO 0,18° / 0,81° / 2,4° |
| Model süresi | algılayıcının bir karedeki süresi (ortanca, p95) | ~84 ms / ~94 ms (sim açıkken; boşta 53–56 ms) |
| İşlenen kare hızı | kare/s; atlanan kare | ~11,5–11,8 kare/s |
| Yaş | AF_LOS `data[3]`, ortanca / p95 | ~144 ms / ~164 ms |
| Sim hızı | RTF zincirli / zincirsiz; zincirin işlemci payı | 0,88–0,90 (pt 0,93) / 0,986 · ~%390 (≈4 çekirdek) |
| İki yolun eşitliği | aynı karelerde v0.2 `.onnx` ↔ `.pt` kutu IoU'su | a2: 1,000 (10 kare); zincirde ölçülecek |
| Model takası | takasta kaybedilen kare ve süre | ölçülecek (beklenti ~1–2,5 s) |

Not: sim hızı hedefi (tasarım 4.5, ≥ 0,99) ön değerlerde tutmuyor; bu spec ölçer, iş parçacığı sayısının (2 / 4) ve
giriş boyunun etkisini yazar, tutmazsa sınır olarak kaydeder.

## Açık kararlar

H8 (torch / Ultralytics nerede sabitlenir), H9 (model dosyalarının yeri), H10 (AGPL), Ortatepe'ye: hangi model asıl,
v0.3'te veri sızıntısı (tasarım 10.5). Ayrıntı `../2026-11-24-m12-vision_zinciri/planning/karar.md` §6.

## Kendin dene kuralları

m12 `spec.md`'deki kurallar aynen geçerli (her satır tek iş, `~`, `cd` ayrı satırda, standart kısa komutlar, kalkışlı
adımlarda "QGC'yi Claude açar", uzun komut Ahmet'e verilmez).
