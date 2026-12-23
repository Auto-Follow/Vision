"""Vision zinciri (m12): ground truth kutusu, yon blogu, en guvenli secici, golgede dongu."""

import math
import threading
import time

import pytest

from vision.zincir.bloklar import EnGuvenli, GovdeDogrultusuYon, GroundTruthKutu, KutuDinleyici
from vision.zincir.dongu import Zincir
from vision.zincir.sozlesmeler import Kare, Kutu
from vision.zincir.tarif import ayar_kur, depo_koku, tarif_bul

G, Y = 2304, 1296
SITL = depo_koku() / "config" / "kamera" / "sitl.yaml"


def _kare(t, no=1):
    return Kare(t_cekim=t, kare_no=no, genislik=G, yukseklik=Y, t_duvar_gelis=time.monotonic())


def test_kusursuz_kutu_damga_bekleme_kirpma_esik():
    dinleyici = KutuDinleyici()
    algilayici = GroundTruthKutu(dinleyici, gorunen_esigi=0.5, bekleme_s=0.05)
    assert algilayici.kare_gerekli is False
    dinleyici.ekle(10.000, [100.0, 200.0, 300.0, 600.0, 1.0])
    dinleyici.ekle(10.033, [-50.0, 200.0, 150.0, 600.0, 0.8])  # reaches beyond the left edge
    dinleyici.ekle(10.066, [2200.0, 200.0, 2500.0, 600.0, 0.3])  # less than half visible
    dinleyici.ekle(10.100, [])  # the person is behind the camera
    assert algilayici.algila(_kare(10.000)) == [Kutu(100.0, 200.0, 300.0, 600.0, 1.0)]
    assert algilayici.algila(_kare(10.0332)) == [
        Kutu(0.0, 200.0, 150.0, 600.0, 1.0)
    ]  # by stamp, cut
    assert algilayici.algila(_kare(10.066)) == []
    assert algilayici.algila(_kare(10.100)) == []
    t0 = time.monotonic()
    assert algilayici.algila(_kare(10.133)) == []  # never came: an empty frame after 50 ms
    assert 0.04 <= time.monotonic() - t0 < 0.5
    assert algilayici.kutu_gelmedi == 1
    # a box that comes while the frame waits for it is used
    threading.Timer(0.01, dinleyici.ekle, (10.166, [10.0, 10.0, 20.0, 40.0, 1.0])).start()
    assert algilayici.algila(_kare(10.166)) == [Kutu(10.0, 10.0, 20.0, 40.0, 1.0)]
    algilayici.gorunen_esigi = 0.25  # live setting: the next frame
    assert len(algilayici.algila(_kare(10.066))) == 1


def test_govde_dogrultusu_blogu_kamera_ortasi():
    blok = GovdeDogrultusuYon(str(SITL))
    yon = blok.yon(Kutu(1102.0, 548.0, 1202.0, 748.0, 1.0))  # its middle is (1152, 648)
    t = math.radians(35.0)
    assert yon == pytest.approx((math.cos(t), 0.0, math.sin(t)), abs=1e-6)
    assert blok.ad.startswith("govde_dogrultusu+sitl.yaml@")
    assert blok.kamera["genislik"] == G and blok.kamera["egim_deg"] == pytest.approx(35.0, abs=1e-4)
    # a box at the right edge: its middle is still inside m10's range
    assert blok.yon(Kutu(G - 1.0, 0.0, float(G), 1.0, 1.0)) is not None


def test_en_guvenli_secici():
    secici = EnGuvenli()
    a, b = Kutu(0, 0, 10, 10, 0.4), Kutu(20, 20, 40, 40, 0.9)
    assert secici.sec([a, b], None) is b
    assert secici.sec([a, b], a) is b  # no lock: the previous box does not matter
    assert secici.sec([], b) is None


class SahteKaynak:
    """Frames from a list; the clock is the time of the last frame plus 30 ms."""

    def __init__(self, kareler, kamera_bilgisi=None):
        self.kareler = list(kareler)
        self.son = None
        self.kamera_bilgisi = kamera_bilgisi

    def ac(self):
        pass

    def al(self, bekle_s, resim_gerekli):
        if not self.kareler:
            return None
        self.son = self.kareler.pop(0)
        return self.son

    def simdi(self):
        return None if self.son is None else self.son.t_cekim + 0.030

    def bak(self):
        pass

    def sayaclar(self):
        return {}

    def kapat(self):
        pass


class SahteAlgilayici:
    ad = "sahte"
    kare_gerekli = False

    def __init__(self, kutular_sirasi):
        self.sira = list(kutular_sirasi)

    def algila(self, kare):
        return self.sira.pop(0)


def test_golge_dongusu_karar_ve_kamera_denetimi():
    ayar = ayar_kur(tarif_bul("ground_truth"))
    kutu = Kutu(1102.0, 548.0, 1202.0, 748.0, 1.0)
    kareler = [_kare(1.0 + 0.033 * i, i + 1) for i in range(4)]
    cikti = []
    zincir = Zincir(
        ayar,
        SahteKaynak(kareler, kamera_bilgisi=(G, Y, 1773.925, 1773.925, 1152.0, 648.0)),
        SahteAlgilayici([[kutu], [], [kutu], []]),
        EnGuvenli(),
        GovdeDogrultusuYon(str(SITL)),
        yaz=cikti.append,
    )
    sonuclar = [zincir.adim() for _ in range(4)]
    assert [s.karar for s in sonuclar] == ["gonder", "yok", "gonder", "yok"]
    assert [s.seq for s in sonuclar] == [1, 2, 3, 4]  # shadow: the counter the messages would have
    assert [s.hedef_var for s in sonuclar] == [True, False, True, False]
    assert sonuclar[1].yon == sonuclar[0].yon  # "no target": the last valid direction
    assert sonuclar[0].yas_ms == pytest.approx(30.0)
    assert zincir.kamera_ayni is True
    assert any("Kamera değerleri" in s and "aynı" in s for s in cikti)
    assert zincir.adim() is None  # no frame

    # before any target: (1, 0, 0) with "no target"; camera values that differ: FARKLI
    cikti.clear()
    zincir = Zincir(
        ayar,
        SahteKaynak([_kare(2.0)], kamera_bilgisi=(1280, 720, 900.0, 900.0, 640.0, 360.0)),
        SahteAlgilayici([[]]),
        EnGuvenli(),
        GovdeDogrultusuYon(str(SITL)),
        yaz=cikti.append,
    )
    sonuc = zincir.adim()
    assert sonuc.karar == "yok" and sonuc.yon == (1.0, 0.0, 0.0)
    assert zincir.kamera_ayni is False
    assert any("farklı" in s for s in cikti)
