"""Tespit → gövde FRD bağlantı modülü: profil hazırlama, ölçek, görüş alanı, seçim ve dönüşüm.

Donanımsızdır: repodaki ``config/kamera/pi.yaml``, ``tmp_path``'te kurulan profiller ve
``caplog`` kullanılır; picamera2, Hailo, kamera ve ekran gerekmez.
"""

import json
import logging
import math
from pathlib import Path

import numpy as np
import pytest
import yaml

from vision import tespit_donusumu
from vision.gorus_dogrultusu import govde_acilari_der, pikselden_govde_dogrultusu
from vision.kamera_modeli import kamera_modeli_yukle
from vision.tespit_ayarlari import DonusumBolumu, dosya_sha256
from vision.tespit_donusumu import (
    SECIM_KURALI,
    DonusumAyarHatasi,
    DonusumHataTuru,
    TespitDonusturucu,
    acilis_logu_metni,
    ana_akisa_olcekle,
    baslik_bilgisi,
    gorus_alanini_dogrula,
    profili_hazirla,
)
from vision.yolo_nms import Kutu

PI_PROFILI = Path(__file__).resolve().parents[1] / "config" / "kamera" / "pi.yaml"
ANA_BOYUT = (1920, 1080)
MODUL_LOGU = "vision.tespit_donusumu"
TAM_GORUS_ALANI = (16, 24, 4608, 2592)  # m00 Pi ölçümü (pi-dogrulama.md 11.6) [sensör pikseli]

# Güçlü distorsiyon (None test profili): k1 = −10 ile ileri model r_d = r (1 − 10 r²) en çok
# 2 / (3 √30) ≈ 0.122'ye ulaşır (1920x1080'de merkezden ~180 piksel). INSAN kutusunun merkezi
# (720, 540) ölçeklenmiş modelde normalize yarıçapı ≈ 0.163 olan bir noktadır; hiçbir nokta
# oraya yansımadığı için geometrik çözüm yoktur. test_gorus_dogrultusu.py'deki k1 = −1 profili
# orada çözüm verir (en çok 0.385). Principal point her k1 için çözülür.
GUCLU_DISTORSIYON = [-10.0, 0.0, 0.0, 0.0]

# test_insan_tespiti.py'deki INSAN kutusunun ana akıştaki karşılığı: merkez (720, 540).
INSAN = Kutu(x1=480.0, y1=270.0, x2=960.0, y2=810.0, cx=720.0, cy=540.0, conf=0.9)


def uc_merkez(cx, cy):
    """Merkezi tam ``(cx, cy)``'de olan sıfır boyutlu bir kutu (uç merkez testleri için)."""
    return Kutu(x1=cx, y1=cy, x2=cx, y2=cy, cx=cx, cy=cy, conf=0.9)


def profil_yaz(klasor, distorsiyon=None, ek_kamera_anahtari=None):
    """Repodaki Pi profilini ``klasor``'e kopyalar; istenirse distorsiyonu ya da bir anahtarı
    değiştirir ve yeni dosyanın yolunu döndürür."""
    veri = yaml.safe_load(PI_PROFILI.read_text(encoding="utf-8"))
    if distorsiyon is not None:
        veri["kamera"]["distorsiyon"] = list(distorsiyon)
    if ek_kamera_anahtari is not None:
        anahtar, deger = ek_kamera_anahtari
        veri["kamera"][anahtar] = deger
    yol = Path(klasor) / "profil.yaml"
    yol.write_text(yaml.safe_dump(veri, allow_unicode=True), encoding="utf-8")
    return yol


def olcekli_profil(yol=PI_PROFILI, egim=35.0):
    """Profil + eğim + 1920x1080 ölçeği; döngünün kullanacağı hazır dönüşüm."""
    return ana_akisa_olcekle(profili_hazirla(DonusumBolumu(yol, egim)), ANA_BOYUT)


def modul_kayitlari(caplog):
    """Yalnızca bu modülün log kayıtları (m10'un yer tutucu uyarısı hariç)."""
    return [kayit for kayit in caplog.records if kayit.name == MODUL_LOGU]


