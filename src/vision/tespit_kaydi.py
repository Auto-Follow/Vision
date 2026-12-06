"""İnsan tespiti kaydı (JSON Lines) ve saniyelik özet.

**Bu biçim deneme biçimidir, ICD değildir (yol haritası madde 5).** Alan adları, "hedef
yok" gösterimi (boş ``insanlar`` listesi) ve zaman damgası seçimi ortak spec yazılınca
değişebilir; PX4 ile zaman eşleşmesi yapılmaz. Okuyan araçlar ``baslik`` satırındaki
``bicim_surumu`` alanına bakmalıdır.

Dosya ``<tespit klasörü>/<oturum_adı>.jsonl``'dir; oturum adı ham kayıt klasörünün adıyla
aynıdır (``oturum_NNNN_<YYYYmmdd_HHMMSS>``), iki kayıt adla eşleşir. Her satır tek satırlık
bir JSON nesnesidir; türü ``tur`` alanındadır:

- ``baslik`` (ilk satır, bir kez): ``bicim_surumu``, ``program_surumu``, ``vision_commit``
  (bulunamazsa ``"bilinmiyor"``), ``python_surumu``, ``model`` (``ad``, ``yol``,
  ``sha256``), ``ayarlar`` (etkin ayarların tamamı), ``kamera`` (``yapilandirma``,
  ``scaler_crop``), ``oturum_klasoru`` (kayıt yoksa ``null``), ``baslangic_duvar_saati``.
- ``kayit``: ham kayıt olayları, ``olay`` alanıyla:
  ``basladi`` (``pts_sifiri_ns``: ilk kayıt karesinin mutlak sensör zamanı [ns]),
  ``parca_acildi`` (``parca_no``, ``dosya``, ``ilk_kare_pts_ms``),
  ``durdu`` (``sebep``). Hepsinde ``duvar_saati`` vardır.
- ``kare`` (işlenen her kare): ``kare_no`` (1'den başlar), ``sensor_ts_ns`` (libcamera
  ``SensorTimestamp`` [ns]), ``duvar_saati``, ``sureler_ms`` (``kare_alma``, ``on_isleme``,
  ``cikarim``, ``son_isleme`` [ms], 3 ondalık), ``insanlar``
  (``[{x1, y1, x2, y2, cx, cy, conf}]``; piksel 1, conf 3 ondalık; boşsa ``[]``).
- ``bitis`` (son satır): ``duvar_saati``, ``sebep``, ``kare_sayisi``.

Ham kayıtla eşleştirme: bir karenin kayıttaki pts'i, picamera2 kodlayıcısı gibi iki
zaman önce µs'ye kesilerek hesaplanır

    pts (ms) = (sensor_ts_ns // 1000 − pts_sifiri_ns // 1000) / 1000

ve ``pts.txt``'deki satırla (3 ondalık) birebir bulunur (:func:`pts_ms`). ``pts_sifiri_ns``
µs'nin katı olduğundan bu, ``(sensor_ts_ns − pts_sifiri_ns) / 1e6``'nın µs'ye aşağı
kesilmişidir; yuvarlanırsa son hane kayabilir. ``parca_acildi`` olaylarından karenin hangi
parça dosyasında ve parçanın kaçıncı karesi olduğu çıkarılır. ``SensorTimestamp``'in
açılıştan beri sayan monotonik bir saat olduğu varsayımdır (Pi'de doğrulanacak). Duvar saati
yalnızca bilgi içindir: Pi'de saat pili yoktur.

Koordinatlar kaydedilen ana akışın (1920x1080) pikselidir; piksel kuralı (OpenCV, orijin sol
üst) varsayımdır, ortak spec madde 3 yazılınca kesinleşir.

Satırlar bellekte biriktirilir ve saniyede bir toplu olarak ayrı bir yazıcı iş parçacığına
verilir; ``write`` + ``flush`` + ``os.fsync`` orada yapılır: güç kesilirse en çok ~1 s'lik
satır kaybolur (yalnız ``flush`` veri işletim sisteminin önbelleğinde kalırdı). Disk yavaşken
(Pi'de USB bellekte ``fsync`` 100–760 ms sürdü) tespit döngüsü beklemez. ``kayit`` satırları
beklemeden hemen yazıcıya verilir; ``baslik`` ve ``bitis`` diske inene kadar beklenir. Yazıcı
iş parçacığındaki ``OSError`` bir sonraki çağrıda ana iş parçacığında yükselir. Son satır güç
kesintisinde yarım kalabilir; okuyan araç bunu atlamalıdır.

Saf modüldür (dosya yazıcısı dışında): yalnızca standart kütüphane ve NumPy kullanır; saatler
enjekte edilebilir.
"""

