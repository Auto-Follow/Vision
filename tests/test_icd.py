"""ICD sürüm 1: ortak test vektörleriyle paketleme, çözümleme ve süzgeç (spec 7.2).

Vektörler ``tests/veri/icd_v1_test_vektorleri.yaml``'dedir (çatıdaki asıl kopyadan kopya).
Ağ, seri port ya da PX4 gerekmez.
"""

import math
from pathlib import Path

import numpy as np
import pytest
import yaml

from vision import icd

VEKTOR_DOSYASI = Path(__file__).parent / "veri" / "icd_v1_test_vektorleri.yaml"
VEKTORLER = yaml.safe_load(VEKTOR_DOSYASI.read_text(encoding="utf-8"))
KISI_ADIMLARI = [
    pytest.param(adim, id=f"{v['ad']}-{i + 1}")
    for v in VEKTORLER["kisi_brg"]
    for i, adim in enumerate(v["adimlar"])
]


def _float32(x: float) -> float:
    return float(np.float32(x))


def _ayni(a: float, b: float) -> bool:
    return (math.isnan(a) and math.isnan(b)) or a == b


def _kisi_brg(data: list) -> icd.KisiBrg:
    return icd.KisiBrg(*data)


def test_vektor_kopyasi_surumu_modulle_ayni():
    metin = VEKTOR_DOSYASI.read_text(encoding="utf-8")
    assert metin.startswith("# KOPYA — ICD sürüm 1")
    assert VEKTORLER["icd_surum"] == icd.ICD_SURUM
    adlar = [v["ad"] for v in VEKTORLER["kisi_brg"] + VEKTORLER["takip_drm"]]
    assert adlar == [f"TV{n}" for n in range(1, 15)]


@pytest.mark.parametrize("adim", KISI_ADIMLARI)
def test_kisi_brg_pakete_ve_geri(adim):
    m = adim["mesaj"]
    mesaj = icd.kisi_brg_mesaji(_kisi_brg(m["data"]), m["time_usec"])
    paket = icd.paketle(mesaj)
    assert len(paket) == icd.KISI_BRG_PAKET_BAYT

    geri = icd.paketi_coz(paket)
    assert geri.get_srcSystem() == icd.SYSID
    assert geri.get_srcComponent() == icd.COMPID_GONDERICI
    assert geri.time_usec == m["time_usec"]
    assert list(geri.data[icd.KISI_BRG_ALAN_SAYISI :]) == [0.0] * 38
    for gonderilen, alinan in zip(m["data"], geri.data, strict=False):
        assert _ayni(_float32(gonderilen), alinan)

    alanlar = icd.kisi_brg_coz(geri)
    assert alanlar is not None
    assert alanlar.icd_surum == m["data"][0]
    assert alanlar.sira_no == m["data"][2]
    assert isinstance(alanlar.oturum_no, int)


def test_cekim_zamani_bolme_ve_birlestirme_tv12():
    tv12 = next(v for v in VEKTORLER["kisi_brg"] if v["ad"] == "TV12")
    s, us = icd.cekim_zamani_bol(tv12["cekim_zamani_us"])
    assert (s, us) == (tv12["beklenen_bolme"]["cekim_s"], tv12["beklenen_bolme"]["cekim_us"])
    # float32 üzerinden geçince de hatasız
    assert icd.cekim_zamani_birlestir(_float32(s), _float32(us)) == tv12["cekim_zamani_us"]
    assert icd.cekim_zamani_birlestir(math.nan, 5.0) is None
    with pytest.raises(ValueError):
        icd.cekim_zamani_bol(icd.TAM_SAYI_SINIRI * 1_000_000)


@pytest.mark.parametrize("vektor", VEKTORLER["takip_drm"], ids=lambda v: v["ad"])
def test_takip_drm_cozumleme(vektor):
    m = vektor["mesaj"]
    paket = icd.paketle(
        icd.takip_drm_mesaji(m["data"], m["time_usec"]),
        sysid=vektor["kaynak"]["sysid"],
        compid=vektor["kaynak"]["compid"],
    )
    assert len(paket) == vektor["paket_bayt"] == icd.TAKIP_DRM_PAKET_BAYT

    sonuc = icd.takip_drm_coz(icd.paketi_coz(paket))
    assert sonuc.neden is None
    veri = sonuc.veri
    assert veri is not None
    bos = [ad for ad in icd.TAKIP_DRM_ALANLARI if getattr(veri, ad) is None]
    assert bos == vektor["beklenen"]["veri_yok"]
    assert veri.son_oturum_no == round(m["data"][11])
    assert isinstance(veri.kabul_sayisi, int)


