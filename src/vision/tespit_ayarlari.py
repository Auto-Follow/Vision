"""İnsan tespiti ayarları: YAML yükleme, komut satırı override'ı ve HEF sha256 doğrulaması.

Ayarlar repodaki bir YAML dosyasından (``config/tespit/pi.yaml``) ``yaml.safe_load`` ile
okunur ve frozen dataclass'lara doldurulur. Şema dataclass alanlarının kendisidir: bütün
anahtarlar zorunludur, bilinmeyen anahtar reddedilir, ``~`` ev klasörüne genişletilir.
Hatalı her alan, adını söyleyen bir ``ValueError`` üretir (ör. ``tespit.esik``).

Komut satırında her anahtar ``--ayarla bolum.anahtar=deger`` ile, sık kullanılanlar kısa
bayraklarla (``--model``, ``--hef``, ``--sha256``, ``--esik``, ``--ekran``,
``--kayit/--kayitsiz``) değiştirilir. Değişiklikler YAML'den okunan sözlüğe uygulanır ve
dosyayla aynı doğrulamadan geçer; argparse'ta her ayar için ayrı tanım yoktur.

``donusum`` bölümü tespit çıktısının gövde FRD görüş doğrultusuna dönüşümünü (m10) ayarlar:
kamera profili ve montaj eğimi. Göreli ``donusum.kamera_profili`` için tek bir yol kuralı
vardır: YAML'de de ``--ayarla`` ile verildiğinde de ayar dosyasının bulunduğu klasöre göre
çözülür. ``ayarlari_yukle`` bunu değişiklikler uygulandıktan sonra tek yerde yapar; dataclass'ta
mutlak ve normalize edilmiş yol durur. Diğer yollar (HEF, JSONL, kayıt kökü) yalnızca ``~``
genişletilerek tutulur.

Ana program ``ValueError``'ı çıkış kodu 2'ye (ayar/argüman), ``HefHatasi``'nı çıkış kodu
3'e (HEF yok ya da sha256 tutmuyor) eşler.

Model seçimi (Hailo Model Zoo v2.18.0 yolov8s/yolov8n) geçici/denemedir, madde 7 kararı
değildir. Modül yalnızca standart kütüphane ve PyYAML kullanır; yollar argümanla gelir.
"""

import argparse
import copy
import hashlib
import logging
import math
import os
import re
import shlex
import types
import typing
from collections.abc import Mapping, Sequence
from dataclasses import dataclass, fields, is_dataclass, replace
from numbers import Integral, Real
from pathlib import Path

import yaml

_logger = logging.getLogger(__name__)

EKRAN_MODLARI: tuple[str, ...] = ("otomatik", "acik", "kapali")
SHA256_DESENI = re.compile(r"[0-9a-f]{64}")
# HEF dosyası onlarca MB'tır; tamamı belleğe alınmadan 1 MiB'lık parçalarla okunur.
VARSAYILAN_PARCA_BOYUTU: int = 1 << 20  # [bayt]
# COCO 80 sınıf (indeks 0..79); HEF'in NMS çıktısı sınıf başına bir liste verir.
COCO_SINIF_SAYISI: int = 80

# Kısa bayrak (argparse hedefi) -> değiştirdiği ayar anahtarı.
_KISA_BAYRAKLAR: tuple[tuple[str, str], ...] = (
    ("model", "model.secili"),
    ("hef", "model.hef"),
    ("sha256", "model.sha256"),
    ("esik", "tespit.esik"),
    ("ekran", "ekran.mod"),
    ("kayit", "kayit.etkin"),
)
# Seçimlik metin/yol alanlarında "değer yok" anlamına gelen komut satırı değerleri.
_BOS_DEGERLER: frozenset[str] = frozenset({"", "null"})


def _sinir_metni(deger: float) -> str:
    """Sınır değerini mesajda kısa yazar (0.0 -> "0")."""
    return f"{deger:g}"


def _tam_sayi(alan: str, deger: object, en_az: int | None = None, en_cok: int | None = None) -> int:
    """Tam sayıyı (bool hariç) sınırlarıyla doğrular; değilse alan adıyla ValueError verir."""
    if isinstance(deger, bool) or not isinstance(deger, Integral):
        raise ValueError(f"{alan} tam sayı olmalı, verilen: {deger!r}")
    sonuc = int(deger)
    _sinirlari_dogrula(alan, sonuc, en_az, en_cok)
    return sonuc


def _sayi(
    alan: str,
    deger: object,
    en_az: float | None = None,
    en_cok: float | None = None,
    pozitif: bool = False,
) -> float:
    """Sonlu bir gerçek sayıyı (bool hariç) float'a çevirir ve sınırlarını doğrular."""
    if isinstance(deger, bool) or not isinstance(deger, Real):
        raise ValueError(f"{alan} sayı olmalı, verilen: {deger!r}")
    sonuc = float(deger)
    if not math.isfinite(sonuc):
        raise ValueError(f"{alan} sonlu olmalı, verilen: {deger!r}")
    if pozitif and sonuc <= 0.0:
        raise ValueError(f"{alan} sıfırdan büyük olmalı, verilen: {deger!r}")
    _sinirlari_dogrula(alan, sonuc, en_az, en_cok)
    return sonuc


