"""Overlay çizimi ve ekran kararı.

Overlay NumPy dizisi üzerinde OpenCV (headless) ile çizilir; Qt, picamera2, Wayland veya ekran
gerekmez. Ekran kararı sahte saat/uyku ile sınanır: testler 30 s beklemez. Wayland soketi
``tmp_path``'te gerçek bir Unix soketi olarak oluşturulur (Linux; CI ve Pi Linux).
"""

import socket

import numpy as np
import pytest

from vision.overlay import (
    EkranHatasi,
    ekran_karari,
    liste_satirlari,
    overlay_ciz,
)
from vision.yolo_nms import Kutu

ANA_BOYUT = (1920, 1080)
OVERLAY_BOYUTU = (960, 540)


def _kutu(x1, y1, x2, y2, conf):
    return Kutu(x1, y1, x2, y2, (x1 + x2) / 2, (y1 + y2) / 2, conf)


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
