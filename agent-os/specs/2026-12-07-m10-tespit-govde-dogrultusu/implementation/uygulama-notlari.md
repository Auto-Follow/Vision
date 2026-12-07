# Uygulama notları: m10 — Tespit çıktısının body frame görüş doğrultusuna dönüştürülmesi

Bu dosya `tasks.md`'deki görev gruplarını uygularken alınan kararları, gerekçelerini, karşılaşılan sorunları ve eklenen test sayılarını tutar. Her görev grubu kendi bölümünü, kendi commit'inde bu dosyanın sonuna ekler.

- Öneri adlardan farklı bir ad seçilirse ilgili bölümde not edilir. `spec.md` Grup 10'da bu notlara göre güncellenir.
- Pi'de yapılan ölçümler ve masa testi sonuçları `pi-dogrulama.md`'ye yazılır (Grup 9).
- Spec'teki "Varsayımlar" burada da varsayım olarak anılır; kesinleşmiş gibi yazılmaz.

---

## Görev Grubu 1: İç parametre ölçeği, montaj eğimi ve gövde açıları

Değişen dosyalar: `src/vision/kamera_modeli.py`, `src/vision/gorus_dogrultusu.py`, `tests/test_kamera_modeli.py`, `tests/test_gorus_dogrultusu.py`.

### Seçilen adlar

Önerilen adların hepsi aynen kullanıldı.

| Öneri | Seçilen | Yer |
|---|---|---|
| `EN_BOY_ORANI_TOLERANSI` | `EN_BOY_ORANI_TOLERANSI: float = 1e-3` | `kamera_modeli.py` |
| `ic_parametreleri_olcekle(ic, genislik, yukseklik)` | aynı | `kamera_modeli.py` |
| `montaj_egimini_ayarla(montaj, egim_der)` | aynı | `kamera_modeli.py` |
| `govde_acilari_der(govde)` | aynı, `-> tuple[float, float]` (azimut, yükseliş) | `gorus_dogrultusu.py` |

Eğim aralığı için modüle özel bir sabit eklendi: `_EGIM_ARALIGI_DER = (0.0, 90.0)`.

### Kararlar

- **Bağımlılıklar:** Yeni import yok. Üç fonksiyon yalnızca m10 dataclass'larını, NumPy'ı ve standart kütüphaneyi (`math`) kullanır. İki modülü import etmek yalnızca `vision.kamera_modeli` ve `vision.gorus_dogrultusu`'nu yükler; tespit ve donanım modülleri yüklenmez. SITL tarafı (madde 8, 18) bu fonksiyonları tespit yığını olmadan kullanabilir.
- **İmzalar:** `pikselden_govde_dogrultusu` ve `kamera_modeli_yukle` değişmedi. Kaynak dosyalarda yalnızca ekleme var; mevcut hiçbir satır silinmedi.
- **`ic_parametreleri_olcekle`:**
  - Formül spec'teki gibidir; her eksen kendi ölçeğini kullanır. Distorsiyon katsayıları aynen kalır, yeni nesne kurulur.
  - Hedef boyutlar bölmeden önce mevcut `_pozitif_tam_sayi` ile doğrulanır: bool, kesirli sayı ve ≤ 0 reddedilir. `ic` doğru tipte değilse `ValueError` verilir. Bu, `KameraModeli.__post_init__`'teki tip hatası üslubuyla aynıdır.
  - Tolerans s_x'e göre görelidir (spec formülü). 2304x1296 profil için 1920x1081 ≈ 9.26e-4 kabul edilir; 1920x1082 ≈ 1.85e-3 ve 1920x1088 ≈ 7.41e-3 reddedilir.
  - Hata mesajı profil boyutunu, hedef boyutu, ölçülen farkı ve toleransı yazar. Ne yapılacağını da söyler: aynı en-boy oranlı bir boyut kullanın ya da o boyutta kalibre edip profili güncelleyin.
  - Piksel-merkezi kuralı docstring'de varsayım olarak yazıldı (ortak spec madde 3). İki görüntünün aynı görüş alanını gösterdiği de varsayım olarak yazıldı; bu, açılıştaki ScalerCrop kontrolüyle sınanacak (Grup 4 ve 6).
- **`montaj_egimini_ayarla`:**
  - Değer önce mevcut `_gercek_sayi("egim_der", ...)` ile doğrulanır: bool, metin, `None`, NaN ve inf reddedilir. Sonra [0, 90] aralığı kontrol edilir. İki mesaj da `egim_der` adını içerir.
  - Grup 2'deki `donusum.kamera_egimi_der` aynı aralığı ayar katmanında ayrıca doğrulayacak. İki katmanlı doğrulama bilinçlidir: fonksiyon ayar katmanı olmadan da güvenli kullanılabilir (ör. SITL).
  - Pozitif pitch'in optik ekseni yukarı kaldırdığı docstring'de varsayım olarak yazıldı.
- **`govde_acilari_der`:**
  - Spec'teki formüller kullanıldı: azimut = atan2(y, x), sağ pozitif; yükseliş = atan2(−z, √(x² + y²)), yukarı pozitif.
  - Vektörün birim olması gerekmez, çünkü açılar normdan bağımsızdır.
  - **Spec'e ek kural:** Sıfır vektör `ValueError` verir. Yönü tanımsızdır; (0, 0) döndürülseydi "tam ileri" gibi görünürdü.
  - Doğrultu dik yukarı ya da aşağıysa (x = y = 0) azimut tanımsızdır ve 0 döner; bu docstring'e yazıldı. Azimut aralığı [−180, 180]'dir.
  - Girdi doğrulaması modülün `bbox_merkezi` üslubunu izler. Eleman hataları `govde[i]` adıyla bildirilir.
  - Açıların gövdeye göre olduğu, yere göre olmadığı ve attitude kullanılmadığı (seçenek a) docstring'e ve modül docstring'ine yazıldı.
- **−0.0 yerine 0.0:** `montaj_egimini_ayarla` eğim 0'da pitch'i, `govde_acilari_der` ise z = 0'da yükselişi −0.0 olarak üretiyordu (ör. `atan2(-0.0, 1.0)`). İkisinde de sonuca `+ 0.0` eklenir.
  - Gerekçe: JSONL başlığında (Grup 4, 7) ve overlay metninde (Grup 5, `"yk -0.0"`) "−0.0" görünmesin. Değer sayısal olarak değişmez.
  - Testlerde `math.copysign` ile doğrulandı.
- **Modül docstring'leri:** `kamera_modeli.py`'ye ölçek ve eğim fonksiyonlarını anlatan bir paragraf, `gorus_dogrultusu.py`'ye açıların gövdeye göre olduğunu söyleyen bir paragraf eklendi. İki modül de ASCII Türkçe üslupta kaldı (Türkçe karakter yok; `grep -P '[^\x00-\x7F]'` boş).

### Distorsiyonlu eşdeğerlik testindeki eşik

Test (`test_olceklenmis_model_ayni_fiziksel_nokta_icin_ayni_dogrultuyu_verir`) 2304x1296 modeli ile 1920x1080'e ölçeklenmiş modeli dokuz noktada karşılaştırır: dört köşe, dört kenar ortası ve merkez. Aynı fiziksel nokta u₂ = (u₁ + 0.5)·1.2 − 0.5 ile bulunur. Burada 1.2 = 2304/1920 = 1296/1080, yani 1/s_x'tir; v için de aynı formül kullanılır.

| Profil | Eşik | Ölçülen en büyük fark (laptop, OpenCV 5.0) |
|---|---|---|
| Distorsiyonsuz | 1e-9 rad (spec) | 1.1e-16 rad |
| `ILIMLI_DISTORSIYON` | **1e-8 rad** | 4.3e-10 rad |

