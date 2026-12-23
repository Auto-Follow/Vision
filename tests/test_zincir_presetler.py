"""Vision zinciri (m12) GG12: preset'ler (config/tarifler/; kodda "tarif"). Her preset yuklenir ve
shadow mode'da baslar, slotlarinin secenekleri katalogda var; ground truth preset'i (kusursuz)
sim_yon_paylas'in bes isi; "ne degisir" ozeti (tarif_farki, tasarim r5)."""

import pytest

from vision.zincir import ana
from vision.zincir.katalog import katalog_oku
from vision.zincir.slotlar import SLOTLAR, TEK_SECENEK
from vision.zincir.tarif import ayar_kur, dosya_oku, tarif_bul, tarif_listesi
from vision.zincir.tarif_farki import TURLER, tarif_farki

# the presets of the design's list (tasarim 4.7) that are the chain's, and the m10 one (spec §17)
TASARIM_PRESETLERI = (
    "kusursuz",
    "kusursuz_gecikmeli",
    "kusursuz_kutu_m10",
    "coco_onnx",
    "v01_onnx",
    "v02_onnx",
)


def _ayar(ad: str) -> dict:
    return ayar_kur(tarif_bul(ad))


def _secenek(ayar: dict, slot: str) -> str:
    return TEK_SECENEK[slot] if slot in TEK_SECENEK else ayar[slot]["tur"]


def test_her_preset_yuklenir_ve_secenekleri_katalogda():
    adlar = tarif_listesi()
    assert set(TASARIM_PRESETLERI) <= set(adlar)
    katalog = katalog_oku()
    for ad in adlar:
        ayar = _ayar(ad)
        assert ayar["kip"] == "golge", f"{ad}: git'teki preset'ler shadow mode'da başlar"
        for slot in SLOTLAR:
            secenek = next(
                (s for s in katalog[slot]["options"] if s["option"] == _secenek(ayar, slot)), None
            )
            assert secenek is not None, (ad, slot, _secenek(ayar, slot))
            kapali = slot == "bozucu" and ayar["bozucu"] == {"gecikme_ms": 0, "her": 1}
            if not kapali:  # delay / noise is sim-only, but off it is in every profile
                assert secenek.get("only", ayar["profil"]) == ayar["profil"], (ad, slot)


def test_kusursuz_sim_yon_paylasin_bes_isi():
    """The ground truth preset (tasarim 1.1): a the true box, b the most confident box with at
    least half of the person visible, c the true direction, d no delay / noise, e AF_LOS."""
    ayar = _ayar("kusursuz")
    assert {slot: _secenek(ayar, slot) for slot in SLOTLAR} == {
        "kare_kaynagi": "gz",
        "algilayici": "kusursuz_kutu",
        "hedef_secici": "en_guvenli",
        "pikselden_yon": "sim_gercek_yon",
        "bozucu": "gecikme_her",
        "gonderici": "af_los",
    }
    assert ayar["algilayici"]["gorunen_esigi"] == 0.5  # sim_yon_paylas --gorunen 0.5
    assert ayar["bozucu"] == {"gecikme_ms": 0, "her": 1}
    assert ayar["gonderici"] == {"en_eski_s": 0.5}
    assert ayar["profil"] == "sim" and ayar["kusursuz_kutu"]["konu"] == "/model/insan/kutu"


@pytest.mark.parametrize(
    ("ad", "fark"),
    [
        ("kusursuz_gecikmeli", {"bozucu": {"gecikme_ms": 130, "her": 3}}),  # g1's measure
        ("kusursuz_kutu_m10", {"pikselden_yon": {"tur": "ortatepe_m10"}}),  # the old kusursuz
        # the Pi's measured timing
        ("kusursuz_pi_zamanlamasi", {"bozucu": {"gecikme_ms": 45, "her": 1}}),
    ],
)
def test_kusursuzun_kardesleri_yalniz_bir_slotta_ayri(ad, fark):
    temel, ayar = _ayar("kusursuz"), _ayar(ad)
    ayri = {k for k in set(temel) | set(ayar) if temel.get(k) != ayar.get(k)}
    assert ayri == {"ad", "aciklama", "dosyalar", *fark}
    for slot, deger in fark.items():
        assert ayar[slot] == deger


