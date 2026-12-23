# Spec Requirements: m12 — Vision zinciri ve AF_LOS gönderici

## Initial Description

`planning/initialization.md`'deki fikir: Vision reposunda, laptop'ta (sim) ve Raspberry Pi 5'te (gerçek uçuş) aynı
kodla çalışan tek program ("Vision zinciri"); kare → algılama → hedef seçimi → pikselden yön → `AF_LOS` gönderimi.
Her halka tarif dosyasından seçilen bir blok. Bu spec zincirin ev sahibidir; model algılayıcıları m08, kilitli hedef
seçici ve hedef kaybı m11. İlk hedef: kusursuz kutu + Yusuf Ortatepe'nin m10 yönü ile `sim-yon`'un sonucunu tekrar
etmek, sonra `sim-yon`'un yerine Yusuf Kurt'un AUTO FOLLOW modunu beslemek.

Hüseyin'in 23.11 isteği (aynen, Ahmet'in aktarımı): "Yusuf Ortatepenin yazması gereken kod kısımlarını projeye ekle ve
yaz, model, pikselden yön falan. [...] sim-yön bloğunu akıştan çıkarıp onun yerine ortatepenin kod dosyasını atıp
simülasyonu kullanmaya devam etmek [...] yapacağımız arayüz genel arayüz olacak, istersem gerçek uçuşta istersem
simülasyon için kullanabilmeliyim."

## Requirements Discussion

