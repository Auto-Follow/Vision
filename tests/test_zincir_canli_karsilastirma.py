"""Vision zinciri (m12) GG19: canli shadow karsilastirmasi, ucuz slotlar (spec §24b): B ayni
girdiyle her karede, PX4'e gitmez; fark durumda."""

import time

import pytest
from test_zincir_durum_ayar import ORTA, SITL, Calistirici, KutuAlgilayici, _ayar, _zincir

from vision.zincir.bloklar import OrtatepeM10Yon
from vision.zincir.canli_karsilastirma import SONRA
from vision.zincir.komut import istek_gonder
from vision.zincir.sozlesmeler import Kutu, aci_deg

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
        assert d["durum"] == "calisiyor" and d["a"].startswith("govde_dogrultusu")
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
        cevap = _iste(ayar, komut="compare", tur="canli", yuva="bozucu", b="ground_truth_gecikmeli")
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


# --- r3 O2 (GG25): live B never delays A's decision ------------------------------------------

PINHOLE = (
    "    x, y, z = 1.0, (u - kamera['cx']) / kamera['fx'], (v - kamera['cy']) / kamera['fy']\n"
    "    n = math.sqrt(x * x + y * y + z * z)\n"
    "    return (x / n, y / n, z / n)\n"
)
UYUYAN_YON = (  # 150 ms a call: slower than the 100 ms between the frames of the fake trial
    "import math\nimport time\n\n\ndef piksel_to_yon(u, v, kamera):\n    time.sleep(0.15)\n"
    + PINHOLE
)
MESGUL_YON = (  # 150 ms of a busy CPU a call (a pure Python block that thinks hard)
    "import math\nimport time\n\n\ndef piksel_to_yon(u, v, kamera):\n"
    "    t0 = time.perf_counter()\n    while time.perf_counter() - t0 < 0.15:\n        pass\n"
    + PINHOLE
)
TAKILAN_YON = (  # passes the trial (3 calls in its own process), then never answers
    "import math\nCAGRI = [0]\n\n\ndef piksel_to_yon(u, v, kamera):\n    CAGRI[0] += 1\n"
    "    while CAGRI[0] > 3:\n        pass\n" + PINHOLE
)


def _gercek_zamanli_oynatma(tmp_path, ad, b=None):
    """A real-time playback of the fake trial (10 FPS) with the ground truth preset; B (a file)
    compared live on Pikselden yön. (frames worked, ages of A's decisions [ms], live metrics)."""
    from sahte_deneme import sahte_deneme

    from vision.zincir import ana
    from vision.zincir.canli_karsilastirma import CanliKarsilastirma
    from vision.zincir.kayittan import oynatma_ayari

    klasor = sahte_deneme(tmp_path / ad, n=20)
    ayar = oynatma_ayari(klasor, hiz="gercek", bitince="cik", kayit=str(tmp_path / f"kayit_{ad}"))
    zincir = ana.zincir_kur(ayar)
    kareler, yaslar, metrikler = 0, [], None
    try:
        if b is not None:
            k = CanliKarsilastirma.kur(zincir, "pikselden_yon", str(b))
            son = time.monotonic() + 20
            while k.durum_adi == "sinaniyor" and time.monotonic() < son:
                time.sleep(0.02)
            assert k.durum_adi == "calisiyor", k.mesaj
            zincir.karsilastirma = k
        zincir.kaynak.ac()
        while not zincir.kaynak.bitti():
            s = zincir.adim(0.05)
            if s is not None:
                kareler += 1
                if s.karar in ("gonder", "yok"):
                    yaslar.append(s.yas_ms)
        if b is not None:
            metrikler = zincir.karsilastirma.metrikler()
    finally:
        zincir.kapat()
    return kareler, yaslar, metrikler


