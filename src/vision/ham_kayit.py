"""Ham kamera kaydı: oturum klasörü, parçalı MJPEG yazıcı, ``pts.txt`` ve ``kayit.log``.

Çıktı, ``pi/kamera-kayit/kamera_kayit.sh`` (PR #9, ``rpicam-vid --codec mjpeg --segment
--save-pts``) ile aynı biçimdedir; böylece ``mkv_yap.sh`` ve ``videolari_al.sh`` yeni
kayıtlarla da çalışır::

    <kok>/oturum_NNNN_<YYYYmmdd_HHMMSS>/
        parca_NNNN.mjpeg   art arda bağımsız JPEG kareleri, ~parca_suresi_s'lik parçalar
        pts.txt            "# timecode format v2" + kare başına pts [ms], oturum boyunca tek
        kayit.log          "YYYY-mm-dd HH:MM:SS <mesaj>": BASLA, DURUM, DURDUR (sebep), BITTI

- Oturum numarası kökteki en büyük ``oturum_NNNN`` + 1'dir (eski oturumların sırası sürer);
  uçuşta saat yanlış olabileceği için sıra numarası güvenilir olan kısımdır.
- pts, kodlayıcının ilk kayıt karesine göre göreli zaman damgasıdır [µs]; ``rpicam-vid`` gibi
  ``<ms>.<µs>`` (3 ondalık) yazılır. Yeni parça, parçanın ilk karesinden bu yana geçen tam
  ms parça süresini *geçince* (``>``) kare sınırında açılır (``rpicam-apps`` ``FileOutput``
  kuralı).
- Boş alan eşiğin altına inince kayıt düzgünce durur (kodlayıcı, sonra dosyalar); program
  sonlanmaz, tespit ve JSONL sürer. Başlangıçta eşiğin altındaysa kayıt hiç başlamaz.

İş parçacıkları: :meth:`ParcaliMjpegYazici.kare_yaz` picamera2'nin kodlayıcı iş parçacığından,
geri kalan her şey ana döngüden çağrılır. Yazıcının olayları (:class:`KayitBasladi`,
:class:`ParcaAcildi`, :class:`KayitDurdu`) kuyrukta bekler; ana döngü
:meth:`HamKayit.olaylari_al` ile alıp JSONL'e (``vision.tespit_kaydi``) yazar.

Saf modüldür: picamera2'ye bağımlı değildir. picamera2 ``Output`` bağdaştırıcısı donanım
katmanındadır; zaman, boş alan ve ``vcgencmd`` okuması enjekte edilebilir.
"""

import json
import logging
import math
import os
import re
import shutil
import subprocess
import threading
import time
from collections.abc import Buffer, Callable, Mapping
from dataclasses import dataclass
from datetime import datetime
from numbers import Integral
from pathlib import Path
from typing import BinaryIO, TextIO

from vision.tespit_ayarlari import KayitBolumu

_logger = logging.getLogger(__name__)

OTURUM_ONEKI: str = "oturum_"
# kamera_kayit.sh: ls -1 | grep -E '^oturum_[0-9]{4}' | sort | tail -1 | cut -c8-11
_OTURUM_DESENI = re.compile(r"oturum_([0-9]{4})")
_OTURUM_ZAMAN_BICIMI: str = "%Y%m%d_%H%M%S"  # date +%Y%m%d_%H%M%S
_LOG_ZAMAN_BICIMI: str = "%Y-%m-%d %H:%M:%S"  # date '+%F %T'
# rpicam-apps FileOutput'ta parça sayacı (count_) 0'dan başlar: parca_0000.mjpeg.
# Pi'deki eski bir kamera-kayit oturumuyla doğrulanacak (Görev 11.10).
ILK_PARCA_NO: int = 0
PARCA_DOSYA_BICIMI: str = "parca_{:04d}.mjpeg"
PARCA_GLOB: str = "parca_*.mjpeg"
PTS_DOSYASI: str = "pts.txt"
PTS_BASLIGI: str = "# timecode format v2"  # rpicam-vid --save-pts ile aynı (mkvmerge v2)
KAYIT_LOGU: str = "kayit.log"
YOK: str = "yok"  # vcgencmd okunamadığında kayit.log'a yazılan değer
_MB: int = 1024 * 1024  # [bayt] df -m / du -m birimi (MiB)
_US_BASINA_NS: int = 1000
_VCGENCMD_ZAMAN_ASIMI_S: float = 2.0  # [s]


