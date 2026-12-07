"""Overlay çizimi ve ekran kararı.

Overlay NumPy dizisi üzerinde OpenCV (headless) ile çizilir; Qt, picamera2, Wayland veya ekran
gerekmez. Ekran kararı sahte saat/uyku ile sınanır: testler 30 s beklemez. Wayland soketi
``tmp_path``'te gerçek bir Unix soketi olarak oluşturulur (Linux; CI ve Pi Linux).

Seçilen kişi testlerinde ``SecilenKisi`` elle kurulur; açılar doğrultudan hesaplanmaz, çizim
yalnızca ``sira`` ve açı alanlarını kullanır.
"""

import math
import socket

import numpy as np
import pytest

from vision.overlay import (
    KUTU_RENGI,
    SECILEN_KUTU_RENGI,
    EkranHatasi,
    aci_metni,
    ekran_karari,
    liste_satirlari,
    overlay_ciz,
)
from vision.tespit_donusumu import SecilenKisi
from vision.yolo_nms import Kutu

ANA_BOYUT = (1920, 1080)
OVERLAY_BOYUTU = (960, 540)


def _kutu(x1, y1, x2, y2, conf):
    return Kutu(x1, y1, x2, y2, (x1 + x2) / 2, (y1 + y2) / 2, conf)


def _secilen(sira=0, azimut_der=12.34, yukselis_der=-20.06):
    return SecilenKisi(
        sira=sira, govde=(1.0, 0.0, 0.0), azimut_der=azimut_der, yukselis_der=yukselis_der
    )


def _metin_pikselleri(katman):
    """Metin pikselleri: alfa > 0 ve R = G = B (beyaz, gri ya da koyu kenar).

    Kutu ve artı renklidir (yeşil, sarı); metin onların üstüne çizildiği yerde de gridir.
    """
    kirmizi, yesil, mavi, alfa = (katman[:, :, kanal] for kanal in range(4))
    return (alfa > 0) & (kirmizi == yesil) & (yesil == mavi)


def _satir_bantlari(maske):
    """Maskede dolu satırların ardışık bantları: [(ilk satır, son satır), ...]."""
    satirlar = np.flatnonzero(maske.any(axis=1))
    kopukluk = np.flatnonzero(np.diff(satirlar) > 1)
    ilkler = np.r_[satirlar[0], satirlar[kopukluk + 1]]
    sonlar = np.r_[satirlar[kopukluk], satirlar[-1]]
    return list(zip(ilkler.tolist(), sonlar.tolist(), strict=True))


class SahteSaat:
    """Uyku çağrısıyla ilerleyen monotonik saat [s]; her uykudan sonra bir kanca çalışır."""

    def __init__(self, kanca=None):
        self.simdi = 1000.0
        self.uykular = []
        self.kanca = kanca

    def saat(self):
        return self.simdi

    def uyku(self, sure_s):
        self.uykular.append(sure_s)
        self.simdi += sure_s
        if self.kanca is not None:
            self.kanca(self)


def _unix_soketi(yol):
    """Yolda dinlenmeyen ama dosya sisteminde soket olarak görünen bir Unix soketi açar."""
    sok = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    sok.bind(str(yol))
    return sok


