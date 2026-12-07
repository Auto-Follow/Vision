"""Tespit → gövde FRD görüş doğrultusu bağlantısı: m10 dönüşümünün tespit döngüsüne bağlanması.

İnsan tespiti programı (``vision.insan_tespiti``) yalnızca bu modülü çağırır. m10 modülleri
(``vision.kamera_modeli``, ``vision.gorus_dogrultusu``) tespitten habersiz kalır; bağımlılık
yalnızca bu modülden m10'a doğrudur. Modülün işleri:

- **Açılış:** kamera profilini yükleyip ayardaki montaj eğimini uygulamak
  (:func:`profili_hazirla`), iç parametreleri kameradan okunan gerçek ana akış boyutuna
  ölçeklemek (:func:`ana_akisa_olcekle`) ve ana akışın sensörün tam görüş alanını gösterdiğini
  denetlemek (:func:`gorus_alanini_dogrula`). Bu adımların hataları :class:`DonusumAyarHatasi`
  olarak yükselir; ana program onu çıkış kodu 2'ye eşler.
- **Kare başına:** kişiyi seçmek, kutu merkezini m10 piksel kuralına kaydırmak, gövde FRD birim
  doğrultusunu ve açılarını hesaplamak, sonucu hatadan ayırmak (:class:`TespitDonusturucu`).
- **Başlık ve log:** JSONL başlığının ``donusum`` bloğu (:func:`baslik_bilgisi`) ve açılış logu
  metni (:func:`acilis_logu_metni`).

**Geçici seçim kuralı (en yüksek conf), madde 11'de tartışılacak.** ``ana_akisa_donustur``
kutuları conf'a göre azalan ve kararlı sırada verdiği için seçilen kişi ilk kutudur (``sira``
0). Çoklu kişi, gerçek hedef seçimi ve hedef kaybı madde 11'in işidir.

Piksel kuralı varsayımdır (ortak spec madde 3 henüz yazılmadı): ``Kutu`` sürekli koordinat
kullanır (görüntü [0, w], i. piksel [i, i+1] aralığını kaplar); m10 OpenCV kuralını kullanır
(tam sayı piksel merkezidir, geçerli aralık [−0.5, w − 0.5]). Geçiş u = cx − 0.5,
v = cy − 0.5'tir. Optik ve gövde frame'leri, doğrultunun orijini ve çıktının attitude'suz saf
gövde FRD olması da m10'daki gibi varsayımdır.

Seçilen kişinin doğrultusu (:class:`SecilenKisi`, JSONL ``secilen``) ICD'deki hedef vektörü
değildir; kişi yoksa ya da dönüşüm sonuç vermezse seçilen yoktur ve "hedef yok" için ICD
karşılığı burada tanımlanmaz (madde 4, 5, 11).

Bağımlılıklar: m10 modülleri (NumPy, OpenCV, PyYAML), ``vision.tespit_ayarlari``
(``DonusumBolumu``, ``dosya_sha256``) ve ``vision.yolo_nms`` (``Kutu``). Donanım (picamera2,
Hailo) import edilmez; modül donanımsız test edilir.
"""

import logging
import math
from collections.abc import Sequence
from dataclasses import dataclass, replace
from enum import StrEnum
from numbers import Integral, Real
from pathlib import Path

from vision.gorus_dogrultusu import govde_acilari_der, pikselden_govde_dogrultusu
from vision.kamera_modeli import (
    KameraModeli,
    ic_parametreleri_olcekle,
    kamera_modeli_yukle,
    montaj_egimini_ayarla,
)
from vision.tespit_ayarlari import DonusumBolumu, dosya_sha256
from vision.yolo_nms import Kutu

_logger = logging.getLogger(__name__)

