"""Vision zinciri (m12) GG1: tarif ve profil yukleyicisi, vision_zinciri girisi."""

from pathlib import Path

import pytest

from vision.zincir import ana
from vision.zincir.tarif import (
    KomutSatiri,
    TarifError,
    ayar_kur,
    depo_koku,
    tarif_bul,
    tarif_listesi,
)


def _tarif(tmp_path: Path, metin: str, ad: str = "deneme.yaml") -> Path:
    yol = tmp_path / ad
    yol.write_text(metin, encoding="utf-8")
    return yol


def test_oncelik_komut_satiri_tarif_profil(tmp_path, monkeypatch):
    yol = _tarif(
        tmp_path,
        "ad: deneme\n"
        "profil: sim\n"
        "algilayici: kusursuz_kutu\n"
        "kare_kaynagi: {dron: x500_kamera_35_7}\n"  # only one value of the profile's gz source
        "durum: {adresler: ['127.0.0.1:25610']}\n",
    )
    monkeypatch.chdir(tmp_path)
    ayar = ayar_kur(yol, KomutSatiri(etkin=True, kayit="kayit_burada"))
    # command line > recipe > profile > code defaults
    assert ayar["kip"] == "etkin"
    assert ayar["kayit"]["klasor"] == str(tmp_path / "kayit_burada")
    assert ayar["durum"]["adresler"] == ["127.0.0.1:25610"]
    assert ayar["komut"]["adres"] == "127.0.0.1:5611"  # from the profile
    assert ayar["kare_kaynagi"]["tur"] == "gz"
    assert ayar["kare_kaynagi"]["dron"] == "x500_kamera_35_7"
    assert ayar["kare_kaynagi"]["dunya"] == "duz_alan"
    assert ayar["gonderici"]["en_eski_s"] == 0.5  # code default
    assert ayar["algilayici"] == {"tur": "kusursuz_kutu", "gorunen_esigi": 0.5}
    # paths made absolute under the repository root
    assert ayar["kamera_profili"] == str(depo_koku() / "config" / "kamera" / "sitl_1920x1080.yaml")
    assert Path(ayar["kamera_profili"]).is_file()
    assert ayar["kayit"]["kok"] == str(Path("~/auto-follow-kayitlar/vision").expanduser())
    # without the command line the recipe's kip (default golge) stays
    assert ayar_kur(yol)["kip"] == "golge"
    # a value of the sim source is unknown to the pi profile's camera
    with pytest.raises(TarifError, match="kare_kaynagi.dron bilinmeyen anahtar"):
        ayar_kur(yol, KomutSatiri(profil="pi"))
    yol = _tarif(tmp_path, "ad: deneme\nalgilayici: kusursuz_kutu\n", ad="ikinci.yaml")
    with pytest.raises(
        TarifError, match="'kusursuz_kutu' algılayıcısı 'pi' profilinde kullanılamaz"
    ):
        ayar_kur(yol, KomutSatiri(profil="pi"))


@pytest.mark.parametrize(
    ("ek", "alan"),
    [
        ("bozucu: {gecikme: 80}\n", "bozucu.gecikme bilinmeyen anahtar"),
        ("bozucu: {her: iki}\n", "bozucu.her tam sayı olmalı"),
        ("bozucu: {her: 0}\n", "bozucu.her 1 ile 30 arasında"),
        ("bozucu: {gecikme_ms: true}\n", "bozucu.gecikme_ms sayı olmalı"),
        ("kip: uyku\n", "kip şunlardan biri olmalı"),
        ("renk: mavi\n", "renk bilinmeyen anahtar"),
        ("hedef_secici: {tur: en_buyuk}\n", "hedef_secici.tur bilinmiyor"),
        ("pikselden_yon: {tur: dosya, dosya: x.py}\n", "pikselden_yon.dosya bilinmeyen anahtar"),
        ("durum: {adresler: ['5610']}\n", "durum.adresler"),
        ("kayit: [a, b]\n", "kayit 'anahtar: değer' bölümü olmalı"),
    ],
)
def test_bilinmeyen_anahtar_ve_yanlis_tur(tmp_path, ek, alan):
    yol = _tarif(tmp_path, "ad: deneme\nalgilayici: kusursuz_kutu\n" + ek)
    with pytest.raises(TarifError, match=alan) as hata:
        ayar_kur(yol)
    assert str(yol) in str(hata.value)  # the message names the file


def test_deneme_tarifi_vision_zinciri_bolumu(tmp_path):
    # the design's trial recipe (tasarim 3.2): the chain reads only its own part
    yol = _tarif(
        tmp_path,
        "ad: kurt_takip_testi\n"
        "yon_kaynagi: vision_zinciri\n"
        "golge_kipi: false\n"
        "vision_zinciri:\n"
        "  kare_kaynagi: gz\n"
        "  algilayici: {tur: kusursuz_kutu, gorunen_esigi: 0.7}\n"
        "  hedef_secici: en_guvenli\n"
        "  pikselden_yon: govde_dogrultusu\n"
        "  bozucu: {gecikme_ms: 80, her: 2}\n"
        "takip_modu: AUTO FOLLOW\n"
        "rota: takip_testi\n"
        "insan_boyu_m: 1.72\n",
        ad="kurt.yaml",
    )
    ayar = ayar_kur(yol)
    assert ayar["kip"] == "etkin"  # golge_kipi: false
    assert ayar["ad"] == "kurt_takip_testi"
    assert ayar["algilayici"]["gorunen_esigi"] == 0.7
    assert ayar["bozucu"] == {"gecikme_ms": 80, "her": 2}
    assert "rota" not in ayar and "takip_modu" not in ayar


def test_git_tarifleri_golgede_ve_pi_kurallari(tmp_path):
    adlar = tarif_listesi()
    assert "ground_truth" in adlar
    for ad in adlar:
        ayar = ayar_kur(tarif_bul(ad))
        assert ayar["kip"] == "golge", f"{ad}: git'teki tarifler shadow mode'da başlar"
    # the pi profile: no perfect box, no disturber, the swap lock
    yol = _tarif(tmp_path, "ad: p\nprofil: pi\nalgilayici: {tur: dosya, yol: /yok.py}\n")
    ayar = ayar_kur(yol)
    assert ayar["takas_kilidi"] == "arm"
    assert ayar["kusursuz_kutu"] is None
    assert ayar["kare_kaynagi"]["tur"] == "picamera2"
    yol = _tarif(
        tmp_path, "ad: p\nprofil: pi\nalgilayici: {tur: dosya, yol: /y.py}\nbozucu: {her: 2}\n"
    )
    with pytest.raises(TarifError, match="bozucu 'pi' profilinde kapalı"):
        ayar_kur(yol)
    yol = _tarif(tmp_path, "ad: p\nprofil: pi\nalgilayici: dosya\nkare_kaynagi: gz\n")
    with pytest.raises(TarifError, match="'gz' kare kaynağı 'pi' profilinde yok"):
        ayar_kur(yol)


def test_vision_zinciri_argumansiz_ve_bilinmeyen(capsys):
    assert ana.main([]) == 0
    cikti = capsys.readouterr().out
    # m08 added the model recipes
    assert "Preset'ler: coco_onnx, coco_onnx_pi_esigi, ground_truth, " in cikti
    assert "Kullanım: vision_zinciri <preset>" in cikti
    assert ana.main(["yok_boyle"]) == 2
    hata = capsys.readouterr().err
    assert "HATA: 'yok_boyle' adında preset yok. " in hata
    assert "Preset'ler: coco_onnx, coco_onnx_pi_esigi, ground_truth" in hata
