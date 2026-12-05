"""YOLO NMS çıktısı: "HAILO NMS BY CLASS" ayrıştırma ve ana akış pikseline geri dönüşüm.

Hailo çıktısı sentetik olarak üretilir: 80 sınıflı liste, her eleman (N, 5) float32
``y_min, x_min, y_max, x_max, skor`` (640x640 girişe göre normalize).
"""

import numpy as np
import pytest

from vision.letterbox import letterbox
from vision.yolo_nms import NmsBicimHatasi, ana_akisa_donustur, nms_ayristir


def _bos_cikti():
    return [np.zeros((0, 5), dtype=np.float32) for _ in range(80)]


def _normalize(lores_kutu, dolgu_y=140):
    """640x360 lores pikselinden (ölçek 1) normalize Hailo satırına: y_min, x_min, y_max, x_max."""
    x1, y1, x2, y2 = lores_kutu
    return [(y1 + dolgu_y) / 640, x1 / 640, (y2 + dolgu_y) / 640, x2 / 640]


@pytest.mark.parametrize("esik", [0.4, 0.7])
def test_yalnizca_sinif_0_alinir_esige_esit_skor_tutulur(esik):
    cikti = _bos_cikti()
    alti = np.nextafter(np.float32(esik), np.float32(0))
    cikti[0] = np.array(
        [
            [0.1, 0.1, 0.2, 0.2, esik],
            [0.3, 0.3, 0.4, 0.4, alti],
            [0.5, 0.5, 0.6, 0.6, 0.95],
        ],
        dtype=np.float32,
    )
    cikti[1] = np.array([[0.1, 0.1, 0.9, 0.9, 0.99]], dtype=np.float32)
    cikti[79] = np.array([[0.2, 0.2, 0.8, 0.8, 0.98]], dtype=np.float32)

    tespitler = nms_ayristir(cikti, sinif=0, esik=esik)

    assert tespitler.shape == (2, 5)
    assert np.allclose(tespitler[:, 4], [np.float32(esik), np.float32(0.95)])
    assert np.allclose(tespitler[:, 0], [0.1, 0.5])


def test_bos_cikti_bos_liste_verir():
    _, parametreler = letterbox(np.zeros((360, 640, 3), dtype=np.uint8), 114)

    tespitler = nms_ayristir(_bos_cikti(), sinif=0, esik=0.4)

    assert tespitler.shape == (0, 5)
    assert ana_akisa_donustur(tespitler, parametreler, (1920, 1080)) == []


def _yanlis_sekilli(sinif, eleman):
    cikti = _bos_cikti()
    cikti[sinif] = eleman
    return cikti


@pytest.mark.parametrize(
    "cikti",
    [
        [np.zeros((0, 5), dtype=np.float32) for _ in range(79)],
        [_bos_cikti()],  # toplu (batch) boyut ayıklanmamış
        _yanlis_sekilli(0, np.zeros((2, 4), dtype=np.float32)),
        _yanlis_sekilli(5, np.zeros((5,), dtype=np.float32)),
        _yanlis_sekilli(3, np.zeros((1, 5, 1), dtype=np.float32)),
        np.zeros((80, 5), dtype=np.float32),
    ],
)
def test_bozuk_yapi_acik_hata_verir(cikti):
    with pytest.raises(NmsBicimHatasi, match="NMS"):
        nms_ayristir(cikti, sinif=0, esik=0.4)


@pytest.mark.parametrize("ana_boyut", [(1920, 1080), (1280, 720)])
def test_geri_donusum_kirpar_alansizi_atar_conf_sirali(ana_boyut):
    _, parametreler = letterbox(np.zeros((360, 640, 3), dtype=np.uint8), 114)
    oran_x, oran_y = ana_boyut[0] / 640, ana_boyut[1] / 360
    tespitler = np.array(
        [
            # İçeride: lores x 64..192, y 36..108.
            _normalize((64, 36, 192, 108)) + [0.5],
            # Üst dolguya ve sağ kenarın dışına taşar: lores y -40 -> 0, x 700 -> 640.
            _normalize((600, -40, 700, 200)) + [0.9],
            # Tamamen üst dolguda: kırpılınca alanı sıfır olur, atılır.
            [10 / 640, 0.1, 130 / 640, 0.3, 0.95],
            # Ters köşeli (x2 < x1): atılır.
            _normalize((300, 50, 250, 90)) + [0.8],
        ],
        dtype=np.float32,
    )

    kutular = ana_akisa_donustur(tespitler, parametreler, ana_boyut)

    assert [k.conf for k in kutular] == pytest.approx([0.9, 0.5])
    tasan, icerideki = kutular
    assert (tasan.x1, tasan.y1, tasan.x2, tasan.y2) == pytest.approx(
        (600 * oran_x, 0.0, ana_boyut[0], 200 * oran_y), abs=1e-3
    )
    assert (tasan.cx, tasan.cy) == pytest.approx(
        ((600 * oran_x + ana_boyut[0]) / 2, 100 * oran_y), abs=1e-3
    )
    assert (icerideki.x1, icerideki.y1, icerideki.x2, icerideki.y2) == pytest.approx(
        (64 * oran_x, 36 * oran_y, 192 * oran_x, 108 * oran_y), abs=1e-3
    )
    assert (icerideki.cx, icerideki.cy) == pytest.approx((128 * oran_x, 72 * oran_y), abs=1e-3)