# Kutu'nun sürekli koordinatından m10'un piksel-merkezi kuralına geçiş [piksel]:
# u = cx − PIKSEL_MERKEZI_KAYMASI. Sürekli koordinatta i. pikselin merkezi i + 0.5'tir, m10'da
# i'dir (varsayım; ortak spec madde 3).
PIKSEL_MERKEZI_KAYMASI: float = 0.5

# JSONL başlığına ve açılış loguna yazılan seçim kuralı. Geçici seçim kuralı (en yüksek conf),
# madde 11'de tartışılacak.
SECIM_KURALI: str = "en_yuksek_conf_gecici"

# Profil yolu kuralı (tespit_ayarlari.ayarlari_yukle); profil hatası mesajlarında tekrarlanır.
# Örnek değerler config/tespit/pi.yaml'ın donusum yorumundadır. Üst klasöre çıkan göreli yol
# örneği burada yazılmaz: src/ üst klasör yolu içermez (kural 7).
_YOL_KURALI: str = (
    "göreli donusum.kamera_profili, YAML'de de --ayarla ile verildiğinde de ayar dosyasının "
    "(--ayar) klasörüne göre çözülür, çalışma klasörüne göre değil; ~ genişletilir, mutlak yol "
    "olduğu gibi kullanılır. Repo kökünden düşünülerek yazılan yol yanlış çözülür: ayar dosyası "
    "config/tespit/ altındayken config/kamera/sitl.yaml, config/tespit/config/kamera/sitl.yaml "
    "olur. Göreli yolu ayar dosyasının klasöründen başlatın ya da mutlak yol yazın (örnekler "
    "config/tespit/pi.yaml'ın donusum yorumunda)"
)

_COZUM_YOK_SEBEBI: str = (
    "geometrik çözüm yok (distorsiyon giderme sonlu bir sonuç vermedi ya da geri yansıtma "
    "toleransı aşıldı); profilin distorsiyon katsayılarını kontrol edin"
)


class DonusumAyarHatasi(Exception):  # noqa: N818 - Türkçe adlandırma, "Error" eki yok
    """Dönüşümün açılış hatası: profil, eğim, en-boy oranı ya da görüş alanı.

    Ana program bunu ``CikisKodu.AYAR``'a (çıkış kodu 2) eşler. ``ValueError`` değildir: ana
    program yalnızca ayar yüklemesindeki ``ValueError``'ı 2'ye eşler, döngüdeki ``ValueError``
    çalışma hatası (1) kalır. Mesaj Türkçedir, sebebi ve ne yapılacağını söyler; asıl istisna
    ``__cause__``'dadır.
    """


class DonusumHataTuru(StrEnum):
    """Seçilen kişi için dönüşümün sonuç vermeme sebebi; değeri log ve özette metin olarak
    kullanılır."""

    COZUM_YOK = "cozum_yok"  # pikselden_govde_dogrultusu None döndürdü
    GECERSIZ_GIRDI = "gecersiz_girdi"  # pikselden_govde_dogrultusu ValueError verdi


@dataclass(frozen=True)
class HazirProfil:
    """Yüklenmiş kamera profili; ayardaki eğim uygulanmıştır, boyut profilin kendi boyutudur.

    Attributes:
        yol: Profil dosyası (``donusum.kamera_profili``; ``ayarlari_yukle`` ile kurulduysa
            mutlak ve normalize).
        sha256: Profil dosyasının sha256'sı (küçük harf onaltılık).
        model: Profilin iç parametreleri [piksel] ve eğimi uygulanmış montajı [rad, m];
            ``yer_tutucu`` bayrakları profildeki gibidir.
        kamera_egimi_der: Uygulanan aşağı eğim [derece], [0..90].
        profil_pitch: Profildeki, eğimle geçersiz kılınan ``montaj.pitch`` [rad].
    """

    yol: Path
    sha256: str
    model: KameraModeli
    kamera_egimi_der: float
    profil_pitch: float


