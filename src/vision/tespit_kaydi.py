"""İnsan tespiti kaydı (JSON Lines) ve saniyelik özet.

**Bu biçim deneme biçimidir, ICD değildir (yol haritası madde 5).** Alan adları, "kişi yok"
ve "dönüşüm sonuç vermedi" gösterimi ve zaman damgası seçimi ortak spec yazılınca
değişebilir; PX4 ile zaman eşleşmesi yapılmaz. Okuyan araçlar ``baslik`` satırındaki
``bicim_surumu`` alanına bakmalıdır. Sürüm 2 (m10, gövde FRD dönüşümü) sürüm 1'e şunları
ekler: başlıkta ``donusum`` bloğu ve ``kamera.scaler_crop_maximum``; kare satırında
``sureler_ms.donusum``, ``tespit_frd_ms``, ``sensorden_frd_ms`` ve ``secilen``. Sürüm 1'deki
alanlar aynı kalır.

Dosya ``<tespit klasörü>/<oturum_adı>.jsonl``'dir; oturum adı ham kayıt klasörünün adıyla
aynıdır (``oturum_NNNN_<YYYYmmdd_HHMMSS>``), iki kayıt adla eşleşir. Her satır tek satırlık
bir JSON nesnesidir; türü ``tur`` alanındadır. Alanlar aşağıdaki sırayla yazılır:

- ``baslik`` (ilk satır, bir kez): ``bicim_surumu``, ``program_surumu``, ``vision_commit``
  (bulunamazsa ``"bilinmiyor"``), ``python_surumu``, ``model`` (``ad``, ``yol``,
  ``sha256``), ``ayarlar`` (etkin ayarların tamamı), ``kamera`` (``yapilandirma``,
  ``scaler_crop``, ``scaler_crop_maximum``; okunamayan ``null``), ``donusum``,
  ``oturum_klasoru`` (kayıt yoksa ``null``), ``baslangic_duvar_saati``.
- ``donusum`` bloğu (``vision.tespit_donusumu.baslik_bilgisi``; değerler yuvarlanmaz):
  çözülmüş ``kamera_profili``, ``profil_sha256``, ``profil_boyutu`` ve ``ana_boyut``
  ([genişlik, yükseklik] [piksel]), ``olcek`` {x, y}, ana akışa ölçeklenmiş ``ic``
  {genislik, yukseklik, fx, fy, cx, cy [piksel], distorsiyon}, ``montaj`` {roll, pitch, yaw
  [rad], oteleme [m]}, ``kamera_egimi_der`` [derece], ``ic_yer_tutucu``,
  ``montaj_yer_tutucu``, ``secim_kurali``.
- ``kayit``: ham kayıt olayları, ``olay`` alanıyla:
  ``basladi`` (``pts_sifiri_ns``: ilk kayıt karesinin mutlak sensör zamanı [ns]),
  ``parca_acildi`` (``parca_no``, ``dosya``, ``ilk_kare_pts_ms``),
  ``durdu`` (``sebep``). Hepsinde ``duvar_saati`` vardır.
- ``kare`` (işlenen her kare): ``kare_no`` (1'den başlar), ``sensor_ts_ns`` (libcamera
  ``SensorTimestamp`` [ns]), ``duvar_saati``, ``sureler_ms`` (``kare_alma``, ``on_isleme``,
  ``cikarim``, ``son_isleme``, ``donusum`` [ms], 3 ondalık), ``tespit_frd_ms`` ve
  ``sensorden_frd_ms`` ([ms], 3 ondalık ya da ``null``), ``insanlar``
  (``[{x1, y1, x2, y2, cx, cy, conf}]``; piksel 1, conf 3 ondalık; boşsa ``[]``),
  ``secilen`` (``{sira, govde: [x, y, z], aci_der: {azimut, yukselis}}`` ya da ``null``;
  ``govde`` 6, açılar [derece] 3 ondalık).
- ``bitis`` (son satır): ``duvar_saati``, ``sebep``, ``kare_sayisi``.

``secilen`` seçilen kişinin gövde FRD birim görüş doğrultusu ve açılarıdır; ``sira`` kişinin
``insanlar`` listesindeki indeksidir. ICD'deki hedef vektörü değildir ve seçim kuralı
geçicidir (en yüksek conf, madde 11'de tartışılacak). Frame'ler ve piksel kuralı varsayımdır
(ortak spec madde 3); açılar gövdeye göredir, yere göre değil. ``secilen``, ``tespit_frd_ms`` ve
``sensorden_frd_ms`` birlikte doludur (FRD üretildi) ya da birlikte ``null``'dır. "Kişi yok"
(``insanlar`` boş) ile "dönüşüm sonuç vermedi" (``insanlar`` dolu, ``secilen`` ``null``)
``insanlar``'ın boş olup olmadığından ayırt edilir; bunun için ayrı alan yoktur ve "hedef yok"
için ICD karşılığı tanımlanmaz. ``tespit_frd_ms`` letterbox başından FRD hazır olana kadar
geçen süredir. ``sensorden_frd_ms``, FRD hazır olduğu anda okunan monotonik saatle
``sensor_ts_ns`` arasındaki farktır; iki saatin aynı olduğu varsayımı bozulursa negatif
olabilir ve olduğu gibi yazılır.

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

Saf modüldür (dosya yazıcısı dışında): yalnızca standart kütüphane ve NumPy kullanır; seçilen
kişinin tipi donanımsız ``vision.tespit_donusumu``'ndan gelir. Saatler enjekte edilebilir.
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
from vision.tespit_donusumu import SecilenKisi
from vision.yolo_nms import Kutu

_logger = logging.getLogger(__name__)

# baslik satırına yazılır; satır biçimi değişirse artar (deneme biçimi, ICD değil).
BICIM_SURUMU: int = 2
COMMIT_BILINMIYOR: str = "bilinmiyor"
# kare satırındaki sureler_ms anahtarları, yazılma sırasıyla.
ASAMALAR: tuple[str, ...] = ("kare_alma", "on_isleme", "cikarim", "son_isleme", "donusum")
# Saniyelik özette gecikmelerin sırası: aşamalar, sonra FRD gecikmeleri (yalnızca FRD üretilen
# karelerin ölçümünde bulunur); diğerleri (ör. overlay) ilk görülme sırasıyla sona eklenir.
# Sabit sıra, pencerenin ilk karesinde FRD olmasa da satırın düzenini korur.
_OZET_SIRASI: tuple[str, ...] = (*ASAMALAR, "tespit_frd", "sensorden_frd")
VARSAYILAN_FLUSH_ARALIGI_S: float = 1.0  # [s]
VARSAYILAN_OZET_PENCERESI_S: float = 1.0  # [s]
_GIT_ZAMAN_ASIMI_S: float = 5.0  # [s]
_COMMIT_DESENI = re.compile(r"[0-9a-f]{40}(?:[0-9a-f]{24})?")
_PIKSEL_ONDALIK: int = 1
_CONF_ONDALIK: int = 3
_MS_ONDALIK: int = 3
# secilen: birim vektör bileşeni 6 ondalık (~1e-6 rad), açılar [derece] 3 ondalık.
_GOVDE_ONDALIK: int = 6
_ACI_ONDALIK: int = 3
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


def _yuvarla(deger: float, ondalik: int) -> float:
    """``ondalik`` basamağa yuvarlar; −0.0'ı 0.0 yazar (JSONL'de işaret gibi görünmesin)."""
    return round(float(deger), ondalik) + 0.0


def _ms(alan: str, deger: object, *, negatif_olabilir: bool = False) -> float:
    """Sonlu bir süreyi [ms] doğrular ve 3 ondalığa yuvarlar.

    Negatif değer yalnızca ``negatif_olabilir`` ise kabul edilir (iki ayrı saatin farkı).
    """
    if isinstance(deger, bool) or not isinstance(deger, Real) or not math.isfinite(deger):
        raise ValueError(f"{alan} sonlu bir süre [ms] olmalı: {deger!r}")
    if deger < 0 and not negatif_olabilir:
        raise ValueError(f"{alan} sonlu ve negatif olmayan bir süre [ms] olmalı: {deger!r}")
    return _yuvarla(deger, _MS_ONDALIK)


def _sureler(sureler_ms: Mapping[str, float]) -> dict[str, float]:
    """``sureler_ms``'in tam olarak ``ASAMALAR``'daki beş aşamayı içerdiğini doğrular, o
    sırayla."""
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


def _secilen_sozlugu(secilen: SecilenKisi) -> dict[str, object]:
    """Seçilen kişiyi JSONL'e yuvarlanmış yazar: ``govde`` 6, açılar 3 ondalık."""
    return {
        "sira": secilen.sira,
        "govde": [_yuvarla(eksen, _GOVDE_ONDALIK) for eksen in secilen.govde],
        "aci_der": {
            "azimut": _yuvarla(secilen.azimut_der, _ACI_ONDALIK),
            "yukselis": _yuvarla(secilen.yukselis_der, _ACI_ONDALIK),
        },
    }


