# Specification: m10 — Tespit çıktısının body frame görüş doğrultusuna dönüştürülmesi

## Goal
Pi'deki insan tespiti döngüsüne (`vision.insan_tespiti`, m00) m10 dönüşümünü (`pikselden_govde_dogrultusu`) bağlamak. Her karede en yüksek conf'lu kişinin kutu merkezi, 1920x1080 ana akış pikselinden gövde FRD birim görüş doğrultusuna ve azimut/yükseliş açılarına çevrilir. Kamera eğimi ayardan gelir (şimdilik 35° aşağı). Sonuç JSONL'e, önizlemeye ve gecikme ölçümlerine girer.

## User Stories
- Hedef seçimi ve gönderim maddelerinde (11, 12) çalışan ekip üyesi olarak, Pi'nin gerçek kamera verisinden her karede bir gövde FRD doğrultusu ürettiğini JSONL'de ve ekranda görmek istiyorum. Böylece sonraki maddeler gerçek veriyle başlayabilir.
- Uçuştan önce montajı 30/35/40/45° kademelerinden birine takan ekip üyesi olarak, eğimi kod değiştirmeden ayar dosyasından ya da `--ayarla` ile vermek istiyorum.
- Tez yazarı olarak, tespitten FRD'ye ve sensörden FRD'ye geçen gecikmenin medyan ve p95 değerlerini ölçmek istiyorum.

## Specific Requirements