@dataclass(frozen=True)
class OlcekliProfil:
    """Ana akış boyutuna ölçeklenmiş, döngüde kullanılan dönüşüm modeli ve kaynağı.

    Attributes:
        profil: Ölçekten önceki profil (yol, sha256, eğim, profilin pitch'i).
        ana_boyut: Kameradan okunan gerçek ana akış boyutu (genişlik, yükseklik) [piksel].
        olcek_x: s_x = ana akış genişliği / profil genişliği [birimsiz].
        olcek_y: s_y = ana akış yüksekliği / profil yüksekliği [birimsiz].
        model: Ana akış boyutundaki iç parametreler ve eğimli montaj; dönüşüm bununla yapılır.
    """

    profil: HazirProfil
    ana_boyut: tuple[int, int]
    olcek_x: float
    olcek_y: float
    model: KameraModeli


@dataclass(frozen=True)
class SecilenKisi:
    """Bir karede seçilen kişinin gövde FRD birim görüş doğrultusu ve açıları.

    ICD'deki hedef vektörü değildir ve seçim kuralı geçicidir (madde 11). Frame'ler varsayımdır
    (ortak spec madde 3); açılar gövdeye göredir, yere göre değildir (attitude kullanılmaz).

    Attributes:
        sira: Seçilen kutunun ``kutular`` (JSONL ``insanlar``) listesindeki indeksi; geçici
            seçim kuralında her zaman 0.
        govde: Gövde FRD birim doğrultu (x, y, z) [birimsiz], normu 1.
        azimut_der: atan2(y, x) [derece], sağ pozitif.
        yukselis_der: atan2(−z, √(x² + y²)) [derece], yukarı pozitif.

    Raises:
        ValueError: ``sira`` negatif olmayan bir tam sayı değilse ya da ``govde`` 3 sonlu
            sayı, açılar sonlu sayı değilse.
    """

    sira: int
    govde: tuple[float, float, float]
    azimut_der: float
    yukselis_der: float

    def __post_init__(self) -> None:
        """Alanları doğrular ve tiplerini (int, float demeti, float) sabitler."""
        if isinstance(self.sira, bool) or not isinstance(self.sira, Integral) or self.sira < 0:
            raise ValueError(f"sira negatif olmayan bir tam sayı olmalı, verilen: {self.sira!r}")
        object.__setattr__(self, "sira", int(self.sira))
        try:
            govde = tuple(self.govde)
        except TypeError:
            raise ValueError(f"govde (x, y, z) dizisi olmalı, verilen: {self.govde!r}") from None
        if len(govde) != 3:
            raise ValueError(f"govde 3 elemanlı (x, y, z) olmalı, verilen: {self.govde!r}")
        object.__setattr__(
            self, "govde", tuple(_sonlu(f"govde[{i}]", d) for i, d in enumerate(govde))
        )
        object.__setattr__(self, "azimut_der", _sonlu("azimut_der", self.azimut_der))
        object.__setattr__(self, "yukselis_der", _sonlu("yukselis_der", self.yukselis_der))


@dataclass(frozen=True)
class DonusumSonucu:
    """Bir karenin dönüşüm sonucu. Üç durum vardır:

    - kişi var ve dönüşüm sonuç verdi: ``secilen`` dolu, ``hata`` None;
    - kişi yok: ikisi de None (hata sayılmaz);
    - kişi var ama dönüşüm sonuç vermedi: ``secilen`` None, ``hata`` sebebi söyler.

    Attributes:
        secilen: Seçilen kişinin doğrultusu ve açıları; yoksa None.
        hata: Dönüşüm sonuç vermediyse sebebi; yoksa None.

    Raises:
        ValueError: İkisi birden doluysa ya da tipleri yanlışsa.
    """

    secilen: SecilenKisi | None
    hata: DonusumHataTuru | None

    def __post_init__(self) -> None:
        """Alan tiplerini ve iki alanın birlikte dolu olmadığını doğrular."""
        if self.secilen is not None and not isinstance(self.secilen, SecilenKisi):
            raise ValueError(f"secilen SecilenKisi ya da None olmalı, verilen: {self.secilen!r}")
        if self.hata is not None and not isinstance(self.hata, DonusumHataTuru):
            raise ValueError(f"hata DonusumHataTuru ya da None olmalı, verilen: {self.hata!r}")
        if self.secilen is not None and self.hata is not None:
            raise ValueError("secilen ve hata birlikte dolu olamaz")