def _sinirlari_dogrula(alan: str, deger: float, en_az: float | None, en_cok: float | None) -> None:
    """Değer [en_az, en_cok] aralığında değilse ValueError verir (None: sınır yok)."""
    if en_az is not None and en_cok is not None:
        if not en_az <= deger <= en_cok:
            raise ValueError(
                f"{alan} {_sinir_metni(en_az)} ile {_sinir_metni(en_cok)} arasında olmalı, "
                f"verilen: {deger!r}"
            )
    elif en_az is not None and deger < en_az:
        raise ValueError(f"{alan} en az {_sinir_metni(en_az)} olmalı, verilen: {deger!r}")
    elif en_cok is not None and deger > en_cok:
        raise ValueError(f"{alan} en çok {_sinir_metni(en_cok)} olmalı, verilen: {deger!r}")


def _bool(alan: str, deger: object) -> bool:
    """YAML true/false değerini doğrular; 0/1 veya metin kabul edilmez."""
    if not isinstance(deger, bool):
        raise ValueError(f"{alan} true veya false olmalı, verilen: {deger!r}")
    return deger


def _metin(alan: str, deger: object) -> str:
    """Boş olmayan bir metni doğrular."""
    if not isinstance(deger, str) or not deger.strip():
        raise ValueError(f"{alan} boş olmayan bir metin olmalı, verilen: {deger!r}")
    return deger


def _yol(alan: str, deger: object) -> Path:
    """Boş olmayan bir yolu ``Path``'e çevirir ve ``~``'yi genişletir."""
    if isinstance(deger, os.PathLike):
        deger = os.fspath(deger)
    return Path(_metin(alan, deger)).expanduser()


def _sha256(alan: str, deger: object) -> str:
    """64 haneli onaltılık sha256 değerini doğrular ve küçük harfe çevirir."""
    metin = _metin(alan, deger).strip().lower()
    if not SHA256_DESENI.fullmatch(metin):
        raise ValueError(f"{alan} 64 haneli onaltılık bir sha256 olmalı, verilen: {deger!r}")
    return metin


def _ayarla(nesne: object, alan: str, deger: object) -> None:
    """Frozen dataclass alanına doğrulanmış değeri yazar (yalnızca ``__post_init__`` içinde)."""
    object.__setattr__(nesne, alan, deger)


@dataclass(frozen=True)
class ModelTanimi:
    """Ayardaki bir modelin HEF dosyası, beklenen sha256'sı ve indirme adresi.

    Attributes:
        yol: HEF dosyasının yolu; ``~`` genişletilmiş.
        sha256: Beklenen sha256 (64 haneli, küçük harf onaltılık).
        adres: Model Zoo indirme adresi (``https://``).
    """

    yol: Path
    sha256: str
    adres: str

    def __post_init__(self) -> None:
        """Alanları doğrular; hatalı alanın adını söyleyen ValueError verir."""
        _ayarla(self, "yol", _yol("yol", self.yol))
        _ayarla(self, "sha256", _sha256("sha256", self.sha256))
        adres = _metin("adres", self.adres)
        if not adres.startswith("https://"):
            raise ValueError(f"adres https:// ile başlamalı, verilen: {adres!r}")


@dataclass(frozen=True)
class EtkinModel:
    """Programın yükleyeceği HEF: seçili model ya da ``--hef`` ile verilen dosya.

    Attributes:
        ad: Model adı (listede olmayan dosyada dosya adının gövdesi).
        yol: HEF dosyasının yolu.
        sha256: Beklenen sha256.
        adres: İndirme adresi; dosya ayardaki listede yoksa None.
    """

    ad: str
    yol: Path
    sha256: str
    adres: str | None


