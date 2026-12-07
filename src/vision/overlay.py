"""Önizleme overlay'i (şeffaf RGBA katman) ve ekran (pencere) kararı.

**Overlay:** :func:`overlay_ciz` kayda giden kareye hiç dokunmaz; ayrı, şeffaf bir RGBA
katman üretir. Donanım katmanı bunu picamera2 ``set_overlay`` ile önizleme penceresine verir;
kodlayıcı ham ana akışı aldığı için kutular kayda girmez. Katmanın içeriği:

- Her insan için kutu ve kutunun altında ``#<sıra> cx, cy, conf``.
- Seçilen kişi (``secilen`` verilirse): kutusu sarıdır (:data:`SECILEN_KUTU_RENGI`), merkezinde
  küçük bir artı vardır, etiketinin altında ``az <azimut> yk <yükseliş>`` açı satırı
  (:func:`aci_metni`) durur. Etiket ile açı satırı bir blok olarak yerleşir; katmana sığmazsa
  blok kenara yaslanır. Seçilen kutu ve artısı diğer kutulardan sonra çizilir, böylece diğer
  kutuların çizgileri üstlerini örtmez. Diğer kutular, etiketleri ve sağ üst liste
  ``secilen``'den etkilenmez; ``secilen`` None ise bütün kutular yukarıdaki gibi yeşil çizilir.
  Açılar gövdeye göredir, frame'ler varsayımdır (ortak spec madde 3) ve seçim kuralı geçicidir
  (madde 11).
- Sağ üstte ``FPS <değer> | kisi <sayı>`` satırı ve bütün tespitlerin listesi; satır sınırı
  aşılırsa son satır ``+N`` olur (:func:`liste_satirlari`).
- Metin beyazdır ve koyu kenarlıdır: bütün metin önce tek kanallı bir maskeye çizilir, koyu
  kenar maskenin genişletilmesidir (``cv2.dilate``). Aynı metni kalın ve ince iki kez çizmek
  OpenCV 5'te işe yaramaz: kalınlık harf aralığını da büyütür, kenar metinden kayar.

Koordinatlar ve yazılan ``cx, cy`` değerleri kaydedilen ana akışın (1920x1080) pikselidir;
çizimde katman boyutuna (ör. 960x540) ölçeklenir. Piksel kuralı (OpenCV, orijin sol üst)
varsayımdır, ortak spec madde 3 yazılınca kesinleşir.

Katmandaki metin ASCII tutulur (``kisi``, ``kişi`` değil): OpenCV 4'ün Hershey yazı tiplerinde
Türkçe harf yoktu; 5.0.0'ın yerleşik yazı tipi çiziyor, ama overlay yazı tipi kapsamına bağlı
kalmasın. Aynı sebeple açı satırında derece işareti (``°``) ve Unicode eksi (U+2212) yazılmaz:
birim derecedir, eksi ASCII ``-``'dir ve işaret her zaman yazılır. Katman RGBA sırasındadır.
Kutu ve metin pikselleri tam opaktır (alfa 255), metnin yumuşatılmış kenarı kısmen opaktır,
geri kalan her yer saydamdır (alfa 0). picamera2 QtGL önizlemesinin RGBA katmanı pencereye
ölçeklediği varsayımdır; Pi'de doğrulanacak (Görev 11.8).

**Ekran kararı:** :func:`ekran_karari` pencere açılıp açılmayacağına karar verir; ortamı
değiştirmez, ayarlanacak ``WAYLAND_DISPLAY`` değerini döndürür. Gerekçe: systemd kullanıcı
servisi masaüstü oturumunun ortam değişkenlerini almaz; soketi doğrudan aramak, labwc'nin
ortamı systemd'ye aktarmasına bağımlı kalmayı önler.

Saf modüldür: Qt, picamera2 ve ekran gerektirmez; NumPy ve OpenCV (headless) kullanır. Seçilen
kişinin tipi donanımsız ``vision.tespit_donusumu``'ndan gelir. Saat, uyku ve soket kontrolü
enjekte edilebilir.
"""

import logging
import math
import os
import stat
import time
from collections.abc import Callable, Mapping, Sequence
from dataclasses import dataclass
from numbers import Real
from pathlib import Path

import cv2
import numpy as np