import json
import logging
import math
import os
import platform
import queue
import re
import subprocess
import threading
import time
from collections import deque
from collections.abc import Callable, Iterable, Mapping, Sequence
from dataclasses import dataclass
from datetime import datetime
from numbers import Integral, Real
from pathlib import Path
from types import TracebackType
from typing import Self, TextIO

import numpy as np

import vision
from vision.ham_kayit import kare_pts_us
from vision.tespit_ayarlari import TespitAyarlari, ayarlar_sozlugu
from vision.yolo_nms import Kutu

_logger = logging.getLogger(__name__)

# baslik satırına yazılır; satır biçimi değişirse artar (deneme biçimi, ICD değil).
BICIM_SURUMU: int = 1
COMMIT_BILINMIYOR: str = "bilinmiyor"
# kare satırındaki sureler_ms anahtarları, yazılma sırasıyla.
ASAMALAR: tuple[str, ...] = ("kare_alma", "on_isleme", "cikarim", "son_isleme")
VARSAYILAN_FLUSH_ARALIGI_S: float = 1.0  # [s]
VARSAYILAN_OZET_PENCERESI_S: float = 1.0  # [s]
_GIT_ZAMAN_ASIMI_S: float = 5.0  # [s]
_COMMIT_DESENI = re.compile(r"[0-9a-f]{40}(?:[0-9a-f]{24})?")
_PIKSEL_ONDALIK: int = 1
_CONF_ONDALIK: int = 3
_MS_ONDALIK: int = 3
_US_BASINA_MS: int = 1000


def _yerel_simdi() -> datetime:
    """Saat dilimli yerel duvar saati."""
    return datetime.now().astimezone()


def _duvar_saati_metni(an: datetime) -> str:
    """ISO 8601, milisaniye ve saat dilimiyle (ör. ``2026-12-05T10:15:00.123+03:00``)."""
    return an.isoformat(timespec="milliseconds")


def pts_ms(sensor_ts_ns: int, pts_sifiri_ns: int) -> float:
    """Bir karenin ham kayıttaki pts'ini hesaplar; ``pts.txt``'deki değerin aynısıdır.

    Zamanlar ``pts.txt``'i yazan kodlayıcı gibi önce µs'ye kesilir
    (:func:`vision.ham_kayit.kare_pts_us`); fark ns'de alınıp yuvarlanmaz.

    Args:
        sensor_ts_ns: Karenin libcamera ``SensorTimestamp``'i [ns].
        pts_sifiri_ns: ``kayit``/``basladi`` satırındaki ilk kayıt karesinin zamanı [ns].

    Returns:
        pts [ms], tam µs; ``f"{pts:.3f}"`` ``pts.txt`` satırını birebir verir. Kayıt
        başlamadan önceki karede negatiftir.
    """
    return kare_pts_us(sensor_ts_ns, pts_sifiri_ns) / _US_BASINA_MS


def jsonl_yolu(klasor: str | os.PathLike[str], oturum_adi: str) -> Path:
    """Tespit kaydının yolunu döndürür: ``<klasor>/<oturum_adi>.jsonl``.

    Raises:
        ValueError: Oturum adı boşsa, yol ayırıcı içeriyorsa ya da ``.`` ile başlıyorsa.
    """
    if (
        not isinstance(oturum_adi, str)
        or not oturum_adi
        or oturum_adi.startswith(".")
        or any(ayirici in oturum_adi for ayirici in ("/", "\\", "\0"))
    ):
        raise ValueError(f"oturum adı tek bir dosya adı olmalı, verilen: {oturum_adi!r}")
    return Path(klasor) / f"{oturum_adi}.jsonl"