_KISI_YOK = DonusumSonucu(secilen=None, hata=None)


def _sonlu(alan: str, deger: object) -> float:
    """Sonlu bir gerçek sayıyı (bool hariç) float'a çevirir; değilse alan adıyla ValueError."""
    if isinstance(deger, bool) or not isinstance(deger, Real) or not math.isfinite(deger):
        raise ValueError(f"{alan} sonlu bir sayı olmalı, verilen: {deger!r}")
    return float(deger)


def _profil_hata_mesaji(yol: Path, sebep: str, ne_yapilmali: str) -> str:
    """Profil hatası için çözülmüş yolu, yol kuralını ve yapılacağı söyleyen mesaj kurar."""
    return "\n".join(
        [
            f"kamera profili yüklenemedi: {sebep}.",
            f"  çözülmüş yol: {yol}",
            f"  yol kuralı: {_YOL_KURALI}.",
            f"  Ne yapılmalı: {ne_yapilmali}",
        ]
    )


def profili_hazirla(donusum: DonusumBolumu) -> HazirProfil:
    """Kamera profilini yükler, ayardaki eğimi uygular ve dosyanın sha256'sını hesaplar.

    Profil ``kamera_modeli_yukle`` ile yüklenir; yer tutucu profil reddedilmez, m10'un uyarısı
    yazılır. Montajın pitch'i ``montaj_egimini_ayarla`` ile ``donusum.kamera_egimi_der``'den
    kurulur; roll, yaw ve öteleme profilden gelir. Profilin geçersiz kılınan pitch'i açılış logu
    için saklanır. Kamera açılmadan çağrılabilir.

    Args:
        donusum: Ayarların ``donusum`` bölümü; profil yolu ``ayarlari_yukle`` ile çözülmüştür.

    Returns:
        Profil boyutunda, eğimi uygulanmış profil.

    Raises:
        DonusumAyarHatasi: Profil dosyası yok ya da okunamıyorsa (``OSError``), profil
            geçersizse (``ValueError``) ya da eğim uygulanamıyorsa. Mesaj çözülmüş yolu, yol
            kuralını ve ne yapılacağını söyler.
    """
    yol = Path(donusum.kamera_profili)
    try:
        model = kamera_modeli_yukle(yol)
        sha256 = dosya_sha256(yol)
    except FileNotFoundError as hata:
        raise DonusumAyarHatasi(
            _profil_hata_mesaji(
                yol,
                "dosya yok",
                "profil dosyasını oluşturun ya da yol kuralına göre doğru yolu verin: "
                "--ayarla donusum.kamera_profili=<yol>",
            )
        ) from hata
    except OSError as hata:
        raise DonusumAyarHatasi(
            _profil_hata_mesaji(
                yol,
                f"dosya okunamadı ({hata.strerror or hata})",
                "dosyanın okunabilir bir dosya olduğunu kontrol edin ya da başka bir profil "
                "verin (--ayarla donusum.kamera_profili=...)",
            )
        ) from hata
    except ValueError as hata:
        raise DonusumAyarHatasi(
            _profil_hata_mesaji(
                yol,
                f"profil geçersiz: {hata}",
                "profildeki hatalı alanı düzeltin (şema: vision.kamera_modeli."
                "kamera_modeli_yukle) ya da geçerli bir profil verin "
                "(--ayarla donusum.kamera_profili=...)",
            )
        ) from hata
    try:
        montaj = montaj_egimini_ayarla(model.montaj, donusum.kamera_egimi_der)
    except ValueError as hata:
        raise DonusumAyarHatasi(
            f"donusum.kamera_egimi_der uygulanamadı: {hata}.\n"
            "  Ne yapılmalı: ayar dosyasında ya da --ayarla donusum.kamera_egimi_der=<derece> "
            "ile [0, 90] aralığında bir aşağı eğim verin (montaj kademeleri 30/35/40/45)."
        ) from hata
    return HazirProfil(
        yol=yol,
        sha256=sha256,
        model=replace(model, montaj=montaj),
        kamera_egimi_der=float(donusum.kamera_egimi_der),
        profil_pitch=model.montaj.pitch,
    )