from vision.tespit_ayarlari import EKRAN_MODLARI
from vision.tespit_donusumu import SecilenKisi
from vision.yolo_nms import Kutu

_logger = logging.getLogger(__name__)

# Sağ üstteki listede FPS satırının altındaki en çok satır ("+N" dahil). 960x540'ta
# FPS satırıyla birlikte ~200 px; kutuların çoğunu örtmez.
LISTE_EN_COK_SATIR: int = 8

# Kutu rengi RGBA [0..255], tam opak. Metin beyaz, kenarı siyahtır (maskeden üretilir).
KUTU_RENGI: tuple[int, int, int, int] = (0, 255, 0, 255)
# Seçilen kişinin kutusu ve merkez artısı RGBA [0..255], tam opak; yeşil kutulardan ayrılsın diye
# sarı.
SECILEN_KUTU_RENGI: tuple[int, int, int, int] = (255, 255, 0, 255)

# Yazı ve çizgi ölçüleri 540 px yükseklikteki katmana göredir; başka boyutta katmanın
# yüksekliğiyle orantılı büyür/küçülür (pencerede aynı görünsün diye).
_TEMEL_YUKSEKLIK: int = 540  # [piksel]
_YAZI_TIPI: int = cv2.FONT_HERSHEY_SIMPLEX
_YAZI_OLCEGI: float = 0.5
_YAZI_KALINLIGI: int = 1  # [piksel]
_KENAR_KALINLIGI: int = 2  # [piksel] koyu kenarın metin çevresindeki genişliği
_KUTU_KALINLIGI: int = 2  # [piksel] kutu ve merkez artısı çizgisi
_ARTI_KOLU: int = 6  # [piksel] merkez artısının merkezden kol ucuna uzunluğu
_KENAR_BOSLUGU: int = 4  # [piksel] katman kenarına ve kutuya uzaklık
_SATIR_ARALIGI: int = 6  # [piksel] liste satırları ve etiketle açı satırı arasındaki boşluk

# Wayland soketi beklenirken soket kontrolleri arasındaki süre [s].
SOKET_KONTROL_ARALIGI_S: float = 0.5


class EkranHatasi(RuntimeError):  # noqa: N818 - Türkçe adlandırma, "Error" eki yok
    """``ekran: acik`` istendiği hâlde pencere açılamıyor (Wayland soketi yok)."""


@dataclass(frozen=True)
class EkranKarari:
    """Ekran kararının sonucu.

    Attributes:
        pencere: True → ``Preview.QTGL`` penceresi açılır; False → ``Preview.NULL``.
        wayland_display: Çağıranın ``os.environ["WAYLAND_DISPLAY"]``'e yazacağı değer
            (pencere açılmadan önce). ``None`` → ortam değiştirilmez.
        sebep: Kararın Türkçe açıklaması (log için).
    """

    pencere: bool
    wayland_display: str | None
    sebep: str


def _boyut(alan: str, boyut: Sequence[int]) -> tuple[int, int]:
    """``(genişlik, yükseklik)`` çiftini doğrular."""
    if len(boyut) != 2:
        raise ValueError(f"{alan} (genişlik, yükseklik) olmalı, verilen: {boyut!r}")
    genislik, yukseklik = boyut
    for deger in (genislik, yukseklik):
        if isinstance(deger, bool) or not isinstance(deger, int | np.integer) or deger < 1:
            raise ValueError(f"{alan} pozitif tam sayılar olmalı, verilen: {boyut!r}")
    return int(genislik), int(yukseklik)


def _kutu_metni(sira: int, kutu: Kutu) -> str:
    """``#<sıra> cx, cy, conf``: koordinatlar ana akış pikseli, tam sayıya yuvarlı."""
    return f"#{sira} {kutu.cx:.0f}, {kutu.cy:.0f}, {kutu.conf:.2f}"