def vision_commit_sha(repo_klasoru: str | os.PathLike[str] | None = None) -> str:
    """Vision deposunun HEAD commit SHA'sını ``git rev-parse HEAD`` ile okur.

    Args:
        repo_klasoru: Depo içindeki bir klasör. None ise bu paketin klasörü kullanılır
            (Pi'de ``pip install -e .`` ile kurulduğu için depo içindedir); depo dışındaki
            bir yola başvurulmaz.

    Returns:
        Tam SHA; git yoksa, klasör bir depo değilse ya da çıktı SHA değilse ``"bilinmiyor"``.
    """
    klasor = Path(__file__).resolve().parent if repo_klasoru is None else Path(repo_klasoru)
    try:
        sonuc = subprocess.run(
            ["git", "-C", str(klasor), "rev-parse", "HEAD"],
            stdin=subprocess.DEVNULL,
            capture_output=True,
            text=True,
            timeout=_GIT_ZAMAN_ASIMI_S,
            check=False,
        )
    except (OSError, subprocess.TimeoutExpired) as hata:
        _logger.warning("Vision commit SHA'sı okunamadı (%s): %s", klasor, hata)
        return COMMIT_BILINMIYOR
    sha = sonuc.stdout.strip()
    if sonuc.returncode != 0 or not _COMMIT_DESENI.fullmatch(sha):
        _logger.warning(
            "Vision commit SHA'sı okunamadı (%s): git çıkış kodu %d: %s",
            klasor,
            sonuc.returncode,
            sonuc.stderr.strip(),
        )
        return COMMIT_BILINMIYOR
    return sha


def _json_varsayilan(deger: object) -> object:
    """JSON'un bilmediği tipleri çevirir (kamera yapılandırmasındaki libcamera nesneleri vb.)."""
    if isinstance(deger, np.generic):
        return deger.item()
    if isinstance(deger, np.ndarray):
        return deger.tolist()
    if isinstance(deger, os.PathLike):
        return os.fspath(deger)
    if isinstance(deger, set | frozenset):
        return sorted(deger, key=str)
    return str(deger)


def _json_satiri(satir: Mapping[str, object]) -> str:
    """Satırı sıkışık, tek satırlık, katı JSON'a çevirir (NaN/Inf reddedilir)."""
    return json.dumps(
        satir,
        ensure_ascii=False,
        separators=(",", ":"),
        allow_nan=False,
        default=_json_varsayilan,
    )


def _tam_sayi(alan: str, deger: object, en_az: int = 0) -> int:
    """``en_az``'dan küçük olmayan tam sayıyı (bool hariç) doğrular."""
    if isinstance(deger, bool) or not isinstance(deger, Integral) or deger < en_az:
        raise ValueError(f"{alan} en az {en_az} olan bir tam sayı olmalı, verilen: {deger!r}")
    return int(deger)


def _ms(alan: str, deger: object) -> float:
    """Sonlu, negatif olmayan bir süreyi [ms] doğrular ve 3 ondalığa yuvarlar."""
    if (
        isinstance(deger, bool)
        or not isinstance(deger, Real)
        or not math.isfinite(deger)
        or deger < 0
    ):
        raise ValueError(f"{alan} sonlu ve negatif olmayan bir süre [ms] olmalı: {deger!r}")
    return round(float(deger), _MS_ONDALIK)


def _sureler(sureler_ms: Mapping[str, float]) -> dict[str, float]:
    """``sureler_ms``'in tam olarak dört aşamayı içerdiğini doğrular, ``ASAMALAR`` sırasıyla."""
    if set(sureler_ms) != set(ASAMALAR):
        raise ValueError(
            f"sureler_ms anahtarları {list(ASAMALAR)} olmalı, verilen: {sorted(sureler_ms)}"
        )
    return {asama: _ms(f"sureler_ms.{asama}", sureler_ms[asama]) for asama in ASAMALAR}


def _kutu_sozlugu(kutu: Kutu) -> dict[str, float]:
    """Kutuyu JSONL'e yuvarlanmış yazar: piksel 1, conf 3 ondalık."""
    return {
        "x1": round(kutu.x1, _PIKSEL_ONDALIK),
        "y1": round(kutu.y1, _PIKSEL_ONDALIK),
        "x2": round(kutu.x2, _PIKSEL_ONDALIK),
        "y2": round(kutu.y2, _PIKSEL_ONDALIK),
        "cx": round(kutu.cx, _PIKSEL_ONDALIK),
        "cy": round(kutu.cy, _PIKSEL_ONDALIK),
        "conf": round(kutu.conf, _CONF_ONDALIK),
    }