def kodlayici_zamani_ns(zaman_us: int) -> int:
    """picamera2 kodlayıcı zamanını [µs] JSONL'in ns birimine çevirir.

    Birim çevrimi tek yerde buradadır. picamera2 0.3.x'te ``encoder.firsttimestamp``'in
    (ilk kayıt karesinin mutlak ``SensorTimestamp``'i) µs olduğu varsayılır; Pi'de
    doğrulanacak. Birim farklı çıkarsa yalnızca bu fonksiyon değişir.

    Args:
        zaman_us: Kodlayıcı zamanı [µs].

    Returns:
        Aynı an [ns]; JSONL ``kayit``/``basladi`` satırındaki ``pts_sifiri_ns``.
    """
    return _tam_sayi("zaman_us", zaman_us) * _US_BASINA_NS


def kare_pts_us(sensor_ts_ns: int, pts_sifiri_ns: int) -> int:
    """Bir karenin ``SensorTimestamp``'inden kodlayıcının ona verdiği göreli zamanı [µs] bulur.

    picamera2 kodlayıcısı (``Encoder._timestamp``) mutlak sensör zamanını önce µs'ye keser
    (``int(ns / 1000)``), sonra ilk kayıt karesininkinden (``firsttimestamp``) çıkarır;
    ``pts.txt``'e (:func:`pts_metni`) yazılan değer budur. JSONL ↔ ``pts.txt`` eşleştirmesi
    bu fonksiyonla yapılır: ``pts_metni(kare_pts_us(...))`` satırı birebir verir. Farkı ns'de
    alıp ms'ye bölmek ve 3 ondalığa yuvarlamak, ns kısmı ≥ 500 olan karelerde son haneyi
    0,001 ms kaydırırdı. Kesme kuralı picamera2 0.3.x kaynağından okundu; Pi'de doğrulanacak.

    Args:
        sensor_ts_ns: Karenin libcamera ``SensorTimestamp``'i [ns].
        pts_sifiri_ns: İlk kayıt karesinin zamanı [ns] (JSONL ``basladi.pts_sifiri_ns``).

    Returns:
        Göreli zaman [µs]; kayıt başlamadan önceki karede negatiftir (``pts.txt``'de yoktur).
    """
    return (
        _tam_sayi("sensor_ts_ns", sensor_ts_ns) // _US_BASINA_NS
        - _tam_sayi("pts_sifiri_ns", pts_sifiri_ns) // _US_BASINA_NS
    )


def pts_metni(zaman_us: int) -> str:
    """pts değerini ``pts.txt`` satırı olarak yazar: ``<ms>.<µs>`` (ör. 33333 µs → ``33.333``).

    ``rpicam-vid --save-pts`` ile aynı tam sayı biçimidir (``%ld.%03ld``); kayan nokta
    yuvarlaması yoktur.

    Args:
        zaman_us: İlk kayıt karesine göre göreli zaman [µs], ≥ 0.
    """
    zaman_us = _tam_sayi("zaman_us", zaman_us)
    return f"{zaman_us // 1000}.{zaman_us % 1000:03d}"


def _tam_sayi(alan: str, deger: object) -> int:
    """Negatif olmayan tam sayıyı (bool değil) döndürür; değilse ValueError."""
    if isinstance(deger, bool) or not isinstance(deger, Integral) or deger < 0:
        raise ValueError(f"{alan} negatif olmayan bir tam sayı olmalı, verilen: {deger!r}")
    return int(deger)


def sonraki_oturum_adi(kok: str | os.PathLike[str], an: datetime) -> str:
    """Kökte açılacak sıradaki oturumun adını döndürür; klasör oluşturmaz.

    Numara ``kamera_kayit.sh`` gibi bulunur: adı ``oturum_`` + 4 rakamla başlayan girdilerin
    en büyük numarası + 1; başka adlar yok sayılır, kök yoksa ya da boşsa 1.

    Args:
        kok: Oturum klasörlerinin kökü (``ayarlar.kayit.kok``).
        an: Adın zaman kısmı için yerel duvar saati.

    Returns:
        ``oturum_NNNN_<YYYYmmdd_HHMMSS>`` (numara 9999'u geçerse 5 hane olur).
    """
    kok = Path(kok)
    numaralar = (
        int(eslesme.group(1))
        for ad in (os.listdir(kok) if kok.is_dir() else [])
        if (eslesme := _OTURUM_DESENI.match(ad))
    )
    no = max(numaralar, default=0) + 1
    return f"{OTURUM_ONEKI}{no:04d}_{an.strftime(_OTURUM_ZAMAN_BICIMI)}"