def liste_satirlari(
    kutular: Sequence[Kutu], fps: float | None, en_cok_satir: int = LISTE_EN_COK_SATIR
) -> list[str]:
    """Sağ üstteki listenin satırlarını üretir.

    İlk satır ``FPS <değer> | kisi <sayı>``'dır (FPS bilinmiyorsa ``-``). Altında her tespit
    için ``#<sıra> cx, cy, conf`` satırı gelir; sıra kutuların verildiği sıradır
    (``ana_akisa_donustur`` çıktısı conf'a göre azalandır). Tespit sayısı ``en_cok_satir``'ı
    aşarsa ilk ``en_cok_satir - 1`` tespit yazılır ve son satır ``+N`` olur (N = yazılmayan
    tespit sayısı); böylece liste hiçbir zaman ``1 + en_cok_satir`` satırı geçmez.

    Args:
        kutular: Tespit kutuları [ana akış pikseli].
        fps: Son saniyedeki işlenen kare hızı [kare/s]; ``None`` ya da sonlu olmayan
            değer ``-`` yazılır.
        en_cok_satir: FPS satırı dışındaki en çok satır sayısı (``+N`` dahil), ≥ 1.

    Returns:
        Satırlar (ASCII).
    """
    if isinstance(en_cok_satir, bool) or not isinstance(en_cok_satir, int) or en_cok_satir < 1:
        raise ValueError(f"en_cok_satir pozitif tam sayı olmalı, verilen: {en_cok_satir!r}")
    fps_metni = f"{fps:.1f}" if fps is not None and math.isfinite(fps) and fps >= 0 else "-"
    satirlar = [f"FPS {fps_metni} | kisi {len(kutular)}"]
    if len(kutular) <= en_cok_satir:
        gosterilen = len(kutular)
    else:
        gosterilen = en_cok_satir - 1
    satirlar.extend(_kutu_metni(sira, kutu) for sira, kutu in enumerate(kutular[:gosterilen], 1))
    if gosterilen < len(kutular):
        satirlar.append(f"+{len(kutular) - gosterilen}")
    return satirlar


def aci_metni(azimut_der: float, yukselis_der: float) -> str:
    """Seçilen kişinin açı satırını üretir: ``az +12.3 yk -20.1``.

    Açılar 1 ondalık yazılır ve işaret her zaman yazılır. Metin ASCII'dir: ``°`` ve Unicode eksi
    yazılmaz (modül docstring'i). Yuvarlamada sıfıra inen negatif değer ``+0.0`` yazılır
    (``z`` biçim seçeneği, Python 3.11+); ``-0.0`` olmayan bir yön işareti gösterirdi.

    Args:
        azimut_der: Azimut [derece], sağ pozitif.
        yukselis_der: Yükseliş [derece], yukarı pozitif.

    Returns:
        Açı satırı (ASCII).

    Raises:
        ValueError: Açılardan biri sonlu bir sayı değilse (bool da reddedilir).
    """
    for alan, deger in (("azimut_der", azimut_der), ("yukselis_der", yukselis_der)):
        if isinstance(deger, bool) or not isinstance(deger, Real) or not math.isfinite(deger):
            raise ValueError(f"{alan} sonlu bir sayı olmalı, verilen: {deger!r}")
    return f"az {float(azimut_der):+z.1f} yk {float(yukselis_der):+z.1f}"


def _metin_olcusu(metin: str, olcek: float, kalinlik: int, kenar: int) -> tuple[int, int, int]:
    """Kenarı dahil metnin genişliği, taban üstü yüksekliği ve taban altı payı [piksel]."""
    (genislik, yukseklik), taban_alti = cv2.getTextSize(metin, _YAZI_TIPI, olcek, kalinlik)
    return genislik + 2 * kenar, yukseklik + kenar, taban_alti + kenar


def _metni_bindir(katman: np.ndarray, yazi: np.ndarray, kenar: int) -> None:
    """Metin maskesini koyu kenarlı beyaz metin olarak katmanın üstüne koyar.

    Kenar, maskenin ``kenar`` piksel genişletilmesidir; metin piksellerinde renk maskenin
    değeridir (yumuşatılmış kenarda beyazdan siyaha geçer), alfa genişletilmiş maskedir.
    """
    cekirdek = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * kenar + 1, 2 * kenar + 1))
    genis = cv2.dilate(yazi, cekirdek)
    maske = genis > 0
    # Kanal kanal tam dizi işlemi: maske indeksli atamadan (katman[maske, :3]) ~10 kat hızlı.
    for kanal in range(3):
        np.copyto(katman[:, :, kanal], yazi, where=maske)
    np.maximum(katman[:, :, 3], genis, out=katman[:, :, 3])


