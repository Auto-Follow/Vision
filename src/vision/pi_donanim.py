"""Donanım katmanı: Camera Module 3 (picamera2) ve Hailo-8 (hailo_platform).

``picamera2``, ``libcamera`` ve ``hailo_platform`` yalnızca fonksiyon ve sınıf içinde import
edilir; modül bu kütüphaneler olmadan (CI, laptop) import edilebilir. Tip ipuçlarında bu
kütüphanelerin nesneleri için ``Any`` kullanılır.

**Kamera** (:func:`kamera_ac`, :class:`PiKamera`): tek ``Picamera2`` örneği ve
``create_video_configuration``. Ana akış (ayardan, 1920x1080) YUV420: kayıt ve önizleme. Lores
akış (ayardan, 640x360) :data:`LORES_BICIMI`: çıkarım. İki akış aynı request'ten gelir (aynı
kare, aynı görüş alanı). Sensör ``output_size`` 2304x1296 istenir; program istenen değerleri
değil ``camera_configuration()``'dan okunan gerçek boyutları kullanır. Kontroller:
``FrameDurationLimits`` = 1e6 / fps [µs], ``AfMode`` manuel, ``LensPosition`` ayardan.
Başlangıçta bir kez ``ScalerCrop`` (metadata) ve tam görüş alanı ``ScalerCropMaximum``
(:func:`scaler_crop_maximum_oku`) okunur; okunamayan değer uyarıyla None olur.

**Kare alma** (:meth:`PiKamera.kare_al`): ``capture_request()``, lores dizisi kopyalanır,
``SensorTimestamp`` okunur ve request hemen bırakılır; çıkarım bundan sonra yapılır (request
tutulursa tampon havuzu boşalır, kayıt kare kaçırır).

**Ham kayıt** (:meth:`PiKamera.kaydi_baslat`): ``JpegEncoder(q=kalite)`` ana akışı YUV420
olarak kodlar ve her kareyi picamera2'nin kendi iş parçacığında, picamera2 ``Output``'tan
türeyen ince bir bağdaştırıcıya verir; bağdaştırıcı kareyi ``ParcaliMjpegYazici``'ya iletir
(:func:`kareyi_yaziciya_ilet`). pts sıfırı ``encoder.firsttimestamp``'tir [µs]
(:meth:`PiKamera.kodlayici_ilk_zaman_us`).

**Önizleme:** ``Preview.QTGL`` (pencere) ya da ``Preview.NULL``; overlay ``set_overlay`` ile.

**Hailo** (:func:`hailo_ac`, :class:`HailoModel`): m02'de Pi'de çalışmış sıra izlenir:
``VDevice`` → ``HEF`` → ``configure`` → ``InferVStreams`` → ``activate``; hepsi döngü boyunca
açık kalır, kare başına bir eşzamanlı ``infer``. Giriş/çıkış adları HEF'ten okunur; tek giriş
(640x640x3) ve tek çıkış beklenir.

**Hata eşleme:** Kamera ve Hailo'nun kütüphane istisnaları programın kendi tiplerine çevrilir
(:class:`KameraMesgulHatasi`, :class:`KameraHatasi`, :class:`HailoHatasi`,
:class:`HefUyumsuzHatasi`); ana program bunları çıkış kodlarına eşler. Meşgul ayrımı istisna
metnine bakan bir sezgidir; kesin istisna tipleri ve mesajları Pi'de doğrulanacak (Görev 11.9).

picamera2 0.3.x kaynak kodundan okunan ve Pi'de doğrulanacak noktalar (spec "Varsayımlar"):
lores biçimi ve kanal sırası, ``JpegEncoder``'ın YUV420'yi doğrudan kodlaması,
``Output.outputframe`` imzası, ``firsttimestamp``'in µs olması, QtGL önizlemenin YUV420 ana
akışı göstermesi; ``ScalerCropMaximum``'un kaynağı ve ``dondur_180=true`` iken ``ScalerCrop``'a
eşit olması (m10 spec'i, Grup 9).
"""

import logging
import threading
from collections.abc import Buffer, Iterator, Mapping
from contextlib import ExitStack
from dataclasses import dataclass
from pathlib import Path
from typing import Any

import cv2
import numpy as np

from vision.ham_kayit import ParcaliMjpegYazici
from vision.letterbox import MODEL_GIRIS_BOYUTU
from vision.tespit_ayarlari import EtkinModel, TespitAyarlari