**1. Ayarlar: `donusum` bölümü**
- `config/tespit/pi.yaml`'a ve `tespit_ayarlari.TespitAyarlari`'na yeni bir `donusum` bölümü eklenir (frozen dataclass, ad öneri `DonusumBolumu`). Mevcut desen aynen geçerlidir: her anahtar zorunludur, bilinmeyen anahtar reddedilir, değer `--ayarla` ile değişir, hatalı değer `ValueError` → çıkış kodu 2.
- `kamera_profili` (yol): Pi değeri `../kamera/pi.yaml`.
- `kamera_egimi_der` (sayı) [derece]: aşağı eğim pozitiftir. Kapalı aralık [0, 90], kesirli değer olabilir. Değer 35.
- **Karar: tek yol kuralı.** Göreli `kamera_profili`, hem YAML'de hem `--ayarla` ile verildiğinde ayar dosyasının (`--ayar`) bulunduğu klasöre göre çözülür. `~` genişletilir, mutlak yol olduğu gibi kullanılır.
  - Çözümleme `ayarlari_yukle`'de, değişiklikler uygulandıktan sonra tek yerde yapılır. Dataclass'ta mutlak ve normalize edilmiş yol durur; JSONL başlığı ve `kayit.log` `BASLA` satırı bunu yazar.
  - Gerekçe: ayar dosyası ile profil birlikte taşınabilir ve sonuç çalışma klasörüne (servisin `WorkingDirectory`'si, elle çalıştırma) bağlı kalmaz. İki ayrı kural olsaydı aynı metin iki yerde farklı dosyayı gösterirdi.
  - Bedeli: repo kökünden düşünülerek yazılan `--ayarla donusum.kamera_profili=config/kamera/sitl.yaml` yanlış çözülür. Bunun yerine `../kamera/sitl.yaml` ya da mutlak yol yazılır. Profil bulunamazsa hata mesajı çözülmüş yolu ve bu kuralı söyler.
- Bu kural yalnız `donusum.kamera_profili` için geçerlidir; HEF, JSONL ve kayıt kökü yollarının davranışı değişmez. `../` yalnız config verisinde geçer ve Vision reposunun içinde kalır (config/tespit → config/kamera). `src/` içine yol yazılmaz (kural 7).
- Ayar dosyasının yorumuna üç şey yazılır:
  - montaj kademeleri: 30/35/40/45°;
  - kamera yönü kuralı: kod kameranın düz takılı olduğunu (roll 0) varsayar. Kamera ters takılıysa `kamera.dondur_180: true` yapılmalıdır; yapılmazsa y ve z işaretleri ters çıkar ve yazılım bunu tespit edemez. Masa testinde `--ayarla kamera.dondur_180=true` kullanılır;
  - yol kuralı.
- `kamera.dondur_180: false` varsayılan olarak kalır.

**2. Kamera profili notu (`config/kamera/pi.yaml`)**
- Montaj notu, dosyanın ASCII üslubuyla güncellenir: 35° basılı mount (30/35/40/45 kademeli), ekip kararı; araca takılmadı ve ölçülmedi. Tespit programında `pitch` alanının `donusum.kamera_egimi_der` ile geçersiz kılındığı da yazılır.
- `kamera.yer_tutucu: true` ve `montaj.yer_tutucu: true` kalır; öteleme m06 önerisidir. Sayısal değerler değişmez.
- Profildeki `cx = 1152` piksel-merkezi kuralına göre yarım piksel kaymıştır (~0.016°). Kalibrasyonla değişeceği için bu işte dokunulmaz. `sitl.yaml` değişmez.

**3. Saf geometri fonksiyonları (m10 modüllerine ek)**
- **Karar: yer.** İç parametre ölçeklemesi ve eğim `kamera_modeli.py`'ye, açı hesabı `gorus_dogrultusu.py`'ye yeni fonksiyon olarak eklenir; bu modüllerin ASCII Türkçe üslubu izlenir.
  - Gerekçe: üçü de yalnızca m10 dataclass'larıyla ve vektörle çalışır; tespit ya da donanım bağımlılıkları yoktur. Böylece SITL tarafı (madde 8, 18) bunları tespit yığınını import etmeden kullanabilir.
  - `pikselden_govde_dogrultusu` ve `kamera_modeli_yukle` imzaları değişmez.
- `ic_parametreleri_olcekle(ic, genislik, yukseklik)` (öneri) yeni bir `KameraIcParametreleri` döndürür:
  - Ölçekler: s_x = genislik / ic.genislik, s_y = yukseklik / ic.yukseklik.
  - **Karar: en-boy toleransı.** |s_x − s_y| / s_x ≤ 1e-3 olmalı (1080 satırda ~1 pikselden az); aşılırsa `ValueError`. Tolerans adlandırılmış bir sabittir (öneri `EN_BOY_ORANI_TOLERANSI`). Gerekçe: hizalamanın yüksekliği değiştirmesi gibi gerçek bir uyumsuzluğu yakalar (ör. 1920x1088: 7.4e-3), yuvarlama farkına takılmaz.
  - Her eksen kendi ölçeğini kullanır: fx' = fx·s_x, cx' = (cx + 0.5)·s_x − 0.5; fy' = fy·s_y, cy' = (cy + 0.5)·s_y − 0.5. Tolerans içindeki fark ihmal edilebilir, ama formül kesin kalır.
  - Yeni çözünürlük (genislik, yukseklik) olur. Distorsiyon katsayıları normalize koordinatta tanımlı oldukları için aynen kalır.
- `montaj_egimini_ayarla(montaj, egim_der)` (öneri) yeni bir `KameraMontaji` döndürür: pitch = −radyan(egim_der); roll, yaw ve öteleme aynen kalır. Değer [0, 90] dışındaysa ya da sonlu değilse `ValueError` verir.
- `govde_acilari_der(govde)` (öneri) (azimut, yükseliş) [derece] döndürür:
  - azimut = atan2(y, x), sağ pozitif;
  - yükseliş = atan2(−z, √(x² + y²)), yukarı pozitif.

**4. Açılış: profil, eğim, ölçek ve görüş alanı**
- Sıra: ayarlar → **profil + eğim** → HEF → ekran → kamera → **ölçek + görüş alanı kontrolü** → Hailo → ham kayıt → JSONL.
  - Profil hatası kamera açılmadan verilir.
  - Ölçek ve görüş alanı hataları Hailo, kayıt ve JSONL açılmadan verilir; oturum klasörü oluşmaz ve açık kaynaklar sıralı kapatılır.
- Profil `kamera_modeli_yukle` ile yüklenir. Dosya yok ya da okunamıyorsa (`OSError`) veya geçersizse (`ValueError`) çıkış kodu 2. `yer_tutucu` olan profil reddedilmez; `kamera_modeli_yukle`'nin mevcut uyarısı yeterlidir.
- Ölçek, kameradan okunan gerçek `kamera.ana_boyut`'la yapılır, ayardaki istenen değerle değil. En-boy oranı uyumsuzsa çıkış kodu 2.
- Görüş alanı kontrolü saf bir fonksiyondur:
  - `ScalerCrop` ile `ScalerCropMaximum` ikisi de okunduysa ve eşit değilse çıkış kodu 2 (tam görüş alanı değil).
  - Biri okunamadıysa uyarı yazılır ve devam edilir.
- Açılıştaki bu hatalar ayrı bir istisna tipiyle (öneri `DonusumAyarHatasi`) `CikisKodu.AYAR`'a eşlenir. Mesajlar Türkçedir ve ne yapılacağını söyler. Döngüdeki `ValueError`'ın çalışma hatası (1) sayılması değişmez. Servis unit'i değişmez; `RestartPreventExitStatus` 2'yi zaten içerir.
- Açılış loguna yazılanlar:
  - çözülmüş profil yolu ve sha256'sı;
  - profil boyutu ve ana akış boyutu;
  - s_x ve s_y;
  - ölçeklenmiş fx, fy, cx, cy;
  - eğim, profilin geçersiz kılınan pitch'i, roll, yaw ve öteleme;
  - iki `yer_tutucu` bayrağı ve seçim kuralı.

**5. Donanım katmanı: `ScalerCropMaximum`**
- `Kamera` Protocol'üne `scaler_crop_maximum()` (öneri; libcamera adıyla, `scaler_crop()`'un yanında) eklenir ve `Sequence[int] | None` döndürür. `PiKamera` değeri açılışta bir kez okur. Testlerdeki sahte kameralar buna göre genişler.
- Önerilen kaynak: picamera2 `camera_properties["ScalerCropMaximum"]`, configure'dan sonra okunur; Pi'de doğrulanır. Doğrulanmazsa yedek kaynak `camera_controls["ScalerCrop"]`'ın en büyük değeridir. Seçilen kaynak koda ve notlara yazılır.
- Okuma hatasında `ScalerCrop`'taki desen izlenir: uyarı yazılır, değer None olur. `kamera_ac` logu ve JSONL başlığının `kamera` bloğu `scaler_crop_maximum`'u da içerir.
- m00 Pi doğrulamasında (`pi-dogrulama.md` 11.6) ScalerCrop = ScalerCropMaximum = (16, 24, 4608, 2592) ölçüldü. `dondur_180=true` iken de eşit oldukları Pi'de doğrulanır.