def _frd_alanlari(
    insanlar: Sequence[Kutu],
    tespit_frd_ms: float | None,
    sensorden_frd_ms: float | None,
    secilen: SecilenKisi | None,
) -> dict[str, object]:
    """Kare satırının FRD alanlarını doğrular ve yuvarlar (``tespit_frd_ms``,
    ``sensorden_frd_ms``, ``secilen``).

    Üçü birlikte doludur (FRD üretildi) ya da birlikte None'dır. ``sensorden_frd_ms`` iki ayrı
    saatin farkı olduğu için negatif olabilir; reddedilmez.
    """
    if secilen is not None and not isinstance(secilen, SecilenKisi):
        raise ValueError(f"secilen SecilenKisi ya da None olmalı, verilen: {secilen!r}")
    frd_var = secilen is not None
    if (tespit_frd_ms is not None) != frd_var or (sensorden_frd_ms is not None) != frd_var:
        raise ValueError(
            "secilen, tespit_frd_ms ve sensorden_frd_ms birlikte dolu (FRD üretildi) ya da "
            f"birlikte None olmalı, verilen: secilen {'dolu' if frd_var else 'None'}, "
            f"tespit_frd_ms {tespit_frd_ms!r}, sensorden_frd_ms {sensorden_frd_ms!r}"
        )
    if secilen is None or tespit_frd_ms is None or sensorden_frd_ms is None:
        return {"tespit_frd_ms": None, "sensorden_frd_ms": None, "secilen": None}
    if secilen.sira >= len(insanlar):
        raise ValueError(
            f"secilen.sira insanlar listesinin indeksi olmalı (0..{len(insanlar) - 1}), "
            f"verilen: {secilen.sira}"
        )
    return {
        "tespit_frd_ms": _ms("tespit_frd_ms", tespit_frd_ms),
        "sensorden_frd_ms": _ms("sensorden_frd_ms", sensorden_frd_ms, negatif_olabilir=True),
        "secilen": _secilen_sozlugu(secilen),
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
        scaler_crop_maximum: Sequence[int] | None,
        donusum: Mapping[str, object],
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
            scaler_crop_maximum: Tam görüş alanı ``ScalerCropMaximum`` (aynı biçim);
                okunamadıysa None.
            donusum: ``donusum`` bloğu (``vision.tespit_donusumu.baslik_bilgisi`` sonucu);
                olduğu gibi, yuvarlanmadan yazılır.
            oturum_klasoru: Ham kayıt oturum klasörü; kayıt yoksa None.
            commit_sha: :func:`vision_commit_sha` sonucu.
            python_surumu: None ise çalışan Python'un sürümü.

        Raises:
            ValueError: ``donusum`` bir eşleme (sözlük) değilse.
        """
        if self._baslik_yazildi:
            raise RuntimeError("baslik satırı zaten yazıldı")
        self._acik_mi()
        if not isinstance(donusum, Mapping):
            raise ValueError(f"donusum bir sözlük olmalı, verilen: {donusum!r}")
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
                "scaler_crop_maximum": (
                    None if scaler_crop_maximum is None else list(scaler_crop_maximum)
                ),
            },
            "donusum": dict(donusum),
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
        *,
        tespit_frd_ms: float | None,
        sensorden_frd_ms: float | None,
        secilen: SecilenKisi | None,
    ) -> int:
        """İşlenen bir karenin ``kare`` satırını yazar; flush saniyede birdir.

        FRD üretilmeyen karede (kişi yok ya da dönüşüm sonuç vermedi) ``tespit_frd_ms``,
        ``sensorden_frd_ms`` ve ``secilen`` None verilir ve ``null`` yazılır.

        Args:
            sensor_ts_ns: Karenin libcamera ``SensorTimestamp``'i [ns].
            sureler_ms: Tam olarak ``ASAMALAR``'daki beş aşamanın süresi [ms].
            insanlar: Ana akış pikseli cinsinden kutular (boş olabilir; satır yine yazılır).
            tespit_frd_ms: Letterbox başından FRD hazır olana kadar geçen süre [ms],
                negatif olmayan; FRD yoksa None.
            sensorden_frd_ms: FRD hazır olduğu andaki monotonik saat − ``sensor_ts_ns`` [ms];
                negatif olabilir (saat varsayımı bozulursa), olduğu gibi yazılır. FRD yoksa
                None.
            secilen: Seçilen kişinin gövde FRD doğrultusu ve açıları; ``sira``
                ``insanlar``'ın indeksidir. FRD yoksa None.

        Returns:
            Bu karenin ``kare_no``'su (1'den başlar).

        Raises:
            ValueError: Bir alan geçersizse, FRD süreleri ile ``secilen`` birlikte dolu ya da
                birlikte None değilse ya da ``secilen.sira`` ``insanlar``'ın dışındaysa (satır
                yazılmaz).
            RuntimeError: ``baslik``'tan önce ya da ``bitis``'ten sonra çağrılırsa.
        """
        self._sira_kontrol()
        frd = _frd_alanlari(insanlar, tespit_frd_ms, sensorden_frd_ms, secilen)
        satir = {
            "tur": "kare",
            "kare_no": self._kare_sayisi + 1,
            "sensor_ts_ns": _tam_sayi("sensor_ts_ns", sensor_ts_ns),
            "duvar_saati": _duvar_saati_metni(self._duvar_saati()),
            "sureler_ms": _sureler(sureler_ms),
            "tespit_frd_ms": frd["tespit_frd_ms"],
            "sensorden_frd_ms": frd["sensorden_frd_ms"],
            "insanlar": [_kutu_sozlugu(kutu) for kutu in insanlar],
            "secilen": frd["secilen"],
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
            (ör. ``overlay``). FRD gecikmeleri (``tespit_frd``, ``sensorden_frd``) yalnızca FRD
            üretilen karede konur: özetteki medyanları böylece yalnızca FRD'li karelerden
            hesaplanır.
        frd_uretildi: Bu karede gövde FRD doğrultusu üretildiyse (seçilen kişi var) True.
        donusum_hatasi: Kişi vardı ama dönüşüm sonuç vermediyse True.
    """

    zaman_s: float
    kisi_sayisi: int
    sureler_ms: Mapping[str, float]
    frd_uretildi: bool
    donusum_hatasi: bool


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
        frd_sayisi: Penceredeki FRD üretilen kare sayısı.
        donusum_hata_sayisi: Penceredeki dönüşümün sonuç vermediği kare sayısı.
        gecikmeler_ms: Aşama adı -> medyan/p95; önce ``ASAMALAR``, sonra ``tespit_frd`` ve
            ``sensorden_frd``, sonra diğerleri ilk görülme sırasıyla. Her aşama yalnızca
            bulunduğu karelerden hesaplanır.
    """

    pencere_s: float
    kare_sayisi: int
    fps: float
    kisi_son: int
    kisi_en_cok: int
    frd_sayisi: int
    donusum_hata_sayisi: int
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
        FPS, kişi sayısı (son ve en çok), FRD ve dönüşüm hatası sayıları ve aşama başına
        medyan/p95 gecikme.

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
    sira = [asama for asama in _OZET_SIRASI if asama in sureler]
    sira += [asama for asama in sureler if asama not in _OZET_SIRASI]
    kisiler = [olcum.kisi_sayisi for olcum in penceredekiler]
    return Ozet(
        pencere_s=pencere_s,
        kare_sayisi=len(penceredekiler),
        fps=len(penceredekiler) / pencere_s,
        kisi_son=kisiler[-1] if kisiler else 0,
        kisi_en_cok=max(kisiler, default=0),
        frd_sayisi=sum(olcum.frd_uretildi for olcum in penceredekiler),
        donusum_hata_sayisi=sum(olcum.donusum_hatasi for olcum in penceredekiler),
        gecikmeler_ms={
            asama: AsamaIstatistigi(
                medyan=float(np.median(sureler[asama])),
                p95=float(np.percentile(sureler[asama], 95)),
            )
            for asama in sira
        },
    )


def ozet_metni(ozet: Ozet) -> str:
    """Özetin tek satırlık log metni.

    Örnek: ``fps=29.8 kare=30 kisi=1 (en çok 2) frd=28 donusum_hata=0 | medyan/p95 ms:
    kare_alma=1.2/3.4 ... donusum=0.1/0.1 tespit_frd=25.3/27.9 sensorden_frd=61.0/66.2 ...``
    (``frd``: FRD üretilen kare sayısı, ``donusum_hata``: dönüşümün sonuç vermediği kare
    sayısı; FRD gecikmeleri yalnızca FRD'li karelerden).
    """
    if ozet.gecikmeler_ms:
        gecikmeler = " ".join(
            f"{asama}={ist.medyan:.1f}/{ist.p95:.1f}" for asama, ist in ozet.gecikmeler_ms.items()
        )
    else:
        gecikmeler = "-"
    return (
        f"fps={ozet.fps:.1f} kare={ozet.kare_sayisi} "
        f"kisi={ozet.kisi_son} (en çok {ozet.kisi_en_cok}) "
        f"frd={ozet.frd_sayisi} donusum_hata={ozet.donusum_hata_sayisi} | "
        f"medyan/p95 ms: {gecikmeler}"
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