_logger = logging.getLogger(__name__)

# --- Lores biçimi: kanal sırası seçiminin TEK yeri ------------------------------------------
# Model RGB bekler. picamera2 kaynağında "BGR888" bellekte R,G,B; "RGB888" ise B,G,R verir
# (DRM/libcamera adlandırması). Bu yüzden lores "BGR888" istenir ve kare dönüştürülmeden
# kullanılır. PI'DE DOĞRULANDI (2026-12-05, Görev 11.5): "BGR888" lores'un 0. kanalı ana
# akışın (YUV420 → RGB) R kanalıyla 0.999 korelasyonlu; "RGB888"de sıra tersine döner.
# İleride farklı çıkarsa yalnızca bu iki sabit değişir:
#   LORES_BICIMI = "RGB888" ve LORES_BELLEK_SIRASI = "BGR" (ya da "BGR888" + "BGR").
LORES_BICIMI: str = "BGR888"
LORES_BELLEK_SIRASI: str = "RGB"  # LORES_BICIMI'nin bellekteki kanal sırası: "RGB" | "BGR"
# Pi 5'te lores RGB biçimini kabul etmezse YUV420 (I420) alınır, cv2.cvtColor ile RGB'ye çevrilir.
LORES_YEDEK_BICIMI: str = "YUV420"
ANA_BICIM: str = "YUV420"  # kayıt (JpegEncoder) ve önizleme; QtGL gösteremezse XBGR8888 (11.8)

# --- ScalerCropMaximum kaynağı: seçimin TEK yeri --------------------------------------------
# Tam görüş alanı dikdörtgeni (x, y, genişlik, yükseklik) [sensör pikseli]; görüş alanı
# kontrolü onu ScalerCrop'la karşılaştırır.
#   Önerilen: camera_properties["ScalerCropMaximum"]. picamera2 özellikleri configure'da
#     yeniden okur ve değer seçilen sensör moduna bağlıdır; bu yüzden configure'dan sonra okunur.
#   Yedek: camera_controls["ScalerCrop"] = (min, max, varsayılan) üçlüsünün max'ı. picamera2'nin
#     kendi kodu da tam görüş alanı için bu değeri kullanır.
# İki kaynak da picamera2 kaynak kodundan okundu. Pi'de doğrulanacak (Grup 9). Sonuç farklı
# çıkarsa yalnızca bu sabitler ve scaler_crop_maximum_oku değişir.
SCALER_CROP_MAXIMUM_KAYNAGI: str = "camera_properties"
SCALER_CROP_MAXIMUM_YEDEK_KAYNAGI: str = "camera_controls"
SCALER_CROP_MAXIMUM_KAYNAKSIZ: str = "yok"  # iki kaynak da okunamadı; değer None

# Hailo'nun meşgul/eksik ayrımı için cihaz dosyası (hailo_pci sürücüsü).
_HAILO_AYGIT_DESENI: str = "hailo*"
_KAMERA_MESGUL_IPUCLARI: tuple[str, ...] = ("busy", "failed to acquire")
_HAILO_MESGUL_IPUCLARI: tuple[str, ...] = (
    "out_of_physical_devices",
    "outofphysicaldevices",
    "not enough free devices",
    "busy",
)


class DonanimHatasi(RuntimeError):  # noqa: N818 - Türkçe adlandırma, "Error" eki yok
    """Kamera ya da Hailo açılamadı; ana program alt tipine göre çıkış kodu seçer."""


class KameraMesgulHatasi(DonanimHatasi):
    """Kamera başka bir süreçte açık (ana program: çıkış kodu 4)."""


class KameraHatasi(DonanimHatasi):
    """Kamera meşgul olmayan bir nedenle açılamadı (ana program: çıkış kodu 1)."""


class HailoHatasi(DonanimHatasi):
    """Hailo-8 cihazı yok, açılamadı ya da meşgul (ana program: çıkış kodu 5).

    Attributes:
        mesgul: Cihaz var ama başka bir süreç tutuyor gibi görünüyorsa True (sezgi).
    """

    def __init__(self, mesaj: str, *, mesgul: bool) -> None:
        super().__init__(mesaj)
        self.mesgul = mesgul


class HefUyumsuzHatasi(DonanimHatasi):
    """HEF yüklenemedi ya da giriş/çıkış yapısı beklenenden farklı (ana program: kod 3)."""