**6. Döngü: seçim ve dönüşüm (kare başına)**
- **Geçici seçim kuralı (en yüksek conf), madde 11'de tartışılacak.** Kodda ve docstring'de bu şekilde işaretlenir. `ana_akisa_donustur` kutuları conf'a göre azalan ve kararlı sırada verir; bu yüzden seçilen kutu ilk kutudur (`sira` 0).
- Piksel: u = kutu.cx − 0.5, v = kutu.cy − 0.5. Bu, `Kutu`'nun sürekli koordinatından m10'un piksel-merkezi kuralına geçiştir. Kırpılmış bir kutuda cx ∈ (0, 1920) olduğundan u ∈ (−0.5, 1919.5) olur ve ölçeklenmiş modelin geçerli aralığında kalır. `Kutu` merkezi zaten `bbox_merkezi` ile aynı kuralla hesaplandığı için ayrıca çağrılmaz.
- Ölçeklenmiş modelle `pikselden_govde_dogrultusu` kare başına en çok bir kez çağrılır; vektörize sürüm yazılmaz.
- Sonuç birim vektörse `secilen` = {sira, govde, aci_der} olur. Kişi yoksa, sonuç `None` ise ya da `ValueError` olursa `secilen` null olur ve döngü durmaz.
- Hata sebebi (çözüm yok ya da geçersiz girdi) her tür için ilk seferde bir WARNING ile piksel değeriyle birlikte loglanır. Sonrakiler yalnızca saniyelik özette sayılır.
- Bağlantı mantığı yeni bir saf modülde durur (öneri `src/vision/tespit_donusumu.py`, m00 üslubunda tam Türkçe karakterli): profil hazırlama, seçim, kaydırma, sonuç/hata ayrımı, görüş alanı kontrolü ve başlık bilgisi. `insan_tespiti.py` yalnızca bu modülü çağırır.
  - Gerekçe: m10 modülleri tespitten bağımsız kalır, `insan_tespiti.py` büyümez ve mantık donanımsız test edilir.

