"""Vision zinciri (m12) GG19: canli shadow karsilastirmasi, ucuz slotlar (spec §24b): B ayni
girdiyle her karede, PX4'e gitmez; fark durumda."""

import time

import pytest
from test_zincir_durum_ayar import ORTA, SITL, Calistirici, KutuAlgilayici, _ayar, _zincir

from vision.zincir.bloklar import OrtatepeM10Yon
from vision.zincir.canli_karsilastirma import SONRA
from vision.zincir.komut import istek_gonder
from vision.zincir.sozlesmeler import aci_deg

SABIT_YON = "def piksel_to_yon(u, v, kamera):\n    return (1.0, 0.0, 0.0)\n"
EN_AZ_GUVENLI = (
    "def sec(kutular, onceki):\n    return min(kutular, key=lambda k: k[4]) if kutular else None\n"
)
BOZUK_YON = (  # passes the trial (3 calls in its own process), then fails on every frame
    "CAGRI = [0]\n\n\ndef piksel_to_yon(u, v, kamera):\n    CAGRI[0] += 1\n"
    "    if CAGRI[0] > 3:\n        raise RuntimeError('bozuk')\n    return (1.0, 0.0, 0.0)\n"
)


def _iste(ayar, **istek):
    return istek_gonder(ayar["komut"]["adres"], istek, 5.0)


def _bekle(zincir, kosul, sure_s=10.0):
    son = time.monotonic() + sure_s
    while time.monotonic() < son:
        d = zincir.karsilastirma.durum()
        if kosul(d):
            return d
        time.sleep(0.05)
    raise AssertionError(zincir.karsilastirma.durum())


def test_pikselden_yon_b_ayni_kutudan_fark_durumda(tmp_path):
    ayar = _ayar(tmp_path)
    yol = tmp_path / "sabit_yon.py"
    yol.write_text(SABIT_YON)
    zincir = _zincir(tmp_path, ayar)
    beklenen = aci_deg(OrtatepeM10Yon(SITL).yon(ORTA), (1.0, 0.0, 0.0))
    with Calistirici(zincir):
        cevap = _iste(ayar, komut="compare", tur="canli", yuva="pikselden_yon", b=str(yol))
        assert cevap["tamam"] and cevap["karsilastirma"]["tur"] == "canli"
        d = _bekle(zincir, lambda d: d["metrikler"]["frames"] >= 10)
        assert d["durum"] == "calisiyor" and d["a"].startswith("ortatepe_m10")
        assert d["metrikler"]["fark_median_deg"] == pytest.approx(beklenen, abs=1e-3)
        assert d["son"]["b"] == [1.0, 0.0, 0.0] and d["metrikler"]["b_ms_median"] < 50
        assert zincir.sayaclar["hata"] == 0  # A untouched
        dur = _iste(ayar, komut="compare", tur="canli", yuva="pikselden_yon", b=None)
        assert dur["tamam"] and zincir.karsilastirma.durum()["durum"] == "durduruldu"


def test_hedef_secici_b_ayni_kutulardan_secer(tmp_path):
    ayar = _ayar(tmp_path)
    yol = tmp_path / "en_az.py"
    yol.write_text(EN_AZ_GUVENLI)
    zincir = _zincir(tmp_path, ayar, KutuAlgilayici(n=3))
    with Calistirici(zincir):
        assert _iste(ayar, komut="compare", tur="canli", yuva="hedef_secici", b=str(yol))["tamam"]
        d = _bekle(zincir, lambda d: d["metrikler"]["frames"] >= 10)
        assert d["metrikler"]["same_share"] == 0.0 and d["metrikler"]["iou_median"] == 0.0
        assert d["son"]["a_kutu"] == 2 and d["son"]["b_kutu"] == 0
        assert not _iste(ayar, komut="compare", tur="canli", yuva="hedef_secici", b="x")["tamam"]
        assert _iste(ayar, komut="compare", dur=True)["tamam"]


def test_bozucu_b_kendi_kuyruguyla(tmp_path):
    ayar = _ayar(tmp_path)
    zincir = _zincir(tmp_path, ayar)
    with Calistirici(zincir):
        cevap = _iste(ayar, komut="compare", tur="canli", yuva="bozucu", b="kusursuz_gecikmeli")
        assert cevap["tamam"], cevap
        d = _bekle(zincir, lambda d: d["metrikler"]["b_sent"] >= 10)
        m = d["metrikler"]
        assert m["a_sent"] >= 2.5 * m["b_sent"] and m["b_age_median_ms"] >= 130
        assert m["a_age_median_ms"] < 50 and m["common"] >= 1
    assert zincir.sayaclar["gonderilen"] == 0  # shadow: nothing to PX4


def test_algilayici_ve_gonderici_reddedilir_b_hatasi_ayi_etkilemez(tmp_path):
    ayar = _ayar(tmp_path)
    yol = tmp_path / "bozuk.py"
    yol.write_text(BOZUK_YON)
    zincir = _zincir(tmp_path, ayar)
    with Calistirici(zincir):
        cevap = _iste(ayar, komut="compare", tur="canli", yuva="algilayici", b="coco_onnx")
        assert not cevap["tamam"] and cevap["mesaj"] == SONRA
        assert not _iste(ayar, komut="compare", tur="canli", yuva="gonderici", b="x")["tamam"]
        assert _iste(ayar, komut="compare", tur="canli", yuva="pikselden_yon", b=str(yol))["tamam"]
        d = _bekle(zincir, lambda d: d["metrikler"]["frames"] >= 5)
        assert d["metrikler"]["b_errors"] >= d["metrikler"]["frames"] - 3
        assert d["son"]["b"] is None and "bozuk" in d["son"]["hata"]
        assert zincir.sayaclar["hata"] == 0 and zincir.son.karar == "gonder"