class _DiskYazicisi:
    """Metin bloklarını ayrı bir iş parçacığında dosyaya yazar; her bloktan sonra ``flush`` ve
    (açıksa) ``os.fsync`` yapar. Bloklar gönderiliş sırasıyla yazılır.

    Yazma hatası iş parçacığında loglanır ve saklanır; sonraki bloklar yazılmaz ve
    :meth:`gonder` / :meth:`bekle` hatayı ana iş parçacığında yükseltir.
    """

    def __init__(self, dosya: TextIO, fsync: bool) -> None:
        self._dosya = dosya
        self._fsync = fsync
        self._kuyruk: queue.Queue[str | None] = queue.Queue()
        self._hata: OSError | None = None
        self._is_parcacigi = threading.Thread(
            target=self._calis, name="tespit-kaydi-yazici", daemon=True
        )
        self._is_parcacigi.start()

    def gonder(self, metin: str) -> None:
        """Bloğu beklemeden kuyruğa koyar.

        Raises:
            OSError: Önceki bir blok yazılamadıysa.
        """
        self._hata_varsa_yukselt()
        self._kuyruk.put(metin)

    def bekle(self) -> None:
        """Kuyruktaki bütün bloklar yazılıp diske aktarılana kadar bekler.

        Raises:
            OSError: Bir blok yazılamadıysa.
        """
        self._kuyruk.join()
        self._hata_varsa_yukselt()

    def kapat(self) -> None:
        """Kalan blokları yazıp iş parçacığını bitirir; dosyayı kapatmaz."""
        if self._is_parcacigi.is_alive():
            self._kuyruk.put(None)
            self._is_parcacigi.join()

    def _hata_varsa_yukselt(self) -> None:
        if self._hata is not None:
            raise OSError(f"tespit kaydı yazılamadı: {self._hata}") from self._hata

    def _calis(self) -> None:
        while True:
            metin = self._kuyruk.get()
            try:
                if metin is None:
                    return
                if self._hata is None:
                    self._dosya.write(metin)
                    self._dosya.flush()
                    if self._fsync:
                        os.fsync(self._dosya.fileno())
            except OSError as hata:
                _logger.exception("tespit kaydı yazılamadı: %s", self._dosya.name)
                self._hata = hata
            finally:
                self._kuyruk.task_done()