Bu taslakta Ahmet'le ayrı bir soru-cevap turu yapılmadı. Sorular, tasarım sürecinde zaten sorulmuş ve cevaplanmış
olanlardır; her cevabın kaynağı yanında yazılıdır. Cevabı olmayanlar "Karar bekliyor" ile işaretlidir ve Claude'un
önerisi yanındadır (Ahmet'in 24.11 kuralı: "en iyisine kendin karar ver; kararımın gerçekten gerektiği yerde sor").

### First Round Questions

**Q1:** Zincirin blokları ayrı programlar mı olsun, tek program mı?
**Answer:** Tek program; algılayıcı onun alt süreci, kare paylaşılan bellekle geçer. (Kaynak: `kararlar.md` K1,
tasarım belgesi 2.2 "Neden tek bir Vision zinciri?"; p1 prototipi bu düzenle simde çalıştı. Tasarım belgesi Ahmet ve
Hüseyin'in onayını bekliyor.)

**Q2:** Simde ve Pi'de aynı kod mu, fark nerede?
**Answer:** Aynı kod; fark yalnız profil (`sim` | `pi`): kare kaynağı, algılayıcı türü, bağlantı adresi, saat.
(Kaynak: `standards/python/companion.md` "fark sadece konfigürasyonda", tasarım 2.3.)

**Q3:** İlk iş ne olsun?
**Answer:** "Önce kusursuz kutu + Ortatepe'nin yönüyle sim-yon'un sonucunu tekrar etmeli; sonra OpenCV ve Ultralytics
algılayıcıları, seçici, gönderici, yükleyici." (Kaynak: tasarım 11, sıra Ahmet'le 24.11'de kararlaştırıldı, K9.)

**Q4:** Pikselden yön için yeni kod yazılsın mı?
**Answer:** Hayır; Ortatepe'nin m10 işlevi kullanılır (`vision/gorus_dogrultusu.py:pikselden_govde_dogrultusu`,
`config/kamera/sitl.yaml`). "Yeni kod yazılmaz; onun işlevi zincire takılır." (Kaynak: tasarım 5.1, K3; a2 doğruladı:
gerçek orta noktayla 0,001–0,002°.)

**Q5:** PX4'e hangi mesaj gider?
**Answer:** Yusuf Kurt'un m15 modunun beklediği `AF_LOS` (`DEBUG_FLOAT_ARRAY`), `sim-yon` ile aynı biçim.
(Kaynak: m06 spec §9, Kurt'un `AutoFollowGuidance.hpp`.) Kalıcı olup olmadığı **Karar bekliyor (H12, m05)**.

**Q6:** Yeni bir blok dronu uçurmadan denenebilsin mi?
**Answer:** Evet: gölge kipi; zincir göndermez, yalnız durum ve kayıt üretir, dronu `sim-yon` uçurur. (Kaynak: tasarım
3.3, K1.)

**Q7:** Yanlış dosya takılırsa ne olur?
**Answer:** Önce ayrı süreçte sınanır; geçmezse kırmızı "HATA: neden", eski blok sürer, dron etkilenmez. Çalışırken
hata: o kare "hedef yok"; 1 s art arda hata: gönderim kesilir. (Kaynak: tasarım 3.1 şekli ve 3.5.)

**Q8:** Arayüz zincirle nasıl konuşur?
**Answer:** Arayüz yalnız önyüzdür, blok kodunu içine almaz (K1). Zincir kare başına durum JSON'unu UDP 5610'a yayınlar
(önceki simden alındı, tasarım Ek). Ayarları canlı değiştirmek için yol tasarımda yazmıyor: **Karar bekliyor (H15)**;
Claude'un önerisi: aynı biçimde yerel UDP JSON istek/cevap, port 5611, ve terminal için `vision-ayar` komutu.

**Q9:** Zincir nasıl başlatılır?
**Answer:** Kısa komutla. Koordinatörün 24.11 düzeltmesi (Ahmet'in kuralı): "Vision zincirinin başlatma komutu da kısa
olmalı; uzun bayrak dizileri yerine varsayılanlar ya da bir tarif dosyası düşün." Öneri: `vision-zinciri <tarif adı>`
(tarifler git'te), canlı ayar `vision-ayar <ad> <değer>`.

**Q10:** Zincir ne kaydeder?
**Answer:** Kendi `algilama.csv` ve `af_los.csv`'sini (gönderici kendi kaydını yazar, çünkü `debug_array` SITL'in ULog
profilinde yok), tarifin kopyasını (blok adları + sha256 + Vision commit'i) ve olaylarını. Deneme klasörünü ve özeti 4.
adım (m17) kurar. (Kaynak: K5, tasarım 7.1 ve 7.3 "ULog'daki iki tuzak", k1 raporu §9.)

**Q11:** Gerçek uçuşta blok değiştirilebilir mi?
**Answer:** Motorlar çalışırken hayır; pilot her an RC ile devralır. (Kaynak: tasarım 3.5.)

**Q12:** Kod nereye girer?
**Answer:** Vision `src/vision/` (tasarım 10.1). Vision'a yazmak: Ahmet "evet, Hüseyin H3'e onay verince" (tasarım
10.4). **Karar bekliyor (H3).**

**Q13:** Kapsam dışında ne kalır?
**Answer:** Model algılayıcıları ve "Model yükle" (m08), kilitli seçici ve hedef kaybı toleransı (m11), Hailo (m07,
m23), arayüz (m20), görüntü aktarımı (m24), deneme klasörü / video / özet / karşılaştırma (4. adım, m17), PX4 kodu
(m15). (Kaynak: tasarım 10.1, `karar.md`.)

### Existing Code to Reference

**Similar Features Identified:**
- Feature: p1 Vision zinciri prototipi - Path: `Follow/3_m06_Simulasyon/Bloklar_Arastirmasi/p1_prototip/` (`zincir.py`:
  kare kaynağı, sim saati, gönderici, kayıt, durum JSON; `bloklar.py`: `Kutu`, `kutu_denetle`, `yon_denetle`, blok
  dosyası denemesi; `algilayici.py`: alt süreç ve paylaşılan bellek; `tarifler/*.yaml`)
- Feature: Ortatepe'nin m10'u - Path: Vision `origin/ozellik/m10-piksel-body-frame` (`91cf65a`): `src/vision/gorus_dogrultusu.py`,
  `src/vision/kamera_modeli.py`, `config/kamera/sitl.yaml`, `config/kamera/pi.yaml`
- Feature: `sim-yon` - Path: Autopilot `tez/sim/yon_paylas.py` (AF_LOS'un biçimi, yaşın sim saatiyle hesabı, saate
  yalnız dünya açıkken abone olma kuralı, `--gecikme` / `--her`)
- Feature: Kurt'un alıcı denetimi - Path: Autopilot `origin/ozellik/m15-takip-kodu:src/modules/auto_follow/AutoFollowGuidance.cpp`
  (`check_input`: ad, sonluluk, birim uzunluk, sıra, yaş, hedef bayrağı; `keep_previous_seq`)
- Feature: Kurt'un test göndericisi - Path: `origin/ozellik/m15-takip-kodu:tez/sitl/af_los_gonder.py`
- Components to potentially reuse: p1'in `Kutu`, `HedefTakibi` (m11'de), `kutu_denetle`, `yon_denetle`, `dene`
- Backend logic to reference: `sim_ortak.seen_by_camera` (yalnız başvuru; Vision onu içe aktarmaz, kural 7)

### Follow-up Questions

**Follow-up 1:** Kusursuz kutu nereden gelecek? Bugün simde onu yayınlayan bir şey yok.
**Answer:** Claude'un incelemesi: a1 §4.6 "kusursuz kutu Vision'a dosya olarak değil, mesaj olarak gelir (gz konusu)".
m06'ya (Autopilot, Ahmet'in dalı) her kamera karesinde `seen_by_camera` sonucunu yayınlayan küçük bir betik gerekir
(öneri `sim-kutu`). **Karar bekliyor (A1, Ahmet).**

**Follow-up 2:** m10 henüz main'de değil; zincir ona bağlı.
**Answer:** **Karar bekliyor (H14, Hüseyin + Ortatepe).** Öneri: m10 önce main'e; olmazsa m12 dalı m10'un ucundan açılır.

**Follow-up 3:** "Art arda 30 kare (1 sn) hata" kuralı kare hızı düşükken 1 s etmez (algılayıcıyla ~11 kare/s).
**Answer:** Claude'un kararı: kural süreyle yazılır, "1 s boyunca art arda hata".

**Follow-up 4:** Kutu köşelerinin piksel kuralı m10'unkiyle aynı mı?
**Answer:** Claude'un incelemesi: simin `pixel()`'i "u sol kenardan" ölçer ve `cx = 1152 = W/2` kullanır; m10 "tam sayı =
piksel merkezi" der ama aynı `cx = 1152`'yi kullanır ve aradaki yarım pikseli (~0,016°) bilerek ihmal eder (m10
spec "Varsayımlar"). Zincir aynı kuralı korur; kutu en az 1 px en ve boyda olmalı ki ortası m10'un geçerli aralığında
(−0,5 … W − 0,5) kalsın.

