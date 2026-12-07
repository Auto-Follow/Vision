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

---

## Görev Grubu 7: JSONL `bicim_surumu` 2, FRD süreleri ve döngü entegrasyonu

Değişen dosyalar: `src/vision/tespit_kaydi.py`, `src/vision/insan_tespiti.py`, `tests/test_tespit_kaydi.py`, `tests/test_insan_tespiti.py`. `tespit_donusumu.py`, `overlay.py`, `pi_donanim.py`, servis unit'i ve deploy aracı değişmedi. Görev listesindeki sapma 1 gereği JSONL v2 ile döngü aynı commit'tedir: `kare_yaz`'ın tek çağıranı `_Calisma.dongu`'dur, ayrı commit'lerde aradaki commit `tests/test_insan_tespiti.py`'yi kırardı.

### Seçilen adlar

| Öneri | Seçilen | Yer |
|---|---|---|
| `BICIM_SURUMU` = 2, `ASAMALAR`'a `"donusum"` | aynı; `ASAMALAR` = (`kare_alma`, `on_isleme`, `cikarim`, `son_isleme`, `donusum`) | `tespit_kaydi.py` |
| yuvarlama sabitleri | `_GOVDE_ONDALIK: int = 6`, `_ACI_ONDALIK: int = 3`; ms için mevcut `_MS_ONDALIK = 3` | `tespit_kaydi.py` |
| `kare_yaz` yeni alanları | `tespit_frd_ms`, `sensorden_frd_ms`, `secilen`; üçü de **zorunlu, anahtar kelimeli** (`*` sonrası, varsayılansız) | `tespit_kaydi.py` |
| `baslik_yaz` yeni alanları | `scaler_crop_maximum: Sequence[int] \| None`, `donusum: Mapping[str, object]`; ikisi de zorunlu | `tespit_kaydi.py` |
| `KareOlcumu` alanları (öneri) | `frd_uretildi: bool`, `donusum_hatasi: bool` (zorunlu) | `tespit_kaydi.py` |
| `Ozet` sayaçları | `frd_sayisi: int`, `donusum_hata_sayisi: int` | `tespit_kaydi.py` |
| özet metni `frd=N donusum_hata=M` | aynı | `ozet_metni` |
| özetteki FRD gecikme adları | `tespit_frd`, `sensorden_frd` (`KareOlcumu.sureler_ms` anahtarları; JSONL'deki `_ms` eki yok, mevcut `overlay` gibi) | döngü ve özet |
| saat parametresi `monotonik_ns` | `calistir(..., monotonik_ns: MonotonikSaat = time.monotonic_ns)`; tip takma adı `type MonotonikSaat = Callable[[], int]` | `insan_tespiti.py` |
| (öneri yok) yardımcılar | `tespit_kaydi`: `_yuvarla`, `_secilen_sozlugu`, `_frd_alanlari`, `_OZET_SIRASI`; `insan_tespiti`: `_Calisma._hazir_donusum`, `_Calisma._sensorden_frd_ms` | modüle özel |

`kare_yaz`'ın yeni alanları bilerek varsayılansızdır: "FRD yok" (`None`) meşru bir değerdir, varsayılan olsaydı çağıranın unuttuğu alan sessizce `null` yazılırdı. Testler FRD'siz kareler için `FRD_YOK = {"tespit_frd_ms": None, "sensorden_frd_ms": None, "secilen": None}` sözlüğünü kullanır. `KareOlcumu`'nun yeni alanları da aynı gerekçeyle zorunludur.

### JSONL v2 alan sırası (koddaki son hali)

- `baslik`: `tur`, `bicim_surumu` (2), `program_surumu`, `vision_commit`, `python_surumu`, `model`, `ayarlar`, `kamera` {`yapilandirma`, `scaler_crop`, `scaler_crop_maximum`}, `donusum`, `oturum_klasoru`, `baslangic_duvar_saati`.
  - `donusum` bloğu `kamera`'dan sonradır: ana akış boyutu kameradan okunduğu için kamera bilgisinin ardından okunması doğaldır. Blok `baslik_bilgisi(olcekli)`'nin aynısıdır (anahtar sırası Grup 4'teki gibi, değerler yuvarlanmaz).
  - `tespit_kaydi` `donusum`'u `Mapping` olarak alır, `OlcekliProfil` olarak değil: kayıt modülü profil tipine bağlanmaz, bloğun içeriği tek yerde (`baslik_bilgisi`) kurulur. Eşleme değilse `ValueError`.
- `kare`: `tur`, `kare_no`, `sensor_ts_ns`, `duvar_saati`, `sureler_ms` (beş aşama), `tespit_frd_ms`, `sensorden_frd_ms`, `insanlar`, `secilen`. Sıra spec madde 8'deki listeyle aynıdır; `insanlar` değişmedi.
- `secilen`: `{"sira": 0, "govde": [x, y, z], "aci_der": {"azimut": ..., "yukselis": ...}}` ya da `null`.

Laptopta sahte kamera/modelle üretilen bir satır (Pi profili, eğim 35; `sensorden_frd_ms` büyüktür çünkü sahte sensör zamanı 5 s, saat gerçektir):

```json
{"tur":"kare","kare_no":1,"sensor_ts_ns":5000000000,"duvar_saati":"2026-12-07T16:19:26.058+03:00","sureler_ms":{"kare_alma":1.008,"on_isleme":1.448,"cikarim":0.009,"son_isleme":0.722,"donusum":0.923},"tespit_frd_ms":3.101,"sensorden_frd_ms":8018982.468,"insanlar":[{"x1":480.0,"y1":270.0,"x2":960.0,"y2":810.0,"cx":720.0,"cy":540.0,"conf":0.9},{"x1":1200.0,"y1":180.0,"x2":1680.0,"y2":900.0,"cx":1440.0,"cy":540.0,"conf":0.6}],"secilen":{"sira":0,"govde":[0.808689,-0.160525,0.56591],"aci_der":{"azimut":-11.227,"yukselis":-34.466}}}
```

Özet satırının biçimi:

```
özet: fps=29.8 kare=30 kisi=1 (en çok 2) frd=28 donusum_hata=0 | medyan/p95 ms: kare_alma=... on_isleme=... cikarim=... son_isleme=... donusum=0.2/0.3 tespit_frd=.../... sensorden_frd=.../... overlay=...
```

### Kararlar

- **Yuvarlama ve −0.0:** `govde` 6, açılar 3, ms 3 ondalık. Yeni `_yuvarla` sonuca `+ 0.0` ekler; böylece −0.0 yazılmaz (Grup 1'deki gerekçe: "−0.0" yön işareti gibi görünürdü). Seçilen kişinin y bileşeni ya da yükselişi sıfıra çok yakınsa yuvarlama −0.0 verirdi. `_ms` de `_yuvarla`'yı kullanır; negatif olmayan sürelerde sonuç değişmez. `insanlar` için kullanılan `_kutu_sozlugu`'na dokunulmadı (kırpılmış koordinatlar negatif olmaz, alan değişmemeli).
- **`sensorden_frd_ms` doğrulaması:** Mevcut `_ms` negatifi reddediyordu. `_ms`'e anahtar kelimeli `negatif_olabilir: bool = False` eklendi; yalnızca `sensorden_frd_ms` `True` ile çağrılır. Sonlu olmayan, bool ya da sayı olmayan değer iki alanda da `ValueError` verir. `tespit_frd_ms` iki `perf_counter_ns` arasındaki farktır, negatif olamaz; negatif değer reddedilir.
- **Spec'e ek kural: üç alan birlikte dolu ya da birlikte `null`.** `_frd_alanlari` `secilen`, `tespit_frd_ms` ve `sensorden_frd_ms`'ten biri dolu, biri None ise `ValueError` verir. Gerekçe: spec madde 7'nin "FRD yokken null" kararı ve modül docstring'indeki ayırt etme kuralı ("kişi yok" ↔ boş `insanlar`; "dönüşüm sonuç vermedi" ↔ dolu `insanlar` + `null` `secilen`) bu tutarlılığa dayanır. Çağıran hatası satır yazılmadan yakalanır.
- **Spec'e ek kural: `secilen.sira` `insanlar`'ın indeksi olmalı**, `secilen` de `SecilenKisi` olmalı (sözlük kabul edilmez). `SecilenKisi` kendi alanlarını (`sira` ≥ 0, `govde` 3 sonlu sayı, açılar sonlu) zaten doğrular.
- **Bağımlılık:** `tespit_kaydi` tip denetimi için `vision.tespit_donusumu`'ndan `SecilenKisi`'yi import eder (`overlay` ile aynı yön). `tespit_donusumu` `tespit_kaydi`'yı import etmez, döngü yoktur. Bu import OpenCV'yi dolaylı yükler; `tespit_kaydi`'nın tek çağıranı `insan_tespiti` zaten yüklüyor. Modül docstring'indeki "saf modül" cümlesi buna göre güncellendi. Donanım kütüphaneleri yüklenmez (mevcut alt süreç testi geçiyor).
- **Süre noktaları (`_Calisma.dongu`):** t0 kare alma başı, t1 `kare_al` dönüşü (letterbox başı), t2 letterbox sonu, t3 çıkarım sonu, t4 `ana_akisa_donustur` sonu, **t5 `donusturucu.donustur(kutular)` dönüşü** (FRD hazır; kişi yoksa ya da sonuç yoksa seçimin bitişi), t6 overlay başı (eski t5, yeniden adlandırıldı).
  - `sureler_ms.donusum` = t4 → t5, her karede.
  - `tespit_frd_ms` = t1 → t5, yalnızca FRD varsa.
  - `sensorden_frd_ms` = (`monotonik_ns()` − `sensor_ts_ns`) / 1e6. Saat t5'in hemen ardından, yalnızca FRD varsa okunur; `perf_counter_ns` ile karıştırılmaz.
- **Saat enjeksiyonu:** `calistir(monotonik_ns=time.monotonic_ns)` → `_ayarlarla_calistir(..., monotonik_ns)` (özel fonksiyonda zorunlu) → `_Calisma(ayarlar, durma, monotonik_ns)`. Diğer açıcılardan farklı olarak varsayılan None değil, doğrudan `time.monotonic_ns`'tir (görev listesi önerisi). Saniyelik özetin zamanlaması (`time.monotonic()`) enjekte edilmedi; spec yalnızca `sensorden_frd_ms`'in saatini ister.
- **Negatif saat uyarısı:** `_Calisma._sensorden_frd_ms` ilk negatif farkta bir WARNING yazar: değer (3 ondalık), saat ve sensör zamanı, "SensorTimestamp'in CLOCK_MONOTONIC ile aynı saat olduğu **varsayımı** bu karede tutmuyor", değerin olduğu gibi yazıldığı, döngünün sürdüğü ve uyarının bir kez yazıldığı. Bayrak (`_saat_uyarildi`) çalıştırma başına birdir. Varsayım kesinleşmiş gibi yazılmadı.
- **Dönüştürücü ve başlık:** `TespitDonusturucu(self._hazir_donusum().model)` döngü başında bir kez kurulur. `jsonl_ac` başlık bloğunu (`baslik_bilgisi`) **dosyayı açmadan önce** hesaplar; dönüşüm hazır değilse (açılış sırası hatası) boş bir JSONL dosyası kalmaz. `_hazir_donusum` `self.donusum` None ise `RuntimeError` verir (çalışma hatası, 1); normal akışta olmaz, tip denetleyicisi için de gereklidir. Grup 6 notundaki iki seçenekten `self.donusum` kullanımı seçildi: görev özeti (`self.donusum.model`, `baslik_bilgisi(self.donusum)`) bunu istiyordu.
- **Özet:**
  - FRD gecikmeleri `KareOlcumu.sureler_ms`'e yalnızca FRD'li karede konur; "yalnızca değeri olan karelerden" kuralı mevcut medyan hesabıyla kendiliğinden sağlanır (spec "Existing Code to Leverage").
  - `frd_sayisi` ve `donusum_hata_sayisi` penceredeki bayrakların toplamıdır.
  - **Spec'e ek karar: özet satırında sabit sıra.** Önceden gecikmeler ilk görülme sırasıyla yazılıyordu. Pencerenin ilk karesinde kişi yoksa `tespit_frd`/`sensorden_frd` `overlay`'den sonraya düşer, satırın düzeni saniyeden saniyeye değişirdi. `_OZET_SIRASI` = `ASAMALAR` + (`tespit_frd`, `sensorden_frd`); bunlar önce, diğerleri (ör. `overlay`) ilk görülme sırasıyla sonra gelir. Grup 9'da logdan değer okumayı kolaylaştırır. `Ozet.gecikmeler_ms` docstring'i buna göre güncellendi.
- **Overlay:** `overlay_ciz(..., secilen=sonuc.secilen)`. Kişi yoksa ya da dönüşüm sonuç vermezse `secilen` None'dır ve çizim Grup 5'teki gibi `secilen`'siz çizimle aynıdır.
- **Docstring'ler:** `insan_tespiti` modül docstring'inin döngü bölümü yeniden yazıldı: dönüşüm adımı, geçici seçim kuralı, `donusum`/`tespit_frd_ms`/`sensorden_frd_ms` tanımları, null kuralı ve gerekçesi, özet sayaçları. `tespit_kaydi` modül docstring'i v2 alanlarını, v1'e göre farkı, `secilen`'in ICD hedef vektörü olmadığını, seçim kuralının geçiciliğini ve iki "yok" durumunun `insanlar`'dan ayırt edildiğini yazar. Frame'ler, piksel kuralı ve saat eşliği varsayım olarak yazıldı.

### Testlerin hata yakaladığının kontrolü (mutasyon)

Kod geçici olarak bozuldu, iki test dosyası çalıştırıldı, dosya yedekten geri yüklendi (`cmp` ile doğrulandı). 14 bozmanın hepsi yakalandı:

| Bozma | Yakalayan test |
|---|---|
| saat enjekte edilmedi (`time.monotonic_ns` doğrudan) | sahte saat testi |
| `tespit_frd_ms` t4'ten | aşama toplamı kontrolü |
| `tespit_frd_ms` t0'dan (kare alma dahil) | aşama toplamı kontrolü |
| overlay'e `secilen` verilmedi | kısa döngü (sarı piksel) |
| FRD gecikmeleri her karenin ölçümüne kondu | sahte saat testi (özet ölçümleri) |
| negatif saat uyarısı her seferinde | sahte saat testi (tek uyarı) |
| `donusum_hatasi` bayrağı hep False | null durumları testi |
| `frd_uretildi` = kişi var mı | null durumları testi |
| negatif `sensorden_frd_ms` reddedildi | kare v2 testi |
| özet sırası ilk görülme sırası | özet testi |
| −0.0 normalize edilmedi | kare v2 testi |
| `govde` 3 ondalık | kare v2 testi |
| `secilen.sira` aralık kontrolü yok | kare v2 testi |
| `scaler_crop_maximum` başlığa yazılmadı | başlık testi |

### Ölçüm (laptop)

- Sahte kamera/modelle 300 kare (2/3'ünde kişi), ilk 50 kare atlanarak: `donusum` medyan/p95 0.2/0.3 ms, `tespit_frd` 0.6/0.7 ms (sahte çıkarım ~0). İlk karede `donusum` ~0.9 ms'dir (OpenCV'nin ilk çağrısı).
- Bu laptop ölçümüdür. Pi'de `donusum` medyanı (≤ 1 ms hedefi), `tespit_frd_ms`, `sensorden_frd_ms` ve FPS Grup 9'da ölçülür.

### Karşılaşılan sorunlar

Önemli bir sorun çıkmadı.
- Kısa döngü testinde saniyelik özet satırı oluşmaz (döngü 1 s'den kısa sürer). Sayaçları döngü üzerinden sınamak için testler `insan_tespiti.SaniyelikOzet`'i `ekle`'yi kaydeden bir alt sınıfla değiştirir (`monkeypatch`, mevcut `HamKayit` deseni) ve kaydedilen `KareOlcumu`'lardan `ozet_hesapla` ile özet kurar.
- Sahte saatin değeri, çağrı sayısına değil son alınan kareye bağlandı (`kamera._sayac`). Böylece test saatin kaç kez okunduğuna bağlı kalmaz; değerler yine birebir tutar.
- Güçlü distorsiyonlu profil yardımcısı `tests/test_tespit_donusumu.py`'de duruyordu. Testler arasında import yerine `tests/test_insan_tespiti.py`'ye küçük bir kopyası (`GUCLU_DISTORSIYON`, `guclu_distorsiyonlu_profil`) kondu; gerekçesi için o dosyaya gönderme yapıldı. `conftest.py` açmak bu tek yardımcı için gereksizdi.

### Testler

- `tests/test_tespit_kaydi.py` (11 → 13 test):
  - Yeni `test_kare_satiri_v2_frd_sureleri_ve_secilen_yuvarlanir_null_kurali_negatif_gecikme`: alan sırası, beş aşama, 3 ondalıklı FRD süreleri, `secilen` yuvarlaması (6/3) ve −0.0, negatif `sensorden_frd_ms`'in yazılması, "dönüşüm sonuç vermedi" ve "kişi yok" satırları, 10 hatalı çağrı (negatif/NaN/inf/bool/metin süre, birlikte-dolu kuralı, `sira` aralığı, yanlış tip) ve hatalı çağrıların satır yazmaması.
  - Yeni `test_ozet_frd_gecikmeleri_yalniz_frd_karelerinden_sayaclar_satirda`: FRD medyan/p95'i yalnızca FRD'li karelerden (negatif değer dahil), `frd=3 donusum_hata=2`, sabit gecikme sırası, boş özet.
  - Güncellenen: `test_satir_turleri_beklenen_alanlara_sahip` (başlık alan sırası, `bicim_surumu` 2, `scaler_crop_maximum`, gerçek `donusum` bloğu), `test_baslik_ilk_satir_...` (`scaler_crop_maximum` null), `test_kare_satiri_..._sureler_bes_asama` (adı "dört aşama"dan değişti; `donusum` eksikse `ValueError`), diğer çağrılar yeni argümanlarla; `olcum` yardımcısı yeni `KareOlcumu` alanlarıyla.
- `tests/test_insan_tespiti.py` (44 → 49 test):
  - Yeni `test_en_yuksek_confli_kisi_secilir_secilen_m10_ile_bagimsiz_hesaplanana_esittir`: NMS'te düşük conf'lu kişi önce verilir; `secilen`, `tespit_donusumu` kullanılmadan m10 zinciriyle (profil → `montaj_egimini_ayarla(35)` → `ic_parametreleri_olcekle(1920, 1080)` → `pikselden_govde_dogrultusu(model, 719.5, 539.5)` → `govde_acilari_der`, yuvarlanmış) hesaplanan değere eşittir; `tespit_frd_ms` ≥ `donusum` ve aşama toplamına (letterbox + çıkarım + NMS + dönüşüm) 2.5e-3 ms içinde eşittir.
  - Yeni `test_sensorden_frd_sahte_saatle_birebir_negatif_deger_yazilir_tek_uyari_dongu_surer`: kişili/kişisiz kareler sırayla; `sensorden_frd_ms` = [41.25, null, −2.5, null, −1.0] birebir; iki negatiften tek WARNING; döngü sürer; özet ölçümünde FRD gecikmesi yalnızca FRD'li karelerde, `frd=3`, `sensorden_frd` medyanı −1.0.
  - Yeni `test_kisi_yoksa_ya_da_donusum_sonuc_vermezse_secilen_ve_frd_sureleri_null_dongu_surer` (3 örnek: `kisi_yok`, `cozum_yok` k1 = −10 profili `--ayarla` ile, `gecersiz_girdi` `monkeypatch` ile): `secilen` ve FRD süreleri null, `insanlar` boş/dolu, tür başına tek WARNING, `donusum_hata` sayacı 0/5, FRD gecikmesi özete girmez, çıkış kodu 0, önizlemede sarı yok.
  - Güncellenen: `test_kisa_dongu_jsonl_kayit_ve_overlay` (`bicim_surumu` 2, `scaler_crop_maximum`, `donusum` bloğu, beş aşama sırası, her karede `secilen.sira` 0, önizleme katmanında sarı piksel). `SahteKamera` son katmanı saklar (`son_katman`), `calistir_sahteyle` `monotonik_ns` alır.
- Grup testleri (`.venv/bin/pytest -q tests/test_tespit_kaydi.py tests/test_insan_tespiti.py tests/test_tespit_donusumu.py tests/test_overlay.py`): 101 geçti.
- Commit öncesi tam kontrol (`ruff format`, `ruff check`, `pytest -q`): 338 geçti, 1 atlandı. Grup öncesi 331 geçti, 1 atlandı.

---

## Görev Grubu 8: Test boşluk analizi, README ve tam kontrol

Değişen dosyalar: `README.md`, `tests/test_insan_tespiti.py`. `src/` ve config dosyaları değişmedi.

### Grup 1–7 testlerinin gözden geçirilmesi (8.1)

Grup 1–7'de 39 yeni test fonksiyonu yazıldı; parametrelerle 121 test örneği oluşur (tam kontrol: grup öncesi 217 geçti, Grup 7 sonunda 338 geçti, ikisinde de 1 atlandı). Beklenen aralık 30–45 fonksiyondu.

| Dosya | Yeni fonksiyon | Grup | Güncellenen mevcut testler |
|---|---|---|---|
| `tests/test_kamera_modeli.py` | 4 | 1 | — |
| `tests/test_gorus_dogrultusu.py` | 4 | 1 | yalnızca importlar ve modül docstring'i |
| `tests/test_tespit_ayarlari.py` | 6 | 2 | eksik/bilinmeyen anahtar testine 4 satır, JSON gidiş-dönüşüne `donusum` |
| `tests/test_tespit_donusumu.py` (yeni) | 8 | 4 | — |
| `tests/test_overlay.py` | 4 | 5 | — |
| `tests/test_tespit_kaydi.py` | 2 | 7 | başlık ve kare testleri v2'ye; "dört aşama" testi "beş aşama" oldu |
| `tests/test_insan_tespiti.py` | 11 (Grup 3: 3, Grup 6: 5, Grup 7: 3) | 3, 6, 7 | kısa döngü testi v2'ye; sahte kameralara `scaler_crop_maximum` |

- Testlerin hepsi donanımsızdır; picamera2, libcamera ve hailo_platform sahte modüllerle ya da `Protocol` sahteleriyle yerine konur. Mevcut yardımcılar (`SahteKamera`, `SahteModel`, `INSAN`, `calistir_sahteyle`, `ILIMLI_DISTORSIYON`) kullanılmış, uyarılar `caplog` ile, saat sahte saatle sınanmıştır.
- Grup 4–7'de testlerin hata yakaladığı geçici bozmalarla (mutasyon) kontrol edilmişti; o gruplardaki tablolar geçerli.
- Gözden geçirmede düzeltme gerektiren bir test bulunmadı. Bilinçli tek tekrar `GUCLU_DISTORSIYON` profilinin iki dosyada durmasıdır (Grup 7 kararı; bir yardımcı için `conftest.py` açılmadı).

### Spec madde 10 eşleştirmesi (8.2)

| Konu | Spec madde 10'daki beklenti | Kapsayan testler (`dosya::fonksiyon`) | Eksik |
|---|---|---|---|
| Ölçek | fx' = fy' ≈ 1478.271, cx' ≈ 959.917, cy' ≈ 539.917 | `test_kamera_modeli.py::test_ic_parametreler_ana_akis_boyutuna_olceklenir`; `test_tespit_donusumu.py::test_ana_akisa_olcekleme_beklenen_degerleri_verir_en_boy_uyumsuzlugunu_reddeder`; açılış logunda `test_insan_tespiti.py::test_acilis_logu_profili_olcegi_montaji_ve_bayraklari_info_duzeyinde_yazar` | yok |
| | aynı fiziksel nokta için aynı doğrultu (distorsiyonsuz < 1e-9 rad, distorsiyonlu yakınsama mertebesi) | `test_gorus_dogrultusu.py::test_olceklenmis_model_ayni_fiziksel_nokta_icin_ayni_dogrultuyu_verir` (9 nokta; < 1e-9 ve < 1e-8 rad) | yok |
| | 1920x1088 → `ValueError` | `test_kamera_modeli.py::test_en_boy_orani_toleransi_asilinca_deger_hatasi_verir` (1081 kabul; 1082, 1088 red); `test_tespit_donusumu.py::test_ana_akisa_olcekleme_...`; ana programda kod 2: `test_insan_tespiti.py::test_olcek_ya_da_gorus_alani_hatasi_hailo_kayit_ve_jsonl_acilmadan_cikis_kodu_2_verir[en_boy_uyumsuz]` | yok |
| Kaydırma | −0.5 kaydırması | `test_tespit_donusumu.py::test_ilk_kutu_kaydirilip_tek_cagriyla_donusturulur_kutu_yoksa_secilen_yok` (m10 tam bir kez (719.5, 539.5) ile çağrılır); döngüde `test_insan_tespiti.py::test_en_yuksek_confli_kisi_secilir_secilen_m10_ile_bagimsiz_hesaplanana_esittir` (bağımsız zincir cx − 0.5) | yok |
| | dört kenara değen kutular sonlu sonuç verir; eğim 0'da sağ kenar ≈ +33° | `test_tespit_donusumu.py::test_kenar_kutulari_sonlu_birim_vektor_verir_yatay_kenar_yarim_gorus_alanidir` (11 örnek; +32.9886°, tolerans 0.02°) | yok |
| Eğim | principal point 0/35/45 (ve 90) doğrultuları | `test_gorus_dogrultusu.py::test_montaj_egimi_principal_pointi_bilinen_dogrultuya_cevirir` (yükseliş = −eğim dahil); `test_kamera_modeli.py::test_montaj_egimi_yalnizca_pitchi_degistirir` | **Eksikti:** `--ayarla` ile verilen eğimin döngüdeki `secilen`'e ulaştığı sınanmıyordu (yalnızca açılış logunda 40 vardı). 8.3'te eklendi. |
| | 90 kabul edilir | `test_tespit_ayarlari.py::test_kamera_egimi_kapali_araliktaki_degeri_kabul_eder` (0, 90, 37.5); 90° doğrultusu yukarıdaki testte | yok |
| | −0.1, 90.1, NaN, metin, bool `--ayarla` ile → kod 2 | `test_insan_tespiti.py::test_profil_ya_da_egim_hatasi_kamera_acilmadan_cikis_kodu_2_verir` (`-0.1`, `90.1`, `.nan`, `NaN`, `otuz`, `true`); birim: `test_tespit_ayarlari.py::test_gecersiz_kamera_egimi_alan_adiyla_reddedilir`, `test_kamera_modeli.py::test_gecersiz_montaj_egimi_deger_hatasi_verir` | yok |
| Profil yolu | YAML'deki göreli yol ayar klasörüne göre | `test_tespit_ayarlari.py::test_repodaki_ayarlarda_profil_yolu_ayar_klasorune_gore_mutlak_cozulur`, `::test_kopyalanan_ayar_dosyasinda_profil_kopyanin_klasorune_gore_cozulur`, `::test_sembolik_bagda_profil_yolu_cekirdegin_cozdugu_gibi_cozulur`; ana programda başlıkta çözülmüş Pi profili: `test_insan_tespiti.py::test_kisa_dongu_jsonl_kayit_ve_overlay` | yok |
| | `--ayarla` ile göreli yol, `~`, mutlak yol | `test_tespit_ayarlari.py::test_ayarla_ile_verilen_profil_yolu_ayni_kurala_uyar` (5 örnek, kuralın bedeli dahil) | **Eksikti:** ana programda `--ayarla` ile verilen göreli yolun çalışma klasöründen bağımsız çözülüp o profilin yüklendiği ve `kayit.log` `BASLA` satırına çözülmüş yolun yazıldığı sınanmıyordu. 8.3'te eklendi. |
| | profil yok ya da geçersiz → kod 2 | `test_insan_tespiti.py::test_profil_ya_da_egim_hatasi_...` (`profil_yok`, `bozuk_yaml`, `bilinmeyen_anahtar`), `::test_hef_ve_profil_yoksa_once_profil_denetlenir_cikis_kodu_2_verir`; birim: `test_tespit_donusumu.py::test_profil_hatasi_cozulmus_yolu_yol_kuralini_ve_yapilacagi_soyler` | yok. Not: profilin var olup okunamadığı `OSError` dalı (ör. yol bir klasör) hiçbir testte yok; madde 10 listesinde de yok ve istisnai bir durum olduğu için eklenmedi. |
| | yer tutucu profilde yalnızca uyarı | `test_insan_tespiti.py::test_acilis_logu_...` (WARNING var, ERROR yok, kod 0); `test_tespit_donusumu.py::test_profil_hazirlama_egimi_uygular_gerisini_ve_sha256yi_profilden_alir` | yok |
| ScalerCrop | eşit → devam | `test_tespit_donusumu.py::test_gorus_alani_esitse_gecer_farkliysa_hata_okunamadiysa_uyarir`; bütün döngü testleri (`SahteKamera` iki değeri eşit verir) | yok |
| | farklı → kod 2 | `test_insan_tespiti.py::test_olcek_ya_da_gorus_alani_hatasi_...[gorus_alani_kirpik]` | yok |
| | biri None → uyarı ve devam | `test_insan_tespiti.py::test_gorus_alani_degeri_okunamazsa_uyari_yazilir_program_surer` (2 örnek); okuma tarafı: `::test_scaler_crop_maximum_once_ozellikten_okunamazsa_kontrolun_max_degerinden`, `::test_scaler_crop_maximum_okunamazsa_none_doner_uyari_yazilir_istisna_yukselmez`, `::test_kamera_ac_scaler_crop_maximumu_configuredan_sonra_okur_kameraya_verir_ve_loglar` | yok |
| Null durumları | kişi yok, None, `ValueError`: FRD süreleri null, uyarı bir kez, sayaçlar | `test_insan_tespiti.py::test_kisi_yoksa_ya_da_donusum_sonuc_vermezse_secilen_ve_frd_sureleri_null_dongu_surer` (3 örnek); birim: `test_tespit_donusumu.py::test_cozum_yok_ve_gecersiz_girdi_secileni_bos_birakir_tur_basina_tek_uyari_yazar` | yok |
| | medyanlar yalnızca FRD karelerinden | `test_insan_tespiti.py::test_sensorden_frd_sahte_saatle_birebir_negatif_deger_yazilir_tek_uyari_dongu_surer` (kişili/kişisiz karışık); `test_tespit_kaydi.py::test_ozet_frd_gecikmeleri_yalniz_frd_karelerinden_sayaclar_satirda` | yok |
| JSONL v2 | başlık alanları | `test_tespit_kaydi.py::test_satir_turleri_beklenen_alanlara_sahip`, `::test_baslik_ilk_satir_olmali_ve_bitisten_sonra_satir_yazilmaz`; `test_tespit_donusumu.py::test_baslik_bilgisi_ve_acilis_logu_profili_olcegi_ve_montaji_icerir`; ana programda `test_insan_tespiti.py::test_kisa_dongu_jsonl_kayit_ve_overlay` | yok |
| | kare alanları | `test_tespit_kaydi.py::test_kare_satiri_yuvarlanir_bos_liste_yazilir_sureler_bes_asama`, `::test_kare_satiri_v2_frd_sureleri_ve_secilen_yuvarlanir_null_kurali_negatif_gecikme` | yok |
| Overlay | seçilen kutunun rengi ve merkez artısı | `test_overlay.py::test_secilen_kutu_sari_digeri_yesil_merkezinde_olcekli_arti_vardir`, `::test_secilen_yoksa_katman_ayni_kalir_secilen_diger_cizimleri_degistirmez`; döngüde sarı piksel: `test_insan_tespiti.py::test_kisa_dongu_jsonl_kayit_ve_overlay` | yok |
| | açı metni pikselleri | `test_overlay.py::test_aci_metni_bir_ondalikli_isaretli_ascii_ve_sonlu_aci_ister`, `::test_aci_satiri_etiketin_altinda_alt_kenarda_etiketle_birlikte_yaslanir` | yok |
| Sahte döngü | `secilen` m10 ile bağımsız hesaplanana eşit | `test_insan_tespiti.py::test_en_yuksek_confli_kisi_secilir_secilen_m10_ile_bagimsiz_hesaplanana_esittir` | yok |
| | `sensorden_frd_ms` sahte saatle | `test_insan_tespiti.py::test_sensorden_frd_sahte_saatle_birebir_negatif_deger_yazilir_tek_uyari_dongu_surer` | yok |
| Araçlar | `ruff format`, `ruff check`, `pytest -q`; CI 3.12 ve 3.13 | 8.6'da laptopta (3.12) geçti | CI sonucu push'tan sonra izlenir (8.9) |

Mevcut testlerin yeni şemaya güncellenmesi (ayar sözlükleri, beş aşama, `bicim_surumu` 2, sahte kameralar) Grup 3 ve 7'de yapıldı; bu da madde 10'un istediği bir maddedir.

### Eklenen testler (8.3)

İki eksik satır için `tests/test_insan_tespiti.py`'ye 2 test fonksiyonu eklendi; parametrelerle 3 örnek oluşur (sınır 10). İkisi de uçtan ucadır: gerçek `calistir`, sahte kamera ve modelle.

- `test_ayarla_ile_verilen_egim_dongude_merkezdeki_kisinin_dogrultusunu_belirler` (2 örnek: eğim 0 ve 45):
  - Ana akışta merkezi (960, 540) olan bir kişi (`MERKEZDEKI_KISI`) ve `--ayarla donusum.kamera_egimi_der=<eğim>` kullanılır. Eğim 0, Pi'deki bilinen açı testinin (madde 10) laptoptaki karşılığıdır.
  - Başlıkta `kamera_egimi_der` ve `montaj.pitch` = −radyan(eğim) olur.
  - Her karede `secilen`, m10 zinciriyle bağımsız hesaplanana (`bagimsiz_secilen(960, 540, egim_der=...)`) eşittir.
  - Fiziksel anlam: `govde` ≈ (cos e, 0, sin e) (1e-3), azimut ≈ 0 (0.03°), yükseliş ≈ −e (0.02°).
  - Toleransın gerekçesi: kutu merkezi principal point'ten 0.417 piksel kaymıştır (profildeki `cx`/`cy` yarım piksel kayması, madde 9). Bu 0.417 / 1478.271 rad ≈ 0.016° eder; eğik montajda azimut farkı 1 / cos(e) kat büyür. Ölçülen: eğim 0'da azimut −0.016°, yükseliş +0.016°; eğim 45'te azimut −0.023°, yükseliş −44.984°.
- `test_ayarla_ile_goreli_profil_yolu_ayar_klasorune_gore_cozulur_basla_satirina_yazilir` (1 örnek):
  - Çalışma klasörü `tmp_path` yapılır ve `--ayarla donusum.kamera_profili=../kamera/sitl.yaml` verilir. Çalışma klasörüne göre çözülseydi profil bulunamaz, kod 2 olurdu.
  - Kod 0'dır. JSONL başlığındaki `donusum.kamera_profili` ve `ayarlar.donusum.kamera_profili` repodaki `config/kamera/sitl.yaml`'dır; `profil_sha256` o dosyanınkidir (yüklenen profil gerçekten odur).
  - `kayit.log`'un `BASLA` satırındaki `ayarlar=` JSON'unda da aynı çözülmüş yol yazar (tasks.md 8.3 örneği).

Testlerin hata yakaladığı geçici bozmalarla kontrol edildi; kaynak dosyalar her bozmadan sonra yedekten geri yüklendi (`cmp` ile doğrulandı):

| Bozma | Sonuç |
|---|---|
| `profili_hazirla` eğimi uygulamadı (profilin pitch'i kaldı) | eğim testinin iki örneği kırıldı |
| profil yolu çalışma klasörüne göre çözüldü | üç örnek de kırıldı (profil bulunamadı) |
| `BASLA` satırına çözülmemiş profil yolu yazıldı | profil yolu testi kırıldı |

Eklenmeyenler ve gerekçeleri:
- README'deki yanlış örneğin (`config/kamera/sitl.yaml`) ana programda kod 2 vermesi ayrıca test edilmedi. Yolun yanlış çözülmesi `test_ayarla_ile_verilen_profil_yolu_ayni_kurala_uyar`'da, bulunamayan profilin kod 2 vermesi `test_profil_ya_da_egim_hatasi_...[profil_yok]`'ta sınanıyor; yeni test ikisinin birleşimi olurdu.
- Profilin okunamadığı `OSError` dalı, performans ve diğer istisnai kenar durumları yazılmadı (8.3 kuralı).

### README (8.4)

"İnsan tespiti programı" bölümü güncellendi. Her ayrıntı kodla karşılaştırıldı (`tespit_ayarlari._profil_yolunu_coz`, `tespit_donusumu` mesajları, `tespit_kaydi.ozet_metni`, `insan_tespiti.CikisKodu`, `config/tespit/pi.yaml`).
- Giriş cümlesine gövde (FRD) görüş doğrultusu eklendi.
- JSONL maddesi: `bicim_surumu` 2; başlıktaki `donusum` bloğu ve `kamera.scaler_crop_maximum`; kare satırındaki `secilen`, `tespit_frd_ms`, `sensorden_frd_ms` ve `sureler_ms.donusum`; FRD yokken üç alanın `null` olduğu ve iki "yok" durumunun `insanlar`'dan ayırt edildiği.
  - `secilen`'in ICD hedef vektörü olmadığı ve seçim kuralının geçici olduğu (madde 11) yazıldı.
  - Frame'ler, piksel kuralı ve saat eşliği **varsayım** olarak yazıldı.
- Yeni madde: saniyelik özet satırı, `frd=` ve `donusum_hata=` sayaçları, FRD gecikmelerinin yalnızca FRD'li karelerden hesaplandığı. Servis bölümündeki `journalctl` satırının yorumuna da iki sayaç eklendi.
- Yeni "Gövde doğrultusu (m10)" paragrafı:
  - `donusum` tablosu (iki anahtar);
  - montaj kademeleri ve `--ayarla donusum.kamera_egimi_der=40` örneği;
  - yol kuralı: iki doğru örnek (`../kamera/sitl.yaml`, mutlak yol) ve yanlış örnek (`config/kamera/sitl.yaml` → `config/tespit/config/kamera/sitl.yaml`, kod 2); kuralın yalnızca bu alan için olduğu;
  - kamera yönü kuralı ve masa testi komutu (`--ayarla kamera.dondur_180=true`, gerekirse `--kayitsiz`);
  - açılış logu ve `ScalerCrop` kontrolü.
- Çıkış kodu tablosunda 2 satırına yeni sebepler eklendi: eğim, profil (yok, okunamıyor, geçersiz), en-boy oranı, `ScalerCrop` ≠ `ScalerCropMaximum`.

### Kontroller (8.5, 8.6)

- Özelliğin test dosyaları (`test_kamera_modeli`, `test_gorus_dogrultusu`, `test_kamera_profili`, `test_tespit_ayarlari`, `test_tespit_donusumu`, `test_overlay`, `test_tespit_kaydi`, `test_insan_tespiti`): 271 geçti. 8.3'te yeni dosya eklenmedi.
- Tam kontrol (`ruff format`, `ruff check`, `pytest -q`): **341 geçti, 1 atlandı** (Hailo duman testi: `hailo_platform` yok). Grup öncesi 338 geçti, 1 atlandı.
- `git status`'ta `*.jsonl`, `*.mjpeg`, `*.hef` ya da log dosyası yok (izlenmeyen ve yok sayılanlar dahil).
- Laptopta yalnızca Python 3.12 var; 3.13 uyumu CI'da ve Grup 9'da Pi'de doğrulanır.

### Karşılaşılan sorunlar

Önemli bir sorun çıkmadı. `ruff format` yeni profil yolu testindeki `calistir_sahteyle` çağrısını satır uzunluğu yüzünden üç satıra böldü. Kodda hata ya da spec'le çelişki bulunmadı.

### Push ve CI (8.9)

- 2026-12-07: kullanıcı onayıyla `git push -u origin ozellik/m10-tespit-govde-dogrultusu` (HEAD `c35cc7f`). Branch origin'de ilk kez açıldı.
- CI çalışması 47834547450 (`c35cc7f`): `ci (3.12)` başarılı, `ci (3.13)` başarılı. Python 3.13 uyumu böylece CI'da doğrulandı; Pi'de 3.13 ile pytest Grup 9'daki deploy'da çalışır.
- Kullanıcı kararı (2026-12-07): Grup 9 (Pi masa testi) ve Grup 10 (son notlar, PR hazırlığı) sonraki bir oturumda yapılacak.
