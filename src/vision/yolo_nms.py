"""YOLOv8 HEF'inin "HAILO NMS BY CLASS" çıktısını ayrıştırır ve kutuları ana akışa çevirir.

Hailo Model Zoo v2.18.0 YOLOv8 HEF'lerinde NMS çipin sonrasında HailoRT'de yapılır;
``InferVStreams.infer`` bir kare için 80 elemanlı (COCO sınıfı başına bir) liste verir.
Her eleman ``(N, 5)`` dizidir: ``y_min, x_min, y_max, x_max, skor``; koordinatlar 640x640
model girişine göre ``[0..1]`` normalizedir. Kare başına kutu sınırı burada yoktur (HEF en
çok 100 kutu verir). Toplu (batch) boyut çağıranda ayıklanır: ayrıştırıcıya tek karenin
80'lik listesi verilir.

Son işleme iki adımdır:

1. :func:`nms_ayristir`: yapıyı doğrular, yalnızca istenen sınıfı alır ve ``skor >= esik``
   olanları tutar.
2. :func:`ana_akisa_donustur`: normalize → 640 px → dolgu çıkarılır, ölçeğe bölünür → lores
   pikseli → ana akış/lores oranıyla çarpılır → ana akış (kayıt) pikseli. Kutular görüntü
   sınırına kırpılır, alanı sıfır olanlar atılır, sonuç conf'a göre azalan sıradadır.

Piksel kuralı varsayımdır (ortak spec madde 3, 4, 5 yazılmadı): OpenCV görüntü düzlemi,
orijin sol üst, x sağa, y aşağı; ``x1, y1, x2, y2`` sürekli köşe koordinatıdır,
``0 <= x <= genişlik``. Lores ve ana akışın aynı görüş alanını gösterdiği (aynı request,
ISP ölçeklemesi) varsayılır; Pi'de ``ScalerCrop`` ile doğrulanacak.

Saf modüldür: donanım, dosya veya global durum kullanmaz; NumPy kullanır.
"""

from collections.abc import Sequence
from dataclasses import dataclass

import numpy as np

from vision.letterbox import LetterboxParametreleri
from vision.tespit_ayarlari import COCO_SINIF_SAYISI

# Satır düzeni: y_min, x_min, y_max, x_max, skor.
_SUTUN_SAYISI: int = 5
_Y_MIN, _X_MIN, _Y_MAX, _X_MAX, _SKOR = range(_SUTUN_SAYISI)


class NmsBicimHatasi(ValueError):  # noqa: N818 - Türkçe adlandırma, "Error" eki yok
    """NMS çıktısının yapısı beklenen "HAILO NMS BY CLASS" biçimine uymuyor."""


@dataclass(frozen=True)
class Kutu:
    """Ana akış (kayıt) pikseli cinsinden bir tespit kutusu.

    Koordinatlar OpenCV görüntü düzlemindedir (orijin sol üst, x sağa, y aşağı); bu
    piksel kuralı varsayımdır, ICD değildir.

    Attributes:
        x1, y1: Sol üst köşe [ana akış pikseli].
        x2, y2: Sağ alt köşe [ana akış pikseli]; ``x2 > x1``, ``y2 > y1``.
        cx, cy: Kutu merkezi [ana akış pikseli].
        conf: Model skoru [0..1].
    """

    x1: float
    y1: float
    x2: float
    y2: float
    cx: float
    cy: float
    conf: float