def ana_akisa_olcekle(profil: HazirProfil, ana_boyut: tuple[int, int]) -> OlcekliProfil:
    """Profilin iç parametrelerini kameradan okunan gerçek ana akış boyutuna ölçekler.

    Ölçek ``ic_parametreleri_olcekle`` ile eksen başına ayrı yapılır; montaj ve ``yer_tutucu``
    bayrakları aynen kalır. Ayardaki istenen boyut değil, kameranın gerçek boyutu
    (``Kamera.ana_boyut``) verilmelidir: hizalama boyutu değiştirebilir.

    Args:
        profil: :func:`profili_hazirla` sonucu.
        ana_boyut: Gerçek ana akış boyutu (genişlik, yükseklik) [piksel].

    Returns:
        Ana akış boyutunda dönüşüm modeli, s_x ve s_y ile.

    Raises:
        DonusumAyarHatasi: En-boy oranı uyumsuzsa (tolerans
            ``vision.kamera_modeli.EN_BOY_ORANI_TOLERANSI``) ya da boyut geçersizse. Mesaj
            profil boyutunu, ana akış boyutunu ve ne yapılacağını söyler.
    """
    ic = profil.model.ic
    try:
        genislik, yukseklik = ana_boyut
        olcekli_ic = ic_parametreleri_olcekle(ic, genislik, yukseklik)
    except ValueError as hata:
        ana_metin = "x".join(str(boyut) for boyut in ana_boyut)
        raise DonusumAyarHatasi(
            f"kamera profili ana akışa ölçeklenemedi: profil {ic.genislik}x{ic.yukseklik} "
            f"({profil.yol}), kameradan okunan ana akış {ana_metin}.\n"
            f"  ayrıntı: {hata}\n"
            "  Ne yapılmalı: kamera.ana_genislik/ana_yukseklik'i profille aynı en-boy oranlı "
            "bir boyuta getirin ya da kamerayı bu boyutta kalibre edip profili güncelleyin."
        ) from hata
    return OlcekliProfil(
        profil=profil,
        ana_boyut=(olcekli_ic.genislik, olcekli_ic.yukseklik),
        olcek_x=olcekli_ic.genislik / ic.genislik,
        olcek_y=olcekli_ic.yukseklik / ic.yukseklik,
        model=replace(profil.model, ic=olcekli_ic),
    )