## Visual Assets

### Files Provided:
- `01-uc-katman-bloklar.png`: tasarım belgesi 2.2. Üç katman: süreç yuvaları (yön kaynağı 14540: sim-yon | Vision
  zinciri | Kurt'un test göndericisi; konum kaynağı 14030), Vision zincirinin altı bloğu (kare kaynağı, algılayıcı, hedef
  seçici, pikselden yön, bozucu, gönderici) ve seçenekleri, PX4 modları (AUTO FOLLOW, Follow Target, Hold).
- `02-blok-takma-akisi.png`: tasarım 3.1. Dosya seç → ayrı süreçte sına (dosya açılıyor mu, işlev var mı, deneme
  karesinde çıktı doğru mu, süre sınırlı) → geçti: kare sınırında yeni bloğa geç, tarife ve kayda yazılır (ad + sha256);
  geçmedi: "HATA: neden", eski blok sürer.
- `03-golge-kipi.png`: tasarım 3.3. Sim-yon uçurur; Vision zinciri gölgede göndermez, yalnız kaydeder; iki yön aynı
  saatte aynı kayıtta karşılaştırılır; tek tıkla etkin.

### Visual Insights:
- Zincirin altı bloğu ve hangilerinin gerçek uçuşta değiştiği (kare kaynağı, algılayıcı) şemada açık.
- Takma akışı ve gölge kipi davranış şemasıdır; ekran tasarımı değildir (ekran m20).
- Fidelity level: tasarım şeması (düşük ayrıntı; davranış ve sınırlar için bağlayıcı, görünüş için değil).