**7. Süre ölçümleri**
- `sureler_ms.donusum`: `ana_akisa_donustur`'un bitişinden FRD vektörü hazır olana kadar geçen süre; kişi yoksa seçimin bitişine kadar. `perf_counter_ns` ile her karede ölçülür (kişi yoksa ~0). `ASAMALAR` beş aşamaya çıkar ve `sureler_ms` her karede bütün anahtarları içerir.
- `tespit_frd_ms`: letterbox başından (`kare_al` dönüşü) FRD vektörü hazır olana kadar geçen süre, `perf_counter_ns` ile. İçinde letterbox, çıkarım, NMS, ana akışa ölçek, seçim ve dönüşüm vardır.
- `sensorden_frd_ms` = (`time.monotonic_ns()` − `sensor_ts_ns`) / 1e6.
  - FRD vektörü hazır olduğu anda okunur ve `perf_counter_ns` ile karıştırılmaz. Saat testlerde enjekte edilebilir.
  - Negatif ya da beklenmedik bir değer döngüyü durdurmaz, olduğu gibi yazılır. İlk negatif değerde uyarı loglanır: bu, saat varsayımının bozulduğunu gösterir.
- **Karar: FRD yokken.** Kişi yoksa ya da dönüşüm sonuç vermezse `tespit_frd_ms` ve `sensorden_frd_ms` null yazılır (FRD üretilmedi). Gerekçe: kişisiz karelerin kısa süreleri FRD gecikme istatistiğini kirletirdi.
- Saniyelik özete `donusum`, `tespit_frd` ve `sensorden_frd` için medyan ve p95 girer. FRD süreleri yalnızca değeri olan karelerden hesaplanır.
- Özet satırına iki sayaç eklenir: o saniyede FRD üretilen kare sayısı (öneri `frd=N`) ve dönüşüm hatası sayısı (öneri `donusum_hata=M`). `KareOlcumu`, `Ozet` ve `ozet_metni` buna göre genişler.

**8. JSONL `bicim_surumu` 2**
- `BICIM_SURUMU` 1'den 2'ye çıkar. Modül docstring'i güncellenir; "deneme biçimi, ICD değil" notu kalır.
- `baslik` satırına yeni bir `donusum` bloğu eklenir. İçeriği:
  - çözülmüş `kamera_profili`;
  - `profil_sha256` (`dosya_sha256` ile hesaplanır);
  - `profil_boyutu`, `ana_boyut` ve `olcek` {x, y};
  - ölçeklenmiş `ic` {genislik, yukseklik, fx, fy, cx, cy, distorsiyon};
  - `montaj` {roll, pitch, yaw [rad], oteleme [m]};
  - `kamera_egimi_der`, `ic_yer_tutucu`, `montaj_yer_tutucu`;
  - `secim_kurali` (öneri `"en_yuksek_conf_gecici"`).
- Başlığın `kamera` bloğuna `scaler_crop_maximum` eklenir.
- `kare` satırının alanları:
  - `sureler_ms`: beş aşama;
  - `tespit_frd_ms` ve `sensorden_frd_ms`: 3 ondalıklı ms ya da null;
  - `insanlar`: değişmez (1920x1080, sürekli koordinat);
  - `secilen`: `{sira, govde: [x, y, z], aci_der: {azimut, yukselis}}` ya da null. Öneri yuvarlama: `govde` 6 ondalık, açılar 3 ondalık.
- "Kişi yok" ile "dönüşüm sonuç vermedi" durumları `insanlar`'ın boş olup olmadığından ayırt edilir; bunun için ayrı alan eklenmez. `secilen` ICD'deki hedef vektörü değildir.

**9. Önizleme**
- `overlay_ciz` seçilen kişi için isteğe bağlı bir argüman alır. Argüman verilmezse çizim bugünkü gibi kalır.
- Seçilen kutu farklı bir renkle çizilir (öneri sarı, RGBA (255, 255, 0, 255)).
- Kutu merkezine küçük bir artı konur (540 px katmanda ~±6 px).
- Etiketin altına bir açı satırı yazılır: `az +12.3 yk -20.1` (1 ondalık, işaret her zaman yazılır).
- Overlay metninin ASCII kuralı korunur. Bu yüzden requirements örneğindeki `°` işareti ve Unicode eksi yazılmaz.
- Diğer kutular, etiketleri ve sağ üst liste değişmez. `secilen` null ise bütün kutular normal çizilir.
- Overlay süresi (özetteki `overlay`) Pi'de monitörlü ve monitörsüz ayrı ölçülür. Monitörlü ~22 ms bulgusu bu işte düzeltilmez.