@dataclass(frozen=True, eq=False)
class KameraKaresi:
    """Bir request'ten alınan çıkarım karesi.

    Attributes:
        lores: Lores kare, ``(yükseklik, genişlik, 3)`` uint8, RGB sırasında; request'ten
            bağımsız bir kopya.
        sensor_ts_ns: libcamera ``SensorTimestamp`` [ns] (açılıştan beri sayan monotonik saat
            olduğu varsayımdır; Pi'de doğrulanacak).
    """

    lores: np.ndarray
    sensor_ts_ns: int


def _istisna_zinciri(hata: BaseException) -> Iterator[BaseException]:
    """İstisnayı ve onu doğuran istisnaları (``__cause__`` / ``__context__``) sırayla verir."""
    gorulen: set[int] = set()
    simdiki: BaseException | None = hata
    while simdiki is not None and id(simdiki) not in gorulen:
        gorulen.add(id(simdiki))
        yield simdiki
        simdiki = simdiki.__cause__ or simdiki.__context__


def _zincirde_var_mi(hata: BaseException, ipuclari: tuple[str, ...]) -> bool:
    """Zincirdeki bir istisnanın tip adı ya da metni ipuçlarından birini içeriyor mu."""
    for halka in _istisna_zinciri(hata):
        metin = f"{type(halka).__name__} {halka}".lower()
        if any(ipucu in metin for ipucu in ipuclari):
            return True
    return False


def _zincir_metni(hata: BaseException) -> str:
    """Zincirin tamamını tek satırda yazar (picamera2 asıl hatayı genel bir mesajla sarar)."""
    return " <- ".join(f"{type(halka).__name__}: {halka}" for halka in _istisna_zinciri(hata))


def kamera_acma_hatasi(hata: BaseException) -> DonanimHatasi:
    """Kamera açılırken gelen istisnayı programın tipine çevirir.

    picamera2 kamera başka süreçteyken libcamera'nın ``Failed to acquire camera: Device or
    resource busy`` hatasını ``Camera __init__ sequence did not complete.`` ile sarar; bu
    yüzden bütün zincire bakılır. Sezgidir; Pi'de doğrulanacak (Görev 11.9).

    Returns:
        Meşgulse :class:`KameraMesgulHatasi`, değilse :class:`KameraHatasi`.
    """
    metin = _zincir_metni(hata)
    if _zincirde_var_mi(hata, _KAMERA_MESGUL_IPUCLARI):
        return KameraMesgulHatasi(f"kamera başka bir süreçte açık: {metin}")
    return KameraHatasi(
        f"kamera açılamadı: {metin}. Kablo ve kamerayı 'rpicam-hello --list-cameras' ile "
        "kontrol edin."
    )


def _hailo_aygiti_var_mi() -> bool:
    """``/dev/hailo*`` cihaz dosyası var mı (sürücü yüklü ve kart takılı)."""
    return any(Path("/dev").glob(_HAILO_AYGIT_DESENI))


def hailo_mesgul_mu(hata: BaseException, aygit_var: bool | None = None) -> bool:
    """Hailo istisnası "cihaz başka süreçte" anlamına mı geliyor (sezgi).

    HailoRT boş cihaz bulamayınca ``HAILO_OUT_OF_PHYSICAL_DEVICES`` verir; cihaz hiç yokken de
    aynı durum dönebildiği için cihaz dosyasının varlığına da bakılır. Pi'de doğrulanacak
    (Görev 11.9).

    Args:
        hata: ``VDevice``/``configure``/``activate`` sırasında gelen istisna.
        aygit_var: Cihaz dosyası var mı; None ise ``/dev/hailo*``'ya bakılır.
    """
    if not _zincirde_var_mi(hata, _HAILO_MESGUL_IPUCLARI):
        return False
    return _hailo_aygiti_var_mi() if aygit_var is None else aygit_var


