"""Vision zinciri (m12): AF_LOS gonderici, bozucu, golge/etkin kip."""

import math
import socket
import time

import pytest

from vision.zincir.bloklar import EnGuvenli, GovdeDogrultusuYon
from vision.zincir.bozucu import Bozucu
from vision.zincir.dongu import Zincir
from vision.zincir.gonderici import (
    GolgeGonderici,
    GonderimError,
    MavlinkGonderici,
    mavutil_al,
    udp_kapisi_bos_mu,
)
from vision.zincir.sozlesmeler import Kare, Kutu
from vision.zincir.tarif import ayar_kur, depo_koku

SITL = str(depo_koku() / "config" / "kamera" / "sitl.yaml")


def _bos_kapi():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("127.0.0.1", 0))
    kapi = s.getsockname()[1]
    s.close()
    return kapi


def _sahte_px4(kapi, armed=True):
    """A PX4 that sends its heartbeat to the chain's port (as PX4 SITL to 14540)."""
    px4 = mavutil_al().mavlink_connection(
        f"udpout:127.0.0.1:{kapi}", source_system=1, source_component=1
    )

    def kalp_atisi():
        px4.mav.heartbeat_send(2, 12, 128 if armed else 0, 0, 4)

    return px4, kalp_atisi


def _bekle(kosul, sure_s=3.0):
    bitis = time.monotonic() + sure_s
    while time.monotonic() < bitis:
        if kosul():
            return True
        time.sleep(0.005)
    return False


def test_gidis_donus_af_los_bicimi():
    kapi = _bos_kapi()
    gonderici = MavlinkGonderici(f"udpin:127.0.0.1:{kapi}", 921600, 0.5)
    gonderici.ac()
    px4, kalp_atisi = _sahte_px4(kapi)
    try:
        kalp_atisi()
        assert _bekle(lambda: (gonderici.oku(), gonderici.px4_bagli)[1])
        assert gonderici.armed is True
        yon = (0.6, 0.0, 0.8)
        seqler = [gonderici.gonder(10.0 + 0.033 * i, yon, i != 2, 20.0 + i) for i in range(3)]
        assert seqler == [1, 2, 3]
        alinan = []
        for _ in range(3):
            mesaj = px4.recv_match(type="DEBUG_FLOAT_ARRAY", blocking=True, timeout=2)
            assert mesaj is not None
            alinan.append(mesaj)
    finally:
        px4.close()
        gonderici.kapat()
    for i, m in enumerate(alinan):
        assert m.name == "AF_LOS" and m.array_id == 0
        assert m.get_srcSystem() == 1 and m.get_srcComponent() == 191
        assert m.time_usec == int((10.0 + 0.033 * i) * 1e6)
        assert m.data[0:3] == pytest.approx(list(yon))
        assert m.data[3] == pytest.approx(20.0 + i)  # age [ms]
        assert m.data[4] == i + 1  # counter
        assert m.data[5] == (0.0 if i == 2 else 1.0)  # target / no target
        assert len(m.data) == 58 and not any(m.data[6:])


def test_gonderim_oncesi_denetim():
    g = GolgeGonderici(en_eski_s=0.5)
    assert g.gonder(1.0, (1.0, 0.0, 0.0), True, 10.0) == 1
    for yon, t, yas, tur in [
        ((math.nan, 0.0, 0.0), 2.0, 10.0, "denetim"),
        ((0.9, 0.0, 0.0), 2.0, 10.0, "denetim"),
        ((1.0, 0.0, 0.0), 1.0, 10.0, "denetim"),  # the same frame again
        ((1.0, 0.0, 0.0), 2.0, 600.0, "eski"),  # older than 0.5 s
    ]:
        with pytest.raises(GonderimError) as hata:
            g.gonder(t, yon, True, yas)
        assert hata.value.tur == tur
    assert g.gonder(2.0, (0.0, 1.0, 0.0), False, 10.0) == 2  # no counter was used up


