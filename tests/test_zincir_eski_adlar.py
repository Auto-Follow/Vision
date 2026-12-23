"""The names a record or a user's own preset may still have from before 23.12.2026: the preset names
kusursuz..., the option ortatepe_m10 and the folder ~/auto_follow_kayitlar. They are read, never
written (m20 spec "Adlandırma düzeni", criterion 3). A HOME of the test's own."""

import pytest
import yaml

from vision.zincir import ana
from vision.zincir.kayittan import deneme_oku, denemenin_preseti, secenek_coz
from vision.zincir.preset import _bos_ad, kaynak_bul, preset_listesi
from vision.zincir.tarif import (
    ESKI_TARIF_ADLARI,
    TarifError,
    ayar_kur,
    kendi_tarif_listesi,
    tarif_bul,
    tarif_listesi,
)

PRESET = "ad: {ad}\nprofil: sim\nkip: golge\nalgilayici: {{tur: kusursuz_kutu}}\n"


@pytest.fixture
def ev(tmp_path, monkeypatch):
    ev = tmp_path / "ev"
    ev.mkdir()
    monkeypatch.setenv("HOME", str(ev))
    return ev


def _yaz(klasor, ad, ek=""):
    klasor.mkdir(parents=True, exist_ok=True)
    yol = klasor / f"{ad}.yaml"
    yol.write_text(PRESET.format(ad=ad) + ek, encoding="utf-8")
    return yol


@pytest.mark.parametrize("eski", ESKI_TARIF_ADLARI)
def test_eski_preset_adi_yenisini_acar(ev, eski):
    yeni = ESKI_TARIF_ADLARI[eski]
    assert yeni in tarif_listesi() and eski not in tarif_listesi()
    assert tarif_bul(eski) == tarif_bul(yeni)


def test_eski_adla_baslatinca_yeni_ad_soylenir(ev):
    assert ana.eski_ad_notu("kusursuz") == "'kusursuz' preset'inin yeni adı: ground_truth"
    assert ana.eski_ad_notu("ground_truth") is None and ana.eski_ad_notu("yok_boyle") is None
    _yaz(ev / "auto-follow-kayitlar" / "tarifler", "kusursuz")
    assert ana.eski_ad_notu("kusursuz") is None  # the user's own preset of that name is opened


def test_eski_secenek_adi_dosyada_kartta_ve_istekte_okunur(ev):
    yol = _yaz(ev, "eski", "pikselden_yon: ortatepe_m10\n")
    assert ayar_kur(yol)["pikselden_yon"] == {"tur": "govde_dogrultusu"}
    yol = _yaz(ev, "eski2", "pikselden_yon: {tur: ortatepe_m10}\n")
    assert ayar_kur(yol)["pikselden_yon"] == {"tur": "govde_dogrultusu"}
    assert secenek_coz("pikselden_yon", "ortatepe_m10") == {"tur": "govde_dogrultusu"}
    assert secenek_coz("pikselden_yon", {"tur": "ortatepe_m10"}) == {"tur": "govde_dogrultusu"}
    yol = _yaz(ev, "bozuk", "pikselden_yon: ortatepe_m11\n")
    with pytest.raises(TarifError, match="ortatepe_m11"):
        ayar_kur(yol)


def _deneme(klasor, vision):
    klasor.mkdir(parents=True)
    kart = {"deneme": {"ad": "eski"}, "bloklar": vision}
    (klasor / "deneme.yaml").write_text(yaml.safe_dump(kart), encoding="utf-8")
    (klasor / "kamera.mkv").write_bytes(b"")
    (klasor / "kamera_kareler.csv").write_text("kare_no,t_sim,t_duvar,kopya\n0,1.0,1.0,0\n")
    return deneme_oku(klasor)


def test_eski_kaydin_karti_yeni_adlarla_okunur(ev):
    deneme = _deneme(ev / "a", {"vision_zinciri": {"tarif": "kusursuz_gecikmeli"}})
    tarif, ad, neden = denemenin_preseti(deneme)
    assert ad == "ground_truth_gecikmeli" and tarif["bozucu"]["her"] == 3
    assert neden == "kartın preset'i: kusursuz_gecikmeli"  # what the card says
    yuvalar = {
        "algilayici": {"option": "kusursuz_kutu"},
        "hedef_secici": {"option": "en_guvenli"},
        "pikselden_yon": {"option": "ortatepe_m10"},
    }
    tarif, _, _ = denemenin_preseti(_deneme(ev / "b", {"yuvalar": yuvalar}))
    assert tarif["pikselden_yon"]["tur"] == "govde_dogrultusu"


def test_eski_klasordeki_kisisel_presetler_gorunur_ve_acilir(ev):
    yeni, eski = (ev / ad / "tarifler" for ad in ("auto-follow-kayitlar", "auto_follow_kayitlar"))
    onceki = _yaz(eski, "onceki")
    _yaz(eski, "ortak")
    asil = _yaz(yeni, "ortak")
    assert kendi_tarif_listesi() == ["onceki", "ortak"]
    assert tarif_bul("onceki") == onceki and tarif_bul("ortak") == asil  # the new folder first
    assert kaynak_bul(onceki) == kaynak_bul(asil) == "kendi"
    kendi = {p["ad"]: p["yol"] for p in preset_listesi() if p["kaynak"] == "kendi"}
    assert kendi == {"onceki": str(onceki), "ortak": str(asil)}
    assert _bos_ad("onceki") == "onceki_2"  # its name is taken


def test_eski_secenek_adlari_calisir_ve_yenisini_soyler(capsys):
    ayir = ana._ayristirici().parse_args
    yeni = ayir(["d", "--oynatma", "kare", "--slot", "bozucu=kapali", "--slot", "algilayici=x"])
    assert capsys.readouterr().err == ""
    eski = ayir(["d", "--hiz", "kare", "--yuva", "bozucu=kapali", "--slot", "algilayici=x"])
    assert eski == yeni and yeni.oynatma == "kare" and len(yeni.slot) == 2
    hata = capsys.readouterr().err
    assert "Not: --hiz seçeneğinin yeni adı --oynatma; eskisi bir süre daha çalışır." in hata
    assert "Not: --yuva seçeneğinin yeni adı --slot;" in hata
    with pytest.raises(SystemExit):
        ayir(["d", "--hiz", "hizli"])
    yardim = ana._ayristirici().format_help()
    assert "--hiz" not in yardim and "--yuva" not in yardim and "--oynatma" in yardim


def test_kartin_eski_ve_yeni_sim_yon_paylas_argumanlari_ayni_okunur():
    from vision.zincir.kayittan import _sim_yon_paylas_argumanlari as oku

    beklenen = {"gecikme_ms": 130.0, "her": 3, "gorunen_esigi": 0.5}
    assert oku(["--gecikme", "130", "--her", "3"]) == beklenen
    assert oku(["--gecikme", "130", "--kare-araligi=3"]) == beklenen