def lores_rgb_yap(dizi: np.ndarray, bicim: str, boyut: tuple[int, int]) -> np.ndarray:
    """Lores akışın dizisini model girişinin beklediği RGB ``(H, W, 3)`` uint8 kareye çevirir.

    Args:
        dizi: ``request.make_array("lores")`` çıktısı.
        bicim: Lores akışın gerçek biçimi (``camera_configuration()["lores"]["format"]``):
            :data:`LORES_BICIMI` ya da :data:`LORES_YEDEK_BICIMI`.
        boyut: Lores akışın gerçek boyutu ``(genişlik, yükseklik)`` [piksel].

    Raises:
        ValueError: Biçim desteklenmiyorsa ya da dizinin şekli boyutla uyuşmuyorsa.
    """
    genislik, yukseklik = boyut
    if bicim == LORES_BICIMI:
        if dizi.shape != (yukseklik, genislik, 3) or dizi.dtype != np.uint8:
            raise ValueError(
                f"lores {bicim} dizisi ({yukseklik}, {genislik}, 3) uint8 olmalı, gelen "
                f"{dizi.shape} {dizi.dtype}"
            )
        return cv2.cvtColor(dizi, cv2.COLOR_BGR2RGB) if LORES_BELLEK_SIRASI == "BGR" else dizi
    if bicim == LORES_YEDEK_BICIMI:
        # I420: Y düzlemi + U/V düzlemleri, satır adımı genişliğe eşit olmalı (640 hizalıdır).
        if dizi.shape != (yukseklik * 3 // 2, genislik) or dizi.dtype != np.uint8:
            raise ValueError(
                f"lores YUV420 dizisi ({yukseklik * 3 // 2}, {genislik}) uint8 olmalı (satır "
                f"adımı genişliğe eşit), gelen {dizi.shape} {dizi.dtype}"
            )
        return cv2.cvtColor(dizi, cv2.COLOR_YUV2RGB_I420)
    raise ValueError(
        f"desteklenmeyen lores biçimi {bicim!r}; {LORES_BICIMI} ya da {LORES_YEDEK_BICIMI}"
    )


def kareyi_yaziciya_ilet(yazici: ParcaliMjpegYazici, kare: Buffer, zaman_us: Any) -> None:
    """Kodlayıcı iş parçacığından gelen JPEG karesini parçalı yazıcıya verir.

    Yazıcının yazma hataları kendi içinde kaydı durdurur. Bunun dışındaki istisnalar
    (ör. ``pts_sifiri_ns_oku``'nun ``encoder.firsttimestamp`` okuyamaması: bağlantı hatası)
    picamera2'nin kodlayıcı iş parçacığına geçirilmez; orada sessizce kaybolurdu. İstisna
    ``logging.exception`` ile loglanır ve kayıt durdurulur; ana döngü bunu ``KayitDurdu``
    olayıyla görür, tespit sürer.

    Args:
        yazici: Oturumun yazıcısı.
        kare: Bağımsız bir JPEG karesi.
        zaman_us: Kodlayıcının ilk kayıt karesine göre göreli zaman damgası [µs].
    """
    try:
        yazici.kare_yaz(kare, zaman_us)
    except Exception as hata:
        _logger.exception("ham kayıt karesi yazıcıya verilemedi; kayıt durduruluyor")
        yazici.durdur(f"kodlayıcı bağlantı hatası: {type(hata).__name__}: {hata}")


def _dikdortgen(deger: Any) -> tuple[int, ...]:
    """libcamera dikdörtgenini (x, y, genişlik, yükseklik) int demetine çevirir.

    Boş dikdörtgen tam görüş alanı olamaz. Kabul edilseydi görüş alanı kontrolü yanlışlıkla
    çıkış kodu 2 verirdi; bu yüzden okunamamış sayılır.

    Raises:
        ValueError: Değer yoksa, dört elemanlı değilse ya da genişlik/yükseklik pozitif değilse.
        TypeError: Değer ya da elemanları sayıya çevrilemiyorsa.
    """
    if deger is None:
        raise ValueError("değer yok")
    elemanlar = tuple(int(d) for d in deger)
    if len(elemanlar) != 4:
        raise ValueError(f"(x, y, genişlik, yükseklik) olmalı, gelen {deger!r}")
    if elemanlar[2] <= 0 or elemanlar[3] <= 0:
        raise ValueError(f"genişlik ve yükseklik pozitif olmalı, gelen {deger!r}")
    return elemanlar


def scaler_crop_maximum_oku(picam2: Any) -> tuple[tuple[int, ...] | None, str]:
    """Tam görüş alanı dikdörtgenini (``ScalerCropMaximum``) ve kaynağını okur.

    ``configure``'dan sonra bir kez çağrılır (:func:`kamera_ac`). Önce
    :data:`SCALER_CROP_MAXIMUM_KAYNAGI` denenir. Okunamazsa ya da değer geçersizse WARNING
    yazılır ve yedek :data:`SCALER_CROP_MAXIMUM_YEDEK_KAYNAGI` denenir. Kaynak seçimi Pi'de
    doğrulanacak (Grup 9). İstisna yükseltmez: değer yalnızca görüş alanı kontrolünde ve
    kayıtta kullanılır; okunamaması kamerayı açmaya engel değildir.

    Args:
        picam2: Yapılandırılmış ``Picamera2`` örneği.

    Returns:
        ``(dikdörtgen, kaynak)``. Dikdörtgen (x, y, genişlik, yükseklik) [sensör pikseli]'dir.
        İki kaynak da okunamazsa ``(None, SCALER_CROP_MAXIMUM_KAYNAKSIZ)`` döner ve WARNING
        yazılır.
    """
    try:
        deger = _dikdortgen(picam2.camera_properties["ScalerCropMaximum"])
    except Exception:
        _logger.warning(
            "ScalerCropMaximum %s'ten okunamadı; yedek %s['ScalerCrop'] max değeri deneniyor",
            SCALER_CROP_MAXIMUM_KAYNAGI,
            SCALER_CROP_MAXIMUM_YEDEK_KAYNAGI,
            exc_info=True,
        )
    else:
        return deger, SCALER_CROP_MAXIMUM_KAYNAGI

    try:
        _, en_buyuk, _ = picam2.camera_controls["ScalerCrop"]  # (min, max, varsayılan)
        deger = _dikdortgen(en_buyuk)
    except Exception:
        _logger.warning(
            "ScalerCropMaximum okunamadı (%s ve %s); değer None, görüş alanı kontrolü "
            "yapılamayacak. Kaynağı Pi'de picamera2 ile kontrol edin.",
            SCALER_CROP_MAXIMUM_KAYNAGI,
            SCALER_CROP_MAXIMUM_YEDEK_KAYNAGI,
            exc_info=True,
        )
        return None, SCALER_CROP_MAXIMUM_KAYNAKSIZ
    return deger, SCALER_CROP_MAXIMUM_YEDEK_KAYNAGI


def _cikis_bagdastiricisi(output_sinifi: Any, yazici: ParcaliMjpegYazici) -> Any:
    """picamera2 ``Output``'tan türeyen ince bağdaştırıcıyı kurar.

    Sınıf burada tanımlanır, çünkü ``Output`` yalnızca fonksiyon içinde import edilir.
    """

    class ParcaliCikis(output_sinifi):
        """Her kodlanmış kareyi :func:`kareyi_yaziciya_ilet` ile yazıcıya verir."""

        def outputframe(
            self,
            frame: Any,
            keyframe: bool = True,
            timestamp: Any = None,
            packet: Any = None,
            audio: bool = False,
        ) -> None:
            """picamera2 0.3.x imzası (Pi'de doğrulanacak, Görev 11.7)."""
            kareyi_yaziciya_ilet(yazici, frame, timestamp)

    return ParcaliCikis()


class PiKamera:
    """Açılmış ve başlatılmış picamera2 kamerası; :func:`kamera_ac` ile kurulur.

    Attributes:
        ana_boyut: Gerçek ana akış boyutu ``(genişlik, yükseklik)`` [piksel].
        lores_boyut: Gerçek lores akış boyutu ``(genişlik, yükseklik)`` [piksel].
        lores_bicimi: Gerçek lores biçimi (:data:`LORES_BICIMI` ya da yedek).
    """

    def __init__(
        self,
        picam2: Any,
        *,
        kalite: int,
        yapilandirma: Mapping[str, Any],
        scaler_crop: tuple[int, ...] | None,
        scaler_crop_maximum: tuple[int, ...] | None,
    ) -> None:
        """Başlatılmış ``Picamera2`` örneğini ve gerçek yapılandırmasını devralır."""
        self._picam2 = picam2
        self._kalite = kalite
        self._yapilandirma = yapilandirma
        self._scaler_crop = scaler_crop
        self._scaler_crop_maximum = scaler_crop_maximum
        self.ana_boyut = _boyut(yapilandirma["main"])
        self.lores_boyut = _boyut(yapilandirma["lores"])
        self.lores_bicimi = str(yapilandirma["lores"]["format"])
        self._kodlayici: Any = None
        self._kodlayici_calisiyor = False
        self._kilit = threading.Lock()

    def yapilandirma(self) -> Mapping[str, Any]:
        """``camera_configuration()`` sonucu (JSONL başlığı için)."""
        return self._yapilandirma

    def scaler_crop(self) -> tuple[int, ...] | None:
        """Başlangıçta okunan ``ScalerCrop`` (x, y, genişlik, yükseklik) [sensör pikseli]."""
        return self._scaler_crop

    def scaler_crop_maximum(self) -> tuple[int, ...] | None:
        """Başlangıçta okunan tam görüş alanı ``ScalerCropMaximum`` (x, y, genişlik, yükseklik)
        [sensör pikseli]; okunamadıysa None (:func:`scaler_crop_maximum_oku`)."""
        return self._scaler_crop_maximum

    def kare_al(self) -> KameraKaresi:
        """Bir request alır, lores dizisini kopyalar, zaman damgasını okur ve request'i bırakır."""
        istek = self._picam2.capture_request()
        try:
            # make_array zaten kopya döndürür; sürüm farkına karşı request bırakılmadan
            # önce açıkça kopyalanır (640x360x3 ~0,7 MB).
            lores = np.array(istek.make_array("lores"), copy=True)
            sensor_ts_ns = int(istek.get_metadata()["SensorTimestamp"])
        finally:
            istek.release()
        return KameraKaresi(lores_rgb_yap(lores, self.lores_bicimi, self.lores_boyut), sensor_ts_ns)

    def kodlayici_ilk_zaman_us(self) -> int | None:
        """Kodlayıcının ``firsttimestamp``'i: ilk kayıt karesinin mutlak sensör zamanı [µs].

        Kodlayıcı iş parçacığından, ilk karede çağrılır. Kodlayıcı yoksa ya da değer henüz
        atanmadıysa ``ham_kayit.kodlayici_zamani_ns`` ``ValueError`` verir (bağlantı hatası).
        """
        kodlayici = self._kodlayici
        return None if kodlayici is None else kodlayici.firsttimestamp

    def kaydi_baslat(self, yazici: ParcaliMjpegYazici) -> None:
        """``JpegEncoder(q=kalite)`` ile ana akışın kaydını başlatır."""
        from picamera2.encoders import JpegEncoder
        from picamera2.outputs import Output

        with self._kilit:
            if self._kodlayici is not None:
                raise RuntimeError("kayıt zaten başlatıldı")
            kodlayici = JpegEncoder(q=self._kalite)
            # firsttimestamp ilk karede kodlayıcı iş parçacığından okunur: önce atanır.
            self._kodlayici = kodlayici
            self._picam2.start_encoder(
                kodlayici, _cikis_bagdastiricisi(Output, yazici), name="main"
            )
            self._kodlayici_calisiyor = True
        _logger.info("ham kayıt kodlayıcısı başladı: JpegEncoder(q=%d), ana akış", self._kalite)

    def kaydi_durdur(self) -> None:
        """Kodlayıcıyı durdurur; çalışmıyorsa bir şey yapmaz (dosyalar çağıranda kapanır)."""
        with self._kilit:
            if not self._kodlayici_calisiyor:
                return
            self._kodlayici_calisiyor = False
            self._picam2.stop_encoder(self._kodlayici)
        _logger.info("ham kayıt kodlayıcısı durdu")

    def overlay_ayarla(self, katman: np.ndarray) -> None:
        """RGBA katmanı önizleme penceresine verir (kayda girmez)."""
        self._picam2.set_overlay(katman)

    def onizlemeyi_kapat(self) -> None:
        """Önizlemeyi (QtGL penceresi ya da NULL) durdurur."""
        self._picam2.stop_preview()

    def kapat(self) -> None:
        """Kamerayı durdurur ve kapatır."""
        try:
            self._picam2.stop()
        finally:
            self._picam2.close()


def _kamera_yapilandirmasi(picam2: Any, ayarlar: TespitAyarlari, lores_bicimi: str) -> Any:
    """``create_video_configuration`` ile iki akışlı yapılandırmayı kurar."""
    from libcamera import Transform, controls

    kamera = ayarlar.kamera
    kare_suresi_us = round(1_000_000 / kamera.fps)  # 30 FPS → 33333 µs
    return picam2.create_video_configuration(
        main={"size": (kamera.ana_genislik, kamera.ana_yukseklik), "format": ANA_BICIM},
        lores={"size": (kamera.lores_genislik, kamera.lores_yukseklik), "format": lores_bicimi},
        sensor={"output_size": (kamera.sensor_genislik, kamera.sensor_yukseklik)},
        buffer_count=kamera.buffer_count,
        controls={
            "FrameDurationLimits": (kare_suresi_us, kare_suresi_us),
            "AfMode": controls.AfModeEnum.Manual,
            "LensPosition": float(kamera.lens_konumu),
        },
        display="main",
        encode="main",
        transform=Transform(hflip=1, vflip=1) if kamera.dondur_180 else Transform(),
    )


def _boyut(akis: Mapping[str, Any]) -> tuple[int, int]:
    """Akış yapılandırmasındaki ``size``'ı ``(genişlik, yükseklik)`` olarak okur."""
    genislik, yukseklik = akis["size"]
    return int(genislik), int(yukseklik)


def kamera_ac(ayarlar: TespitAyarlari, pencere: bool) -> PiKamera:
    """Kamerayı açar, yapılandırır, önizlemeyi ve kamerayı başlatır.

    Args:
        ayarlar: Etkin ayarlar (``kamera``, ``kayit.kalite``, ``ekran.pencere_*``).
        pencere: True → ``Preview.QTGL`` penceresi; False → ``Preview.NULL``.

    Raises:
        KameraMesgulHatasi: Kamera başka bir süreçte açıksa.
        KameraHatasi: Kamera başka bir nedenle açılamazsa ya da picamera2 yoksa.
    """
    try:
        from picamera2 import Picamera2, Preview
    except ImportError as hata:
        raise KameraHatasi(
            f"picamera2 import edilemedi ({hata}). Pi'de 'sudo apt install python3-picamera2' "
            "ve venv '--system-site-packages' ile kurulmalı."
        ) from hata

    try:
        picam2 = Picamera2()
    except Exception as hata:
        raise kamera_acma_hatasi(hata) from hata

    try:
        try:
            picam2.configure(_kamera_yapilandirmasi(picam2, ayarlar, LORES_BICIMI))
        except Exception:
            _logger.warning(
                "lores %s kabul edilmedi; %s + cv2.cvtColor yedeği deneniyor",
                LORES_BICIMI,
                LORES_YEDEK_BICIMI,
                exc_info=True,
            )
            picam2.configure(_kamera_yapilandirmasi(picam2, ayarlar, LORES_YEDEK_BICIMI))
        if pencere:
            picam2.start_preview(
                Preview.QTGL,
                width=ayarlar.ekran.pencere_genislik,
                height=ayarlar.ekran.pencere_yukseklik,
            )
        else:
            picam2.start_preview(Preview.NULL)
        picam2.start()

        yapilandirma = dict(picam2.camera_configuration())
        try:
            kirpma = picam2.capture_metadata().get("ScalerCrop")
            scaler_crop = None if kirpma is None else tuple(int(d) for d in kirpma)
        except Exception:
            _logger.warning("ScalerCrop okunamadı", exc_info=True)
            scaler_crop = None
        # configure'dan sonra: değer seçilen sensör moduna bağlıdır. İstisna yükseltmez.
        scaler_crop_maximum, scaler_crop_maximum_kaynagi = scaler_crop_maximum_oku(picam2)
        kamera = PiKamera(
            picam2,
            kalite=ayarlar.kayit.kalite,
            yapilandirma=yapilandirma,
            scaler_crop=scaler_crop,
            scaler_crop_maximum=scaler_crop_maximum,
        )
    except Exception as hata:
        try:
            picam2.close()
        except Exception:
            _logger.exception("kamera açılış hatasından sonra kapatılamadı")
        raise kamera_acma_hatasi(hata) from hata

    _logger.info(
        "kamera: ana %dx%d %s, lores %dx%d %s (bellekte RGB, 2026-12-05 doğrulandı), sensör %s, "
        "ScalerCrop %s, ScalerCropMaximum %s (kaynak %s), buffer_count %d, önizleme %s",
        *kamera.ana_boyut,
        yapilandirma["main"].get("format"),
        *kamera.lores_boyut,
        kamera.lores_bicimi,
        yapilandirma.get("sensor"),
        scaler_crop,
        scaler_crop_maximum,
        scaler_crop_maximum_kaynagi,
        ayarlar.kamera.buffer_count,
        "QTGL" if pencere else "NULL",
    )
    return kamera


class HailoModel:
    """Açık Hailo-8 ağı; :func:`hailo_ac` ile kurulur, :meth:`kapat` ile bırakılır."""

    def __init__(self, boru: Any, giris_adi: str, cikis_adi: str, yigin: ExitStack) -> None:
        """Açılmış kaynakları devralır (``yigin`` kapanınca ters sırayla bırakılır)."""
        self._boru = boru
        self._giris_adi = giris_adi
        self._cikis_adi = cikis_adi
        self._yigin = yigin

    def cikar(self, giris: np.ndarray) -> Any:
        """Tek kareyle eşzamanlı çıkarım yapar.

        Args:
            giris: Letterbox'lı ``(640, 640, 3)`` uint8 RGB kare (HWC).

        Returns:
            Tek karenin NMS çıktısı: 80 sınıflı liste, her eleman ``(N, 5)`` float32
            (``yolo_nms.nms_ayristir`` girdisi).
        """
        sonuc = self._boru.infer({self._giris_adi: giris[np.newaxis]})
        return sonuc[self._cikis_adi][0]

    def kapat(self) -> None:
        """``activate`` → ``InferVStreams`` → ``VDevice`` sırasıyla bırakır; ikinci çağrı boştur."""
        self._yigin.close()


def hailo_ac(model: EtkinModel) -> HailoModel:
    """Hailo-8 cihazını açar, HEF'i yükler ve ağı etkinleştirir (m02 sırası).

    Args:
        model: sha256'sı doğrulanmış HEF.

    Raises:
        HailoHatasi: ``hailo_platform`` yoksa ya da cihaz açılamıyor/meşgulse.
        HefUyumsuzHatasi: HEF yüklenemiyorsa ya da tek giriş (640x640x3) / tek çıkış değilse.
    """
    try:
        import hailo_platform as hp
    except ImportError as hata:
        raise HailoHatasi(
            f"hailo_platform import edilemedi ({hata}); Hailo yazılımı (m02) kurulu olmalı ve "
            "venv '--system-site-packages' ile oluşturulmalı.",
            mesgul=False,
        ) from hata

    yigin = ExitStack()
    try:
        try:
            vdevice = hp.VDevice()
        except Exception as hata:
            raise HailoHatasi(
                f"Hailo cihazı açılamadı: {_zincir_metni(hata)}", mesgul=hailo_mesgul_mu(hata)
            ) from hata
        yigin.callback(vdevice.release)

        try:
            hef = hp.HEF(str(model.yol))
            girisler = hef.get_input_vstream_infos()
            cikislar = hef.get_output_vstream_infos()
        except Exception as hata:
            raise HefUyumsuzHatasi(f"HEF yüklenemedi ({model.yol}): {hata}") from hata
        beklenen = (MODEL_GIRIS_BOYUTU, MODEL_GIRIS_BOYUTU, 3)
        if len(girisler) != 1 or tuple(girisler[0].shape) != beklenen:
            raise HefUyumsuzHatasi(
                f"HEF ({model.yol}) tek {beklenen} girişli olmalı, gelen: "
                f"{[(g.name, tuple(g.shape)) for g in girisler]}"
            )
        if len(cikislar) != 1:
            raise HefUyumsuzHatasi(
                f"HEF ({model.yol}) tek çıkışlı (NMS'li YOLOv8) olmalı, gelen: "
                f"{[c.name for c in cikislar]}"
            )
        giris_adi, cikis_adi = girisler[0].name, cikislar[0].name

        try:
            parametreler = hp.ConfigureParams.create_from_hef(
                hef, interface=hp.HailoStreamInterface.PCIe
            )
            ag = vdevice.configure(hef, parametreler)[0]
            giris_parametreleri = hp.InputVStreamParams.make(ag, format_type=hp.FormatType.UINT8)
            cikis_parametreleri = hp.OutputVStreamParams.make(ag, format_type=hp.FormatType.FLOAT32)
            boru = yigin.enter_context(
                hp.InferVStreams(ag, giris_parametreleri, cikis_parametreleri)
            )
            yigin.enter_context(ag.activate(ag.create_params()))
        except Exception as hata:
            raise HailoHatasi(
                f"Hailo ağı etkinleştirilemedi: {_zincir_metni(hata)}",
                mesgul=hailo_mesgul_mu(hata),
            ) from hata
    except BaseException:
        try:
            yigin.close()
        except Exception:
            _logger.exception("Hailo açılış hatasından sonra kaynaklar bırakılamadı")
        raise

    _logger.info(
        "Hailo hazır: %s (%s), giriş %s, çıkış %s", model.ad, model.yol, giris_adi, cikis_adi
    )
    return HailoModel(boru, giris_adi, cikis_adi, yigin)
