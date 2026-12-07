# Spec Requirements: m10 — Tespit çıktısının body frame görüş doğrultusuna dönüştürülmesi

## Initial Description

Kaynak: `planning/raw-idea.md` (yol haritası maddesi m10; branch `ozellik/m10-tespit-govde-dogrultusu`, main'den).

Kullanıcının sözleri (birebir):

> "repoda bir güncelleme varsa onları al; sırada yapmamız gereken kısım ise dönüşüm yaptığımız (m10) branch'i main'e merge edilmiş olmalı. Sıradaki adım deploy kodunun içerisine bu dönüşümlerin de aktarılması; yani AI'dan gelen çıktı dönüşüm yapılarak body frame'e kadar gelecek ve kamera açısının 35 derecede olduğunu ekleyebiliriz (şu an için en azından)."

Özet: m10 dönüşümü (`vision.gorus_dogrultusu.pikselden_govde_dogrultusu`, PR #8) Pi'deki insan tespiti döngüsüne (`vision.insan_tespiti`, PR #11) bağlanır. Hailo/YOLOv8 çıktısındaki kutu, 1920x1080 ana akış pikselinden body FRD birim görüş doğrultusuna çevrilir. Kamera montajı şimdilik 35° aşağıdır.

## Requirements Discussion

### First Round Questions

Cevaplar kullanıcının sözleridir (koordinatörün aktardığı biçimde, kısaltılmış). Her cevabın altında, ikinci turda netleşen sonuç yazılıdır.

**Q1:** Bu iş madde 10'un devamı mı? m10'un ertelenen SITL doğrulaması (eski spec'in Görev Grubu 5–6) bu işe girmiyor. Bu yüzden iş bitince madde 10 tamamlanmış sayılmıyor. Öneri: m10.
**Answer:** "Evet bu görüşe uyalım"
Sonuç: m10'un devamı. SITL doğrulaması dahil değil; madde 10 bu işle tamamlanmış olmaz.

**Q2:** Her kişi için hangi piksel noktası kullanılsın? Öneri: kutu merkezi (cx, cy), m10'daki `bbox_merkezi` ile aynı kural. Ayak noktası ya da üst-orta nokta kullanılmaz. Kenara kırpılmış kutu için ek işaret konmaz.
**Answer:** "Kutu merkezi olarak kalsın."
Sonuç: kutu merkezi; ek işaret yok.

**Q3:** Çözünürlük farkı (profil 2304x1296, kutular 1920x1080) ve piksel kuralı farkı nasıl çözülsün? `Kutu` sürekli koordinat kullanıyor ([0, w]); m10 "tam sayı = piksel merkezi" kuralını kullanıyor ([−0.5, w−0.5]). Seçenekler: (a) her karede kutu merkezini 2304x1296'ya ölçeklemek, ya da (b) açılışta profilin iç parametrelerini ana akış boyutuna bir kez ölçeklemek. Ek olarak açılışta en-boy oranı ve ScalerCrop kontrolü yapılması önerildi. Öneri: (b).
**Answer:** "1920x1080 olarak alalım görüntüyü, dönüşümü de buna göre yapmamız gerekecek (ancak modelin bizden beklediği girdi 640x640 olması gerek YOLOv8 için)"
Sonuç: seçenek (b).
- Açılışta kamera profilinin iç parametreleri bir kez gerçek ana akış boyutuna (1920x1080) ölçeklenir. s = ana / profil; fx' = fx·s, fy' = fy·s, cx' = (cx + 0.5)·s − 0.5, cy' = (cy + 0.5)·s − 0.5. Distorsiyon katsayıları değişmez.
- Döngüde kutu merkezi sürekli koordinattan m10'un piksel-merkezi kuralına kaydırılır: u = cx_kutu − 0.5, v = cy_kutu − 0.5.
- Açılışta profil ile ana akışın en-boy oranı aynı olmalı ve `ScalerCrop` tam görüş alanı (`ScalerCropMaximum`) olmalı. Biri tutmazsa çıkış kodu 2 (ayar hatası).
- `ScalerCrop` okunamazsa uyarı yazılır ve devam edilir.
- Model girdisi değişmez: lores 640x360, letterbox ile 640x640 yapılır.

**Q4:** Kamera profili nasıl seçilsin? Öneri: `config/tespit/pi.yaml`'a yeni bir anahtar (ör. `donusum.kamera_profili`). Göreli yol, ayar dosyasının klasörüne göre çözülür. `~` ve mutlak yol kabul edilir; `--ayarla` ile değiştirilebilir. Profil yoksa ya da geçersizse çıkış kodu 2. Profilde `yer_tutucu: true` varsa yalnızca uyarı yazılır. Laptopta yalnız birim testleri yapılır; SITL'de `sitl.yaml` seçimi madde 8 ve 18'e kalır.
**Answer:** "evet"
Sonuç: öneri aynen kabul edildi.

**Q5:** 35° montaj ölçüldü mü, `montaj.yer_tutucu` kalsın mı? `dondur_180` ile montajın roll değeri nasıl tutarlı tutulacak? (Kamera ters takılı ve `dondur_180: false` ise roll = 180° gerekir. Aksi halde y ve z işaretleri ters çıkar.)
**Answer:** "Kamera araca takılmadı ancak mount 35 derece olacak şekilde basıldı; yani 35 derece olarak kullanacağız şu an için. Üzerinde dört farklı derece ayarı var: 30, 35, 40, 45; bunlardan birine uçuşlardan önce takılıp ayarlanacak; buna göre orayı da parametrik ayarlayabilmeliyiz. Kamera benim masamda ters duruyor, burada ters durmayacak; kodu kamera normal görüş açısındaymış gibi yaz."
Sonuç: eğim bir ayar olur (Follow-up A). Kod kameranın düz takılı olduğunu (roll 0) varsayar; masa testlerinde `dondur_180` komut satırından açılır (Follow-up B).

**Q6:** Çıktı biçimi ne olsun? Öneri:
- JSONL'de birim vektör `govde` [x, y, z] (FRD) ve `aci_der` {azimut, yukselis}.
- Dönüşüm sonuç vermezse ya da hata verirse `null`; `bicim_surumu` 2.
- Başlığa kamera profili bilgisi yazılır.
- Önizlemede açı metni ve kutu merkezinde artı işareti.
**Answer:** "Çıktı şu an için gayet yeterli."
Sonuç: alanlar ve tanımlar kabul edildi. Q7 cevabı yüzünden alanlar kişi başına değil, kare başına tek bir `secilen` alanında durur (Follow-up C).

**Q7:** Vektör bütün kişiler için mi hesaplansın, yoksa şimdilik bir kişi mi seçilsin? Öneri: hepsi için hesaplansın, seçim yapılmasın (m11'e kalsın).
**Answer:** "Vektör sadece modelden gelen conf skoru en yüksek olan aday için hesaplansın; şu anda daha fazlasını ileride tartışırız."
Sonuç: öneri kabul edilmedi. Kare başına yalnızca en yüksek conf'lu kişi için hesaplanır. Bu geçici bir seçim kuralıdır (Follow-up C).

**Q8:** Süre nasıl ölçülsün? Öneri: dönüşüm `sureler_ms` içinde ayrı bir aşama olarak ölçülür. Kişi başına m10 fonksiyonu çağrılır, vektörize sürüm yazılmaz.
**Answer:** "Toplam dönüşüm süresini ölç (yani modelin tespiti ve dönüşüm FRD'ye gelene kadar olan kısım)."
Sonuç: dönüşüm aşamasına ek olarak iki uçtan uca süre ölçülür (Follow-up D). Dönüşüm yalnız bir kişi için yapıldığından vektörize sürüme gerek yok.

**Q9:** Doğrulama ve kabul kriteri ne olsun?
**Answer:** İkinci turda güncellenmiş önerisiyle onaylandı ("evet uygun").
- **Laptop birim testleri:**
  - Ölçeklenmiş model ile 2304x1296 modeli aynı fiziksel nokta için aynı doğrultuyu vermeli (fark < 1e-9 rad).
  - −0.5 kaydırması.
  - Görüntü kenarındaki kutular.
  - `null` durumları.
  - Eğim ayarı: 0/35/45° için bilinen vektörler; aralık dışı değer ayar hatası verir.
  - JSONL v2 biçimi ve önizleme metni.
  - Sahte kamera ve modelle döngü.
  - `ruff format`, `ruff check`, `pytest -q`; CI `ci (3.12)` ve `ci (3.13)` yeşil.
- **Pi masa testi** (`--ayarla kamera.dondur_180=true` ile):
  - İşaret testi: sağdaki kişi y > 0, soldaki y < 0; kişi görüntüde aşağı indikçe z artar.
  - Bilinen açı testi: `--ayarla donusum.kamera_egimi_der=0` ile kamera yatay durur. Kişi ölçülmüş bir noktada durur (ör. 3 m ileri, 1 m sağ → azimut ≈ 18.4°). Hata ≤ 3° olmalı; tolerans kalibrasyon olmadığı için geniş.
  - `tespit_frd_ms` ve `sensorden_frd_ms` medyan ve p95 değerleri ölçülüp not edilir.
  - Dönüşüm aşamasının medyanı ≤ 1 ms olmalı; aşarsa vektörize sürüm ayrı iş olur.
  - Medyan FPS m00 kabulündeki değerin altına düşmemeli.
- Pi'yi kullanıcı açar; şu an açık.

**Q10:** Kapsam dışında ne kalsın?
**Answer:** İkinci turda onaylandı ("evet uygun"). Kapsam dışı:
- picamera2 `queue=False`.
- 30 saniyede bir yazılan DURUM satırının döngüyü takması.
- Madde 11: çoklu kişi, hedef seçimi, "hedef yok".
- Madde 12: Pixhawk'a gönderim.
- m10'un SITL doğrulaması.
- Attitude kullanımı ve yataylaştırma.
- Mesafe kestirimi.
- Kalibrasyon (m9).
- Gerçek montajın ölçülmesi.
- Vektörize dönüşüm.

### Existing Code to Reference

Kullanıcı ek kod ya da branch belirtmedi. Aşağıdakiler soruda listelenen ve itiraz edilmeyen mevcut kodlardır.

**Similar Features Identified:**
- Feature: m10 piksel → body frame dönüşümü
  - Path: `src/vision/gorus_dogrultusu.py` (`pikselden_govde_dogrultusu`, `bbox_merkezi`).
  - Path: `src/vision/kamera_modeli.py` (`KameraModeli`, `KameraIcParametreleri`, `KameraMontaji`, `kamera_modeli_yukle`; hepsi `frozen=True` dataclass).
  - Spec: `agent-os/specs/2026-11-13-m10-piksel-body-frame/` (spec.md, implementation/uygulama-notlari.md).
- Feature: Pi insan tespiti döngüsü (m00-pi-deploy)
  - Path: `src/vision/insan_tespiti.py` (`_Calisma.dongu`, `CikisKodu`, `Kamera` Protocol'ü: `ana_boyut`, `scaler_crop()`).
  - Path: `src/vision/yolo_nms.py` (`Kutu`, `ana_akisa_donustur`; kutular conf'a göre azalan ve kararlı sıradadır).
  - Path: `src/vision/pi_donanim.py` (picamera2; `ScalerCrop` okuma, `SensorTimestamp`, `Transform(hflip=1, vflip=1)`).
  - Spec: `agent-os/specs/2026-12-05-m00-pi-deploy/` (spec.md, implementation/uygulama-notlari.md, kabul-testi.md, pi-dogrulama.md).
- Components to potentially reuse:
  - `src/vision/tespit_ayarlari.py`: frozen dataclass bölümleri; her anahtar zorunlu, bilinmeyen anahtar reddedilir; `--ayarla bolum.anahtar=deger`; her ayar hatası `ValueError` olur ve çıkış kodu 2'ye eşlenir.
  - `src/vision/tespit_kaydi.py`: JSONL başlığı ve kare satırları, `bicim_surumu`.
  - `src/vision/overlay.py`: `overlay_ciz`, sağ üstteki liste, kutu çizimi.
- Backend logic to reference:
  - `config/tespit/pi.yaml`: ayar dosyası ve yorum üslubu.
  - `config/kamera/pi.yaml` ve `config/kamera/sitl.yaml`: kamera profilleri.

### Follow-up Questions

İkinci tur önerileri koordinatör tarafından soruldu; kullanıcı hepsine "evet uygun" dedi.

**Follow-up 1 (A — eğim ayarı):** Eğim `donusum.kamera_egimi_der` ayarıyla verilsin. Profildeki pitch açılışta bununla değiştirilsin. Ayrıntılar aşağıda.
- Ayar: `donusum.kamera_egimi_der: 35` [derece], aşağı eğim pozitif.
- Profildeki pitch açılışta `pitch = −radyan(kamera_egimi_der)` ile geçersiz kılınır. Roll, yaw ve öteleme profilden gelir.
- Kabul aralığı 0–90°, herhangi bir değer. Masa testinde 0 girilebilsin, ileride ölçülen kesirli bir değer de girilebilsin.
- Montajın 30/35/40/45° kademeleri ayar dosyasının yorumuna yazılır.
- `--ayarla donusum.kamera_egimi_der=40` ile değişir. Kullanılan değer açılış loguna ve JSONL başlığına yazılır.
- `config/kamera/pi.yaml` montaj notu güncellenir: 35° basılı mount (30/35/40/45 kademeli), ekip kararı, araca takılmadı ve ölçülmedi. Notta pitch alanının tespit ayarıyla geçersiz kılındığı da yazılır. `yer_tutucu: true` kalır (öteleme m06 önerisi).

**Answer:** "evet uygun"

**Follow-up 2 (B — kamera yönü):** Kod kameranın düz takılı olduğunu varsayar (roll 0) ve `dondur_180: false` varsayılan kalır. Masa testlerinde kamera ters olduğu için `--ayarla kamera.dondur_180=true` kullanılır. Kural ayar dosyası yorumuna ve spec'e yazılır: roll 0 ile `dondur_180` doğru seçilmezse y ve z işaretleri ters çıkar ve yazılım bunu tespit edemez.
**Answer:** "evet uygun"

**Follow-up 3 (C — yalnız en yüksek conf'lu kişi):** Seçilen kişi kare başına tek bir `secilen` alanında yazılsın. Ayrıntılar aşağıda.
- Vektör kare başına bir kez hesaplanır. Kutular conf'a göre azalan sırada olduğu için seçilen kişi ilk kutudur.
- JSONL kare satırında `secilen: {sira, govde, aci_der}` yer alır; `sira`, `insanlar` listesindeki indekstir.
- Kişi yoksa ya da dönüşüm sonuç vermezse (None ya da ValueError) `secilen: null` yazılır.
- Hata sebebi loglanır. Log taşmasın diye ilk seferde uyarı yazılır, sonrakiler özet satırında sayılır.
- `insanlar` listesi değişmez.
- Önizlemede seçilen kutu farklı renkte çizilir; yanında "az ... yk ..." açıları ve merkezde artı işareti olur.
- Kodda ve spec'te bu kural "geçici seçim kuralı (en yüksek conf), madde 11'de tartışılacak" diye işaretlenir. "Hedef yok" için ICD karşılığı tanımlanmaz.

**Answer:** "evet uygun"

**Follow-up 4 (D — süre ölçümü):** `sureler_ms`'e `donusum` aşaması eklenir. Ayrıca iki uçtan uca süre ölçülür:
- `tespit_frd_ms`: kare alındıktan sonra (letterbox başı) FRD vektörü hazır olana kadar geçen süre. İçinde letterbox, çıkarım, NMS, 1920x1080'e ölçek ve dönüşüm var.
- `sensorden_frd_ms`: `SensorTimestamp`'ten FRD vektörü hazır olana kadar geçen gerçek gecikme. `SensorTimestamp` CLOCK_MONOTONIC ile aynı saattir; bu m00 kabulünde doğrulandı ama varsayım olarak kalır.

İkisi de JSONL'e ve saniyelik özete (medyan, p95) girer.
**Answer:** "evet uygun"

**Follow-up 5 (önizleme süresi bulgusu, 2026-12-07, Pi'de):**
- Ne görüldü: monitör HDMI'ye sonradan takıldıktan sonra önizleme katmanını çizmek kare başına ~22 ms sürdü; m00 kabulünde 4–5.5 ms idi. Toplam süre ~33 ms oldu ve bir saniye 24 FPS'e düştü. `kare_alma` 18 ms'den 1 ms'ye indi, yani döngü kameranın gerisinde kaldı.
- Öneri: bu işte yalnızca ölçülsün. Pi testlerinde FPS ve süreler monitörlü ve monitörsüz ayrı ölçülsün; düzeltme ayrı bir iş olsun.

**Answer:** "evet uygun"

## Visual Assets

### Files Provided:
No visual assets provided. (`planning/visuals/` klasörü bash ile kontrol edildi; görsel dosya yok.)

### Visual Insights:
Yok.

## Requirements Summary

### Functional Requirements

**Ayarlar (`config/tespit/pi.yaml`, `tespit_ayarlari.TespitAyarlari`)**
- Yeni `donusum` bölümü eklenir; ad spec'te kesinleşir. Mevcut desen geçerli: frozen dataclass, her anahtar zorunlu, bilinmeyen anahtar reddedilir, `--ayarla` ile değişir, hatalı değer çıkış kodu 2 verir.
  - `kamera_profili`: kamera profili YAML yolu. Göreli yol ayar dosyasının klasörüne göre çözülür; `~` genişletilir; mutlak yol kabul edilir. Pi varsayılanı `config/kamera/pi.yaml`'ı gösterir.
  - `kamera_egimi_der`: kameranın aşağı eğimi [derece], aşağı pozitif, kapalı aralık [0, 90], kesirli değer olabilir. Varsayılan 35.
- Ayar dosyası yorumlarına iki şey yazılır:
  - Montajın 30/35/40/45° kademeleri.
  - Kamera yönü kuralı: kod roll 0 (kamera düz) varsayar. Kamera ters takılıysa `kamera.dondur_180: true` yapılmalıdır; yoksa y ve z işaretleri ters çıkar ve yazılım bunu tespit edemez. Masa testinde `--ayarla kamera.dondur_180=true` kullanılır.
- `kamera.dondur_180: false` varsayılan kalır.
- `config/kamera/pi.yaml` montaj notu güncellenir (Follow-up 1). `montaj.yer_tutucu: true` ve `kamera.yer_tutucu: true` kalır.

**Açılış**
1. Kamera profili `kamera_modeli_yukle` ile yüklenir. Dosya yoksa ya da geçersizse çıkış kodu 2. `yer_tutucu` olan profil reddedilmez, uyarı loglanır.
2. Montajın pitch'i `−radyan(kamera_egimi_der)` ile geçersiz kılınır; roll, yaw ve öteleme profilden alınır. m10 dataclass'ları `frozen` olduğu için yeni nesne oluşturulur.
3. İç parametreler ana akış boyutuna (`kamera.ana_boyut`, 1920x1080) ölçeklenir:
   - s_x = ana_w / profil_w ve s_y = ana_h / profil_h.
   - En-boy oranı aynı olmalı (s_x = s_y, tolerans spec'te). Değilse çıkış kodu 2.
   - fx' = fx·s, fy' = fy·s, cx' = (cx + 0.5)·s − 0.5, cy' = (cy + 0.5)·s − 0.5.
   - Distorsiyon katsayıları aynen kalır.
4. `ScalerCrop` ile `ScalerCropMaximum` karşılaştırılır; eşit değilse (tam görüş alanı değilse) çıkış kodu 2. `ScalerCrop` okunamazsa uyarı yazılır ve devam edilir.
5. Kullanılan bilgiler açılış loguna ve JSONL başlığına yazılır:
   - kamera profili yolu (çözülmüş) ve sha256'sı;
   - ölçek;
   - ölçeklenmiş iç parametreler;
   - montaj (roll, geçersiz kılınmış pitch, yaw, öteleme);
   - kullanılan eğim [derece];
   - `ic_yer_tutucu` ve `montaj_yer_tutucu` bayrakları.

**Döngü (kare başına)**
1. NMS ve `ana_akisa_donustur` sonrasında kutular conf'a göre azalan ve kararlı sıradadır. Kutu varsa ilk kutu, yani en yüksek conf'lu kişi seçilir. Bu, **geçici seçim kuralıdır (madde 11'de tartışılacak)**; kodda da böyle işaretlenir.
2. Seçilen kutunun merkezi m10 kuralına kaydırılır (u = cx − 0.5, v = cy − 0.5) ve ölçeklenmiş modelle `pikselden_govde_dogrultusu` çağrılır.
3. Sonuç birim vektörse JSONL kare satırına `secilen: {sira, govde: [x, y, z], aci_der: {azimut, yukselis}}` yazılır.
   - azimut = atan2(y, x) [derece], sağ pozitif.
   - yukselis = atan2(−z, √(x² + y²)) [derece], yukarı pozitif.
4. Kişi yoksa `secilen: null` yazılır.
5. Dönüşüm sonuç vermezse (None) ya da ValueError verirse `secilen: null` yazılır. Sebep loglanır: ilk seferde uyarı, sonrakiler saniyelik özet satırında sayaç olarak.
6. `insanlar` listesi ve kutu koordinatları (1920x1080, sürekli koordinat) değişmez. `bicim_surumu` 2 olur.
7. Süreler:
   - `sureler_ms.donusum`: dönüşüm aşaması.
   - `tespit_frd_ms`: letterbox başından FRD vektörü hazır olana kadar.
   - `sensorden_frd_ms`: `SensorTimestamp`'ten FRD vektörü hazır olana kadar.

   Üçü de JSONL kare satırına ve saniyelik özete (medyan, p95) girer.

**Önizleme**
- Seçilen kutu diğerlerinden farklı renkte çizilir.
- Yanında azimut ve yükseliş yazar (ör. "az +12.3° yk −20.1°").
- Kutu merkezine küçük bir artı işareti konur.
- Diğer kutular mevcut haliyle çizilir.

**Doğrulama**
- Laptop testleri ve Pi masa testi Q9'daki gibidir.
- Pi testlerinde FPS ve süreler monitörlü ve monitörsüz ayrı ölçülür (Follow-up 5).
- Sonuçlar spec klasörüne yazılır.

### Reusability Opportunities
- m10'un `pikselden_govde_dogrultusu` ve `kamera_modeli_yukle` fonksiyonları değiştirilmeden kullanılır. İç parametre ölçeklemesi ve eğimle pitch'i değiştirme saf fonksiyonlar olarak yazılabilir; SITL tarafı (madde 8 ve 18) da bunları kullanabilir.
- Ayar bölümü `tespit_ayarlari.py` desenini izler: dataclass alanları şemadır, değer kontrolleri `__post_init__`'te yapılır.
- JSONL yazımı `tespit_kaydi.TespitKaydi`'yi, önizleme `overlay.overlay_ciz`'i, döngü testleri `insan_tespiti`'nin sahte kamera ve modellerini genişletir.
- Pi'ye kurulum mevcut m00 deploy aracıyla yapılır.

### Scope Boundaries

**In Scope:**
- `donusum` ayar bölümü (`kamera_profili`, `kamera_egimi_der`) ve bunun dokümantasyonu.
- Açılışta yapılanlar: profilin yüklenmesi, pitch'in eğimle değiştirilmesi, iç parametrelerin 1920x1080'e ölçeklenmesi, en-boy oranı ve ScalerCrop kontrolleri, profil bilgisinin log ve JSONL başlığına yazılması.
- Döngüde en yüksek conf'lu kişi için piksel → body FRD birim vektör, azimut ve yükseliş hesabı.
- JSONL `bicim_surumu` 2: `secilen` alanı, yeni süreler, başlıktaki profil bilgisi.
- Önizlemede seçilen kutunun vurgulanması, açı metni ve merkez artısı.
- `config/kamera/pi.yaml` montaj notunun güncellenmesi.
- Laptop birim testleri, Pi masa testi ve süre ölçümleri; ölçümler monitörlü ve monitörsüz ayrı yapılır.

**Out of Scope:**
- picamera2 `queue=False`.
- 30 saniyede bir yazılan DURUM satırının döngüyü takması.
- Monitör takılıyken önizleme süresinin ~22 ms'ye çıkması. Bu işte yalnızca ölçülür; düzeltme ayrı iş.
- Madde 11: çoklu kişi, gerçek hedef seçimi, hedef kaybı, ICD'deki "hedef yok".
- Madde 12: Pixhawk'a gönderim.
- m10'un SITL'de gerçek hedef konumuyla doğrulanması (eski spec Görev Grubu 5–6). Bu yüzden madde 10 bu işle tamamlanmış olmaz.
- Attitude kullanımı ve yataylaştırma; mesafe kestirimi.
- Kamera kalibrasyonu (madde 9) ve gerçek montajın ölçülmesi.
- Vektörize (toplu) dönüşüm. Dönüşüm medyanı 1 ms'yi aşarsa ayrı iş olur.
- Model girdisinde değişiklik; lores 640x360 → letterbox 640x640 aynen kalır.

### Technical Considerations

**Varsayımlar**

Ortak spec'ler (madde 3, 4, 5) yazılmadı. Aşağıdakiler kesinleşmiş değildir; ortak spec yazılınca güncellenir.
- **Piksel kuralı:** `Kutu` sürekli koordinat kullanır; görüntü [0, w] aralığındadır, i numaralı piksel [i, i+1] aralığını kaplar. m10 OpenCV kuralını kullanır: tam sayı piksel merkezidir, geçerli aralık [−0.5, w−0.5]. Aradaki dönüşüm −0.5 kaydırmasıdır.
- **Frame'ler:** optik frame OpenCV kuralındadır (x sağa, y aşağı, z ileri). Gövde frame PX4 FRD'dir (x ileri, y sağa, z aşağı). Montaj Euler kuralı ZYX'tir ve pozitif pitch optik ekseni yukarı kaldırır. Bu yüzden aşağı eğim pozitif girilir ve pitch = −eğim olur.
- **Doğrultunun orijini:** gövde orijini kabul edilir; kamera ile gövde arasındaki öteleme ihmal edilir (m10).
- **Açıların anlamı:** çıktı attitude'dan bağımsız, saf gövde FRD'dir (m10 seçenek a). Azimut ve yükseliş gövdeye göredir, yere göre değil. Örneğin yükseliş gövdenin x-y düzlemine göre ölçülür.
- **Görüş alanı:** ana akış (1920x1080), lores (640x360) ve sensör modu (2304x1296) aynı görüş alanını gösterir; Pi'de ScalerCrop = ScalerCropMaximum = (16, 24, 4608, 2592) ölçüldü. Bu, açılışta kontrol edilir.
- **İç parametreler:** nominal yer tutucudur (HFOV 66°, kalibrasyonsuz). Profildeki cx = 1152, piksel-merkezi kuralına göre yarım piksel kaymış (~0.016°); kalibrasyonla değişeceği için bu işte dokunulmaz.
- **Montaj:** 35° basılı mount (kademeler 30/35/40/45°). Araca takılmadı ve ölçülmedi.
- **Kamera yönü:** kod kameranın düz takılı olduğunu (roll 0) varsayar. Ters takılıysa `dondur_180: true` kullanılır.
- **Zaman:** `SensorTimestamp` CLOCK_MONOTONIC ile aynı saattir (m00 kabulünde doğrulandı). Bu yüzden `sensorden_frd_ms` CLOCK_MONOTONIC'ten okunan zamanla (ör. `time.monotonic_ns()`) hesaplanmalıdır; `perf_counter_ns` ile karıştırılmamalıdır.
- **Çıktı biçimi:** JSONL deneme biçimidir, ICD değildir. `secilen` ICD'deki hedef vektörü değildir; seçim kuralı geçicidir.

**Entegrasyon ve kısıtlar**
- Kod hem Python 3.12'de (laptop) hem 3.13'te (Pi, Trixie) çalışmalı. Yeni paket yok; NumPy ve OpenCV zaten var. `src/` hiçbir dosyada `../` ile repo dışına başvurmaz (kural 7).
- Çıkış kodu 2 (`CikisKodu.AYAR`) servis unit'inde `RestartPreventExitStatus` listesindedir. Bu yüzden profil, eğim, en-boy oranı ya da ScalerCrop hatasında servis yeniden başlamaz.
- `ScalerCropMaximum` şu an kodda okunmuyor; `pi_donanim.py` yalnız `ScalerCrop`'u okuyor. Okunması eklenecek; picamera2'de nereden okunacağı Pi'de doğrulanır. `Kamera` Protocol'ü ve testlerdeki sahte kamera buna göre genişler.
- Açık ayrıntılar (spec'te kesinleşir):
  - `--ayarla` ile verilen göreli `kamera_profili` yolunun da ayar dosyasının klasörüne göre çözülmesi (öneri: tek kural).
  - Kişi yokken `tespit_frd_ms` ve `sensorden_frd_ms` alanlarının değeri: `null` mu, yoksa aşama sonuna kadar geçen süre mi.
  - En-boy oranı karşılaştırmasının toleransı.
- FPS kabulü m00 kabul değerleriyle karşılaştırılır. Follow-up 5'teki monitörlü önizleme sorunu bu işten bağımsızdır; karşılaştırma aynı koşulda (monitörlü ya da monitörsüz) yapılır ve iki ölçüm ayrı not edilir.
- Pi kullanıcı tarafından açılır; şu an açık. Açılınca `insan-tespiti` servisi kendiliğinden başlar. Testler için servisin durdurulup komut satırından `--ayarla` ile çalıştırılması gerekebilir.

**Kısa notlar (2026-12-07, Pi)**
- Bugünkü açılışta HDMI hiç algılanmadı: iki port da bağlı değil görünüyordu ve EDID boştu. Kablo yeniden takılınca HDMI-A-1 bağlandı; servis yeniden başlamadı.
- dmesg'deki `hailo_pci` `find_vma` WARN'ları açılışta görülüyor. m00 kabulünde de vardı; ekranla ilgisi yok.
- Kullanıcı isteğiyle (14:30) `insan-tespiti` servisi durduruldu; ardından kullanıcı isteğiyle açılışta başlaması da kapatıldı (`disabled`) ve Pi'deki bütün test videoları silindi: `~/kayitlar/oturum_0001…0027` (~14 GB) ve `~/auto-follow-kayitlar/test-videolari/*.mp4`. JSONL tespit kayıtları da (28 dosya) kullanıcı isteğiyle silindi; `deploy.log` duruyor. Oturum numaraları yeniden `oturum_0001`'den başlar.