def test_coco_onnx_pi_esigi_yalniz_esikte_ayri():
    """The Pi's threshold (tespit.esik 0.4 of Ortatepe's config/tespit/pi.yaml) on the same COCO
    model: the Pi's pre- and post-processing measured on the laptop gave the same boxes (ortyeni,
    06.12), so only the threshold differs."""
    temel, ayar = _ayar("coco_onnx"), _ayar("coco_onnx_pi_esigi")
    ayri = {k for k in set(temel) | set(ayar) if temel.get(k) != ayar.get(k)}
    assert ayri == {"ad", "aciklama", "dosyalar", "algilayici"}
    assert {**temel["algilayici"], "guven": 0.4} == ayar["algilayici"]
    assert ayar["profil"] == "sim"  # a sim recipe: the pi_ recipes are the ones run on the Pi


def test_aciklama_tek_satir_ve_listede(capsys):
    for ad in tarif_listesi():
        aciklama = dosya_oku(tarif_bul(ad)).get("aciklama")
        assert isinstance(aciklama, str) and aciklama and "\n" not in aciklama, ad
    assert ana.main([]) == 0
    cikti = capsys.readouterr().out
    assert (
        "Preset'ler: coco_onnx, coco_onnx_pi_esigi, kusursuz, kusursuz_gecikmeli, "
        "kusursuz_kutu_m10, kusursuz_pi_zamanlamasi, " in cikti
    )
    satir = next(s for s in cikti.splitlines() if s.strip().startswith("kusursuz "))
    assert "ground truth" in satir


def test_tarif_farki_ne_degisir():
    kusursuz = _ayar("kusursuz")
    satirlar = tarif_farki(kusursuz, _ayar("kusursuz_gecikmeli"))
    assert [s["slot"] for s in satirlar] == list(SLOTLAR)
    assert all(s["tur"] in TURLER for s in satirlar)
    degisen = [s for s in satirlar if s["tur"] != "ayni"]
    assert len(degisen) == 1 and degisen[0]["slot"] == "bozucu"
    assert degisen[0]["tur"] == "canli" and degisen[0]["ad"] == "Gecikme / gürültü"
    assert degisen[0]["simdi"] == "kapalı" and degisen[0]["sonra"] == "130 ms, her 3 karede"
    assert degisen[0]["degisen"] == ["gecikme_ms", "her"]

    satirlar = tarif_farki(kusursuz, _ayar("coco_onnx"))
    turler = {s["slot"]: s["tur"] for s in satirlar}
    assert turler == {
        "kare_kaynagi": "ayni",
        "algilayici": "yeniden_baslar",
        "hedef_secici": "ayni",
        "pikselden_yon": "yeniden_baslar",
        "bozucu": "ayni",
        "gonderici": "ayni",
    }
    yon = next(s for s in satirlar if s["slot"] == "pikselden_yon")
    assert yon["simdi"] == "Simin gerçek yönü" and yon["sonra"] == "Gövde doğrultusu (Vision)"

    # only a live setting of the same option: live; the sender's oldest age is set in the recipe
    canli = dict(kusursuz, algilayici={**kusursuz["algilayici"], "gorunen_esigi": 0.7})
    assert tarif_farki(kusursuz, canli)[1]["tur"] == "canli"
    eski = dict(kusursuz, gonderici={"en_eski_s": 0.3})
    assert tarif_farki(kusursuz, eski)[5]["tur"] == "tarif"
    assert all(s["tur"] == "ayni" for s in tarif_farki(kusursuz, kusursuz))