@dataclass(frozen=True)
class ModelBolumu:
    """``model`` bölümü: seçili model, model listesi ve isteğe bağlı ``--hef`` dosyası.

    Attributes:
        secili: ``modeller`` içindeki bir ad (varsayılan ``yolov8s``).
        modeller: Ad -> ``ModelTanimi``; salt okunur eşlem.
        hef: None ise seçili modelin dosyası kullanılır. Listedeki bir modelin yoluysa o
            modelin sha256'sı ve adresi kullanılır; listede değilse ``sha256`` zorunludur.
        sha256: ``hef`` için beklenen sha256; yalnızca ``hef`` ile birlikte verilir.
    """

    secili: str
    modeller: Mapping[str, ModelTanimi]
    hef: Path | None
    sha256: str | None

    def __post_init__(self) -> None:
        """Alanları ve ``secili``/``hef``/``sha256`` tutarlılığını doğrular."""
        secili = _metin("secili", self.secili)
        if not isinstance(self.modeller, Mapping) or not self.modeller:
            raise ValueError(f"modeller en az bir model içeren bir eşlem olmalı: {self.modeller!r}")
        for ad, tanim in self.modeller.items():
            if not isinstance(ad, str) or not ad.strip():
                raise ValueError(f"modeller anahtarı model adı (metin) olmalı, verilen: {ad!r}")
            if not isinstance(tanim, ModelTanimi):
                raise ValueError(f"modeller.{ad} ModelTanimi olmalı, verilen: {tanim!r}")
        _ayarla(self, "modeller", types.MappingProxyType(dict(self.modeller)))
        if secili not in self.modeller:
            secenekler = ", ".join(sorted(self.modeller))
            raise ValueError(f"secili {secili!r} modeller içinde yok; seçenekler: {secenekler}")

        hef = None if self.hef is None else _yol("hef", self.hef)
        sha256 = None if self.sha256 is None else _sha256("sha256", self.sha256)
        _ayarla(self, "hef", hef)
        _ayarla(self, "sha256", sha256)
        if sha256 is not None and hef is None:
            raise ValueError("sha256 yalnızca hef ile birlikte verilir (--hef ile --sha256)")
        if hef is not None and sha256 is None and self._listedeki_model(hef) is None:
            raise ValueError(
                f"hef listede olmayan bir dosya ({hef}); beklenen sha256 da verilmeli "
                "(--sha256 ya da --ayarla model.sha256=...)"
            )

    def _listedeki_model(self, hef: Path) -> str | None:
        """``hef`` listedeki bir modelin dosyasıysa o modelin adını döndürür (seçili önce)."""
        hedef = hef.resolve()
        adlar = [self.secili, *(ad for ad in self.modeller if ad != self.secili)]
        for ad in adlar:
            if self.modeller[ad].yol.resolve() == hedef:
                return ad
        return None

    def etkin_model(self) -> EtkinModel:
        """Yüklenecek HEF'i, beklenen sha256'sını ve indirme adresini döndürür."""
        if self.hef is None:
            tanim = self.modeller[self.secili]
            return EtkinModel(self.secili, tanim.yol, tanim.sha256, tanim.adres)
        ad = self._listedeki_model(self.hef)
        if ad is not None:
            tanim = self.modeller[ad]
            return EtkinModel(ad, self.hef, self.sha256 or tanim.sha256, tanim.adres)
        # __post_init__ listede olmayan hef için sha256'yı zorunlu kılar.
        return EtkinModel(self.hef.stem, self.hef, typing.cast(str, self.sha256), None)


@dataclass(frozen=True)
class TespitBolumu:
    """``tespit`` bölümü.

    Attributes:
        sinif: COCO sınıf indeksi [0..79]; 0 = person.
        esik: Skor eşiği [0..1]; HEF içindeki NMS eşiğinin üstüne uygulanır.
        jsonl_klasoru: JSON Lines tespit kaydının klasörü; ``~`` genişletilmiş.
        letterbox_dolgu: Letterbox dolgu piksel değeri [0..255].
    """

    sinif: int
    esik: float
    jsonl_klasoru: Path
    letterbox_dolgu: int

    def __post_init__(self) -> None:
        """Alanları doğrular; hatalı alanın adını söyleyen ValueError verir."""
        _ayarla(self, "sinif", _tam_sayi("sinif", self.sinif, 0, COCO_SINIF_SAYISI - 1))
        _ayarla(self, "esik", _sayi("esik", self.esik, 0.0, 1.0))
        _ayarla(self, "jsonl_klasoru", _yol("jsonl_klasoru", self.jsonl_klasoru))
        _ayarla(self, "letterbox_dolgu", _tam_sayi("letterbox_dolgu", self.letterbox_dolgu, 0, 255))


@dataclass(frozen=True)
class KameraBolumu:
    """``kamera`` bölümü: tek picamera2 örneği, ana ve lores akış.

    Bunlar istenen değerlerdir; program hizalama nedeniyle değişebilecek gerçek boyutları
    ``camera_configuration()``'dan okur.

    Attributes:
        ana_genislik, ana_yukseklik: Ana akış (YUV420; kayıt ve önizleme) [piksel].
        lores_genislik, lores_yukseklik: Lores akış (çıkarım) [piksel]; ana akıştan büyük
            olamaz (picamera2 kısıtı).
        fps: Kare hızı [kare/s]; ``FrameDurationLimits`` = 1e6 / fps [µs].
        sensor_genislik, sensor_yukseklik: Sensör ``output_size`` [piksel].
        lens_konumu: ``LensPosition`` [dioptri]; 0 = sonsuz, ``AfMode`` manuel.
        buffer_count: picamera2 tampon sayısı (>= 1).
        dondur_180: True → görüntü 180° döndürülür (libcamera ``Transform(hflip=1, vflip=1)``;
            ana, lores ve kayıt hepsi döner). Kamera ters takıldığında; varsayılan false.
    """

    ana_genislik: int
    ana_yukseklik: int
    lores_genislik: int
    lores_yukseklik: int
    fps: float
    sensor_genislik: int
    sensor_yukseklik: int
    lens_konumu: float
    buffer_count: int
    dondur_180: bool

    def __post_init__(self) -> None:
        """Alanları doğrular; hatalı alanın adını söyleyen ValueError verir."""
        for alan in (
            "ana_genislik",
            "ana_yukseklik",
            "lores_genislik",
            "lores_yukseklik",
            "sensor_genislik",
            "sensor_yukseklik",
            "buffer_count",
        ):
            _ayarla(self, alan, _tam_sayi(alan, getattr(self, alan), en_az=1))
        _ayarla(self, "fps", _sayi("fps", self.fps, pozitif=True))
        _ayarla(self, "lens_konumu", _sayi("lens_konumu", self.lens_konumu, en_az=0.0))
        _ayarla(self, "dondur_180", _bool("dondur_180", self.dondur_180))
        if self.lores_genislik > self.ana_genislik:
            raise ValueError(
                f"lores_genislik ana_genislik'ten ({self.ana_genislik}) büyük olamaz, "
                f"verilen: {self.lores_genislik}"
            )
        if self.lores_yukseklik > self.ana_yukseklik:
            raise ValueError(
                f"lores_yukseklik ana_yukseklik'ten ({self.ana_yukseklik}) büyük olamaz, "
                f"verilen: {self.lores_yukseklik}"
            )