class TespitKaydi:
    """Bir oturumun JSON Lines tespit kaydını yazar; :func:`tespit_kaydi_ac` ile açılır.

    Satır sırası: önce bir ``baslik``, sonra ``kayit`` ve ``kare`` satırları, en son
    ``bitis``. Sıra dışı yazım ``RuntimeError`` verir. Dosya kapatılınca (``kapat`` ya da
    ``with`` bloğunun sonu) bekleyen satırlar yazılır; ``bitis`` kendiliğinden yazılmaz.
    """

    def __init__(
        self,
        yol: str | os.PathLike[str],
        *,
        saat: Callable[[], float] = time.monotonic,
        duvar_saati: Callable[[], datetime] = _yerel_simdi,
        flush_araligi_s: float = VARSAYILAN_FLUSH_ARALIGI_S,
        fsync: bool = True,
    ) -> None:
        """Dosyayı yalnızca yeni dosya olarak açar (var olan bir oturum kaydının üstüne
        yazılmaz).

        Args:
            yol: JSONL dosyasının yolu; klasörü var olmalı.
            saat: Flush zamanlaması için monotonik saat [s].
            duvar_saati: Satırlara yazılan saat dilimli duvar saati.
            flush_araligi_s: Bekleyen satırların yazıcıya verildiği iki an arası en az süre
                [s].
            fsync: True ise yazıcı her bloktan sonra ``os.fsync`` yapar (güç kesintisine
                karşı).

        Raises:
            FileExistsError: Dosya zaten varsa.
            OSError: Dosya açılamazsa.
            ValueError: ``flush_araligi_s`` sonlu ve pozitif değilse.
        """
        if not math.isfinite(flush_araligi_s) or flush_araligi_s <= 0:
            raise ValueError(f"flush_araligi_s pozitif olmalı, verilen: {flush_araligi_s!r}")
        self.yol = Path(yol)
        self._saat = saat
        self._duvar_saati = duvar_saati
        self._flush_araligi_s = flush_araligi_s
        self._dosya = self.yol.open("x", encoding="utf-8")
        self._yazici = _DiskYazicisi(self._dosya, fsync)
        self._bekleyen: list[str] = []
        self._son_flush_s = saat()
        self._kare_sayisi = 0
        self._baslik_yazildi = False
        self._bitti = False

    @property
    def kare_sayisi(self) -> int:
        """Şimdiye kadar yazılan ``kare`` satırı sayısı."""
        return self._kare_sayisi

    def __enter__(self) -> Self:
        """``with`` bloğu için kaydın kendisini döndürür."""
        return self

    def __exit__(
        self,
        tip: type[BaseException] | None,
        hata: BaseException | None,
        iz: TracebackType | None,
    ) -> None:
        """Dosyayı kapatır; istisnayı bastırmaz."""
        self.kapat()

    def baslik_yaz(
        self,
        *,
        ayarlar: TespitAyarlari,
        kamera_yapilandirmasi: Mapping[str, object],
        scaler_crop: Sequence[int] | None,
        oturum_klasoru: str | os.PathLike[str] | None,
        commit_sha: str,
        python_surumu: str | None = None,
    ) -> None:
        """İlk satırı (``baslik``) yazar ve diske inmesini bekler.

        Args:
            ayarlar: Etkin ayarlar; tamamı ``ayarlar`` alanına, etkin model ``model``
                alanına yazılır.
            kamera_yapilandirmasi: ``camera_configuration()`` sonucu (gerçek akış boyutları).
                JSON'un bilmediği değerler metne çevrilir.
            scaler_crop: Çalışma anındaki ``ScalerCrop`` (x, y, genişlik, yükseklik)
                [sensör pikseli]; okunamadıysa None.
            oturum_klasoru: Ham kayıt oturum klasörü; kayıt yoksa None.
            commit_sha: :func:`vision_commit_sha` sonucu.
            python_surumu: None ise çalışan Python'un sürümü.
        """
        if self._baslik_yazildi:
            raise RuntimeError("baslik satırı zaten yazıldı")
        self._acik_mi()
        model = ayarlar.model.etkin_model()
        satir = {
            "tur": "baslik",
            "bicim_surumu": BICIM_SURUMU,
            "program_surumu": vision.__version__,
            "vision_commit": commit_sha,
            "python_surumu": python_surumu or platform.python_version(),
            "model": {"ad": model.ad, "yol": str(model.yol), "sha256": model.sha256},
            "ayarlar": ayarlar_sozlugu(ayarlar),
            "kamera": {
                "yapilandirma": dict(kamera_yapilandirmasi),
                "scaler_crop": None if scaler_crop is None else list(scaler_crop),
            },
            "oturum_klasoru": None if oturum_klasoru is None else os.fspath(oturum_klasoru),
            "baslangic_duvar_saati": _duvar_saati_metni(self._duvar_saati()),
        }
        self._bekleyen.append(_json_satiri(satir) + "\n")
        self._baslik_yazildi = True
        self._gonder()
        self._yazici.bekle()

    def kayit_basladi_yaz(self, pts_sifiri_ns: int) -> None:
        """``kayit``/``basladi``: ilk kayıt karesinin mutlak sensör zamanı [ns] (pts sıfırı)."""
        self._olay_yaz("basladi", {"pts_sifiri_ns": _tam_sayi("pts_sifiri_ns", pts_sifiri_ns)})

    def parca_acildi_yaz(self, parca_no: int, dosya: str, ilk_kare_pts_ms: float) -> None:
        """``kayit``/``parca_acildi``: parça numarası, dosya adı ve ilk karesinin pts'i [ms]."""
        if not isinstance(dosya, str) or not dosya:
            raise ValueError(f"dosya parça dosyasının adı olmalı, verilen: {dosya!r}")
        self._olay_yaz(
            "parca_acildi",
            {
                "parca_no": _tam_sayi("parca_no", parca_no),
                "dosya": dosya,
                "ilk_kare_pts_ms": _ms("ilk_kare_pts_ms", ilk_kare_pts_ms),
            },
        )

    def kayit_durdu_yaz(self, sebep: str) -> None:
        """``kayit``/``durdu``: ham kayıt durdu (ör. disk eşiği); tespit sürer."""
        self._olay_yaz("durdu", {"sebep": str(sebep)})

    def kare_yaz(
        self,
        sensor_ts_ns: int,
        sureler_ms: Mapping[str, float],
        insanlar: Sequence[Kutu],
    ) -> int:
        """İşlenen bir karenin ``kare`` satırını yazar; flush saniyede birdir.

        Args:
            sensor_ts_ns: Karenin libcamera ``SensorTimestamp``'i [ns].
            sureler_ms: Tam olarak ``ASAMALAR``'daki dört aşamanın süresi [ms].
            insanlar: Ana akış pikseli cinsinden kutular (boş olabilir; satır yine yazılır).

        Returns:
            Bu karenin ``kare_no``'su (1'den başlar).

        Raises:
            ValueError: ``sensor_ts_ns`` ya da ``sureler_ms`` geçersizse (satır yazılmaz).
            RuntimeError: ``baslik``'tan önce ya da ``bitis``'ten sonra çağrılırsa.
        """
        self._sira_kontrol()
        satir = {
            "tur": "kare",
            "kare_no": self._kare_sayisi + 1,
            "sensor_ts_ns": _tam_sayi("sensor_ts_ns", sensor_ts_ns),
            "duvar_saati": _duvar_saati_metni(self._duvar_saati()),
            "sureler_ms": _sureler(sureler_ms),
            "insanlar": [_kutu_sozlugu(kutu) for kutu in insanlar],
        }
        self._bekleyen.append(_json_satiri(satir) + "\n")
        self._kare_sayisi += 1
        self.zamani_geldiyse_flush()
        return self._kare_sayisi

    def bitis_yaz(self, sebep: str) -> None:
        """Son satırı (``bitis``: sebep, kare sayısı) yazar ve diske inmesini bekler."""
        self._sira_kontrol()
        satir = {
            "tur": "bitis",
            "duvar_saati": _duvar_saati_metni(self._duvar_saati()),
            "sebep": str(sebep),
            "kare_sayisi": self._kare_sayisi,
        }
        self._bekleyen.append(_json_satiri(satir) + "\n")
        self._bitti = True
        self._gonder()
        self._yazici.bekle()

    def zamani_geldiyse_flush(self) -> None:
        """Son flush'tan bu yana ``flush_araligi_s`` geçtiyse bekleyen satırları yazıcıya verir
        (beklemez).

        ``kare_yaz`` bunu kendisi çağırır; ana döngü kare gelmediği turlarda da çağırabilir.

        Raises:
            OSError: Yazıcı iş parçacığında önceki bir yazma başarısız olduysa.
        """
        if not self._dosya.closed and self._saat() - self._son_flush_s >= self._flush_araligi_s:
            self._gonder()

    def gonderilenleri_bekle(self) -> None:
        """Yazıcıya verilmiş satırlar diske inene kadar bekler; henüz verilmemiş (flush
        zamanı gelmemiş) satırları göndermez.

        Raises:
            OSError: Yazıcı iş parçacığında bir yazma başarısız olduysa.
        """
        self._yazici.bekle()

    def kapat(self) -> None:
        """Bekleyen satırları yazar ve dosyayı kapatır; ikinci çağrı bir şey yapmaz.

        Raises:
            OSError: Yazıcı iş parçacığında bir yazma başarısız olduysa (dosya yine kapanır).
        """
        if self._dosya.closed:
            return
        try:
            self._gonder()
            self._yazici.bekle()
        finally:
            self._yazici.kapat()
            self._dosya.close()

    def _olay_yaz(self, olay: str, alanlar: Mapping[str, object]) -> None:
        """``kayit`` olay satırını bekleyen satırlarla birlikte hemen yazıcıya verir (seyrek
        ve önemli); diske inmesi beklenmez."""
        self._sira_kontrol()
        satir = {
            "tur": "kayit",
            "olay": olay,
            "duvar_saati": _duvar_saati_metni(self._duvar_saati()),
            **alanlar,
        }
        self._bekleyen.append(_json_satiri(satir) + "\n")
        self._gonder()

    def _acik_mi(self) -> None:
        """Dosya kapatıldıysa RuntimeError verir."""
        if self._dosya.closed:
            raise RuntimeError(f"tespit kaydı kapatıldı: {self.yol}")

    def _sira_kontrol(self) -> None:
        """``baslik``'tan önce ve ``bitis``'ten sonra satır yazılmasını engeller."""
        self._acik_mi()
        if not self._baslik_yazildi:
            raise RuntimeError("önce baslik satırı yazılmalı")
        if self._bitti:
            raise RuntimeError("bitis satırından sonra satır yazılamaz")

    def _gonder(self) -> None:
        """Bekleyen satırları tek blok olarak yazıcıya verir (beklemez)."""
        if self._bekleyen:
            metin = "".join(self._bekleyen)
            self._bekleyen.clear()
            self._yazici.gonder(metin)
        self._son_flush_s = self._saat()


