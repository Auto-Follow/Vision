# Specification: m12 — Vision zinciri ve AF_LOS gönderici

Yol haritası maddesi: **m12**. Dal `ozellik/m12-vision-zinciri`, PR `[M12] Vision zinciri ve AF_LOS gönderici`.
Kaynaklar: `planning/requirements.md` (bu spec onunla çelişirse o geçerlidir), `planning/karar.md` (kapsam kararı; m08 ve
m11 ile ilişki). Modül, dosya ve komut adları **öneridir**; işi yapan kişi değiştirebilir, değiştirirse `tasks.md`'ye
yazar (ekip kuralı: adları işi yapan belirler).

## Goal

Laptop'ta (sim) ve Raspberry Pi 5'te (gerçek uçuş) aynı kodla çalışan, bloklardan oluşan tek bir program kurmak:
kare → algılama → hedef seçimi → pikselden yön → `AF_LOS`. İlk olarak simin kusursuz kutusu ve Yusuf Ortatepe'nin m10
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
  `vision-zinciri` (çalıştırır) ve `vision-ayar` (çalışan zincirin ayarını canlı değiştirir, gereksinim 8).
- `vision-zinciri <tarif>`: `<tarif>` git'teki bir tarifin adı (`config/tarifler/<ad>.yaml`) ya da bir YAML yolu.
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
- Git'teki tarifler hep `kip: golge` ile gelir; etkin kip bilinçli bir adımdır (`--etkin` ya da `vision-ayar kip etkin`).
  Bu spec'te tek tarif: `kusursuz` (sim, kusursuz kutu, basit seçici, m10 yönü).
- Profiller `config/profil/sim.yaml` ve `config/profil/pi.yaml`: kare kaynağı türü ve değerleri (simde dünya `duz_alan`,
  dron `x500_kamera_35_0`, görüntü / `camera_info` / saat / kusursuz kutu konularının adları), kamera profili (m10'un
  `config/kamera/sitl.yaml` / `pi.yaml`), MAVLink bağlantısı, saat türü (`sim` | `monotonic`), izinli algılayıcı
  türleri, bozucuya izin, takas kilidi (`yok` | `arm`), gölgede dinleme, durum ve komut adresleri, kayıt klasörü.
- Göreli yollar Vision deposunun köküne göredir (kod kendi deposunun `config/` klasörünü bulur, deponun dışına çıkmaz:
  kural 7); `~` açılır. Model dosyaları depo dışındadır (kural 9).

**3. Blok sözleşmeleri** (eksen ve birimler "Varsayımlar"da)
- `Kare`: `resim` (Y × G × 3, `uint8`, **RGB**, salt okunur), `t_cekim` [s, kaynağın saati], `kare_no` (artan),
  `atlanan` (bundan önce atılan kare sayısı).
- `Kutu`: `u0, v0, u1, v1` [px, tam çözünürlük, sol üst köşe orijin, u sağa v aşağı], `guven` [0..1]; 0 ≤ u0, u1 − u0 ≥ 1,
  u1 ≤ G (v için de aynı); sonlu sayılar. Denetimi geçmeyen kutu o karede hata sayılır.