def oturum_olustur(kok: str | os.PathLike[str], an: datetime) -> Path:
    """Kökü gerekirse oluşturur ve sıradaki oturum klasörünü açar.

    Raises:
        FileExistsError: Aynı adlı klasör zaten varsa (eşzamanlı iki başlatma).
        OSError: Klasör oluşturulamazsa.
    """
    kok = Path(kok)
    kok.mkdir(parents=True, exist_ok=True)
    oturum = kok / sonraki_oturum_adi(kok, an)
    oturum.mkdir()
    return oturum


@dataclass(frozen=True)
class KayitBasladi:
    """İlk kare yazıldı. ``pts_sifiri_ns``: o karenin mutlak sensör zamanı [ns]."""

    pts_sifiri_ns: int


@dataclass(frozen=True)
class ParcaAcildi:
    """Yeni parça açıldı: numara, dosya adı ve ilk karesinin pts'i [ms]."""

    parca_no: int
    dosya: str
    ilk_kare_pts_ms: float


@dataclass(frozen=True)
class KayitDurdu:
    """Ham kayıt durdu ya da hiç başlamadı; tespit sürer."""

    sebep: str


type KayitOlayi = KayitBasladi | ParcaAcildi | KayitDurdu


def _diske_aktar(dosya: BinaryIO | TextIO) -> None:
    """Python tamponunu ve işletim sistemi önbelleğini diske aktarır."""
    dosya.flush()
    os.fsync(dosya.fileno())