Distorsiyonlu eşiğin gerekçesi:
- İki model de `cv2.undistortPoints`'i EPS = 1e-6 piksel geri yansıtma hatasına kadar yineler (`DISTORSIYON_GIDERME_KRITERI`).
- Köşelerde bozulmamış normalize yarıçap r ≈ 0.78'dir. Distorsiyon Jakobiyeninin en küçük tekil değeri buradaki radyal türevdir: 1 + 3k₁r² + 5k₂r⁴ + 7k₃r⁶ ≈ 0.90.
- Bu yüzden model başına doğrultu hatası en çok ~1e-6 / (0.9·fx) rad olur: 1920 modelinde (fx ≈ 1478) ~7.5e-10, 2304 modelinde (fx ≈ 1774) ~6.3e-10. İkisinin toplamı en çok ~1.4e-9 rad'dır.
- 1e-8 rad bu sınırı ~7 kat payla kapsar. Sınır EPS sonlandırmasından gelir; bu yüzden platforma bağlı yineleme farklarına (Pi'de aarch64) takılmaz.
- Eşik gerçek bir formül hatasını rahatça yakalar. Yarım piksel kaydırması unutulsaydı (cx' = cx·s), principal point'te fark 8.0e-5 rad olurdu (ölçüldü; eksen başına 0.083 piksel). Bu, eşiğin ~8000 katıdır.
- tasks.md'deki örnek eşik 1e-6 rad'dı. Analitik sınır izin verdiği için daha sıkı bir eşik seçildi.

Eşdeğerlik testinde montaj pitch'i −0.610865 rad'dır. Rotasyon iki modelde aynı olduğu için sonucu etkilemez; yalnızca testin eğik montajda da geçerli olduğunu gösterir.

### Testlerdeki diğer seçimler

- **Eğim:** Beklenen doğrultular 3 ondalıklı değerlerle değil, tam değerlerle (cos 35°, sin 35°, √0.5) ve 1e-9 toleransla karşılaştırılır. Spec'teki (0.819, 0, 0.574) ve (0.707, 0, 0.707) bunların yuvarlanmışıdır.
- **Yükseliş = −eğim:** Bu kontrol eğim testinde, aynı principal point doğrultusu üzerinde yapılır (0, 35, 45 ve 90 için). Azimut 90°'de tanımsız olduğu için orada kontrol edilmez. Azimut ve işaret kuralı ayrı açı testinde sınanır.
- **Geçersiz eğim:** tasks.md listesine (−0.1, 90.1, NaN, inf, `True`, `"35"`) `None` da eklendi.
- **Geçersiz boyut:** En-boy testinin parametrelerine sıfır yükseklik ve kesirli genişlik eklendi.

### Karşılaşılan sorunlar

Önemli bir sorun çıkmadı. `test_gorus_dogrultusu.py`'de `SIN35`/`COS35` yoktu (yalnızca `test_kamera_modeli.py`'de vardı). Bunlar ilk yazımda parametrize dekoratöründen sonra tanımlandığı için toplama (collection) hatası verdi. Sabitler yeni test bloğunun başına taşındı.

### Testler

- 8 yeni test fonksiyonu yazıldı; parametrelerle 34 test örneği oluşur.
  - `tests/test_kamera_modeli.py`: 4 fonksiyon, 13 örnek. Kapsadıkları: ölçek değerleri, en-boy toleransı ve geçersiz boyut, eğimin roll/yaw/ötelemeyi koruması, geçersiz eğim.
  - `tests/test_gorus_dogrultusu.py`: 4 fonksiyon, 21 örnek. Kapsadıkları: ölçekli/ölçeksiz eşdeğerlik, eğimde principal point ve yükseliş, açıların değeri ve işareti, geçersiz vektör.
- Mevcut test fonksiyonları değişmedi. Yalnızca importlar ve `test_gorus_dogrultusu.py`'nin modül docstring'i güncellendi.
- Grup testleri (`.venv/bin/pytest -q tests/test_kamera_modeli.py tests/test_gorus_dogrultusu.py`): 109 geçti. Grup öncesi 75 testti.
- Commit öncesi tam kontrol (`ruff format`, `ruff check`, `pytest -q`): 251 geçti, 1 atlandı. Grup öncesi 217 geçti, 1 atlandı.

---

## Görev Grubu 2: `donusum` ayar bölümü, profil yolu kuralı ve config notları

Değişen dosyalar: `src/vision/tespit_ayarlari.py`, `config/tespit/pi.yaml`, `config/kamera/pi.yaml`, `tests/test_tespit_ayarlari.py`.

### Seçilen adlar

Önerilen adlar aynen kullanıldı.

| Öneri | Seçilen | Yer |
|---|---|---|
| `DonusumBolumu` | aynı; alanlar `kamera_profili: Path`, `kamera_egimi_der: float` | `tespit_ayarlari.py` |
| `TespitAyarlari.donusum` | aynı | `tespit_ayarlari.py` |
| (öneri yok) yol kuralı yardımcısı | `_profil_yolunu_coz(ayarlar, ayar_dosyasi)`, modüle özel | `tespit_ayarlari.py` |

`donusum` hem dataclass'ta hem `config/tespit/pi.yaml`'da en sona, `ekran`'dan sonraya kondu. Gerekçe: `ayarlar_sozlugu` alan sırasıyla yazar; böylece mevcut bölümlerin JSONL başlığındaki ve `BASLA` satırındaki sırası değişmez.

### Kararlar

- **Doğrulama:** `__post_init__` mevcut `_yol` ve `_sayi(..., 0.0, 90.0)` yardımcılarını kullanır. Bool, metin, NaN ve inf `_sayi` tarafından reddedilir. Mesajlar `_olustur` sayesinde alan yoluyla başlar: `donusum.kamera_egimi_der 0 ile 90 arasında olmalı`, `... sonlu olmalı`, `... sayı olmalı`.
  - Aynı aralığı Grup 1'deki `montaj_egimini_ayarla` da denetler. İki katmanlı doğrulama bilinçlidir (Grup 1 notu).
- **`--ayarla` ile yol alanı:** `_metin_alani_mi` `Path` tipini metin sayar. Bu yüzden yeni alan YAML'den geçirilmez; kod değişikliği gerekmedi. Bir testte `--ayarla donusum.kamera_profili=123` sayıya dönmeden `config/tespit/123` olur.
- **Yol kuralının yeri:** `ayarlari_yukle`'nin tek dönüş noktasında `_profil_yolunu_coz` çağrılır. Değişiklik olsa da olmasa da her sonuç bu yardımcıdan geçer; değişiklik yokken kullanılan erken `return` kaldırıldı.
  - Klasör, `realpath(ayar dosyası)`'nın üst klasörüdür.
  - `~` dataclass'ta (`_yol`) zaten genişletilmiştir. Göreli yol klasörle birleştirilir; mutlak yol birleştirmede kendisi kalır.
  - `ayarlari_argumanlardan_yukle` `ayarlari_yukle`'yi çağırdığı için kural kısa bayraklarla da geçerlidir; ayrıca kod yazılmadı.
- **`ayarlari_dogrula`:** Dosya bağlamı olmadığı için göreli yolu çözmez; bu docstring'e yazıldı ve testte gösterildi. `ayarlar_sozlugu` çıktısındaki yol mutlak olduğundan JSON gidiş-dönüşünde değişmez.
- **Profilin varlığı** burada denetlenmez. Bu iş açılıştadır (Grup 4 ve 6).
- **Kural yalnızca `donusum.kamera_profili` içindir.** HEF, JSONL ve kayıt kökü yolları eskisi gibi yalnızca `~` genişletilerek tutulur. Mevcut `ModelBolumu._listedeki_model`'deki `resolve()` karşılaştırmasına dokunulmadı.

### Normalize yöntemi: `os.path.realpath`

| Yöntem | Davranış | Sonuç |
|---|---|---|
| `os.path.normpath` | `..`'yu metin olarak siler. `config/tespit` sembolik bağlı bir klasörse `..` bağın kendi üst klasörüne çıkar; çekirdek ise hedefin üst klasörüne çıkar. Kaydedilen yol ile açılan dosya farklı olabilir (Python belgelerinin de uyarısı). | seçilmedi |
| `Path.resolve()` | Çekirdekle aynı çözümleme. Ama Python 3.12'de `strict=False` iken bağ döngüsünde `RuntimeError` verir (laptopta 3.12.3 ile denendi); 3.13 vermez. Davranış iki sürümde farklı olurdu. Ayrıca `calistir` ayar yüklerken yalnızca `ValueError`'ı yakaladığı için (çıkış kodu 2) bu `RuntimeError` yakalanmadan yükselirdi. | seçilmedi |
| `os.path.realpath` | `resolve()` ile aynı çözümleme; 3.12'de de 3.13'te de hata vermez. Döngü varsa profil açılırken `OSError` olur; Grup 4 bunu `DonusumAyarHatasi`'na (çıkış kodu 2) çevirecek. | **seçildi** |

- Ayar dosyasının kendisi bir sembolik bağsa gerçek dosyanın klasörü esas alınır. Gerekçe: profil, gerçek ayar dosyasıyla birlikte taşınır (spec'teki taşınabilirlik gerekçesi). Örneğin `~/kisayol.yaml → .../config/tespit/pi.yaml` bağıyla `../kamera/pi.yaml` yine repodaki profili gösterir.
- **Bedeli:** Sembolik bağ içeren bir yol gerçek yoluna çevrilerek saklanır; JSONL başlığı ve `BASLA` satırı da bu yolu yazar. Profil dosyasının kendisi bir bağsa başlıkta hedefin adı görünür. sha256 aynı dosyadan hesaplanacağı için başlık kendi içinde tutarlı kalır.
- **Spec yorumu:** Spec "mutlak yol olduğu gibi kullanılır" der. Bu, "ayar klasörüyle birleştirilmez" anlamında uygulandı; normalize ise tek kural olarak bütün yollara uygulanır. Bağ içermeyen bir mutlak yol aynen kalır (testte `tmp_path` yolu).
- Repoda ve Pi kurulumunda (servis: `WorkingDirectory=%h/Desktop/Projects/Auto-Follow/Vision`, `--ayar config/tespit/pi.yaml`) sembolik bağ yoktur. Orada üç yöntem de aynı sonucu verir.

### Config dosyaları

- **`config/tespit/pi.yaml`:** `donusum` bölümü (`kamera_profili: ../kamera/pi.yaml`, `kamera_egimi_der: 35`) en sona eklendi. Yorum bloğunda şunlar var:
  - montaj kademeleri 30/35/40/45° ve `--ayarla donusum.kamera_egimi_der=40` örneği;
  - kamera yönü kuralı (roll 0 varsayımı, ters montajda `kamera.dondur_180: true`, yapılmazsa y ve z işaretlerinin ters çıkması) ve masa testi için `--ayarla kamera.dondur_180=true`;
  - yol kuralı: yanlış örnek (`config/kamera/sitl.yaml` → `config/tespit/config/kamera/sitl.yaml`), doğru örnekler (`../kamera/sitl.yaml` ya da mutlak yol) ve kuralın yalnızca bu alan için geçerli olduğu.
  - Ayrıca seçim kuralının geçici olduğu ve frame'lerle eğim işaretinin varsayım olduğu yazıldı.
  - `kamera.dondur_180: false` kaldı; satır yorumu kamera yönü kuralına gönderme yapar. Diğer bölümlerin değerleri değişmedi (YAML olarak karşılaştırıldı).
- **`config/kamera/pi.yaml`:** Üst not, `montaj` yorumu, `pitch` ve `oteleme` satır yorumları ve `montaj.not` ASCII üslupla güncellendi.
  - Yeni not: 35 derece basılı mount (30/35/40/45 kademeli), ekip kararı; araca takılmadı, ölçülmedi.
  - Tespit programında `pitch`'in `donusum.kamera_egimi_der` ile geçersiz kılındığı ve roll, yaw ve ötelemenin profilden geldiği yazıldı. Öteleme "m06 önerisi" olarak işaretlendi.
  - `montaj.not` yer tutucu uyarısında görünür; yeni metin de uyarıya girer.
  - Sayısal değerler ve iki `yer_tutucu: true` değişmedi; dosya `not` dışında YAML olarak eskisiyle aynıdır. `cx` yarım piksel kaymasına dokunulmadı. `sitl.yaml` değişmedi.
  - Dosya değiştiği için profilin sha256'sı da değişti. Grup 9'da Pi'deki açılış logu, laptopta aynı commit'teki `sha256sum config/kamera/pi.yaml` ile karşılaştırılır.

### Testlerdeki seçimler

- tasks.md'deki geçersiz eğim listesine `.inf` eklendi. `NaN` (noktasız) YAML 1.1'de metin olarak okunur; bu yüzden "sayı olmalı" mesajı beklenir, `.nan` ise "sonlu olmalı" verir.
- Eğim testleri `--ayarla` üzerinden (argparse dahil) yazıldı. Böylece komut satırı yolu da sınanır.
- Mevcut parametreli teste `donusum.kamera_profili: null` satırı da eklendi (boş olmayan metin olmalı).
- Yol kuralı testinde "kuralın bedeli" de sınanır: repo kökünden düşünülerek yazılan `config/kamera/sitl.yaml`, `config/tespit/config/kamera/sitl.yaml` olur.
- Sembolik bağ davranışı ayrı bir testle belgelendi: klasör bağında `..` hedefin üst klasörüne çıkar (`normpath` farklı sonuç verirdi), dosya bağında gerçek dosyanın klasörü esas alınır.

### Karşılaşılan sorunlar

Önemli bir sorun çıkmadı. Normalize yöntemi seçilirken Python 3.12'nin `Path.resolve()`'unun bağ döngüsünde `RuntimeError` verdiği görüldü; `os.path.realpath` seçilerek bu sürüm farkından kaçınıldı.

2.6'daki dosyalarda (`test_kamera_profili.py`, `test_tespit_kaydi.py`, `test_insan_tespiti.py`, `test_ham_kayit.py`, `test_hailo_duman.py`) değişiklik gerekmedi:
- Hepsi repodaki `config/tespit/pi.yaml`'ı yükler ya da kendi sözlüğünü kurar.
- `test_ham_kayit.py`'deki `BASLA` testi kendi küçük ayar sözlüğünü kullanır.
- `test_tespit_kaydi.py`'nin başlık testi `ayarlar_sozlugu` ile karşılaştırdığı için `donusum`'u kendiliğinden kapsar.
- Bu dosyalar birlikte 55 geçti, 1 atlandı (Hailo duman testi laptopta atlanır).

### Testler

- `tests/test_tespit_ayarlari.py`'de 6 yeni test fonksiyonu yazıldı; parametrelerle 18 örnek oluşur:
  - `test_repodaki_ayarlarda_profil_yolu_ayar_klasorune_gore_mutlak_cozulur`: mutlak ve normalize yol, eğim 35.0, `chdir` bağımsızlığı, göreli ayar yolu.
  - `test_ayarla_ile_verilen_profil_yolu_ayni_kurala_uyar` (5 örnek): `../kamera/sitl.yaml`, kuralın bedeli, `123`, `~/profil.yaml`, mutlak `tmp_path` yolu.
  - `test_kopyalanan_ayar_dosyasinda_profil_kopyanin_klasorune_gore_cozulur`: kopyada YAML'deki ve `--ayarla`'daki göreli yol; `ayarlari_dogrula` göreli yolu çözmez.
  - `test_sembolik_bagda_profil_yolu_cekirdegin_cozdugu_gibi_cozulur`: klasör ve dosya bağı.
  - `test_kamera_egimi_kapali_araliktaki_degeri_kabul_eder` (3 örnek): 0, 90, 37.5.
  - `test_gecersiz_kamera_egimi_alan_adiyla_reddedilir` (7 örnek): −0.1, 90.1, `.nan`, `.inf`, `NaN`, `otuz`, `true`.
- Mevcut testlere eklenenler:
  - Parametreli eksik/bilinmeyen anahtar testine 4 satır: `donusum` eksik, `donusum.kamera_egimi_der` eksik, `donusum.egim` bilinmeyen, `donusum.kamera_profili: null`.
  - JSON gidiş-dönüş testine `donusum` kontrolü: mutlak yol ve 35.0; geri yüklenen ayarlar aynıdır.
- Toplam 22 yeni test örneği eklendi; dosyadaki test sayısı 17'den 39'a çıktı.
- Grup testleri (`.venv/bin/pytest -q tests/test_tespit_ayarlari.py tests/test_kamera_profili.py`): 58 geçti.
- Commit öncesi tam kontrol (`ruff format`, `ruff check`, `pytest -q`): 273 geçti, 1 atlandı. Grup öncesi 251 geçti, 1 atlandı.

---

## Görev Grubu 3: `ScalerCropMaximum` okuma ve `Kamera` arayüzü

Değişen dosyalar: `src/vision/insan_tespiti.py`, `src/vision/pi_donanim.py`, `tests/test_insan_tespiti.py`.

### Seçilen adlar

Önerilen adlar aynen kullanıldı.

| Öneri | Seçilen | Yer |
|---|---|---|
| `Kamera.scaler_crop_maximum()` | aynı, `-> Sequence[int] \| None`; `scaler_crop()`'un hemen altında | `insan_tespiti.py` |
| `scaler_crop_maximum_oku(picam2)` | aynı, `-> tuple[tuple[int, ...] \| None, str]` (değer, kaynak) | `pi_donanim.py` |
| (öneri yok) kaynak adları | `SCALER_CROP_MAXIMUM_KAYNAGI = "camera_properties"`, `SCALER_CROP_MAXIMUM_YEDEK_KAYNAGI = "camera_controls"`, `SCALER_CROP_MAXIMUM_KAYNAKSIZ = "yok"` | `pi_donanim.py` |
| (öneri yok) dikdörtgen doğrulaması | `_dikdortgen(deger)`, modüle özel | `pi_donanim.py` |
| `PiKamera`'ya değerin geçirilmesi | anahtar kelimeli, zorunlu `scaler_crop_maximum` argümanı ve `scaler_crop_maximum()` yöntemi | `pi_donanim.py` |

### Kararlar

- **Okuma anı:** `kamera_ac`'ta `configure` ve `start`'tan sonra, `ScalerCrop` okumasının hemen ardından bir kez okunur. Değer `PiKamera` kurulurken verilir; `scaler_crop_maximum()` saklanan değeri döndürür, kameraya yeniden sormaz.
  - Gerekçe: picamera2 `camera_properties`'i `configure`'da yeniden okur ve `ScalerCropMaximum` seçilen sensör moduna bağlıdır; ilk açılıştaki değer eski olabilir.
  - `start` özellikleri değiştirmez: picamera2 kaynak kodunda `camera_properties_` yalnızca `_initialize_camera`'da ve `configure_`'da doldurulur (`_reset_flags` onu yalnızca boşaltır). `ScalerCrop` ile aynı yerde okumak, iki değerin aynı yapılandırmaya ait olmasını sağlar.
- **Kaynak sırası:** Önce `camera_properties["ScalerCropMaximum"]` okunur. Okunamazsa ya da değer geçersizse `camera_controls["ScalerCrop"]` üçlüsünün (min, max, varsayılan) **max**'ı (indeks 1) kullanılır.
  - Varsayılan değer değil, max seçildi. tasks.md "en büyük (max)" der; picamera2'nin kendi kodu da tam görüş alanı için `camera_controls["ScalerCrop"][1]`'i kullanır.
  - Üçlü üç elemanlı değilse yedek de okunamamış sayılır.
- **"Pi'de doğrulanacak" işareti:** Kaynak sabitlerinin üstündeki yorum bloğu "Pi'de doğrulanacak (Grup 9)" der; `scaler_crop_maximum_oku` docstring'i ve modül docstring'indeki doğrulanacaklar listesi de aynı işareti taşır. Blok, `LORES_BICIMI`'deki "seçimin TEK yeri" desenini izler: Grup 9'un sonucu farklı çıkarsa yalnızca bu sabitler ve fonksiyon değişir.
- **Uyarılar:**
  - Önerilen kaynak okunamazsa WARNING (`exc_info` ile) yazılır ve yedek denenir. Yedekten değer okunsa da bu uyarı yazılır: kaynak henüz doğrulanmadığı için yedeğe geçiş logda görünmelidir.
  - İki kaynak da okunamazsa ikinci bir WARNING yazılır: değer None, görüş alanı kontrolü yapılamayacak, kaynağı Pi'de picamera2 ile kontrol edin.
  - Fonksiyon istisna yükseltmez; `kamera_ac` kamerayı açmaya devam eder. Bu, `ScalerCrop`'taki desenle (try, uyarı, None) ve lores yedek biçimindeki "uyarı + yedek" deseniyle aynıdır.
- **Spec'e ek kural: geçersiz dikdörtgen okunamamış sayılır.** `_dikdortgen` değeri int demetine çevirir. Değer yoksa (None), dört elemanlı değilse ya da genişlik veya yükseklik ≤ 0 ise hata verir; o zaman sıradaki kaynak denenir.
  - Gerekçe: Boş bir dikdörtgen (ör. (0, 0, 0, 0)) tam görüş alanı olamaz. Kabul edilseydi Grup 4/6'daki görüş alanı kontrolü onu `ScalerCrop`'tan farklı bulur ve yanlışlıkla çıkış kodu 2 verirdi.
  - picamera2'nin böyle bir değeri ne zaman verdiği bilinmiyor; kural savunma amaçlıdır.
  - `ScalerCrop` okuması değiştirilmedi; mevcut davranışı bu grubun işi değil.
- **Kaynak adı:** `scaler_crop_maximum_oku` değerle birlikte kaynağı da döndürür: `camera_properties`, `camera_controls` ya da ikisi de okunamadıysa `yok`. Kaynak yalnızca `kamera_ac` logunda kullanılır. `PiKamera` ve `Kamera` arayüzü yalnızca değeri sunar; spec JSONL başlığında yalnızca değeri ister (Grup 7).
- **`kamera_ac` logu:** Mevcut satıra `ScalerCropMaximum <değer> (kaynak <ad>)` eklendi. Grup 9'da kaynak bu satırdan okunur.
- **Kapsam:** `insan_tespiti.py`'de yalnızca Protocol'e yöntem eklendi. Değeri kullanan görüş alanı kontrolü Grup 4 ve 6'nın, JSONL başlığındaki `scaler_crop_maximum` Grup 7'nin işidir; `tespit_kaydi.py`'ye dokunulmadı.

### picamera2 kaynak kodundan okunanlar

Laptopta picamera2 yok. Kaynak sırasına dayanak olsun diye picamera2'nin GitHub `main` dalındaki kaynak kodu okundu (2026-12-07). Pi'deki sürüm 0.3.39-1'dir; `main` ile aynı olduğu varsayılmadı, Grup 9'da doğrulanacak.

- `configure_`, `camera_properties_` sözlüğünü `camera.properties`'ten yeniden doldurur; `camera_properties` bu sözlüğü döndürür.
- `camera_controls` her kontrol için `(min, max, varsayılan)` üçlüsünü verir. Değerler `convert_from_libcamera_type` ile çevrilir: `Rectangle` → `to_tuple()`, yani (x, y, genişlik, yükseklik).
- picamera2 kendi içinde tam görüş alanını `full_fov = self.camera_controls["ScalerCrop"][1]` ile alır.
- m00 Pi doğrulamasında (`pi-dogrulama.md` 11.6) ScalerCrop = ScalerCropMaximum = (16, 24, 4608, 2592) ölçüldü. Değerin hangi API'den okunduğu orada yazmıyor. Ölçüm `dondur_180` ayarı eklenmeden önce yapıldı; `dondur_180=true` iken eşitlik de Grup 9'da doğrulanacak.

### Testlerdeki seçimler

- Testler `pi_donanim` yardımcı testlerinin yanına, dosyanın sonuna eklendi. picamera2 ve libcamera gerekmez: `camera_properties`/`camera_controls` veren sahte bir nesne (`SahteOzellikliPicam`) ve `sys.modules`'a konan sahte `picamera2`/`libcamera` modülleri kullanılır.
- Yedek üçlüdeki üç dikdörtgen bilerek farklıdır. Böylece sonuçtan min ya da varsayılan değil, max'ın alındığı görülür.
- `kamera_ac` testi okuma anını da sınar. Sahte `Picamera2`, `configure`'dan önce eski bir değer (0, 0, 2304, 1296), sonra gerçek değeri (16, 24, 4608, 2592) verir; sonuç gerçek değerdir. Aynı test `PiKamera.scaler_crop_maximum()`'u ve log satırını (`ScalerCropMaximum ... (kaynak camera_properties)`) da kontrol eder.
- `test_dondur_180_kamera_yapilandirmasina_transform_olarak_gecer`'deki sahte libcamera modülü, iki testte kullanılmak üzere modül düzeyine taşındı (`SahteTransform`, `sahte_libcamera_yukle`). Testin davranışı değişmedi.
- `SahteKamera.scaler_crop_maximum()`, `scaler_crop()` ile aynı değeri (0, 0, 4608, 2592) döndürür. Böylece mevcut döngü testleri Grup 6'daki görüş alanı kontrolünden sonra da geçer. `KayitliKamera` bunu miras alır; bu da testte kontrol edilir.
- `vision.pi_donanim`'in picamera2 olmadan import edilmesi mevcut testle (`test_pi_donanim_ve_ana_program_pi_kutuphaneleri_olmadan_import_edilir`) sınanır; o test değişmedi ve geçiyor.

### Karşılaşılan sorunlar

Önemli bir sorun çıkmadı. Laptopta picamera2 olmadığı için kaynak davranışı yalnızca sahteyle sınandı; gerçek değer ve kaynak Grup 9'da Pi'de doğrulanacak.

### Testler

- `tests/test_insan_tespiti.py`'ye 3 yeni test fonksiyonu yazıldı; parametrelerle 11 örnek oluşur:
  - `test_scaler_crop_maximum_once_ozellikten_okunamazsa_kontrolun_max_degerinden` (6 örnek): özellikten okuma (liste → int demeti, uyarısız); özellik yok, okuma hatası, None, boş dikdörtgen ve üç eleman durumlarında yedeğin max'ı ve tek bir "yedek" uyarısı.
  - `test_scaler_crop_maximum_okunamazsa_none_doner_uyari_yazilir_istisna_yukselmez` (4 örnek): kontrol yok, boş üçlü, eksik üçlü, okuma hatası; sonuç `(None, "yok")`, WARNING yazılır ve istisna yükselmez.
  - `test_kamera_ac_scaler_crop_maximumu_configuredan_sonra_okur_kameraya_verir_ve_loglar`: okuma anı, `PiKamera`'ya geçiş, log satırı ve sahte kameraların değeri.
- Dosyadaki test sayısı 17'den 28'e çıktı.
- Grup testleri (`.venv/bin/pytest -q tests/test_insan_tespiti.py`): 28 geçti.
- Commit öncesi tam kontrol (`ruff format`, `ruff check`, `pytest -q`): 284 geçti, 1 atlandı. Grup öncesi 273 geçti, 1 atlandı.

---

## Görev Grubu 4: Tespit-dönüşüm bağlantı modülü (`src/vision/tespit_donusumu.py`)

Değişen dosyalar: `src/vision/tespit_donusumu.py` (yeni), `tests/test_tespit_donusumu.py` (yeni). m10 modüllerine, `insan_tespiti.py`'ye, `tespit_kaydi.py`'ye ve `overlay.py`'ye dokunulmadı.

### Seçilen adlar

Önerilen adlar aynen kullanıldı. Önerisi olmayan tipler ve yardımcılar için yeni adlar seçildi; `spec.md` Grup 10'da bunlara göre güncellenir.

| Öneri | Seçilen | Not |
|---|---|---|
| `DonusumAyarHatasi` | aynı; taban sınıfı `Exception` | `ValueError` değildir (aşağıda) |
| `profili_hazirla(donusum: DonusumBolumu)` | aynı, `-> HazirProfil` | |
| `ana_akisa_olcekle(profil, ana_boyut)` | aynı, `-> OlcekliProfil` | |
| `gorus_alanini_dogrula(scaler_crop, scaler_crop_maximum)` | aynı, `-> bool` | True: kontrol geçti; False: bir değer okunamadı, uyarı yazıldı |
| `TespitDonusturucu.donustur(kutular)` | aynı, `-> DonusumSonucu` | durumlu sınıf |
| hata türleri `cozum_yok` / `gecersiz_girdi` | `DonusumHataTuru(StrEnum)`: `COZUM_YOK = "cozum_yok"`, `GECERSIZ_GIRDI = "gecersiz_girdi"` | değer metin olarak log ve özette kullanılır |
| `"en_yuksek_conf_gecici"` | `SECIM_KURALI: str` sabiti | |
| (öneri yok) sonuç tipi | `DonusumSonucu(secilen, hata)` ve `SecilenKisi(sira, govde, azimut_der, yukselis_der)` | ikisi de frozen dataclass |
| (öneri yok) açılış tipleri | `HazirProfil(yol, sha256, model, kamera_egimi_der, profil_pitch)`, `OlcekliProfil(profil, ana_boyut, olcek_x, olcek_y, model)` | frozen |
| (öneri yok) başlık ve log yardımcıları | `baslik_bilgisi(donusum: OlcekliProfil) -> dict[str, object]`, `acilis_logu_metni(donusum: OlcekliProfil) -> str` | |
| (öneri yok) kaydırma | `PIKSEL_MERKEZI_KAYMASI: float = 0.5` | |

### Grup 5–7 için herkese açık API

- Açılış (Grup 6), bu sırayla:
  1. `profili_hazirla(ayarlar.donusum) -> HazirProfil`: kamera açılmadan, HEF'ten önce.
  2. `ana_akisa_olcekle(profil, kamera.ana_boyut) -> OlcekliProfil`.
  3. `gorus_alanini_dogrula(kamera.scaler_crop(), kamera.scaler_crop_maximum()) -> bool`.
  4. `_logger.info("%s", acilis_logu_metni(olcekli))`.
  - Üç adımın hatası `DonusumAyarHatasi`'dır ve `CikisKodu.AYAR`'a eşlenir.
- Döngü (Grup 7): `TespitDonusturucu(olcekli.model)` bir kez kurulur; her karede `donustur(kutular) -> DonusumSonucu` çağrılır.
  - `sonuc.secilen is not None`: FRD üretildi.
  - `sonuc.hata is not None`: dönüşüm hatası (özet sayacı `donusum_hata`).
  - İkisi de None: kişi yok.
- `SecilenKisi` alanları: `sira: int` (`insanlar` indeksi, şimdilik hep 0), `govde: tuple[float, float, float]` (gövde FRD birim vektör), `azimut_der: float`, `yukselis_der: float`.
  - Değerler yuvarlanmamıştır. JSONL'deki yuvarlama (`govde` 6, açılar 3 ondalık) Grup 7'de `tespit_kaydi.py`'de yapılır.
  - Seçilen kutunun kendisi alanda tutulmaz. Overlay (Grup 5) kutuyu `kutular[secilen.sira]`'dan alır. Böylece aynı bilgi iki yerde durmaz.
- JSONL başlığı (Grup 7): `baslik_bilgisi(olcekli)` `donusum` bloğunu verir. Anahtar sırası spec madde 8'deki gibidir. Değerler yalnızca metin, sayı, bool, liste ve sözlüktür; yuvarlanmamıştır.
- Testlerde `monkeypatch` hedefi: modül `pikselden_govde_dogrultusu`'nu adıyla import eder. Grup 7'deki ValueError testi `monkeypatch.setattr(tespit_donusumu, "pikselden_govde_dogrultusu", ...)` kullanmalıdır. Bu, mevcut `monkeypatch.setattr(insan_tespiti, "HamKayit", ...)` deseniyle aynıdır.

### Kararlar

- **Bağımlılık yönü:** Modül `vision.gorus_dogrultusu`, `vision.kamera_modeli`, `vision.tespit_ayarlari` (`DonusumBolumu`, `dosya_sha256`) ve `vision.yolo_nms` (`Kutu`) modüllerini import eder. m10 modülleri bu modülü ya da tespit modüllerini import etmez; değişmediler. Modül import edilince `picamera2`, `libcamera`, `hailo_platform`, `vision.pi_donanim`, `vision.insan_tespiti`, `vision.overlay` ve `vision.tespit_kaydi` yüklenmez (`sys.modules` ile kontrol edildi).
- **İstisnanın taban sınıfı `Exception`'dır** (`HefHatasi` deseni, `# noqa: N818`).
  - `ValueError`'dan türetilmedi, çünkü döngüdeki `ValueError` çalışma hatası (1) kalmalıdır (spec madde 4).
  - `RuntimeError` da seçilmedi: bu bir ayar hatasıdır, çalışma hatası değildir.
  - Asıl istisna (`OSError`/`ValueError`) `__cause__`'da durur.
- **Profil hazırlama:**
  - Sıra: `kamera_modeli_yukle` → `dosya_sha256` → `montaj_egimini_ayarla`.
  - `FileNotFoundError` "dosya yok", diğer `OSError`'lar "dosya okunamadı (<sebep>)" olur. `ValueError` (bozuk YAML, bilinmeyen/eksik anahtar, geçersiz değer) "profil geçersiz: <m10 mesajı>" olur.
  - Üç durumun mesajında da şunlar yazar: çözülmüş yol, yol kuralı (yanlış çözülen bir örnekle) ve "Ne yapılmalı:" satırı.
  - Eğimin `ValueError`'ı da `DonusumAyarHatasi` olur. Normalde `DonusumBolumu` [0, 90] dışını zaten reddeder; bu dal savunma amaçlıdır.
  - Profilin geçersiz kılınan pitch'i `HazirProfil.profil_pitch`'te saklanır.
  - sha256 profil yüklendikten hemen sonra aynı yoldan hesaplanır. Arada dosya değişirse ikisi farklı içeriğe ait olabilir. Pencere çok kısadır, bu yüzden ayrıca önlem alınmadı.
  - Yolun mutlak olup olmadığı denetlenmez. Ana program ayarları `ayarlari_yukle` ile kurduğu için yol hep mutlaktır (Grup 2).
- **Ölçek:**
  - `ic_parametreleri_olcekle`'nin `ValueError`'ı `DonusumAyarHatasi` olur. Mesajda profil boyutu ve yolu, kameradan okunan ana akış boyutu, m10'un ayrıntısı ve ne yapılacağı yazar.
  - `olcek_x` ve `olcek_y` ölçeklenmiş boyutlardan hesaplanır; `ic_parametreleri_olcekle`'nin içindeki değerlerle aynıdır.
  - Yeni model `dataclasses.replace` ile kurulur; böylece `KameraModeli.__post_init__` doğrulaması yeniden çalışır. Montaj ve iki `yer_tutucu` bayrağı aynen kalır.
- **Görüş alanı:**
  - Değerler demete çevrilip karşılaştırılır; liste ile demet eşit sayılır.
  - Biri ya da ikisi None ise tek bir WARNING yazılır ve False döner. Fark varsa `DonusumAyarHatasi` verilir; mesajda iki değer ve ne yapılacağı yazar.
  - Mesaj ScalerCrop'u değiştiren bir ayarın kodda olduğunu söylemez; kod ScalerCrop ayarlamaz (`pi_donanim` yalnızca okur).
- **Seçim ve dönüşüm:**
  - Geçici seçim kuralı modül docstring'inde, `SECIM_KURALI` yorumunda, `donustur` docstring'inde ve seçimin yapıldığı satırda "geçici seçim kuralı (en yüksek conf), madde 11'de tartışılacak" diye işaretlidir.
  - Kişi yoksa (`len(kutular) == 0`) m10 çağrılmaz; sonuç `DonusumSonucu(None, None)` olur.
  - u = cx − 0.5, v = cy − 0.5 ile `pikselden_govde_dogrultusu` kare başına en çok bir kez çağrılır. `ValueError` → `gecersiz_girdi`, `None` → `cozum_yok`; istisna yükselmez.
  - `govde_acilari_der` korunmadı: girdi m10'un ürettiği birim vektördür ve hata veremez. Verirse bu bir hatadır ve çalışma hatası (1) olarak yükselmelidir.
  - Uyarı her tür için `TespitDonusturucu` örneği başına bir kez yazılır. Program bir örnek kurduğu için bu, çalıştırma başına bir kez demektir.
  - Uyarı metninde şunlar yazar: tür, sıra, kutu merkezi (1 ondalık), m10 pikseli (`u=... v=...`, 3 ondalık) ve sebep. `gecersiz_girdi`'de m10'un mesajı ve kutuların ölçeklenmiş modelle aynı boyuttaki ana akıştan gelmesi gerektiği yazar; `cozum_yok`'ta distorsiyon katsayılarını kontrol etme önerisi yazar.
  - Uyarı metni "saniyelik özette sayılır" demez, çünkü sayaç Grup 7'nin işidir. Yalnızca "bu türün sonraki örnekleri yeniden uyarı yazmaz" der.
- **Sonuç tipleri:**
  - `SecilenKisi.govde` NumPy dizisi değil, float demetidir: frozen dataclass'ta karşılaştırılabilir, değişmez ve JSON'a doğrudan yazılır.
  - `SecilenKisi.__post_init__` şunları denetler: `sira` negatif olmayan bir tam sayı (bool değil), `govde` 3 sonlu sayı, açılar sonlu.
  - Normun 1 olduğu ve açıların vektörle tutarlı olduğu denetlenmez. Grup 5 testleri elle değer kurabilmelidir (ör. `(1, 0, 0)` ile azimut 12.34).
  - `DonusumSonucu` iki alanın birlikte dolu olmasını ve `hata`'nın düz metin olmasını reddeder.
- **Başlık bloğu:**
  - `profil_boyutu` ve `ana_boyut` [genişlik, yükseklik] listesidir; `olcek` {x, y} sözlüğüdür (spec madde 8).
  - Profilin geçersiz kılınan pitch'i başlığa yazılmaz, çünkü spec'teki anahtar listesinde yoktur. Açılış logunda vardır. Başlıktaki `montaj.pitch` eğimle kurulan değerdir.
- **Açılış logu:**
  - Beş satırlık bir metindir. Biçimler:
    - s_x ve s_y 6 ondalık; fx, fy, cx ve cy 3 ondalık;
    - pitch, profilin pitch'i, roll ve yaw 6 ondalık [rad];
    - eğim ve öteleme `:g`;
    - bayraklar `true`/`false`; sha256 tam yazılır.
  - Grup 9'da Pi'deki sha256 `sha256sum` çıktısıyla karşılaştırılacağı için kısaltılmadı.
- **`src/` içinde `../` yok:**
  - İlk taslakta profil hata mesajı `../kamera/<profil>.yaml` örneğini veriyordu. tasks.md "`src/` hiçbir yerde `../` kullanmaz; `../kamera/pi.yaml` yalnızca config verisinde geçer" dediği için çıkarıldı.
  - Mesaj kuralı ve yanlış çözülen örneği (`config/kamera/sitl.yaml` → `config/tespit/config/kamera/sitl.yaml`) yazar. Doğru örnekler için `config/tespit/pi.yaml`'ın `donusum` yorumuna gönderme yapar. Spec madde 1'in istediği gibi mesajda çözülmüş yol ve kural yazar.
- **Varsayımlar:** −0.5 geçişi, frame'ler, orijin ve attitude'suz gövde FRD docstring'lerde "varsayım (ortak spec madde 3)" diye yazıldı. `secilen`'in ICD hedef vektörü olmadığı ve seçim kuralının geçici olduğu da yazıldı. "Hedef yok" için ICD karşılığı tanımlanmadı.

### None test profili

- Test profili, repodaki Pi profilinin `tmp_path`'e kopyasıdır. Yalnızca `kamera.distorsiyon` değiştirilir: **`[-10.0, 0.0, 0.0, 0.0]`** (k1 = −10, diğerleri 0).
- **Nasıl seçildi:**
  - Radyal ileri model r_d = r (1 + k1 r²), k1 < 0 iken en çok 2 / (3 √(−3 k1)) değerine ulaşır.
  - k1 = −10'da bu sınır ≈ 0.1217'dir; 1920x1080 modelinde merkezden yaklaşık 180 pikseldir. Ölçüldü: yatayda 180 piksel çözülür, 190 piksel çözülmez.
  - INSAN kutusunun merkezi (720, 540) ölçeklenmiş modelde u = 719.5 noktasıdır. Normalize yarıçapı |719.5 − 959.917| / 1478.271 ≈ 0.163'tür. Hiçbir nokta oraya yansımaz; `pikselden_govde_dogrultusu` None verir.
  - tasks.md'deki uyarı doğrulandı: `test_gorus_dogrultusu.py`'deki k1 = −1 profili orada çözüm verir (sınır 0.385). k1 = −6 da None verir, ama payı küçüktür (sınır 0.157, nokta 0.163). Pay için −10 seçildi.
  - Principal point her k1 için çözülür. Test bunu, hatalardan sonra dönüştürücünün çalışmayı sürdürdüğünü göstermek için kullanır.
- Testte önce doğrudan çağrıyla doğrulanır: seçilen pikselde None, aralık dışı merkezde `ValueError`, principal point'te sonuç. Sonra dönüştürücü sınanır.
- Grup 7'deki döngü testi aynı katsayıyla bir profil dosyası yazıp `--ayarla donusum.kamera_profili=<tmp>/profil.yaml` ile kullanabilir.

### Kenar kutu testindeki tolerans

- Eğim 0'da sağ kenar orta satır (cx = 1920, cy = 540; u = 1919.5) azimutu **32.9886°**, sol kenar orta satır **−33.0113°** çıkar.
- 33°'den (HFOV/2) farkın tek sebebi profildeki cx = 1152'nin piksel-merkezi kuralına göre yarım piksel kaymış olmasıdır (spec madde 2; dokunulmadı).
  - Ölçekte cx' = 959.917 olur; görüntü merkezi 959.5'tir, fark 0.417 pikseldir.
  - Kenarda bu 0.417 · cos²(33°) / fx' ≈ 1.98e-4 rad ≈ 0.0114° eder.
  - Tolerans **0.02°** bunu kapsar.
- Aynı testte bütün kenar kutuları için eğim 0'da pinhole formülü atan((cx − 0.5 − cx') / fx') ile 1e-9° toleransla sıkı bir karşılaştırma da yapılır.
- −0.5 kaydırması unutulursa sağ kenarda u = 1920 olur; bu, geçerli aralığın ([−0.5, 1919.5]) dışıdır ve dönüşüm hata verir. Kontrol: `PIKSEL_MERKEZI_KAYMASI` geçici olarak 0 yapılınca 26 testin 13'ü kırıldı (dosya değiştirilmeden, sabit çalışma anında değiştirildi).

### Karşılaşılan sorunlar

Önemli bir sorun çıkmadı.
- Profil hata mesajındaki `../` örneği çıkarıldı (yukarıda).
- `ruff format` bir test imzasını tek satıra aldı.

### Testler

- `tests/test_tespit_donusumu.py`'de 8 test fonksiyonu yazıldı; parametrelerle 26 örnek oluşur:
  - `test_profil_hazirlama_egimi_uygular_gerisini_ve_sha256yi_profilden_alir` (3 örnek: eğim 35, 0, 42.5). Kapsadıkları:
    - pitch = −radyan(eğim); 35'te de profildeki −0.610865'ten farklı olduğu gösterilir;
    - roll, yaw, öteleme ve iç parametreler profilden gelir;
    - sha256 `dosya_sha256` ile aynıdır;
    - yer tutucu profil reddedilmez, m10 uyarısı görülür.
  - `test_profil_hatasi_cozulmus_yolu_yol_kuralini_ve_yapilacagi_soyler` (3 örnek: dosya yok, bilinmeyen anahtar, bozuk YAML). Kapsadıkları:
    - `ValueError` olmadığı ve `__cause__`;
    - mesajda sebep, çözülmüş yol, yol kuralı ve "Ne yapılmalı:".
  - `test_ana_akisa_olcekleme_beklenen_degerleri_verir_en_boy_uyumsuzlugunu_reddeder`: fx', fy', cx', cy' (1e-3), s_x ve s_y, montaj ve bayraklar; 1920x1088 hatasının mesajında iki boyut.
  - `test_gorus_alani_esitse_gecer_farkliysa_hata_okunamadiysa_uyarir` (5 örnek): eşit (liste ve demet), kırpılmış, `ScalerCrop` yok, `ScalerCropMaximum` yok, ikisi yok.
  - `test_ilk_kutu_kaydirilip_tek_cagriyla_donusturulur_kutu_yoksa_secilen_yok`. Kapsadıkları:
    - üç kutudan yalnızca ilki dönüştürülür;
    - m10 tam bir kez ve (719.5, 539.5) ile çağrılır (`monkeypatch` ile sayıldı);
    - sonuç doğrudan çağrıya ve `govde_acilari_der`'e eşittir;
    - kutu yokken çağrı ve uyarı olmaz.
  - `test_kenar_kutulari_sonlu_birim_vektor_verir_yatay_kenar_yarim_gorus_alanidir` (11 örnek):
    - dört kenara değen kutu, tam kare kutu ve altı uç merkez;
    - eğim 0 ve 35'te sonlu birim vektör;
    - eğim 0'da pinhole azimutu ve ±33° kontrolü.
  - `test_cozum_yok_ve_gecersiz_girdi_secileni_bos_birakir_tur_basina_tek_uyari_yazar`: k1 = −10 profili ve cx = 2000 kutusu. Kapsadıkları:
    - hata türleri ve `secilen` None;
    - arada principal point'in çözülmesi;
    - tür başına tek WARNING ve uyarıda piksel değeri (`u=719.500 v=539.500`, `u=1999.500 v=539.500`).
  - `test_baslik_bilgisi_ve_acilis_logu_profili_olcegi_ve_montaji_icerir` (eğim 40). Kapsadıkları:
    - başlık bloğunun anahtarları ve sırası, değerleri ve `json.dumps(allow_nan=False)` gidiş-dönüşü;
    - açılış logunda spec madde 4'teki bütün bilgiler. Eğimle kurulan pitch (−0.698132) profilinkinden (−0.610865) ayırt edilir.
- Grup testleri (`.venv/bin/pytest -q tests/test_tespit_donusumu.py`): 26 geçti.
- Commit öncesi tam kontrol (`ruff format`, `ruff check`, `pytest -q`): 310 geçti, 1 atlandı. Grup öncesi 284 geçti, 1 atlandı.

---

## Görev Grubu 5: Önizlemede seçilen kişi, merkez artısı ve açı metni (`overlay.py`)

Değişen dosyalar: `src/vision/overlay.py`, `tests/test_overlay.py`. `insan_tespiti.py`, `tespit_kaydi.py` ve `tespit_donusumu.py`'ye dokunulmadı; `overlay_ciz`'i `secilen` ile çağırmak Grup 7'nin işidir.

### Seçilen adlar

| Öneri | Seçilen | Not |
|---|---|---|
| `overlay_ciz`'e `secilen` argümanı | `secilen: SecilenKisi \| None = None`, anahtar kelimeli, `en_cok_satir`'dan sonra | tip kararı aşağıda |
| `SECILEN_KUTU_RENGI` | `SECILEN_KUTU_RENGI: tuple[int, int, int, int] = (255, 255, 0, 255)` | `KUTU_RENGI`'nin yanında, herkese açık |
| artı boyu için adlandırılmış sabit | `_ARTI_KOLU: int = 6` [piksel] | merkezden kol ucuna; diğer ölçü sabitleri gibi modüle özel (`_` önekli) ve 540 px katmana göre |
| `aci_metni` | `aci_metni(azimut_der: float, yukselis_der: float) -> str` | herkese açık |

### Grup 7 için çağrı

```python
katman = overlay_ciz(
    kutular, son_fps, ana_boyut=ana_boyut, overlay_boyutu=overlay_boyutu, secilen=sonuc.secilen
)
```

- `sonuc` aynı karenin `TespitDonusturucu.donustur(kutular)` sonucudur. `secilen` None ise (kişi yok ya da dönüşüm hatası) çizim `secilen`'siz çizimle bit bit aynıdır.
- `secilen.sira` `kutular`'ın aralığında değilse `ValueError` verilir. Bu yalnızca başka bir karenin sonucu verilirse olur; döngüde olursa çalışma hatası (1) sayılır.

### Kararlar

- **Argüman tipi `SecilenKisi | None`'dır, `DonusumSonucu` değil.**
  - Çizim yalnızca `sira`, `azimut_der` ve `yukselis_der`'i kullanır. Hata türü çizimi değiştirmez; hata durumunda `secilen` zaten None'dır.
  - Kutu bilgisi `kutular[secilen.sira]`'dan gelir, ayrı bir tipte tutulmaz (Grup 4 kararı).
  - Import yönü `overlay` → `tespit_donusumu`'dur. `tespit_donusumu` `overlay`'i import etmez, döngü yoktur. `sys.modules` ile kontrol edildi: `vision.tespit_donusumu` yüklenince `vision.overlay` yüklenmez; `vision.overlay` yüklenince `picamera2` ve `hailo_platform` yüklenmez.
- **`sira` 0 tabanlı indekstir.** Etiketteki `#<sıra>` 1 tabanlıdır; seçilen kutunun etiketi `#1`'dir. Bu fark `secilen` argümanının docstring'inde yazılıdır. Test `sira` 0 ve 1 ile ikisini ayırt eder.
- **Seçilen kutu ve artı döngüden sonra çizilir.**
  - Döngü seçilen kutunun dikdörtgenini atlar; dikdörtgen ve artı döngüden sonra çizilir. Böylece kutular üst üste bindiğinde diğer kutuların yeşil çizgileri sarı kutuyu ve artıyı örtmez.
  - Bunun tek görünür etkisi şudur: kesişme piksellerinde yeşil yerine sarı görünür. Diğer kutular aynı biçimde çizilir; etiketleri ve sağ üst liste değişmez. Metin maskeden en son bindirildiği için bütün metin kutuların ve artının üstünde kalır (değişmedi).
- **Artı:**
  - Kol uzunluğu 540 px katmanda 6 px'tir. Diğer ölçüler gibi `max(1, round(_ARTI_KOLU * carpan))` ile ölçeklenir; 1080 px katmanda 12 px olur.
  - Çizgi kalınlığı kutu kalınlığıdır (540 px'te 2 px), rengi `SECILEN_KUTU_RENGI`, çizim türü `cv2.LINE_8`'dir (kutu gibi). OpenCV kalın çizginin ucuna ~1 px yuvarlak başlık ekler. Test ±6 px'i opak, ±9 px'i (1.5 kol) saydam bekler.
  - Merkez `kutu.cx`, `kutu.cy`'den köşelerle aynı kuralla katmana çevrilir: ölçeklenir, yuvarlanır ve katmanın içine kırpılır. Bunun için döngüdeki dört tekrar eden ifade `katman_noktasi` iç fonksiyonunda toplandı; köşe hesabı değişmedi.
- **Açı satırının yerleşimi:**
  - Satır etiketin hemen altındadır. Satır adımı `metin yüksekliği + _SATIR_ARALIGI`'dır; sağ üst listedeki satır adımıyla aynıdır. `_SATIR_ARALIGI` yorumu buna göre güncellendi.
  - 960x540 katmanda (200, 100)-(500, 400) kutusunda metin pikselleri (koyu kenar dahil) etikette 409–425., açı satırında 431–448. satırlardadır.
  - Etiket ve açı satırı bir blok olarak yerleşir:
    - Sol sütun blok genişliğinden (iki satırın en genişi) hesaplanır; iki satır aynı sütundan başlar.
    - Alt sınır son satırın taban altı payına göre hesaplanır. Blok taşarsa iki satır birlikte yukarı kayar (kutunun içine girer).
    - Tek satırda bu hesap eski `min(taban, yukseklik - taban_alti - bosluk)` ifadesine indirgenir. Bu yüzden `secilen`'siz çizim değişmez.
  - Açı satırı da beyaz, koyu kenarlıdır; aynı maskeye çizilir. Sarı yalnızca kutu ve artıdır.
- **Biçim:** `f"az {a:+z.1f} yk {y:+z.1f}"`.
  - 1 ondalık, işaret her zaman. Yuvarlama Python biçimlendirmesinindir: 12.34 → `+12.3`, −20.06 → `-20.1`.
  - `z` seçeneği (PEP 682, Python 3.11+; 3.12 ve 3.13'te var) yuvarlamadan sonra −0.0'ı +0.0 yapar. Bu yüzden −0.0 ve −0.04 `+0.0` yazılır. `-0.0` olmayan bir yön işareti gösterirdi. Grup 1'deki `govde_acilari_der` −0.0 döndürmez, ama −0.04 gibi değerler için de gereklidir.
  - `°` ve Unicode eksi yazılmaz; gerekçe modül docstring'inde (ASCII kuralı, yazı tipi kapsamına bağlı kalmamak).
  - `aci_metni` sonlu olmayan, bool ya da sayı olmayan açıya `ValueError` verir. `SecilenKisi` açıları zaten sonlu olduğu için döngüde bu olmaz; yardımcı tek başına da güvenli kalır.
- **Varsayımlar:** Modül docstring'inde açıların gövdeye göre olduğu, frame'lerin varsayım olduğu (ortak spec madde 3) ve seçim kuralının geçici olduğu (madde 11) yazıldı.

### `secilen`'siz çizimin değişmediğinin doğrulanması

- Test, argümansız çizimle `secilen=None` çizimini dört girdide (`np.array_equal`) karşılaştırır. Mevcut overlay testleri değişmeden geçer.
- Ek olarak, bir kerelik bir karşılaştırma yapıldı: değişiklik öncesi `overlay.py` (`e179d97`) ile yeni kod 400 rastgele durumda bit bit aynı çıktı verdi. Durumlar şunları kapsar:
  - 6 katman boyutu (100x50 dahil) ve 3 ana akış boyutu;
  - 0–12 kutu, alt ve sağ kenara değen kutular;
  - `en_cok_satir` 1, 4, 8; FPS None, NaN, 0 ve normal değer.
- Bu karşılaştırma test olarak tutulmadı: eski kodu ya da yazı tipine bağlı bir özet değerini repoda tutmayı gerektirirdi.

### Testlerin hata yakaladığının kontrolü (mutasyon)

Kod geçici olarak bozuldu, testler çalıştırıldı, dosya geri yüklendi (`cmp` ile doğrulandı). Yakalanan bozmalar:
- kol 3 ya da 10 px;
- kolun ölçeklenmemesi;
- seçilen kutunun yeşil çizilmesi;
- `z` seçeneğinin kaldırılması;
- yalnız etiketin yaslanması;
- satırların ayrı ayrı sağa yaslanması;
- `sira`'nın 1 tabanlı sanılması;
- aralık kontrolünün kaldırılması;
- seçilen kutunun hiç çizilmemesi.

Kaçan bir bozma var: blok genişliğinin yalnız etiketten alınması. 1920 genişlikteki ana akışta sağ kenara yakın bir kutunun `cx`'i dört hanelidir. Bu yüzden etiket (`#1 1810, 500, 0.87`, 128 px) en geniş açı satırından (`az +179.9 yk -89.9`, 125 px) her zaman geniştir. `max` genel durum için tutuldu.

### Ölçüm (laptop)

- Üç kutulu 960x540 katman: `secilen`'siz 1.19 ms, `secilen`'li 1.34 ms (200 çizimin en iyi ortalaması).
- Fark ek `putText` ve iki çizgidir; `cv2.dilate` zaten tek seferdir.
- Bu ölçüm laptoptadır. Pi'de monitörlü ve monitörsüz overlay süresi Grup 9'da ölçülür (spec madde 9).

### Karşılaşılan sorunlar

- İlk test geometrisinde ikinci kutunun alt kenarı 960x540 katmanda 500. satırdaydı. Kutu seçilince blok taşıp yukarı kaydı ve kutunun alt kenarını örttü. Bu, yaslama kuralının beklenen davranışıdır; kutu (1300, 400)-(1700, 900)'e alındı (katmanda alt kenar 450).
- Alt kenar testinde serbest ve yaslanmış bloklar doğrudan karşılaştırılamadı, çünkü etiket kutu merkezini (`cy`) içerir ve metni farklıdır. Karşılaştırma şöyle yapıldı:
  - satır bantlarının boyu ve aralığı aynıdır;
  - açı satırının pikselleri aynıdır;
  - blok, düz çizimdeki etiketle aynı alt sınıra yaslanır.
- Modül docstring'indeki yeniden bölünen paragraf `ruff check` E501 verdi; satırlar yeniden bölündü.

### Testler

- `tests/test_overlay.py`'ye 4 test fonksiyonu eklendi; parametrelerle 5 örnek oluşur:
  - `test_secilen_yoksa_katman_ayni_kalir_secilen_diger_cizimleri_degistirmez`:
    - argümansız ve `secilen=None` çizimler bit bit aynıdır (boş, bir kutu, iki kutu, alt kenar kutusu);
    - seçilen varken ikinci kutu, etiketi ve sağ üst liste (600. sütunun sağı) piksel piksel aynıdır;
    - seçilen kişinin etiketi yerinde kalır.
  - `test_secilen_kutu_sari_digeri_yesil_merkezinde_olcekli_arti_vardir` (2 örnek: 960x540 kol 6, 1920x1080 kol 12):
    - `sira` 0 ve 1 için seçilen kutunun dört kenar ortası `SECILEN_KUTU_RENGI`, diğeri `KUTU_RENGI`;
    - artı kolları ±kol boyunca sarı;
    - köşegen noktalar (2/3 kol) ve kol uçlarının ötesi (1.5 kol) saydam;
    - `sira` aralık dışıysa (iki kutuda 2, boş listede 0) `ValueError`.
  - `test_aci_metni_bir_ondalikli_isaretli_ascii_ve_sonlu_aci_ister`:
    - (12.34, −20.06) → `az +12.3 yk -20.1`, (0, 5) → `az +0.0 yk +5.0`, (−0.0, −0.04) → `az +0.0 yk +0.0`, (`np.float64(-179.96)`, 90) → `az -180.0 yk +90.0`;
    - hepsi ASCII;
    - NaN, ±inf, `True`, `"12.3"` ve None iki argümanda da alan adlı `ValueError`.
  - `test_aci_satiri_etiketin_altinda_alt_kenarda_etiketle_birlikte_yaslanir`:
    - serbest durumda etiketin altındaki bölge düz çizimde boş, seçilende metin dolu;
    - alt kenarda blok aynı alt sınıra yaslanır, etiket bir satır yukarı çıkar, bantlar ve açı satırı pikselleri ötelenmiş olarak aynıdır;
    - sağ kenarda blok sola kayar, iki satır aynı sol sütundan başlar ve katmandan taşmaz.
- Testler `SecilenKisi`'yi elle kurar (`govde = (1, 0, 0)`, açılar bağımsız). Grup 4 bunun için norm ve açı tutarlılığını denetlemiyor.
- Grup testleri (`.venv/bin/pytest -q tests/test_overlay.py`): 13 geçti (8 mevcut + 5 yeni).

---

## Görev Grubu 6: Açılışta profil, eğim, ölçek ve görüş alanı kontrolü; çıkış kodu 2

Değişen dosyalar: `src/vision/insan_tespiti.py`, `tests/test_insan_tespiti.py`. `tespit_donusumu.py`, `tespit_kaydi.py`, `overlay.py`, `pi_donanim.py`, servis unit'i ve deploy aracı değişmedi. JSONL biçimi değişmedi: `jsonl_ac` ve `dongu`'ya dokunulmadı (Grup 7).

### Seçilen adlar

Görev listesinde bu grup için öneri ad yoktu. Seçilenler:

| Ne | Ad | Not |
|---|---|---|
| Hazırlanan dönüşüm | `_Calisma.donusum: OlcekliProfil \| None` | `__init__`'te None; yalnızca iki kontrol de geçince dolar |
| Ölçek + görüş alanı + açılış logu adımı | `_Calisma.donusumu_hazirla(profil: HazirProfil, kamera: Kamera) -> OlcekliProfil` | `kaydi_ac` ve `jsonl_ac` gibi `_Calisma` yöntemi; `self.donusum`'u kurar ve döndürür |
| Hata log metni | `_DONUSUM_AYAR_MESAJI = "dönüşüm (m10) ayar hatası: %s"` | iki dalda ortak |
| Testte sahte kamera | `AcilisKamerasi(SahteKamera)` | `ana_boyut`, `scaler_crop`, `scaler_crop_maximum` anahtar kelimeyle verilir; verilmeyen `SahteKamera`'daki gibidir |
| Testte model sayımı | `calistir_sahteyle(..., model_yap=None)` | `kamera_yap` ile simetrik; mevcut çağrılar değişmedi |

Alan adı `donusum`, Grup 4'teki `baslik_bilgisi(donusum: OlcekliProfil)` ve `acilis_logu_metni(donusum: OlcekliProfil)` parametre adıyla aynıdır. `ayarlar.donusum` (`DonusumBolumu`) ile karıştırılmaması için alanın yorumunda tipi yazılıdır.

### Açılış sırası (koddaki son hali)

`_ayarlarla_calistir`:

1. `profili_hazirla(ayarlar.donusum)`: profil + eğim. HEF'ten ve ekran kararından önce, kamera açılmadan.
2. `hef_dogrula(model_tanimi)`.
3. `ekran_karari(...)`; durma istendiyse kamera açılmadan çıkılır (değişmedi).
4. `calisma.kamera = kamera_ac(...)`.
5. `calisma.donusumu_hazirla(profil, calisma.kamera)`: `ana_akisa_olcekle(profil, kamera.ana_boyut)` → `gorus_alanini_dogrula(kamera.scaler_crop(), kamera.scaler_crop_maximum())` → açılış logu (INFO) → `self.donusum`.
6. `calisma.model = model_ac(...)` (Hailo).
7. `calisma.kaydi_ac(...)` (ham kayıt, oturum klasörü).
8. `calisma.jsonl_ac(...)` (JSONL, `baslik`).
9. `calisma.dongu(...)`.

### Grup 7 için

- `calisma.donusum` döngü başladığında hep doludur: 5. adım hata verirse döngüye gelinmez.
- `jsonl_ac` başlığa `baslik_bilgisi(self.donusum)` yazabilir. `dongu` `TespitDonusturucu(self.donusum.model)` kurabilir. Tip denetleyicisi için None kontrolü gerekir; ya da `jsonl_ac` gibi, `donusum = calisma.donusumu_hazirla(...)` dönüşü argüman olarak verilir. Seçim Grup 7'nindir.

### Kararlar

- **Profil + eğim hatası (1. adım):**
  - Fonksiyonun başında ayrı bir `try/except DonusumAyarHatasi` vardır ve doğrudan `CikisKodu.AYAR` döner. HEF kontrolünün deseniyle aynıdır.
  - `_Calisma` henüz kurulmadığı için kapatılacak kaynak yoktur.
  - Ekran kararından önce olduğu için profil hatasında `ekran.mod: otomatik`'in Wayland beklemesi (en çok 30 s) de yaşanmaz.
  - Eğim normalde bu dala gelmez. Hatalı eğim `ayarlari_yukle`'de `DonusumBolumu` tarafından reddedilir (`ValueError`); `calistir`'ın mevcut dalı bunu 2'ye eşler. Grup 2'nin bu davranışı burada `calistir` üzerinden doğrulandı, kodda değişiklik gerekmedi. `profili_hazirla`'nın eğim dalı savunma amaçlıdır (Grup 4).
- **Ölçek + görüş alanı hatası (5. adım):**
  - Ana `try` bloğunda, kameradan hemen sonra çalışır. `except DonusumAyarHatasi` dalı `HefUyumsuzHatasi` dalından sonra, `except Exception` dalından **önce**dir.
  - `DonusumAyarHatasi` `Exception`'dan türer. Genel daldan sonra yazılsaydı çalışma hatası (1) sayılırdı; dalın yorumu bunu söyler.
  - Ölçek kameradan okunan `kamera.ana_boyut`'la yapılır, `ayarlar.kamera.ana_genislik/ana_yukseklik` ile değil.
  - Kapanış sebebi `"dönüşüm ayar hatası"`dır; `program bitti: dönüşüm ayar hatası (çıkış kodu 2)` yazılır.
- **Log metni:** İki dal da `_DONUSUM_AYAR_MESAJI` ile ERROR yazar. `DonusumAyarHatasi`'nın mesajı sebebi, değerleri ve "Ne yapılmalı:" satırını zaten içerir (Grup 4); ana program ek öneri eklemez.
- **Açılış logu:** Yalnızca iki kontrol de geçince, Hailo açılmadan önce, `vision.insan_tespiti` loggerıyla INFO düzeyinde tek bir kayıt olarak yazılır (`acilis_logu_metni`). Kontrol başarısız olursa yazılmaz: hata mesajı ilgili değerleri (profil boyutu ve yolu, ana akış boyutu ya da iki dikdörtgen) zaten içerir.
  - Görüş alanı okunamadıysa `gorus_alanini_dogrula`'nın WARNING'i açılış logundan önce gelir.
  - Yer tutucu profilin m10 uyarısı (`vision.kamera_modeli`) 1. adımda yazılır.
- **Kapanış:** `_Calisma.kapat`'ın kodu değişmedi; yalnızca docstring'ine açılmamış kaynakların atlandığı yazıldı.
  - 5. adımda hata olursa `kayit`, `jsonl` ve `model` None'dır. Kapanış yalnızca önizleme → kamera'dır.
  - `bitis` yazılmaz, çünkü JSONL açılmadı. Oturum klasörü ve JSONL dosyası oluşmaz, çünkü `kaydi_ac` ve `jsonl_ac` çağrılmadı.
  - Testte kapanış olayları `["onizleme", "kamera"]`'dır.
- **Değişmeyenler:** Döngüdeki `ValueError` (NMS biçim hatası) hâlâ genel dalda, çalışma hatasıdır (1). Mevcut çıkış kodu testleri (1, 2, 3, 4, 5) değiştirilmeden geçer. Servis unit'i değişmedi; `RestartPreventExitStatus=2 3 4 5` zaten 2'yi içerir.
- **Docstring'ler:**
  - Modül docstring'inde başlangıç sırası yenilendi. Profil hatasının kamera açılmadan, ölçek ve görüş alanı hatalarının Hailo, kayıt ve JSONL açılmadan verildiği yazıldı.
  - Kapanışta yalnızca açılmış kaynakların kapatıldığı yazıldı.
  - Çıkış kodu 2'nin sebepleri madde madde yazıldı: ayar/komut satırı ve eğim, profil, en-boy oranı, ScalerCrop. Döngüdeki `ValueError`'ın 1 olduğu da yazıldı.
  - `CikisKodu.AYAR`'ın satır yorumu yeni sebepleri sayar.

### Testlerin hata yakaladığının kontrolü (mutasyon)

Kod geçici olarak bozuldu, yeni testler çalıştırıldı, dosya yedekten geri yüklendi (`cmp` ile doğrulandı). Beş bozmanın hepsi yakalandı:

| Bozma | Kırılan test |
|---|---|
| `except DonusumAyarHatasi` dalı `except Exception`'dan sonraya alındı | en-boy ve görüş alanı durumları (kod 1 döndü) |
| `donusumu_hazirla` `model_ac`'tan sonraya alındı | en-boy ve görüş alanı durumları (Hailo açıldı, kapanışta `hailo`) |
| Profil adımı HEF'ten sonraya alındı | HEF yok + profil yok (kod 3 döndü) |
| Ölçek ayardaki boyutla yapıldı | en-boy durumu (kod 0 döndü) |
| Açılış logu kaldırıldı | açılış logu testinin iki örneği |

### Karşılaşılan sorunlar

Önemli bir sorun çıkmadı.
- İlk taslakta profil/eğim testi `(durum, sebep)` ile parametreliydi. Türkçe karakterli `sebep` metinleri test kimliklerinde kaçışlı görünüyordu (`y\xfcklenemedi`). Bu yüzden test yalnızca `durum` ile parametrelendi; profil sebepleri `PROFIL_HATALARI` sözlüğünde durur.
- Uygulamadan önce çalıştırılan yeni testlerden altı eğim örneği zaten geçiyordu; diğer 10 örnek kırıktı. Bu beklenen durumdur: eğim Grup 2'den beri ayar yüklemesinde reddediliyor.
- Modül docstring'inin ilk taslağındaki "Hazırlanan dönüşüm ve açılış logu ... yazılır" cümlesi anlamca yanlıştı (dönüşüm yazılmaz); düzeltildi.

### Testler

- `tests/test_insan_tespiti.py`'ye 5 test fonksiyonu eklendi; parametrelerle 16 örnek oluşur:
  - `test_profil_ya_da_egim_hatasi_kamera_acilmadan_cikis_kodu_2_verir` (9 örnek):
    - profil yok, bozuk YAML, bilinmeyen anahtar (`kamera.odak`);
    - eğim `-0.1`, `90.1`, `.nan`, `NaN`, `otuz`, `true` (`--ayarla` ile).
    - Beklenenler: kod 2; `kamera_ac` çağrılmadı ve kapanış olayı yok; mesajda sebep ve yapılacak iş (profilde çözülmüş yol ve "Ne yapılmalı:", eğimde alan adı ve "--ayarla/kısa bayrakları düzeltin"); `kayitlar/` ve `tespit/` oluşmadı.
  - `test_olcek_ya_da_gorus_alani_hatasi_hailo_kayit_ve_jsonl_acilmadan_cikis_kodu_2_verir` (2 örnek):
    - en-boy uyumsuz (kamera `ana_boyut` 1920x1088, ayar 1920x1080);
    - görüş alanı kırpık (`ScalerCrop` (576, 324, 3456, 1944) ≠ `ScalerCropMaximum` (0, 0, 4608, 2592)).
    - Beklenenler: kod 2; kamera açıldı ama kare alınmadı; `model_ac` çağrılmadı (`model_yap` ile sayıldı); kapanış olayları `["onizleme", "kamera"]`; oturum klasörü ve JSONL yok; mesajda değerler ve "Ne yapılmalı:"; "çalışma hatası" yazılmadı.
  - `test_hef_ve_profil_yoksa_once_profil_denetlenir_cikis_kodu_2_verir`: kod 2 (3 değil), kamera açılmadı, HEF mesajı (HEF yolu, `sha256sum`) yazılmadı.
  - `test_gorus_alani_degeri_okunamazsa_uyari_yazilir_program_surer` (2 örnek: `ScalerCrop` None, `ScalerCropMaximum` None): kod 0, `vision.tespit_donusumu`'ndan tek WARNING, JSONL'de 5 kare ve `bitis`, Hailo kapanışta kapatıldı.
  - `test_acilis_logu_profili_olcegi_montaji_ve_bayraklari_info_duzeyinde_yazar` (2 örnek: ayar dosyasındaki 35, `--ayarla donusum.kamera_egimi_der=40`):
    - açılış logu `vision.insan_tespiti`'den tek bir INFO kaydıdır;
    - içinde: çözülmüş profil yolu ve `dosya_sha256` değeri, 2304x1296 → 1920x1080, s_x ve s_y 0.833333, fx/fy 1478.271, cx/cy 959.917/539.917, eğim ve eğimle kurulan pitch (−0.610865 / −0.698132), profilin pitch'i −0.610865, roll, yaw, öteleme, iki `yer_tutucu` bayrağı ve seçim kuralı;
    - yer tutucu profil için yalnızca `vision.kamera_modeli` WARNING'i var, ERROR yok.
- Grup testleri (`.venv/bin/pytest -q tests/test_insan_tespiti.py tests/test_tespit_donusumu.py`): 70 geçti (54 mevcut + 16 yeni).
- Commit öncesi tam kontrol (`ruff format`, `ruff check`, `pytest -q`): 331 geçti, 1 atlandı. Grup öncesi 315 geçti, 1 atlandı.