def overlay_ciz(
    kutular: Sequence[Kutu],
    fps: float | None,
    *,
    ana_boyut: tuple[int, int],
    overlay_boyutu: tuple[int, int],
    en_cok_satir: int = LISTE_EN_COK_SATIR,
    secilen: SecilenKisi | None = None,
) -> np.ndarray:
    """Tespitleri şeffaf bir RGBA katmana çizer.

    Her çağrıda yeni bir dizi döner: önizleme iş parçacığı bir önceki katmanı okurken
    üzerine yazılmaz. ``secilen`` verilirse o kişinin kutusu sarı çizilir, merkezine artı
    konur ve etiketinin altına açı satırı yazılır; geri kalan çizim ``secilen``'siz çizimle
    aynıdır.

    Args:
        kutular: Tespit kutuları [ana akış pikseli]; ``ana_akisa_donustur`` çıktısı
            (sonlu, görüntü sınırına kırpılmış, conf'a göre azalan).
        fps: Son saniyedeki işlenen kare hızı [kare/s]; bilinmiyorsa ``None``.
        ana_boyut: Kutuların piksel uzayı ``(genişlik, yükseklik)``; kameradan okunan gerçek
            ana akış boyutu (ör. 1920x1080).
        overlay_boyutu: Katman boyutu ``(genişlik, yükseklik)`` (``ekran.overlay_*``).
        en_cok_satir: Sağ üstteki listenin FPS satırı dışındaki en çok satırı (``+N`` dahil).
        secilen: Aynı karenin dönüşüm sonucundaki seçilen kişi; yoksa None. Kutusu
            ``kutular[secilen.sira]``'dır (``sira`` 0 tabanlı indekstir, etiketteki
            ``#<sıra>`` 1 tabanlıdır). Açı satırı ``azimut_der`` ve ``yukselis_der``'den
            yazılır.

    Returns:
        ``(yükseklik, genişlik, 4)`` uint8 RGBA dizi; çizilmeyen yerde alfa 0.

    Raises:
        ValueError: Boyutlar pozitif tam sayı çifti değilse ya da ``secilen.sira``
            ``kutular``'ın aralığında değilse (``secilen`` başka bir kareye aittir).
    """
    ana_genislik, ana_yukseklik = _boyut("ana_boyut", ana_boyut)
    genislik, yukseklik = _boyut("overlay_boyutu", overlay_boyutu)
    if secilen is not None and not 0 <= secilen.sira < len(kutular):
        raise ValueError(
            f"secilen.sira kutuların indeksi olmalı (0..{len(kutular) - 1}), verilen: "
            f"{secilen.sira}; secilen aynı karenin dönüşüm sonucundan verilmeli"
        )
    satirlar = liste_satirlari(kutular, fps, en_cok_satir)

    katman = np.zeros((yukseklik, genislik, 4), dtype=np.uint8)
    yazi = np.zeros((yukseklik, genislik), dtype=np.uint8)
    carpan = yukseklik / _TEMEL_YUKSEKLIK
    olcek = _YAZI_OLCEGI * carpan
    kalinlik = max(1, round(_YAZI_KALINLIGI * carpan))
    kenar = max(1, round(_KENAR_KALINLIGI * carpan))
    bosluk = max(1, round(_KENAR_BOSLUGU * carpan))
    satir_araligi = round(_SATIR_ARALIGI * carpan)
    kutu_kalinligi = max(1, round(_KUTU_KALINLIGI * carpan))
    arti_kolu = max(1, round(_ARTI_KOLU * carpan))
    olcek_x = genislik / ana_genislik
    olcek_y = yukseklik / ana_yukseklik

    def yaz(metin: str, sol: int, taban: int) -> None:
        # sol/taban kenar dahil kutunun sol kenarı ve tabanıdır; metin kenar kadar içeride.
        cv2.putText(
            yazi, metin, (sol + kenar, taban), _YAZI_TIPI, olcek, 255, kalinlik, cv2.LINE_AA
        )

    def katman_noktasi(x: float, y: float) -> tuple[int, int]:
        # Ana akış pikseli → katman pikseli; katmanın içine kırpılır.
        return (
            min(max(round(x * olcek_x), 0), genislik - 1),
            min(max(round(y * olcek_y), 0), yukseklik - 1),
        )

    secilen_cizimi: tuple[tuple[int, int], tuple[int, int], tuple[int, int]] | None = None
    for indeks, kutu in enumerate(kutular):
        sol_ust = katman_noktasi(kutu.x1, kutu.y1)
        sag_alt = katman_noktasi(kutu.x2, kutu.y2)
        metinler = [_kutu_metni(indeks + 1, kutu)]
        if secilen is not None and indeks == secilen.sira:
            # Seçilen kutu ve artısı döngüden sonra çizilir: diğer kutuların çizgileri
            # üstlerini örtmesin.
            secilen_cizimi = (sol_ust, sag_alt, katman_noktasi(kutu.cx, kutu.cy))
            metinler.append(aci_metni(secilen.azimut_der, secilen.yukselis_der))
        else:
            cv2.rectangle(katman, sol_ust, sag_alt, KUTU_RENGI, kutu_kalinligi, cv2.LINE_8)

        # Etiket (seçilen kişide altında açı satırıyla) kutunun altındadır. Satırlar bir blok
        # olarak yerleşir: katmana sığmazsa blok kenara yaslanır (kutunun içine girer).
        olculer = [_metin_olcusu(metin, olcek, kalinlik, kenar) for metin in metinler]
        blok_genislik = max(olcu[0] for olcu in olculer)
        sol = min(max(sol_ust[0], bosluk), max(genislik - blok_genislik - bosluk, 0))
        tabanlar = []
        taban = sag_alt[1] + kutu_kalinligi + bosluk
        for satir_no, (_, metin_yukseklik, _) in enumerate(olculer):
            taban += metin_yukseklik + (satir_araligi if satir_no > 0 else 0)
            tabanlar.append(taban)
        kayma = max(tabanlar[-1] - (yukseklik - olculer[-1][2] - bosluk), 0)
        for metin, taban in zip(metinler, tabanlar, strict=True):
            yaz(metin, sol, taban - kayma)

    if secilen_cizimi is not None:
        sol_ust, sag_alt, (merkez_x, merkez_y) = secilen_cizimi
        renk = SECILEN_KUTU_RENGI
        cv2.rectangle(katman, sol_ust, sag_alt, renk, kutu_kalinligi, cv2.LINE_8)
        yatay = ((merkez_x - arti_kolu, merkez_y), (merkez_x + arti_kolu, merkez_y))
        dikey = ((merkez_x, merkez_y - arti_kolu), (merkez_x, merkez_y + arti_kolu))
        for bas, son in (yatay, dikey):
            cv2.line(katman, bas, son, renk, kutu_kalinligi, cv2.LINE_8)

    # Sağ üst liste: satırlar sağa yaslı.
    taban = bosluk
    for satir_no, metin in enumerate(satirlar):
        metin_genislik, metin_yukseklik, _ = _metin_olcusu(metin, olcek, kalinlik, kenar)
        taban += metin_yukseklik + (satir_araligi if satir_no > 0 else 0)
        yaz(metin, max(genislik - metin_genislik - bosluk, 0), taban)

    _metni_bindir(katman, yazi, kenar)
    return katman