def tespit_kaydi_ac(
    klasor: str | os.PathLike[str],
    oturum_adi: str,
    *,
    saat: Callable[[], float] = time.monotonic,
    duvar_saati: Callable[[], datetime] = _yerel_simdi,
    flush_araligi_s: float = VARSAYILAN_FLUSH_ARALIGI_S,
    fsync: bool = True,
) -> TespitKaydi:
    """Klasörü gerekirse oluşturur ve ``<klasor>/<oturum_adi>.jsonl``'i yeni dosya olarak açar.

    Args:
        klasor: Tespit klasörü (``ayarlar.tespit.jsonl_klasoru``).
        oturum_adi: Ham kayıt oturum klasörünün adı (``oturum_NNNN_<YYYYmmdd_HHMMSS>``).
        saat, duvar_saati, flush_araligi_s, fsync: :class:`TespitKaydi` ile aynı.

    Raises:
        ValueError: Oturum adı geçersizse.
        FileExistsError: Bu oturumun kaydı zaten varsa (üstüne yazılmaz).
        OSError: Klasör oluşturulamazsa ya da dosya açılamazsa.
    """
    yol = jsonl_yolu(klasor, oturum_adi)
    yol.parent.mkdir(parents=True, exist_ok=True)
    return TespitKaydi(
        yol,
        saat=saat,
        duvar_saati=duvar_saati,
        flush_araligi_s=flush_araligi_s,
        fsync=fsync,
    )


