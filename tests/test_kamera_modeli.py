"""Kamera modeli: ic parametre ve montaj dogrulamasi, optik -> govde FRD rotasyonu."""

import math

import numpy as np
import pytest

from vision.kamera_modeli import (
    EN_BOY_ORANI_TOLERANSI,
    KameraIcParametreleri,
    KameraMontaji,
    ic_parametreleri_olcekle,
    montaj_egimini_ayarla,
)

GECERLI_IC = {
    "genislik": 2304,
    "yukseklik": 1296,
    "fx": 1773.9,
    "fy": 1773.9,
    "cx": 1152.0,
    "cy": 648.0,
}


def optik_eksen_govdede(roll: float, pitch: float, yaw: float) -> np.ndarray:
    rotasyon = KameraMontaji(roll=roll, pitch=pitch, yaw=yaw).optikten_govdeye()
    return rotasyon @ np.array([0.0, 0.0, 1.0])


def test_gecerli_ic_parametreler_nesne_olusturur():
    ic = KameraIcParametreleri(**GECERLI_IC, distorsiyon=[0.1, -0.05, 0.001, 0.002, 0.01])

    matris = ic.kamera_matrisi()
    katsayilar = ic.distorsiyon_katsayilari()
    assert matris.dtype == np.float64
    assert matris.shape == (3, 3)
    np.testing.assert_array_equal(
        matris, [[1773.9, 0.0, 1152.0], [0.0, 1773.9, 648.0], [0.0, 0.0, 1.0]]
    )
    assert katsayilar.dtype == np.float64
    assert katsayilar.shape == (5,)
    assert KameraIcParametreleri(**GECERLI_IC).distorsiyon_katsayilari().shape == (0,)
    with pytest.raises(AttributeError):
        ic.fx = 1.0  # frozen


@pytest.mark.parametrize(
    ("alan", "deger"),
    [
        ("genislik", 0),
        ("yukseklik", -1),
        ("genislik", 2304.5),
        ("fx", 0.0),
        ("fy", -1773.9),
        ("fx", math.nan),
        ("cx", math.inf),
        ("cy", "648"),
        ("distorsiyon", [0.1, 0.0, 0.0]),
        ("distorsiyon", [0.1, math.nan, 0.0, 0.0]),
    ],
)
def test_gecersiz_ic_parametre_alan_adiyla_deger_hatasi_verir(alan, deger):
    with pytest.raises(ValueError, match=alan):
        KameraIcParametreleri(**{**GECERLI_IC, alan: deger})


@pytest.mark.parametrize(
    ("alan", "deger"),
    [
        ("roll", math.nan),
        ("pitch", math.inf),
        ("yaw", -math.inf),
        ("oteleme", (0.151, 0.0, math.nan)),
        ("oteleme", (0.151, 0.0)),
    ],
)
def test_gecersiz_montaj_alan_adiyla_deger_hatasi_verir(alan, deger):
    montaj = {"roll": 0.0, "pitch": -0.610865, "yaw": 0.0, "oteleme": (0.151, 0.0, 0.035)}
    with pytest.raises(ValueError, match=alan):
        KameraMontaji(**{**montaj, alan: deger})


def test_sifir_acida_optik_eksenler_govde_eksenlerine_denk_gelir():
    rotasyon = KameraMontaji(roll=0.0, pitch=0.0, yaw=0.0).optikten_govdeye()

    np.testing.assert_allclose(rotasyon @ [0.0, 0.0, 1.0], [1.0, 0.0, 0.0], atol=1e-12)
    np.testing.assert_allclose(rotasyon @ [1.0, 0.0, 0.0], [0.0, 1.0, 0.0], atol=1e-12)
    np.testing.assert_allclose(rotasyon @ [0.0, 1.0, 0.0], [0.0, 0.0, 1.0], atol=1e-12)


@pytest.mark.parametrize(
    ("roll", "pitch", "yaw", "beklenen"),
    [
        (0.0, -math.pi / 2, 0.0, [0.0, 0.0, 1.0]),
        (0.0, 0.0, math.pi / 2, [0.0, 1.0, 0.0]),
        (
            0.0,
            -0.610865,
            0.0,
            [math.cos(math.radians(35.0)), 0.0, math.sin(math.radians(35.0))],
        ),
    ],
)
def test_pitch_ve_yaw_optik_ekseni_bilinen_yone_cevirir(roll, pitch, yaw, beklenen):
    np.testing.assert_allclose(optik_eksen_govdede(roll, pitch, yaw), beklenen, atol=1e-6)


def test_pozitif_pitch_optik_ekseni_yukari_kaldirir():
    eksen = optik_eksen_govdede(0.0, math.radians(10.0), 0.0)

    assert eksen[2] < 0.0
    assert eksen[0] > 0.0


def test_rastgele_acilarda_rotasyon_ortonormal_ve_determinanti_bir():
    uretec = np.random.default_rng(10)
    for roll, pitch, yaw in uretec.uniform(-math.pi, math.pi, size=(20, 3)):
        rotasyon = KameraMontaji(roll=roll, pitch=pitch, yaw=yaw).optikten_govdeye()

        assert rotasyon.dtype == np.float64
        np.testing.assert_allclose(rotasyon.T @ rotasyon, np.eye(3), atol=1e-12)
        assert np.linalg.det(rotasyon) == pytest.approx(1.0, abs=1e-12)