def wayland_soketi_var_mi(yol: Path) -> bool:
    """Yolda bir Unix soketi varsa True (normal dosya ya da klasör sayılmaz).

    Soketin dinlenip dinlenmediğine bakılmaz: compositor çöktüyse kalan eski soket de True
    verir; bu durumda pencere açılırken Qt hatası alınır (spec madde 6, Pi'de doğrulanacak).
    """
    try:
        return stat.S_ISSOCK(os.stat(yol).st_mode)
    except FileNotFoundError:
        return False
    except OSError:
        _logger.warning("Wayland soketi okunamadı: %s", yol, exc_info=True)
        return False


def _soketi_bekle(
    yol: Path,
    bekleme_s: float,
    saat: Callable[[], float],
    uyku: Callable[[float], None],
    soket_var_mi: Callable[[Path], bool],
) -> bool:
    """Soket ``bekleme_s`` içinde oluşursa True; sahte saat/uykuyla sınanabilir."""
    bitis = saat() + bekleme_s
    while True:
        if soket_var_mi(yol):
            return True
        kalan = bitis - saat()
        if kalan <= 0:
            return False
        uyku(min(SOKET_KONTROL_ARALIGI_S, kalan))


def ekran_karari(
    mod: str,
    ortam: Mapping[str, str],
    *,
    soket: str,
    bekleme_s: float,
    saat: Callable[[], float] = time.monotonic,
    uyku: Callable[[float], None] = time.sleep,
    soket_var_mi: Callable[[Path], bool] = wayland_soketi_var_mi,
) -> EkranKarari:
    """Önizleme penceresinin açılıp açılmayacağına karar verir.

    - ``kapali``: pencere yok, beklenmez.
    - ``otomatik`` / ``acik`` ve ``WAYLAND_DISPLAY`` tanımlı (boş değil): pencere; ortam zaten
      doğrudur (masaüstünden elle başlatma).
    - ``WAYLAND_DISPLAY`` tanımlı değilse ``$XDG_RUNTIME_DIR/<soket>`` en çok ``bekleme_s``
      boyunca beklenir (açılışta masaüstü servisten sonra gelebilir). Bulunursa pencere
      açılır ve ``wayland_display=<soket>`` döner; çağıran ortam değişkenini ayarlar.
    - Bulunamazsa (ya da ``XDG_RUNTIME_DIR`` yoksa) ``otomatik`` penceresiz devam eder
      (``Preview.NULL``), ``acik`` :class:`EkranHatasi` verir.

    Fonksiyon ortamı değiştirmez. Yalnızca bekleme başlarken bir bilgi satırı loglar
    (açılışta 30 s'lik gecikme journal'da görünsün diye).

    Args:
        mod: ``otomatik`` | ``acik`` | ``kapali`` (``ekran.mod``).
        ortam: Ortam değişkenleri (ör. ``os.environ``); ``WAYLAND_DISPLAY`` ve
            ``XDG_RUNTIME_DIR`` buradan okunur.
        soket: ``$XDG_RUNTIME_DIR`` altındaki Wayland soketinin adı (``ekran.soket``).
        bekleme_s: Soket için en çok bekleme süresi [s] (``ekran.wayland_bekleme_s``).
        saat: Monotonik saat [s].
        uyku: Uyku fonksiyonu [s].
        soket_var_mi: Soket kontrolü.

    Returns:
        Karar.

    Raises:
        ValueError: ``mod`` geçersizse ya da ``bekleme_s`` negatif/sonlu değilse.
        EkranHatasi: ``acik`` modunda soket bulunamazsa.
    """
    if mod not in EKRAN_MODLARI:
        raise ValueError(f"ekran modu {' | '.join(EKRAN_MODLARI)} olmalı, verilen: {mod!r}")
    if not math.isfinite(bekleme_s) or bekleme_s < 0:
        raise ValueError(f"bekleme_s sonlu ve ≥ 0 olmalı, verilen: {bekleme_s!r}")
    if mod == "kapali":
        return EkranKarari(False, None, "ekran: kapali; pencere açılmıyor")

    mevcut = ortam.get("WAYLAND_DISPLAY", "")
    if mevcut:
        return EkranKarari(True, None, f"WAYLAND_DISPLAY={mevcut} tanımlı; pencere açılıyor")

    calisma_klasoru = ortam.get("XDG_RUNTIME_DIR", "")
    if calisma_klasoru:
        yol = Path(calisma_klasoru) / soket
        _logger.info("Wayland soketi bekleniyor: %s (en çok %.0f s)", yol, bekleme_s)
        if _soketi_bekle(yol, bekleme_s, saat, uyku, soket_var_mi):
            return EkranKarari(True, soket, f"Wayland soketi bulundu: {yol}; pencere açılıyor")
        neden = f"Wayland soketi {bekleme_s:.0f} s içinde bulunamadı: {yol}"
    else:
        neden = f"XDG_RUNTIME_DIR tanımlı değil; Wayland soketi ({soket}) aranamadı"

    if mod == "acik":
        raise EkranHatasi(
            f"ekran: acik, ama pencere açılamıyor: {neden}. Masaüstünün (labwc) açık ve "
            "HDMI ekranın takılı olduğunu kontrol edin; penceresiz çalıştırmak için "
            "--ekran otomatik ya da --ekran kapali verin."
        )
    return EkranKarari(False, None, f"{neden}; penceresiz devam ediliyor (Preview.NULL)")