**10. Testler, dokümantasyon ve Pi doğrulaması**
- Laptop/CI testleri (pytest, 3.12 ve 3.13, donanımsız, yeni paket yok):
  - **Ölçek:** 2304x1296 → 1920x1080'de beklenen değerler fx' = fy' ≈ 1478.271, cx' ≈ 959.917, cy' ≈ 539.917.
    - Ölçeklenmiş model ile 2304x1296 modeli aynı fiziksel nokta için (u₂ = (u₁ + 0.5)·s − 0.5) aynı doğrultuyu verir; distorsiyonsuz profilde fark < 1e-9 rad. Distorsiyonlu bir test profilinde fark yakınsama toleransı mertebesindedir.
    - 1920x1088 gibi en-boy uyumsuzluğu `ValueError` verir.
  - **Kaydırma ve kenar kutular:** −0.5 kaydırması doğrulanır. Görüntünün dört kenarına değen kutular `ValueError` vermez ve sonlu sonuç üretir; eğim 0'da sağ kenar (orta satır) azimutu ≈ +33° (HFOV/2) verir.
  - **Eğim:** principal point 0° için (1, 0, 0), 35° için (0.819, 0, 0.574), 45° için (0.707, 0, 0.707) verir. 90 kabul edilir. −0.1, 90.1, NaN, metin ve bool değerler `--ayarla` ile verildiğinde çıkış kodu 2.
  - **Profil yolu:** YAML'deki ve `--ayarla` ile verilen göreli yol ayar klasörüne göre çözülür; `~` ve mutlak yol çalışır. Profil yoksa ya da geçersizse çıkış kodu 2; yer tutucu profilde yalnızca uyarı.
  - **ScalerCrop:** değerler eşitse devam; farklıysa çıkış kodu 2; biri None ise uyarı ve devam.
  - **Null durumları:** kişi yok, `None` (güçlü distorsiyonlu test profili) ve `ValueError`. Her birinde FRD süreleri null olur, uyarı bir kez yazılır (`caplog`), özet sayaçları doğru sayar ve medyanlar yalnızca FRD karelerinden hesaplanır.
  - **JSONL ve overlay:** JSONL v2 başlık ve kare alanları. Overlay'de seçilen kutunun rengi, merkez artısı ve açı metni pikselleri.
  - **Sahte kamera ve modelle döngü:** `secilen` m10 fonksiyonuyla bağımsız hesaplanan değere eşittir; `sensorden_frd_ms` sahte saatle doğrulanır.
  - `ruff format`, `ruff check` ve `pytest -q` geçer; CI `ci (3.12)` ve `ci (3.13)` yeşil.
- Mevcut testler yeni şemaya göre güncellenir: ayar sözlükleri, dört aşama, `bicim_surumu` 1 ve sahte kameralar.
- README'nin "İnsan tespiti programı" bölümüne `donusum` ayarı ve yol kuralı, masa testi komutu ve çıkış kodu 2'nin yeni sebepleri (profil, en-boy oranı, ScalerCrop) eklenir.
- Pi masa testi:
  - Kurulum mevcut deploy aracıyla (`pi/deploy/deploy.py`) yapılır ve Pi'de pytest geçer.
  - `insan-tespiti` servisi disabled ve durdurulmuş durumdadır (kullanıcı isteği, 2026-12-07); bu iş servisi yeniden etkinleştirmez. Testler komut satırından çalıştırılır: `.venv/bin/python -m vision.insan_tespiti --ayar config/tespit/pi.yaml --ayarla kamera.dondur_180=true ...`, gerekirse `--kayitsiz` ile.
  - **Açılış:** `ScalerCropMaximum` kaynağı doğrulanır, `dondur_180=true` ile kontrolün geçtiği görülür ve açılış logu kontrol edilir.
  - **İşaret testi:** sağdaki kişide y > 0, soldaki kişide y < 0; kişi görüntüde aşağı indikçe z artar.
  - **Bilinen açı testi:** `--ayarla donusum.kamera_egimi_der=0` ile kamera yatay durur. Kişi ölçülmüş bir noktada durur (ör. 3 m ileri, 1 m sağ → azimut ≈ 18.4°). Hata ≤ 3° olmalı; kalibrasyon olmadığı için tolerans geniş tutuldu.
  - **Süreler:** `tespit_frd_ms` ve `sensorden_frd_ms` için medyan ve p95 not edilir.
    - `donusum` medyanı ≤ 1 ms olmalı; aşarsa vektörize sürüm ayrı bir iş olur.
    - Medyan FPS m00 kabulündeki değerin (özet saniyeleri 30–31 FPS) altına düşmemeli; karşılaştırma aynı koşulda yapılır.
    - Bütün ölçümler monitörlü ve monitörsüz ayrı yapılır.
  - Sonuçlar ve Vision commit'i `implementation/` altına yazılır (öneri `pi-dogrulama.md`).

