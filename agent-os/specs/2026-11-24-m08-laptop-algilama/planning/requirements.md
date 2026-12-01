# Spec Requirements: m08 — Simülasyonda Hailo olmadan algılama

## Initial Description

`planning/initialization.md`: Vision zincirine (m12) varsayılan OpenCV DNN + ONNX ve isteğe bağlı Ultralytics + `.pt`
algılayıcıları; "Model yükle" (ayrı süreçte sınama, kare sınırında takas, hatada eski model sürer) ve canlı güven eşiği;
laptop yönteminin kararı ve simde ölçümü. Hüseyin (23.11): "model dosyasını plug in yapmak", "model yükle", "confidence
yüzdesi değerini değiştirebilmek", "dosya gezgini üzerinden bir dosyaya tıklayıp seçmek gibi".

## Requirements Discussion

Ayrı bir soru-cevap turu yapılmadı; cevaplar tasarım sürecindeki belgelerden alındı, kaynağı yanında. Cevabı olmayanlar
"Karar bekliyor" ve Claude'un önerisiyle işaretli.

### First Round Questions

**Q1:** Laptop'ta model hangi yolla çalışsın?
**Answer:** Varsayılan OpenCV DNN + ONNX; gerekçe hız değil (boş makinede 53–56 ms / Ultralytics 57–64 ms, aynı ağırlıkla
birebir aynı kutular: 4 model × 10 kare, IoU 1,000): Hailo'ya dönüştürülecek ONNX'in aynısı, PyTorch istemez, pickle
yok, Vision'a paket eklemez, Pi'de işlemci yedeği olur. (Kaynak: K2, v1 bulgu 4, tasarım 4.1.)

**Q2:** `.pt` dosyaları ne olacak?
**Answer:** Ultralytics bloğu `.pt`'yi doğrudan çalıştırır (önceki simin yolu), `ULTRALYTICS_SAFE_LOAD=1` ile. (Kaynak:
K2, tasarım 4.1 ve 4.3.) torch ve Ultralytics'in nerede sabitleneceği **Karar bekliyor (H8)**; Claude'un önerisi:
Vision'da laptop'a özel isteğe bağlı ayrı dosya; Pi ve CI'ya girmez.

**Q3:** `.pt` otomatik `.onnx`'e çevrilsin mi? (a2'nin Ahmet'e 7. sorusu, cevapsız.)
**Answer:** Claude'un kararı (Ahmet'in "kendin karar ver" kuralı): hayır, zincir çevirmez. Çevirme Ultralytics'in kendi
`export` komutuyla bir kez, `.venv-tez`'de yapılır (`onnx` 1.17.0 orada sabit; Adım 43). Gerekçe: zincirin varsayılan
yolu torch'suz kalır; çevirme tek seferlik bir iştir, her yüklemede değil.

**Q4:** ONNX girişi 384×640 mı, 640×640 mı? (a2'nin Ahmet'e 6. sorusu, cevapsız.)
**Answer:** Claude'un kararı: simde 384×640. Gerekçe: Ultralytics `.pt`'yi 16:9 karede zaten bu dikdörtgen girişle
çalıştırır (aynı kutuların nedeni), ~%40 daha hızlıdır ve sim hızı zaten sınırda (p1 ön ölçümü 0,88–0,90). Hailo'nun
giriş boyu m07'de seçilir; 640×640 bir ONNX de tarifte `giris` değiştirilerek takılabilir.