@dataclass(frozen=True)
class KayitBolumu:
    """``kayit`` bölümü: ``kamera-kayit`` biçiminde ham kayıt.

    Attributes:
        etkin: False ise ham kayıt alınmaz; tespit ve JSONL sürer.
        kok: Oturum klasörlerinin kökü; ``~`` genişletilmiş.
        kalite: JPEG kalitesi [1..100].
        parca_suresi_s: Parça dosyası süresi [s].
        en_az_bos_alan_mb: Boş alan bunun altına inince kayıt durur [MB].
        durum_araligi_s: ``kayit.log`` DURUM satırı aralığı [s].
        disk_kontrol_araligi_s: Boş alan kontrol aralığı [s].
    """

    etkin: bool
    kok: Path
    kalite: int
    parca_suresi_s: float
    en_az_bos_alan_mb: int
    durum_araligi_s: float
    disk_kontrol_araligi_s: float

    def __post_init__(self) -> None:
        """Alanları doğrular; hatalı alanın adını söyleyen ValueError verir."""
        _ayarla(self, "etkin", _bool("etkin", self.etkin))
        _ayarla(self, "kok", _yol("kok", self.kok))
        _ayarla(self, "kalite", _tam_sayi("kalite", self.kalite, 1, 100))
        _ayarla(
            self, "en_az_bos_alan_mb", _tam_sayi("en_az_bos_alan_mb", self.en_az_bos_alan_mb, 0)
        )
        for alan in ("parca_suresi_s", "durum_araligi_s", "disk_kontrol_araligi_s"):
            _ayarla(self, alan, _sayi(alan, getattr(self, alan), pozitif=True))


@dataclass(frozen=True)
class EkranBolumu:
    """``ekran`` bölümü: önizleme penceresi ve overlay.

    Attributes:
        mod: ``otomatik`` | ``acik`` | ``kapali``.
        wayland_bekleme_s: Otomatik modda Wayland soketi için bekleme süresi [s].
        soket: ``$XDG_RUNTIME_DIR`` altındaki Wayland soketinin adı (``/`` içermez).
        pencere_genislik, pencere_yukseklik: Önizleme penceresi boyutu [piksel].
        overlay_genislik, overlay_yukseklik: RGBA overlay katmanı boyutu [piksel].
        overlay_her_n_kare: Overlay her N işlenen karede bir güncellenir (1 = her kare).
    """

    mod: str
    wayland_bekleme_s: float
    soket: str
    pencere_genislik: int
    pencere_yukseklik: int
    overlay_genislik: int
    overlay_yukseklik: int
    overlay_her_n_kare: int

    def __post_init__(self) -> None:
        """Alanları doğrular; hatalı alanın adını söyleyen ValueError verir."""
        if self.mod not in EKRAN_MODLARI:
            raise ValueError(f"mod {' | '.join(EKRAN_MODLARI)} olmalı, verilen: {self.mod!r}")
        _ayarla(self, "wayland_bekleme_s", _sayi("wayland_bekleme_s", self.wayland_bekleme_s, 0.0))
        soket = _metin("soket", self.soket)
        if "/" in soket:
            raise ValueError(f"soket yalnızca dosya adı olmalı (/ içermez), verilen: {soket!r}")
        for alan in (
            "pencere_genislik",
            "pencere_yukseklik",
            "overlay_genislik",
            "overlay_yukseklik",
            "overlay_her_n_kare",
        ):
            _ayarla(self, alan, _tam_sayi(alan, getattr(self, alan), en_az=1))


@dataclass(frozen=True)
class DonusumBolumu:
    """``donusum`` bölümü: tespit çıktısının gövde FRD görüş doğrultusuna dönüşümü (m10).

    Frame'ler ve eğimin işaret kuralı varsayımdır (ortak spec madde 3 henüz yazılmadı).

    Attributes:
        kamera_profili: Kamera profili (``vision.kamera_modeli`` YAML'i); ``~`` genişletilmiş.
            ``ayarlari_yukle`` göreli yolu ayar dosyasının klasörüne göre mutlak yola çevirir.
            Dosyanın var olup olmadığı burada değil, programın açılışında denetlenir.
        kamera_egimi_der: Montaj eğimi [derece], [0..90]; aşağı pozitif (0 yatay, 90 dik
            aşağı). Profilin ``montaj.pitch``'ini geçersiz kılar. Basılı mount 30/35/40/45°
            kademelidir; uçuştan önce takılan kademe verilir.
    """

    kamera_profili: Path
    kamera_egimi_der: float

    def __post_init__(self) -> None:
        """Alanları doğrular; hatalı alanın adını söyleyen ValueError verir."""
        _ayarla(self, "kamera_profili", _yol("kamera_profili", self.kamera_profili))
        _ayarla(
            self, "kamera_egimi_der", _sayi("kamera_egimi_der", self.kamera_egimi_der, 0.0, 90.0)
        )