def nms_ayristir(cikti: Sequence[np.ndarray], sinif: int, esik: float) -> np.ndarray:
    """Tek karenin NMS çıktısından ``sinif`` sınıfının ``skor >= esik`` satırlarını alır.

    Skor, çıktının kendi kayan nokta tipinde (Hailo'da float32) eşikle karşılaştırılır;
    böylece eşiğe eşit bir skor (ör. float32 0.7) tip dönüşümü yüzünden atılmaz. Sonlu
    olmayan (NaN/Inf) değer içeren satırlar atılır. Satırların sırası korunur.

    Args:
        cikti: 80 elemanlı liste; her eleman ``(N, 5)`` = ``y_min, x_min, y_max, x_max,
            skor``, 640x640 girişe göre normalize [0..1].
        sinif: COCO sınıf indeksi [0..79]; 0 = person.
        esik: Skor eşiği [0..1].

    Returns:
        ``(K, 5)`` float64 dizi; sütun düzeni girdiyle aynıdır. Tespit yoksa ``(0, 5)``.

    Raises:
        NmsBicimHatasi: Sınıf sayısı 80 değilse ya da bir eleman ``(N, 5)`` kayan noktalı
            dizi değilse (normalize olmayan nicemlenmiş çıktı da reddedilir).
        ValueError: ``sinif`` veya ``esik`` aralık dışındaysa.
    """
    if not 0 <= sinif < COCO_SINIF_SAYISI:
        raise ValueError(f"sinif 0..{COCO_SINIF_SAYISI - 1} olmalı, verilen: {sinif}")
    if not 0.0 <= esik <= 1.0:
        raise ValueError(f"esik 0..1 olmalı, verilen: {esik}")
    if len(cikti) != COCO_SINIF_SAYISI:
        raise NmsBicimHatasi(
            f"NMS çıktısında {COCO_SINIF_SAYISI} sınıf bekleniyordu, {len(cikti)} geldi "
            "(toplu boyut ayıklandı mı, HEF NMS'li bir YOLOv8 mi?)"
        )
    # Yalnızca bir sınıf kullanılsa da bütün yapı doğrulanır: yanlış HEF ya da çıktı
    # biçimi ilk karede açık hatayla yakalanır.
    for indeks, eleman in enumerate(cikti):
        dizi = np.asarray(eleman)
        if (
            dizi.ndim != 2
            or dizi.shape[1] != _SUTUN_SAYISI
            or not np.issubdtype(dizi.dtype, np.floating)
        ):
            raise NmsBicimHatasi(
                f"NMS çıktısında sınıf {indeks} (N, {_SUTUN_SAYISI}) kayan noktalı dizi "
                f"olmalı, gelen şekil {dizi.shape}, tip {dizi.dtype}"
            )
    secilen = np.asarray(cikti[sinif])

    skor = secilen[:, _SKOR]
    tutulan = (skor >= np.asarray(esik).astype(skor.dtype)) & np.all(np.isfinite(secilen), axis=1)
    return secilen[tutulan].astype(np.float64)


def ana_akisa_donustur(
    tespitler: np.ndarray,
    letterbox: LetterboxParametreleri,
    ana_boyut: tuple[int, int],
) -> list[Kutu]:
    """Normalize tespitleri ana akış pikseline çevirir, kırpar, süzer ve sıralar.

    Zincir: normalize → ``letterbox.giris_boyutu`` px → dolgu çıkarılır, ölçeğe bölünür →
    lores pikseli → ana akış/lores oranıyla çarpılır → ana akış pikseli. Lores boyutu
    ``letterbox``'taki gerçek kare boyutundan, ana akış boyutu ``ana_boyut``'tan alınır;
    sabit değer kullanılmaz (hizalama boyutları değiştirebilir). Kutular
    ``[0, genişlik] x [0, yükseklik]`` aralığına kırpılır; kırpma sonrası genişliği ya da
    yüksekliği sıfır (veya negatif) olanlar atılır. ``cx, cy`` kırpılmış kutunun merkezidir.

    Args:
        tespitler: :func:`nms_ayristir` çıktısı, ``(K, 5)`` normalize.
        letterbox: Kareye uygulanan letterbox'ın parametreleri.
        ana_boyut: Gerçek ana akış boyutu ``(genişlik, yükseklik)`` [piksel]
            (``camera_configuration()``'dan okunan).

    Returns:
        :class:`Kutu` listesi, ``conf``'a göre azalan sırada (eşitlerde girdi sırası korunur).

    Raises:
        ValueError: ``tespitler`` ``(K, 5)`` değilse ya da ``ana_boyut`` pozitif değilse.
    """
    tespitler = np.asarray(tespitler, dtype=np.float64)
    if tespitler.ndim != 2 or tespitler.shape[1] != _SUTUN_SAYISI:
        raise ValueError(f"tespitler (K, {_SUTUN_SAYISI}) olmalı, verilen şekil {tespitler.shape}")
    ana_genislik, ana_yukseklik = ana_boyut
    if ana_genislik <= 0 or ana_yukseklik <= 0:
        raise ValueError(f"ana_boyut pozitif olmalı, verilen: {ana_boyut}")

    giris = letterbox.giris_boyutu
    lores_x, lores_y = letterbox.kaynaga_cevir(
        tespitler[:, [_X_MIN, _X_MAX]] * giris, tespitler[:, [_Y_MIN, _Y_MAX]] * giris
    )
    ana_x = np.clip(lores_x * (ana_genislik / letterbox.kaynak_genislik), 0.0, ana_genislik)
    ana_y = np.clip(lores_y * (ana_yukseklik / letterbox.kaynak_yukseklik), 0.0, ana_yukseklik)

    alanli = (ana_x[:, 1] > ana_x[:, 0]) & (ana_y[:, 1] > ana_y[:, 0])
    sira = [i for i in np.argsort(-tespitler[:, _SKOR], kind="stable") if alanli[i]]
    return [
        Kutu(
            x1=float(ana_x[i, 0]),
            y1=float(ana_y[i, 0]),
            x2=float(ana_x[i, 1]),
            y2=float(ana_y[i, 1]),
            cx=float((ana_x[i, 0] + ana_x[i, 1]) / 2),
            cy=float((ana_y[i, 0] + ana_y[i, 1]) / 2),
            conf=float(tespitler[i, _SKOR]),
        )
        for i in sira
    ]