@pytest.mark.parametrize("egim", [35.0, 0.0, 42.5])
def test_profil_hazirlama_egimi_uygular_gerisini_ve_sha256yi_profilden_alir(caplog, egim):
    with caplog.at_level(logging.WARNING, logger="vision.kamera_modeli"):
        profil = profili_hazirla(DonusumBolumu(PI_PROFILI, egim))
    # Yer tutucu profil reddedilmez; m10'un mevcut uyarısı yeterlidir.
    assert "yer tutucu kamera profili" in caplog.text
    dosyadaki = kamera_modeli_yukle(PI_PROFILI)

    assert profil.yol == PI_PROFILI
    assert profil.sha256 == dosya_sha256(PI_PROFILI)
    assert profil.kamera_egimi_der == egim
    # Profildeki pitch -0.610865, radyan(35)'ten 2.4e-7 farklıdır: 35'te de geçersiz kılındığı
    # bu farktan görülür.
    assert profil.profil_pitch == dosyadaki.montaj.pitch == -0.610865
    montaj = profil.model.montaj
    assert montaj.pitch == pytest.approx(-math.radians(egim), abs=1e-15)
    assert montaj.pitch != dosyadaki.montaj.pitch
    assert (montaj.roll, montaj.yaw, montaj.oteleme) == (
        dosyadaki.montaj.roll,
        dosyadaki.montaj.yaw,
        dosyadaki.montaj.oteleme,
    )
    assert profil.model.ic == dosyadaki.ic
    assert profil.model.ic_yer_tutucu and profil.model.montaj_yer_tutucu


@pytest.mark.parametrize(
    ("durum", "sebep", "asil_hata"),
    [
        ("yok", "dosya yok", OSError),
        ("bilinmeyen_anahtar", "kamera.odak bilinmeyen anahtar", ValueError),
        ("bozuk_yaml", "YAML", ValueError),
    ],
)
def test_profil_hatasi_cozulmus_yolu_yol_kuralini_ve_yapilacagi_soyler(
    tmp_path, durum, sebep, asil_hata
):
    yol = tmp_path / "profil.yaml"
    if durum == "bilinmeyen_anahtar":
        yol = profil_yaz(tmp_path, ek_kamera_anahtari=("odak", 1.0))
    elif durum == "bozuk_yaml":
        yol.write_text("kamera: [\n", encoding="utf-8")

    with pytest.raises(DonusumAyarHatasi) as bilgi:
        profili_hazirla(DonusumBolumu(yol, 35.0))

    hata = bilgi.value
    # ValueError değildir: döngüdeki ValueError çalışma hatası (1) kalır.
    assert not isinstance(hata, ValueError)
    assert isinstance(hata.__cause__, asil_hata)
    mesaj = str(hata)
    assert sebep in mesaj
    assert f"çözülmüş yol: {yol}" in mesaj
    assert "ayar dosyasının (--ayar) klasörüne göre çözülür" in mesaj
    assert "config/tespit/config/kamera/sitl.yaml olur" in mesaj
    assert "Ne yapılmalı:" in mesaj


def test_ana_akisa_olcekleme_beklenen_degerleri_verir_en_boy_uyumsuzlugunu_reddeder():
    profil = profili_hazirla(DonusumBolumu(PI_PROFILI, 35.0))

    olcekli = ana_akisa_olcekle(profil, ANA_BOYUT)

    ic = olcekli.model.ic
    assert (ic.genislik, ic.yukseklik) == ANA_BOYUT
    assert ic.fx == pytest.approx(1478.271, abs=1e-3)
    assert ic.fy == pytest.approx(1478.271, abs=1e-3)
    assert ic.cx == pytest.approx(959.917, abs=1e-3)
    assert ic.cy == pytest.approx(539.917, abs=1e-3)
    assert ic.distorsiyon == profil.model.ic.distorsiyon
    assert olcekli.olcek_x == pytest.approx(1920 / 2304)
    assert olcekli.olcek_y == pytest.approx(1080 / 1296)
    assert olcekli.ana_boyut == ANA_BOYUT
    assert olcekli.profil is profil
    assert olcekli.model.montaj == profil.model.montaj
    assert olcekli.model.ic_yer_tutucu and olcekli.model.montaj_yer_tutucu

    with pytest.raises(DonusumAyarHatasi) as bilgi:
        ana_akisa_olcekle(profil, (1920, 1088))
    assert isinstance(bilgi.value.__cause__, ValueError)
    mesaj = str(bilgi.value)
    assert "profil 2304x1296" in mesaj and "ana akış 1920x1088" in mesaj
    assert str(PI_PROFILI) in mesaj and "Ne yapılmalı:" in mesaj


