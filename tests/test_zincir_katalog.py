"""Vision zinciri (m12) GG8: blok katalogu (config/bloklar/): her slotun karti var ve kart kodla
ayni (secenekler, ayarlar ve sinirlari, varsayilanlar, profillerin izinleri)."""

import pytest
import yaml

from vision.zincir import ana
from vision.zincir.katalog import KatalogError, kart_oku, katalog_klasoru, katalog_oku
from vision.zincir.kaynaklar import KAYNAKLAR
from vision.zincir.slotlar import AYAR_SINIRLARI, SLOTLAR, TEK_SECENEK
from vision.zincir.tarif import TUR_VARSAYILAN, VARSAYILAN, depo_koku, dosya_oku

KOD_SECENEKLERI = {
    "kare_kaynagi": set(KAYNAKLAR),
    "algilayici": set(ana.ALGILAYICILAR),
    "hedef_secici": set(ana.SECICILER),
    "pikselden_yon": set(ana.YONLER),
    "bozucu": {TEK_SECENEK["bozucu"]},
    "gonderici": {TEK_SECENEK["gonderici"]},
}
KOD_VARSAYILANLARI = {
    "gorunen_esigi": TUR_VARSAYILAN["algilayici"]["kusursuz_kutu"]["gorunen_esigi"],
    "guven": TUR_VARSAYILAN["algilayici"]["opencv_onnx"]["guven"],
    "gecikme_ms": VARSAYILAN["bozucu"]["gecikme_ms"],
    "her": VARSAYILAN["bozucu"]["her"],
    "en_eski_s": VARSAYILAN["gonderici"]["en_eski_s"],
}


def test_her_slotun_karti_var_sirasi_dogru():
    katalog = katalog_oku()
    assert list(katalog) == list(SLOTLAR)
    assert [k["order"] for k in katalog.values()] == [1, 2, 3, 4, 5, 6]
    assert katalog["algilayici"]["name"] == "İnsanı bul"
    assert katalog["bozucu"]["name"] == "Gecikme / gürültü"  # K13


def test_secenekler_ayarlar_sinirlar_kodla_ayni():
    for slot, kart in katalog_oku().items():
        secenekler = {s["option"] for s in kart["options"]}
        assert secenekler == KOD_SECENEKLERI[slot], slot
        sinirlar = AYAR_SINIRLARI.get(slot, {})
        assert set(kart["ayarlar"]) == set(sinirlar), slot
        for ad, ayar in kart["ayarlar"].items():
            assert (ayar["min"], ayar["max"]) == tuple(sinirlar[ad]), (slot, ad)
            assert ayar["default"] == KOD_VARSAYILANLARI[ad], (slot, ad)


def test_profillerin_izinleri_karttaki_only_ile_ayni():
    profiller = {
        ad: dosya_oku(depo_koku() / "config" / "profil" / f"{ad}.yaml", profil_mi=True)
        for ad in ("sim", "pi")
    }
    katalog = katalog_oku()
    for slot, izin in (
        ("kare_kaynagi", "izinli_kaynaklar"),
        ("algilayici", "izinli_algilayicilar"),
    ):
        for secenek in katalog[slot]["options"]:
            for profil, ayar in profiller.items():
                izinli = secenek["option"] in ayar[izin]
                beklenen = secenek.get("only", profil) == profil
                assert izinli == beklenen, (slot, secenek["option"], profil)


def test_ortatepenin_karti_bizim_dosyamizda():
    m10 = next(
        s for s in katalog_oku()["pikselden_yon"]["options"] if s["option"] == "govde_dogrultusu"
    )
    assert m10["owner"] == "Yusuf Ortatepe" and m10["item"] == "m10"
    assert "src/vision/gorus_dogrultusu.py" in m10["code"] and "dokunulmaz" in m10["code"]


@pytest.mark.parametrize(
    "bozma, neden",
    [
        (lambda k: k.update(renk="mavi"), "renk bilinmeyen anahtar"),
        (lambda k: k.pop("what"), "what eksik"),
        (lambda k: k["ayarlar"]["guven"].update(default=2.0), "default min ile max arasında"),
        (lambda k: k["options"][0].update(ayarlar=["yok"]), "'yok' ayarlar'da yok"),
        (lambda k: k.update(order="iki"), "order türü yanlış"),
    ],
)
def test_bozuk_kart_turkce_hata(tmp_path, bozma, neden):
    kart = yaml.safe_load((katalog_klasoru() / "algilayici.yaml").read_text(encoding="utf-8"))
    bozma(kart)
    yol = tmp_path / "algilayici.yaml"
    yol.write_text(yaml.safe_dump(kart, allow_unicode=True), encoding="utf-8")
    with pytest.raises(KatalogError, match=neden):
        kart_oku(yol)


def test_m06_kartlarinin_ekleri_taninir(tmp_path):
    """One schema for the two catalogues (m06's PX4 and sim cards, sy, 28.11): row, the options'
    params (PX4 parameter -> a Turkish line), param_prefix (every PX4 parameter beginning with it
    is on the card, kartaf 06.12) and the swaps build and sim_restart."""
    kart = yaml.safe_load((katalog_klasoru() / "algilayici.yaml").read_text(encoding="utf-8"))
    kart.update(slot="takip_modu", order=7, row="pipeline", swap="build")
    kart["options"][0]["params"] = {"AF_VEL_MAX": "yatay hız isteğinin üst sınırı"}
    kart["options"][0]["param_prefix"] = "AF_"
    kart["ayarlar"]["guven"]["swap"] = "sim_restart"
    yol = tmp_path / "takip_modu.yaml"
    yol.write_text(yaml.safe_dump(kart, allow_unicode=True), encoding="utf-8")
    okunan = kart_oku(yol)
    iyi = yol.read_text(encoding="utf-8")
    assert okunan["row"] == "pipeline" and okunan["options"][0]["params"]["AF_VEL_MAX"]
    assert okunan["options"][0]["param_prefix"] == "AF_"
    assert all(k["row"] == "pipeline" for k in katalog_oku().values())  # the six Vision slots
    for bozma, neden in (
        (lambda k: k.update(row="yan"), "row şunlardan biri"),
        (lambda k: k["options"][0].update(params=["AF_VEL_MAX"]), "params türü yanlış"),
        (lambda k: k["options"][0].update(params={"AF_VEL_MAX": 5}), "params"),
        (lambda k: k["options"][0].update(param_prefix="af_"), "param_prefix bir PX4 parametre"),
        (lambda k: k["options"][0].update(param_prefix=5), "param_prefix türü yanlış"),
        (lambda k: k.update(swap="yeniden"), "swap şunlardan biri"),
    ):
        bozuk = yaml.safe_load(iyi)
        bozma(bozuk)
        yol.write_text(yaml.safe_dump(bozuk, allow_unicode=True), encoding="utf-8")
        with pytest.raises(KatalogError, match=neden):
            kart_oku(yol)