@dataclass(frozen=True)
class TespitAyarlari:
    """Programın bütün etkin ayarları (YAML + komut satırı değişiklikleri).

    Attributes:
        model: Model ve HEF seçimi.
        tespit: Sınıf, eşik, JSONL klasörü, letterbox dolgusu.
        kamera: Akış boyutları, FPS, sensör modu, lens, tampon sayısı.
        kayit: Ham kayıt.
        ekran: Önizleme ve overlay.
        donusum: Gövde FRD görüş doğrultusuna dönüşüm: kamera profili ve montaj eğimi.
            ``ayarlari_yukle`` ile kurulduysa profil yolu mutlaktır.
    """

    model: ModelBolumu
    tespit: TespitBolumu
    kamera: KameraBolumu
    kayit: KayitBolumu
    ekran: EkranBolumu
    donusum: DonusumBolumu

    def __post_init__(self) -> None:
        """Bölümlerin tiplerini doğrular (bölümler kendini oluşturulurken doğrular)."""
        for alan in fields(self):
            deger = getattr(self, alan.name)
            if not isinstance(deger, alan.type):
                raise ValueError(f"{alan.name} {alan.type.__name__} olmalı, verilen: {deger!r}")


def _olustur[T](sinif: type[T], veri: object, onek: str) -> T:
    """Bir YAML eşlemini dataclass'a çevirir: eksik/bilinmeyen anahtarı ve değerleri doğrular.

    ``onek`` hata mesajındaki alan yolunun başıdır (ör. ``"kamera."``).
    """
    if not isinstance(veri, Mapping):
        ad = onek.rstrip(".") or "ayarlar"
        raise ValueError(f"{ad} anahtar: değer eşlemi olmalı, verilen: {type(veri).__name__}")
    alanlar = [alan.name for alan in fields(typing.cast(type, sinif))]
    for anahtar in veri:
        if anahtar not in alanlar:
            raise ValueError(f"{onek}{anahtar} bilinmeyen anahtar; izinli: {alanlar}")
    for alan in alanlar:
        if alan not in veri:
            raise ValueError(f"{onek}{alan} eksik")
    tipler = typing.get_type_hints(sinif)
    degerler = {alan: _alt_deger(tipler[alan], veri[alan], f"{onek}{alan}") for alan in alanlar}
    try:
        return sinif(**degerler)
    except ValueError as hata:
        # Dataclass mesajları alan adıyla başlar; bölüm yolu ön ek olarak eklenir.
        raise ValueError(f"{onek}{hata}") from hata


def _alt_deger(tip: object, deger: object, yol: str) -> object:
    """Alt bölümleri (dataclass, model eşlemi) özyinelemeli kurar; yaprak değeri aynen verir."""
    if is_dataclass(tip):
        return _olustur(typing.cast(type, tip), deger, f"{yol}.")
    if typing.get_origin(tip) is Mapping:
        deger_tipi = typing.get_args(tip)[1]
        if not isinstance(deger, Mapping):
            raise ValueError(f"{yol} anahtar: değer eşlemi olmalı, verilen: {type(deger).__name__}")
        return {
            anahtar: _alt_deger(deger_tipi, alt, f"{yol}.{anahtar}")
            for anahtar, alt in deger.items()
        }
    return deger


def ayarlari_dogrula(veri: object, kaynak: str = "ayarlar") -> TespitAyarlari:
    """YAML'den (veya JSON'dan) okunmuş bir sözlüğü doğrular ve ``TespitAyarlari`` döndürür.

    Dosya bağlamı yoktur: göreli ``donusum.kamera_profili`` çözülmez, olduğu gibi kalır.
    Yol kuralını ``ayarlari_yukle`` uygular; ``ayarlar_sozlugu`` çıktısındaki yol zaten
    mutlaktır ve geri yüklemede değişmez.

    Args:
        veri: ``yaml.safe_load`` çıktısı ya da ``ayarlar_sozlugu`` sonucu.
        kaynak: Hata mesajının başına yazılan kaynak adı (ör. dosya yolu).

    Raises:
        ValueError: Anahtar eksik/bilinmeyen ya da değer yanlış tipte/aralık dışındaysa.
            Mesaj kaynağı ve hatalı alanı (ör. ``tespit.esik``) içerir.
    """
    try:
        return _olustur(TespitAyarlari, veri, "")
    except ValueError as hata:
        raise ValueError(f"{kaynak}: {hata}") from hata


