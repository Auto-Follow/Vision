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