class ParcaliMjpegYazici:
    """Kodlayıcının JPEG karelerini parçalara ve tek bir ``pts.txt``'e yazar.

    ``pts.txt`` oluşturulunca açılır; ilk parça ilk karede açılır (``rpicam-vid`` gibi).
    :meth:`kare_yaz` kodlayıcı iş parçacığından, diğer yöntemler ana döngüden çağrılabilir.
    Dosya durumu ``_kilit``'le, olay kuyruğu ayrı ve kısa tutulan ``_olay_kilidi``'yle
    korunur: kodlayıcı iş parçacığı yavaş bir diske yazarken (Pi'de USB bellekte bir
    ``write`` 70–280 ms sürdü) ana döngünün her karede çağırdığı :meth:`olaylari_al` beklemez.
    Kilit sırası her zaman ``_kilit`` → ``_olay_kilidi``'dir. Yazma hatasında yazıcı kendini
    durdurur, hatayı loglar ve :class:`KayitDurdu` olayı üretir; kodlayıcı iş parçacığına
    istisna atmaz.
    """

    def __init__(
        self,
        oturum: str | os.PathLike[str],
        *,
        parca_suresi_s: float,
        pts_sifiri_ns_oku: Callable[[], int],
        ilk_parca_no: int = ILK_PARCA_NO,
    ) -> None:
        """``pts.txt``'i yeni dosya olarak açar ve başlığını yazar.

        Args:
            oturum: Oturum klasörü; var olmalı.
            parca_suresi_s: Parça süresi [s]; tam ms'ye yuvarlanır.
            pts_sifiri_ns_oku: İlk karede bir kez çağrılır; ilk kayıt karesinin mutlak
                sensör zamanını [ns] döndürür (donanım katmanında
                ``kodlayici_zamani_ns(encoder.firsttimestamp)``).
            ilk_parca_no: İlk parçanın numarası.

        Raises:
            ValueError: ``parca_suresi_s`` 1 ms'den kısa ya da sonlu değilse.
            FileExistsError: ``pts.txt`` zaten varsa (eski bir kaydın üstüne yazılmaz).
            OSError: ``pts.txt`` açılamazsa.
        """
        if not math.isfinite(parca_suresi_s) or round(parca_suresi_s * 1000) < 1:
            raise ValueError(f"parca_suresi_s en az 1 ms olmalı, verilen: {parca_suresi_s!r}")
        self.oturum = Path(oturum)
        self._parca_suresi_ms = round(parca_suresi_s * 1000)  # [ms]
        self._pts_sifiri_ns_oku = pts_sifiri_ns_oku
        self._sonraki_parca_no = _tam_sayi("ilk_parca_no", ilk_parca_no)
        self._kilit = threading.Lock()  # dosyalar ve sayaçlar
        self._olay_kilidi = threading.Lock()  # yalnız _olaylar; içinde I/O yapılmaz
        self._olaylar: list[KayitOlayi] = []
        # Satır tamponlu: her pts satırı kareyle birlikte işletim sistemine gider.
        self._pts: TextIO = (self.oturum / PTS_DOSYASI).open("x", encoding="ascii", buffering=1)
        self._pts.write(PTS_BASLIGI + "\n")
        self._parca: BinaryIO | None = None
        self._parca_baslangic_ms = 0  # [ms] etkin parçanın ilk karesinin pts'i (tam ms)
        self._son_zaman_us: int | None = None
        self._kare_sayisi = 0
        self._parca_sayisi = 0
        self._atlanan_kare_sayisi = 0
        self._durma_sebebi: str | None = None

    @property
    def durdu(self) -> bool:
        """Yazıcı durduysa True; sonraki kareler yazılmaz."""
        return self._durma_sebebi is not None

    @property
    def durma_sebebi(self) -> str | None:
        """Durma sebebi; çalışıyorsa None."""
        return self._durma_sebebi

    @property
    def kare_sayisi(self) -> int:
        """Yazılan kare sayısı."""
        return self._kare_sayisi

    @property
    def parca_sayisi(self) -> int:
        """Açılan parça sayısı."""
        return self._parca_sayisi

    @property
    def atlanan_kare_sayisi(self) -> int:
        """Geçersiz zaman damgası ya da boş veri yüzünden yazılmayan kare sayısı."""
        return self._atlanan_kare_sayisi

    def kare_yaz(self, jpeg: Buffer, zaman_us: int) -> None:
        """Bir JPEG karesini etkin parçaya, pts'ini ``pts.txt``'e yazar.

        Durduktan sonra gelen kareler sessizce yok sayılır. Zaman damgası tam sayı değilse,
        negatifse ya da öncekinden büyük değilse veya veri boşsa kare atlanır ve uyarı
        loglanır (pts sırası bozulmasın diye).

        Args:
            jpeg: Bağımsız bir JPEG karesi (picamera2 ``JpegEncoder`` çıktısı).
            zaman_us: Kodlayıcının ilk kayıt karesine göre göreli zaman damgası [µs].

        Raises:
            ValueError: İlk karede ``pts_sifiri_ns_oku`` negatif olmayan bir tam sayı
                döndürmezse (bağlantı hatası; kare yazılmaz). Onun kendi istisnaları da
                geçer. Yazma hataları (``OSError``) istisna olarak geçmez, kaydı durdurur.
        """
        with self._kilit:
            if self.durdu:
                return
            if not self._gecerli_kare(jpeg, zaman_us):
                return
            if self._parca is None:
                self._olay_ekle(KayitBasladi(_tam_sayi("pts_sifiri_ns", self._sifir_ns())))
            try:
                if self._parca is None or (
                    zaman_us // 1000 - self._parca_baslangic_ms > self._parca_suresi_ms
                ):
                    self._parca_ac(zaman_us)
                assert self._parca is not None
                self._parca.write(jpeg)
                self._pts.write(pts_metni(zaman_us) + "\n")
            except OSError as hata:
                _logger.exception("ham kayıt yazılamadı, kayıt durduruluyor: %s", self.oturum)
                self._durdur(f"yazma hatası: {hata}")
                return
            self._son_zaman_us = zaman_us
            self._kare_sayisi += 1

    def durdur(self, sebep: str) -> bool:
        """Dosyaları ``flush`` + ``os.fsync`` edip kapatır ve :class:`KayitDurdu` üretir.

        Args:
            sebep: ``kayit.log``'daki ``DURDUR (<sebep>)`` ile aynı metin.

        Returns:
            Bu çağrı yazıcıyı durdurduysa True; zaten durmuşsa False.
        """
        with self._kilit:
            if self.durdu:
                return False
            self._durdur(sebep)
            return True

    def olaylari_al(self) -> list[KayitOlayi]:
        """Bekleyen olayları oluş sırasıyla döndürür ve kuyruğu boşaltır.

        Dosya kilidini almaz: kodlayıcı iş parçacığı diske yazarken de hemen döner.
        """
        with self._olay_kilidi:
            olaylar, self._olaylar = self._olaylar, []
        return olaylar

    def _olay_ekle(self, olay: KayitOlayi) -> None:
        """Olayı kuyruğa ekler."""
        with self._olay_kilidi:
            self._olaylar.append(olay)

    def _sifir_ns(self) -> int:
        """İlk karede pts sıfırını okur."""
        return self._pts_sifiri_ns_oku()

    def _gecerli_kare(self, jpeg: Buffer, zaman_us: object) -> bool:
        """Kareyi doğrular; geçersizse sayar, ilkinde uyarı loglar ve False döndürür."""
        gecerli = (
            not isinstance(zaman_us, bool)
            and isinstance(zaman_us, Integral)
            and zaman_us >= 0
            and (self._son_zaman_us is None or zaman_us > self._son_zaman_us)
            and memoryview(jpeg).nbytes > 0
        )
        if not gecerli:
            self._atlanan_kare_sayisi += 1
            if self._atlanan_kare_sayisi == 1:
                _logger.warning(
                    "geçersiz kare atlandı (zaman=%r µs, önceki=%r µs); sonraki atlamalar "
                    "yalnızca sayılır",
                    zaman_us,
                    self._son_zaman_us,
                )
        return gecerli

    def _parca_ac(self, zaman_us: int) -> None:
        """Etkin parçayı kapatıp yenisini açar (kilit tutulurken çağrılır)."""
        if self._parca is not None:
            _diske_aktar(self._parca)
            self._parca.close()
            self._parca = None
        no = self._sonraki_parca_no
        dosya = PARCA_DOSYA_BICIMI.format(no)
        self._parca = (self.oturum / dosya).open("xb")
        self._sonraki_parca_no += 1
        self._parca_sayisi += 1
        self._parca_baslangic_ms = zaman_us // 1000
        self._olay_ekle(ParcaAcildi(no, dosya, zaman_us / 1000))

    def _durdur(self, sebep: str) -> None:
        """Dosyaları diske aktarıp kapatır (kilit tutulurken çağrılır)."""
        self._durma_sebebi = str(sebep)
        for dosya in (self._parca, self._pts):
            if dosya is None or dosya.closed:
                continue
            try:
                _diske_aktar(dosya)
            except OSError:
                _logger.exception("ham kayıt dosyası diske aktarılamadı: %s", dosya.name)
            finally:
                dosya.close()
        self._parca = None
        _klasoru_diske_aktar(self.oturum)
        self._olay_ekle(KayitDurdu(self._durma_sebebi))