def test_yanki_ve_baska_programin_mesaji_takip_drm_sayilmaz():
    tv1 = VEKTORLER["kisi_brg"][0]["adimlar"][0]["mesaj"]
    kisi = icd.kisi_brg_mesaji(_kisi_brg(tv1["data"]), tv1["time_usec"])

    # PX4'ün geri yayınladığı KISI_BRG (kaynak 1/1): yankı
    yanki = icd.paketi_coz(icd.paketle(kisi, compid=icd.COMPID_PX4))
    assert icd.yanki_mi(yanki)
    assert icd.takip_drm_coz(yanki).neden == "ad"

    # Router'ın göndericiden ilettiği KISI_BRG (kaynak 1/191): yankı değil
    iletilen = icd.paketi_coz(icd.paketle(kisi))
    assert not icd.yanki_mi(iletilen)
    assert icd.takip_drm_coz(iletilen).neden == "kaynak"

    # TAKIP_DRM adını taşıyan ama PX4'ten gelmeyen mesaj
    tv13 = VEKTORLER["takip_drm"][0]["mesaj"]
    sahte = icd.paketle(icd.takip_drm_mesaji(tv13["data"], 0), compid=icd.COMPID_BENCH)
    assert icd.takip_drm_coz(icd.paketi_coz(sahte)).neden == "kaynak"


def test_surumu_uyusmayan_takip_drm_kullanilmaz_ve_gorunur():
    data = list(VEKTORLER["takip_drm"][0]["mesaj"]["data"])
    data[0] = 2
    paket = icd.paketle(icd.takip_drm_mesaji(data, 0), compid=icd.COMPID_PX4)
    sonuc = icd.takip_drm_coz(icd.paketi_coz(paket))
    assert sonuc.veri is None
    assert sonuc.neden == "surum"
    assert sonuc.icd_surum == 2.0


# --- Vektörlerin kendi içinde tutarlılığı ----------------------------------------------------
# Aşağıdaki küçük başvuru, spec 6.3'ün 1–9. kontrollerini Python'da yazar. Amacı PX4 kodunu
# yazmak değil (m15), vektörlerdeki beklenen kodların spec ile çelişmediğini göstermektir.


def _px4_kontrol(m: dict, baglam: dict, onceki: tuple | None, sabit: dict) -> tuple:
    d = m["data"]
    if m["name"] != icd.KISI_BRG_NAME or m["array_id"] != icd.KISI_BRG_ARRAY_ID:
        return 1, onceki, None
    if d[0] != icd.ICD_SURUM:
        return 10, onceki, None
    if not all(math.isfinite(d[i]) for i in (0, 1, 2, 3, 4, 5, 10)):
        return 2, onceki, None
    oturum, sira = round(d[1]), round(d[2])
    if onceki and onceki[0] == oturum and not icd.ileri_mi(onceki[1], sira):
        return 4, onceki, None
    yeni_onceki = (oturum, sira)
    durum, eslendi = round(d[3]), round(d[4])
    if durum == icd.DURUM_GECERSIZ:
        return 11, yeni_onceki, None
    if durum == icd.DURUM_KISI_YOK:
        return 6, yeni_onceki, None
    zorunlu = [d[11], d[12], d[13], d[8]] + ([d[6], d[7]] if eslendi else [])
    if not all(math.isfinite(x) for x in zorunlu):
        return 2, yeni_onceki, None
    if abs(math.sqrt(d[11] ** 2 + d[12] ** 2 + d[13] ** 2) - 1) > sabit["AF_NORM_TOL"]:
        return 3, yeni_onceki, None
    simdi, varis = baglam["px4_simdi_us"], baglam["varis_us"]
    yas_1 = (simdi - varis) / 1000 + d[8]
    yontem, yas = 1, yas_1
    if eslendi:
        yas_2 = (simdi - icd.cekim_zamani_birlestir(d[6], d[7])) / 1000
        if yas_2 >= 0 and abs(yas_2 - yas_1) <= sabit["tutarlilik_esigi_ms"]:
            yontem, yas = 2, yas_2
    if yas >= sabit["zaman_asimi_s"] * 1000:
        return 5, yeni_onceki, None
    return 0, yeni_onceki, yontem


@pytest.mark.parametrize("vektor", VEKTORLER["kisi_brg"], ids=lambda v: v["ad"])
def test_beklenen_kodlar_spec_6_3_ile_tutarli(vektor):
    onceki = None
    for adim in vektor["adimlar"]:
        kod, onceki, yontem = _px4_kontrol(
            adim["mesaj"], adim["baglam"], onceki, VEKTORLER["sabitler"]
        )
        assert kod == adim["beklenen"]["kontrol_sonuc"]
        if "gecikme_yontem" in adim["beklenen"]:
            assert yontem == adim["beklenen"]["gecikme_yontem"]


def test_sozluk_px4un_mod_mesajlarini_taniyor():
    # PX4 v1.17.0 AVAILABLE_MODES (435) ve CURRENT_MODE (436) gönderir; OSD bunları okur (4.1).
    # pymavlink 2.4.50'nin common sözlüğünde yoktur, development'ta vardır.
    from pymavlink.dialects.v20 import development

    assert icd.mavlink2 is development
    assert {435, 436, icd.MSG_ID_DEBUG_FLOAT_ARRAY} <= set(development.mavlink_map)