- Algılayıcı: `algila(kare) → list[Kutu]` (güvene göre azalan); `kare_gerekli` bayrağı (kusursuz kutu `False`: piksel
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
- Yerleşik blok `ortatepe_m10`: `kamera_modeli_yukle(<kamera profili>)`, `bbox_merkezi`, `pikselden_govde_dogrultusu`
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
- **Gölge karşılaştırması (Ö2, ana oturumun 27.11 kararı; s2'nin önerisi).** Profilde kusursuz kutu konusu varsa (yalnız
  `sim`) zincir, algılayıcısı ne olursa olsun, o konuyu ayrıca dinler ve her işlenen karede `golge_fark_deg`'i yazar:
  zincirin bu karedeki yönü ile **m10'un** (`ortatepe_m10`, profilin kamerası) aynı karenin gerçek kutusunun ortasından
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
- `vision-ayar` terminal yüzüdür: `vision-ayar` (şu anki ayarlar), `vision-ayar gecikme 80`, `vision-ayar her 2`,
  `vision-ayar gorunen 0.7`, `vision-ayar kip etkin`, `vision-ayar secici <dosya>`, `vision-ayar yon <dosya>`,
  `vision-ayar algilayici <dosya>` (`yerlesik` eskisine döner), `vision-ayar kayit <klasör>` (`varsayilan`: profilin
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
- Kayıt klasörü: profildeki kök (varsayılan `~/auto_follow_kayitlar/vision/`) + `<YYYY-MM-DD_HH-MM-SS>_<tarif>/`;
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

## Visual Design

**`planning/visuals/01-uc-katman-bloklar.png`**
- Zincirin altı bloğu: kare kaynağı, algılayıcı, hedef seçici, pikselden yön, bozucu, gönderici; bu spec hepsinin
  sözleşmesini ve kusursuz kutu, basit seçici, m10 yönü, bozucu ve gönderici seçeneklerini kurar.
- "Gerçekte değişir" etiketli iki blok (kare kaynağı, algılayıcı) profille değişir; geri kalanı aynı kod.
- Üst katman (yön kaynağı yuvası, 14540'ta yalnız biri) zincirin dışındadır: süreç takasını m20 yapar.

**`planning/visuals/02-blok-takma-akisi.png`**
- Dosya seç → ayrı süreçte sına → geçti: kare sınırında takılır, ad + sha256 kayda; geçmedi: "HATA: neden", eski blok
  sürer. Gereksinim 9 ve `vision-ayar` bu akışı uygular.

**`planning/visuals/03-golge-kipi.png`**
- Gölgede zincir göndermez, yalnız kaydeder; `sim-yon` uçurur; ikisi aynı sim saatinde. Gereksinim 7 ve 10.

## Existing Code to Leverage

**p1 prototipi (`Follow/3_m06_Simulasyon/Bloklar_Arastirmasi/p1_prototip/`)**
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
- Deneme klasörü, kamera videosu, Gazebo kaydı, `ozet`, `karsilastir` (4. adım, m17).
- Simin kusursuz kutu yayıncısı (m06, Autopilot; bu spec'in bağımlılığı, kodu Vision'a girmez).
- PX4 tarafı, Kurt'un parametreleri (m15, m16); ICD, eksen ve haberleşme tanımları (m03–m05).
- Tutum telafisi ve gecikme telafisi (m10'un (a) kararı; Kurt'a soru tasarım 10.5).
- `.pt` → `.onnx` çevirme (Ultralytics'in kendi `export` komutu, m08 notu).
- Pi'de gerçek koşu ve Pi kamerasının renk sırası doğrulaması (m23).
- Yer istasyonuna görüntü ya da durum aktarımı ağ üzerinden (m24).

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
- **AF_LOS** (H12): gereksinim 7'deki biçim; "hedef var" kusursuz kutuda görünen pay ≥ 0,5; hedef yokken son geçerli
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
- **Kayıt sütunları**: p1 ve k1'den; 4. adım (m17) deneme klasörünü kurarken kesinleşir.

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
| Vision `.venv` | `~/Desktop/Projects/Auto-Follow/Vision/.venv` (`--system-site-packages`) | var (NumPy 2.4.6, OpenCV 5.0.0.93, PyYAML 6.0.3) |

## Ölçütler

Eşikler m01'in işidir (**Karar bekliyor**); burada yalnız ölçülür. "Beklenti" Claude'un tahminidir, geçme şartı değildir.

| Ölçüt | Tanım | Nasıl | Beklenti |
|---|---|---|---|
| Yön farkı | zincirin yönü ile gerçek `los_*` arası açı; insanın tamamı görünürken; ortanca, p95, en çok; zincirin kendi `golge_fark_deg`'i (Ö2) de | gölge, `model_testi` | kutu ortası ile gerçek orta farkından; ortanca < 0,1° |
| "Hedef var" uyuşması | zincirin `hedef` kararı ile `sim-yon`'unki aynı kare zamanlarında | gölge, `model_testi sinirlar` | ~%100 (aynı 0,5 kuralı) |
| Mesaj hızı | gönderilen ve PX4'te alınan AF_LOS [Hz] | etkin, `listener debug_array`, ULog `auto_follow_status` | ~30 Hz (kusursuz kutu modelsiz) |
| Yaş | `data[3]` ortanca, p95; PX4'ün gördüğü gecikme | etkin | `sim-yon`'dan büyük (görüntü taşıma); p1 ön ölçümünde Gazebo → Python ~37 ms |
| Sim hızı | RTF zincirli / zincirsiz; işlemci payı | gölge | ≥ 0,98 (modelsiz) |
| Kurt'un modu | kabul edilen / reddedilen (CHECK_*) örnek, KAYIP_BEKLE sayısı, Hold | etkin, `takip_testi`, `AF_VEL_MAX 5`, `AF_K_FF 1` | ret ~0; `sim-yon`'un `hizli` koşusuna yakın: en az yarısı görüntüde %98,7, ortanca 12,2 m, \|yön\| 3,5° |
| Takas | gölge → etkin geçişinde AF_LOS'suz geçen süre; yanlış `.py` dosyasında zincirin sürmesi | etkin | `sim-yon`'u elle durdurup geçmek 1,5 s'yi aşar → Hold (tasarım 3.5 de böyle bekler); QGC'den AUTO FOLLOW yeniden seçilince zincirle sürer. Bozuk dosyada eski blok sürer |

Ölçüm betikleri 4. adıma (m17) kadar p1'inkilerdir (`p1_prototip/olcum/degerlendir.py`, `kapali_ozet.py`; repo dışı);
hangi betiğin hangi sürümüyle ölçüldüğü sonuç belgesine yazılır.

## Açık kararlar

Ayrıntı ve öneriler `planning/karar.md` §6'da: H3 (Vision'a yazma), H11 (sözleşmeler ortak spec mi), H12 (AF_LOS kalıcı mı),
H14 (m10'un PR'ı), H15 (durum ve ayar kanalı nerede kesinleşir), H16 (m10'un SITL doğrulaması bu ölçümle), A1
(`sim-kutu`).

## Kendin dene kuralları

`tasks.md`'deki her "Kendin dene" Ahmet'in kendisinin uygulayacağı adımlardır (koordinatör, 24.11; uygulayıcı ajanlar da
uyar):
- Her satır tek iş yapar; `&&`, `;`, `|` ve uzun bayrak dizileri yok. `/home/ahmet` yerine `~`; kabuk değişkeni yok.
- Klasör gerekiyorsa ayrı satırda `cd ~/...`, sonra kısa komut. Standart kısa komut varsa o: `make px4_sitl
  gz_x500_kamera_35_duz_alan`, `pxh>`'te `commander takeoff` / `commander land`, `sim-yon`, `sim-rota <ad>`; standart
  varken kısayol icat edilmez.
- Yalnız uzun komutla yapılabilen iş Ahmet'e verilmez: uygulayıcı çalıştırıp sonucu gösterir ya da işe kısa bir giriş
  noktası tasarlanır (`vision-zinciri <tarif>`, `vision-ayar <ad> <değer>`).
- Kalkışla biten adımlarda: "QGC'yi Claude açar" yazar; kur.sh gibi hazırlıkları da Claude önceden yapar.
- Her adımın yanında ne görüleceği yazar; sim adımları standart sim (`make px4_sitl gz_x500_kamera_35_duz_alan`) ile.