def ayarlari_yukle(
    yol: str | os.PathLike[str], degisiklikler: Sequence[tuple[str, str]] = ()
) -> TespitAyarlari:
    """Ayar dosyasını okur, komut satırı değişikliklerini uygular ve doğrular.

    Önce dosya tek başına doğrulanır (hata dosyanın adıyla bildirilir), sonra değişiklikler
    sırayla uygulanıp sonuç aynı doğrulamadan geçer.

    Profil yolu kuralı: göreli ``donusum.kamera_profili`` ayar dosyasının bulunduğu klasöre
    göre çözülür; YAML'deki ve ``--ayarla`` ile verilen değer için kural aynıdır, sonuç çalışma
    klasörüne bağlı değildir. ``~`` genişletilir, mutlak yol klasörle birleştirilmez. Çözümleme
    değişiklikler uygulandıktan sonra (değişiklik olmasa da) tek yerde yapılır; sonuç mutlak
    ve ``os.path.realpath`` ile normalize edilmiştir. Profilin var olup olmadığına burada
    bakılmaz. Kural yalnızca bu alan içindir: HEF, JSONL ve kayıt kökü yolları yalnızca ``~``
    genişletilerek tutulur (göreli verilirse çalışma klasörüne göredir).

    Args:
        yol: YAML ayar dosyası. Göreli yol çağıranın çalışma klasörüne göredir.
        degisiklikler: ``("bolum.anahtar", "metin")`` çiftleri. Metin, hedef alan metin ya da
            yol ise aynen; değilse YAML skaler olarak okunur (``0.5``, ``10``, ``false``).
            Seçimlik alanlarda (``model.hef``, ``model.sha256``) boş metin ya da ``null``
            değeri kaldırır.

    Returns:
        Doğrulanmış, ``~``'si genişletilmiş ve profil yolu mutlak etkin ayarlar.

    Raises:
        ValueError: Dosya okunamazsa, geçerli YAML değilse ya da bir alan geçersizse.
    """
    dosya_yolu = Path(yol)
    try:
        with dosya_yolu.open(encoding="utf-8") as dosya:
            veri = yaml.safe_load(dosya)
    except OSError as hata:
        raise ValueError(f"{dosya_yolu}: ayar dosyası okunamadı: {hata}") from hata
    except yaml.YAMLError as hata:
        raise ValueError(f"{dosya_yolu}: geçerli YAML değil: {hata}") from hata

    ayarlar = ayarlari_dogrula(veri, kaynak=str(dosya_yolu))
    if degisiklikler:
        degismis = copy.deepcopy(veri)
        for anahtar, metin in degisiklikler:
            try:
                _degisiklik_uygula(degismis, anahtar, metin)
            except ValueError as hata:
                raise ValueError(f"komut satırı ({anahtar}={metin}): {hata}") from hata
        ayarlar = ayarlari_dogrula(
            degismis, kaynak=f"komut satırı değişiklikleri ({dosya_yolu} üzerine)"
        )
    return _profil_yolunu_coz(ayarlar, dosya_yolu)


def _profil_yolunu_coz(ayarlar: TespitAyarlari, ayar_dosyasi: Path) -> TespitAyarlari:
    """``donusum.kamera_profili``'ni ayar dosyasının klasörüne göre mutlak yola çevirir.

    YAML'deki ve ``--ayarla`` ile verilen değer bu tek yardımcıdan geçer; iki ayrı kural
    olsaydı aynı metin iki yerde farklı dosyayı gösterirdi. ``~`` dataclass'ta zaten
    genişletilmiştir; mutlak yol klasörle birleştirilince kendisi kalır.

    Normalize ``os.path.realpath`` ile yapılır. ``os.path.normpath`` ``..``'yu metin olarak
    siler; yolda sembolik bağlı bir klasör varsa çekirdeğin açacağından farklı bir dosyayı
    gösterir. Ayar dosyası bir bağsa gerçek dosyanın klasörü esas alınır: profil gerçek ayar
    dosyasıyla birlikte taşınır. ``Path.resolve`` kullanılmaz, çünkü Python 3.12'de bağ
    döngüsünde RuntimeError verir (3.13 vermez); ``realpath`` iki sürümde de hata vermez ve
    döngü, profil açılırken OSError olarak görülür.
    """
    klasor = Path(os.path.realpath(ayar_dosyasi)).parent
    profil = Path(os.path.realpath(klasor / ayarlar.donusum.kamera_profili))
    return replace(ayarlar, donusum=replace(ayarlar.donusum, kamera_profili=profil))


def _hedef_tipi(anahtar: str) -> object:
    """``bolum.anahtar`` yolunun gösterdiği alanın tipini şemadan bulur."""
    parcalar = anahtar.split(".")
    if any(not parca for parca in parcalar):
        raise ValueError(f"geçersiz anahtar {anahtar!r}; biçim bolum.anahtar")
    tip: object = TespitAyarlari
    for sira, parca in enumerate(parcalar):
        yol = ".".join(parcalar[: sira + 1])
        if is_dataclass(tip):
            tipler = typing.get_type_hints(tip)
            if parca not in tipler:
                raise ValueError(f"{yol} bilinmeyen anahtar; izinli: {list(tipler)}")
            tip = tipler[parca]
        elif typing.get_origin(tip) is Mapping:
            tip = typing.get_args(tip)[1]
        else:
            raise ValueError(f"{'.'.join(parcalar[:sira])} bir değer, bölüm değil: {yol} yok")
    if is_dataclass(tip) or typing.get_origin(tip) is Mapping:
        raise ValueError(f"{anahtar} bir bölüm; içindeki bir anahtarı verin ({anahtar}.<anahtar>)")
    return tip