def gorus_alanini_dogrula(
    scaler_crop: Sequence[int] | None, scaler_crop_maximum: Sequence[int] | None
) -> bool:
    """Ana akışın sensörün tam görüş alanını gösterdiğini ``ScalerCrop`` ile denetler.

    Ölçeklenmiş iç parametreler, profilin kalibre edildiği görüntüyle ana akışın aynı görüş
    alanını gösterdiği varsayımına dayanır; bu kontrol o varsayımı sınar. İki değer de
    okunduysa eşit olmalıdır. Biri okunamadıysa (None) kontrol yapılamaz: bir WARNING yazılır
    ve devam edilir. Kamera erişimi yoktur; değerler çağırandan gelir.

    Args:
        scaler_crop: Çalışma anındaki ``ScalerCrop`` (x, y, genişlik, yükseklik) [sensör
            pikseli]; okunamadıysa None.
        scaler_crop_maximum: Tam görüş alanı ``ScalerCropMaximum`` (aynı biçim); okunamadıysa
            None.

    Returns:
        Kontrol yapıldı ve geçtiyse True; değerlerden biri okunamadığı için yapılamadıysa False.

    Raises:
        DonusumAyarHatasi: İki değer de okundu ve farklıysa (tam görüş alanı değil). Mesaj iki
            değeri ve ne yapılacağını söyler.
    """
    if scaler_crop is None or scaler_crop_maximum is None:
        _logger.warning(
            "görüş alanı kontrolü yapılamadı: ScalerCrop %s, ScalerCropMaximum %s (None: "
            "okunamadı). Ana akışın tam görüş alanını gösterdiği doğrulanmadan devam ediliyor; "
            "görüntü kırpılmışsa doğrultular yanlış olur. Kamera açılış logundaki ScalerCrop "
            "uyarılarına bakın.",
            _dikdortgen_metni(scaler_crop),
            _dikdortgen_metni(scaler_crop_maximum),
        )
        return False
    kirpma = tuple(scaler_crop)
    tam = tuple(scaler_crop_maximum)
    if kirpma != tam:
        raise DonusumAyarHatasi(
            f"görüş alanı tam değil: ScalerCrop {kirpma} ile ScalerCropMaximum {tam} farklı "
            "[sensör pikseli, (x, y, genişlik, yükseklik)]. Ana akış sensörün tam görüş "
            "alanını göstermiyor; profilin iç parametreleri tam görüş alanına göre ölçeklendiği "
            "için doğrultular yanlış çıkar.\n"
            "  Ne yapılmalı: sensör modunu (kamera.sensor_genislik/sensor_yukseklik; CM3 tam "
            "görüş alanı 2304x1296) ve akış boyutlarını kontrol edin; kırpma ya da dijital "
            "yakınlaştırma yapan bir ayar olmamalı. Kırpma bilerek isteniyorsa kamera o görüş "
            "alanında kalibre edilip profil güncellenmelidir."
        )
    return True


def _dikdortgen_metni(deger: Sequence[int] | None) -> str:
    """Dikdörtgeni logda demet olarak yazar; okunamadıysa ``None``."""
    return "None" if deger is None else str(tuple(deger))