## Varsayımlar
Ortak spec'ler (madde 3, 4, 5) yazılmadı. Aşağıdakiler bu spec'e özgü varsayımlardır, kesinleşmiş değildir; ortak spec yazılınca güncellenir.

**Ortak spec'e ait**
- **Piksel kuralı:** `Kutu` sürekli koordinat kullanır: görüntü [0, w] aralığındadır, i numaralı piksel [i, i+1] aralığını kaplar. m10 OpenCV kuralını kullanır: tam sayı piksel merkezidir, geçerli aralık [−0.5, w−0.5]'tir. İki kural arasındaki dönüşüm −0.5 kaydırmasıdır.
- **Frame'ler:** optik frame OpenCV kuralındadır (x sağa, y aşağı, z ileri), gövde frame PX4 FRD'dir. Montaj Euler kuralı ZYX'tir ve pozitif pitch optik ekseni yukarı kaldırır; bu yüzden aşağı eğim pozitif girilir ve pitch = −eğim olur.
- **Orijin ve açılar:** doğrultunun orijini gövde orijini kabul edilir; öteleme ihmal edilir (m10). Çıktı attitude'dan bağımsız, saf gövde FRD'dir (m10 seçenek a). Azimut ve yükseliş gövdeye göredir, yere göre değil.
- **Çıktı biçimi:** JSONL bir deneme biçimidir, ICD değildir. `secilen` hedef vektörü değildir ve seçim kuralı geçicidir; "hedef yok" için ICD karşılığı tanımlanmaz.

**Bu işe özgü**
- **Görüş alanı:** ana akış (1920x1080), lores (640x360) ve sensör modu (2304x1296) aynı görüş alanını gösterir. Bu varsayım açılışta `ScalerCrop` kontrolüyle sınanır.
- **İç parametreler:** değerler nominal yer tutucudur (HFOV 66°, kalibrasyonsuz). Madde 9 kalibrasyonu, programın kullanacağı `dondur_180` yönüyle yapılmalıdır, çünkü cx ve cy görüntü yönüne bağlıdır.
- **Montaj:** 35° basılı mount; araca takılmadı ve ölçülmedi. Kamera düz takılı kabul edilir (roll 0); ters takılıysa `dondur_180: true` kullanılır.
- **Zaman:** `SensorTimestamp`'in CLOCK_MONOTONIC ile aynı saat olduğu varsayılır. m00 kabulünde ~20–55 ms farkla doğrulandı, ama varsayım olarak kalır.

**Pi'de doğrulanacak**
- `ScalerCropMaximum`'un kaynağı (`camera_properties` ya da yedek `camera_controls`) ve `dondur_180=true` iken ScalerCrop = ScalerCropMaximum olması.
- Dönüşüm aşamasının süresi, FRD gecikmeleri ve monitörlü/monitörsüz overlay maliyeti.

## Existing Code to Leverage

**m10 dönüşümü (`gorus_dogrultusu.py`, `kamera_modeli.py`, testleri)**
- `pikselden_govde_dogrultusu` değiştirilmeden çağrılır; `None` ve `ValueError` sözleşmesi aynen kullanılır.
- `KameraIcParametreleri`, `KameraMontaji` ve `KameraModeli` frozen'dır. Ölçek ve eğim yeni nesne kurar; doğrulama mevcut `__post_init__`'lerde yapılır.
- `kamera_modeli_yukle` profil şemasını doğrular ve yer tutucu uyarısını zaten yazar.
- `test_gorus_dogrultusu.py`'deki bilinen açı ve montaj testleri (pitch −35° → (0.819, 0, 0.574)), eğim ve ölçek testleri için örnek alınır.

**`tespit_ayarlari.py`**
- Bölüm deseni: dataclass alanları şemadır. `_sayi` sınırlarla, `_yol` `~` genişletmeyle çalışır; `_olustur` eksik ya da bilinmeyen anahtarı alan adıyla bildirir.
- `--ayarla` yol alanlarını YAML'den geçirmeden metin olarak alır (`_metin_alani_mi`); `kamera_profili` buna uyar.
- `dosya_sha256` profilin sha256'sı için kullanılır. `ayarlar_sozlugu` çözülmüş yolu başlığa ve `kayit.log`'a taşır.