def test_tespit_yokken_yalnizca_fps_metni_opaktir():
    katman = overlay_ciz([], 29.8, ana_boyut=ANA_BOYUT, overlay_boyutu=OVERLAY_BOYUTU)

    assert katman.shape == (540, 960, 4)
    assert katman.dtype == np.uint8
    alfa = katman[:, :, 3]
    satirlar, sutunlar = np.nonzero(alfa)
    assert satirlar.size > 0  # FPS metni çizildi
    # FPS metni sağ üstte tek satırdır; geri kalan her yer saydamdır.
    assert satirlar.max() < 40
    assert sutunlar.min() > 960 // 2
    assert not alfa[40:, :].any()
    assert not alfa[:, : 960 // 2].any()


def test_kutu_kenarlari_olceklenmis_konumda_opaktir():
    # 1920x1080'de (400, 200)-(1000, 800) → 960x540 overlay'de (200, 100)-(500, 400).
    kutu = _kutu(400.0, 200.0, 1000.0, 800.0, 0.87)

    katman = overlay_ciz([kutu], 30.0, ana_boyut=ANA_BOYUT, overlay_boyutu=OVERLAY_BOYUTU)

    alfa = katman[:, :, 3]
    for y, x in [(100, 300), (400, 300), (250, 200), (250, 500), (100, 200), (400, 500)]:
        assert alfa[y, x] == 255, (y, x)
        assert tuple(katman[y, x, :3]) != (0, 0, 0)  # kutu rengi, koyu kenar değil
    # Kutunun içi ve dışındaki uzak bir bölge saydamdır (çizim kayda giden kareye değil
    # ayrı katmana yapılır; katman yalnızca çizilen yerde opaktır).
    assert not alfa[150:350, 250:450].any()
    assert not alfa[450:, 600:].any()
    # cx, cy, conf etiketi kutunun hemen altındadır.
    assert alfa[405:430, 200:400].any()


def test_liste_satir_siniri_asilinca_arti_n_satiri_yazilir():
    kutular = [_kutu(10.0 * i, 10.0, 10.0 * i + 50, 90.0, 0.9 - 0.01 * i) for i in range(10)]

    satirlar = liste_satirlari(kutular, 29.84, en_cok_satir=4)

    assert satirlar[0] == "FPS 29.8 | kisi 10"
    assert len(satirlar) == 1 + 4
    assert satirlar[1] == "#1 25, 50, 0.90"
    assert satirlar[3] == "#3 45, 50, 0.88"
    assert satirlar[-1] == "+7"

    # Sınır tam doluysa "+N" yoktur; FPS bilinmiyorsa "-" yazılır.
    tam = liste_satirlari(kutular[:4], None, en_cok_satir=4)
    assert tam[0] == "FPS - | kisi 4"
    assert len(tam) == 5
    assert not any(satir.startswith("+") for satir in tam)
    # Overlay metni ASCII'dir (OpenCV Hershey yazı tipi Türkçe harf çizemez).
    assert all(satir.isascii() for satir in satirlar + tam)


# 1920x1080 ana akışta iki kişi; 960x540 katmanda (200, 100)-(500, 400) ve (650, 200)-(850, 450).
# İkinci kutu, etiketi ve sağ üst liste katmanın 600. sütununun sağında kalır. İki kutunun da
# altında etiket ve açı satırı için yer vardır (blok kenara yaslanıp kutuyu örtmez).
IKI_KISI = [
    _kutu(400.0, 200.0, 1000.0, 800.0, 0.91),
    _kutu(1300.0, 400.0, 1700.0, 900.0, 0.62),
]


def test_secilen_yoksa_katman_ayni_kalir_secilen_diger_cizimleri_degistirmez():
    alt_kenardaki = [_kutu(400.0, 600.0, 1000.0, 1080.0, 0.87)]
    for kutular in ([], IKI_KISI[:1], IKI_KISI, alt_kenardaki):
        varsayilan = overlay_ciz(kutular, 29.8, ana_boyut=ANA_BOYUT, overlay_boyutu=OVERLAY_BOYUTU)
        bos = overlay_ciz(
            kutular, 29.8, ana_boyut=ANA_BOYUT, overlay_boyutu=OVERLAY_BOYUTU, secilen=None
        )
        assert np.array_equal(varsayilan, bos)

    duz = overlay_ciz(IKI_KISI, 29.8, ana_boyut=ANA_BOYUT, overlay_boyutu=OVERLAY_BOYUTU)
    secili = overlay_ciz(
        IKI_KISI, 29.8, ana_boyut=ANA_BOYUT, overlay_boyutu=OVERLAY_BOYUTU, secilen=_secilen()
    )

    assert not np.array_equal(secili, duz)
    # İkinci kutu, etiketi ve sağ üst liste piksel piksel aynıdır.
    assert np.array_equal(secili[:, 600:], duz[:, 600:])
    # Seçilen kişinin etiketi yerinde kalır (açı satırı onun altına eklenir).
    assert np.array_equal(secili[403:427, 195:400], duz[403:427, 195:400])


@pytest.mark.parametrize(("overlay_boyutu", "kol"), [((960, 540), 6), ((1920, 1080), 12)])
def test_secilen_kutu_sari_digeri_yesil_merkezinde_olcekli_arti_vardir(overlay_boyutu, kol):
    olcek = overlay_boyutu[0] / ANA_BOYUT[0]
    for sira in (0, 1):  # sira kutular indeksidir (0 tabanlı); etiketteki #<sıra> 1 tabanlı
        katman = overlay_ciz(
            IKI_KISI,
            30.0,
            ana_boyut=ANA_BOYUT,
            overlay_boyutu=overlay_boyutu,
            secilen=_secilen(sira),
        )

        for indeks, kutu in enumerate(IKI_KISI):
            beklenen = SECILEN_KUTU_RENGI if indeks == sira else KUTU_RENGI
            x1, y1, x2, y2 = (round(d * olcek) for d in (kutu.x1, kutu.y1, kutu.x2, kutu.y2))
            orta_x, orta_y = (x1 + x2) // 2, (y1 + y2) // 2
            for y, x in [(y1, orta_x), (y2, orta_x), (orta_y, x1), (orta_y, x2)]:
                assert tuple(katman[y, x]) == beklenen, (sira, indeks, y, x)

        merkez_x = round(IKI_KISI[sira].cx * olcek)
        merkez_y = round(IKI_KISI[sira].cy * olcek)
        # Artının kolları merkezden ±kol piksel boyunca opak ve sarıdır.
        for kayma in range(-kol, kol + 1):
            assert tuple(katman[merkez_y, merkez_x + kayma]) == SECILEN_KUTU_RENGI, kayma
            assert tuple(katman[merkez_y + kayma, merkez_x]) == SECILEN_KUTU_RENGI, kayma
        # Kolların dışındaki köşegen noktalar ve kol uçlarının ötesi saydamdır.
        kosegen = 2 * kol // 3
        uc_otesi = 3 * kol // 2
        for dx, dy in [
            (kosegen, kosegen),
            (-kosegen, kosegen),
            (kosegen, -kosegen),
            (-kosegen, -kosegen),
            (uc_otesi, 0),
            (-uc_otesi, 0),
            (0, uc_otesi),
            (0, -uc_otesi),
        ]:
            assert katman[merkez_y + dy, merkez_x + dx, 3] == 0, (dx, dy)

    # secilen.sira kutular aralığında olmalıdır (başka bir karenin sonucu verilmiş olur).
    for kutular in (IKI_KISI, []):
        with pytest.raises(ValueError, match="secilen.sira"):
            overlay_ciz(
                kutular,
                30.0,
                ana_boyut=ANA_BOYUT,
                overlay_boyutu=overlay_boyutu,
                secilen=_secilen(len(kutular)),
            )


def test_aci_metni_bir_ondalikli_isaretli_ascii_ve_sonlu_aci_ister():
    ornekler = {
        (12.34, -20.06): "az +12.3 yk -20.1",
        (0, 5): "az +0.0 yk +5.0",
        # Yuvarlamada sıfıra inen negatif değer "-0.0" değil "+0.0" yazılır.
        (-0.0, -0.04): "az +0.0 yk +0.0",
        (np.float64(-179.96), 90.0): "az -180.0 yk +90.0",
    }
    for (azimut, yukselis), beklenen in ornekler.items():
        metin = aci_metni(azimut, yukselis)
        assert metin == beklenen
        # Overlay metni ASCII'dir: "°" ve Unicode eksi (U+2212) yazılmaz.
        assert metin.isascii()

    for gecersiz in (math.nan, math.inf, -math.inf, True, "12.3", None):
        with pytest.raises(ValueError, match="azimut_der"):
            aci_metni(gecersiz, 0.0)
        with pytest.raises(ValueError, match="yukselis_der"):
            aci_metni(0.0, gecersiz)


def test_aci_satiri_etiketin_altinda_alt_kenarda_etiketle_birlikte_yaslanir():
    sutunlar = slice(203, 400)  # etiket sütunları; kutunun sol kenarı (199-201) dışarıda
    # Serbest durum: kutu (200, 100)-(500, 400); etiketin altında yer var.
    serbest = [_kutu(400.0, 200.0, 1000.0, 800.0, 0.87)]
    duz = overlay_ciz(serbest, 30.0, ana_boyut=ANA_BOYUT, overlay_boyutu=OVERLAY_BOYUTU)
    secili = overlay_ciz(
        serbest, 30.0, ana_boyut=ANA_BOYUT, overlay_boyutu=OVERLAY_BOYUTU, secilen=_secilen()
    )

    # Etiketin altındaki satır bölgesi düz çizimde boştur, seçilende metin vardır.
    satir_bolgesi = (slice(429, 455), slice(195, 400))
    assert not duz[satir_bolgesi][:, :, 3].any()
    assert _metin_pikselleri(secili)[satir_bolgesi].sum() > 100
    assert not secili[455:, :, 3].any()
    serbest_bantlar = _satir_bantlari(_metin_pikselleri(secili)[:, sutunlar])
    assert len(serbest_bantlar) == 2  # etiket ve açı satırı

    # Alt kenar: kutu katmanın altına değer; blok düz çizimdeki etiketle aynı alt sınıra
    # yaslanır, etiket bir satır yukarı çıkar (kutunun içine girer).
    alt_kenar = [_kutu(400.0, 600.0, 1000.0, 1080.0, 0.87)]
    alt_duz = overlay_ciz(alt_kenar, 30.0, ana_boyut=ANA_BOYUT, overlay_boyutu=OVERLAY_BOYUTU)
    alt_secili = overlay_ciz(
        alt_kenar, 30.0, ana_boyut=ANA_BOYUT, overlay_boyutu=OVERLAY_BOYUTU, secilen=_secilen()
    )
    (duz_bandi,) = _satir_bantlari(_metin_pikselleri(alt_duz)[:, sutunlar])
    alt_bantlar = _satir_bantlari(_metin_pikselleri(alt_secili)[:, sutunlar])
    assert alt_bantlar[-1][1] <= duz_bandi[1]
    assert alt_bantlar[0][0] < duz_bandi[0] - 15

    # Etiket ile açı satırı birlikte kayar: bantların boyu ve aralığı aynıdır, açı satırı
    # kesilmeden aynı piksellerle çizilir. (Etiket metni kutu merkezini içerdiği için farklıdır.)
    kayma = alt_bantlar[0][0] - serbest_bantlar[0][0]
    assert alt_bantlar == [(ilk + kayma, son + kayma) for ilk, son in serbest_bantlar]
    aci_ilk, aci_son = serbest_bantlar[1]
    assert np.array_equal(
        alt_secili[aci_ilk + kayma : aci_son + kayma + 1, sutunlar],
        secili[aci_ilk : aci_son + 1, sutunlar],
    )

    # Sağ kenar: kutu (850, 100)-(959, 400); blok katmana sığsın diye sola kayar. İki satır
    # serbest durumdaki gibi aynı sol sütundan başlar (satırlar ayrı ayrı yaslanmaz).
    sag_kenar = [_kutu(1700.0, 200.0, 1920.0, 800.0, 0.87)]
    sag_secili = overlay_ciz(
        sag_kenar, 30.0, ana_boyut=ANA_BOYUT, overlay_boyutu=OVERLAY_BOYUTU, secilen=_secilen()
    )

    def ilk_sutunlar(katman):
        maske = _metin_pikselleri(katman)
        return [np.flatnonzero(maske[ilk : son + 1].any(axis=0))[0] for ilk, son in serbest_bantlar]

    serbest_sol = ilk_sutunlar(secili)
    sag_sol = ilk_sutunlar(sag_secili)
    assert sag_sol[0] < 850
    assert sag_sol[1] - sag_sol[0] == serbest_sol[1] - serbest_sol[0]
    assert not _metin_pikselleri(sag_secili)[300:, OVERLAY_BOYUTU[0] - 2 :].any()


def test_ekran_kapali_ise_pencere_acilmaz_ve_beklenmez(tmp_path):
    saat = SahteSaat()

    karar = ekran_karari(
        "kapali",
        {"WAYLAND_DISPLAY": "wayland-0", "XDG_RUNTIME_DIR": str(tmp_path)},
        soket="wayland-0",
        bekleme_s=30.0,
        saat=saat.saat,
        uyku=saat.uyku,
    )

    assert karar.pencere is False
    assert karar.wayland_display is None
    assert saat.uykular == []


def test_otomatik_wayland_display_tanimliysa_pencere_acilir(tmp_path):
    saat = SahteSaat()

    karar = ekran_karari(
        "otomatik",
        {"WAYLAND_DISPLAY": "wayland-1", "XDG_RUNTIME_DIR": str(tmp_path)},
        soket="wayland-0",
        bekleme_s=30.0,
        saat=saat.saat,
        uyku=saat.uyku,
    )

    assert karar.pencere is True
    assert karar.wayland_display is None  # ortam zaten doğru; çağıran değiştirmez
    assert saat.uykular == []


def test_otomatik_bekleme_sirasinda_soket_olusursa_pencere_ve_ortam_degeri(tmp_path):
    soketler = []

    def soketi_ucuncu_uykuda_ac(saat):
        if len(saat.uykular) == 3:
            soketler.append(_unix_soketi(tmp_path / "wayland-0"))

    saat = SahteSaat(kanca=soketi_ucuncu_uykuda_ac)
    ortam = {"XDG_RUNTIME_DIR": str(tmp_path)}
    try:
        karar = ekran_karari(
            "otomatik",
            ortam,
            soket="wayland-0",
            bekleme_s=30.0,
            saat=saat.saat,
            uyku=saat.uyku,
        )
    finally:
        for sok in soketler:
            sok.close()

    assert karar.pencere is True
    assert karar.wayland_display == "wayland-0"
    assert len(saat.uykular) == 3
    assert "WAYLAND_DISPLAY" not in ortam  # fonksiyon ortamı değiştirmez


def test_otomatik_soket_yoksa_bekleme_suresi_sonunda_penceresiz(tmp_path):
    # Aynı adlı normal dosya soket sayılmaz.
    (tmp_path / "wayland-0").write_text("")
    saat = SahteSaat()

    karar = ekran_karari(
        "otomatik",
        {"XDG_RUNTIME_DIR": str(tmp_path)},
        soket="wayland-0",
        bekleme_s=30.0,
        saat=saat.saat,
        uyku=saat.uyku,
    )

    assert karar.pencere is False  # çağıran Preview.NULL kullanır
    assert karar.wayland_display is None
    assert sum(saat.uykular) == pytest.approx(30.0)
    assert "wayland-0" in karar.sebep


def test_acik_soket_yoksa_hata_verir(tmp_path):
    saat = SahteSaat()

    with pytest.raises(EkranHatasi, match="wayland-0"):
        ekran_karari(
            "acik",
            {"XDG_RUNTIME_DIR": str(tmp_path)},
            soket="wayland-0",
            bekleme_s=30.0,
            saat=saat.saat,
            uyku=saat.uyku,
        )
    assert sum(saat.uykular) == pytest.approx(30.0)
