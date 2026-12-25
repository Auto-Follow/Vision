# Specification: m12 — Vision zinciri ve AF_LOS gönderici

Yol haritası maddesi: **m12**. Dal `ozellik/m12-vision-zinciri`, PR `[M12] Vision zinciri ve AF_LOS gönderici`.
Kaynaklar: `planning/requirements.md` (bu spec onunla çelişirse o geçerlidir), `planning/karar.md` (kapsam kararı; m08 ve
m11 ile ilişki). Modül, dosya ve komut adları **öneridir**; işi yapan kişi değiştirebilir, değiştirirse `tasks.md`'ye
yazar (ekip kuralı: adları işi yapan belirler).

> Kayıt, rota ve blok klasörlerinin, preset'lerin ve `govde_dogrultusu` seçeneğinin adları 23.12.2026'da değişti; bu
> belgede yeni adlar yazılıdır. Eski adlar okunmaya devam eder: `2026-12-15-m20-adlandirma-duzeni`.

## Goal

Laptop'ta (sim) ve Raspberry Pi 5'te (gerçek uçuş) aynı kodla çalışan, bloklardan oluşan tek bir program kurmak:
kare → algılama → hedef seçimi → pikselden yön → `AF_LOS`. İlk olarak simin ground truth kutusu ve Yusuf Ortatepe'nin m10
yönüyle `sim-yon`'un sonucunu tekrar etmek, sonra `sim-yon`'un yerine Yusuf Kurt'un AUTO FOLLOW modunu beslemek ve
PX4'e ulaşan mesajların frekansını ve gecikmesini ölçmek (m12'nin doğrulaması).

## User Stories

- Ahmet olarak, `sim-yon`'u durdurup yerine Vision zincirini tek kısa komutla başlatmak ve simi kullanmaya devam etmek
  istiyorum; böylece Ortatepe'nin kodunun dronu gerçekten uçurduğunu görebileyim.
- Yusuf Ortatepe olarak, kendi `.py` dosyamı (algılayıcı, seçici ya da pikselden yön) zincire takıp önce dronu
  etkilemeden (gölge kipi) denemek istiyorum; böylece kodumun hatasını simin doğru cevabıyla aynı kayıtta görebileyim.
- Yusuf Kurt olarak, Pi'nin göndereceği `AF_LOS`'u simde gerçek görüntü zincirinden almak istiyorum; böylece modumu
  gecikmeli ve kusurlu yönle de sınayabileyim.

## Specific Requirements

**1. Program ve kısa komutlar**
- Tek program, iki giriş noktası (`pyproject.toml` `[project.scripts]`; `pip install -e . --no-deps` ile `.venv/bin/`):
  `vision_zinciri` (çalıştırır) ve `vision_ayar` (çalışan zincirin ayarını canlı değiştirir, gereksinim 8).
- `vision_zinciri <tarif>`: `<tarif>` git'teki bir tarifin adı (`config/tarifler/<ad>.yaml`) ya da bir YAML yolu.
  Argümansız: tariflerin listesini ve tek satırlık kullanımı Türkçe yazar, 0 ile çıkar. Bilinmeyen ad: Türkçe hata, 2.
- Komut satırı tarifi yalnız üç yerde ezer: `--etkin` (kip), `--profil sim|pi`, `--kayit <klasör>`. Başka bayrak yok;
  her şey tarifte. Öncelik: komut satırı > tarif > profil.
- Terminalde saniyede bir Türkçe durum satırı: sim saati, işlenen kare/s, algılama süresi, kutu sayısı, "hedef var /
  YOK", yönün açıları (sağ/sol, aşağı), yaş [ms], atlanan kare, kip ("gölge" / gönderilen sayısı).
- Ctrl+C ve `kill -TERM` düzgün durdurur: kayıtlar kapanır, alt süreç 5 s içinde durur (sonra öldürülür), paylaşılan
  bellek bırakılır; ikinci Ctrl+C kapanışı bozmaz. Kapanışta tek satırlık Türkçe özet.
- Hata ve uyarılar Türkçe; yakalanan istisnalar `logging` ile; boş `except:` yok (standart error-handling).
- Kodda `if simulation:` dalı yok: profil farkları değer ve kaynak adıdır (bir ad → sınıf tablosu).

**2. Deneme tarifi ve profiller**
- Tarif YAML (`yaml.safe_load`); bilinmeyen anahtar ve yanlış tür alan adıyla `ValueError` (m10'un yükleyici üslubu).
  Alanlar: `ad`, `profil`, `kip` (`golge` | `etkin`), `kare_kaynagi`, `algilayici`, `hedef_secici`, `pikselden_yon`,
  `bozucu` (`gecikme_ms`, `her`), `gonderici` (`en_eski_s`); `durum`, `komut`, `kayit` profilden gelir, tarif ezebilir.
- Tasarımın deneme tarifiyle uyum: dosyanın kökünde `vision_zinciri:` varsa zincir yalnız o bölümü okur ve kökteki
  `golge_kipi`'ni kipe çevirir (tasarım 3.2; deneme tarifinin geri kalanı 4. adımın ve m20'nin).
- Git'teki tarifler hep `kip: golge` ile gelir; etkin kip bilinçli bir adımdır (`--etkin` ya da `vision_ayar kip etkin`).
  Bu spec'te tek tarif: `ground_truth` (sim, ground_truth kutu, basit seçici, m10 yönü).
- Profiller `config/profil/sim.yaml` ve `config/profil/pi.yaml`: kare kaynağı türü ve değerleri (simde dünya `duz_alan`,
  dron `x500_kamera_35_0`, görüntü / `camera_info` / saat / ground truth kutusu topic'lerinin adları), kamera profili (m10'un
  `config/kamera/sitl.yaml` / `pi.yaml`), MAVLink bağlantısı, saat türü (`sim` | `monotonic`), izinli algılayıcı
  türleri, bozucuya izin, takas kilidi (`yok` | `arm`), gölgede dinleme, durum ve komut adresleri, kayıt klasörü.
- Göreli yollar Vision deposunun köküne göredir (kod kendi deposunun `config/` klasörünü bulur, deponun dışına çıkmaz:
  kural 7); `~` açılır. Model dosyaları depo dışındadır (kural 9).

**3. Blok sözleşmeleri** (eksen ve birimler "Varsayımlar"da)
- `Kare`: `resim` (Y × G × 3, `uint8`, **RGB**, salt okunur), `t_cekim` [s, kaynağın saati], `kare_no` (artan),
  `atlanan` (bundan önce atılan kare sayısı).
- `Kutu`: `u0, v0, u1, v1` [px, tam çözünürlük, sol üst köşe orijin, u sağa v aşağı], `guven` [0..1]; 0 ≤ u0, u1 − u0 ≥ 1,
  u1 ≤ G (v için de aynı); sonlu sayılar. Denetimi geçmeyen kutu o karede hata sayılır.
- Algılayıcı: `algila(kare) → list[Kutu]` (güvene göre azalan); `kare_gerekli` bayrağı (ground_truth kutu `False`: piksel
  kopyalanmaz); adı `dosya@sha256'nın ilk 12'si`.
- Hedef seçici: `sec(kutular, onceki) → Kutu | None` (None: bu karede hedef yok).
- Pikselden yön: `yon(kutu) → (x, y, z) | None`; girdi kutunun ortası; çıktı gövde FRD birim vektör (sonlu,
  |n − 1| < 1e-3, sonra normalize); None: çözüm yok, bu kare bir şey söylemez.