class TespitDonusturucu:
    """Kare başına kişi seçimi ve gövde FRD dönüşümü; hata türü başına ilk uyarıyı hatırlar.

    Durumu yalnızca uyarısı yazılmış hata türleridir: her tür ilk görüldüğünde bir WARNING
    yazılır, sonrakiler yalnızca sonuçta (``DonusumSonucu.hata``) işaretlenir. Hataları saymak
    çağıranın işidir.

    Args:
        model: Ana akış boyutuna ölçeklenmiş model (:attr:`OlcekliProfil.model`); kutuların
            koordinatlarıyla aynı boyutta olmalıdır.

    Raises:
        ValueError: ``model`` ``KameraModeli`` değilse.
    """

    def __init__(self, model: KameraModeli) -> None:
        """Dönüştürücüyü, henüz uyarı yazılmamış durumda kurar."""
        if not isinstance(model, KameraModeli):
            raise ValueError(f"model KameraModeli olmalı, verilen: {model!r}")
        self._model = model
        self._uyarilan: set[DonusumHataTuru] = set()

    @property
    def model(self) -> KameraModeli:
        """Dönüşümde kullanılan model."""
        return self._model

    def donustur(self, kutular: Sequence[Kutu]) -> DonusumSonucu:
        """Bir karenin kutularından kişiyi seçer ve gövde FRD doğrultusuna çevirir.

        Geçici seçim kuralı (en yüksek conf), madde 11'de tartışılacak: kutular
        ``ana_akisa_donustur``'un verdiği gibi conf'a göre azalan ve kararlı sırada olmalıdır;
        ilk kutu seçilir (``sira`` 0). Kutu merkezi m10 piksel kuralına kaydırılır
        (u = cx − 0.5, v = cy − 0.5; varsayım, ortak spec madde 3) ve
        ``pikselden_govde_dogrultusu`` kare başına en çok bir kez çağrılır. ``bbox_merkezi``
        çağrılmaz: ``Kutu`` merkezi aynı kuralla hesaplanmıştır.

        Args:
            kutular: Ana akış pikseli cinsinden kutular (boş olabilir).

        Returns:
            Kişi yoksa ``secilen`` ve ``hata`` None. Dönüşüm None verirse hata
            ``cozum_yok``, ``ValueError`` verirse ``gecersiz_girdi`` olur ve ``secilen`` None
            kalır; istisna yükselmez. Her hata türünün ilk örneğinde piksel değeri ve sebeple
            bir WARNING yazılır.
        """
        if len(kutular) == 0:
            return _KISI_YOK
        # Geçici seçim kuralı (en yüksek conf), madde 11'de tartışılacak.
        sira = 0
        kutu = kutular[sira]
        u = kutu.cx - PIKSEL_MERKEZI_KAYMASI
        v = kutu.cy - PIKSEL_MERKEZI_KAYMASI
        try:
            govde = pikselden_govde_dogrultusu(self._model, u, v)
        except ValueError as hata:
            sebep = (
                f"piksel geçersiz ({hata}); kutular ölçeklenmiş modelle aynı boyuttaki ana "
                "akıştan gelmeli"
            )
            return self._sonucsuz(DonusumHataTuru.GECERSIZ_GIRDI, sira, kutu, u, v, sebep)
        if govde is None:
            return self._sonucsuz(DonusumHataTuru.COZUM_YOK, sira, kutu, u, v, _COZUM_YOK_SEBEBI)
        azimut, yukselis = govde_acilari_der(govde)
        return DonusumSonucu(
            secilen=SecilenKisi(
                sira=sira,
                govde=(float(govde[0]), float(govde[1]), float(govde[2])),
                azimut_der=azimut,
                yukselis_der=yukselis,
            ),
            hata=None,
        )

    def _sonucsuz(
        self, tur: DonusumHataTuru, sira: int, kutu: Kutu, u: float, v: float, sebep: str
    ) -> DonusumSonucu:
        """Sonuç vermeyen dönüşümü işaretler; türün ilk örneğinde WARNING yazar."""
        if tur not in self._uyarilan:
            self._uyarilan.add(tur)
            _logger.warning(
                "dönüşüm sonuç vermedi (%s): seçilen kutu sıra %d, merkez (%.1f, %.1f) [ana akış "
                "pikseli], m10 pikseli u=%.3f v=%.3f; sebep: %s. Bu karede seçilen kişi yok; "
                "bu türün sonraki örnekleri yeniden uyarı yazmaz.",
                tur.value,
                sira,
                kutu.cx,
                kutu.cy,
                u,
                v,
                sebep,
            )
        return DonusumSonucu(secilen=None, hata=tur)


