# m08 — Laptop yönteminin kararı ve simde ölçüm (27.11.2026, m8)

Yol haritası **m08** ("Simülasyonda Hailo olmadan algılama"). Dal `deney/m08-laptop-algilama` (Vision'ın yerel
kopyası `~/Desktop/Projects/Vision-m12-deneme`, m12'nin `9b1e56c` ucunun üstünde). Ölçüm betikleri ve ham çıktılar
depo dışında: `~/Desktop/Follow/3_m06_Simulasyon/Deneme/laptop_algilama/olcum/` (Claude'un aracı, ekibin kodu değil).

## 1. Karar

**Laptop'ta (simde) insan algılama: OpenCV DNN + ONNX (varsayılan, tür `opencv_onnx`); Ultralytics + `.pt` isteğe
bağlı ikinci yol (tür `ultralytics_pt`).** Simde önerilen kıyas modeli COCO YOLOv8s (tarif `coco_onnx`, K2).

Gerekçe:
1. **Aynı ağ, aynı kutular.** Aynı ağırlığın resmî `.onnx`'i ile `.pt`'si aynı karelerde aynı kutuları veriyor (§6):
   sim, Hailo'ya dönüştürülecek ONNX'in tam aynısını çalıştırır; laptop ile Pi arasındaki fark yalnız Hailo'nun
   INT8 nicemlemesi ve NMS'i olur (m07).
2. **Paket eklemez.** OpenCV zaten `requirements/`'te sabit (5.0.0); PyTorch, torchvision, Ultralytics gerekmez
   (H8 çözülmeden de çalışır); Pi'ye aynı kod işlemci yedeği olarak gider (`pi_v02_onnx`).
3. **pickle yok.** `.onnx` kod çalıştıramaz; `.pt` bir pickle'dır (güvenli yükleme bayrağıyla bile risk taşır).
4. **Lisans.** Varsayılan yol Ultralytics'e (AGPL-3.0, H10) bağlı değil; ağırlıkların lisansı ayrı soru (H10).
5. **Hız.** Fark küçük ve ONNX lehine (canlı 68–70 ↔ 80 ms, §5; kayıttan 64 ↔ 71 ms, §6); hız kararın gerekçesi
   değil.

Ultralytics + `.pt` yolu Ortatepe'nin eğitim ortamıyla aynı olduğu ve `.onnx`'e çevrilmemiş bir modeli de
denemeye izin verdiği için kalır; paket yoksa zincir Türkçe nedenle reddeder ve eski modelle sürer.

## 2. Ne yapıldı (kod)

| Dosya | İş |
|---|---|
| `src/vision/algilama/yolo_cikti.py` | YOLOv8 çıkışının saf çözümü: Ultralytics'in letterbox'ı, eşik, çok sınıfta "en iyi sınıfı insan", açgözlü NMS 0,7, letterbox'ı geri alma, kırpma, ≥ 1 px, güvene göre sıra; sınıf kuralı |
| `src/vision/algilama/onnx_bilgisi.py` | ONNX dosyasının Ultralytics üst bilgisi (`task`, `names`, `imgsz`), `onnx` paketi olmadan |
| `src/vision/algilama/onnx_opencv.py` | `opencv_onnx` türü (algılayıcı alt sürecinde) |
| `src/vision/algilama/ultralytics_pt.py` | `ultralytics_pt` türü (yalnız seçilince içe aktarılır) |
| `src/vision/algilama/model_denetimi.py` | "Model yükle" denetiminin 1–2. adımları (uzantı ve profil kuralı, zip imzası, paket, ONNX yapısı) |
| `src/vision/zincir/…` | `model` isteği ve kare sınırında takas, `ayar guven`, `vision_ayar guven / model`, durumda model + sha256 + son takas, açılış denetimi |
| `config/tarifler/` | `coco_onnx`, `v01_onnx`, `v02_onnx`, `v03_onnx`, `v02_pt` (sim), `pi_v02_onnx` (pi) |
| `tests/` | `test_algilama_onnx.py`, `test_algilama_pt.py`, `test_model_yukle.py`; `sahte_onnx.py` (bayt bayt yazılan küçük sahte ONNX: depoda ağırlık yok, kural 9) |

**Canlı güven eşiği nasıl kesin:** algılayıcı süreci her kareyi en düşük eşikte (0,05) çözer, zincir o anki eşiğin
altındakileri atar. Açgözlü NMS'te bu, doğrudan o eşikte çözmekle **birebir aynıdır** (eşiğin üstündeki kutular
sırada önce gelir ve yalnız onlar birbirini bastırabilir; testte 0,25 / 0,35 / 0,5 için denetlendi). Böylece eşik
bir sonraki karede geçerli olur, süreç yeniden başlamaz (süreç kimliği aynı kalır, test).

## 3. ONNX dosyaları (resmî dışa aktarım)

`.venv-tez`'de (Ultralytics 8.4.174, onnx 1.17.0, Adım 43), `.pt`'lerin scratchpad'deki kopyalarından (asıllar
değişmedi):

