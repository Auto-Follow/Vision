"""Vision zinciri (m12) GG2: kare kaynaklari (video, picamera2 sahte modulle)."""

import os
import sys
import time
import types

import cv2
import numpy as np
import pytest

from vision.zincir.kaynaklar import Picamera2Kaynagi, VideoKaynagi


def _video_yaz(yol, n=10, boyut=(64, 48), fps=10.0):
    """n frames of a known colour (BGR on disk, as OpenCV writes): frame i has blue = 10 * i."""
    yazici = cv2.VideoWriter(str(yol), cv2.VideoWriter_fourcc(*"MJPG"), fps, boyut)
    assert yazici.isOpened()
    for i in range(n):
        kare = np.zeros((boyut[1], boyut[0], 3), np.uint8)
        kare[:, :] = (10 * i, 0, 200)  # B, G, R: red with a growing blue
        yazici.write(kare)
    yazici.release()


def _hepsini_al(kaynak, n, sure_s=5.0):
    kareler = []
    bitis = time.monotonic() + sure_s
    while len(kareler) < n and time.monotonic() < bitis:
        kare = kaynak.al(0.05, resim_gerekli=True)
        if kare is not None:
            kareler.append(kare)
    return kareler


def test_video_kaynagi_her_kare_ve_kare_zamanlari(tmp_path):
    video = tmp_path / "kamera.avi"
    _video_yaz(video)
    kaynak = VideoKaynagi({"dosya": str(video), "her_kare": True, "kare_hizi": None})
    kaynak.ac()
    try:
        kareler = _hepsini_al(kaynak, 10)
    finally:
        kaynak.kapat()
    assert len(kareler) == 10  # her_kare: none is dropped
    assert [k.kare_no for k in kareler] == list(range(1, 11))
    assert [k.t_cekim for k in kareler] == pytest.approx([i / 10.0 for i in range(10)])
    ilk = kareler[0].resim
    assert ilk.shape == (48, 64, 3) and ilk.dtype == np.uint8
    assert not ilk.flags.writeable
    assert ilk[24, 32, 0] > 150 and ilk[24, 32, 2] < 60  # RGB: red first

    # kamera_kareler.csv next to the video (the recording's format, step 4): times from it, repeated
    # frames (kopya = 1) are skipped
    satirlar = ["kare_no,t_sim,t_duvar,kopya"]
    satirlar += [f"{i},{100 + 0.034 * i:.3f},0,{1 if i == 4 else 0}" for i in range(10)]
    (tmp_path / "kamera_kareler.csv").write_text("\n".join(satirlar) + "\n")
    kaynak = VideoKaynagi({"dosya": str(video), "her_kare": True, "kare_hizi": None})
    kaynak.ac()
    try:
        kareler = _hepsini_al(kaynak, 9)
        assert kaynak.al(0.2, resim_gerekli=True) is None  # the end of the video
    finally:
        kaynak.kapat()
    beklenen = [100 + 0.034 * i for i in range(10) if i != 4]
    assert [k.t_cekim for k in kareler] == pytest.approx(beklenen)
    assert kareler[4].atlanan == 1  # the repeated frame before it


def test_picamera2_kaynagi_sahte_modulle(monkeypatch):
    class SahteIstek:
        def __init__(self, no):
            self.no = no

        def make_array(self, ad):
            assert ad == "main"
            dizi = np.zeros((4, 6, 3), np.uint8)
            dizi[:, :] = (10, 20, 30)  # in memory B, G, R
            return dizi

        def get_metadata(self):
            return {"SensorTimestamp": 5_000_000_000 + self.no * 33_000_000}

        def release(self):
            pass

    class SahtePicamera2:
        def __init__(self):
            self.no = 0

        def create_video_configuration(self, main, controls):
            assert main == {"size": (6, 4), "format": "RGB888"}
            assert controls == {"FrameRate": 30.0}
            return {"main": main}

        def configure(self, ayar):
            pass

        def start(self):
            pass

        def capture_request(self):
            time.sleep(0.01)
            self.no += 1
            return SahteIstek(self.no)

        def stop(self):
            pass

        def close(self):
            pass

    sahte = types.ModuleType("picamera2")
    sahte.Picamera2 = SahtePicamera2
    monkeypatch.setitem(sys.modules, "picamera2", sahte)
    kaynak = Picamera2Kaynagi(
        {"genislik": 6, "yukseklik": 4, "kare_hizi": 30.0, "renk_sirasi": "BGR"}
    )
    kaynak.ac()
    try:
        kareler = _hepsini_al(kaynak, 2)
    finally:
        kaynak.kapat()
    assert len(kareler) == 2
    assert tuple(kareler[0].resim[0, 0]) == (30, 20, 10)  # turned into R, G, B
    assert kareler[1].t_cekim > kareler[0].t_cekim
    assert kareler[0].t_cekim == pytest.approx(5.0, abs=1.0)  # [ns] -> [s]
    assert kaynak.simdi() == pytest.approx(time.monotonic(), abs=0.1)


GZ_KUYRUKLARI = ("GZ_TRANSPORT_SNDHWM", "GZ_TRANSPORT_RCVHWM")


def test_gz_kuyruklarini_sinirla_yalniz_konmamislari():
    # ram_0612 (06.12): gz-transport keeps 1000 messages a connection by default; a 1920x1080
    # frame is 6.2 MB, so a subscriber that fell behind filled 13 GiB in about a minute. 50: 1.7 s
    from vision.zincir import kaynaklar

    assert kaynaklar.GZ_KUYRUK_SINIRI == 50
    assert kaynaklar.GZ_KUYRUK_DEGISKENLERI == GZ_KUYRUKLARI
    ortam = {"GZ_TRANSPORT_SNDHWM": "200", "GZ_TRANSPORT_RCVHWM": ""}  # empty: gz's own 1000
    kaynaklar.gz_kuyruklarini_sinirla(ortam)
    assert ortam == {"GZ_TRANSPORT_SNDHWM": "200", "GZ_TRANSPORT_RCVHWM": "50"}


@pytest.mark.parametrize(
    ("kullanicinin", "beklenen"),
    [({}, ("50", "50")), ({"GZ_TRANSPORT_RCVHWM": "7"}, ("50", "7"))],
)
def test_gz_dugumu_kuyruk_sinirini_dugumden_once_koyar(monkeypatch, kullanicinin, beklenen):
    # gz-transport reads the variables when the process's first Node() is made: what the node sees
    from vision.zincir import kaynaklar

    gorulen = []

    class SahteNode:
        def __init__(self):
            gorulen.append(tuple(os.environ.get(ad) for ad in GZ_KUYRUKLARI))

    sahte = types.ModuleType("gz.transport13")
    sahte.Node = SahteNode
    monkeypatch.setitem(sys.modules, "gz.transport13", sahte)
    monkeypatch.setattr(kaynaklar, "_gz_dugumu", None)
    for ad in GZ_KUYRUKLARI:
        monkeypatch.delenv(ad, raising=False)
    for ad, deger in kullanicinin.items():
        monkeypatch.setenv(ad, deger)
    assert isinstance(kaynaklar.gz_dugumu(), SahteNode)
    assert gorulen == [beklenen]