def baslik_bilgisi(donusum: OlcekliProfil) -> dict[str, object]:
    """JSONL başlığının ``donusum`` bloğunu kurar.

    Anahtarlar: ``kamera_profili`` (çözülmüş yol), ``profil_sha256``, ``profil_boyutu`` ve
    ``ana_boyut`` ([genişlik, yükseklik] [piksel]), ``olcek`` {x, y}, ölçeklenmiş ``ic``
    {genislik, yukseklik, fx, fy, cx, cy [piksel], distorsiyon}, ``montaj`` {roll, pitch, yaw
    [rad], oteleme [m]} (pitch eğimle geçersiz kılınmış), ``kamera_egimi_der`` [derece],
    ``ic_yer_tutucu``, ``montaj_yer_tutucu`` ve ``secim_kurali``. Değerler yuvarlanmaz.

    Returns:
        Yalnızca metin, sayı, bool, liste ve sözlük içeren, ``json.dumps`` ile yazılabilen
        sözlük.
    """
    profil = donusum.profil
    ic = donusum.model.ic
    montaj = donusum.model.montaj
    return {
        "kamera_profili": str(profil.yol),
        "profil_sha256": profil.sha256,
        "profil_boyutu": [profil.model.ic.genislik, profil.model.ic.yukseklik],
        "ana_boyut": list(donusum.ana_boyut),
        "olcek": {"x": donusum.olcek_x, "y": donusum.olcek_y},
        "ic": {
            "genislik": ic.genislik,
            "yukseklik": ic.yukseklik,
            "fx": ic.fx,
            "fy": ic.fy,
            "cx": ic.cx,
            "cy": ic.cy,
            "distorsiyon": list(ic.distorsiyon),
        },
        "montaj": {
            "roll": montaj.roll,
            "pitch": montaj.pitch,
            "yaw": montaj.yaw,
            "oteleme": list(montaj.oteleme),
        },
        "kamera_egimi_der": profil.kamera_egimi_der,
        "ic_yer_tutucu": donusum.model.ic_yer_tutucu,
        "montaj_yer_tutucu": donusum.model.montaj_yer_tutucu,
        "secim_kurali": SECIM_KURALI,
    }


def acilis_logu_metni(donusum: OlcekliProfil) -> str:
    """Açılış logunun çok satırlı metnini kurar (ana program INFO düzeyinde yazar).

    İçerik: çözülmüş profil yolu ve sha256'sı; profil ve ana akış boyutu; s_x ve s_y;
    ölçeklenmiş fx, fy, cx, cy ve distorsiyon; eğim, eğimle kurulan pitch, profilin geçersiz
    kılınan pitch'i, roll, yaw ve öteleme; iki ``yer_tutucu`` bayrağı ve seçim kuralı.
    """
    profil = donusum.profil
    profil_ic = profil.model.ic
    ic = donusum.model.ic
    montaj = donusum.model.montaj
    distorsiyon = (
        "[" + ", ".join(f"{katsayi:g}" for katsayi in ic.distorsiyon) + "]"
        if ic.distorsiyon
        else "yok"
    )
    oteleme = ", ".join(f"{eksen:g}" for eksen in montaj.oteleme)
    ana_genislik, ana_yukseklik = donusum.ana_boyut
    return "\n".join(
        [
            f"dönüşüm (m10) hazır: kamera profili {profil.yol} (sha256 {profil.sha256})",
            f"  boyut: profil {profil_ic.genislik}x{profil_ic.yukseklik} → ana akış "
            f"{ana_genislik}x{ana_yukseklik}; ölçek s_x {donusum.olcek_x:.6f}, "
            f"s_y {donusum.olcek_y:.6f}",
            f"  ölçeklenmiş iç parametreler [piksel]: fx {ic.fx:.3f}, fy {ic.fy:.3f}, "
            f"cx {ic.cx:.3f}, cy {ic.cy:.3f}; distorsiyon {distorsiyon}",
            f"  montaj: eğim {profil.kamera_egimi_der:g}° aşağı → pitch {montaj.pitch:.6f} rad "
            f"(profilin pitch'i {profil.profil_pitch:.6f} rad geçersiz kılındı); "
            f"roll {montaj.roll:.6f} rad, yaw {montaj.yaw:.6f} rad, öteleme ({oteleme}) m",
            f"  yer tutucu: ic_yer_tutucu {_bayrak(donusum.model.ic_yer_tutucu)}, "
            f"montaj_yer_tutucu {_bayrak(donusum.model.montaj_yer_tutucu)}; "
            f"seçim kuralı {SECIM_KURALI} (geçici, madde 11'de tartışılacak)",
        ]
    )


def _bayrak(deger: bool) -> str:
    """Bayrağı ayar dosyasındaki gibi küçük harfle yazar (true/false)."""
    return "true" if deger else "false"