@pytest.mark.parametrize("dosya", [UYUYAN_YON, MESGUL_YON], ids=["uyuyan", "mesgul"])
def test_yavas_b_ayin_karar_yasini_ve_karelerini_degistirmez(tmp_path, dosya):
    import statistics

    yol = tmp_path / "yavas_yon.py"
    yol.write_text(dosya)
    kareler_0, yaslar_0, _ = _gercek_zamanli_oynatma(tmp_path, "b_yok")
    kareler_b, yaslar_b, m = _gercek_zamanli_oynatma(tmp_path, "b_var", yol)
    assert kareler_b == kareler_0 == 20  # no frame dropped because of B
    assert statistics.median(yaslar_b) - statistics.median(yaslar_0) < 5.0, (yaslar_0, yaslar_b)
    assert max(yaslar_b) < 30.0, yaslar_b  # an old B-in-A's-frame added its 150 ms here
    assert m["frames"] >= 3 and m["b_skipped"] >= 5 and m["b_ms_median"] >= 140, m


def test_takilan_b_kapatilir_a_surer(tmp_path):
    ayar = _ayar(tmp_path)
    yol = tmp_path / "takilan.py"
    yol.write_text(TAKILAN_YON)
    zincir = _zincir(tmp_path, ayar)
    with Calistirici(zincir):
        assert _iste(ayar, komut="compare", tur="canli", yuva="pikselden_yon", b=str(yol))["tamam"]
        d = _bekle(zincir, lambda d: d["durum"] == "hata", sure_s=15)
        assert "cevap vermedi" in d["mesaj"], d
        once = zincir.sayaclar["islenen"]
        time.sleep(0.3)
        assert zincir.sayaclar["islenen"] > once and zincir.son.karar == "gonder"  # A goes on
        surec = zincir.karsilastirma.blok.surec
        surec.join(3.0)  # closed in a thread: the loop never waits for it
        assert not surec.is_alive()  # the hung process is closed


# --- r3 O1 (GG25): live B is built from its section, with the section's AYARLAR values ----------


class YarimGuvenli:
    """One box of confidence 0.5 in every frame."""

    ad = "yarim_guvenli"
    kare_gerekli = False

    def algila(self, kare):
        return [Kutu(ORTA.u0, ORTA.v0, ORTA.u1, ORTA.v1, 0.5)]


def _kendi_preseti(ev, secici_ayari, yon_ayari):
    """The user's own preset 'benim' (as Farklı kaydet writes it): two templates with AYARLAR."""
    import shutil

    import yaml

    from vision.zincir.tarif import depo_koku

    sablonlar = depo_koku() / "ornek_bloklar" / "sablonlar"
    secici, yon = ev / "secici_benim.py", ev / "yon_benim.py"
    shutil.copy(sablonlar / "hedef_secici.py", secici)
    shutil.copy(sablonlar / "pikselden_yon.py", yon)
    klasor = ev / "auto-follow-kayitlar" / "tarifler"
    klasor.mkdir(parents=True)
    veri = {
        "ad": "benim",
        "profil": "sim",
        "hedef_secici": {"tur": "dosya", "yol": str(secici), "ayarlar": secici_ayari},
        "pikselden_yon": {"tur": "dosya", "yol": str(yon), "ayarlar": yon_ayari},
    }
    (klasor / "benim.yaml").write_text(yaml.safe_dump(veri))
    return veri


@pytest.fixture
def ev(tmp_path, monkeypatch):
    ev = tmp_path / "ev"
    ev.mkdir()
    monkeypatch.setenv("HOME", str(ev))
    return ev


def test_b_bolumun_ayarlariyla_zincirdeki_gibi_kurulur(tmp_path, ev):
    from vision.zincir import ana

    veri = _kendi_preseti(ev, {"en_az_guven": 0.8}, {"egim_duzeltme_deg": 5.0})
    ayar = _ayar(tmp_path)
    zincir = _zincir(tmp_path, ayar, YarimGuvenli())
    zincirdeki = ana.YONLER["dosya"]({**ayar, "pikselden_yon": veri["pikselden_yon"]}, None)
    with Calistirici(zincir):
        # Hedefi seç: benim's selector looks only at boxes of confidence >= 0.8: no target here
        assert _iste(ayar, komut="compare", tur="canli", yuva="hedef_secici", b="benim")["tamam"]
        d = _bekle(zincir, lambda d: d["metrikler"]["frames"] >= 5)
        assert d["son"]["a_kutu"] == 0 and d["son"]["b_kutu"] is None, d
        assert _iste(ayar, komut="compare", dur=True)["tamam"]
        # Pikselden yön: benim's block with egim_duzeltme_deg 5, as the chain builds it
        assert _iste(ayar, komut="compare", tur="canli", yuva="pikselden_yon", b="benim")["tamam"]
        d = _bekle(zincir, lambda d: d["metrikler"]["frames"] >= 5)
        assert aci_deg(d["son"]["b"], zincirdeki.yon(ORTA)) < 1e-4, d