def test_bozucu_gecikme_ve_her():
    b = Bozucu(gecikme_ms=80, her=1)
    assert b.ekle(10.0, "a")
    assert b.hazir(10.079) == []
    assert b.hazir(10.080) == ["a"]  # on the source's clock
    b.ayarla(gecikme_ms=0, her=2)
    gecen = [b.ekle(11.0 + i, i) for i in range(4)]
    assert gecen in ([False, True, False, True], [True, False, True, False])  # one in two
    assert b.hazir(20.0) == [i for i in range(4) if gecen[i]]
    for yanlis in [{"her": 0}, {"her": 31}, {"gecikme_ms": 5000}, {"gecikme_ms": -1}]:
        with pytest.raises(ValueError):
            b.ayarla(**yanlis)


class CanliKaynak:
    """Frames on demand on the wall clock (the source's clock is time.monotonic())."""

    kamera_bilgisi = None

    def __init__(self):
        self.no = 0

    def ac(self):
        pass

    def al(self, bekle_s, resim_gerekli):
        time.sleep(0.01)
        self.no += 1
        return Kare(time.monotonic(), self.no, 2304, 1296, t_duvar_gelis=time.monotonic())

    def simdi(self):
        return time.monotonic()

    def bak(self):
        pass

    def bitti(self):
        return False

    def sayaclar(self):
        return {}

    def kapat(self):
        pass


class HepKutu:
    ad = "hep_kutu"
    kare_gerekli = False

    def algila(self, kare):
        return [Kutu(1102.0, 548.0, 1202.0, 748.0, 1.0)]


def _zincir(tmp_path, kapi, bekle_s=0.3):
    yol = tmp_path / "t.yaml"
    yol.write_text(
        "ad: t\nalgilayici: kusursuz_kutu\n"
        f"mavlink: {{baglanti: 'udpin:127.0.0.1:{kapi}', kalp_atisi_bekle_s: {bekle_s}}}\n"
    )
    ayar = ayar_kur(yol)
    return Zincir(
        ayar, CanliKaynak(), HepKutu(), EnGuvenli(), GovdeDogrultusuYon(SITL), yaz=lambda s: None
    )


def test_golge_etkin_gecisi_kapi_kalp_atisi_susma(tmp_path):
    kapi = _bos_kapi()
    zincir = _zincir(tmp_path, kapi)
    for _ in range(5):
        zincir.adim()
    assert zincir.kip == "golge" and udp_kapisi_bos_mu(f"udpin:127.0.0.1:{kapi}")  # nothing opened

    # the port taken (as by sim-yon, with SO_REUSEADDR): refused, the chain stays in the shadow
    tutan = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    tutan.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    tutan.bind(("127.0.0.1", kapi))
    cevaplar = []
    zincir.kip_iste("etkin", cevap=lambda t, m: cevaplar.append((t, m)))
    tutan.close()
    assert cevaplar == [(False, f"{kapi} kullanımda: sim_yon_paylas ya da başka bir gönderici "
                         "çalışıyor; önce onu kapat; shadow mode'da kalındı")]  # fmt: skip
    assert zincir.kip == "golge"

    # no heartbeat within 0.3 s: refused, the port is let go
    cevaplar.clear()
    zincir.kip_iste("etkin", cevap=lambda t, m: cevaplar.append((t, m)))
    assert _bekle(lambda: (zincir.adim(), bool(cevaplar))[1])
    assert cevaplar[0][0] is False and "heartbeat" in cevaplar[0][1]
    assert zincir.kip == "golge" and udp_kapisi_bos_mu(f"udpin:127.0.0.1:{kapi}")

    # PX4 there: active after its heartbeat and >= 0.6 s of silence, the counter from 1
    px4, kalp_atisi = _sahte_px4(kapi)
    try:
        cevaplar.clear()
        zincir.kip_iste("etkin", cevap=lambda t, m: cevaplar.append((t, m)))
        kalp_atisi()
        assert _bekle(lambda: (zincir.adim(), zincir.gecis is not None and
                               zincir.gecis["durum"] == "susuyor")[1])  # fmt: skip
        t_kalp = time.monotonic()
        assert _bekle(lambda: (zincir.adim(), bool(cevaplar))[1])
        assert cevaplar[0][0] is True and zincir.kip == "etkin"
        ilk = px4.recv_match(type="DEBUG_FLOAT_ARRAY", blocking=True, timeout=2)
        assert time.monotonic() - t_kalp >= 0.6
        assert ilk is not None and ilk.data[4] == 1 and ilk.data[5] == 1.0
        # active -> shadow: sending stops, the link closes
        zincir.kip_iste("golge")
        assert zincir.kip == "golge" and zincir.mavlink is None
    finally:
        px4.close()