## Requirements Summary

### Functional Requirements
- Tek program `vision-zinciri <tarif>`; tarif (YAML) blokları ve ayarları seçer; profil (`sim` | `pi`) ortam değerlerini
  verir; komut satırı yalnız `--etkin`, `--profil`, `--kayit` ile tarifi ezer.
- Blok sözleşmeleri: kare, kutu, algılayıcı, hedef seçici, pikselden yön, gönderici (Varsayımlar).
- Kare kaynakları: Gazebo kamerası (sim), picamera2 (Pi), kayıtlı video; yalnız en yeni kare işlenir.
- Kusursuz kutu algılayıcısı (yalnız sim): simin yayınladığı gerçek kutu.
- Pikselden yön: m10 işlevi (yerleşik) ya da kullanıcının `.py` dosyası.
- Basit hedef seçici (en güvenli kutu, kilitsiz; m11 gelene kadar varsayılan) ya da kullanıcının `.py` dosyası.
- Bozucu (yalnız sim): gecikme [ms], her N karede bir.
- AF_LOS gönderici: gönderim öncesi denetim, gölge/etkin kip, tek gönderici kuralı.
- Durum JSON (UDP 5610) ve canlı ayar kanalı (UDP 5611, `vision-ayar`).
- Blok dosyalarının ayrı süreçte sınanması; güvenlik kuralları (1 s hata, gerçek uçuşta arm'lıyken takas yok).
- Kayıt: `tarif.yaml` kopyası, `algilama.csv`, `af_los.csv`, `olaylar.txt`.

### Reusability Opportunities
- p1 prototipinin kodu (yeniden yazılmadan, Vision standartlarına uydurularak taşınır: satır 100, tip ipuçları, ruff
  kuralları `E,F,W,I,B,UP,N,ANN`).
- m10'un `kamera_modeli_yukle`, `bbox_merkezi`, `pikselden_govde_dogrultusu` işlevleri ve YAML yükleme üslubu
  (bilinmeyen anahtarı reddetmek, alan adıyla `ValueError`).
- `yon_paylas.py`'nin gönderici kuralları (biçim, saat, `--gecikme`, `--her`).

### Scope Boundaries
**In Scope:**
- Zincir programı, tarif ve profiller, sözleşmeler, kare kaynakları, kusursuz kutu, m10 yön bloğu, basit seçici,
  bozucu, gönderici, gölge/etkin, durum ve ayar kanalı, blok dosyaları, kayıt CSV'leri; testler ve simde doğrulama.

**Out of Scope:**
- OpenCV / Ultralytics / Hailo algılayıcıları ve "Model yükle" (m08, m07, m23).
- Kilitli hedef seçici, 0,3 s tolerans, kilit bırakma (m11).
- Arayüz, yön kaynağının süreç düzeyinde takası (sim-yon'u durdurup zinciri başlatmak) (m20).
- Deneme klasörü, kamera videosu, Gazebo kaydı, özet ve karşılaştırma (4. adım, m17).
- Simde kusursuz kutu yayıncısı (m06, Autopilot; bu spec'in bağımlılığı).
- PX4 tarafı (m15), ICD ve eksen tanımları (m03–m05), tutum telafisi.
- Pi'de gerçek koşu (m23 bench).

### Technical Considerations
- Python 3.12 (laptop) ve 3.13 (Pi); `ruff` hedefi `py312`; yeni pip paketi yok (NumPy, OpenCV, PyYAML, pymavlink
  zaten sabit). Gazebo Python bağları ve picamera2 apt'den, `--system-site-packages` venv ile; yalnız kendi kaynak
  modüllerinde ve gerektiğinde içe aktarılır (CI'da yoklar).
- Kural 7: `src/` Autopilot'a ve çatıya başvurmaz; simin adları ve kamera değerleri `sim` profilinde değer olarak durur.
- Kural 9: model, video, kayıt repoya girmez; kayıtlar `~/auto_follow_kayitlar/` altında.
- Kurt'un alıcısı sıra numarasının geri gitmesini reddeder ve eski sırayı yalnız 0,5 s sessizlikten sonra unutur:
  aynı anda tek gönderici.
- p1'in ön ölçümü (24.11, `olcumler.md` henüz yok): modelli zincir simi 0,88–0,90'a yavaşlatıyor, zincirsiz 0,986;
  kusursuz kutuda model olmadığı için etkisi küçük beklenir, ölçülür.

## Ek: Açık bloklar (K12, 28.11.2026)

### Ahmet'in istekleri (aynen ya da özetle; kaynakları)

- 27.11 eleştirisi (tasarım belgesi §1): "sim-yon tek başına; nasıl çalıştığını, mimarisini, değiştirmek istediğim
  şeyin ne olduğunu, nerede olduğunu göremem; içini göremediğim, geliştiremediğim kapalı bir kutu." "Bu dediğim
  projedeki diğer şeyler için de geçerli."
- Hüseyin, 23.11: "mimarideki, döngüdeki her kısmı bir blok olarak düşün, istersen arayüzde bile."
- 28.11 ~02:05 (`kararlar.md` K12): tasarım belgesi "m06 Açık Bloklar" (depo dışında) onaylandı; A1–A6 "önerilenlerle
  onay". Yapım önce deney dallarında, asıl dallara yalnız onaydan sonra (bugünkü düzen).
- 28.11 ~02:05 (`kararlar.md` K13, terimler tablosu `terimler_2811.md`): alanda yerleşmiş İngilizce terim Türkçesinden
  açıksa İngilizce: ground truth (doğru cevap), shadow / active mode (gölge / etkin kip), confidence (güven), pipeline
  (akış şeridi), metrikler (karne), preset (hazır ayar), slot (yuva), RTF, IoU, FPS; "Bozucu" → "Gecikme / gürültü".
  Var olan kod, dosya ve komut adları değişmez; durum mesajı sürüm 2'nin yeni alanları İngilizce.

### Tasarımın bu spec'e düşen kısmı (yapım sırası 1–2, tasarım §7.1–7.2)

- **Sabit sıralı pipeline:** 8 slot (Kamera → İnsanı bul → Hedefi seç → Pikselden yön → Gecikme / gürültü → PX4'e gönder
  → Takip modu → Dron); ilk 6'sı Vision zincirinin içi (bu spec). Serbest düğüm editörü yok (tasarım §4.1).
- **Durum mesajı sürüm 2** (UDP 5610): sürüm 1'in alanları aynen; üstüne slot başına seçenek, durum, hız, giren ve çıkan
  özeti, ayarlar, metrikler. Zincir resim yollamaz: arayüz kendi karesine çizer, eşleme `t_kare` + `kare_no` ile
  (tasarım §5.1, §5.2). Paket ≤ 8 KB.
- **Blok kataloğu:** slot başına küçük bir YAML (`config/bloklar/`): ad, ne yapar, giren / çıkan türü, seçenekler, ayarların
  sınırları, metriklerin formülü, kodun yeri, sahibi. Ortatepe'nin bloğunun kartı bizim dosyamızda; onun dosyasına satır
  eklenmez (tasarım §5.3, H26). Bir test kartların kodla aynı kaldığını denetler.
- **Blok dosyasının başlık satırları:** `YAZAN`, `NE_YAPAR`, `AYARLAR` (isteğe bağlı), dosya çalıştırılmadan okunur;
  `AYARLAR` işleve `ayarlar=` olarak verilir (tasarım §4.8).
- **Canlı metrikler (son 30 s):** Kamera, İnsanı bul, Hedefi seç, Pikselden yön, Gecikme / gürültü, PX4'e gönder
  (tasarım §2.1 tablosu); ground truth simde `sim_kutu_paylas`'ın konusundan; ground truth yokken (gerçek uçuş)
  "ground truth yok", yalnız ölçüler.
- **"Simin gerçek yönü" seçeneği** (Pikselden yön slotu): m06'nın yayınlayacağı gerçek yönü okur; m06 henüz yayınlamıyor:
  sözleşme bu spec'te ("Varsayımlar") ve Follow'da `sozlesme_gercek_yon.md`; değer gelmiyorsa seçenek "veri yok" der.
- **Preset = tarif:** tasarımın "hazır ayar"ı (preset) m12'nin `config/tarifler/` tarifidir; ground truth preset'i ve
  öbür preset'ler yapım sırasının 3. adımı (bu ekin dışında).

### Claude'un kararları (Ahmet'in "kendin karar ver"i; gerekçeleri `spec.md` §11–§16'da)

- Slot kimlikleri tarifin bölüm adları: `kare_kaynagi`, `algilayici`, `hedef_secici`, `pikselden_yon`, `bozucu`,
  `gonderici` (tasarımın öneri adları `kamera`, `insani_bul` ... yerine): tarifte, durumda, katalogda ve `blok` isteğinde
  tek ad; arayüzün gösterdiği Türkçe ad kataloğun `name`'i.
- Durum mesajı ve katalogun yeni anahtarları İngilizce (K13); Türkçe olan yalnız insanın okuduğu metinler.
- Gerçek yönün sözleşmesi: `sim_kutu_paylas`'ın `Float_V`'sine 3 değer eklenir (ayrı konu yok); gerekçe `spec.md` §16.
- Yeni görev grupları 7'den başlar: 6. grup (m12'nin simde doğrulaması) başka belgelerde "GG6" diye anılıyor, adı
  değişmesin; uygulama sırasında 7–11 GG6'dan önce yapılabilir.

## Ek: Preset'ler ve ground truth preset'inin sınaması (K12, yapım sırası 3; 28.11.2026)

### İstek (koordinatörün görevi `Bloklar_Arastirmasi/ps_gorev.md`; tasarım §1.1, §4.7, §5.7)

- Bugünkü `sim_yon_paylas` ayrı bir program olmaktan çıkıp aynı blokların bir **preset**'i olur: "ground truth
  preset'i", dosya adı `kusursuz`. Tasarımın en önemli kabul ölçütü: "kusursuz = sim_yon_paylas: aynı rota, iki yol:
  yön farkı < 0,01°, aynı 'hedef var/yok'" (§5.7). Bu **ölçülerek** kanıtlanır.
- Preset listesi (tasarım §4.7): `kusursuz` (ground truth kutusu + en yüksek confidence'lı kutu + `sim_gercek_yon` +
  gecikme / gürültü kapalı + AF_LOS), `kusursuz_gecikmeli` (aynısı + 130 ms, her 3 karede: g1'in ölçütü), m8'in
  `coco_onnx`, `v01_onnx`, `v02_onnx`'i ve Ortatepe'nin m10'unu tek başına denemek için ground truth kutusu + m10 yönü
  (adı Claude'un kararı).
- Bugünkü `kusursuz.yaml` m10 yönünü kullanıyor: ne yapılacağına karar verilir; ad değişikliği eski komutu bozmaz,
  `vision_zinciri kusursuz` çalışmaya devam eder.
- Preset seçilince "ne değişir" özeti (tasarım r5: hangi slot, şimdi ne, sonra ne, değişikliğin türü).
- Ölçüm: açık döngüde (dron 9 m'de Hold, aynı rota, aynı anda iki yol) kare başına yön farkı, "hedef var / yok"
  eşleşmesi, gecikme farkı; kapalı döngüde (Kurt'un AUTO FOLLOW'u, Ahmet'in ayarı `AF_VEL_MAX` 5, `AF_K_FF` 1,
  `takip_testi`) iki yolun Hold anları, görüntüde %, kayıp geçişi, en büyük eğim, RTF; her biri en az 2 koşu.
- A2 (K12): `sim_yon_paylas` kıyas aracı olarak kalır; ölçüm bunu destekliyor mu, raporda yazılır.

### Claude'un kararları (gerekçeleri `spec.md` §17–§19'da)

- `kusursuz` adı kalır, içi tasarımın ground truth preset'i olur (yön `ortatepe_m10` → `sim_gercek_yon`); eski içerik
  `kusursuz_kutu_m10` adıyla durur.
- Preset'e tek satırlık `aciklama` (arayüzün listesindeki yazı, `vision_zinciri`'nin listesi).
- "Ne değişir" özeti Vision'da bir işlev (`tarif_farki`): kataloğun `swap` türleriyle; arayüz (m20) ve terminal aynı
  sonucu gösterir.
- `follow_target` (tasarım §4.7'nin listesinde) zincirin preset'i değil: yön değil konum (`sim_konum_paylas` + PX4
  Follow Target); m06 / m20'nin işi.

## Ek: Kayıttan oynatma ve Karşılaştır, Vision tarafı (K12, yapım sırası 5; 28.11.2026)

### İstek (koordinatörün görevi `Bloklar_Arastirmasi/ko_gorev.md`; tasarım §4.5, §4.6, §5.4, §5.5)

- Uçulmuş bir denemenin videosu Kamera kutusuna verilir; algılama tarafı uçmadan yeniden çalışır (kayıttan oynatma).
  Girdi k2'nin deneme klasörü (`kamera.mkv`, `kamera_kareler.csv`, `gercek_degerler.csv`, `deneme.yaml`, `olaylar.txt`);
  karenin zamanı kartın `yayin_gecikmesi`ni düşer. İki hız: gerçek zaman hızında ve kare kare (her kare işlenir, sonuç
  her seferinde aynı). Ground truth kayıttan (karenin zamanına en yakın satır): canlıdaki metrikler aynen çalışır.
  Öbür slotlar o denemenin preset'iyle; tek bir slot değiştirilebilir.
- Ayar kanalında (5611) `play`, `pause`, `seek <kare_no|t>`, hız seçimi; durum mesajında oynatmanın konumu. PX4'e gönder
  oynatmada hiçbir şey göndermez (testle kanıtlanır); Takip modu ve Dron "o uçuşun kaydı" (arayüz `px4.ulg`'den okur).
- `compare <slot> <A> <B>` (kayıttan, varsayılan): kayıt üstünde kare kare önce A sonra B; kare başına CSV, metrikler
  (bulma oranı, yanlış alarm, IoU, yön hatası; bölüm bölüm), "B'nin kaçırıp A'nın bulduğu kareler" listesi; m8'in
  `cevrimdisi.sh` mantığı, m8'in 411 karelik karşılaştırmasıyla aynı sayılar. İlerleme durumda.
- Canlı shadow karşılaştırması: Hedefi seç, Pikselden yön, Gecikme / gürültü için B aynı girdiyle her karede; fark
  durumda. İnsanı bul'un canlı B'si isteğe bağlı ("sonra").
- Ana oturumun ek isteği (28.11): `sim_kayit` Vision'ın durumunu 5614'ten dinliyor; `sim` profiline ikinci durum adresi.

### Claude'un kararları (gerekçeleri `spec.md` §20–§26'da)

- Yeni kaynak türü `kayittan` (bir deneme klasörü); komut satırında `vision_zinciri <deneme klasörü>` (+ `--hiz`,
  `--yuva`, `--duraklat`), `--etkin` yok.
- Kayıttaki ground truth simin kutu konusunun yerine aynı arayüzle (kusursuz kutu, `sim_gercek_yon`, metrikler, shadow
  karşılaştırması değişmeden).
- Preset sırası: kartın tarifi → kartın `yuvalar`'ı → `sim_yon_paylas` ise `kusursuz` (+ gecikme / her) → `kusursuz`.
- İstek adları bt'ninki (`play`, `pause`, `seek`, `compare`) ve hız için `speed`; `vision_ayar` sözcükleri Türkçe.
- Karşılaştır ayrı bir süreçte (`vision_karsilastir`); metrik formülleri p1 / m8'inkiyle aynı, Vision'da
  (`kayit_metrikleri.py`); "görünürken hedef yok" zincirin `yok` kararını sayar (p1'in betiği saymıyordu).
- Durum sürüm 2 kalır; `oynatma` ve `karsilastirma` yalnız gerektiğinde bulunan alanlar.
- Kayıttan oynatma durumu yalnız ilk adrese (arayüz) yollar; 5614'teki `sim_kayit` canlı denemenin kartını yazar.
