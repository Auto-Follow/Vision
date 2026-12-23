"""Vision zinciri (m12): canli metrikler (son 30 s; acik bloklar, K12). Tanimlar prototipin
degerlendir.py'si ve m8'in olcutu ile ayni."""

import math
import time

import pytest

from vision.zincir.bloklar import EnGuvenli, GovdeDogrultusuYon, KutuDinleyici
from vision.zincir.dongu import Zincir
from vision.zincir.durum import durum_paketi
from vision.zincir.golge import GolgeKarsilastirma
from vision.zincir.katalog import katalog_oku
from vision.zincir.metrikler import METRIK_ADLARI, KareKaydi, Metrikler, iou
from vision.zincir.slotlar import SLOTLAR
from vision.zincir.sozlesmeler import Kare, Kutu, aci_deg
from vision.zincir.tarif import ayar_kur, depo_koku

SITL = str(depo_koku() / "config" / "kamera" / "sitl.yaml")
DOGRU = [1100.0, 500.0, 1200.0, 800.0]  # the true box of the person [px]


def _kayit(t, kutular, gercek, secilen=None, hedef=None, yon=None, **ek):
    if secilen is None and kutular:
        secilen = max(kutular, key=lambda k: k[4])
    return KareKaydi(
        t=t,
        kutular=kutular,
        secilen=secilen,
        hedef_var=bool(secilen) if hedef is None else hedef,
        yon=yon,
        gercek=gercek,
        **ek,
    )


def test_algilama_metrikleri_elle_hesapla_ayni():
    m = Metrikler()
    tam = [*DOGRU, 1.0]
    yarim_kutu = (1110.0, 520.0, 1190.0, 640.0, 0.8)  # IoU 0.32 with the true box
    m.kare_ekle(_kayit(1.0, [(1100.0, 500.0, 1200.0, 800.0, 0.9)], tam))  # found, IoU 1
    m.kare_ekle(_kayit(2.0, [yarim_kutu], tam))  # found (IoU >= 0.3)
    m.kare_ekle(_kayit(3.0, [(1170.0, 750.0, 1270.0, 950.0, 0.4)], tam))  # missed, IoU < 0.3
    m.kare_ekle(_kayit(4.0, [], tam))  # missed
    m.kare_ekle(_kayit(5.0, [(0.0, 0.0, 50.0, 50.0, 0.3)], [*DOGRU, 0.2]))  # not visible: false
    m.kare_ekle(_kayit(6.0, [], []))  # behind the camera, nothing found: right
    a, gercek = m.slot("algilayici")
    assert gercek is True and a["frames"] == 6 and a["visible_frames"] == 4
    assert a["recall"] == pytest.approx(2 / 4, abs=1e-4)
    # false boxes: frame 3 (IoU 0.08 < 0.1) and frame 5 (the person is not visible): 2 of 6
    assert iou((1170.0, 750.0, 1270.0, 950.0), DOGRU) < 0.1
    assert a["false_alarm"] == pytest.approx(2 / 6, abs=1e-4)
    assert a["iou_median"] == pytest.approx((1.0 + iou(yarim_kutu[:4], DOGRU)) / 2, abs=1e-3)
    assert a["confidence_median"] == pytest.approx(
        0.6, abs=1e-4
    )  # of the selected boxes: .9 .8 .4 .3
    h, _ = m.slot("hedef_secici")
    assert h["selected"] == 4
    assert h["right_person"] == pytest.approx(2 / 4, abs=1e-4) and h[
        "target_true"
    ] == pytest.approx(3 / 4, abs=1e-4)


def test_yon_hatasi_takim_icinde_ve_tek_basina():
    m10 = GovdeDogrultusuYon(SITL)
    egimsiz = (1.0, 0.0, 0.0)  # the direction of a block that forgot the tilt at the middle
    dogru = m10.yon(Kutu(1102.0, 548.0, 1202.0, 748.0, 1.0))
    m = Metrikler()
    for i in range(10):
        m.kare_ekle(
            _kayit(
                1.0 + i / 30,
                [(1102.0, 548.0, 1202.0, 748.0, 0.9)],
                [1102.0, 548.0, 1202.0, 748.0, 1.0, *dogru],
                yon=egimsiz,
                yalniz_yon=dogru if i % 2 else egimsiz,
            )
        )
    y, gercek = m.slot("pikselden_yon")
    assert gercek is True and y["frames"] == 10
    assert y["err_median_deg"] == pytest.approx(35.0, abs=0.05)
    assert y["err_max_deg"] == pytest.approx(aci_deg(egimsiz, dogru), abs=1e-4)
    assert y["alone_median_deg"] == pytest.approx(35.0 / 2, abs=0.05)  # half 0, half 35
    # without the true direction (5 numbers): no ground truth, nulls
    m = Metrikler()
    m.kare_ekle(_kayit(1.0, [(1102.0, 548.0, 1202.0, 748.0, 0.9)], [*DOGRU, 1.0], yon=egimsiz))
    y, gercek = m.slot("pikselden_yon")
    assert gercek is False and y["err_median_deg"] is None and y["alone_median_deg"] is None