- Kullanıcı dosyaları düz Python türleriyle konuşur (Ortatepe'nin işini kolaylaştırmak için): `algila(resim) →
  [(u0, v0, u1, v1, guven), ...]`, `sec(kutular, onceki) → kutu | None` (kutu = 5'li demet),
  `piksel_to_yon(u, v, kamera: dict) → (x, y, z)`.
- Sözleşme türleri tek modülde (`vision/zincir/sozlesmeler.py`, öneri); m08 ve m11 aynı modülü kullanır.

**4. Kare kaynakları**
- `gz` (sim): görüntü konusuna ham abone olur, yalnız en yeni kareyi tutar (eskiler atılır ve sayılır), kareyi yalnız
  algılayıcı pikselleri istiyorsa çözer; `t_cekim` = görüntü başlığındaki sim saati; biçim `RGB_INT8` değilse kare
  atlanır ve sayılır. `gz.transport13` yalnız bu modülde ve yalnız bu kaynak seçilince içe aktarılır.
- Açılışta `camera_info` ↔ kamera profili denetimi (çözünürlük aynı, fx/fy/cx/cy farkı < 0,5 px): sonuç terminalde
  ("AYNI" / "FARKLI") ve durumda; FARKLI iken etkin kipe geçilmez (yanlış profil yanlış yön verir).
- Sim saati `/world/<dünya>/clock`'tan; saate **yalnız dünya yayınlarken** abone olunur, 0,5 s'de bir bakılır (Adım 33
  kuralı: dünya yokken saate abone olan süreç PX4'ün Gazebo'yu açmasını engeller). Saat bilinmeden gönderilmez.
- `picamera2` (Pi): profildeki çözünürlük ve kare hızı; `t_cekim` meta verideki `SensorTimestamp`'ten; kare RGB'ye
  çevrilir (picamera2'nin "RGB888"inin bellekteki sırası Pi'de doğrulanana kadar profilde `renk_sirasi` değeri).
  `picamera2` yalnız bu modülde içe aktarılır. **Pi'de denenmedi; m23'te doğrulanır.**
- `video` (kayıtlı dosya, OpenCV): varsayılan gerçek zaman hızında, aynı "en yeni kare" kuralıyla; `her_kare: true`
  ile hiçbir kareyi atlamadan, algılayıcı yetiştikçe (iki algılayıcıyı aynı karelerde karşılaştırmak için, m08).
  Yanında `kamera_kareler.csv` (4. adımın biçimi) varsa `t_cekim` oradan, yoksa `kare_no / fps`. Testlerde ve yeniden
  oynatmada kullanılır.
- Kaynakların engelleyen okumaları ana döngüyü kilitlemez (geri çağırma ya da ayrı iş parçacığı; companion standardı).

**5. Kusursuz kutu (yalnız sim) ve basit hedef seçici**
- Kusursuz kutu algılayıcısı simin yayınladığı gerçek kutuyu okur (m06'nın `sim-kutu`'su; konu ve biçim
  "Varsayımlar"da): her kamera karesi için, karenin sim saatiyle damgalı tam kutu ve görünen pay.
- Kareyle eşleşme damgayla yapılır; o damganın kutusu 50 ms (duvar saati) içinde gelmezse o kare boş sayılır ("kutu gelmedi"
  sayacı). Kutu görüntüye kırpılır; görünen pay ≥ `gorunen_esigi` (varsayılan 0,5: `sim-yon` kuralı) ise güveni 1,0
  olan tek kutu, değilse boş liste.
- Profilin izinli algılayıcılarında yalnız `sim`'de vardır; `pi` profilinde seçilirse Türkçe hata.
- Basit seçici `en_guvenli`: en güvenli kutu, kilitsiz, toleranssız; kutu yoksa o kare "hedef yok". Bu, `sim-yon`'un
  davranışıdır ve m11 gelene kadar varsayılandır. Kullanıcının `sec` dosyası da takılabilir.

**6. Pikselden yön (m10)**
- Yerleşik blok `govde_dogrultusu`: `kamera_modeli_yukle(<kamera profili>)`, `bbox_merkezi`, `pikselden_govde_dogrultusu`
  (Vision `src/vision/`, m10). Kod kopyalanmaz, yeniden yazılmaz; m10 main'e girmeden bu blok çalışmaz (bağımlılık).
- `pikselden_govde_dogrultusu` `None` dönerse kare bir şey söylemez (sayılır); `ValueError` kare hatasıdır.
- Kullanıcının `piksel_to_yon` dosyası takılabilir; `kamera` sözlüğü profilin değerleridir (`fx, fy, cx, cy,
  genislik, yukseklik, egim_deg`).
- Tutum (attitude) kullanılmaz (m10'un (a) kararı); yön dronun gövdesine bağlıdır, zemine izdüşümü PX4'teki mod yapar.

**7. AF_LOS gönderici, bozucu, gölge/etkin kip**
- Mesaj `sim-yon` ile aynı: MAVLink 2 `DEBUG_FLOAT_ARRAY`, ad `AF_LOS`, `array_id` 0; `data[0..2]` gövde FRD birim yön,
  `data[3]` yaş [ms] = gönderim anı − `t_cekim` (kaynağın saatiyle), `data[4]` sıra (1, 2, 3 …), `data[5]` 1 hedef var /
  0 yok, kalan 52 alan 0; `time_usec` = `t_cekim` [µs]; sistem 1, bileşen 191. `MAVLINK20=1`, pymavlink'ten önce.
- İşlenen kare başına en çok bir mesaj. Hedef yokken son geçerli yön (hiç görülmediyse 1, 0, 0); NaN hiç gönderilmez.
- Gönderim öncesi denetim (iki taraflı doğrulama, standart validation): sonlu, birim uzunluk, `t_cekim` bir öncekinden
  büyük (aynı kare iki kez gitmez), yaş ≤ `en_eski_s` (varsayılan 0,5 s). Geçmeyen gönderilmez, sayılır, seyrek
  loglanır.
- Bozucu (yalnız profil izin verirse; `pi`'de kapalı): `gecikme_ms` mesajı kaynağın saatiyle o kadar geç yollar (yaş
  bunu içerir), `her` N işlenen kareden birini yollar (`sim-yon`'un `--gecikme`, `--her`'i).
- Gölge kipi: AF_LOS gönderilmez, her şey hesaplanır ve kaydedilir (sanal sıra numarasıyla). Simde gölgede MAVLink hiç
  açılmaz (14540'ı `sim-yon` kullanıyor); `pi`'de profil isterse bağlantı yalnız dinlemek (arm durumu) için açılır.
- Gölge → etkin (canlı): bağlantı açılır (port doluysa "14540 kullanımda: sim-yon ya da başka bir gönderici çalışıyor"
  HATA, gölgede kalınır); PX4'ün kalp atışı 5 s içinde beklenir; ilk mesajdan önce 0,6 s susulur (Kurt'un modu eski
  sırayı 0,5 s sessizlikten sonra unutur); sıra 1'den başlar. Etkin → gölge: gönderim durur, bağlantı kapanır.
- PX4'ün kalp atışından `armed` ve "PX4 bağlı" (2 s'den eski kalp atışı = yok) durumda gösterilir. Seri bağlantı
  koparsa (Pi) artan aralıklarla yeniden açılır; program çökmez.

**8. Durum yayını ve canlı ayar kanalı** (m20 arayüzünün kullanacağı yüz; **Karar bekliyor H15**)
- Durum: her işlenen karede, kare yokken saniyede bir, profildeki adres listesine (varsayılan `127.0.0.1:5610`) bir UDP
  JSON. Alanlar: `surum` (1), `t_kare`, `kare_no`, `profil`, `tarif`, `kip`, `bloklar` (ad@sha12), `kutular` (en çok
  20), `secilen`, `yon`, `hedef_var`, `karar` (`gonder` | `yok` | `bekle` | `eski` | `durdu`), `seq`, `yas_ms`,
  `sureler` (`algila_ms`, `sec_ms`, `yon_ms`), `sayaclar`, `ayarlar`, `px4` (`bagli`, `armed`), `kamera` (`ayni`),
  `hata`, `son_olay`; `kayit` (zincirin o an yazdığı klasör); gölge karşılaştırması (aşağıda, Ö2) varken
  `golge_fark_deg`, `golge_ortanca_deg`, `golge_uyari`. Bir paket < 8 KB.
- **Gölge karşılaştırması (Ö2, ana oturumun 27.11 kararı; s2'nin önerisi).** Profilde ground_truth kutu konusu varsa (yalnız
  `sim`) zincir, algılayıcısı ne olursa olsun, o konuyu ayrıca dinler ve her işlenen karede `golge_fark_deg`'i yazar:
  zincirin bu karedeki yönü ile **m10'un** (`govde_dogrultusu`, profilin kamerası) aynı karenin gerçek kutusunun ortasından
  bulduğu yön arasındaki açı [°]. Değer yalnız zincirin bu karede yönü varken, o karenin gerçek kutusu gelmişken ve
  gerçek kutu görüntünün tamamen içindeyken (insanın tamamı görünür; kenarda kırpılan kutunun ortası kayar) vardır; yoksa
  `null`. Konu yoksa (`pi`) üç alan durumda hiç yoktur ("gölge karşılaştırması yok"). K1'in uyarısı zincirin kendi
  işidir: son 10 s'nin (kaynağın saatiyle) değerlerinin ortancası (`golge_ortanca_deg`, en az 10 değerle) `1°`'yi
  (profilde `golge.uyari_deg`) aşınca `golge_uyari: true`, terminalde bir kez sarı "UYARI: ..." satırı ve olay; altına
  inince bir kez "düzeldi" ve olay. Uyarı göndermeyi durdurmaz (K1 "uyarır" der); etkine geçişin cevabına eklenir.
  Kusursuz kutu algılayıcısıyla m10 yönünde fark tanım gereği 0'dır; ölçtüğü şey başka bir algılayıcının ya da yön
  bloğunun hatasıdır (p1: eğimini unutan blok 35°).
- Ayar kanalı: profildeki adreste (varsayılan `127.0.0.1:5611`) UDP JSON istek `{"komut": "<ad>", ...}` (isteğe bağlı
  `no` cevapta aynen döner); cevap isteği gönderen adrese (`{"tamam": bool, "mesaj": "<Türkçe>", "ayarlar": {...}}`).
  İstekler: `durum`; `ayar` (`{"ad": ..., "deger": ...}`; canlı: `gecikme_ms` 0–1000, `her` 1–30, `gorunen_esigi`
  0,05–1,0; m08 `guven`'i ekler); `kip` (`{"kip": "golge" | "etkin"}`); `blok` (`{"blok": "hedef_secici" |
  "pikselden_yon" | "algilayici", "yol": "<.py yolu>" | "yerlesik"}`; m08 `model`'i ekler); `kayit` (aşağıda, Ö1).
- **Kayıt klasörünü değiştirmek (Ö1, ana oturumun 27.11 kararı; s2'nin önerisi).** `{"komut": "kayit", "klasor":
  "<yol>" | null}`: zincir yeniden başlamadan CSV'lerini ve `olaylar.txt`'yi kapatır, yeni klasörde `tarif.yaml` ile
  birlikte yeniden açar (4. adımın deneme klasörü: arayüz kayıt başlarken bunu yollar; etkin kipte yeniden başlamak takibi
  keserdi). `null`: profilin kökünde yeni, tarih adlı klasör (deneme bitince). Kare sınırında yapılır; gönderim ve sıra
  numarası kesilmez. Klasörde zincirin dosyalarından biri varsa ezilmez: ret ve eski klasör sürer. Eski ve yeni klasör
  olaylara yazılır.
- Canlı ayar bir sonraki karede geçerli olur; blok değişimi önce sınanır (gereksinim 9), geçerse kare sınırında takılır,
  cevap sonuç belli olunca gider. Her kabul ve ret sim saatiyle `olaylar.txt`'ye yazılır.
- `vision_ayar` terminal yüzüdür: `vision_ayar` (şu anki ayarlar), `vision_ayar gecikme 80`, `vision_ayar her 2`,
  `vision_ayar gorunen 0.7`, `vision_ayar kip etkin`, `vision_ayar secici <dosya>`, `vision_ayar yon <dosya>`,
  `vision_ayar algilayici <dosya>` (`yerlesik` eskisine döner), `vision_ayar kayit <klasör>` (`varsayilan`: profilin
  kökünde yeni klasör). Cevabı Türkçe yazar; 0 başarı, 1 ret, 2 zincir yok (15 s cevap yok).
- Profilde `takas_kilidi: arm` iken (Pi) PX4 arm'lıyken ya da arm durumu bilinmezken `durum` ve `kip golge` dışındaki
  her istek reddedilir: "Motorlar çalışıyor ya da durum bilinmiyor: değişiklik yapılmaz" (tasarım 3.5).

**9. Kendi blok dosyaları ve güvenlik kuralları**
- `.py` blok önce ayrı bir süreçte, süre sınırıyla (varsayılan 10 s) sınanır: dosya açılıyor mu, beklenen işlev var mı,
  deneme girdisinde (gri kare; iki örnek kutu; kamera ortası ve köşe pikseli) çıktı sözleşmeye uyuyor mu. Geçmezse
  "HATA: <neden>", eski blok sürer; zincir hiç takılmaz (p1: hatalı dosya 0,04 s, sonsuz döngü 3 s'de kapandı).
- Algılayıcı blokları alt süreçte çalışır (paylaşılan bellekte tek kare yeri, yalnız en yeni kare, `nice` +5, SIGINT
  alt süreçte yok sayılır, açılış süre sınırı, gri karede ısınma); seçici ve yön dosyaları ana süreçte. m08'in
  modelleri aynı alt süreç düzenini kullanır.
- Blokların adı ve sha256'sı kayda ve duruma girer. `.py` için kum havuzu yok: yalnız ekibin dosyaları (tasarım 3.5).
- Bir karede algılayıcı, seçici ya da yön hatası: o karede kutu yok, hata sayılır. Hata **1 s boyunca** (kaynağın
  saatiyle) kesintisiz sürerse gönderim durur (`karar: durdu`, durumda HATA, olay); yeniden başlamak için blok
  değiştirilir ya da kip yeniden seçilir. Alt süreç ölürse aynı kural.
- 14540'ta tek gönderici: zincir ikinci bir gönderici başlatmaz, port doluysa etkin kipe geçmez.

**10. Kayıt, ölçüm ve doğrulama**
- Kayıt klasörü: profildeki kök (varsayılan `~/auto-follow-kayitlar/vision/`) + `<YYYY-MM-DD_HH-MM-SS>_<tarif>/`;
  `--kayit` ile 4. adımın deneme klasörü verilebilir; çalışırken ayar kanalının `kayit` isteğiyle değişir (Ö1).
  Dosyalar hiçbir zaman ezilmez (varsa hata ve 1).
- `tarif.yaml`: geçerli tarif (profil değerleri dahil), blokların adı ve tam sha256'sı, Vision commit'i (`git describe
  --always --dirty`; git yoksa "bilinmiyor"), başlangıç saati (duvar ve sim).
- `algilama.csv` (kare başına): `kare_no, t_kare, t_bitti, t_duvar_gelis, t_duvar_bitti, model_ms, atlanan,
  kutu_sayisi, secilen, guven, u_min, v_min, u_max, v_max, kutular, hata`. `af_los.csv` (karar başına): `seq, t_kare,
  t_gonderim, t_duvar_gonderim, los_x, los_y, los_z, yas_ms, hedef, karar, gonderildi, duvar_gecikme_ms, sec_ms,
  yon_ms`. `olaylar.txt`: `<sim saati> vision <olay>` (k1'in biçimi). En geç 1 s'de bir diske yazılır.
- Birim testleri pytest ile, donanımsız, Gazebo'suz, CI'da 3.12 ve 3.13'te; MAVLink paketleme yerel UDP'de gidiş-dönüş
  testiyle (test standardı). Her görev grubu 2–8 test; son grup en çok 10 ek test.
- Simde doğrulama (gölge ve etkin) "Ölçütler" tablosundaki değerleri ölçer; sonuçlar, kullanılan commit'ler (Vision,
  Autopilot) ve sürümler `implementation/sim-dogrulama.md`'ye yazılır. Göz kararı test sayılmaz.

## Açık bloklar (K12, 28.11.2026; tasarım `m06_Acik_Bloklar_Tasarimi.pdf`, yapım sırası 1–2)

Ahmet'in 28.11'de onayladığı "açık bloklar" tasarımının Vision zincirine düşen kısmı. Terimler `kararlar.md` K13'teki
gibi: **slot** (pipeline'daki sabit yer; tasarımda "yuva"), **pipeline** (8 slotun sırası; "akış şeridi"), **metrikler**
("karne"), **ground truth** (simin bildiği gerçek kutu ve yön; "doğru cevap"), **shadow / active mode** (gölge / etkin
kip), **preset** ("hazır ayar"), **confidence** ("güven"). Kod, dosya, komut adları ve sürüm 1'in alanları değişmez
(`golge`, `etkin`, `bozucu.py`, `guven` ...). Yeni JSON / YAML anahtarları İngilizce; insanın okuduğu metinler Türkçe.

**11. Pipeline'ın zincirdeki 6 slotu** (sıra sabit; serbest kablolama yok, tasarım §4.1)

| sıra | slot (kimlik) | Türkçe ad | seçenekler (bugün) | canlı değişen ayarlar |
|---|---|---|---|---|
| 1 | `kare_kaynagi` | Kamera | `gz`, `video`, `picamera2` | — |
| 2 | `algilayici` | İnsanı bul | `kusursuz_kutu` (simin gerçek kutusu), `opencv_onnx`, `ultralytics_pt`, `dosya` | `gorunen_esigi`, `guven` |
| 3 | `hedef_secici` | Hedefi seç | `en_guvenli`, `dosya` | dosyanın `AYARLAR`'ı |
| 4 | `pikselden_yon` | Pikselden yön | `govde_dogrultusu`, `sim_gercek_yon` (yeni, gereksinim 16), `dosya` | dosyanın `AYARLAR`'ı |
| 5 | `bozucu` | Gecikme / gürültü | `gecikme_her` (tek seçenek; `gecikme_ms` 0 ve `her` 1 iken kapalı: girdi olduğu gibi geçer) | `gecikme_ms`, `her` |
| 6 | `gonderici` | PX4'e gönder | `af_los` (UDP 14540 simde, seri hat Pi'de) | kip (shadow / active) |

- Slot kimliği tarifin bölüm adıdır (`config/tarifler/*.yaml`), `blok` isteğinin `blok` alanı da aynı adları kullanır;
  tasarımın öneri adları (`kamera`, `insani_bul` ...) yerine bu seçildi: tarifte, durumda, katalogda ve isteklerde tek ad,
  eşleme tablosu yok. Türkçe ad yalnız katalogda (`name`).
- 7 Takip modu ve 8 Dron slotları PX4 tarafıdır (Kurt'un modu, PX4): kartları Autopilot'un kataloğunda (m06,
  `tez/sim/bloklar/`, öneri), canlı değerleri PX4 köprüsünden (tasarım §5.6). Bu spec onları yalnız sıra numarasıyla anar.

**12. Durum mesajı sürüm 2** (UDP 5610; şema "Varsayımlar"da, **H23**)
- Sürüm 1'in bütün alanları aynı ad, aynı anlam ve aynı değerlerle kalır (`surum` 2 olur). Üstüne `yuvalar` (6 slot, sırayla)
  ve `gercek` (zincirin şu an aldığı ground truth). **Alan adları (Ahmet, 28.11 ~03:08; `terimler_2811.md` "Kod ve veri
  adları"):** dört alan Türkçe: `yuvalar` (slotlar), `metrikler`, `gercek` (ground truth: üstteki `{box, direction}` ve
  slot içindeki bool, kataloğun metrik satırındaki bool da), `ayarlar` (slotun ve kataloğun ayarları, seçeneğin ayar
  listesi de); öbürleri İngilizce (`slot`, `option`, `name`, `status`, `reason`, `hz`, `ms`, `input`, `output`, `box`,
  `direction`, metrik adları, durum değerleri). Durum mesajında ve katalog dosyalarında aynı. Zincir resim yollamaz: arayüz kendi aldığı kareye çizer; eşleme
  sürüm 1'in `t_kare` (karenin sim zamanı) ve `kare_no` alanlarıyla (tasarım §5.2).
- Her işlenen karede ve kare yokken saniyede bir (sürüm 1'deki gibi). Bir paket ≤ 8 KB: en kötü durum (20 kutu, 80 sınıflı
  model, uzun hata metni, 6 slotun hepsi dolu) testle; aşarsa sırayla kutular 5'e, hata 200 harfe, modelin sınıf listesi
  boşa, slotların `input` / `output`'u boşa iner.
- Slotun durumu (`status`): `running` (çalışıyor), `warning` (çalışıyor ama dikkat: son karede hata, kare 1 s'dir gelmiyor,
  kamera değerleri FARKLI), `no_data` (seçenek beklediği veriyi alamıyor: ör. simin gerçek yönü yayınlanmıyor),
  `stopped` (1 s hata kuralıyla gönderim durdu, gereksinim 9), `off` (kapalı: girdi olduğu gibi geçer); `reason` Türkçe.
- Hız (`hz`): slotun son 2 s'deki çıktı sayısı / s (duvar saati). Süre (`ms`): slotun son karedeki süresi.

**13. Blok kataloğu** (`config/bloklar/<slot>.yaml`, 6 dosya; şema "Varsayımlar"da)
- Kartın sabit metinleri koddan ayrı: Türkçe ad, ne yapar (iki cümle, sade Türkçe), giren ve çıkan türü, seçenekler
  (görünen adı, sahibi, yol haritası maddesi, kod yeri, yalnız simde mi), ayarlar ve sınırları (varsayılan, en az, en çok,
  adım, değişince ne olur), metriklerin adı ve hesabı, değişince takasın türü (canlı / yeniden başlar).
- Ortatepe'nin bloğu (`govde_dogrultusu`) kartı `pikselden_yon.yaml`'da; onun dosyalarına satır eklenmez. Kart metni ona
  okutulur (H26). Kurt'un modu PX4 tarafında (m06'nın kataloğu).
- Kataloğu okuyan modül (öneri `vision/zincir/katalog.py`) bilinmeyen anahtarı reddeder (tarif üslubu). Bir test: zincirin
  her slotunun kartı var; karttaki seçenek, ayar ve metrik adları kodla aynı; ayarların sınırları kodun sınırlarıyla aynı
  (kart koddan geri kalmasın, tasarım §5.3).
- Arayüz (m20) katalog dosyalarını kendisi okur; durum mesajı katalogdaki metinleri taşımaz (boyut).

**14. Blok dosyasının başlık satırları** (tasarım §4.8)
- Kendi `.py` blok dosyasında isteğe bağlı üç modül düzeyi satır: `YAZAN = "..."` (kim yazdı), `NE_YAPAR = "..."`
  (bir iki cümle), `AYARLAR = {"<ad>": {"varsayilan": x, "en_az": a, "en_cok": b, "adim": s}, ...}` (yalnız sayılar).
  Dosya **çalıştırılmadan** okunur (`ast`: yalnız düz değerler, `ast.literal_eval`); bozuk satır Türkçe nedenle
  reddedilir, dosya takılmaz. Satırı olmayan dosya bugünkü gibi çalışır.
- `AYARLAR` varsa işlev `ayarlar=` adlı bir sözlükle çağrılır (o anki değerler); ayrı süreçteki sınama da öyle çağırır.
  Canlı değişim: `{"komut": "ayar", "yuva": "<slot>", "ad": "<ad>", "deger": x}` (sınırların dışı Türkçe ret); aynı
  slotta takılı dosya bloğu değişince ayarlar o dosyanın varsayılanlarına döner.
- Durumda dosya bloğunun slotu `file` (`path`, `author`, `what`) ve `ayarlar` (o anki `AYARLAR` değerleri) taşır.
- `ornek_bloklar/` dosyalarına başlık satırları eklenir; birine örnek `AYARLAR`. Ortatepe'nin m10 dosyaları blok dosyası
  değildir, dokunulmaz.

**15. Canlı metrikler** (son 30 s, kaynağın saatiyle; tasarım §2.1)
- Zincir her karenin sonucunu ve ground truth'unu bir pencerede tutar, metrikleri en çok 0,5 s'de bir yeniden hesaplar
  (her paket son hesabı taşır). Formüller m8'in / p1'in çevrimdışı ölçütüyle aynı (`p1_prototip/olcum/degerlendir.py`,
  `m08 implementation/karar-ve-olcum.md`), ki canlı ve kayıttan sayılar karşılaştırılabilsin:
  - **görünür kare:** ground truth'un görünen payı ≥ 0,5; **gerçek kutu:** `sim_kutu_paylas`'ın kutusu resme kırpılmış.
  - Kamera: `fps` (işlenen kare / s), `dropped` (atlanan kare), `latency_ms` (kare zincire geldiğinde sim saati − karenin
    damgası, ortanca), `camera_same` (`camera_info` ↔ kamera profili, gereksinim 4). Ground truth: `camera_info` ve saat.
  - İnsanı bul: `recall` (bulma oranı: görünür karelerde gerçek kutuyla IoU ≥ 0,3 kutusu olanların payı), `false_alarm`
    (gerçek kutuyla IoU < 0,1 olan — insan görünmezken her — kutusu olan karelerin payı), `iou_median` (bulunan karelerde en
    iyi IoU'nun ortancası), `ms_median`, `ms_p95`, `confidence_median` (seçilen kutunun confidence'ı).
  - Hedefi seç: `right_person` (seçilen kutu gerçek kutuyla IoU ≥ 0,3), `target_true` ("hedef var" denen karelerde insan
    gerçekten görünür).
  - Pikselden yön: `err_median_deg`, `err_p95_deg`, `err_max_deg` (takım içinde: hedef var denen karelerde zincirin yönü ile
    gerçek yön arasındaki açı) ve `alone_median_deg`, `alone_p95_deg` (tek başına: aynı slotun bloğu gerçek kutunun
    ortasıyla çağrılır, çıktısı gerçek yönle karşılaştırılır). Gerçek yön gereksinim 16'nın sözleşmesiyle gelir; gelmiyorsa
    bu satırlar `null`, slot `gercek: false` ve `reason` "simin gerçek yönü gelmiyor". (Sürüm 1'in `golge_fark_deg`'i
    — m10'un gerçek kutudan bulduğu yöne göre fark — olduğu gibi kalır.)
  - Gecikme / gürültü: `delay_ms`, `her` (istenen), `age_median_ms`, `age_p95_ms` (ölçülen
    gecikme: AF_LOS `data[3]`, Kurt'un kodunda `INPUT_AGE`), `skipped_share`
    (her N'in attığı pay). Ground truth yok ("—").
  - PX4'e gönder: `msg_hz`, `sent` (gerçekten gönderilen), `shadow` (gölgede sayılan), `refused` (denetimde kalan),
    `old` (eski), `age_median_ms`, `age_p95_ms`. PX4'ün kabul / ret sayaçları zincirde yok (PX4 köprüsü, m06): ground
    truth yok.
- Her slotun metriklerinde `window_s` (30) ve `frames` (pencerede o metriğe giren kare). Ground truth yokken (Pi, ya da
  `sim_kutu_paylas` kapalı) slotun `gercek`'u `false`, ground truth isteyen sayılar `null`; ölçüler (süre, hız,
  confidence, gecikme) kalır.
- Canlı metrik bir izleme aracıdır; resmî sayılar uçuştan sonra `sim_ozet`'ten (k2) ve m8'in çevrimdışı karşılaştırmasından
  çıkar (tasarım §2.1). Aynı formül iki yerde: sim denemesinde ikisi yan yana konur.

**16. "Simin gerçek yönü" seçeneği** (`pikselden_yon: sim_gercek_yon`, yalnız sim; sözleşme "Varsayımlar"da)
- Kutuyu kullanmaz: seçilen kutunun karesinin gerçek yönünü (m06'nın yayınladığı `los_x, los_y, los_z`) verir. Ground
  truth preset'inin (tasarım §1.1 c) ve "tek başına" sınavının yön kaynağı; `sim_yon_paylas`'ın yönüyle aynı hesap.
- Kare, karenin damgasıyla eşlenir (ground truth kutusuyla aynı dinleyici, aynı 50 ms bekleme). Mesajda gerçek yön yoksa (m06
  bugünkü gibi 5 değer yayınlıyorsa) ya da o karenin mesajı gelmediyse kare bir şey söylemez (`karar: bekle`), slotun
  `status`'u `no_data`, `reason` "simin gerçek yönü gelmiyor (sim_kutu_paylas 8 değer yayınlamalı)".
- Profilin izinli yön seçeneklerinde yalnız `sim`'de (konu yoksa Türkçe hata, gereksinim 5'in kuralı).
- Kusursuz kutu ve gölge karşılaştırması mesajın **ilk 5 değerini** okur; 8 değerli mesajda da aynı çalışır (bugün
  "tam 5 değer" isteniyordu: bu spec'le "en az 5").

## Preset'ler ve ground truth preset'inin sınaması (K12, 28.11.2026; tasarım §1.1, §4.7, §5.7; yapım sırası 3)

Kodda preset'in adı **tarif**tir (`config/tarifler/`, `vision_zinciri <tarif>`); insanın okuduğu yazıda **preset**
(K13). Bir preset 6 slotun seçeneklerini ve ayarlarını birden kurar: seçmek = pipeline'ı birden ayarlamak.

**17. Git'teki preset'ler** (herkeste aynı; hepsi shadow mode'da başlar, active mode `--etkin` ya da
`vision_ayar kip etkin`)

| preset | İnsanı bul | Hedefi seç | Pikselden yön | Gecikme / gürültü | ne için |
|---|---|---|---|---|---|
| `ground_truth` | `kusursuz_kutu` (görünen eşiği 0,5) | `en_guvenli` | `sim_gercek_yon` | kapalı (0 ms, her 1) | **ground truth preset'i**: `sim_yon_paylas`'ın yaptığı (tasarım §1.1 a–e) |
| `ground_truth_gecikmeli` | `kusursuz_kutu` (0,5) | `en_guvenli` | `sim_gercek_yon` | 130 ms, her 3 karede | g1'in kapalı döngü ölçütü (`sim_yon_paylas --gecikme 130 --her 3`) |
| `ground_truth_govde_dogrultusu` | `kusursuz_kutu` (0,5) | `en_guvenli` | `govde_dogrultusu` | kapalı | Ortatepe'nin m10'u tek başına: kutu gerçeğin kendisi, yönü m10 bulur (28.11'e dek `ground_truth`'un içeriği) |
| `coco_onnx` | `opencv_onnx` COCO YOLOv8s | `en_guvenli` | `govde_dogrultusu` | kapalı | hazır model, kıyas (m08) |
| `v01_onnx`, `v02_onnx` | `opencv_onnx` Ortatepe'nin v0.1 / v0.2'si | `en_guvenli` | `govde_dogrultusu` | kapalı | ekibin modelleri (m08) |

- Hepsinde Kamera `gz` (sim profili), PX4'e gönder `af_los` (`en_eski_s` 0,5). m8'in öbür preset'leri (`v02_pt`,
  `v03_onnx`, `pi_v02_onnx`) aynı kalır, yalnız `aciklama` alır.
- Model dosyaları depoda değil (kural 9): `~/auto-follow-modeller/` (H9 önerisi); preset yolu yazar.
- `follow_target` (tasarım §4.7'nin listesinde) zincirin preset'i değildir: yön değil konum paylaşılır
  (`sim_konum_paylas` + PX4'ün Follow Target'ı); arayüzün (m20) ve m06'nın işi.
- **Ad kararı (Claude):** `ground_truth` dosyası kalır, içi tasarımın ground truth preset'i olur (yön `govde_dogrultusu` →
  `sim_gercek_yon`); eski içerik `ground_truth_govde_dogrultusu` adıyla durur. Gerekçe: (1) tasarım (§1.1, §4.7, r5) ve görev
  "`ground_truth` = `sim_yon_paylas`" diyor, Ahmet onayladı (K12); (2) eski komut `vision_zinciri ground_truth` aynen çalışır,
  yalnız yön kaynağı ground truth olur: m10'un ground truth kutusundaki küçük farkı (kutunun ortası ≠ insanın ortası;
  vb'nin ölçümünde "tek başına" ortanca 0,04–0,11°) 0,01°'lik eşitlik ölçütünü tek başına bozardı; (3) preset adları
  neyin seçildiğini söyler (`coco_onnx` = algılayıcı): `ground_truth_govde_dogrultusu` = algılayıcı `kusursuz_kutu` + yön
  `govde_dogrultusu`, listede `ground_truth`'un yanında durur. Düşünülüp seçilmeyen: `m10_tek_basina` (hangi kutuyla
  denendiğini söylemez), eski içeriği `ground_truth`'da bırakıp yeni preset'e `ground_truth` demek (onaylı adla çelişir;
  "ground_truth" adlı iki şey kafa karıştırır).
- **Bağımlılık:** `ground_truth` ve `ground_truth_gecikmeli` m06'nın 8 değerli `sim_kutu_paylas`'ını ister (sy,
  `deney/m06-acik-bloklar` `43c06db656`). 5 değerli yayında Pikselden yön `no_data` ve "simin gerçek yönü gelmiyor"
  der, AF_LOS gitmez; seçenek sessizce m10'a **dönmez** (ground truth olmayan bir yön ground truth diye gösterilmez).

**18. Preset'in açıklaması ve "ne değişir" özeti** (tasarım §4.7, r5)
- Her preset'te `aciklama`: tek satır Türkçe (arayüzün preset listesindeki yazı; `vision_zinciri` argümansız
  çağrılınca listede adın yanında). İsteğe bağlı; şemada metin.
- `tarif_farki(simdiki, yeni)` (öneri `vision/zincir/tarif_farki.py`): iki ayar (`ayar_kur`'un sonucu) arasında
  pipeline'ın 6 slotu sırayla; her satır slot, Türkçe adı (katalogdan), şimdi, sonra (seçenek + değişen ayarlar, kısa
  Türkçe metin) ve değişikliğin türü:
  - `ayni`: seçenek ve ayarlar aynı;
  - `canli`: yalnız kataloğun `live` ayarları değişir (ayar kanalıyla, sonraki kareden; ör. gecikme, her N, görünen
    eşiği, confidence);
  - `yeniden_baslar`: seçenek ya da canlı olmayan bir ayar değişir, kataloğun slot `swap`'ı `restart` (blok yeniden
    kurulur; arayüz "~1–2 s yön gelmez" uyarısını verir);
  - `tarif`: ayarın `swap`'ı `recipe` (zincir yeniden başlatılarak; ör. `en_eski_s`).
  Arayüz (m20) bu satırları gösterir; AUTO FOLLOW'dayken uyarı ve "önce Hold" düğmesi m20'nin. Örnek: `ground_truth` →
  `ground_truth_gecikmeli` yalnız Gecikme / gürültü satırı, "kapalı → 130 ms, her 3", `canli`; `ground_truth` → `coco_onnx`
  İnsanı bul ve Pikselden yön `yeniden_baslar`, dördü `ayni`.

**19. Ground truth preset'i = `sim_yon_paylas`** (kabul ölçütü, tasarım §5.7; Claude ölçer, sim yalıtılmış ve
penceresiz, ortak kilitle)
- **Açık döngü:** dron 9 m'de Hold, insan `model_testi` ve `takip_testi`'ni yürür. Aynı anda iki yol: `sim_yon_paylas`
  (PX4'e değil, PX4 gibi davranan bir kaydediciye) ve zincir `ground_truth` (shadow mode, kendi kaydı `af_los.csv` ve durum
  mesajı). Kareler **damgayla** eşlenir (yönle değil): `sim_kutu_paylas`'ın her karenin damgasıyla yayınladığı mesaj
  kare listesidir; `sim_yon_paylas`'ın `time_usec`'i o karenin eşlendiği pozun zamanıdır (karenin damgasından
  0–20 ms önce). Ölçüt: her iki yolun "hedef var" dediği karelerde yön farkı < 0,01°; "hedef var / yok" bütün eşlenen
  karelerde aynı; gecikme farkı ölçülür. Aynısı `ground_truth_gecikmeli` ↔ `--gecikme 130 --her 3` için (hangi karelerin
  gittiği de).
- **Kapalı döngü:** Kurt'un AUTO FOLLOW'u (özgün, `Autopilot-m15-deneme`), `AF_VEL_MAX` 5, `AF_K_FF` 1, `takip_testi`;
  (a) `sim_yon_paylas` gecikmesiz ↔ `ground_truth` active mode, (b) `--gecikme 130 --her 3` ↔ `ground_truth_gecikmeli` active
  mode; her biri en az 2 koşu, her koşu taze sim. İki yolda da aynı süreçler çalışır (yalnız PX4'e hangisinin gittiği
  değişir; makinenin yükü aynı). Ölçüler: Hold anı (rota s), görüntüde %, kayıp geçişi, en büyük eğim, RTF (iç içe,
  `uptime`); g1'in `ozet.py`'si. Beklenen (b): iki yolda da g1'deki gibi ~35. s'de Hold.
- **Farkın beklenen kaynakları** (ölçülür, düzeltilir ya da gerekçelenir): kare eşleme (`sim_yon_paylas` kareyi
  `camera_info`'dan, zincir resmin kendisinden öğrenir; zincir yalnız en yeni kareyi işler), damga (`sim_yon_paylas`'ın
  gecikmesi ve gönderme anı pozun zamanından, zincirinki karenin damgasından sayılır: 0–20 ms), "her N"nin başladığı
  kare (iki program ayrı sayar), kutu mesajının 50 ms içinde gelmemesi (zincirde o kare "hedef yok" olur), nişan
  noktası (ikisi de insanın ortası: ayaklar + boyun yarısı; aynı `seen_by_camera` hesabı).
- Sonuç `implementation/presetler-esitlik-2811.md` ve çalışma arşivinde `Deneme/presetler/rapor.md`. Ölçüm desteklerse A2:
  `sim_yon_paylas` kıyas aracı olarak kalır (g1'in ölçümleri ve Kurt'a giden belge onunla yapıldı).

## Kayıttan oynatma ve Karşılaştır (K12, 28.11.2026; tasarım §4.5, §4.6, §5.4, §5.5; yapım sırası 5)

Uçulmuş bir denemenin videosu Kamera slotuna verilir; algılama tarafı uçmadan, aynı karelerde yeniden çalışır
(**kayıttan oynatma**). Bir slotun iki seçeneği aynı karelerde yan yana konur (**Karşılaştır**; varsayılanı kayıttan,
tasarım A3). Bu bölüm Vision zincirinin payıdır; arayüz (m20: Kayıttan oynat paneli, zaman çizgisi, Karşılaştır
ekranı) bu bölümün istek ve mesaj biçimini kullanır. Terimler K13: ground truth, preset, slot, shadow mode, recall
(bulma oranı), IoU (iki kutunun örtüşmesi, 0–1).

**20. Deneme klasörü ve "kayıttan" kaynağı** (`kare_kaynagi: kayittan`, yalnız sim denemeleri)
- Girdi bir **deneme klasörü** (k2'nin düzeni, m06 `sim_kayit`; `~/auto-follow-kayitlar/denemeler/<tarih>_<saat>_<ad>/`):
  `kamera.mkv` (video), `kamera_kareler.csv` (`kare_no, t_sim, t_duvar, kopya`: videodaki sıra 0'dan, karenin geldiği
  andaki sim saati), `gercek_degerler.csv` (ground truth, ~50 satır/s), `deneme.yaml` (deneme kartı), `olaylar.txt`,
  `px4.ulg`. Zincir klasöre **hiçbir şey yazmaz** (asıllar salt okunur); kendi kaydı profilin kayıt kökünde
  `<tarih>_<saat>_kayittan_<deneme>/` (ya da `--kayit`).
- Karenin zamanı: `t_kare = t_sim − yayin_gecikmesi` (tasarım §5.5). `yayin_gecikmesi` kartın
  `saat.yayin_gecikmesi_ms`'inden (sk, 51e); kartta yoksa (51e'den önceki kartlar) video `kayitlar.video.boyut: yayin`
  ise k2'nin ölçümü 60 ms, öbür video yollarında (`720p`, `1080p`, `tam`: Gazebo'nun kendi damgası) 0; hangisinin
  kullanıldığı durumda ve terminalde yazar. Böylece karenin zamanı `gercek_degerler.csv`, `olaylar.txt` ve `px4.ulg`
  ile aynı eksendedir (simde hepsi sim saati).
- Video kare listesinden (`kamera_kareler.csv`) önce biterse oynatma orada biter ve bunu söyler: durumun
  `oynatma.not`'u ve terminal "video N karede bitti (listede M kare)" (r3 D5).
- `kopya = 1` kareler (videorate'in tekrarı) işlenmez, atlanan sayılır. Videonun boyu kartın kamerasından
  (`sim.kamera`) farklıysa (eski `720p` kayıtları) kare kamera boyuna büyütülür ve bir kez uyarı yazılır: kutular ve
  ground truth hep kameranın tam çözünürlüğündedir. Kamera denetimi (gereksinim 4) kartın `sim.kamera` değerleriyle.
- İki hız (`hiz`):
  - `gercek` (gerçek zaman hızında): videonun saati duvar saatiyle akar; zincir canlıdaki gibi yalnız en yeni kareyi
    işler, yetişemediği kareler atlanır ve sayılır. Kaynağın saati (`simdi`) oynarken `t_kare + geçen duvar süresi`:
    gecikme, Gecikme / gürültü ve yaş canlıdaki gibi davranır.
  - `kare` (kare kare): her kare sırayla, zincir yetiştikçe; hiçbiri atlanmaz. Kaynağın saati karenin kendi zamanında
    durur (duvar saati katılmaz): sonuç her koşuda aynıdır (metrikler ve Karşılaştır için).
- Oynatma durumu: `oynuyor`, `duraklatildi`, `bitti` (son kareden sonra; süreç açık kalır, `seek` ya da `play` ile
  sürer). Komut satırından başlayınca `oynuyor`; `--duraklat` ile ilk karede durur (arayüz böyle açar: önce slot
  değiştirilir, sonra ▶).
- Atlama (`seek`): videoda kare kesin (OpenCV `CAP_PROP_POS_FRAMES`; 3 662 karelik `yayin` videosunda bayt bayt aynı
  kare, ~0,12 s). Atlanan yere gelen ilk kare duraklatılmışken de bir kez işlenir (arayüz o karenin bloklarını gösterir).
  Atlamadan sonra zincir geçmişe bağlı her şeyi sıfırlar: Gecikme / gürültü kuyruğu, shadow göndericinin son karesi,
  canlı metriklerin penceresi, önceki kutu, son geçerli yön (başlangıçtaki gibi 1, 0, 0), hata sayacı, shadow
  karşılaştırmasının penceresi.

**21. Ground truth kayıttan** (`gercek_degerler.csv`)
- Kayıttan oynatmada simin kutu konusunun yerine kayıttaki ground truth okunur (aynı arayüz: ground_truth kutu,
  `sim_gercek_yon`, canlı metrikler ve shadow karşılaştırması (Ö2) değişmeden çalışır). Karenin `t_kare`'sine **en
  yakın satır** (en çok 11 ms uzakta: 50 Hz'lik satırların yarı aralığı + pay; p1'in `degerlendir.py`'si ile aynı):
  `[box_u_min, box_v_min, box_u_max, box_v_max, visible, los_x, los_y, los_z]` (konudaki 8 değerin aynı sırası) ya da
  kutu boşsa `[]` (insanın bir kısmı kameranın arkasında). 11 ms içinde satır yoksa o karenin ground truth'u yoktur.
- Satırın `route` ve `section` sütunları karenin **bölümü**dür (Karşılaştır'ın bölüm bölüm metrikleri, zaman çizgisi).
- Klasörde `gercek_degerler.csv` yoksa (gerçek uçuş, ileride) ground truth yoktur: ground truth isteyen seçenekler
  (`kusursuz_kutu`, `sim_gercek_yon`) Türkçe hatayla reddedilir, metriklerin ground truth satırları `null`.

**22. Zincirin öbür slotları: o denemenin preset'i, tek slot değişebilir**
- Kayıttan oynatma, kayıttaki preset'le açılır (tasarım §4.6 adım 2). Kaynak sırası (ilk bulunan):
  1. kartın `bloklar.vision_zinciri.tarif`'i git'teki bir preset adıysa (ya da var olan bir YAML yolu) o preset;
  2. kartın `bloklar.yuvalar`'ı (sk, 51e; Vision'ın durum mesajından): seçenekler ve ayarları (`kusursuz_kutu` +
     `gorunen_esigi`, `en_guvenli`, `govde_dogrultusu` / `sim_gercek_yon`, `gecikme_ms` / `her`); model dosyası kartın
     `bloklar.vision_zinciri.model.dosya`'sından, yoksa adındaki `dosya@sha12` ile `~/auto-follow-modeller/`'de aranır;
     kartın dosyası o uçuşun sha256'sını (`model.sha256`, yoksa adındaki `@sha12`) taşımıyorsa (uçuştan sonra aynı
     adla yeniden yazılmış) doğru sha'lı dosya model klasöründe adla aranır (r3 D4); bulunamazsa Türkçe hata
     ("`--slot algilayici=<seçenek>` ile seç"); bölüme dosyanın `sha256`'sı yazılır;
  3. kartta Vision zinciri yoksa ve yön kaynağı `sim_yon_paylas` ise (bugünkü denemelerin çoğu) **ground truth
     preset'i** `ground_truth`; `sim_yon_paylas`'ın kararı değiştiren üç argümanı oynatmaya geçer (tasarım §1.1:
     `sim_yon_paylas`'ın yaptığı = `ground_truth`): `--gecikme` / `--her` Gecikme / gürültü'ye, `--gorunen` ("insanın en
     az bu kadarı görüntüdeyse hedef var") İnsanı bul'un `gorunen_esigi`'ne (r3 O3; `--x v` ve `--x=v` biçimi). Biri
     `ground_truth.yaml`'dakinden farklıysa preset bir dosyanın kendisi değildir (kaynak `deneme`) ve `preset_kaynagi`
     farkı söyler ("... sim_yon_paylas'ın argümanlarıyla: görünen eşiği 0,3");
  4. hiçbiri yoksa `ground_truth`.
  Hangisinin seçildiği ve nedeni durumda (`oynatma.preset_kaynagi`) ve terminalde Türkçe.
- **Tek slot değişebilir:** komut satırında `--slot <slot>=<seçenek>` (birden çok kez verilebilir), çalışırken bugünkü
  `blok` ve `model` istekleri. Bir **seçenek** şunlardan biridir (`secenek_coz`): git'teki bir preset'in adı (o preset'in o
  slotunun bölümü alınır: `coco_onnx`, `v02_onnx`, `ground_truth_gecikmeli` ...), slotun yerleşik türü (`kusursuz_kutu`,
  `en_guvenli`, `govde_dogrultusu`, `sim_gercek_yon`), bir dosya (`.py` → `dosya`, `.onnx` → `opencv_onnx`, `.pt` →
  `ultralytics_pt`), Gecikme / gürültü için `kapali`. Kamera ve PX4'e gönder slotları değiştirilemez (Türkçe ret).
- **Bir slot değişince başka bir slot habersiz değişmez** (tasarım §1.1 r7 "tek kutuyu değiştir, gerisi aynı kalır";
  K12; Ahmet'in "kapalı kutu yok" kuralı; ana oturumun 28.11 düzeltmesi: ilk sürümdeki "İnsanı bul değişince yön
  kendiliğinden m10'a geçer" kararı geri alındı). Yalnız istenen slotlar değişir; öbürleri preset'teki gibi kalır.
- **Taban preset** (isteğe bağlı): oynatma ya da karşılaştırma denemenin preset'i yerine açıkça verilen bir preset'le
  başlatılabilir (`--taban <preset>`, `compare`'in `taban` alanı; git'teki ad ya da YAML yolu). Örnek: ground truth
  preset'iyle uçulmuş bir denemede algılayıcının yöne etkisini görmek için `taban: coco_onnx` ya da
  `ground_truth_govde_dogrultusu` (yön m10). Hangi tabanla koşulduğu durumda (`oynatma.preset`, `preset_kaynagi`,
  `karsilastirma.taban`), terminalde ve karşılaştırmanın dosyalarında yazar.
- **PX4'e gönder oynatmada HİÇBİR ŞEY GÖNDERMEZ** (tasarım §4.6 "Uçmadan bilinemeyen"): kip hep shadow mode
  (preset'in `kip: etkin`'i yok sayılır, terminalde yazar; `--etkin` kayıttan oynatmada Türkçe hatayla 2), `kip etkin`
  isteği reddedilir ("kayıttan oynatmada PX4'e hiçbir şey gönderilmez"), MAVLink bağlantısı hiç açılmaz (profil
  `golgede_dinle: true` olsa da). Göndericinin slotu `status: off`, `reason` "kayıttan oynatma: PX4'e hiçbir şey
  gönderilmez; Takip modu ve Dron o uçuşun kaydı (px4.ulg)". Takip modu ve Dron kutularını arayüz `px4.ulg`'den okur
  (tasarım §5.5); zincir yalnız durumda oynatma olduğunu ve ULog dosyalarının adlarını söyler.
- Kayıttan oynatmanın durumu **yalnız profilin ilk durum adresine** (arayüz, 5610) gider: 5614'ü dinleyen `sim_kayit`
  canlı denemenin kartını yazar, oynatmanın slotlarını yazmamalı (gereksinim 25).

**23. Oynatma istekleri** (ayar kanalı UDP 5611; bt'nin önerisi `play`, `pause`, `seek`, `compare`; hız seçimi `speed`)

| istek | alanlar | ne yapar | cevap |
|---|---|---|---|
| `play` | — | oynatır; `bitti`'deyse baştan | `{"tamam": true, "mesaj": "oynatılıyor (kare 0 / 3662, gerçek zaman hızında)", "oynatma": {...}}` |
| `pause` | — | duraklatır (işlenen kare biter) | `"duraklatıldı (kare 1234)"` |
| `seek` | `kare_no` (videodaki sıra, 0'dan) **ya da** `t` (karenin sim zamanı [s], ground truth ve `px4.ulg` ile aynı eksen; en yakın kare) | o kareye gider; o kare duraklatılmışken de bir kez işlenir | `"kare 1234'e gidildi (t = 107,972 s)"`; aralık dışı ret |
| `speed` | `hiz`: `gercek` \| `kare` | hız seçimi, sonraki kareden | `"kare kare (her kare işlenir)"` |
| `compare` | `yuva`, `a`, `b`; isteğe bağlı `deneme` (klasör; oynatmada o anki deneme), `taban` (preset), `cikti` | kayıttan Karşılaştır'ı başlatır (gereksinim 24) | `"karşılaştırma başladı: <klasör>"` |
| `compare` | `tur: "canli"`, `yuva`, `b` (`null`: durdurur) | canlı shadow karşılaştırması (gereksinim 24b) | `"canlı karşılaştırma: pikselden_yon govde_dogrultusu ↔ sim_gercek_yon"` |
| `compare` | `dur: true` | süren karşılaştırmayı durdurur | `"karşılaştırma durduruldu"` |

- Oynatma istekleri canlı zincirde (`gz`, `picamera2`) Türkçe ret: "kayıttan oynatma yok (kamera: gz)".
- `vision_ayar` yüzü (Türkçe sözcükler, bugünkü üslup): `vision_ayar oynat`, `vision_ayar duraklat`,
  `vision_ayar git 1234`, `vision_ayar git t=107.97`, `vision_ayar hiz kare` | `gercek`,
  `vision_ayar karsilastir <slot> <A> <B> [taban=<preset>]` (kayıttan), `vision_ayar karsilastir <slot> <B> canli`
  (canlı),
  `vision_ayar karsilastir dur`.
- **Durum mesajına ek** (sürüm 2 kalır: yeni alanlar yalnız oynatmada / karşılaştırma varken bulunur, okuyan bilmediği
  alanı atlar; arayüz ve `sim_kayit` sürüm 2'yi okuyor — Claude'un kararı): `oynatma` ve `karsilastirma` (şema
  "Varsayımlar"da).

**24. Karşılaştır, kayıttan** (varsayılan; tasarım §4.5 "blok karşılaştırması", §5.4)
- `compare <slot> <A> <B>`: aynı deneme üstünde zincir **kare kare** iki kez koşar (önce A, sonra B; her kare işlenir,
  kareler kesin aynı). Öbür slotlar o denemenin preset'iyle ya da verilen tabanla (gereksinim 22), yalnız `<slot>`
  A / B; başka hiçbir slot değişmez. Ayrı bir süreçte
  çalışır (`python -m vision.zincir.karsilastir`, komut `vision_karsilastir`); oynatan zincir duraklamaz, durumunda
  ilerlemeyi gösterir. Sim kapalıyken de çalışır. m8'in `cevrimdisi.sh`'ının yaptığı (aynı videonun zincirle her
  algılayıcıyla işlenmesi + p1'in `degerlendir.py`'si) bunun ilk hâliydi; formüller aynıdır (`kayit_metrikleri.py`).
- Karşılaştırılabilen slotlar: `algilayici`, `hedef_secici`, `pikselden_yon`, `bozucu` (Kamera ve PX4'e gönder değil).
- Çıktı klasörü (varsayılan `~/auto-follow-kayitlar/karsilastirmalar/<tarih>_<saat>_<deneme>_<slot>_<A>_<B>/`;
  `cikti` verilirse o klasör, ama içinde bir karşılaştırmanın dosyası (`a/`, `b/`, `kareler.csv`, `metrikler.json`,
  `ilerleme.json`, `karsilastir.log`) varsa istek süreç başlamadan Türkçe reddedilir: eski sonuç yeninin yerine
  gösterilmez, eski log silinmez (r3 O4; başka klasöre sessizce geçilmez: klasörü isteyen açıkça vermiştir). Göreli
  yollar (`cikti`, `deneme`, `taban`, A / B dosyaları) zincirin çalıştığı klasöre göredir: karşılaştırma süreci o
  klasörde çalışır (`python -P`: klasör `sys.path`'e girmez); durumdaki `klasor` mutlaktır (r3 D1)):
  - `a/`, `b/`: iki koşunun zincir kaydı (`tarif.yaml`, `algilama.csv`, `af_los.csv`, `olaylar.txt`);
  - `kareler.csv` (kare başına; ar'ın zaman çizgisi): `kare_no` (videodaki sıra), `t`, `route`, `section`, `visible`,
    ground truth kutusu (kırpılmış) ve yönü, ve her seçenek için (`a_`, `b_` önekli) `kutu_sayisi`, seçilen kutu,
    `guven`, `iou` (en iyi kutunun ground truth'la IoU'su), `buldu` (IoU ≥ 0,3, insan görünürken), `yanlis` (yanlış
    kutu var), `karar`, `hedef`, `yon_hata_deg`;
  - `metrikler.json`: iki seçenek için `rota` (rotanın yürüdüğü aralık: p1 / m8'in kapsamı) ve `hepsi` (ground truth'u
    olan bütün kareler) kapsamında: görünür kare, `recall` (IoU ≥ 0,3) ve IoU ≥ 0,5 oranı, kaçırma, `false_alarm`
    (yanlış kutulu karelerin payı), yanlış kutu / dk, IoU ortalaması ve ortancası, seçilen kutunun doğru insan oranı,
    yön hatası (ortalama, ortanca, p95, en çok; "hedef var" denen karelerde), görünürken "hedef yok" oranı, model ms
    ortanca / p95, gönderilen karar sayısı ve karar yaşı (`yas_ms` ortanca, p95: Gecikme / gürültü'nün açık döngüde
    görünen tek etkisi; r3 D3); ve **bölüm bölüm** (`section`; m8'in `uzaklik_m`, `gorunurluk`, `bakis` kırılımları da);
  - **Yön metrikleri `sim_gercek_yon`'la uygulanmaz:** bir seçeneğin koşusunda Pikselden yön `sim_gercek_yon` ise (yön
    ground truth'tan, algılayıcının kutusunu kullanmıyor) yön hatasının bütün sayıları (`yon_hatasi_derece`,
    `err_median_deg`, `err_p95_deg`, kırılımların `yon_hatasi_*`'ı, `kareler.csv`'nin `*_yon_hata_deg`'i) `null`
    (0 değil) ve `yon_neden`: "uygulanmaz: yön slotu ground truth, algılayıcının kutusunu kullanmıyor". Böyle bir
    karşılaştırmanın asıl farkı bulma oranı, yanlış alarm, IoU ve "hedef var / yok" kararlarıdır; yönü görmek için
    taban preset (gereksinim 22). Canlı metriklerin (gereksinim 15) `sim_gercek_yon` sayıları değişmez (orada ground
    truth preset'inin "takım içi" yönünün 0 olduğunu gösterirler, GG11'in sınaması).
  - `b_kacirdi_a_buldu.csv` (ve simetriği `a_kacirdi_b_buldu.csv`): kare listesi `kare_no, t, section, a_iou, b_iou`:
    `algilayici`'da "buldu" = IoU ≥ 0,3 kutu; öbür slotlarda = "hedef var" ve seçilen kutu doğru insan (IoU ≥ 0,3);
  - `ozet.txt`: Türkçe tablo (insan okur); Gecikme / gürültü karşılaştırmasında "açık döngü" notu (gecikme dronun
    uçuşunu değiştiremez; yalnız kararın yaşında görünür).
- Kare kare koşunun sonunda Gecikme / gürültü'de bekleyen kararlar kendi zamanlarında yazılır (kayıt bittikten
  sonra saat kararların zamanına dek akar; canlıda da böyle gönderilirlerdi): son kareler "karar yok" sayılmaz
  (r3 D3).
- İlerleme (durumda `karsilastirma`): `evre` (`a`, `b`, `metrikler`), `yuzde`, `kalan_s` (işlenen kare hızından),
  `kare`, `toplam` (iki koşunun kare toplamı); bitince `sim_ozet` (iki seçeneğin `recall`, `false_alarm`, `iou_median`,
  `err_median_deg`; `rota` kapsamı) ve `klasor`.
- Aynı anda tek karşılaştırma; yenisi "bir karşılaştırma zaten sürüyor" diye reddedilir.
- **Doğrulama:** m8'in 27.11 411 karelik karşılaştırmasının (kosu_1919/cevrimdisi_2) kayıtlarıyla `kayit_metrikleri`
  m8'in tablosunun sayılarını aynen vermeli (videosu /tmp ile gitti: metrik katmanı onun `algilama.csv` / `af_los.csv`
  / `gercek_degerler.csv`'siyle; uçtan uca yol gerçek bir denemede, gereksinim 26).

**24b. Canlı shadow karşılaştırması (ucuz slotlar)** (tasarım §5.4 ikinci madde; vz'nin `golge_fark_deg`'inin
genelleşmiş hâli)
- `compare {tur: canli, yuva, b}`: `hedef_secici`, `pikselden_yon`, `bozucu` için B, A ile **aynı girdiyle** her karede
  çalışır (A = slotta takılı olan); B'nin çıktısı PX4'e gitmez, yalnız durumda (`karsilastirma`): son karenin iki
  çıktısı ve farkı, son 30 s'nin metrikleri:
  - `hedef_secici`: B aynı kutulardan seçer, yönü A'nın yön bloğuyla bulunur; `same_share` (aynı kutuyu seçtiği
    karelerin payı), `iou_median` (iki seçilenin IoU'su), `fark_median_deg`, `fark_p95_deg` (iki yön arası);
  - `pikselden_yon`: B aynı seçilen kutudan yön bulur; `fark_median_deg`, `fark_p95_deg`, `fark_max_deg`; ground truth
    yönü varken `a_err_median_deg`, `b_err_median_deg`;
  - `bozucu`: B'nin kendi kuyruğu (`gecikme_ms`, `her`) aynı kararlarla; `a_sent`, `b_sent`, `common` (ikisinin de
    gönderdiği kare), `a_age_median_ms`, `b_age_median_ms`.
  - B'nin süresi (`b_ms_median`) de yazar; bu slotlarda kare başına 1 ms'nin altında beklenir (tasarım §5.4).
- B, A'yla aynı seçenek biçimini alır (gereksinim 22'nin `secenek_coz`'u; `.py` dosyası önce ayrı süreçte sınanır,
  gereksinim 9) ve zincirin kendi kurma yoluyla kurulur: bölümün `ayarlar`'ı (kendi preset'in, Farklı kaydet'in
  bölümü) B'ye de geçer, sınır dışı değer zincirdeki gibi Türkçe hatayla reddedilir (r3 O1). Hata veren B o karede
  `null` ve sayılır; A'yı hiç etkilemez.
- **B, A'nın kararını hiç geciktirmez** (r3 O2): B, A'nın kararı Gecikme / gürültü'ye ve göndericiye geçtikten
  (af_los satırı yazıldıktan) sonra çağrılır. Kullanıcının `.py` dosyası olan B kendi sürecinde çalışır (süresi
  bilinmez): döngü girdiyi bekletmeden yollar ve cevabı bekletmeden alır; B bir önceki kareyle meşgulken gelen kare
  B için atlanır (`b_skipped`); 1 s içinde cevap vermeyen B'nin süreci kapatılır (`durum: hata`, `mesaj` Türkçe).
  Yerleşik B'ler (`en_guvenli`, `govde_dogrultusu`, `sim_gercek_yon`, Gecikme / gürültü) aynı süreçte, A'nın kararından
  sonra çalışır (kare başına < 1 ms). Ölçüt: A'nın karar yaşı ve işlenen kare sayısı B'li ve B'siz aynı.
- `hedef_secici`'nin B'si yönünü A'nın yön bloğunun **kendi kopyasıyla** bulur (aynı bölümden kurulur; durum tutan
  bir yön dosyasında B'nin kutusu A'nın durumuna karışmaz, r3 D8); B, A'yla aynı kutuyu seçtiyse A'nın yönü alınır.
- A, slotta o an takılı olandır (r3 D7): A'nın bloğu ya da ayarı (Gecikme / gürültü'nün `gecikme_ms` / `her`'i,
  dosyanın `AYARLAR` değerleri) karşılaştırma sürerken değişirse `a` adı güncellenir ve son 30 s'nin penceresi
  sıfırlanır (sayılar hep o anki A'nın); `hedef_secici`'de A'nın yön bloğu başka bir bloğa geçerse karşılaştırma
  durur (`durum: hata`, neden Türkçe: B'nin yön kopyası eski bloğundu; yeniden başlatılır).
- İnsanı bul'un canlı B'si (ikinci algılayıcı süreci, her 3 karede, RTF < 0,99'da kendiliğinden durur) **sonra**:
  bu adımda yok; istek Türkçe ret ("İnsanı bul'un canlı karşılaştırması sonraki adımda; kayıttan karşılaştır").

**25. Durum mesajının ikinci adresi: `sim_kayit` (5614)** (ana oturumun 28.11 isteği; sk, `deney/m06-sim-kutulari`)
- `sim` profilinin `durum.adresler`'i `["127.0.0.1:5610", "127.0.0.1:5614"]`: 5610'u arayüz (m20) dinler; 5614'ü
  `sim_kayit` dinler ve Vision'ın altı slotunu deneme kartına (`bloklar.yuvalar`) yazar. Aynı porta iki dinleyici
  paketleri böler: bu yüzden ayrı port. `pi` profili değişmez (gerçek uçuşta `sim_kayit` yok). Kod zaten bir adres
  listesine yolluyor (gereksinim 8); yalnız profil. Kayıttan oynatma yalnız ilk adrese yollar (gereksinim 22).

**26. Doğrulama** (Claude ölçer; ağır iş ortak kilitle ve `nice -n 19`; sim gerekmez)
- Gerçek bir deneme kaydında (bi'nin 28.11 02:11 `takip_testi` denemesi, 3 662 kare; ya da başsız simle kısa bir
  kayıt): kare kare ve gerçek zaman hızında oynatma (süre, işlenen / atlanan kare, `ground_truth` preset'iyle recall 1,0 ve
  yön hatası ≈ 0: ground truth kayıttan doğru eşleniyor mu), `seek` / `pause` / `play` / `speed`.
- `compare algilayici coco_onnx v02_onnx`: süre, iki seçeneğin sayıları, bölüm bölüm; m8'in sayılarıyla tutarlılık
  (rota ve uzaklıklar farklı: aynı sayı beklenmez, aynı sıra beklenir) ve aynı koşuların p1 `degerlendir.py`'siyle
  hücre hücre eşitliği.
- Oynatmada PX4'e 0 mesaj: süreç düzeyinde kanıt (`strace -f -e trace=network`: hedef portlar yalnız durum ve ayar
  kanalının cevapları; 14540'a 0 paket) + `af_los.csv`'nin `gonderildi` sütunu hep 0.
- Sonuç `implementation/kayittan-oynatma-2811.md`.

## Yeni blok şablonları ve preset'i kaydetmek (K12, 29.11.2026; tasarım §4.4, §4.7, §4.8, §4.10; yapım sırası 7)

Kullanıcı bir slota kendi bloğunu kolayca yazıp takabilmeli (şablondan başla) ve değiştirdiği pipeline'ı preset olarak
saklayabilmeli (Kaydet, Farklı kaydet, Geri al). Blok dosyasının sözleşmesi (§3, §14), `dene`, `blok` isteği,
`tarif_farki` (§18) ve kendi blokların klasörü `~/auto-follow-bloklar/` (K12 A4) zaten var; bu bölüm eksik kalanı
kurar. Arayüz (m20, ar3) bu bölümün istek ve mesaj biçimini kullanır ("Varsayımlar"). Terimler K13.

**27. Şablonlar** (`ornek_bloklar/sablonlar/<slot>.py`; değiştirilebilir üç slot: katalogda `dosya` seçeneği olanlar)
- `algilayici.py` → `algila(resim, ayarlar)`, `hedef_secici.py` → `sec(kutular, onceki, ayarlar)`,
  `pikselden_yon.py` → `piksel_to_yon(u, v, kamera, ayarlar)`. Dosya adı slotun kimliği (eşleme tablosu yok).
- Her şablon kısa (≤ ~60 satır) ve **çalışır**: başında `YAZAN`, `NE_YAPAR`, `AYARLAR` örneği (§14); belge satırında
  girdinin ve çıktının birimleri ve eksenleri (aşağıda); "bu hâliyle ne yapar" ve "nereyi değiştir". Açıklamalar
  **Türkçe** (kullanıcının okuduğu metin; tasarım r8'deki şablon da Türkçe yorumlu); öbür kod İngilizce kalır.
  - İnsanı bul: `resim` H × G × 3, `uint8`, RGB, salt okunur (simde 1296 × 2304); çıktı `(u0, v0, u1, v1,
    confidence)` listesi [px, tam çözünürlük, u sağa, v aşağı; en az 1 px; resmin içinde; confidence 0–1], büyükten
    küçüğe; insan yoksa `[]`. Ayrı süreçte çalışır, kare başına en çok 5 s. Bu hâliyle model değildir: zeminden
    belirgin koyu piksellerin hepsini tek kutuya alır (resmin 1/4'ünde; kutu tam çözünürlüğe büyütülür).
  - Hedefi seç: `kutular` aynı demetlerin listesi (boş olabilir), `onceki` bir önceki karede seçilen ya da `None`;
    çıktı `kutular`'dan biri (aynı demet) ya da `None` ("bu karede hedef yok"). Bu hâliyle: `en_az_guven`'in altındaki
    kutulara bakmaz; önceki varsa ortası ona en yakın kutu, yoksa confidence'ı en yüksek kutu.
  - Pikselden yön: `u, v` kutunun ortası [px]; `kamera` sözlüğü `fx, fy, cx, cy, genislik, yukseklik` [px],
    `egim_deg` [°, kameranın aşağı eğimi, aşağı artı]; çıktı gövde ekseninde (PX4 FRD: x ileri, y sağa, z aşağı)
    **birim** yön `(x, y, z)` (zincir |n − 1| < 0,001'i düzeltir, fazlasını reddeder; gereksinim 3), dronun kendi
    eğimi içinde değil; çözüm yoksa `None`. Bu hâliyle bozulmasız iğne deliği kamerası (`ornek_bloklar/yon_pinhole.py`
    gibi) + `egim_duzeltme_deg` ayarı (kaydırıcı, varsayılan 0): simde m10'la aynı yönü verir.
- Kabul: üç şablon `dene`'den `HAZIR` geçer; zincire takılınca bir şey üretir (İnsanı bul: gri zemindeki koyu
  dikdörtgenin kutusu; Hedefi seç: "hedef var"; Pikselden yön: m10'la < 0,01° aynı yön); `ruff` temiz (testle).

**28. Şablonu kendi klasörüne kopyalamak** (tasarım §4.8 adım 1, r8 "Şablondan başla")
- Ayar kanalında `template` isteği (zincir çalışırken; arayüz böyle kullanır) ve terminalde
  `vision_ayar sablon yon | secici | algilayici [ad]` (**zincir gerekmez**: dosya kopyalamak için zincire sormak
  gereksiz; `vision_ayar`'ın blok sözcükleri `yon`, `secici`, `algilayici` ile aynı, kopyadan sonra aynı sözcükle
  takılır: `vision_ayar yon <kopya>`; ayrı bir komut kurmak gerekmez). İkisi aynı işlevi çağırır (`sablon.py`).
- Hedef `~/auto-follow-bloklar/` (A4, repo dışı; yoksa açılır). Ad verilmezse `<sözcük>_benim.py` (`yon_benim.py`
  r8'deki ad, `secici_benim.py`, `algilayici_benim.py`); doluysa ilk boş `_2`, `_3` ... ve cevap yeni adı söyler.
- **Var olan dosyanın üstüne asla yazılmaz:** ad verilmiş ve doluysa Türkçe ret + önerilen ad (`oneri`). Kopya
  "yalnız yoksa aç" kipinde yazılır (aynı anda iki istek de birbirini ezmez).
- Ad: harf, rakam, `_` (Python modül adı gibi; 1–60 harf; `.py` eklenebilir). Türkçe harf ya da `/` Türkçe ret +
  önerilen düz ad.
- Cevap: kopyanın tam yolu (`yol`), slot (`yuva`) ve dosyanın kartı (`kart`: `yazan`, `ne_yapar`, `ayarlar`;
  dosya çalıştırılmadan okunur, §14). Zincir dosyayı açmaz; arayüz onu VS Code'da / dosya gezgininde açar.

**29. Preset'in durumu: "değişti mi, ne değişti"** (tasarım §4.4 adım 4)
- Zincir hangi preset'le açıldığını ve o andaki slotlarını (blok + ayarlar) başlangıçta saklar. Her durum paketinin ve
  her cevabın `ayarlar`'ında `preset` (şema "Varsayımlar"da): adı, kaynağı (`git` "herkeste aynı" | `kendi`
  "senin" | `dosya` (başka bir YAML yolu) | `deneme` "kayıttan oynatma": oynatmanın, bir dosyanın kendisi olmayan
  preset'i (kartın slotlarından kurulan ya da `--slot` ile değiştirilen); oynatmada değişiklik yoksa preset'in
  dosyasının kaynağı), dosyası, `degisti` ve değişen slotların satırları (`tarif_farki`: slot, Türkçe adı, `once` =
  preset'teki, `simdi` = çalışan, `tur` = Geri al'da nasıl döner: `canli` | `yeniden_baslar`, değişen alanlar;
  dosyanın bir `AYARLAR` değeri `ayarlar.<ad>`, `canli`), Kaydet'in yapılıp yapılamayacağı ve nedeni (`kaydet` yalnız
  kendi preset'in değiştiyse `true`; değişmediyse neden "değişiklik yok": arayüz Kaydet'i soluk gösterir, bir metin
  editörü gibi).
- Başlangıçtaki slotlar blokların kendisinden okunur (`preset.bolumler`: preset dosyasının bölümleriyle aynı biçim;
  Farklı kaydet onları olduğu gibi yazar); ikisi de aynı işlevden geldiği için açılışta `degisti` her zaman `false`.
  Preset dosyasındaki `sha256` dosyanınkinden farklıysa bu da "değişti" sayılmaz, uyarıdır (§30).
- "Değişti" sayılan: İnsanı bul, Hedefi seç, Pikselden yön'ün bloğu (seçenek, dosya yolu, dosyanın sha256'sı, model
  dosyası) ve canlı ayarları (görünen eşiği, confidence, dosyanın `AYARLAR` değerleri); Gecikme / gürültü
  (`gecikme_ms`, `her`). Sayılmayan: kip (shadow / active: her koşuda bilinçli adım, preset'ler shadow'da başlar,
  §17), kayıt klasörü, oynatmanın yeri ve hızı, süren karşılaştırma.
- Hesap ucuz kalır: katalog bir kez okunur, satırlar yalnız durum değişince yeniden hesaplanır (saniyede 30 paket).

**30. Farklı kaydet, Kaydet, Geri al** (tasarım §4.4, §4.7, §4.10 "geri dönüş hep var")
- **Farklı kaydet** (`save_as`, `ad`, isteğe bağlı `ustune_yaz`, `aciklama`): şimdiki slotlar + ayarlar + kullanılan
  blok ve model dosyalarının yolu ve sha256'sı → `~/auto-follow-kayitlar/tarifler/<ad>.yaml` (yoksa açılır).
  - Ad: harf, rakam, `_`, `-`; 1–40 harf; harf ya da rakamla başlar. Türkçe harf → ret + önerilen düz ad.
  - **Git'teki bir preset'in adı reddedilir** (büyük / küçük harf ayırmadan; aşağıda ad çakışması).
  - Kendi preset'in varsa üstüne yazmak **istekte açıkça** `ustune_yaz: true` ister; yoksa Türkçe ret (`var: true`,
    dosyanın tarihi).
  - Dosya önce geçici adla yazılır, `vision_zinciri <ad>`'ın okuduğu gibi okunup denetlenir (`ayar_kur`), sonra yerine
    konur (yeni dosya "yoksa" kipinde, üstüne yazma atomik); denetimden geçmeyen dosya bırakılmaz.
  - Kaydedince zincirin preset'i bu olur (`kendi`, `degisti: false`); Geri al artık buraya döner (o anki bloklar
    preset'in kendi blokları olur: `blok ... yerlesik` de onlara döner; artık kullanılmayan eski algılayıcı süreci
    kapanır). Durum paketinin üstteki `tarif` alanı koşunun açıldığı preset'tir ve değişmez; şimdiki preset
    `ayarlar.preset.ad`.
- **Kaydet** (`save`): yalnız kendi preset'in (`~/auto-follow-kayitlar/tarifler/`) üstüne. Git'teki preset'e yazmaz:
  "'ground_truth' git'teki bir preset (herkeste aynı): üstüne yazılmaz; Farklı kaydet ile kendi adınla kaydet" (aynısı
  `dosya` ve `deneme` kaynaklarında). Değişiklik yoksa dosyaya dokunulmaz (cevap `tamam: true`, "değişiklik yok":
  bir metin editöründe değişmemiş dosyayı kaydetmek gibi). Açıklama dosyanınki kalır.
  - **Dosya açıldıktan sonra değiştiyse** (elle düzenlendi; bir metin editörünün "dosya diskte değişti"si, r3 O5):
    Kaydet onu ezmez. Zincir preset dosyasının açılıştaki sha256'sını saklar (`ayar_kur` sha256'yı dosyayı okumadan
    önce alır: arada değişen dosya "değişmiş" görünür, sessizce ezilmez; kayıtta `dosyalar.tarif_sha256`); Kaydet'te
    dosyanınki farklıysa (ya da dosya silinmişse) Türkçe ret, `degismis: true`, `zaman` (dosyanın tarihi) ve ne
    yapılabileceği: dosyadaki hâli kullanmak için zinciri yeniden aç (`vision_zinciri <ad>`); zincirdeki hâli
    saklamak için Farklı kaydet (başka ad); dosyanın üstüne yazmak için Kaydet'i `ustune_yaz: true` ile iste
    (`vision_ayar kaydet ustune_yaz`). Kaydedilen dosyanın üst anahtarları ve açıklaması **açılıştaki** dosyadan
    (zincirin çalıştırdığı preset), elle değişmiş hâlinden değil: açıklama dosyanın içeriğiyle çelişmez.
- Kaydedilen dosya bir preset dosyasıdır (git'tekilerle aynı şema, aynı okuyucu): başında Türkçe yorum (kim / ne zaman /
  hangi preset'ten, Vision commit'i), `ad`, `aciklama` (verilmezse: "<taban>'dan: <değişen slotlar>"), `profil`, `kip`
  (taban preset'inki; kip "değişti" sayılmaz), taban preset dosyasının öbür üst anahtarları (ör. `kusursuz_kutu`,
  `durum`, `komut`) olduğu gibi (zincir açılırken okunduğu hâliyle), beş slot bölümü şimdiki hâliyle. Kayıttan
  oynatmada taban, oynatmanın kurulduğu preset dosyasıdır (`--slot` ile değişmiş olsa da; kartın slotlarından ya da
  `sim_yon_paylas`'ın argümanlarından kurulan preset'te `ground_truth.yaml`; r3 D2). Kayıttan oynatmadan kaydedilen
  preset'te Kamera slotu yazılmaz (profilinki: `gz`; tasarım §4.6 "preset'i kaydet, simde yeniden uç"). Yollar `~`
  ile.
- Preset dosyasına iki yeni alan (§13'ün şemasına ek, "Varsayımlar"): dosya bloklarında (`tur: dosya`) `ayarlar`
  (`AYARLAR` değerleri; açılınca dosyanın `AYARLAR`'ına göre denetlenir: bilinmeyen ad ya da sınır dışı → Türkçe hata)
  ve `sha256`; model türlerinde `sha256`. Açılışta dosyanın sha256'sı farklıysa **uyarı** (terminal + olay),
  reddedilmez: kendi bloğunu düzelten kullanıcı her düzeltmede yeniden kaydetmek zorunda kalmaz; kayıt (`tarif.yaml`)
  zaten gerçek sha256'yı yazar.
- **Geri al** (`revert`): son seçilen preset'e (başlangıçtaki ya da son kaydedilen) döner. Değişen her slot için:
  blok preset'in kendi bloğuna döner (başlangıçta kurulan nesne saklanır; bir model takası onu kapattıysa preset'in
  bölümünden yeniden kurulur: ayrı iş parçacığında, kareler sürerken, kare sınırında takılır), canlı ayarlar
  preset'teki değerlere döner. Cevap her slotun nasıl döndüğünü söyler (`canli` | `yeniden_baslar`). Değişiklik yoksa
  "değişiklik yok". Kip değişmez. Bir blok değişimi sürerken ret. Algılayıcı yeniden kurulacaksa hepsi birlikte,
  kurulunca döner; kurulamazsa hiçbir slot değişmez ("geri alınamadı: ...; bir şey değişmedi").
- Kilit (`takas_kilidi: arm`, Pi): `template`, `presets`, `save`, `save_as` zinciri değiştirmez, kilitte de çalışır;
  `revert` kilitlidir (bloğu değiştirir).
- **Deneme kaydı:** bir blok takılınca (`blok`, Geri al) olay satırı slot, dosyanın tam yolu ve **tam sha256**'sı
  (tasarım §4.4 "blok, dosya, sha256"; önceki satır yalnız `ad@sha12` taşıyordu); kaydetme ve Geri al da birer olay
  (preset dosyasının yolu ve sha256'sı). Durumdaki dosya kartına (`file`) `sha256` (tam) eklenir. Koşunun başındaki
  `tarif.yaml` preset'in tam kopyası ve blokların tam sha256'sı (değişmedi).

**31. Preset listesi ve ad çakışması**
- Liste: git'teki preset'ler (`config/tarifler/`, "herkeste aynı") + kendi kaydettiklerin
  (`~/auto-follow-kayitlar/tarifler/`, "senin"). `vision_zinciri` argümansız ikisini ayrı gruplarda yazar; ayar
  kanalında `presets` isteği aynı listeyi verir (ad, kaynak, Türkçe etiket, açıklama, yol, kendi dosyanın tarihi,
  gizli mi); `vision_ayar presetler` de (zincirsiz: listeyi okumak için zincire sormak gereksiz, `sablon` gibi).
- Bir ad önce git'te, sonra kendi klasöründe aranır (`tarif_bul`); kendi preset'in her yerde bir preset adı gibi
  kullanılır (`vision_zinciri <ad>`, `--taban`, `compare`'in seçenekleri, kartın tarifi).
- **Ad çakışması: git önce gelir** (Claude kararı). Gerekçe: git'teki preset herkeste aynıdır; bir ad her makinede aynı
  şeyi demeli (kayıtlar, karşılaştırmalar, Kurt'a giden ölçümler preset adını yazar; Ahmet'in makinesinde
  `ground_truth` başka bir şey olmamalı). Farklı kaydet git adını zaten reddeder; çakışma ancak git'e sonradan aynı adlı
  bir preset gelirse olur: o zaman listede kendi dosyan "gizli" işaretlidir, `vision_zinciri <ad>` uyarır ve kendi
  dosyanın yoluyla açmayı söyler. Seçilmeyen: kendi önce (sessizce ekibin preset'inin yerine geçer), ikisini birden
  reddetmek (git güncellemesi kullanıcının dosyasını kullanılmaz yapar).

**32. Doğrulama** (Claude; simsiz, kayıttan: bi'nin 28.11 denemesi, salt okunur; sahte HOME; ayrı ayar / durum
kapıları: Ahmet'in simi ve arayüzü 5610 / 5611'deyken karışmaz)
- Şablonu kopyala → bir satırını değiştir → `blok` isteğiyle tak → shadow mode'da farkı gör (durumun metrikleri,
  `golge_fark_deg`, canlı karşılaştırma) → Farklı kaydet → zinciri o preset'le yeniden aç (aynı bloklar, aynı ayarlar;
  kare kare iki koşunun yönleri aynı) → Geri al. Her adımın istek / cevap örneği çalışma arşivinde
  `Deneme/yeni_blok/rapor.md`'ye ve `implementation/yeni-blok-2911.md`'ye.

## Visual Design

**`planning/visuals/01-uc-katman-bloklar.png`**
- Zincirin altı bloğu: kare kaynağı, algılayıcı, hedef seçici, pikselden yön, bozucu, gönderici; bu spec hepsinin
  sözleşmesini ve ground_truth kutu, basit seçici, m10 yönü, bozucu ve gönderici seçeneklerini kurar.
- "Gerçekte değişir" etiketli iki blok (kare kaynağı, algılayıcı) profille değişir; geri kalanı aynı kod.
- Üst katman (yön kaynağı yuvası, 14540'ta yalnız biri) zincirin dışındadır: süreç takasını m20 yapar.

**`planning/visuals/02-blok-takma-akisi.png`**
- Dosya seç → ayrı süreçte sına → geçti: kare sınırında takılır, ad + sha256 kayda; geçmedi: "HATA: neden", eski blok
  sürer. Gereksinim 9 ve `vision_ayar` bu akışı uygular.

**`planning/visuals/03-golge-kipi.png`**
- Gölgede zincir göndermez, yalnız kaydeder; `sim-yon` uçurur; ikisi aynı sim saatinde. Gereksinim 7 ve 10.

## Existing Code to Leverage

**p1 prototipi (çalışma arşivi: `p1_prototip`)**
- `zincir.py`: `KareKaynagi` (ham abonelik, en yeni kare), `SimSaati` (dünya yayınlarken abonelik), `AfLosGonderici`
  (biçim + denetim), `Kayit` (CSV alanları), ana döngü ve kapanış sırası; `algilayici.py`: alt süreç, paylaşılan
  bellek, ısınma, sinyal yok sayma; `bloklar.py`: `Kutu`, `kutu_denetle`, `yon_denetle`, `dene`, `yukle`, `OrtatepeYon`.
- Taşınırken Vision kurallarına uydurulur (satır 100, `ANN`, `N`), tek dev `main()` küçük işlevlere bölünür, p1'deki
  sabit yollar (`sim_ortak` yolu, kamera değerleri) profile taşınır, `sim_ortak` içe aktarılmaz (kural 7).

**Ortatepe'nin m10'u (Vision `origin/ozellik/m10-piksel-body-frame`, `91cf65a`)**
- `kamera_modeli_yukle`, `bbox_merkezi`, `pikselden_govde_dogrultusu` olduğu gibi çağrılır; YAML doğrulama üslubu
  (bilinmeyen anahtarı reddetmek, alan adıyla `ValueError`, yer tutucu uyarısı) tarif ve profil yükleyicisinde örnek alınır.

**`sim-yon` (Autopilot `tez/sim/yon_paylas.py`)**
- AF_LOS'un alan düzeni, yaşın sim saatiyle hesabı, `--gecikme` / `--her` davranışı, "hedef yok"ta son geçerli yön;
  zincir bunları aynen uygular ki gölge kipinde iki kayıt yan yana konabilsin. Kod içe aktarılmaz.

**Kurt'un alıcısı (Autopilot `origin/ozellik/m15-takip-kodu`, `AutoFollowGuidance.cpp`)**
- `check_input` sırası (ad → sonluluk → birim → sıra → yaş → hedef → konum) göndericinin denetimini belirler;
  `keep_previous_seq` gölge → etkin geçişindeki 0,6 s susmayı gerektirir.

**Vision iskeleti**
- `pyproject.toml` (ruff `py312`, satır 100, `ANN` testlerde muaf), `tests/test_ortam.py` üslubu (düz pytest, Türkçe
  `snake_case` adlar), CI (3.12, 3.13). `requirements/` değişmez.

## Out of Scope

- OpenCV DNN, Ultralytics ve Hailo algılayıcıları, "Model yükle", güven eşiği (m08, m07, m23).
- Kilitli hedef seçici, 0,3 s tolerans, kilidi bırakma, çoklu kişi (m11).
- Arayüz ve yön kaynağının süreç düzeyinde takası (`sim-yon`'u durdurup zinciri başlatmak arayüzün işi, m20).
- Deneme klasörü, kamera videosu, Gazebo kaydı, `sim_ozet`, `sim_karsilastir` (4. adım, m17).
- Simin ground_truth kutu yayıncısı (m06, Autopilot; bu spec'in bağımlılığı, kodu Vision'a girmez).
- PX4 tarafı, Kurt'un parametreleri (m15, m16); ICD, eksen ve haberleşme tanımları (m03–m05).
- Tutum telafisi ve gecikme telafisi (m10'un (a) kararı; Kurt'a soru tasarım 10.5).
- `.pt` → `.onnx` çevirme (Ultralytics'in kendi `export` komutu, m08 notu).
- Pi'de gerçek koşu ve Pi kamerasının renk sırası doğrulaması (m23).
- Yer istasyonuna görüntü ya da durum aktarımı ağ üzerinden (m24).
- Açık bloklarda (K12) bu spec'in dışında: arayüzün pipeline'ı, blok ayrıntısı, kamera çizimi ve preset seçme penceresi
  (m20; Vision'ın payı §17–§19); `follow_target` preset'i (m06 / m20); PX4 köprüsü, Takip modu ve Dron kartları,
  Autopilot'un kataloğu ve gerçek yönün yayını (m06). Kayıttan oynatma ve Karşılaştır (yapım sırası 5) §20–§26'da
  (istek adları `play`, `pause`, `seek`, `speed`, `compare`; tasarım §5.1'in `oynat`, `dur`, `git`, `golge2` önerisinin
  yerine, bt'nin adları).
- Kayıttan oynatmada ve Karşılaştır'da bu spec'in dışında: arayüzün Kayıttan oynat paneli, zaman çizgisi ve Karşılaştır
  ekranı (m20, ar); uçuş karşılaştırması (kapalı döngü: k2'nin `sim_karsilastir`'ı, m06); İnsanı bul'un canlı B'si (ikinci
  algılayıcı süreci, tasarım §5.4 üçüncü madde: sonra); gerçek uçuş kayıtlarının oynatması (ground truth yok; m25'ten
  sonra); Takip modu ve Dron kutularının "o uçuşta" değerleri (arayüz `px4.ulg`'den okur).
- Yeni blok ve preset'i kaydetmekte bu spec'in dışında: arayüzün "Şablondan başla…", "Kendi .py dosyam…", "değişti"
  rozeti ve Kaydet / Farklı kaydet / Geri al düğmeleri (m20 GG5D, ar3); dosyayı VS Code'da / dosya gezgininde açmak
  (arayüz); bir dosyanın kartını zincire sormadan okumak (arayüz `baslik_oku`'nun kuralıyla okur); deneme kartına
  (`sim_kayit`, m06) dosya bloğunun tam sha256'sını yazmak (m06'ya öneri: durumun `file.sha256`'sı).

## Varsayımlar

Ortak spec'ler (m03 mimari ve eksenler, m04 haberleşme, m05 ICD) yazılmadı. Aşağıdakiler bu spec'in varsayımlarıdır,
kesinleşmiş değildir; ortak spec yazılınca bu spec, profiller ve kod ona göre güncellenir.

- **Piksel ve kutu.** Tam çözünürlükte sürekli piksel koordinatı; u görüntünün sol kenarından sağa, v üst kenarından
  aşağı. Simin `camera_info`'su (`cx = G/2 = 1152`, `cy = Y/2 = 648`) ve m10'un `sitl.yaml`'ı aynı değerleri kullanır;
  m10'un "tam sayı = piksel merkezi" kuralıyla aradaki yarım piksel (~0,016°) m10 spec'indeki gibi ihmal edilir. Kutu en
  az 1 px en ve boyda (ortası m10'un geçerli aralığında kalır).
- **Birimler.** Kutu ve piksel [px]; yön birimsiz (uzunluk 1); `t_cekim`, `t_kare` [s]; yaş, gecikme, süreler [ms];
  `time_usec` [µs]; kamera eğimi profilde [rad] (m10), terminal ve durumda [°].
- **Gövde ekseni.** PX4 FRD (ileri, sağ, aşağı), gövdeye bağlı; kameranın eğimi yönün içinde, dronun eğimi değil.
  Hedef noktası kutunun ortası (simde ≈ insanın ortası, yerden 0,86 m; airframe'de `AF_TGT_HGT 0.86`).
- **AF_LOS** (H12): gereksinim 7'deki biçim; "hedef var" ground truth kutusunda görünen pay ≥ 0,5; hedef yokken son geçerli
  yön; en çok kare hızında (≤ 30 Hz); sistem 1, bileşen 191; zincir kendi HEARTBEAT'ini göndermez (`sim-yon` gibi).
- **Portlar.** Simde AF_LOS `udpin:127.0.0.1:14540` (PX4 SITL'in onboard bağlantısı; `sim-yon` ve Kurt'un
  `af_los_gonder.py`'si de burayı kullanır); durum UDP 5610; ayar kanalı UDP 5611 (H15). Pi'de `/dev/ttyAMA0`, 921600
  baud, MAVLink 2 (m04'te kesinleşir).
- **Saat.** Simde her şey Gazebo sim saatinde (PX4'ün saati de sim saati: `GZBridge.cpp:335-346`); yaş sim saatiyle.
  Pi'de yaş `time.monotonic` ile; `SensorTimestamp`'in aynı saat alanında olduğu m23'te doğrulanır. `time_usec` PX4
  tarafından kullanılmaz, kayıtta işe yarar. Gerçek uçuşta Pi ve Pixhawk kayıtlarını sıra numarası bağlar (tasarım 7.2).
- **Kusursuz kutu konusu** (m06 yapar, A1): her kamera karesinde bir mesaj, başlık damgası = karenin sim saati; içerik
  tam (kırpılmamış) kutu `u_min, v_min, u_max, v_max` [px] ve görünen pay [0..1]; insan kameranın arkasındaysa boş.
  m06'da yapıldı (kt, Autopilot yerel dalı `deney/m06-sim-kutu`, `a2c5a481f9`, `tez/sim/kutu_paylas.py`, kısa komutu
  `sim-kutu`): `gz.msgs.Float_V`, konu `/model/insan/kutu`, `data = [u_min, v_min, u_max, v_max, gorunen]` ya da `[]`,
  damga nanosaniyesine dek karenin kendi damgası; kutu `sim-yon`'unkiyle aynı. Adı ve biçimi m06 belirler; Vision onu
  `sim` profilinde değer olarak tutar.
- **Kamera profili.** Simde m10'un `config/kamera/sitl.yaml`'ı (iç değerler Gazebo'yla aynı; montaj ötelemesi eski
  simden, yöne etkisi yok, Ortatepe düzeltecek); Pi'de `pi.yaml` (yer tutucu, m09 kalibrasyonu).
- **Durum ve ayar JSON'u** (H15): alan adları gereksinim 8'deki gibi; m20 yazılınca orada kesinleşir.
- **Durum mesajı sürüm 2** (K12, gereksinim 12; **H23**: şema m20 spec'inin eki mi, çatıda m03 mü, karar bekliyor; o
  gün oraya taşınır, alan adları aynı kalır). Sürüm 1'in alanları gereksinim 8'deki gibi, `surum: 2`. Yeni alanlar:
  - `gercek`: `{"box": bool, "direction": bool}`: zincirin son 2 s'de `sim_kutu_paylas`'tan gerçek kutu / gerçek yön
    aldığı (Pi'de ikisi de `false`).
  - `yuvalar`: 6 öğe, pipeline sırasıyla (gereksinim 11). Her öğe hep aynı anahtarlarla:
    `slot` (kimlik), `option` (seçili seçenek), `name` (bloğun kayıttaki adı `dosya@sha12` ya da `null`), `status`
    (`running` | `warning` | `no_data` | `stopped` | `off`), `reason` (Türkçe ya da `null`), `hz` [1/s] ya da `null`,
    `ms` [ms] ya da `null`, `input` ve `output` (küçük özet ya da `null`), `ayarlar` (canlı ayarların o anki değeri;
    ayarsız slotta `{}`), `metrikler` (gereksinim 15; en az `window_s`, `frames`), `gercek` (bool: bu slotun metrikleri
    ground truth'a göre mi). Ek anahtarlar: `algilayici`'da `model` (model kartı ya da `null`, m08), dosya bloğu takılı
    slotta `file` (`path`, `author`, `what`), `gonderici`'de `mode` (`shadow` | `active`).
  - `input` / `output` özetleri: kare kaynağı `output {frame, t, size [G, Y], dropped}`; algılayıcı `input {frame}`,
    `output {boxes}` (kutuların kendisi sürüm 1'in `kutular`'ında); hedef seçici `input {boxes}`, `output {selected}`
    (sürüm 1'in `kutular` dizisinde sıra ya da `null`); pikselden yön `input {uv [u, v]}`, `output {dir [x, y, z],
    right_deg, down_deg}` (bu karenin; yoksa `null`); gecikme / gürültü `input {t}`, `output {queued}`; gönderici
    `input {target}`, `output {seq, age_ms, target}` (son gönderilen ya da gölgede sayılan mesaj).
  - Model kartı (`model`, m08): `classes` (en çok 100 ad, her biri en çok 32 harf), `classes_n`, `class` (insan sayılan
    sınıfın sırası), `input` [Y, G] (ağın girişi), `scale` (karenin ağa küçültme oranı), `offset` [sol, üst] (ağ girişindeki
    gri kenar, px). `ultralytics_pt`'de giriş ve ölçeği Ultralytics seçer: `input`, `scale`, `offset` `null`, `imgsz` var.
    Arayüzün "modelin gördüğü kare"si bunlarla çizilir (tasarım §5.2).
  - Örnek paket (kısaltılmış; sayılar m8'in 27.11 ölçümüne yakın örnek):
    ```json
    {"surum": 2, "t_kare": 261.433, "kare_no": 4812, "profil": "sim", "tarif": "coco_onnx", "kip": "golge",
     "kutular": [[1104.0, 498.0, 1168.0, 676.0, 0.91]], "secilen": 0, "yon": [0.837, -0.008, 0.546],
     "hedef_var": true, "karar": "gonder", "seq": 3115, "yas_ms": 104.2, "golge_fark_deg": 0.21, "...": "sürüm 1",
     "gercek": {"box": true, "direction": true},
     "yuvalar": [
      {"slot": "kare_kaynagi", "option": "gz", "name": null, "status": "running", "reason": null, "hz": 13.5,
       "ms": null, "input": null, "output": {"frame": 4812, "t": 261.433, "size": [2304, 1296], "dropped": 1},
       "ayarlar": {}, "gercek": true,
       "metrikler": {"window_s": 30, "frames": 405, "fps": 13.5, "dropped": 489, "latency_ms": 38.0,
                   "camera_same": true}},
      {"slot": "algilayici", "option": "opencv_onnx", "name": "yolov8s_384x640.onnx@3f2a9c1b04de",
       "status": "running", "reason": null, "hz": 13.5, "ms": 69.1, "input": {"frame": 4812},
       "output": {"boxes": 1}, "ayarlar": {"guven": 0.25}, "gercek": true,
       "model": {"classes": ["person", "bicycle", "..."], "classes_n": 80, "class": 0, "input": [384, 640],
                 "scale": 0.2778, "offset": [0, 12]},
       "metrikler": {"window_s": 30, "frames": 405, "visible_frames": 380, "recall": 0.986, "false_alarm": 0.004,
                   "iou_median": 0.8, "ms_median": 69.0, "ms_p95": 80.2, "confidence_median": 0.91}},
      {"slot": "hedef_secici", "option": "en_guvenli", "name": "en_guvenli", "status": "running", "...": "..."},
      {"slot": "pikselden_yon", "option": "govde_dogrultusu", "name": "govde_dogrultusu+sitl.yaml@1c0d9a0e2b11",
       "status": "running", "reason": null, "hz": 13.5, "ms": 0.1, "input": {"uv": [1136.0, 587.0]},
       "output": {"dir": [0.837, -0.008, 0.546], "right_deg": -0.5, "down_deg": 33.0}, "ayarlar": {},
       "gercek": true,
       "metrikler": {"window_s": 30, "frames": 380, "err_median_deg": 0.21, "err_p95_deg": 0.7,
                   "err_max_deg": 1.4, "alone_median_deg": 0.002, "alone_p95_deg": 0.004, "ms_median": 0.1}},
      {"slot": "bozucu", "option": "gecikme_her", "name": null, "status": "off",
       "reason": "kapalı: yön olduğu gibi geçer", "ayarlar": {"gecikme_ms": 0, "her": 1}, "...": "..."},
      {"slot": "gonderici", "option": "af_los", "name": null, "mode": "shadow", "status": "running",
       "output": {"seq": 3115, "age_ms": 104.2, "target": 1}, "ayarlar": {"en_eski_s": 0.5},
       "gercek": false, "reason": null, "...": "..."}
     ]}
    ```
  - Boyut: tek paket ≤ 8 KB (6 slot + 20 kutu + 80 sınıflı model en kötü durumda; test). Saniyede ~30 paket, yalnız
    127.0.0.1.
- **Blok kataloğu** (gereksinim 13; H23 ile aynı yere taşınır). `config/bloklar/<slot>.yaml`, anahtarlar İngilizce:
  `slot`, `order` (Vision 1–6; m06'nın kartları 7–13), isteğe bağlı `row` (ana görünümdeki sıra: `pipeline` | `sim` |
  `konum`; Vision'ın 6 kartı `pipeline`), `name` (Türkçe ad), `code_name` (Türkçe kod sözcüğü, ör. "algılayıcı"),
  `what` (ne yapar), `input` / `output` (`{kind, text}`), `swap` (seçenek değişince: `live` | `restart` | `build` (PX4
  yeniden derlenir) | `sim_restart` (sim kapanıp açılır)), `options` (liste: `option`, `name`, `owner`, `item` (yol
  haritası maddesi), `code` (depo + dosya + işlev), isteğe bağlı `only: sim | pi`, `ayarlar` (bu seçeneğin ayar
  adları), `function` (dosya seçeneğinde işlevin imzası), `params` (PX4 parametresinin adı → bir satır Türkçe açıklama;
  açıklaması, birimi, sınırları ve varsayılanı kataloğa kopyalanmaz: derlemenin `parameters.json`'undan, değeri
  PX4'ten)), `ayarlar` (ad → `name`, `default`, `min`, `max`, `step`, `unit`, `swap` (`live` | `recipe` | `restart` |
  `sim_restart`), `what`), `metrikler` (ad → `name`, `how`, `unit`, `gercek` (bool); boş olabilir). Bilinmeyen
  anahtar Türkçe hata. Tek şema iki katalog için: `row`, `params`, `build` ve `sim_restart` m06'nın PX4 ve sim
  kartlarından (sy, 28.11, Autopilot `deney/m06-acik-bloklar` `bb5e1304af` `tez/sim/bloklar/`, 7 dosya; Vision'ın
  okuyucusu yedisini de hatasız okur).
- **Simin gerçek yönü (m06 ↔ m12 sözleşmesi, gereksinim 16; m06 uygular).** Konu ve mesaj bugünkü ground_truth kutu konusu:
  `/model/insan/kutu`, `gz.msgs.Float_V`, `header.stamp` = karenin damgası (değişmez). `data`:
  `[u_min, v_min, u_max, v_max, gorunen, los_x, los_y, los_z]` (insan kameranın önündeyken) ya da `[]` (insanın bir
  kısmı kameranın arkasında: kutu da yön de yok, bugünkü gibi). `los` = `sim_ortak.seen_by_camera(...)["los"]`:
  kameradan insanın ortasına (ayakları + boyunun yarısı; 1,72 m'lik insanda yerden 0,86 m = `AF_TGT_HGT`) birim vektör,
  PX4 gövde ekseninde (ileri, sağ, aşağı), kutuyla aynı karenin aynı konumlarından (`places_of_frame`); `sim_yon_paylas`'ın
  AF_LOS'a koyduğu ve `gercek_degerler.csv`'nin `los_x/y/z` sütunlarındaki değerin aynısı. `float32` (yön hatası
  < 1e-5°). İlk 5 değer bugünküyle aynı: onları okuyanlar "en az 5 değer" kuralıyla bozulmaz (Vision zinciri bu spec'le
  öyle okur; tam 5 değer isteyen başka okuyucular m06'da güncellenir). Ayrıntı ve gerekçe:
  `Deneme/acik_bloklar_vision/sozlesme_gercek_yon.md` (depo dışında).
- **Kayıt sütunları**: p1 ve k1'den; 4. adım (m17) deneme klasörünü kurarken kesinleşir. `af_los.csv`'nin son
  sütunu `kare_no` (r3 D6, 30.11: kararın karesi, `algilama.csv`'nin `kare_no`'suyla aynı; aynı `t_kare`'li kareler
  de doğru eşlenir); sütunu olmayan eski kayıtlar `t_kare` ile eşlenir. Sona eklendi: sütunları adıyla okuyanlar
  (p1'in `degerlendir.py`'si) etkilenmez.
- **Kayıttan oynatma ve Karşılaştır** (gereksinim 20–24b; H23 ile aynı yere taşınır; arayüz (m20, ar) bu biçimi okur).
  - Deneme klasörünün dosyaları ve sütunları m06'nın (`sim_kayit`, k2 45a–45n, sk 51e): `kamera_kareler.csv`
    `kare_no, t_sim, t_duvar, kopya`; `gercek_degerler.csv`'nin kullanılan sütunları `t, box_u_min, box_v_min,
    box_u_max, box_v_max, visible, los_x, los_y, los_z, route, section` (+ m8 kırılımı için `ground_distance,
    person_x, person_y, person_yaw, drone_x, drone_y`); kartın `saat.yayin_gecikmesi_ms`, `bloklar.vision_zinciri`,
    `bloklar.yuvalar`, `bloklar.yon_kaynagi`, `sim.kamera`, `kayitlar.video.boyut`, `kayitlar.ulog`. Vision bu
    dosyaları **okur** (kural 7: Autopilot'un kodunu değil, kayıttaki dosyayı); m06 değiştirirse burası güncellenir.
  - Yayının gecikmesi 60 ms (k2 27.11, %90'ı 48–68 ms): kalan ±10 ms 12 m'deki koşan insanda ~0,3°'lik taban yön
    hatası (H28). Ground truth satırı karenin zamanına en yakın satır (≤ 11 ms).
  - Durumda `oynatma` (yalnız kayıttan oynatmada):
    ```json
    "oynatma": {"deneme": "2026-11-28_02-11-31_bi_deneme", "klasor": "/home/.../denemeler/2026-11-28_02-11-31_bi_deneme",
      "durum": "oynuyor", "hiz": "gercek", "kare_no": 1234, "toplam": 3662, "t": 107.972, "t_bas": 66.788,
      "t_son": 188.811, "yayin_gecikmesi_ms": 60.0, "gecikme_kaynagi": "kart",
      "preset": "ground_truth", "preset_kaynagi": "kartta Vision zinciri yok; yön kaynağı sim_yon_paylas → ground truth preset'i",
      "degisen": {"algilayici": "v02_onnx"}, "px4": "kayittan", "px4_kaydi": ["px4.ulg", "px4_2.ulg"],
      "gercek": true, "atlanan": 0, "not": null}
    ```
    `kare_no`: son işlenen karenin videodaki sırası (`kamera_kareler.csv`'nin `kare_no`'su, 0'dan; arayüz aynı videoyu
    kendisi çözer, bu sıradaki kareyi gösterir); üstteki sürüm 1 `kare_no`'su bunun bir fazlası (zincirin sayacı, 1'den).
    `t`: o karenin sim zamanı (gecikme düşülmüş; `t_kare` ile aynı). `durum`: `oynuyor` | `duraklatildi` | `bitti`.
    `gecikme_kaynagi`: `kart` | `yayin_varsayilani` (60 ms) | `yok` (0). `not`: video kameranın boyunda değilse
    büyütüldüğünü söyleyen Türkçe satır, yoksa `null`. `atlanan`: gerçek zaman hızında yetişilemeyen kareler. `px4: "kayittan"`: Takip modu ve Dron
    "o uçuşun kaydı"; `px4_kaydi` kartın ULog'ları.
  - Durumda `karsilastirma` (bir karşılaştırma sürerken ya da bittikten sonra, yenisine dek):
    ```json
    "karsilastirma": {"tur": "kayittan", "yuva": "algilayici", "a": "coco_onnx", "b": "v02_onnx",
      "taban": {"preset": "coco_onnx", "kaynak": "verilen taban: coco_onnx"}, "durum": "calisiyor", "evre": "b", "kare": 5120, "toplam": 7324, "yuzde": 69.9, "kalan_s": 151.0,
      "klasor": "/home/.../karsilastirmalar/2026-11-28_05-10-02_bi_deneme_algilayici_coco_onnx_v02_onnx",
      "mesaj": null, "ozet": null}
    ```
    `taban`: `{"preset": "ground_truth", "kaynak": "<neden>"}` (gereksinim 22). `durum`: `calisiyor` | `bitti` | `hata` |
    `durduruldu`; bitince `sim_ozet`: `{"a": {"recall": 0.99, "false_alarm": 0.0,
    "iou_median": 0.8, "err_median_deg": 0.2, "visible_frames": 2950}, "b": {...}, "b_kacirdi_a_buldu": 1012}` (rota
    kapsamı). Canlıda:
    ```json
    "karsilastirma": {"tur": "canli", "yuva": "pikselden_yon", "a": "govde_dogrultusu", "b": "sim_gercek_yon",
      "durum": "calisiyor", "son": {"a": [0.837, -0.008, 0.546], "b": [0.838, -0.008, 0.545], "fark_deg": 0.07},
      "metrikler": {"window_s": 30, "frames": 412, "fark_median_deg": 0.06, "fark_p95_deg": 0.15, "fark_max_deg": 0.4,
                    "a_err_median_deg": 0.06, "b_err_median_deg": 0.0, "b_ms_median": 0.02}}
    ```
    Canlıda `metrikler`'e iki sayaç (r3 O2, 30.11): `b_errors` (B'nin hata verdiği kare) ve `b_skipped` (B bir önceki
    kareyle meşgulken gelip B'nin almadığı kare: `.py` B kendi sürecinde, A onu beklemez). B kullanılamaz olursa
    (kurulamadı, 1 s cevap vermedi, A'nın yön bloğu değişti) `durum: hata` ve `mesaj` Türkçe neden.
  - Çıktı klasörünün dosyaları (gereksinim 24) ve `kareler.csv`'nin sütunları bu spec'in önerisi; arayüz yazılınca
    m20'de kesinleşir.
- **Durum adresleri** (gereksinim 25): simde 5610 arayüz, 5614 `sim_kayit` (sk'nin seçimi, H23'e eklendi); portlar öneri,
  m20 / m03 kesinleştirir. Listenin **ilk** adresi arayüzündür (kayıttan oynatma yalnız ona yollar).

- **Yeni blok ve preset'i kaydetmek** (gereksinim 27–31; H23 ile aynı yere taşınır; arayüz (m20, ar3) bu biçimi
  okur). İstek zarfı bugünkü gibi (`{"komut": ..., ...}`, cevap `{"tamam", "mesaj", "ayarlar", ...}`); yeni istek adları
  İngilizce (bt / ko'nun `play` ... `compare` üslubu), alanlar bugünkü istekler gibi Türkçe (`yuva`, `ad`, `yol`).
  | istek | alanlar | cevabın ek alanları |
  |---|---|---|
  | `template` | `yuva` (`algilayici` \| `hedef_secici` \| `pikselden_yon`), isteğe bağlı `ad` | `yol`, `yuva`, `kart`; retle `oneri` |
  | `save_as` | `ad`, isteğe bağlı `ustune_yaz` (bool), `aciklama` (tek satır) | `yol`, `sha256`; retle `var`, `oneri` |
  | `save` | isteğe bağlı `ustune_yaz` (bool: dosya açıldıktan sonra değişmişse de yaz) | `yol`, `sha256`; dosya açıldıktan sonra değiştiyse retle `degismis: true`, `zaman` |
  | `revert` | — | `geri_alinan` (satırlar: `slot`, `ad`, `tur`) |
  | `presets` | — | `presetler` (liste) |
  `vision_ayar` sözcükleri: `sablon yon|secici|algilayici [ad]` (zincirsiz), `farkli_kaydet <ad> [ustune_yaz]`,
  `kaydet [ustune_yaz]`, `geri_al`, `presetler` (zincirsiz). `save` değişiklik yokken `tamam: true`, "değişiklik
  yok", `yol` / `sha256` yok. Retlerde `oneri` (boş bir ad), `save_as`'ta dosya varsa `var: true` ve `zaman`
  (dosyanın tarihi); `save`'de dosya açıldıktan sonra değiştiyse `degismis: true` ve `zaman`.
  - Durumda ve cevaplarda `ayarlar.preset` (her pakette; sürüm 2 kalır: `ayarlar`'a ek anahtar, ko'nun `oynatma`'sı
    gibi):
    ```json
    "preset": {"ad": "ground_truth", "kaynak": "git", "etiket": "herkeste aynı",
      "yol": "/home/.../config/tarifler/ground_truth.yaml", "degisti": true,
      "degisen": [{"slot": "pikselden_yon", "ad": "Pikselden yön", "once": "Simin gerçek yönü",
                   "simdi": "Kendi .py dosyam: yon_benim.py@5f0c1a2b3c4d, egim_duzeltme_deg 3",
                   "tur": "yeniden_baslar",
                   "degisen": ["secenek"]}],
      "kaydet": false,
      "kaydet_neden": "'ground_truth' git'teki bir preset (herkeste aynı): üstüne yazılmaz; Farklı kaydet ile kendi adınla kaydet"}
    ```
    `kaynak`: `git` | `kendi` | `dosya` | `deneme`; `etiket`: "herkeste aynı" | "senin" | "dosya" | "kayıttan
    oynatma". `degisen` yalnız `degisti` iken dolu (en çok 4 satır: İnsanı bul, Hedefi seç, Pikselden yön, Gecikme /
    gürültü; Kamera ve PX4'e gönder koşu sırasında değişmez); `tur` Geri al'ın türü; satırın `degisen`'i alan adları
    (`secenek`: başka bir seçenek; `ayarlar.<ad>`: dosyanın bir `AYARLAR` değeri). Metinlerde dosyanın adı
    `ad@sha256'nın ilk 12'si` (durumdaki blok adı gibi): aynı dosya düzeltilip yeniden takılınca da önce / şimdi
    ayrı görünür. `kaydet_neden` `kaydet: true` iken `null`; kendi preset'in değişmemişken "değişiklik yok".
  - `presets`'in her öğesi: `{"ad", "kaynak": "git" | "kendi", "etiket", "aciklama", "yol", "zaman" (kendi dosyanın
    tarihi, ISO; git'te `null`), "gizli" (git'te aynı adlı preset var: bool)}`; önce git'tekiler, sonra kendilerin
    (adla sıralı).
  - Kaydedilen preset (örnek, `~/auto-follow-kayitlar/tarifler/yon_denemesi.yaml`):
    ```yaml
    # Preset: yon_denemesi — senin preset'in (~/auto-follow-kayitlar/tarifler/); vision_zinciri yon_denemesi
    # Kaydeden: vision_zinciri (Farklı kaydet), 2026-11-29 02:41:07; taban: ground_truth (herkeste aynı);
    # Vision commit 1a2b3c4. Elle değiştirilebilir; okuyucu git'teki preset'lerinkiyle aynı.
    ad: yon_denemesi
    aciklama: "ground_truth'dan: Pikselden yön → yon_benim.py"
    profil: sim
    kip: golge
    algilayici: {tur: kusursuz_kutu, gorunen_esigi: 0.5}
    hedef_secici: {tur: en_guvenli}
    pikselden_yon:
      tur: dosya
      yol: ~/auto-follow-bloklar/yon_benim.py
      sha256: 5f0c...e1   # 64 hane
      ayarlar: {egim_duzeltme_deg: 3.0}
    bozucu: {gecikme_ms: 0, her: 1}
    gonderici: {en_eski_s: 0.5}
    ```
  - Olay satırları (`olaylar.txt`, kaynak `vision`): `blok takıldı` · `pikselden_yon: /home/.../yon_benim.py sha256
    <64 hane>` (yerleşike dönüşte `... (preset'in kendi bloğu)`); `preset kaydedildi` · `<yol> sha256 <64 hane>;
    taban <ad> (<kaynak>)`; `geri alındı` · `<slot> (<tür>), ...`.
  - Şablonların yeri (`ornek_bloklar/sablonlar/`), kopyanın adı (`<sözcük>_benim.py`) ve istek adları Claude'un
    önerisi; arayüz yazılınca m20'de kesinleşir.

Standartlarla çözülmemiş gerilimler (m05 karar verir):
- `standards/global/error-handling.md` "eski veriyi tekrar gönderme" der; AF_LOS hedef yokken son geçerli yönü
  `data[5] = 0` ile gönderir (Kurt'un beklediği biçim; PX4 yönü kullanmaz).
- Aynı standart "kare okunamazsa ya da işleme süresi aşılırsa 'hedef yok' gönder" der; kare gelmezse zincirin
  gönderecek bir karesi yoktur ve yaşı 0,5 s'yi geçen mesajı PX4 zaten reddeder (yaş denetimi hedef denetiminden önce).
  Zincir susar; PX4 0,5 s'de veriyi geçersiz sayar, 1 s sonra Hold ister (aynı güvenli sonuç).

## Bağımlılıklar

| Ne | Nerede | Durum |
|---|---|---|
| m10 işlevleri main'de | Vision, Ortatepe'nin PR'ı | PR yok; **H14** |
| Kusursuz kutu yayıncısı (`sim-kutu`) | Autopilot `tez/sim/`, m06 (Ahmet) | **A1** EVET (K9); kt'nin yerel dalında var (`deney/m06-sim-kutu`, `a2c5a481f9`), asıl dala alınmadı |
| Kurt'un AUTO FOLLOW'u simde | yerel `deney/m06-m15-birlesik`, `~/Desktop/Projects/Autopilot-m15-deneme` | var (Adım 42); m06'nın `sim-kutu` commit'i bu dala da alınmalı (yerel, push yok) |
| Simin gerçek yönü (gereksinim 16) | Autopilot `tez/sim/kutu_paylas.py` (`sim_kutu_paylas`), m06 | m06 8 değeri yayınlıyor: yerel dal `deney/m06-acik-bloklar` (`43c06db656` yayın, `bb5e1304af` deneme; simde AF_LOS'la fark 0, 1394 / 1394 kare); asıl dala alınmadı. Sözleşme bu spec'in "Varsayımlar"ında ve çalışma arşivinde `sozlesme_gercek_yon.md`; yayın yokken seçenek "veri yok" der. `ground_truth` ve `ground_truth_gecikmeli` preset'leri bunu ister (§17) |
| PX4'ün kabul / ret sayaçları (PX4'e gönder metrikleri) | PX4 köprüsü, m06 (tasarım §5.6) | yok; metrikte "ground truth yok" |
| Deneme klasörü (kayıttan oynatma, gereksinim 20–22) | m06 `sim_kayit` (k2 `deney/m06-kayit`; sk `deney/m06-sim-kutulari` `d45cebcf39`: kartta `saat.yayin_gecikmesi_ms`, `bloklar.yuvalar`) | var (yerel dallar, asıl dala alınmadı); 51e'den önceki kartlarda gecikme yok: `yayin` videosunda 60 ms varsayılır |
| `sim_kayit`'ın Vision durumunu dinlemesi (gereksinim 25) | m06 `sim_kayit --vision-durum 5614` (sk) | var (yerel dal); Vision tarafı bu spec'le 5614'e de yollar |
| Vision `.venv` | `~/Desktop/Projects/Auto-Follow/Vision/.venv` (`--system-site-packages`) | var (NumPy 2.4.6, OpenCV 5.0.0.93, PyYAML 6.0.3) |

## Ölçütler

Eşikler m01'in işidir (**Karar bekliyor**); burada yalnız ölçülür. "Beklenti" Claude'un tahminidir, geçme şartı değildir.

| Ölçüt | Tanım | Nasıl | Beklenti |
|---|---|---|---|
| Yön farkı | zincirin yönü ile gerçek `los_*` arası açı; insanın tamamı görünürken; ortanca, p95, en çok; zincirin kendi `golge_fark_deg`'i (Ö2) de | gölge, `model_testi` | kutu ortası ile gerçek orta farkından; ortanca < 0,1° |
| "Hedef var" uyuşması | zincirin `hedef` kararı ile `sim-yon`'unki aynı kare zamanlarında | gölge, `model_testi sinirlar` | ~%100 (aynı 0,5 kuralı) |
| Mesaj hızı | gönderilen ve PX4'te alınan AF_LOS [Hz] | etkin, `listener debug_array`, ULog `auto_follow_status` | ~30 Hz (ground_truth kutu modelsiz) |
| Yaş | `data[3]` ortanca, p95; PX4'ün gördüğü gecikme | etkin | `sim-yon`'dan büyük (görüntü taşıma); p1 ön ölçümünde Gazebo → Python ~37 ms |
| Sim hızı | RTF zincirli / zincirsiz; işlemci payı | gölge | ≥ 0,98 (modelsiz) |
| Kurt'un modu | kabul edilen / reddedilen (CHECK_*) örnek, KAYIP_BEKLE sayısı, Hold | etkin, `takip_testi`, `AF_VEL_MAX 5`, `AF_K_FF 1` | ret ~0; `sim-yon`'un `hizli` koşusuna yakın: en az yarısı görüntüde %98,7, ortanca 12,2 m, \|yön\| 3,5° |
| Ground truth preset'i = `sim_yon_paylas` (§19) | açık döngü: kare başına yön farkı, "hedef var / yok" eşleşmesi, gecikme farkı; kapalı döngü: iki yolun Hold anı, görüntüde %, kayıp geçişi, en büyük eğim, RTF | açık döngüde aynı anda iki yol (`model_testi`, `takip_testi`); kapalı döngüde (a) gecikmesiz, (b) 130 ms / her 3, her biri ≥ 2 koşu | tasarımın kabul ölçütü (§5.7): yön farkı < 0,01°, var / yok aynı; (b)'de iki yol da ~35 s'de Hold (g1) |
| Takas | gölge → etkin geçişinde AF_LOS'suz geçen süre; yanlış `.py` dosyasında zincirin sürmesi | etkin | `sim-yon`'u elle durdurup geçmek 1,5 s'yi aşar → Hold (tasarım 3.5 de böyle bekler); QGC'den AUTO FOLLOW yeniden seçilince zincirle sürer. Bozuk dosyada eski blok sürer |

Ölçüm betikleri 4. adıma (m17) kadar p1'inkilerdir (`p1_prototip/olcum/degerlendir.py`, `kapali_ozet.py`; repo dışı);
hangi betiğin hangi sürümüyle ölçüldüğü sonuç belgesine yazılır.

## Açık kararlar

Ayrıntı ve öneriler `planning/karar.md` §6'da: H3 (Vision'a yazma), H11 (sözleşmeler ortak spec mi), H12 (AF_LOS kalıcı mı),
H14 (m10'un PR'ı), H15 (durum ve ayar kanalı nerede kesinleşir), H16 (m10'un SITL doğrulaması bu ölçümle), A1
(`sim-kutu`). Açık bloklar (K12): H23 (durum sürüm 2 ve kataloğun şeması nerede: m20 eki mi, m03 mü), H26
(Ortatepe'nin kartının metni ona okutulsun mu), H28 (kayıttan oynatmada kare zamanı ±10 ms; yayının gecikmesi her
denemede ölçülmüyor, k2'nin 60 ms'i kullanılıyor).

## Kendin dene kuralları

`tasks.md`'deki her "Kendin dene" Ahmet'in kendisinin uygulayacağı adımlardır (koordinatör, 24.11; uygulayıcı ajanlar da
uyar):
- Her satır tek iş yapar; `&&`, `;`, `|` ve uzun bayrak dizileri yok. `/home/ahmet` yerine `~`; kabuk değişkeni yok.
- Klasör gerekiyorsa ayrı satırda `cd ~/...`, sonra kısa komut. Standart kısa komut varsa o: `make px4_sitl
  gz_x500_kamera_35_duz_alan`, `pxh>`'te `commander takeoff` / `commander land`, `sim-yon`, `sim-rota <ad>`; standart
  varken kısayol icat edilmez.
- Yalnız uzun komutla yapılabilen iş Ahmet'e verilmez: uygulayıcı çalıştırıp sonucu gösterir ya da işe kısa bir giriş
  noktası tasarlanır (`vision_zinciri <tarif>`, `vision_ayar <ad> <değer>`).
- Kalkışla biten adımlarda: "QGC'yi Claude açar" yazar; kur.sh gibi hazırlıkları da Claude önceden yapar.
- Her adımın yanında ne görüleceği yazar; sim adımları standart sim (`make px4_sitl gz_x500_kamera_35_duz_alan`) ile.

## Sim yeniden açılınca zincir (14.12)
- **Sorun (04.12, gerçek simli deneme):** zincir açıkken sim kapatılıp yeniden açılırsa zincir yön göndermiyor (gölge kipte 744 / 744, active kipte 609 / 609 ret). AUTO FOLLOW 2–3 sn'de Hold'a dönüyor. Arayüz uyarmıyor. Bugünkü çare: Durdur → Başlat → Active mode. Kılavuz bu yüzden simi kapatmadan önce zinciri durdurtuyor.
- **Aday düzeltmeler** (birim testleri geçti, simde denenmedi; arşiv dallarında):
  - Zincir: `e36746f` (`arsiv/m12-sim-saati`). Yeni sim fark edilir, eskisi unutulur, zincir gölge kipe geçer.
  - Arayüz (m20): `feb089a` (`arsiv/m20-olay-satiri`). Zincir active kipten kendiliğinden çıkınca Olaylar'a bir satır yazılır ("sim yeniden başladı").
  - İkisi de eski bir tabandan. Bugünkü kodda (ör. 13.12'deki "duran zincir" düzeltmesi) uyarlanması gerekebilir.
- **Kabul ölçütleri:**
  1. Zincir açıkken sim kapatılıp açılınca zincir takılı kalmaz: yeni simi fark eder, gölge kipe geçer, yön mesajları reddedilmez. Active kip yeniden seçilince takip çalışır.
  2. Zincir active kipten kendiliğinden çıkınca arayüz Olaylar'a nedeniyle bir satır yazar. Arayüzün kendi istediği geçişte yazmaz.
  3. Önce eski kodda düşen testler, sonra düzeltme. Vision pytest ve arayüz ctest geçer, ruff temiz, derleme uyarısı 0.
  4. Gerçek simde bir kez denenir (başsız, ayrı `GZ_PARTITION`, kilit altında): zincir açıkken sim kapatılır ve açılır. Gönderilen ve reddedilen mesaj sayıları buraya yazılır.
  5. Aynı simde zincirin olağan davranışı değişmez.
- Yalnız simdeki zinciri ilgilendirir. Gerçek uçuşta Pi'de Ortatepe'nin programı koşar (06.12 kararı). Ortatepe'nin algılama kodu değişmez.
- **Nasıl yapılacağı** uygulayana bırakıldı. Daha iyi bir yol bulunursa o uygulanır, gerekçesi buraya yazılır.
- **Yapılan (14.12, dal `ozellik/m12-sim-yeniden-baslatma`):**
  - `e36746f`, `bcb6575` ve `feb089a` bugünkü koda elle uyarlandı.
  - Kural: yalnız Gazebo kaynağında, art arda 3 kare en yeni kareden 2 sn'den çok gerideyse sim yeniden başlamıştır. Zincir o zaman eski karelerin geçmişini, gecikme kuyruğunu, eski simin kutularını ve gölge karşılaştırmasını unutur. Active mode'daysa (ya da active mode'a geçiş sürüyorsa) shadow mode'a geçer. Olayı terminale, `olaylar.txt`'ye ve durumun `son_olay`'ına yazar.
  - Arayüz: kendiliğinden olan active → shadow geçişinde Olaylar'a satır yazar. Neden "sim yeniden başladı" ise satır sarıdır, sim saatini ve yapılacak işi söyler. Arayüzün kendi isteğinde, Durdur'da, yeni zincir sürecinde satır yazılmaz.
  - **Uyarlama:** 13.12'den beri kamera, kaynak başka bir kamera söyleyince denetleniyor. Bu yüzden yeni sim fark edilince "denetlenen kamera" da unutulur ve yeni simin kamerası, eskisiyle aynı olsa bile denetlenir. Böylece yanlış bir kamera "bilinmiyor" diye active mode'a geçemez.
- **Gerekçe:** daha küçük yol (yalnız göndericide son kareyi unutmak) gecikme kuyruğundaki eski kararı, eski kutuları ve kullanıcı bilmeden süren active mode'u çözmüyor. Kare saatine bakmak, PX4'e ya da saat konusuna ek bir bağ istemiyor.
- **Ölçüm (gerçek sim, 14.12, örnek 44):**
  - Yeni sim sim saatinin 1,2. sn'sinde fark edildi, yalnız 2 karar reddedildi. Yeni simde shadow'da 741 karar, 0 ret.
  - Active yeniden seçilince 1034 gönderildi, 0 ret; AUTO FOLLOW 30 sn Hold'suz.
  - Olaylar'da sarı satır bir kez.
  - Sim 1'de olağan davranış: 773 karar, 735 gönderildi, 0 ret.
- **Kılavuz:** "simi kapatmadan zinciri durdur" artık zorunlu değil. Önerilen Bölüm 6 satırı rapordadır (`Deneme/2026-12-14-sim-yeniden-baslatma/rapor.md`).
- **Bağımsız inceleme (14.12):** engel yok; ORTA 1, KÜÇÜK 4, şüphe 2 (rapor çalışma arşivi: `2026-12-14-sim-yeniden-baslatma-incelemesi`, repoda değil).
  - ORTA (düzeltildi): gölge uyarısı açıkken sim yeniden başlar ve active mode yeniden seçilirse zincir `sayi(None)` ile çöküyordu. Aynı çöküş insan pencereden (10 sn) uzun süre kareden çıkınca da oluyordu. Düzeltme: `GolgeKarsilastirma.sifirla()` uyarıyı da kapatır (uyarı unutulan değerler içindi); pencerede yeterli değer yokken süren uyarı active cevabında sayısız yazılır.
- **Bilinen sınırlar:**
  - Eski sim 2 sn'den kısa sürdüyse yeniden başlama anlaşılmaz; active mode yeni sime taşınır (sahte veriyle 23 AF_LOS).
  - Sim açılıp ilk kareler gelmeden seçilen active mode ilk karelerde geri alınır: active mode'u kamera görüntüsü geldikten sonra seç.
  - Zincir zaten shadow mode'dayken sim yeniden başlarsa arayüzde satır çıkmaz (spec'e uygun; `olaylar.txt`'de var).

## "Hedef yok"u bekletme (deneme seçeneği, 25.12.2026)

- **Neden:** gerçek model görüntüdeki insanı bazı karelerde kaçırıyor. Zincir her birinde "hedef yok" gönderince AUTO FOLLOW fren yapıyor ve uzaklaşan insanı bırakıyor (Autopilot `agent-os/specs/2026-12-24-m06-mod-acma/sonuc.md`).
- **Seçenek:** `gonderici.yok_bekletme_s` [sn, 0–1]. Yönü olan son kareden bu süre geçmeden gelen kutusuz karenin kararı "yok" yerine "bekle" olur; mesaj gitmez.
- **Varsayılan bugünkü davranış:** anahtar yazılmazsa ya da 0 ise hiçbir şey değişmez. Ortak preset'lerin hiçbirinde yok; varsayılan ayarlara da eklenmedi, bu yüzden kaydedilen preset'ler aynı kalır.
- **Varsayım:** kural ve değeri Pi ↔ Pixhawk arayüzüne aittir (ortak spec m05 yazılmadı). Ölçümü Autopilot `2026-12-25-m06-hedef-yok-bekletme`.
- **Sınır:** arayüzdeki "PX4'e gönder" kartı bu ayarı göstermez; zincir açılışta bir satır yazar.