**`insan_tespiti.py` ve `tests/test_insan_tespiti.py`**
- `_ayarlarla_calistir`'daki açılış sırasına ve istisna → `CikisKodu` eşlemesine yeni adımlar eklenir. `_Calisma.kapat` sıralı kapanışı sağlar.
- `_Calisma.dongu`'daki `perf_counter_ns` noktaları (t1 letterbox başı, t4 ana akışa dönüşüm sonu) yeni sürelerin sınırlarıdır.
- `SahteKamera`, `SahteModel` ve `INSAN` kutusu (ana akışta merkez (720, 540)) döngü testlerinde genişletilir.

**`tespit_kaydi.py`**
- `BICIM_SURUMU`, `ASAMALAR`, `_sureler` (tam anahtar kümesi) ve `_ms` genişletilir; `baslik_yaz` ile `kare_yaz` yeni alanları alır.
- `ozet_hesapla` medyanı aşama başına, o aşamanın bulunduğu karelerden hesaplar. Bu yüzden FRD süreleri yalnızca değeri olan karelerin ölçümüne konursa "yalnız değeri olan karelerden" kuralı kendiliğinden sağlanır.

**`overlay.py`, `pi_donanim.py`, deploy aracı**
- `overlay_ciz`'in ölçekleme, etiket yerleştirme ve koyu kenarlı ASCII metin düzeni seçilen kutu için de kullanılır; `KUTU_RENGI`'nin yanına seçilen kutu rengi eklenir.
- `kamera_ac`'taki `ScalerCrop` okuma deseni (try, uyarı, None) `ScalerCropMaximum` için tekrarlanır.
- Pi'ye kurulum için `pi/deploy/deploy.py` değiştirilmeden kullanılır.

## Out of Scope
- picamera2 `queue=False`, 30 saniyede bir yazılan DURUM satırının döngüyü takması ve monitör takılıyken önizlemenin ~22 ms sürmesi. Önizleme süresi bu işte yalnızca ölçülür.
- Madde 11: çoklu kişi, gerçek hedef seçimi, hedef kaybı ve ICD'deki "hedef yok".
- Madde 12: Pixhawk'a gönderim; haberleşme yöntemi ve mesaj biçimi (madde 4, 5).
- m10'un SITL'de gerçek hedef konumuyla doğrulanması (eski spec Görev Grubu 5–6). Bu yüzden madde 10 bu işle tamamlanmış olmaz.
- Attitude kullanımı, yataylaştırma, mesafe kestirimi ve 3B konum.
- Kamera kalibrasyonu (madde 9), gerçek montajın ölçülmesi ve profildeki `cx`/`cy` yarım piksel kaymasının düzeltilmesi.
- Vektörize (toplu) dönüşüm. Dönüşüm medyanı 1 ms'yi aşarsa ayrı bir iş olur.
- Model girdisinde değişiklik; lores 640x360 → letterbox 640x640 akışı aynen kalır.
- SITL'de profil seçimi (`sitl.yaml`, madde 8 ve 18) ve laptopta kamerayla çalıştırma; laptopta yalnızca birim testleri yapılır.
- Yeni paket eklemek, servis unit'ini değiştirmek ve servisi yeniden etkinleştirmek.

## Değişiklik kaydı
- 2026-12-07: İlk sürüm. Requirements'ta "spec'te kesinleşir" diye bırakılan üç ayrıntı karara bağlandı:
  - göreli profil yolu, `--ayarla` için de ayar dosyasının klasörüne göre çözülür;
  - FRD üretilmeyen karede `tespit_frd_ms` ve `sensorden_frd_ms` null yazılır, özette FRD kare sayısı gösterilir;
  - en-boy toleransı |s_x − s_y| / s_x ≤ 1e-3'tür ve ölçek eksen başına ayrıdır.

  Bunlara ek olarak:
  - Bölüm adı `donusum` olarak seçildi.
  - Ölçek, eğim ve açı fonksiyonları m10 modüllerine, bağlantı mantığı yeni bir modüle konacak.
  - Overlay'deki açı metni ASCII kuralı gereği `°` işareti olmadan yazılacak.