def test_pozitif_roll_goruntu_eksenlerini_optik_eksen_etrafinda_dondurur():
    rotasyon = KameraMontaji(roll=math.pi / 2, pitch=0.0, yaw=0.0).optikten_govdeye()

    # Sutunlar: goruntu sagi (optik x) -> asagi (+z), goruntu asagisi (optik y) -> sol
    # (-y), optik eksen (optik z) -> ileri (+x, degismez).
    np.testing.assert_allclose(
        rotasyon, [[0.0, 0.0, 1.0], [0.0, -1.0, 0.0], [1.0, 0.0, 0.0]], atol=1e-12
    )
    # Kucuk pozitif roll'de de goruntu sagi asagi egilir (isaret kurali).
    kucuk = KameraMontaji(roll=math.radians(5.0), pitch=0.0, yaw=0.0).optikten_govdeye()
    assert (kucuk @ [1.0, 0.0, 0.0])[2] > 0.0


SIN35 = math.sin(math.radians(35.0))
COS35 = math.cos(math.radians(35.0))


@pytest.mark.parametrize(
    ("roll", "optik_eksen", "goruntu_sagi"),
    [
        (0.0, [0.0, COS35, SIN35], [-1.0, 0.0, 0.0]),
        (math.pi / 2, [0.0, COS35, SIN35], [0.0, -SIN35, COS35]),
    ],
    ids=["roll_0", "roll_arti_90"],
)
def test_birlesik_acilar_zyx_sirasiyla_once_yaw_sonra_pitch_sonra_roll(
    roll, optik_eksen, goruntu_sagi
):
    # Yaw +90 derece (saga bakis) ve 35 derece asagi egim: ZYX sirasinda optik eksen
    # yaw ile saga donmus halde asagi egilir; baska bir sirada (ornek XYZ) (0, 1, 0) olurdu.
    rotasyon = KameraMontaji(
        roll=roll, pitch=-math.radians(35.0), yaw=math.pi / 2
    ).optikten_govdeye()

    np.testing.assert_allclose(rotasyon @ [0.0, 0.0, 1.0], optik_eksen, atol=1e-12)
    np.testing.assert_allclose(rotasyon @ [1.0, 0.0, 0.0], goruntu_sagi, atol=1e-12)


# Nominal Pi/SITL profili (config/kamera/pi.yaml ile ayni degerler, burada deger olarak).
NOMINAL_IC = {
    "genislik": 2304,
    "yukseklik": 1296,
    "fx": 1773.925033,
    "fy": 1773.925033,
    "cx": 1152.0,
    "cy": 648.0,
}


def test_ic_parametreler_ana_akis_boyutuna_olceklenir():
    distorsiyon = (-0.12, 0.08, 0.0008, -0.0006, -0.02)
    ic = KameraIcParametreleri(**NOMINAL_IC, distorsiyon=distorsiyon)

    olcekli = ic_parametreleri_olcekle(ic, 1920, 1080)

    # s = 1920 / 2304 = 1080 / 1296 = 5 / 6; cx' = (1152 + 0.5) * 5 / 6 - 0.5.
    assert olcekli.genislik == 1920
    assert olcekli.yukseklik == 1080
    assert olcekli.fx == pytest.approx(1478.271, abs=1e-3)
    assert olcekli.fy == pytest.approx(1478.271, abs=1e-3)
    assert olcekli.cx == pytest.approx(959.917, abs=1e-3)
    assert olcekli.cy == pytest.approx(539.917, abs=1e-3)
    assert olcekli.distorsiyon == distorsiyon
    assert ic.genislik == 2304 and ic.cx == 1152.0  # girdi degismez


@pytest.mark.parametrize(
    ("genislik", "yukseklik", "eslesen"),
    [
        (1920, 1082, "1920x1082"),
        (1920, 1088, "1920x1088"),
        (1920, 0, "yukseklik"),
        (1920.0, 1080, "genislik"),
    ],
    ids=["fark_1_9e-3", "fark_7_4e-3_hizalama", "sifir_yukseklik", "kesirli_genislik"],
)
def test_en_boy_orani_toleransi_asilinca_deger_hatasi_verir(genislik, yukseklik, eslesen):
    ic = KameraIcParametreleri(**NOMINAL_IC)
    # 1920x1081: goreli olcek farki 1081 / 1080 - 1 ~ 9.3e-4, tolerans icinde.
    kabul = ic_parametreleri_olcekle(ic, 1920, 1081)
    assert kabul.yukseklik == 1081
    assert kabul.fy == pytest.approx(1773.925033 * 1081 / 1296)

    with pytest.raises(ValueError, match=eslesen) as hata:
        ic_parametreleri_olcekle(ic, genislik, yukseklik)

    if eslesen.startswith("1920x"):
        assert "2304x1296" in str(hata.value)
        assert f"{EN_BOY_ORANI_TOLERANSI:g}" in str(hata.value)


def test_montaj_egimi_yalnizca_pitchi_degistirir():
    montaj = KameraMontaji(roll=0.1, pitch=0.25, yaw=-0.2, oteleme=(0.151, 0.0, 0.035))

    egik = montaj_egimini_ayarla(montaj, 37.5)

    assert egik.pitch == pytest.approx(-math.radians(37.5), abs=1e-15)
    assert (egik.roll, egik.yaw, egik.oteleme) == (0.1, -0.2, (0.151, 0.0, 0.035))
    assert montaj.pitch == 0.25  # girdi degismez
    # 0 derece egimde pitch -0.0 degil 0.0 olur (log ve JSON'da "-0.0" gorunmez).
    assert math.copysign(1.0, montaj_egimini_ayarla(montaj, 0).pitch) == 1.0


@pytest.mark.parametrize("egim", [-0.1, 90.1, math.nan, math.inf, True, "35", None])
def test_gecersiz_montaj_egimi_deger_hatasi_verir(egim):
    montaj = KameraMontaji(roll=0.0, pitch=0.0, yaw=0.0)

    with pytest.raises(ValueError, match="egim_der"):
        montaj_egimini_ayarla(montaj, egim)
