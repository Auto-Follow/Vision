"""Letterbox: 640x640 model girişi, dolgu ve 640 px'ten kaynak piksele geri dönüş."""

import numpy as np
import pytest

from vision.letterbox import letterbox


@pytest.mark.parametrize("dolgu", [114, 0])
def test_lores_640x360_olcek_bir_ust_alt_dolgu_140(dolgu):
    kare = np.random.default_rng(0).integers(0, 256, (360, 640, 3), dtype=np.uint8)

    giris, parametreler = letterbox(kare, dolgu)

    assert giris.shape == (640, 640, 3)
    assert giris.dtype == np.uint8
    assert giris.flags["C_CONTIGUOUS"]
    assert parametreler.olcek == 1.0
    assert (parametreler.dolgu_x, parametreler.dolgu_y) == (0, 140)
    assert np.array_equal(giris[140:500], kare)
    assert np.all(giris[:140] == dolgu)
    assert np.all(giris[500:] == dolgu)


@pytest.mark.parametrize(
    ("genislik", "yukseklik", "kutu", "beklenen_dolgu"),
    [
        # Ana akış boyutu: ölçek 1/3, dolgu 140 / 140.
        (1920, 1080, (300, 450, 900, 783), (140, 140)),
        # Tek sayılı dolgu (279 px): üstte 139, altta 140.
        (640, 361, (17, 3, 401, 360), (139, 140)),
    ],
)
def test_bilinen_kutu_gidis_donus_1_px_icinde(genislik, yukseklik, kutu, beklenen_dolgu):
    # Kaynak karede kutuyu boya, letterbox'ta piksellerini bul, kaynağa geri çevir.
    x1, y1, x2, y2 = kutu
    kare = np.zeros((yukseklik, genislik, 3), dtype=np.uint8)
    kare[y1:y2, x1:x2] = 255

    giris, parametreler = letterbox(kare, 114)

    ust_dolgu, alt_dolgu = beklenen_dolgu
    assert giris.shape == (640, 640, 3)
    assert parametreler.dolgu_y == ust_dolgu
    assert np.all(giris[:ust_dolgu] == 114)
    assert np.all(giris[640 - alt_dolgu :] == 114)
    assert not np.any(giris[ust_dolgu : 640 - alt_dolgu] == 114)

    satirlar, sutunlar = np.nonzero(giris[:, :, 0] > 127)
    # Piksel indisi -> sürekli kenar koordinatı: kutu [ilk, son + 1).
    gx = np.array([sutunlar.min(), sutunlar.max() + 1], dtype=np.float64)
    gy = np.array([satirlar.min(), satirlar.max() + 1], dtype=np.float64)
    kx, ky = parametreler.kaynaga_cevir(gx, gy)

    assert np.allclose(kx, [x1, x2], atol=1.0)
    assert np.allclose(ky, [y1, y2], atol=1.0)


@pytest.mark.parametrize(
    "kare",
    [
        np.zeros((360, 640), dtype=np.uint8),
        np.zeros((360, 640, 4), dtype=np.uint8),
        np.zeros((360, 640, 3), dtype=np.float32),
        np.zeros((0, 640, 3), dtype=np.uint8),
    ],
)
def test_beklenmeyen_kare_acik_hata(kare):
    with pytest.raises(ValueError, match="kare"):
        letterbox(kare, 114)
