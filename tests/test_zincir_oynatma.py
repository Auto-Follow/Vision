"""Vision zinciri (m12) GG17: kayittan oynatmanin istekleri (play, pause, seek, speed), durum
mesajinin oynatma alani ve oynatmada PX4'e hicbir sey gitmedigi (spec §22, §23)."""

import csv
import json
import socket
import threading
import time

import pytest
from sahte_deneme import T0, N, sahte_deneme

from vision.zincir import ana
from vision.zincir import ayar as vision_ayar
from vision.zincir.kayittan import PX4_YOK, oynatma_ayari
from vision.zincir.komut import istek_gonder


def _bos_kapi():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("127.0.0.1", 0))
    kapi = s.getsockname()[1]
    s.close()
    return kapi


def _oynatma(tmp_path, **anahtarlar):
    ayar = oynatma_ayari(sahte_deneme(tmp_path), kayit=str(tmp_path / "kayit"), **anahtarlar)
    ayar["durum"]["adresler"] = [f"127.0.0.1:{_bos_kapi()}"]
    ayar["komut"]["adres"] = f"127.0.0.1:{_bos_kapi()}"
    return ayar


class Calisan:
    """The chain of a playback, run in a thread as ana.calistir runs it (without the signals)."""

    def __init__(self, ayar):
        self.ayar = ayar
        self.zincir = ana.zincir_kur(ayar)
        self.dur = threading.Event()
        self.is_ = threading.Thread(target=self._dongu, daemon=True)

    def _dongu(self):
        while not self.dur.is_set() and not self.zincir.kaynak.bitti():
            self.zincir.adim()

    def __enter__(self):
        z = self.zincir
        z.kutu_dinleyici.abone_ol(None)
        z.kaynak.ac()
        z.kayit = ana.kayit_ac(self.ayar, z)
        z.yuz_ac()
        z.baslat()
        self.is_.start()
        return self

    def __exit__(self, *_):
        self.dur.set()
        self.is_.join(5)
        self.zincir.kapat()

    def iste(self, **istek):
        return istek_gonder(self.ayar["komut"]["adres"], istek, 5.0)


def _durum_bekle(alici, kosul, sure_s=10.0):
    son = time.monotonic() + sure_s
    while time.monotonic() < son:
        try:
            d = json.loads(alici.recvfrom(65536)[0])
        except TimeoutError:
            continue
        if kosul(d):
            return d
    raise AssertionError("beklenen durum gelmedi")


def test_oynatma_istekleri_ve_durumdaki_konum(tmp_path):
    ayar = _oynatma(tmp_path, duraklat=True)
    makine, kapi = ayar["durum"]["adresler"][0].split(":")
    alici = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    alici.bind((makine, int(kapi)))
    alici.settimeout(1.0)
    with Calisan(ayar) as c:
        d = _durum_bekle(alici, lambda d: d.get("oynatma", {}).get("kare_no") == 0)
        o = d["oynatma"]
        assert (o["durum"], o["hiz"], o["toplam"], o["t"]) == ("duraklatildi", "gercek", N, T0)
        assert o["preset"] == "ground_truth" and o["px4"] == "kayittan" and o["gercek"] is True
        assert o["yayin_gecikmesi_ms"] == 60.0 and o["px4_kaydi"] == ["px4.ulg"]
        gonderici = d["yuvalar"][-1]
        assert gonderici["status"] == "off" and gonderici["reason"] == PX4_YOK
        assert d["yuvalar"][0]["option"] == "kayittan" and d["kip"] == "golge"
        cevap = c.iste(komut="seek", kare_no=12)
        assert cevap["tamam"] and "kare 12" in cevap["mesaj"]
        d = _durum_bekle(alici, lambda d: d["oynatma"]["kare_no"] == 12)
        assert d["t_kare"] == pytest.approx(T0 + 1.2) and d["kare_no"] == 13
        assert d["gercek"] == {"box": True, "direction": True}  # the record's ground truth
        cevap = c.iste(komut="seek", t=T0 + 0.31)
        _durum_bekle(alici, lambda d: d["oynatma"]["kare_no"] == 3)
        assert not c.iste(komut="seek", kare_no=999)["tamam"]
        assert c.iste(komut="speed", hiz="kare")["tamam"]
        assert not c.iste(komut="speed", hiz="hizli")["tamam"]
        assert c.iste(komut="play")["tamam"]
        d = _durum_bekle(alici, lambda d: d["oynatma"]["durum"] == "bitti")
        assert d["oynatma"]["kare_no"] == N - 1 and d["oynatma"]["hiz"] == "kare"
        assert d["yuvalar"][1]["metrikler"]["recall"] == 1.0  # the perfect box from the record
        assert d["yuvalar"][3]["metrikler"]["err_median_deg"] == pytest.approx(0.0, abs=1e-3)
        assert c.iste(komut="pause")["tamam"]
    alici.close()