**Q5:** Hangi sınıf insan sayılır?
**Answer:** Tek sınıflı modelde sınıf 0, adı ne olursa olsun (v0.1'in adı "Persona"); çok sınıflıda adı "person" olan.
(Kaynak: K2, tasarım 4.3.) ONNX'te sınıf adları OpenCV'den okunamaz: 80 sınıf (COCO) → 0; başka sayıda sınıf → tarifte
`sinif` verilmeli, yoksa Türkçe ret (Claude'un eklemesi).

**Q6:** "Model yükle" neyi denetlesin?
**Answer:** Uzantı; dosya ayrı süreçte yüklenir; görev algılama mı; sınıf kuralı; gri karede deneme çıkarımı; geçerse
kare sınırında geçilir, ad ve sha256 kayda; geçmezse eski model sürer, Türkçe neden, hiçbir zaman sessizce modelsiz
kalınmaz. Laptop'ta `.hef` reddedilir, Pi'de `.pt` reddedilir. (Kaynak: tasarım 4.3, a2 §4.3.)

**Q7:** Güven eşiği nasıl değişsin?
**Answer:** Varsayılan 0,25 (Ultralytics'in ve önceki simin varsayılanı); 0,05–0,95; canlı, model yeniden yüklenmez;
NMS IoU 0,7 sabit, ayar değil. (Kaynak: tasarım 4.3.) Uyarı: v0.3'ün asıl kutuları 0,40–0,71; 0,5 onu neredeyse kör eder.

**Q8:** Simde varsayılan model hangisi? (a2'nin Ahmet'e 5. sorusu, cevapsız.)
**Answer:** (24.11 ana oturum, p1 ölçümünden sonra güncellendi; `kararlar.md` K2) **Simde varsayılan model COCO
yolov8s (ONNX), tarif `coco_onnx`**: herkeste aynı kıyas modeli ve misyondaki "önce hazır model" sırası; simde %99 buluyor
(v0.1 %98, v0.2 %61–69). Ortatepe'nin modelleri kendi tarifleriyle (`v01_onnx`, `v02_onnx`, `v03_onnx`, `v02_pt`) ya da
"Model yükle" ile seçilir ve aynı ölçümle karşılaştırılır. "Asıl" modelin hangisi olduğu yine Ortatepe'nin cevabını
bekliyor (tasarım 10.5). Uygulamada: tarif adı yine açıkça verilir (m12'nin `vision_zinciri <tarif>` kuralı değişmez); arayüz ve kılavuz `coco_onnx`'i ilk sırada, "önerilen" diye gösterir.

**Q9:** Model dosyaları nerede?
**Answer:** **Karar bekliyor (H9).** Kural 9 gereği repoda değil. Öneri: `~/auto-follow-modeller/` (önceki simin yeri,
Ahmet'te var; tasarım 3.2 örneği).

**Q10:** Pi + Hailo sonuçlarıyla farklar (yol haritasındaki m08 doğrulamasının ikinci yarısı)?
**Answer:** Hailo yazılımı henüz kurulmadı (m02) ve `.hef` yok (m07). Bu spec simde ölçer ve karşılaştırmanın yapılacağı
yeri (m07 / m23) ve yöntemini yazar; fark ölçülemez, sınır olarak kaydedilir.

### Existing Code to Reference

**Similar Features Identified:**
- Feature: p1 algılayıcısı - Path: `Follow/3_m06_Simulasyon/Bloklar_Arastirmasi/p1_prototip/algilayici.py`
  (`OnnxAlgilayici`: letterbox, decode, sınıf, NMS; `UltralyticsAlgilayici`: güvenli yükleme, iş parçacığı sınırı, BGR)
- Feature: a2 ölçüm betikleri - Path: `Bloklar_Arastirmasi/a2_algilama/betikler/` (dışa aktarım ve OpenCV ↔ Ultralytics
  karşılaştırması)
- Feature: modeller - Path: Vision `origin/model-training:models/` (`person_detection_model_v0.1.pt`, `v0.2`, `v0.3(probably
  overfitted)`); kalıcı kopyalar `Follow/3_m06_Simulasyon/Deneme/modeller/{onnx,pt}/`
- Components to potentially reuse: m12'nin algılayıcı alt süreci, blok sınayıcısı, ayar kanalı

**Q11 (27.11, K11, Ahmet):** Birden çok kişi olacak mı, hedef nasıl seçilsin?
**Answer:** Simde ve uçuşta tek insan olacak (Ahmet). Hedef seçme yalnız güven eşiği (arayüzün kaydırıcısıyla canlı) +
en güvenli kutu (`en_guvenli`); m11'in ayrıntılı seçicisi (kilitlenme, çoklu kişi) yapılmaz. (Kaynak:
`Bloklar_Arastirmasi/kararlar.md` K11.)

**Q12 (27.11, s2'nin Ö5'i):** Arayüz, çok sınıflı bir modelde sınıfı nasıl seçtirir?
**Answer:** `model` isteğinde isteğe bağlı `sinif`; sınıf belirsiz retinde cevaba `siniflar` (`.pt`: adlar; ONNX: sayı).
(Kaynak: `Deneme/arayuz_spec/karar.md` Ö5; K11 "s2 önerileri".)

### Follow-up Questions

**Follow-up 1:** p1'in ön ölçümünde v0.2'nin ONNX yolu %60,7, `.pt` yolu %68,6 algıladı; a2 10 karede birebir aynı
kutuları bulmuştu. Hangisi doğru?
**Answer:** Claude'un incelemesi: zincirde iki koşu farklı kareleri işledi (en yeni kare kuralı, farklı hızlar); ayrıca
ONNX dosyaları a2'nin yamalı dışa aktarımı (v1). Bu spec ONNX'leri resmî yolla yeniden üretir ve iki algılayıcıyı aynı
kayıtlı videonun her karesinde karşılaştırır (m12'nin `her_kare` seçeneği).

## Visual Assets

### Files Provided:
- `01-dort-model-ornek-kutular.png`: a2'nin `ornek_kutular.png`'si (tasarım 4.2). Dört model (turuncu v0.1, kırmızı
  v0.2, mor v0.3, mavi COCO) aynı iki sim karesinde; beyaz ince kutu ve artı simin doğru cevabı; v0.3 iki karede de çift
  kutu.

### Visual Insights:
- v0.3'ün yarım gövde / çift kutusu kutu ortasını ~33 px kaydırır (yön hatası ~1,1°): seçici ve ölçüm bunu görmeli.
- Fidelity level: ölçüm görseli (ekran tasarımı değil).

## Requirements Summary

### Functional Requirements
- `opencv_onnx` algılayıcısı (varsayılan), `ultralytics_pt` algılayıcısı (isteğe bağlı paketle).
- "Model yükle": `vision_ayar model <dosya>` ve ayar kanalında `model` isteği; denetim sırası; takas; profil kuralları.
- Canlı güven eşiği: `vision_ayar guven <değer>`.
- Model tarifleri; ONNX'lerin resmî yolla yeniden üretilmesi.
- Simde ölçüm ve laptop yönteminin kararının belgelenmesi.

### Reusability Opportunities
- p1 `algilayici.py`'nin iki sınıfı (m12'nin alt sürecine tür olarak eklenir).
- m12'nin blok sınayıcısı (ayrı süreç + süre sınırı) ve ayar kanalı.

### Scope Boundaries
**In Scope:** iki algılayıcı, model takası, güven eşiği, tarifler, ölçüm, karar belgesi.

**Out of Scope:** Hailo `.hef` bloğu ve Pi'de koşu (m07, m23); model eğitimi (Aşama 8); arayüzün dosya penceresi ve
kaydırıcısı (m20); ayrıntılı hedef seçimi (m11; K11: tek insan → yapılmaz); `.pt` → `.onnx` çevirmenin zincire konması.

### Technical Considerations
- `opencv_onnx` yeni paket istemez (OpenCV 5.0.0.93 sabit). `ultralytics_pt` Ultralytics 8.4.174 + torch 2.14.1+cpu +
  torchvision 0.29.2+cpu ister (bugün yalnız `.venv-tez`'de, sabit değil): H8 çözülene kadar paket yoksa Türkçe ret.
- Ultralytics AGPL-3.0 (H10): varsayılan yol ona bağlı değil.
- `.pt` pickle'dır, kod çalıştırabilir: güvenli yükleme bayrağı ve sha256 kayda.
- Ultralytics kendiliğinden paket kurmasın, internete çıkmasın, ev klasörüne ayar yazmasın: `YOLO_AUTOINSTALL`,
  `YOLO_OFFLINE`, `YOLO_CONFIG_DIR` içe aktarmadan önce.