def _klasoru_diske_aktar(klasor: Path) -> None:
    """Yeni dosya girdileri güç kesintisinde kaybolmasın diye klasörü ``fsync`` eder."""
    try:
        fd = os.open(klasor, os.O_RDONLY)
    except OSError:
        _logger.exception("klasör diske aktarılamadı: %s", klasor)
        return
    try:
        os.fsync(fd)
    except OSError:
        _logger.exception("klasör diske aktarılamadı: %s", klasor)
    finally:
        os.close(fd)


@dataclass(frozen=True)
class SistemDurumu:
    """``vcgencmd`` değerleri; okunamayan alan ``yok``.

    Attributes:
        sicaklik: ``measure_temp`` değeri (ör. ``48.3'C``).
        throttled: ``get_throttled`` değeri (ör. ``0x0``).
    """

    sicaklik: str
    throttled: str


def vcgencmd_oku(
    alt_komut: str,
    anahtar: str,
    calistir: Callable[..., subprocess.CompletedProcess[str]] = subprocess.run,
) -> str:
    """``vcgencmd <alt_komut>`` çıktısındaki ``<anahtar>=<değer>``'in değerini okur.

    Args:
        alt_komut: ``measure_temp`` ya da ``get_throttled``.
        anahtar: Çıktının beklenen öneki (``temp``, ``throttled``).
        calistir: ``subprocess.run`` imzasında komut çalıştırıcı (testte sahte).

    Returns:
        Değer; komut yoksa, hata verirse ya da çıktı beklenen biçimde değilse ``yok``.
    """
    komut = ["vcgencmd", alt_komut]
    try:
        sonuc = calistir(
            komut,
            stdin=subprocess.DEVNULL,
            capture_output=True,
            text=True,
            timeout=_VCGENCMD_ZAMAN_ASIMI_S,
            check=False,
        )
    except (OSError, subprocess.SubprocessError) as hata:
        # Laptopta vcgencmd yoktur; her DURUM'da beklenen durum, uyarı değil.
        _logger.debug("vcgencmd %s çalıştırılamadı: %s", alt_komut, hata)
        return YOK
    cikti = sonuc.stdout.strip()
    onek = f"{anahtar}="
    if sonuc.returncode != 0 or not cikti.startswith(onek) or len(cikti) == len(onek):
        _logger.warning(
            "vcgencmd %s okunamadı (kod %s): %r %r",
            alt_komut,
            sonuc.returncode,
            cikti,
            sonuc.stderr.strip(),
        )
        return YOK
    return cikti[len(onek) :]