FARKLI_KAMERA = (1280, 720, 900.0, 900.0, 640.0, 360.0)  # no profile of the sim has it


def test_farkli_kamera_active_moda_gecisi_durdurur(tmp_path):
    kapi = _bos_kapi()
    zincir = _zincir(tmp_path, kapi, bekle_s=5.0)
    zincir.adim()
    cevaplar = []
    zincir.kip_iste("etkin", cevap=lambda t, m: cevaplar.append((t, m)))
    assert zincir.gecis is not None  # PX4's heartbeat is waited for
    zincir.kaynak.kamera_bilgisi = FARKLI_KAMERA
    zincir.adim()
    assert zincir.gecis is None and zincir.kip == "golge" and zincir.mavlink is None
    assert len(cevaplar) == 1 and cevaplar[0][0] is False and "farklı" in cevaplar[0][1]


def test_farkli_kamera_active_modu_birakir(tmp_path):
    kapi = _bos_kapi()
    zincir = _zincir(tmp_path, kapi, bekle_s=5.0)
    px4, kalp_atisi = _sahte_px4(kapi)
    try:
        zincir.kip_iste("etkin")
        kalp_atisi()
        assert _bekle(lambda: (zincir.adim(), zincir.kip == "etkin")[1])
        zincir.kaynak.kamera_bilgisi = FARKLI_KAMERA
        sonuc = zincir.adim()  # this very frame: its direction would be wrong
        assert zincir.kip == "golge" and zincir.mavlink is None
        assert sonuc.seq is None or not zincir.gonderici.gercek
        assert zincir.son_olay.startswith("shadow mode'a dönüldü: kamera değerleri farklı")
    finally:
        px4.close()


class SahteBaglanti:
    def __init__(self, bozuk):
        self.bozuk = bozuk
        self.mav = self

    def recv_match(self, blocking):
        if self.bozuk:
            raise OSError("seri hat koptu")
        return None

    def debug_float_array_send(self, *argumanlar):
        if self.bozuk:
            raise OSError("seri hat koptu")

    def close(self):
        pass


def test_seri_baglanti_koparsa_yeniden_acilir():
    saat = [0.0]
    denemeler = []
    sonuclar = [SahteBaglanti(bozuk=True), OSError("yok"), OSError("yok"), SahteBaglanti(False)]

    def kur(baglanti, **_):
        denemeler.append(saat[0])
        sonuc = sonuclar.pop(0)
        if isinstance(sonuc, Exception):
            raise sonuc
        return sonuc

    g = MavlinkGonderici("/dev/ttyAMA0", 921600, 0.5, baglanti_kur=kur, saat=lambda: saat[0])
    g.ac()
    g.oku()  # the link breaks: no exception comes out
    assert g.kopma == 1 and g.armed is None
    with pytest.raises(GonderimError):
        g.gonder(1.0, (1.0, 0.0, 0.0), True, 1.0)
    for adim in range(200):
        saat[0] = adim * 0.1
        g.oku()
    assert len(denemeler) == 4  # the first opening and three attempts
    aralar = [b - a for a, b in zip(denemeler[1:], denemeler[2:], strict=False)]
    assert aralar == sorted(aralar) and aralar[-1] > aralar[0]  # growing waits
    assert g.gonder(2.0, (1.0, 0.0, 0.0), True, 1.0) == 1
