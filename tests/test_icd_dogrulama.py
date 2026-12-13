"""ICD doğrulama programı: istatistik, TIMESYNC süzgeci, TV1 üreteci, mesaj sayacı.

Ağ ya da seri port açılmaz; mesajlar pymavlink ile üretilip paket üzerinden çözülür.
"""

import random

import pytest
from pymavlink.dialects.v20 import development as mavlink2

from vision import icd
from vision.icd_dogrulama import (
    ILETIM_FARKI_MS,
    MesajSayaci,
    Tv1Ureteci,
    gidis_donus_ozeti,
    iletim_farki_ms,
    mesaj_anahtari,
    px4_timesync_cevabi_mi,
)


def _cozulmus(mesaj, compid):
    return icd.paketi_coz(icd.paketle(mesaj, compid=compid))


def test_gidis_donus_ozeti_ve_hat_gecikmesi():
    olcumler = [float(x) for x in range(1, 21)]  # 1 … 20 ms
    ozet = gidis_donus_ozeti(olcumler, gonderilen=22)
    assert ozet.adet == 20
    assert ozet.kayip == 2
    assert ozet.ortanca_ms == 10.5
    assert ozet.yuzde95_ms == 19.0  # en yakın sıra: ⌈0,95 × 20⌉ = 19. eleman
    assert ozet.en_buyuk_ms == 20.0
    # 82 bayt × 10 bit / 921 600 baud ≈ 0,8898 ms (spec 5.4 Aşama 1)
    assert ILETIM_FARKI_MS == pytest.approx(0.8898, abs=1e-4)
    assert ozet.hat_gecikmesi_ms == pytest.approx(10.5 / 2 + ILETIM_FARKI_MS)
    assert iletim_farki_ms(26) == pytest.approx(86 * 10 / 921_600 * 1000)
    with pytest.raises(ValueError):
        gidis_donus_ozeti([], gonderilen=5)


def test_timesync_cevabi_yalniz_px4ten_ve_bizim_sorumuzsa_sayilir():
    bekleyen = {123_456_789_000}
    cevap = mavlink2.MAVLink_timesync_message(55_000_000_000, 123_456_789_000)
    assert px4_timesync_cevabi_mi(_cozulmus(cevap, icd.COMPID_PX4), bekleyen)
    # Başka bir programdan gelen (router iletmiş olabilir)
    assert not px4_timesync_cevabi_mi(_cozulmus(cevap, icd.COMPID_OSD), bekleyen)
    # PX4'ün kendi sorusu (tc1 = 0)
    soru = mavlink2.MAVLink_timesync_message(0, 123_456_789_000)
    assert not px4_timesync_cevabi_mi(_cozulmus(soru, icd.COMPID_PX4), bekleyen)
    # Bizim göndermediğimiz ts1
    yabanci = mavlink2.MAVLink_timesync_message(55_000_000_000, 42)
    assert not px4_timesync_cevabi_mi(_cozulmus(yabanci, icd.COMPID_PX4), bekleyen)


def test_tv1_ureteci_sira_artar_ve_oturum_araliktadir():
    uretec = Tv1Ureteci(rastgele=random.Random(7))
    assert 1 <= uretec.oturum_no < icd.TAM_SAYI_SINIRI
    alanlar = [icd.kisi_brg_coz(_cozulmus(uretec.sonraki(), 191)) for _ in range(3)]
    assert [a.sira_no for a in alanlar] == [0, 1, 2]
    assert {a.oturum_no for a in alanlar} == {uretec.oturum_no}
    assert uretec.uretilen == 3
    paket = icd.paketle(uretec.sonraki())
    assert len(paket) == icd.KISI_BRG_PAKET_BAYT

    sinirda = Tv1Ureteci(oturum_no=5)
    sinirda.sira_no = icd.TAM_SAYI_SINIRI - 1
    sinirda.sonraki()
    assert sinirda.sira_no == 0  # 16 777 215'ten sonra 0 (Karar Ö4)


def test_mesaj_sayaci_yanki_ve_iletileni_ayirir_bosluk_olcer():
    kisi = Tv1Ureteci(oturum_no=9).sonraki()
    yanki = _cozulmus(kisi, icd.COMPID_PX4)
    iletilen = _cozulmus(kisi, icd.COMPID_GONDERICI)
    assert mesaj_anahtari(yanki) == "1/1 DEBUG_FLOAT_ARRAY[KISI_BRG/1] (yankı)"
    assert mesaj_anahtari(iletilen) == "1/191 DEBUG_FLOAT_ARRAY[KISI_BRG/1] (router iletti)"

    sayac = MesajSayaci()
    for an in (0.0, 0.1, 0.2, 0.7):
        sayac.ekle(yanki, an)
    sayac.ekle(iletilen, 0.75)
    s = sayac.sayaclar[mesaj_anahtari(yanki)]
    assert s.adet == 4
    assert s.en_uzun_bosluk == pytest.approx(0.5)
    assert sayac.en_uzun_bosluk_hepsi == pytest.approx(0.5)
    ozet = sayac.ozet(1.0)
    assert "toplam 5 mesaj" in ozet
    assert "(router iletti)" in ozet