def _metin_alani_mi(tip: object) -> tuple[bool, bool]:
    """Alan metin/yol tipinde mi ve None alabiliyor mu: ``(metin_mi, secimlik_mi)``."""
    if typing.get_origin(tip) in (types.UnionType, typing.Union):
        secenekler = typing.get_args(tip)
    else:
        secenekler = (tip,)
    secimlik = type(None) in secenekler
    temel = [secenek for secenek in secenekler if secenek is not type(None)]
    return all(secenek in (str, Path) for secenek in temel), secimlik


def _degisiklik_uygula(veri: object, anahtar: str, metin: str) -> None:
    """Bir ``bolum.anahtar=metin`` değişikliğini ham ayar sözlüğüne yazar."""
    metin_mi, secimlik = _metin_alani_mi(_hedef_tipi(anahtar))
    if metin_mi:
        # Metin alanları YAML'den geçirilmez: tamamı rakam olan bir sha256 sayıya dönmesin.
        deger: object = None if secimlik and metin.strip() in _BOS_DEGERLER else metin
    else:
        try:
            deger = yaml.safe_load(metin)
        except yaml.YAMLError as hata:
            raise ValueError(f"{anahtar} değeri YAML olarak okunamadı: {hata}") from hata
    parcalar = anahtar.split(".")
    hedef = veri
    for parca in parcalar[:-1]:
        if not isinstance(hedef, dict):
            raise ValueError(f"{anahtar}: ayar dosyasında {parca} bir bölüm değil")
        hedef = hedef.setdefault(parca, {})
    if not isinstance(hedef, dict):
        raise ValueError(f"{anahtar}: ayar dosyasında üst bölüm bir eşlem değil")
    hedef[parcalar[-1]] = deger


def ayarla_ifadesini_ayir(ifade: str) -> tuple[str, str]:
    """``bolum.anahtar=deger`` ifadesini ``(anahtar, deger metni)`` çiftine ayırır.

    Raises:
        ValueError: ``=`` yoksa ya da anahtar boşsa.
    """
    anahtar, esittir, deger = ifade.partition("=")
    if not esittir or not anahtar.strip():
        raise ValueError(
            f"--ayarla {ifade!r}: biçim bolum.anahtar=deger olmalı (ör. tespit.esik=0.5)"
        )
    return anahtar.strip(), deger


def argumanlari_ekle(ayristirici: argparse.ArgumentParser) -> None:
    """Ayar argümanlarını (``--ayar``, kısa bayraklar, ``--ayarla``) ayrıştırıcıya ekler.

    Değerler burada doğrulanmaz; ``ayarlari_argumanlardan_yukle`` hepsini ayar dosyasıyla
    aynı doğrulamadan geçirir.
    """
    grup = ayristirici.add_argument_group("tespit ayarları")
    grup.add_argument(
        "--ayar",
        required=True,
        metavar="YOL",
        help="ayar dosyası (YAML), ör. config/tespit/pi.yaml",
    )
    grup.add_argument("--model", metavar="AD", help="model.secili (ör. yolov8n)")
    grup.add_argument(
        "--hef", metavar="YOL", help="model.hef: listede olmayan dosya --sha256 ister"
    )
    grup.add_argument("--sha256", metavar="DEGER", help="model.sha256: --hef dosyasının sha256'sı")
    grup.add_argument("--esik", metavar="DEGER", help="tespit.esik [0..1]")
    grup.add_argument("--ekran", metavar="otomatik|acik|kapali", help="ekran.mod")
    kayit = grup.add_mutually_exclusive_group()
    kayit.add_argument(
        "--kayit", dest="kayit", action="store_const", const="true", help="kayit.etkin=true"
    )
    kayit.add_argument(
        "--kayitsiz", dest="kayit", action="store_const", const="false", help="kayit.etkin=false"
    )
    grup.add_argument(
        "--ayarla",
        action="append",
        metavar="BOLUM.ANAHTAR=DEGER",
        help="herhangi bir ayarı değiştirir (tekrarlanabilir); kısa bayraklar bunlardan sonra "
        "uygulanır",
    )


def ayarlari_argumanlardan_yukle(argumanlar: argparse.Namespace) -> TespitAyarlari:
    """``argumanlari_ekle`` ile tanımlanan argümanlardan etkin ayarları kurar.

    Sıra: ayar dosyası, ``--ayarla`` değişiklikleri (verildiği sırayla), kısa bayraklar.

    Raises:
        ValueError: Ayar dosyası ya da bir değişiklik geçersizse (ana program: çıkış kodu 2).
    """
    degisiklikler = [ayarla_ifadesini_ayir(ifade) for ifade in argumanlar.ayarla or ()]
    for hedef, anahtar in _KISA_BAYRAKLAR:
        deger = getattr(argumanlar, hedef)
        if deger is not None:
            degisiklikler.append((anahtar, deger))
    return ayarlari_yukle(argumanlar.ayar, degisiklikler)