@pytest.mark.parametrize(
    ("kirpma", "en_buyuk", "beklenen"),
    [
        (TAM_GORUS_ALANI, list(TAM_GORUS_ALANI), True),
        ((528, 304, 3552, 1984), TAM_GORUS_ALANI, DonusumAyarHatasi),
        (None, TAM_GORUS_ALANI, False),
        (TAM_GORUS_ALANI, None, False),
        (None, None, False),
    ],
    ids=["esit", "kirpilmis", "scaler_crop_yok", "maximum_yok", "ikisi_yok"],
)
def test_gorus_alani_esitse_gecer_farkliysa_hata_okunamadiysa_uyarir(
    caplog, kirpma, en_buyuk, beklenen
):
    with caplog.at_level(logging.WARNING, logger=MODUL_LOGU):
        if beklenen is DonusumAyarHatasi:
            with pytest.raises(DonusumAyarHatasi) as bilgi:
                gorus_alanini_dogrula(kirpma, en_buyuk)
            mesaj = str(bilgi.value)
            assert "(528, 304, 3552, 1984)" in mesaj and "(16, 24, 4608, 2592)" in mesaj
            assert "Ne yapılmalı:" in mesaj
        else:
            assert gorus_alanini_dogrula(kirpma, en_buyuk) is beklenen

    uyarilar = modul_kayitlari(caplog)
    if beklenen is False:
        assert [kayit.levelno for kayit in uyarilar] == [logging.WARNING]
        assert "görüş alanı kontrolü yapılamadı" in uyarilar[0].getMessage()
    else:
        assert uyarilar == []


def test_ilk_kutu_kaydirilip_tek_cagriyla_donusturulur_kutu_yoksa_secilen_yok(monkeypatch, caplog):
    model = olcekli_profil().model
    kutular = [
        INSAN,
        Kutu(x1=1200.0, y1=300.0, x2=1400.0, y2=900.0, cx=1300.0, cy=600.0, conf=0.7),
        Kutu(x1=100.0, y1=100.0, x2=300.0, y2=500.0, cx=200.0, cy=300.0, conf=0.5),
    ]
    cagrilar = []

    def sayan(cagrilan_model, u, v, *argumanlar, **anahtarlar):
        cagrilar.append((cagrilan_model, u, v))
        return pikselden_govde_dogrultusu(cagrilan_model, u, v, *argumanlar, **anahtarlar)

    monkeypatch.setattr(tespit_donusumu, "pikselden_govde_dogrultusu", sayan)
    donusturucu = TespitDonusturucu(model)

    with caplog.at_level(logging.WARNING, logger=MODUL_LOGU):
        sonuc = donusturucu.donustur(kutular)

    # Yalnızca ilk (en yüksek conf'lu) kutu, −0.5 kaydırmasıyla ve tam bir kez dönüştürülür.
    assert len(cagrilar) == 1
    assert cagrilar[0][0] is model and cagrilar[0][1:] == (719.5, 539.5)
    beklenen = pikselden_govde_dogrultusu(model, 719.5, 539.5)
    assert sonuc.hata is None
    secilen = sonuc.secilen
    assert secilen.sira == 0
    assert isinstance(secilen.govde, tuple) and all(type(d) is float for d in secilen.govde)
    np.testing.assert_array_equal(secilen.govde, beklenen)
    assert (secilen.azimut_der, secilen.yukselis_der) == govde_acilari_der(beklenen)

    cagrilar.clear()
    bos = donusturucu.donustur([])
    assert bos.secilen is None and bos.hata is None
    assert cagrilar == []
    assert modul_kayitlari(caplog) == []