def test_oynatmada_px4e_hicbir_sey_gitmez(tmp_path):
    px4 = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)  # a "PX4" listening on the link
    px4.bind(("127.0.0.1", 0))
    px4.settimeout(0.2)
    ayar = _oynatma(tmp_path, hiz="kare", bitince="cik")
    ayar["kip"] = "etkin"  # even if the settings asked for the active kip
    ayar["mavlink"]["baglanti"] = f"udpout:127.0.0.1:{px4.getsockname()[1]}"
    ayar["mavlink"]["golgede_dinle"] = True
    with Calisan(ayar) as c:
        cevap = c.iste(komut="kip", kip="etkin")
        assert not cevap["tamam"] and "PX4'e hiçbir şey gönderilmez" in cevap["mesaj"]
        c.is_.join(20)
        assert c.zincir.kaynak.durum == "bitti"
        assert c.zincir.mavlink is None and c.zincir.kip == "golge"
        assert c.zincir.sayaclar["gonderilen"] == 0 and c.zincir.sayaclar["islenen"] == N
    gelen = 0
    try:
        while True:
            px4.recvfrom(65536)
            gelen += 1
    except TimeoutError:
        pass
    px4.close()
    assert gelen == 0
    with (tmp_path / "kayit" / "af_los.csv").open() as f:
        satirlar = list(csv.DictReader(f))
    assert len(satirlar) == N and all(r["gonderildi"] == "0" for r in satirlar)


def test_canli_zincirde_oynatma_istegi_reddedilir(tmp_path):
    from test_zincir_durum_ayar import Calistirici, _ayar, _zincir

    ayar = _ayar(tmp_path)
    zincir = _zincir(tmp_path, ayar)
    with Calistirici(zincir):
        cevap = istek_gonder(ayar["komut"]["adres"], {"komut": "play"}, 5.0)
    assert not cevap["tamam"] and "kayıttan oynatma yok" in cevap["mesaj"]


def test_vision_ayar_oynatma_sozcukleri():
    istek = vision_ayar.istek_kur
    assert istek(["oynat"]) == {"komut": "play"}
    assert istek(["duraklat"]) == {"komut": "pause"}
    assert istek(["git", "1234"]) == {"komut": "seek", "kare_no": 1234}
    assert istek(["git", "t=107,97"]) == {"komut": "seek", "t": 107.97}
    assert istek(["hiz", "kare"]) == {"komut": "speed", "hiz": "kare"}
    assert istek(["karsilastir", "algilayici", "coco_onnx", "v02_onnx"]) == {
        "komut": "compare", "yuva": "algilayici", "a": "coco_onnx", "b": "v02_onnx",
    }  # fmt: skip
    assert istek(["karsilastir", "pikselden_yon", "sim_gercek_yon", "canli"]) == {
        "komut": "compare", "tur": "canli", "yuva": "pikselden_yon", "b": "sim_gercek_yon",
    }  # fmt: skip
    assert istek(["karsilastir", "dur"]) == {"komut": "compare", "dur": True}
    assert istek(["karsilastir", "algilayici", "a", "b", "taban=coco_onnx"])["taban"] == "coco_onnx"
    with pytest.raises(ValueError):
        istek(["git", "bir"])