def test_pencere_30_s_bozucu_ve_gonderici():
    m = Metrikler()
    for i in range(1200):  # 40 s at 30 frames a second
        t = i / 30
        m.kare_ekle(_kayit(t, [], None, karar="atla" if i % 3 else "yok", atlanan=1))
        if i % 3 == 0:
            m.gonderim_ekle(t, 80.0 + (i % 2), gercek=False)
    m.ret_ekle(39.9, "denetim")
    m.ret_ekle(39.9, "eski")
    m.ret_ekle(1.0, "eski")  # out of the window
    k, gercek = m.slot("kare_kaynagi", camera_same=True)
    assert gercek is True and k["camera_same"] is True
    assert 895 <= k["frames"] <= 902 and k["fps"] == pytest.approx(30.0, abs=0.1)
    assert k["dropped"] == k["frames"]
    b, gercek = m.slot("bozucu", delay_ms=80.0, her=3)
    assert gercek is False and b["delay_ms"] == 80.0 and b["her"] == 3
    assert b["skipped_share"] == pytest.approx(2 / 3, abs=0.01)
    assert b["age_median_ms"] in (80.0, 81.0, 80.5)
    g, _ = m.slot("gonderici")
    assert g["shadow"] == pytest.approx(300, abs=2) and g["sent"] == 0
    assert g["refused"] == 1 and g["old"] == 1
    assert g["msg_hz"] == pytest.approx(10.0, abs=0.1)


def test_ground_truth_yokken_olculer_kalir():
    m = Metrikler()
    m.kare_ekle(_kayit(1.0, [(0.0, 0.0, 10.0, 10.0, 0.7)], None, algila_ms=55.0))
    m.kare_ekle(_kayit(1.1, [(0.0, 0.0, 10.0, 10.0, 0.5)], None, algila_ms=65.0))
    a, gercek = m.slot("algilayici")
    assert gercek is False and a["recall"] is None and a["false_alarm"] is None
    assert a["ms_median"] == pytest.approx(60.0, abs=1e-4) and a[
        "confidence_median"
    ] == pytest.approx(0.6, abs=1e-4)
    k, gercek = m.slot("kare_kaynagi", camera_same=None)
    assert gercek is False and k["camera_same"] is None


def test_katalogdaki_metrik_adlari_uretilenlerle_ayni():
    m = Metrikler()
    m.kare_ekle(_kayit(1.0, [], None))
    katalog = katalog_oku()
    for slot in SLOTLAR:
        uretilen, _ = m.slot(slot)
        assert set(uretilen) - {"window_s", "frames"} == set(METRIK_ADLARI[slot]), slot
        assert set(katalog[slot]["metrikler"]) == set(METRIK_ADLARI[slot]), slot


class Kaynak:
    kamera_bilgisi = None

    def __init__(self):
        self.no, self.t = 0, 50.0

    def ac(self):
        pass

    def al(self, bekle_s, resim_gerekli):
        self.no += 1
        self.t += 1 / 30
        return Kare(self.t, self.no, 2304, 1296)

    def simdi(self):
        return self.t + 0.03

    def bak(self):
        pass

    def bitti(self):
        return False

    def sayaclar(self):
        return {"atlanan": 0}

    def kapat(self):
        pass


class Algilayici:
    ad, tur, kare_gerekli = "kutu", "dosya", False

    def algila(self, kare):
        return [Kutu(1102.0, 548.0, 1202.0, 748.0, 0.9)]


def test_zincirde_metrikler_durum_paketinde(tmp_path):
    ayar = ayar_kur(depo_koku() / "config" / "tarifler" / "ground_truth.yaml")
    kaynak, dinleyici, m10 = Kaynak(), KutuDinleyici(), GovdeDogrultusuYon(SITL)
    zincir = Zincir(ayar, kaynak, Algilayici(), EnGuvenli(), m10, yaz=lambda s: None)
    zincir.kutu_dinleyici = dinleyici
    zincir.golge = GolgeKarsilastirma(dinleyici, m10, 1.0, 10.0, 10, 0.01)
    los = m10.yon(Kutu(1102.0, 548.0, 1202.0, 748.0, 1.0))
    try:
        for _ in range(40):
            dinleyici.ekle(kaynak.t + 1 / 30, [1102.0, 548.0, 1202.0, 748.0, 1.0, *los])
            zincir.adim()
        zincir.metrikler.son_hesap = -math.inf  # the next packet computes again
        paket = durum_paketi(zincir)
    finally:
        zincir.kapat()
    slotlar = {s["slot"]: s for s in paket["yuvalar"]}
    assert paket["gercek"] == {"box": True, "direction": True}
    a = slotlar["algilayici"]
    assert a["gercek"] is True and a["metrikler"]["recall"] == 1.0
    assert a["metrikler"]["iou_median"] == pytest.approx(1.0, abs=1e-4)
    y = slotlar["pikselden_yon"]["metrikler"]
    assert y["err_median_deg"] == pytest.approx(0.0, abs=1e-4)
    assert y["alone_median_deg"] == pytest.approx(0.0, abs=1e-4)
    k = slotlar["kare_kaynagi"]["metrikler"]
    assert k["latency_ms"] == pytest.approx(30.0, abs=1.0)
    assert slotlar["gonderici"]["metrikler"]["shadow"] == 40
    assert time.monotonic()  # the packet was built without waiting