@dataclass(frozen=True)
class KareOlcumu:
    """Özet için bir işlenen karenin ölçümü.

    Attributes:
        zaman_s: Karenin işlendiği monotonik zaman [s].
        kisi_sayisi: Karedeki insan sayısı.
        sureler_ms: Aşama adı -> süre [ms]; ``ASAMALAR`` dışında aşama da olabilir
            (ör. ``overlay``).
    """

    zaman_s: float
    kisi_sayisi: int
    sureler_ms: Mapping[str, float]


@dataclass(frozen=True)
class AsamaIstatistigi:
    """Bir aşamanın penceredeki gecikmesi.

    Attributes:
        medyan: Medyan [ms].
        p95: 95. yüzdelik [ms] (NumPy doğrusal ara değer).
    """

    medyan: float
    p95: float


@dataclass(frozen=True)
class Ozet:
    """Son ``pencere_s`` saniyenin özeti.

    Attributes:
        pencere_s: Pencere uzunluğu [s].
        kare_sayisi: Penceredeki işlenen kare sayısı.
        fps: İşlenen kare hızı [kare/s] = ``kare_sayisi / pencere_s``.
        kisi_son: Penceredeki son karenin insan sayısı (kare yoksa 0).
        kisi_en_cok: Penceredeki en çok insan sayısı (kare yoksa 0).
        gecikmeler_ms: Aşama adı -> medyan/p95, ilk görülme sırasıyla.
    """

    pencere_s: float
    kare_sayisi: int
    fps: float
    kisi_son: int
    kisi_en_cok: int
    gecikmeler_ms: dict[str, AsamaIstatistigi]