@pytest.mark.parametrize(
    ("kutu", "yaklasik_azimut"),
    [
        (Kutu(x1=0.0, y1=300.0, x2=120.0, y2=700.0, cx=60.0, cy=500.0, conf=0.9), None),
        (Kutu(x1=1800.0, y1=300.0, x2=1920.0, y2=700.0, cx=1860.0, cy=500.0, conf=0.9), None),
        (Kutu(x1=800.0, y1=0.0, x2=1000.0, y2=200.0, cx=900.0, cy=100.0, conf=0.9), None),
        (Kutu(x1=800.0, y1=900.0, x2=1000.0, y2=1080.0, cx=900.0, cy=990.0, conf=0.9), None),
        (Kutu(x1=0.0, y1=0.0, x2=1920.0, y2=1080.0, cx=960.0, cy=540.0, conf=0.9), None),
        (uc_merkez(0.0, 540.0), -33.0),
        (uc_merkez(1920.0, 540.0), 33.0),
        (uc_merkez(960.0, 0.0), None),
        (uc_merkez(960.0, 1080.0), None),
        (uc_merkez(0.0, 0.0), None),
        (uc_merkez(1920.0, 1080.0), None),
    ],
    ids=[
        "sol_kenar",
        "sag_kenar",
        "ust_kenar",
        "alt_kenar",
        "tam_kare",
        "merkez_sol_orta",
        "merkez_sag_orta",
        "merkez_ust_orta",
        "merkez_alt_orta",
        "merkez_sol_ust",
        "merkez_sag_alt",
    ],
)
def test_kenar_kutulari_sonlu_birim_vektor_verir_yatay_kenar_yarim_gorus_alanidir(
    kutu, yaklasik_azimut
):
    for egim in (0.0, 35.0):
        model = olcekli_profil(egim=egim).model
        sonuc = TespitDonusturucu(model).donustur([kutu])

        assert sonuc.hata is None, f"eğim {egim}"
        govde = np.asarray(sonuc.secilen.govde)
        assert np.all(np.isfinite(govde))
        assert np.linalg.norm(govde) == pytest.approx(1.0, abs=1e-12)

    # Eğim 0'da (roll = yaw = 0, distorsiyonsuz) azimut pinhole formülüdür:
    # atan((u − cx') / fx'), u = cx − 0.5.
    yatay_model = olcekli_profil(egim=0.0).model
    yatay = TespitDonusturucu(yatay_model).donustur([kutu]).secilen
    ic = yatay_model.ic
    assert yatay.azimut_der == pytest.approx(
        math.degrees(math.atan((kutu.cx - 0.5 - ic.cx) / ic.fx)), abs=1e-9
    )
    if yaklasik_azimut is not None:
        # Kenar orta satırı ±33° (HFOV/2) olmalı. Profildeki cx = 1152 piksel-merkezi kuralına
        # göre yarım piksel kaymıştır (spec madde 2): ölçekte 0.417 piksel; kenarda
        # 0.417 · cos²(33°) / fx' ≈ 2.0e-4 rad ≈ 0.011° fark eder (sağda 32.989°, solda
        # −33.011°). Tolerans 0.02° bunu kapsar. −0.5 kaydırması unutulsaydı sağ kenarda
        # u = 1920 olurdu; geçerli aralık [−0.5, 1919.5] olduğu için dönüşüm hata verirdi.
        assert yatay.azimut_der == pytest.approx(yaklasik_azimut, abs=0.02)


