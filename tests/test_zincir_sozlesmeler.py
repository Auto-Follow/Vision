"""Vision zinciri (m12) GG1: blok sozlesmeleri — kutu ve yon denetimi."""

import math

import numpy as np
import pytest

from vision.zincir.sozlesmeler import Kutu, aci_deg, kutu_denetle, yon_denetle

G, Y = 2304, 1296


@pytest.mark.parametrize(
    ("deger", "gecerli"),
    [
        ((100.0, 200.0, 300.0, 600.0, 0.9), True),
        ((0, 0, G, Y, 1.0), True),  # the whole picture, integers
        (np.array([10.0, 10.0, 11.0, 11.0, 0.0]), True),  # 1 px is the smallest box
        (Kutu(1.0, 2.0, 3.0, 4.0, 0.5), True),
        ((10.0, 10.0, 10.5, 50.0, 0.5), False),  # narrower than 1 px
        ((-1.0, 10.0, 50.0, 50.0, 0.5), False),  # left of the picture
        ((10.0, 10.0, G + 1.0, 50.0, 0.5), False),  # right of the picture
        ((10.0, 10.0, 50.0, Y + 0.5, 0.5), False),  # below the picture
        ((10.0, 10.0, 50.0, 50.0, 1.2), False),  # confidence above 1
        ((10.0, math.nan, 50.0, 50.0, 0.5), False),
        ((10.0, 10.0, math.inf, 50.0, 0.5), False),
        ((10.0, 10.0, 50.0, 50.0), False),  # four numbers
        ("10 10 50 50 0.5", False),
        ((10.0, 10.0, 50.0, "50", 0.5), False),
        ((True, 10.0, 50.0, 50.0, 0.5), False),
    ],
)
def test_kutu_denetle(deger, gecerli):
    if gecerli:
        kutu = kutu_denetle(deger, G, Y)
        assert isinstance(kutu, Kutu)
        assert kutu.u1 - kutu.u0 >= 1.0
    else:
        with pytest.raises(ValueError, match="kutu"):
            kutu_denetle(deger, G, Y)


def test_yon_denetle_birim_uzunluk_ve_red():
    x, y, z = yon_denetle((0.6, 0.0, 0.8))
    assert (x, y, z) == pytest.approx((0.6, 0.0, 0.8))
    # within the tolerance the direction is accepted and normalized
    d = yon_denetle(np.array([1.0005, 0.0, 0.0]))
    assert math.hypot(*d) == pytest.approx(1.0, abs=1e-12)
    for yanlis in [(math.nan, 0.0, 0.0), (0.9, 0.0, 0.0), (0.0, 0.0, 0.0), (1.0, 0.0), "x y z"]:
        with pytest.raises(ValueError, match="yön"):
            yon_denetle(yanlis)
    # the angle helper the shadow comparison uses
    assert aci_deg((1.0, 0.0, 0.0), (0.0, 1.0, 0.0)) == pytest.approx(90.0)
    assert aci_deg((1.0, 0.0, 0.0), (1.0, 0.0, 0.0)) == pytest.approx(0.0)