```
YOLO("<model>.pt").export(format="onnx", imgsz=(384, 640), opset=17, simplify=False)
```

Ortam: `YOLO_OFFLINE=1`, `YOLO_AUTOINSTALL=0`, `ULTRALYTICS_SAFE_LOAD=1`, `YOLO_CONFIG_DIR` scratchpad. Betik
`olcum/betikler/disa_aktar.py`; dosyalar `laptop_algilama/onnx_resmi/` (kalıcı kopya; repo dışı, kural 9).

| Dosya | `.pt` sha256 (ilk 12) | `.onnx` sha256 | MB | çıkış | süre s |
|---|---|---|---|---|---|
| `v0.1_384x640.onnx` | `ec6dd1d605b8` | `fb987592bf26652763520a8b336877a32bf8c4e5c30579fe583322bd382cf302` | 44,7 | [1, 5, 5040] | 1,0 |
| `v0.2_384x640.onnx` | `c5f6838be50c` | `0a9a7c9878c234b64a84b672f35423fd086f646c28748719c1a839cb5ceef2b9` | 44,7 | [1, 5, 5040] | 0,7 |
| `v0.3_384x640.onnx` | `9451c874d3a6` | `bf6e40532531f449eea0e94be2b97b551067e0add91e35dc93b7fa6817046019` | 44,7 | [1, 5, 5040] | 0,7 |
| `yolov8s_384x640.onnx` | `1f47a78bf100` | `40d460009912d4fbc996e9c3cffd638492dcf2d6c960f6e7aeaa85ed925f1e05` | 44,8 | [1, 84, 5040] | 0,7 |

Hepsinde `onnx.checker` temiz, opset 17, giriş [1, 3, 384, 640]. Üst bilgide `task: detect`, `imgsz: [384, 640]`,
sınıf adları (v0.1 `Persona`, v0.2 ve v0.3 `Person`, COCO 80 ad). **Not:** üst bilgide dışa aktarma tarihi
(`date`) olduğu için aynı `.pt`'den her dışa aktarım başka bir sha256 verir; kayıtlarda dosyanın sha256'sı tutulur.
a2'nin yamalı (torch'un kendi aktarıcısı) dosyalarında üst bilgi yok; zincir onları da açar (giriş tariften).

## 4. Simde ölçüm düzeni (27.11, 19:19–19:41)

- **Sim:** kt'nin derlemesi `~/Desktop/Projects/Autopilot-insan-boyu` (`a2c5a481f9`, `sim-kutu` orada; Kurt'un modu
  yok), yalıtılmış ve penceresiz: `GZ_PARTITION=claude_m8`, PX4 instance 9, `HEADLESS=1`, ortak sim kilidi. Dron
  kalkıp 9,0 m'de Hold; insan her koşuda bir kez `model_testi` rotasını yürür (133 s duvar, ~133 s sim).