def ozet_hesapla(
    olcumler: Iterable[KareOlcumu],
    simdi_s: float,
    pencere_s: float = VARSAYILAN_OZET_PENCERESI_S,
) -> Ozet:
    """``(simdi_s − pencere_s, simdi_s]`` aralığındaki karelerden özeti hesaplar (saf).

    Args:
        olcumler: Zaman sırasıyla kare ölçümleri; pencere dışındakiler yok sayılır.
        simdi_s: Özetin zamanı [s] (ölçümlerle aynı monotonik saat).
        pencere_s: Pencere uzunluğu [s].

    Returns:
        FPS, kişi sayısı (son ve en çok) ve aşama başına medyan/p95 gecikme.

    Raises:
        ValueError: ``pencere_s`` sonlu ve pozitif değilse.
    """
    if not math.isfinite(pencere_s) or pencere_s <= 0:
        raise ValueError(f"pencere_s pozitif olmalı, verilen: {pencere_s!r}")
    alt_sinir = simdi_s - pencere_s
    penceredekiler = [o for o in olcumler if alt_sinir < o.zaman_s <= simdi_s]
    sureler: dict[str, list[float]] = {}
    for olcum in penceredekiler:
        for asama, sure in olcum.sureler_ms.items():
            sureler.setdefault(asama, []).append(sure)
    kisiler = [olcum.kisi_sayisi for olcum in penceredekiler]
    return Ozet(
        pencere_s=pencere_s,
        kare_sayisi=len(penceredekiler),
        fps=len(penceredekiler) / pencere_s,
        kisi_son=kisiler[-1] if kisiler else 0,
        kisi_en_cok=max(kisiler, default=0),
        gecikmeler_ms={
            asama: AsamaIstatistigi(
                medyan=float(np.median(degerler)), p95=float(np.percentile(degerler, 95))
            )
            for asama, degerler in sureler.items()
        },
    )


def ozet_metni(ozet: Ozet) -> str:
    """Özetin tek satırlık log metni.

    Örnek: ``fps=29.8 kare=30 kisi=1 (en çok 2) | medyan/p95 ms: kare_alma=1.2/3.4 ...``
    """
    if ozet.gecikmeler_ms:
        gecikmeler = " ".join(
            f"{asama}={ist.medyan:.1f}/{ist.p95:.1f}" for asama, ist in ozet.gecikmeler_ms.items()
        )
    else:
        gecikmeler = "-"
    return (
        f"fps={ozet.fps:.1f} kare={ozet.kare_sayisi} "
        f"kisi={ozet.kisi_son} (en çok {ozet.kisi_en_cok}) | medyan/p95 ms: {gecikmeler}"
    )


class SaniyelikOzet:
    """Kare ölçümlerini toplar ve her ``pencere_s`` saniyede bir özet verir.

    Yalnızca son pencerenin ölçümlerini tutar; bellek kare hızıyla sınırlıdır. Ana döngü her
    karede ``ekle`` ve ``hazirsa_ozet`` çağırır, dönen özeti ``logging`` ile yazar.
    """

    def __init__(self, baslangic_s: float, pencere_s: float = VARSAYILAN_OZET_PENCERESI_S) -> None:
        """Boş bir toplayıcı kurar.

        Args:
            baslangic_s: İlk özetin zamanlaması için başlangıç zamanı [s] (monotonik).
            pencere_s: Özet aralığı ve pencere uzunluğu [s].
        """
        if not math.isfinite(pencere_s) or pencere_s <= 0:
            raise ValueError(f"pencere_s pozitif olmalı, verilen: {pencere_s!r}")
        self._pencere_s = pencere_s
        self._son_ozet_s = baslangic_s
        self._olcumler: deque[KareOlcumu] = deque()

    def ekle(self, olcum: KareOlcumu) -> None:
        """Bir kare ölçümü ekler; pencereden çıkmış eski ölçümleri atar."""
        self._olcumler.append(olcum)
        self._eskileri_at(olcum.zaman_s)

    def hazirsa_ozet(self, simdi_s: float) -> Ozet | None:
        """Son özetten bu yana ``pencere_s`` geçtiyse son pencerenin özetini döndürür."""
        if simdi_s - self._son_ozet_s < self._pencere_s:
            return None
        self._son_ozet_s = simdi_s
        self._eskileri_at(simdi_s)
        return ozet_hesapla(self._olcumler, simdi_s, self._pencere_s)

    def _eskileri_at(self, simdi_s: float) -> None:
        """``simdi_s − pencere_s`` ve öncesindeki ölçümleri atar."""
        alt_sinir = simdi_s - self._pencere_s
        while self._olcumler and self._olcumler[0].zaman_s <= alt_sinir:
            self._olcumler.popleft()