def sistem_durumu_oku(
    calistir: Callable[..., subprocess.CompletedProcess[str]] = subprocess.run,
) -> SistemDurumu:
    """Sıcaklığı ve throttled durumunu ``vcgencmd`` ile okur; okunamayan alan ``yok``."""
    return SistemDurumu(
        sicaklik=vcgencmd_oku("measure_temp", "temp", calistir),
        throttled=vcgencmd_oku("get_throttled", "throttled", calistir),
    )


def bos_alan_olc_mb(yol: str | os.PathLike[str]) -> int:
    """Yolun bulunduğu dosya sistemindeki kullanılabilir boş alan [MB] (``df -Pm``, aşağı)."""
    return shutil.disk_usage(yol).free // _MB


def klasor_boyutu_mb(klasor: str | os.PathLike[str]) -> int:
    """Klasörün diskte kapladığı alan [MB], yukarı yuvarlanmış (``du -sm``'e yakın).

    Alt klasörlere inilmez (oturum klasörü düzdür). Blok sayısı yoksa dosya boyutu kullanılır.
    """
    girdiler = [os.stat(klasor)]
    with os.scandir(klasor) as tarayici:
        girdiler.extend(girdi.stat(follow_symlinks=False) for girdi in tarayici)
    bayt = sum(getattr(bilgi, "st_blocks", 0) * 512 or bilgi.st_size for bilgi in girdiler)
    return -(-bayt // _MB)


def _yerel_simdi() -> datetime:
    """Yerel duvar saati."""
    return datetime.now().astimezone()


def _ms_metni(saniye: float) -> str:
    """Süreyi ``kamera_kayit.sh``'deki gibi tam ms yazar (ör. 60 s → ``60000ms``)."""
    return f"{round(saniye * 1000)}ms"


class HamKayit:
    """Bir ham kayıt oturumu: klasör, ``kayit.log``, disk/durum denetimi ve yazıcı.

    Oluşturulunca oturum klasörünü açar ve boş alanı denetler. Yeterliyse ``BASLA`` yazar
    ve :attr:`yazici`'yı oluşturur (donanım katmanı bunu kodlayıcıya bağlar). Değilse
    ``kamera_kayit.sh`` gibi ``HATA`` satırı yazar, kayıt başlamaz; tespit sürer.

    Ana döngü :meth:`periyodik`'i sık çağırır; durma ya da başlamama :class:`KayitDurdu`
    olayıyla bildirilir, program sonlandırılmaz. Kapanışta :meth:`kapat` çağrılır.
    """

    def __init__(
        self,
        ayarlar: KayitBolumu,
        *,
        ana_boyut: tuple[int, int],
        fps: float,
        pts_sifiri_ns_oku: Callable[[], int],
        etkin_ayarlar: Mapping[str, object] | None = None,
        saat: Callable[[], float] = time.monotonic,
        duvar_saati: Callable[[], datetime] = _yerel_simdi,
        bos_alan_mb: Callable[[Path], int] = bos_alan_olc_mb,
        sistem_durumu: Callable[[], SistemDurumu] = sistem_durumu_oku,
        ilk_parca_no: int = ILK_PARCA_NO,
    ) -> None:
        """Oturumu açar; boş alan yeterliyse kaydı başlatır.

        Args:
            ayarlar: ``kayit`` bölümü; ``etkin`` True olmalı.
            ana_boyut: Kaydedilen ana akışın gerçek boyutu (genişlik, yükseklik) [piksel].
            fps: Kamera kare hızı [kare/s]; ``BASLA`` satırına yazılır.
            pts_sifiri_ns_oku: :class:`ParcaliMjpegYazici` ile aynı.
            etkin_ayarlar: JSON'a çevrilebilir etkin ayarlar; ``BASLA`` satırına
                ``ayarlar=<json>`` olarak eklenir.
            saat: Denetim aralıkları için monotonik saat [s].
            duvar_saati: Oturum adı ve log satırları için yerel duvar saati.
            bos_alan_mb: Kök klasörün dosya sistemindeki boş alanı [MB] döndürür.
            sistem_durumu: ``DURUM`` satırı için sıcaklık/throttled okuyucu.
            ilk_parca_no: İlk parçanın numarası.

        Raises:
            ValueError: ``ayarlar.etkin`` False ise.
            OSError: Oturum klasörü, ``kayit.log`` ya da ``pts.txt`` oluşturulamazsa.
        """
        if not ayarlar.etkin:
            raise ValueError("kayit.etkin false: ham kayıt açılmaz")
        self._ayarlar = ayarlar
        self._saat = saat
        self._duvar_saati = duvar_saati
        self._bos_alan_mb = bos_alan_mb
        self._sistem_durumu = sistem_durumu
        self._kodlayici_durdur: Callable[[], None] | None = None
        self._durma_sebebi: str | None = None
        self._ek_olaylar: list[KayitOlayi] = []
        self.oturum = oturum_olustur(ayarlar.kok, duvar_saati())
        self._log: TextIO = (self.oturum / KAYIT_LOGU).open("a", encoding="utf-8")
        self.yazici: ParcaliMjpegYazici | None = None
        simdi = saat()
        self._son_disk_kontrolu_s = simdi
        self._son_durum_s = simdi
        self._son_durum_kare_sayisi = 0

        bos = self._bos()
        if bos < ayarlar.en_az_bos_alan_mb:
            sebep = f"yetersiz disk alanı ({bos} MB < {ayarlar.en_az_bos_alan_mb} MB)"
            self._log_yaz(f"HATA: {sebep}, kayıt başlatılmadı", logging.WARNING)
            self._durma_sebebi = sebep
            self._ek_olaylar.append(KayitDurdu(sebep))
            return

        genislik, yukseklik = ana_boyut
        basla = (
            f"BASLA {genislik}x{yukseklik}@{fps:g} kalite={ayarlar.kalite} "
            f"parca={_ms_metni(ayarlar.parca_suresi_s)} bos={bos}MB"
        )
        if etkin_ayarlar is not None:
            ayar_json = json.dumps(
                etkin_ayarlar, ensure_ascii=False, separators=(",", ":"), default=str
            )
            basla += f" ayarlar={ayar_json}"
        self._log_yaz(basla)
        self.yazici = ParcaliMjpegYazici(
            self.oturum,
            parca_suresi_s=ayarlar.parca_suresi_s,
            pts_sifiri_ns_oku=pts_sifiri_ns_oku,
            ilk_parca_no=ilk_parca_no,
        )

    @property
    def oturum_adi(self) -> str:
        """Oturum klasörünün adı; JSONL dosyası da bu adı alır."""
        return self.oturum.name

    @property
    def kayit_ediyor(self) -> bool:
        """Kayıt başladıysa ve durmadıysa True."""
        return self.yazici is not None and self._durma_sebebi is None and not self.yazici.durdu

    @property
    def durma_sebebi(self) -> str | None:
        """Kayıt durduysa ya da hiç başlamadıysa sebebi; sürüyorsa None."""
        return self._durma_sebebi

    def kodlayici_durdurucusunu_ayarla(self, durdur: Callable[[], None]) -> None:
        """Kayıt dururken dosyalardan önce çağrılacak kodlayıcı durdurma fonksiyonunu verir."""
        self._kodlayici_durdur = durdur

    def olaylari_al(self) -> list[KayitOlayi]:
        """Bekleyen kayıt olaylarını oluş sırasıyla döndürür (JSONL ``kayit`` satırları için)."""
        olaylar, self._ek_olaylar = self._ek_olaylar, []
        if self.yazici is not None:
            olaylar.extend(self.yazici.olaylari_al())
        return olaylar

    def periyodik(self) -> None:
        """Ana döngüden sık çağrılır; aralığı dolan denetimleri yapar.

        - Yazıcı kendini durdurduysa (yazma hatası) kaydı kapatır.
        - ``disk_kontrol_araligi_s``'de bir boş alanı denetler; eşiğin altındaysa kaydı
          ``disk doluyor: <bos> MB`` sebebiyle durdurur.
        - ``durum_araligi_s``'de bir ``DURUM`` satırı yazar.
        """
        if not self.kayit_ediyor:
            if self.yazici is not None and self._durma_sebebi is None:
                self.durdur(self.yazici.durma_sebebi or "yazıcı durdu")
            return
        simdi = self._saat()
        if simdi - self._son_disk_kontrolu_s >= self._ayarlar.disk_kontrol_araligi_s:
            self._son_disk_kontrolu_s = simdi
            bos = self._bos()
            if bos < self._ayarlar.en_az_bos_alan_mb:
                self.durdur(f"disk doluyor: {bos} MB")
                return
        if simdi - self._son_durum_s >= self._ayarlar.durum_araligi_s:
            self._durum_yaz()

    def durdur(self, sebep: str) -> None:
        """Kaydı durdurur: ``DURDUR``, kodlayıcı, dosyalar, ``DURUM``, ``BITTI``.

        Sıra ``kamera_kayit.sh``'deki ``dur`` ile aynıdır. Kayıt sürmüyorsa bir şey yapmaz.
        """
        if self.yazici is None or self._durma_sebebi is not None:
            return
        self._durma_sebebi = str(sebep)
        self._log_yaz(f"DURDUR ({self._durma_sebebi})")
        if self._kodlayici_durdur is not None:
            try:
                self._kodlayici_durdur()
            except Exception:
                # Dosyalar yine de kapanmalı; kodlayıcı hatası kaydı kaybettirmesin.
                _logger.exception("kodlayıcı durdurulamadı; dosyalar yine de kapatılıyor")
        self.yazici.durdur(self._durma_sebebi)
        self._durum_yaz()
        self._log_yaz("BITTI")
        self._log_diske_aktar()

    def kapat(self, sebep: str) -> None:
        """Kayıt sürüyorsa durdurur ve ``kayit.log``'u kapatır; ikinci çağrı bir şey yapmaz.

        Args:
            sebep: Kapanış sebebi (ör. ``sinyal``).
        """
        if self._log.closed:
            return
        try:
            self.durdur(sebep)
        finally:
            self._log_diske_aktar()
            self._log.close()

    def _bos(self) -> int:
        """Kökün boş alanı [MB]."""
        return int(self._bos_alan_mb(self._ayarlar.kok))

    def _durum_yaz(self) -> None:
        """``DURUM parca= toplam=MB bos=MB temp= throttled= fps=`` satırını yazar."""
        simdi = self._saat()
        kare_sayisi = self.yazici.kare_sayisi if self.yazici is not None else 0
        gecen_s = simdi - self._son_durum_s
        fps = (kare_sayisi - self._son_durum_kare_sayisi) / gecen_s if gecen_s > 0 else 0.0
        self._son_durum_s = simdi
        self._son_durum_kare_sayisi = kare_sayisi
        parca = sum(1 for _ in self.oturum.glob(PARCA_GLOB))
        try:
            toplam = f"{klasor_boyutu_mb(self.oturum)}MB"
        except OSError:
            _logger.exception("oturum boyutu okunamadı: %s", self.oturum)
            toplam = YOK
        sistem = self._sistem_durumu()
        self._log_yaz(
            f"DURUM parca={parca} toplam={toplam} bos={self._bos()}MB "
            f"temp={sistem.sicaklik} throttled={sistem.throttled} fps={fps:.1f}"
        )

    def _log_yaz(self, mesaj: str, seviye: int = logging.INFO) -> None:
        """``kayit.log``'a ``YYYY-mm-dd HH:MM:SS <mesaj>`` yazar; journal'a da loglar."""
        _logger.log(seviye, "kayit.log: %s", mesaj)
        try:
            self._log.write(f"{self._duvar_saati().strftime(_LOG_ZAMAN_BICIMI)} {mesaj}\n")
            self._log.flush()
        except OSError:
            _logger.exception("kayit.log yazılamadı: %s", self.oturum / KAYIT_LOGU)

    def _log_diske_aktar(self) -> None:
        """``kayit.log``'u diske aktarır (``kamera_kayit.sh``'deki ``sync``)."""
        if self._log.closed:
            return
        try:
            _diske_aktar(self._log)
        except OSError:
            _logger.exception("kayit.log diske aktarılamadı: %s", self.oturum / KAYIT_LOGU)