def test_b_nin_sinir_disi_ayari_zincirdeki_gibi_reddedilir(tmp_path, ev):
    _kendi_preseti(ev, {"en_az_guven": 1.5}, {"egim_duzeltme_deg": 0.0})
    ayar = _ayar(tmp_path)
    zincir = _zincir(tmp_path, ayar, YarimGuvenli())
    with Calistirici(zincir):
        assert _iste(ayar, komut="compare", tur="canli", yuva="hedef_secici", b="benim")["tamam"]
        d = _bekle(zincir, lambda d: d["durum"] == "hata")
        assert "en_az_guven 0 ile 1 arasında olmalı" in d["mesaj"], d
        assert zincir.son.karar == "gonder"  # A untouched


# --- r3 D8 (GG25): Hedefi seç's B finds its direction with its own copy of A's block ------------

DURUMLU_YON = (  # keeps the count of its calls: the n-th call's direction is turned by 0.01 n deg
    "import math\nCAGRI = [0]\n\n\ndef piksel_to_yon(u, v, kamera):\n    CAGRI[0] += 1\n"
    "    a = math.radians(0.01 * CAGRI[0])\n    return (math.cos(a), math.sin(a), 0.0)\n"
)


def _cagri_sayisi(yon):
    """The call of DURUMLU_YON that gave this direction."""
    import math

    return round(math.degrees(math.atan2(yon[1], yon[0])) / 0.01)


def test_hedef_secici_b_a_nin_yon_blogunun_durumuna_karismaz(tmp_path):
    from vision.zincir.bloklar import DosyaYon, kamera_sozlugu

    ayar = _ayar(tmp_path)
    yon, secici = tmp_path / "durumlu_yon.py", tmp_path / "en_az.py"
    yon.write_text(DURUMLU_YON)
    secici.write_text(EN_AZ_GUVENLI)
    zincir = _zincir(tmp_path, ayar, KutuAlgilayici(n=3))
    zincir.yon_blogu = DosyaYon(str(yon), kamera_sozlugu(SITL))  # A: a block that keeps a state
    with Calistirici(zincir):
        assert _iste(ayar, komut="compare", tur="canli", yuva="hedef_secici", b=str(secici))[
            "tamam"
        ]
        d = _bekle(zincir, lambda d: d["metrikler"]["frames"] >= 20)
        s = zincir.son
        # A's block was called once a frame, by A alone: B's box never went into A's state
        assert _cagri_sayisi(s.yon_bu) == s.kare.kare_no, (s.kare.kare_no, s.yon_bu)
        assert d["son"]["b_kutu"] == 0 and d["son"]["b"] is not None  # B's copy gave a direction
        zincir.yon_blogu = OrtatepeM10Yon(SITL)  # another block in A's slot: the copy is stale
        d = _bekle(zincir, lambda d: d["durum"] == "hata")
        assert "Pikselden yön bloğu değişti" in d["mesaj"], d


# --- r3 D7 (GG25): A is the block in the slot now ------------------------------------------------


def test_bozucu_a_degisince_karsilastirma_yeni_a_yi_izler(tmp_path):
    ayar = _ayar(tmp_path)
    zincir = _zincir(tmp_path, ayar)
    with Calistirici(zincir):
        cevap = _iste(ayar, komut="compare", tur="canli", yuva="bozucu", b="ground_truth_gecikmeli")
        assert cevap["tamam"], cevap
        _bekle(zincir, lambda d: d["metrikler"]["a_sent"] >= 10)
        assert _iste(ayar, komut="ayar", ad="gecikme_ms", deger=100)["tamam"]
        d = _bekle(zincir, lambda d: d["a"] == "gecikme 100 ms, her 1" and d["metrikler"]["a_sent"])
        d = _bekle(zincir, lambda d: d["metrikler"]["a_sent"] >= 10)
        # the window has only the new A: its age is the new delay, not the old 0 ms
        assert 95 <= d["metrikler"]["a_age_median_ms"] <= 130, d