def test_cozum_yok_ve_gecersiz_girdi_secileni_bos_birakir_tur_basina_tek_uyari_yazar(
    tmp_path, caplog
):
    model = olcekli_profil(profil_yaz(tmp_path, distorsiyon=GUCLU_DISTORSIYON)).model
    # Elle kurulmuş, merkezi ana akışın dışında bir kutu (ana_akisa_donustur bunu üretmez).
    disarida = Kutu(x1=1900.0, y1=500.0, x2=2100.0, y2=580.0, cx=2000.0, cy=540.0, conf=0.8)
    principal_point = uc_merkez(model.ic.cx + 0.5, model.ic.cy + 0.5)

    # Önce doğrudan çağrıyla: None profili seçilen pikselde gerçekten None verir, dışarıdaki
    # merkez ValueError verir; principal point çözülür.
    assert pikselden_govde_dogrultusu(model, 719.5, 539.5) is None
    with pytest.raises(ValueError):
        pikselden_govde_dogrultusu(model, 1999.5, 539.5)
    assert pikselden_govde_dogrultusu(model, model.ic.cx, model.ic.cy) is not None

    donusturucu = TespitDonusturucu(model)
    sira = [INSAN, INSAN, disarida, principal_point, disarida, INSAN]
    with caplog.at_level(logging.WARNING, logger=MODUL_LOGU):
        sonuclar = [donusturucu.donustur([kutu]) for kutu in sira]

    cozum_yok, gecersiz = DonusumHataTuru.COZUM_YOK, DonusumHataTuru.GECERSIZ_GIRDI
    assert [sonuc.hata for sonuc in sonuclar] == [
        cozum_yok,
        cozum_yok,
        gecersiz,
        None,
        gecersiz,
        cozum_yok,
    ]
    assert [sonuc.secilen is None for sonuc in sonuclar] == [True, True, True, False, True, True]
    assert (cozum_yok.value, gecersiz.value) == ("cozum_yok", "gecersiz_girdi")

    uyarilar = modul_kayitlari(caplog)
    assert [kayit.levelno for kayit in uyarilar] == [logging.WARNING, logging.WARNING]
    ilk, ikinci = (kayit.getMessage() for kayit in uyarilar)
    assert "cozum_yok" in ilk and "u=719.500 v=539.500" in ilk
    assert "gecersiz_girdi" in ikinci and "u=1999.500 v=539.500" in ikinci


def test_baslik_bilgisi_ve_acilis_logu_profili_olcegi_ve_montaji_icerir():
    # Eğim 40: geçersiz kılınan pitch (-0.698132) profilinkinden (-0.610865) ayırt edilir.
    olcekli = olcekli_profil(egim=40.0)

    blok = baslik_bilgisi(olcekli)

    assert list(blok) == [
        "kamera_profili",
        "profil_sha256",
        "profil_boyutu",
        "ana_boyut",
        "olcek",
        "ic",
        "montaj",
        "kamera_egimi_der",
        "ic_yer_tutucu",
        "montaj_yer_tutucu",
        "secim_kurali",
    ]
    assert json.loads(json.dumps(blok, allow_nan=False)) == blok
    assert blok["kamera_profili"] == str(PI_PROFILI)
    assert blok["profil_sha256"] == dosya_sha256(PI_PROFILI)
    assert blok["profil_boyutu"] == [2304, 1296]
    assert blok["ana_boyut"] == [1920, 1080]
    assert blok["olcek"] == pytest.approx({"x": 1920 / 2304, "y": 1080 / 1296})
    assert blok["ic"] == pytest.approx(
        {
            "genislik": 1920,
            "yukseklik": 1080,
            "fx": 1478.271,
            "fy": 1478.271,
            "cx": 959.917,
            "cy": 539.917,
            "distorsiyon": [],
        },
        abs=1e-3,
    )
    assert list(blok["montaj"]) == ["roll", "pitch", "yaw", "oteleme"]
    assert blok["montaj"]["pitch"] == pytest.approx(-math.radians(40.0), abs=1e-15)
    assert (blok["montaj"]["roll"], blok["montaj"]["yaw"]) == (0.0, 0.0)
    assert blok["montaj"]["oteleme"] == [0.151, 0.0, 0.035]
    assert blok["kamera_egimi_der"] == 40.0
    assert blok["ic_yer_tutucu"] is True and blok["montaj_yer_tutucu"] is True
    assert blok["secim_kurali"] == SECIM_KURALI == "en_yuksek_conf_gecici"

    metin = acilis_logu_metni(olcekli)
    for parca in (
        str(PI_PROFILI),
        dosya_sha256(PI_PROFILI),
        "profil 2304x1296",
        "ana akış 1920x1080",
        "s_x 0.833333",
        "s_y 0.833333",
        "fx 1478.271",
        "fy 1478.271",
        "cx 959.917",
        "cy 539.917",
        "distorsiyon yok",
        "eğim 40°",
        "pitch -0.698132 rad",
        "profilin pitch'i -0.610865 rad",
        "roll 0.000000 rad",
        "yaw 0.000000 rad",
        "öteleme (0.151, 0, 0.035) m",
        "ic_yer_tutucu true",
        "montaj_yer_tutucu true",
        f"seçim kuralı {SECIM_KURALI}",
    ):
        assert parca in metin, parca