- **Her koşuda açık:** sim-yon (`yon_paylas.py`, 14549), sim-kutu (`kutu_paylas.py`), `gercek_degerler.py`,
  `olcer.py` (p1'in: RTF ve işlemci). Zincir **gölge kipinde** (PX4'e bir şey göndermez), `c205484`'ün anlık
  kopyasından; sim profiliyle kusursuz kutu dinlenir (Ö2: zincirin yönü ↔ m10'un kusursuz kutudan yönü).
- **Sıra (iç içe A/B):** `video` (zincirsiz, her 10. kare kayıpsız videoya), `zincirsiz_1`, `coco_onnx`, `v01_onnx`,
  `v02_onnx`, `zincirsiz_2`, `v02_pt` (`.venv-tez`'in Python'u: Ultralytics orada), `coco_onnx_t2` (2 iş parçacığı),
  `takas` (canlı istekler). Her koşunun başında ve sonunda `uptime` yükü kayıtta.
- **Değerlendirme:** p1'in `degerlendir.py`'si olduğu gibi (aynı tanımlar: görünür kare = insanın ≥ yarısı
  kadrajda; bulunan = IoU ≥ 0,3; yön hatası = gönderilecek yön ↔ gerçek yön), `ek_ozet.py` (gölge farkı, yük, takas).
- Makine: 16 çekirdek. Ham çıktılar ve betikler: `Follow/.../laptop_algilama/olcum/kosu_1919/`, `olcum/betikler/`.

## 5. Sonuçlar — canlı (sim, gölge)

| koşu | kare/s | model ms ortanca / p95 | algılama IoU ≥ 0,3 | yanlış kutu / dk | IoU ort. | yön hatası ° ort. / p95 / en çok | gölge farkı ° ortanca / p95 | yaş ms ortanca / p95 | RTF | zincir işlemci % | yük başta → sonda |
|---|---|---|---|---|---|---|---|---|---|---|---|
| zincirsiz_1 | — | — | — | — | — | — | — | — | 1,000 | — | 3,4 → 1,3 |
| `coco_onnx` | 13,5 | 69 / 86 | **%98,6** | 0,45 | 0,78 | 0,26 / 0,73 / 2,55 | 0,17 / 0,64 | 104 / 124 | 0,998 | 398 | 1,3 → 7,3 |
| `v01_onnx` | 13,9 | 68 / 76 | **%97,6** | 0 | 0,78 | 0,23 / 0,64 / 2,34 | 0,18 / 0,71 | 104 / 124 | 1,000 | 402 | 7,3 → 6,4 |
| `v02_onnx` | 13,6 | 70 / 79 | **%61,9** | 0 | 0,74 | 0,30 / 0,67 / 3,10 | 0,21 / 0,65 | 104 / 128 | 1,000 | 403 | 6,4 → 6,2 |
| zincirsiz_2 | — | — | — | — | — | — | — | — | 1,001 | — | 6,2 → 1,3 |
| `v02_pt` | 12,1 | 80 / 87 | **%64,0** | 0 | 0,75 | 0,27 / 0,61 / 2,62 | 0,20 / 0,64 | 116 / 136 | 1,000 | 412 | 1,3 → 5,7 |
| `coco_onnx_t2` (2 iş p.) | 8,0 | 121 / 128 | %98,8 | 0 | 0,78 | 0,24 / 0,60 / 2,43 | 0,18 / 0,62 | 160 / 176 | 1,000 | 215 | 5,7 → 4,3 |
| `takas` (v0.2 → v0.3 → COCO) | 13,5 | 70 / 75 | %85,7 (karışık) | 0 | 0,74 | 0,31 / 0,76 / 2,73 | 0,23 / 0,79 | 108 / 124 | 1,000 | (*) | 4,3 → 5,3 |

Yanlış kutu: insansız yere ya da gerçek kutuya IoU < 0,1 kutu (`coco_onnx`'te bütün koşuda 1 kutu). Yaş: kare
çekiminden gönderim kararına (sim saati). (*) `olcer.py` süreç ağacının işlemci süresini toplar; takasta ölen eski
alt sürecin süresi toplamdan düştüğü için bu koşunun işlemci sayısı geçersiz.

**Kırılım (algılama oranı; görünür kare sayısı):**

| grup | kare | COCO | v0.1 | v0.2 onnx | v0.2 pt |
|---|---|---|---|---|---|
| bölüm çapraz | 225 | 1,00 | 1,00 | 0,47 | 0,48 |
| bölüm geçişler | 301 | 0,96 | 0,98 | 0,49 | 0,54 |
| bölüm sınırlar | 461 | 0,99 | 0,95 | 0,56 | 0,60 |
| bölüm yaklaş | 409 | 1,00 | 1,00 | 0,87 | 0,85 |
| uzaklık 0–10 m | 203 | 1,00 | 1,00 | 0,89 | 0,90 |
| 10–15 m | 386 | 1,00 | 1,00 | 0,69 | 0,69 |
| 15–20 m | 261 | 1,00 | 1,00 | 0,66 | 0,68 |
| 20–25 m | 200 | 1,00 | 1,00 | 0,67 | 0,76 |
| ≥ 25 m | 346 | 0,95 | 0,91 | **0,34** | **0,34** |
| kısmi görünür | 83 | 0,93 | 0,72 | **0,13** | **0,18** |
| tam görünür | 1313 | 0,99 | 0,99 | 0,66 | 0,68 |
| önden / arkadan | 762 | 0,99 | 0,97 | 0,75 | 0,77 |
| yandan | 634 | 0,99 | 0,99 | **0,46** | **0,48** |

Grafik: `02-bolum-bolum-algilama.png` (bu klasörde; kopyası `Follow/.../laptop_algilama/`).

**p1 (24.11) ile karşılaştırma:**

| | p1 | bugün | not |
|---|---|---|---|
| COCO algılama | %99,0 | %98,6 | aynı |
| v0.1 algılama | %97,7 | %97,6 | aynı |
| v0.2 onnx / pt | %60,7–64,4 / %68,6 | %61,9 / %64,0 | aynı aralık; iki yolun farkı §6'da |
| v0.2'nin zayıf yerleri | ≥ 25 m %27–45, kısmi %22–47, yandan %42–52 | %34, %13–18, %46–48 | aynı örüntü |
| model süresi | 76–87 ms | 68–80 ms | bugün yük daha düşük |
| kare/s | 10,6–11,8 | 12,1–13,9 | |
| yaş ortanca | 128–156 ms | 104–116 ms | |
| RTF zincirli / zincirsiz | 0,88–0,97 / 0,986–0,995 | **0,998–1,000 / 1,000–1,001** | tasarım hedefi ≥ 0,99 bugün tutuyor |
| yön hatası ort. / p95 | 0,25–0,30 / 0,64–0,84° | 0,23–0,30 / 0,61–0,73° | aynı |

RTF farkı: p1 aynı makinede başka ajanların işleri sürerken ölçtü (p1'in raporu sim hızının başka işlere duyarlı
olduğunu yazıyor); bugün yük 1–7 (16 çekirdek). Zincir 4 çekirdeğe yakın kullanıyor; makine boşken sim hızını
etkilemiyor, doluyken etkiliyor: sınır olarak kayıtta. İnsanın kısmi göründüğü kare sayısı p1'den az (83 / 310):
bugünkü sim kt'nin `insan-boyu` dalı, p1'inki `m15-deneme` (rota ve kamera aynı, insan modeli farklı olabilir).

**İş parçacığı (4.4):** 2 iş parçacığında model süresi 69 → 121 ms, kare hızı 13,5 → 8,0, yaş 104 → 160 ms,
zincirin işlemcisi %398 → %215; algılama aynı (%98,6 / %98,8); RTF ikisinde de 1,000. Bu makinede 4 iş parçacığı
kalır; Pi 5'te (4 çekirdek) işlemci yedeğinde 2–3 denenmeli (m23).

## 6. Sonuçlar — kayıttan (aynı kareler, bütün algılayıcılar)

**Düzen.** `video` koşusunda simin kamerasından her 10. kare kayıpsız (FFV1) kaydedildi: 411 kare, insanın en az
yarısının göründüğü 308 kare (`kamera.mkv` + `kamera_kareler.csv`, sim saatiyle; `gercek_degerler.csv` aynı koşudan).
Zincir bu videoyu `video` kaynağıyla (`her_kare: true`, hiç kare atlamadan) gölge kipinde her algılayıcıyla bir kez
işledi; değerlendirme §4'tekiyle aynı (`degerlendir.py`). Canlı koşulardan farkı: **her model aynı kareleri görür**,
koşudan koşuya oynama yok. Çevrimdışı koşu `56b64c8`'in anlık kopyasından, `nice 19` ve ortak sim kilidiyle (27.11
20:01–20:09; betik `olcum/cevrimdisi.sh`, çıktılar `olcum/kosu_1919/cevrimdisi_2/`). Her koşu 411 / 411 kare, 0
atlanan, 0 hatalı kare. İlk deneme (19:44, `c205484`) üç modelden sonra oturum kapanınca yarıda kaldı
(`kosu_1919/cevrimdisi/`, olduğu gibi duruyor); üç modelin kutuları iki denemede **bayt bayt aynı** (iki commit
arasında algılama değişmedi, çıkarım belirlenimci).

| algılayıcı | eşik | algılama IoU ≥ 0,3 / ≥ 0,5 | yanlış kutu / dk | IoU ort. | yön hatası ° ort. / p95 / en çok | ≥ 2 kutulu kare (411'de) |
|---|---|---|---|---|---|---|
| `coco_onnx` | 0,25 | **%99,7** / %99,7 | 0 | 0,78 | 0,27 / 0,69 / 1,92 | 1 |
| `v01_onnx` | 0,25 | **%99,0** / %98,7 | 0 | 0,77 | 0,25 / 0,66 / 1,98 | 2 |
| `v02_onnx` | 0,25 | **%66,6** / %65,9 | 0 | 0,72 | 0,32 / 0,79 / 2,31 | 2 |
| `v02_pt` | 0,25 | **%66,6** / %65,9 | 0 | 0,72 | 0,32 / 0,79 / 2,31 | 2 |
| `v02_onnx` | 0,5 | %51,6 / %51,0 | 0 | 0,72 | 0,33 / 0,79 / 2,31 | — |
| `v03_onnx` | 0,25 | **%75,6** / %64,9 | 0 | 0,68 | 0,42 / 1,26 / 1,62 | **30** |
| `v03_onnx` | 0,5 | %60,1 / %51,3 | 0 | 0,69 | 0,39 / 1,07 / 1,62 | 6 |

**Kırılım (algılama oranı, eşik 0,25; görünür kare sayısı):**

| grup | kare | COCO | v0.1 | v0.2 (onnx = pt) | v0.3 |
|---|---|---|---|---|---|
| bölüm çapraz | 48 | 1,00 | 1,00 | 0,52 | 0,79 |
| bölüm geçişler | 67 | 1,00 | 1,00 | 0,63 | 0,90 |
| bölüm sınırlar | 107 | 0,99 | 0,97 | 0,61 | 0,69 |
| bölüm yaklaş | 86 | 1,00 | 1,00 | 0,85 | 0,71 |
| uzaklık 0–10 m | 46 | 1,00 | 1,00 | 0,85 | **0,09** |
| 10–15 m | 81 | 1,00 | 1,00 | 0,70 | 0,81 |
| 15–20 m | 56 | 1,00 | 1,00 | 0,73 | 0,98 |
| 20–25 m | 45 | 1,00 | 1,00 | 0,67 | 0,98 |
| ≥ 25 m | 80 | 0,99 | 0,96 | **0,47** | 0,80 |
| kısmi görünür | 20 | 0,95 | 0,85 | **0,10** | 0,35 |
| tam görünür | 288 | 1,00 | 1,00 | 0,70 | 0,78 |
| önden / arkadan | 175 | 0,99 | 0,98 | 0,77 | 0,78 |
| yandan | 133 | 1,00 | 1,00 | **0,53** | 0,72 |

Bulunan kutuların güveni (ortanca / alttan %5): COCO 0,78 / 0,60, v0.1 0,78 / 0,54, v0.2 0,69 / 0,32, v0.3 0,69 /
0,31. Eşik 0,25 → 0,5: v0.2 %66,6 → %51,6, v0.3 %75,6 → %60,1 (kaydırıcının varsayılanı 0,25 kalmalı).

**İki yolun eşitliği (4.3).** Aynı 411 karede `v02_onnx` ile `v02_pt`: kutulu kare 221 / 221, kutu sayısı 411
karenin hepsinde aynı, yalnız birinin bulduğu kare 0; eşleşen 223 kutuda IoU en az **0,998**, güven farkı 0 (kayıttaki
3 hanede), kutu ortası en çok **0,05 px** kaydı. Model süresi ortancası `.onnx` 64 ms, `.pt` 71 ms. Yani iki yol aynı
ağı aynı biçimde çalıştırıyor. **p1'deki %60,7–64,4 / %68,6 farkının nedeni yol değil, koşu farkı:** canlı koşuda
zincir saniyede ~13 kare işler, hangi karelerin işlendiği koşudan koşuya değişir; v0.2'nin oranı da kareye çok duyarlı
(bugün de canlı %61,9 / %64,0, aynı karelerde %66,6 / %66,6). a2'nin yamalı ONNX'i (p1 onunla ölçtü) ile resmî
dışa aktarım da videonun her 4. karesinde (103 kare) aynı kutuları veriyor (55 / 55 kutulu kare, IoU 1,0): dışa
aktarım yolu da farkı açıklamıyor.

**Dışa aktarım ↔ `.pt` (1.4).** Videonun her 8. karesinde (52 kare) her resmî `.onnx` kendi `.pt`'siyle (Ultralytics)
karşılaştırıldı: dört modelde de kutu sayısı farklı kare 0, en düşük IoU 1,0, güven ve orta farkı 0 (kutulu kare
v0.1 40, v0.2 26, v0.3 34, COCO 40). Süre ortancası `.onnx` 55–57 ms, `.pt` 58–62 ms (v0.1'in `.onnx`'i 190 ms:
ilk yüklenen model, ısınma ve o anki yük; hız için §5'teki canlı sayılara bakın).

Resim: `03-ayni-karede-kutular.jpg` (aynı üç karede dört modelin kutuları; renkler `planning/visuals/01`'deki gibi:
turuncu v0.1, kırmızı v0.2, mor v0.3, mavi COCO, kesikli beyaz simin doğru kutusu).

## 7. Eşik ve canlı model takası (koşu `takas`)

| sim s | istek | cevap |
|---|---|---|
| 1194,8 | `ayar guven 0.5` | kabul: "güven eşiği 0,50 (önceki 0,25) (sonraki kareden)" |
| 1206,9 | `ayar guven 0.25` | kabul |
| 1215,7 | `model v0.3_384x640.onnx` | kabul: "0,5 s'de yüklendi ve sınandı"; takas 0,61 s |
| 1236,4 | `model yolov8s_384x640.onnx` | kabul: 0,5 s; takas 0,60 s |
| 1251,5 | `model person_detection_model_v0.2.pt` | ret: "Ultralytics kurulu değil: .pt yerine aynı modelin .onnx'ini seçin (sürüm kararı H8)" |
| 1254,6 | `model ornek_bloklar/yon_bozuk.py` | ret: "model dosyası .onnx ya da .pt olmalı" |

**Takas:** istekten yeni modelin işlediği ilk kareye 0,60–0,61 s; bu sürede kareler eski modelle işlenmeye devam etti
(6 kare), **0 hatalı kare**, ardışık iki işlenen kare arasındaki en uzun boşluk 0,132 s (olağan ~0,074 s: en çok bir
kare kaybı). Kare hızı takastan önce 13,6–13,8, takasın 2,5 s'sinde 12,4–12,8, sonra 13,6 kare/s. Model süresi
değişmedi (70 ms). Spec'in beklentisi (~1–2,5 s) torch'lu yükleme içindi; ONNX'te yükleme + gri karede deneme
çıkarımı 0,5 s. Eşik değişimi süreci yeniden başlatmadı (aynı süreç; birim testinde süreç kimliği denetlendi).

## 8. Ortatepe'nin modelleri: gözlemler ve sözlü öneriler

Ortatepe'nin (Yusuf Emre Ortatepe) model dosyalarına ve koduna dokunulmadı; dosyalar yalnız okundu ve çalıştırıldı.
Aşağıdakiler kanıt + öneridir, karar Ortatepe'nin ve ekibin.

1. **v0.2 (eski simin modeli) insanı görünür karelerin yalnız üçte ikisinde buluyor** (aynı karelerde %66,6; canlı
   %61,9 / %64,0, p1 %60,7–68,6). Kaçırmalar uzakta (≥ 25 m %47), yandan bakışta (%53) ve kadraj kenarında yarım
   görünen insanda (%10) toplanıyor; aynı karelerde COCO %99,7, v0.1 %99,0. Görüntü aynı olduğu için sorun çözünürlük
   değil, eğitim verisi (a2: `person-1` veri seti). **Öneri:** Aşama 8'in veri toplamasında dron yüksekliğinden, yandan,
   uzaktan ve kenarda yarım kalan insan kareleri bilerek eklensin.
2. **v0.3 (v0.2'den `uav-human-4` ile ince ayar) uzakta v0.2'den çok daha iyi ama yakında insanı kaçırıyor:** 0–10 m'de
   %9 (46 karenin 4'ü), ≥ 25 m'de %80. 411 karenin 30'unda aynı insana iki kutu veriyor (biri yarım gövde; eşik 0,5'te
   6 kare); kutuları daha gevşek (IoU 0,68, yön hatası p95 1,26° ↔ COCO 0,69°). **Öneri:** veri setinde yakın (insanın
   kadrajın büyük kısmını kapladığı) kareler var mı bakılsın; çift kutu için etiketlerde yarım gövde kutusu olup
   olmadığına bakılsın. a2'nin şüphesi de duruyor: doğrulama mAP50 0,993; eğitim / doğrulama bölmesi kareye göre
   değil videoya göre yapılmazsa komşu kareler iki tarafa düşer (doğrulanmadı, veri seti elimizde yok).
3. **v0.1 pratikte COCO gibi davranıyor** (%99,0; a2: kaydedilen ağırlık 1. epoch'unki, omurga donuk). Sınıf adı
   "Persona"; zincir tek sınıflı modelde sınıf 0'ı adına bakmadan alıyor (sorun yok).
4. **Her yeni model aynı videoyla sınansın:** bu ölçümün kayıtlı videosu ve `cevrimdisi.sh` aynı karelerde koşudan
   koşuya oynamadan karşılaştırma yapıyor (bir model ~40 s). Ortatepe isterse yeni bir `.pt` ya da `.onnx` için aynı
   tabloyu Claude üretir.
5. **Teslim biçimi:** Ultralytics'in kendi dışa aktarımı `.pt` ile bire bir aynı kutuları veriyor (§6). Ortatepe `.pt`
   verirse `.onnx`'i bu komutla üretmek yeter (§3); `.onnx` verirse 384 × 640, opset 17, `simplify=False` istenir.
6. **Hangi model asıl?** Simde ölçülene göre sıra COCO ≈ v0.1 > v0.3 > v0.2; uçuş görüntüsünde sıra değişebilir (sim:
   tek insan modeli, düz ışık). Karar Ortatepe'nin (m10 / Aşama 8).

## 9. Pi + Hailo ile karşılaştırma: nerede ve nasıl (m07 / m23)

Yol haritasındaki m08 doğrulamasının ikinci yarısı ("Pi + Hailo sonuçlarıyla farkları belgelenir") bugün
**ölçülemez**: Hailo yazılımı kurulmadı (m02), `.hef` yok (m07). Yöntem hazır:
1. **Aynı tarif, aynı video.** Bu ölçümün kayıtlı videosu (`kamera.mkv` + `kamera_kareler.csv`, FFV1 kayıpsız)
   ya da m17'nin deneme kaydı, zincirin `video` kaynağıyla (`her_kare: true`) hem laptop'ta (`opencv_onnx`) hem
   Pi'de (m07'nin Hailo türü) çalıştırılır; `algilama.csv`'ler kare kare `esitlik.py` ile karşılaştırılır (kutu
   IoU'su, güven farkı, yalnız birinin bulduğu kareler), ikisi de `gercek_degerler.csv`'ye karşı `degerlendir.py`.
2. **Beklenen farklar** (ölçülecek): INT8 nicemleme (güvenler ve küçük/uzak kutular), Hailo'nun derlemeye gömülü
   NMS eşiği (zincirin eşiği yalnız onun üstüne çıkabilir), Hailo'nun giriş boyu (m07 seçer; 640 × 640 ise
   letterbox farklı), işlem süresi.
3. **Pi'de işlemci yedeği** (`pi_v02_onnx`): aynı `opencv_onnx` türü Pi 5'te (Hailo'suz) m23'te ölçülür; Pi'de
   denenmedi.

## 10. Sınırlar

- **Sim → uçuş:** simdeki bulma oranları uçuşa taşınamaz (3B insan modeli, düz ışık, bulanıklık yok, tek insan;
  tasarım 4.2). Simin güçlü olduğu yer zincirin doğruluğu (kutu → yön, eşik, takas) ve modellerin aynı karelerde
  karşılaştırılması.
- **Tek koşu:** her model simde bir kez koşuldu (p1'de v0.2 koşudan koşuya ~4 puan oynadı); çevrimdışı karşılaştırma
  (§6) aynı kareleri kullandığı için koşu oynamasından bağımsızdır.
- **Doğru kutu** simin düz 1,72 m × 0,5 m dikdörtgenidir (sim_ortak), hareketli gövdenin çevresi değil: IoU değerleri
  elle çizilmiş kutuya göre düşük çıkar (p1 ile aynı tanım).
- **Hız** dizüstünde işlemciyle (4 iş parçacığı); Pi 5 ve Hailo ölçülmedi.

## 11. `tech-stack.md` için öneri metni (Hüseyin'e; çatıyı repo sorumlusu günceller)

"Karar bekliyor" bölümündeki "Laptop'ta Hailo olmadan algılama" satırı yerine "Kesin" bölümüne:

> **Laptop'ta (simde) algılama: OpenCV DNN + ONNX** (Vision'da sabit `opencv-python` 5.0.0; yeni paket yok). Model,
> Hailo'ya dönüştürülecek ONNX'in aynısıdır (Ultralytics'in kendi dışa aktarımı: 384 × 640, opset 17,
> `simplify=False`). Ultralytics + PyTorch ile `.pt` isteğe bağlı ikinci yoldur; sürümleri H8 kararıyla
> sabitlenir. Simde önerilen kıyas modeli COCO YOLOv8s. Gerekçe ve ölçümler: Vision
> `agent-os/specs/2026-11-24-m08-laptop-algilama/implementation/karar-ve-olcum.md`.

Kural 4 gereği bir sürüm eklenirse (H8: `ultralytics==8.4.174`, `torch==2.14.1+cpu`, `torchvision==0.29.2+cpu`
laptop'a özel dosyada) `VERSIONS.md`, `Vision/requirements/`, `docs/02-...` ve `tech-stack.md` aynı değişiklikte
güncellenir. Bu dal hiçbir paket eklemedi (2.3 açık).

## 12. Spec'ten sapmalar

1. **ONNX'in kendi bilgisi okunuyor** (`onnx_bilgisi.py`, `onnx` paketi olmadan): Ultralytics'in yazdığı `task`,
   `names`, `imgsz`. Spec "ONNX'teki ad bilgisi OpenCV'den okunmaz" diyordu; okunabildiği için (a) görevi `detect`
   olmayan dosya reddedilir (spec 4. adım ONNX için de), (b) sınıf adı varsa "person" adı kullanılır, (c) Ö5'te
   ONNX için de adlar döner, (d) tarifte `giris` boş bırakılabilir (dosyanınki), verilirse dosyayla aynı olmalı.
   Üst bilgisi olmayan dosyada (a2'nin yamalı dosyaları) spec'in kuralı aynen: 1 → 0, 80 → 0, başka → `sinif`.
2. **Canlı eşik:** algılayıcı süreci 0,05'te çözer, zincir eşiği ana süreçte uygular (§2: açgözlü NMS'te birebir
   aynı sonuç). Spec "eşik son işlemde" diyordu; sonuç aynı, süreçle mesajlaşma gerekmiyor.
3. **NMS NumPy'da** (OpenCV `NMSBoxes` yerine): çözüm saf bir işlev kalsın diye; kural Ultralytics'in (torchvision)
   açgözlü NMS'iyle aynı, eşik 0,7.
4. **`model` isteğinden sonra tarifin modelinin süreci kapanır** (spec: "eski süreç kapanır"); `vision_ayar
   algilayici yerlesik` bundan sonra son yüklenen modele döner (m12'de tarifin kendi bloğuna dönüyordu).
5. **Cevap metni:** `güven eşiği 0,90 (önceki 0,25) (sonraki kareden)` (tasks'taki Kendin dene "güven eşiği 0,90
   (sonraki kareden)" diyordu; olaylardaki eski → yeni değer cevapta da görünsün diye).
6. **Komut adları alt çizgili** (`vision_zinciri`, `vision_ayar`; K11), spec dosyalarında da düzeltildi.
7. **Takas sayıları** (`son_takas`: süre, eski modelle işlenen, atlanan, hatalı kare) durumda `ayarlar` altında.
8. **2.3 açık:** H8 gelmediği için `requirements/laptop-pt.txt` yazılmadı; `.pt` yolu `.venv-tez`'le ölçüldü.
9. **Model dosyaları `~/auto-follow-modeller/`'e konmadı** (ajanın yazma alanı dışında): resmî `.onnx`'ler
   `Follow/3_m06_Simulasyon/Deneme/laptop_algilama/onnx_resmi/`'de (aynısı `Deneme/modeller/onnx_resmi_2711/`;
   sha256'lar §3'tekiyle aynı); ana oturum kopyalar (H9).
10. **İki yolun eşitliği** m12'nin `video` kaynağıyla (`her_kare: true`) ölçüldü; video simin kendisinden her 10.
    kare FFV1 (kayıpsız) olarak bu ölçüm için kaydedildi (m17'nin kaydı henüz yok).
11. **v0.3 simde canlı koşulmadı** (4.2 beşini istiyordu): yalnız kayıttan (0,25 ve 0,5) ve `takas` koşusunda 20 s.
    Aynı kareler koşu oynamasından bağımsız olduğu için model karşılaştırması kayıttan yapıldı; sim kilidi dört ajanda
    ortak olduğundan canlı koşu sayısı kısa tutuldu.
12. **Çevrimdışı ölçüm iki denemede:** ilk deneme (19:44, `c205484`) oturum kapanınca yarıda kaldı ve olduğu gibi
    bırakıldı; ikincisi (20:01, `56b64c8`) baştan sona; ortak üç modelde kutular bayt bayt aynı. Dışa aktarım
    karşılaştırması ilk koşuda betiğin `PYTHONPATH` hatasıyla düştü, düzeltilip ayrıca koşuldu (20:08).
13. **a2'nin yamalı ONNX'i ↔ resmî ONNX** karşılaştırması spec'te yoktu; p1'deki farkın nedenini kapatmak için eklendi.

## 13. Açık kararlar

- **H8** (Hüseyin): torch / Ultralytics nerede sabitlenir (öneri: Vision'da laptop'a özel isteğe bağlı dosya; Pi ve
  CI'ya girmez). Gelene dek `.pt` yolu Vision `.venv`'inde Türkçe nedenle reddedilir (simde denendi).
- **H9:** model dosyalarının ortak yeri (öneri `~/auto-follow-modeller/`).
- **H10:** AGPL (Ultralytics ve COCO / ince ayarlı ağırlıklar).
- **Ortatepe'ye:** hangi model asıl; v0.3'teki veri sızıntısı şüphesi (§8).