def ayarlar_sozlugu(ayarlar: TespitAyarlari) -> dict[str, object]:
    """Etkin ayarları JSON'a çevrilebilir bir sözlük olarak döndürür.

    Yollar metne, model eşlemi sözlüğe çevrilir. JSONL başlığı ve ``kayit.log`` ``BASLA``
    satırı bunu kullanır; ``ayarlari_yukle`` ile kurulan ayarlarda çözülmüş (mutlak) profil
    yolu yazılır. Sonuç ``ayarlari_dogrula`` ile aynı ayarlara geri yüklenir.
    """
    return typing.cast(dict[str, object], _sozluge(ayarlar))


def _sozluge(deger: object) -> object:
    """Dataclass/eşlem/yol değerlerini özyinelemeli olarak JSON tiplerine çevirir."""
    if is_dataclass(deger) and not isinstance(deger, type):
        return {alan.name: _sozluge(getattr(deger, alan.name)) for alan in fields(deger)}
    if isinstance(deger, Mapping):
        return {str(anahtar): _sozluge(alt) for anahtar, alt in deger.items()}
    if isinstance(deger, Path):
        return str(deger)
    return deger


class HefHatasi(Exception):  # noqa: N818 - Türkçe adlandırma, "Error" eki yok
    """HEF dosyası yok, okunamıyor ya da sha256'sı tutmuyor (ana program: çıkış kodu 3).

    Mesaj yolu, beklenen ve bulunan sha256'yı, indirme adresini ve örnek ``wget`` /
    ``sha256sum`` komutlarını içerir. ``ValueError`` değildir; ayar hatasından ayrılır.

    Attributes:
        model: Doğrulanan model.
        bulunan: Hesaplanan sha256; dosya okunamadıysa None.
        sebep: Kısa sebep (ör. ``dosya yok``, ``sha256 tutmuyor``).
    """

    def __init__(self, model: EtkinModel, bulunan: str | None, sebep: str) -> None:
        super().__init__(_hef_hata_mesaji(model, bulunan, sebep))
        self.model = model
        self.bulunan = bulunan
        self.sebep = sebep


def _hef_hata_mesaji(model: EtkinModel, bulunan: str | None, sebep: str) -> str:
    """HEF hatası için ne yapılacağını söyleyen çok satırlı Türkçe mesaj kurar."""
    yol = shlex.quote(str(model.yol))
    satirlar = [
        f"HEF doğrulanamadı ({model.ad}): {sebep}.",
        f"  yol: {model.yol}",
        f"  beklenen sha256: {model.sha256}",
        f"  bulunan sha256: {bulunan if bulunan is not None else f'yok ({sebep})'}",
    ]
    if model.adres is not None:
        satirlar += [
            f"  indirme adresi: {model.adres}",
            "İndirip doğrulamak için (deploy aracı model indirmez):",
            f"  mkdir -p {shlex.quote(str(model.yol.parent))}",
            f"  wget -O {yol} {shlex.quote(model.adres)}",
            f"  sha256sum {yol}",
            "sha256sum çıktısı beklenen sha256 ile aynı olmalı.",
        ]
    else:
        satirlar += [
            "  indirme adresi: bilinmiyor (dosya ayardaki listede değil, --hef ile verildi)",
            "Dosyayı kaynağından yeniden alıp doğrulayın:",
            f"  sha256sum {yol}",
            "sha256sum çıktısı --sha256 ile verilen değerle aynı olmalı.",
        ]
    return "\n".join(satirlar)


def dosya_sha256(yol: str | os.PathLike[str], parca_boyutu: int = VARSAYILAN_PARCA_BOYUTU) -> str:
    """Dosyanın sha256'sını parça parça okuyarak hesaplar (küçük harf onaltılık).

    Raises:
        OSError: Dosya yoksa ya da okunamazsa.
        ValueError: ``parca_boyutu`` pozitif değilse.
    """
    _tam_sayi("parca_boyutu", parca_boyutu, en_az=1)
    ozet = hashlib.sha256()
    with Path(yol).open("rb") as dosya:
        while parca := dosya.read(parca_boyutu):
            ozet.update(parca)
    return ozet.hexdigest()


def hef_dogrula(model: EtkinModel, parca_boyutu: int = VARSAYILAN_PARCA_BOYUTU) -> None:
    """HEF dosyasının var olduğunu ve sha256'sının beklenen değerle aynı olduğunu doğrular.

    Args:
        model: ``ModelBolumu.etkin_model()`` sonucu.
        parca_boyutu: Okuma parçası [bayt].

    Raises:
        HefHatasi: Dosya yok, okunamıyor ya da sha256 tutmuyor.
    """
    try:
        bulunan = dosya_sha256(model.yol, parca_boyutu)
    except FileNotFoundError as hata:
        raise HefHatasi(model, None, "dosya yok") from hata
    except OSError as hata:
        raise HefHatasi(model, None, f"dosya okunamadı: {hata.strerror or hata}") from hata
    if bulunan != model.sha256:
        raise HefHatasi(model, bulunan, "sha256 tutmuyor")
    _logger.info("HEF doğrulandı: %s (%s, sha256 %s)", model.yol, model.ad, bulunan)
