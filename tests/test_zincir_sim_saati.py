"""Vision zinciri (m12): the simulation is started again while the chain stays open (its clock goes
back to the start). The chain must work in the new simulation, and nothing of the old one may ever
be sent."""

import time

import pytest

from vision.zincir.bloklar import EnGuvenli, GovdeDogrultusuYon, GroundTruthKutu, KutuDinleyici
from vision.zincir.bozucu import Bozucu
from vision.zincir.dongu import Zincir
from vision.zincir.golge import GolgeKarsilastirma
from vision.zincir.gonderici import MavlinkGonderici
from vision.zincir.kaynaklar import GzKaynagi, Picamera2Kaynagi, VideoKaynagi
from vision.zincir.sozlesmeler import Kare, Kutu
from vision.zincir.tarif import ayar_kur, depo_koku

SITL = str(depo_koku() / "config" / "kamera" / "sitl.yaml")
ORTA = Kutu(1102.0, 548.0, 1202.0, 748.0, 1.0)
KARE_S = 0.032


class SimKaynagi:
    """A simulation played by the test: every frame and the clock at the times the test gives."""

    sim_saati = True

    def __init__(self):
        self.no = 0
        self.kamera_bilgisi = None
        self.saat = None
        self._kare = None

    def ver(self, t, gec_s=0.004):
        self.no += 1
        self.saat = t + gec_s
        self._kare = Kare(t, self.no, 2304, 1296, t_duvar_gelis=time.monotonic())

    def al(self, bekle_s, resim_gerekli):
        kare, self._kare = self._kare, None
        return kare

    def simdi(self):
        return self.saat

    def bak(self):
        pass

    def bitti(self):
        return False

    def sayaclar(self):
        return {"atlanan": 0}

    def kapat(self):
        pass


class PiKaynagi(SimKaynagi):
    """A source that is no simulation (the Pi's camera)."""

    sim_saati = False


class KutuAlgilayici:
    ad = "kutular"
    kare_gerekli = False

    def __init__(self):
        self.kutular = [ORTA]
        self.hata = False

    def algila(self, kare):
        if self.hata:
            raise RuntimeError("bozuk")
        return list(self.kutular)


class KalpAtisi:
    type = 2
    base_mode = 128

    def get_type(self):
        return "HEARTBEAT"

    def get_srcComponent(self):  # noqa: N802 (pymavlink's name)
        return 1


class SahtePx4:
    """A link with PX4 always there; keeps the AF_LOS it was given: (time [us], data)."""

    def __init__(self):
        self.mav = self
        self.alinan = []
        self.kapandi = False
        self._sira = False

    def recv_match(self, blocking):
        self._sira = not self._sira
        return KalpAtisi() if self._sira else None

    def debug_float_array_send(self, zaman_us, ad, no, veri):
        self.alinan.append((zaman_us, veri))

    def close(self):
        self.kapandi = True


class Kayit:
    klasor = "kayit"

    def __init__(self):
        self.olaylar = []
        self.satirlar = []

    def olay(self, t, olay, not_=""):
        self.olaylar.append((olay, not_))

    def satir(self, ad, satir):
        if ad == "af_los":
            self.satirlar.append(satir)

    def kapat(self):
        pass


class Deneme:
    """A chain with a played simulation and played PX4 links."""

    def __init__(self, tmp_path, kaynak=None, algilayici=None):
        yol = tmp_path / "t.yaml"
        yol.write_text("ad: t\nalgilayici: kusursuz_kutu\n")
        self.linkler = []
        self.yazilan = []
        self.kaynak = kaynak or SimKaynagi()
        self.kayit = Kayit()
        self.algilayici = algilayici or KutuAlgilayici()
        self.z = Zincir(
            ayar_kur(yol),
            self.kaynak,
            self.algilayici,
            EnGuvenli(),
            GovdeDogrultusuYon(SITL),
            yaz=self.yazilan.append,
            kayit=self.kayit,
            gonderici_kur=self._gonderici,
        )

    def _gonderici(self):
        link = SahtePx4()
        self.linkler.append(link)
        return MavlinkGonderici("/dev/yok", 1, 0.5, baglanti_kur=lambda *_, **__: link)

    def kareler(self, t, n):
        sonuclar = []
        for i in range(n):
            self.kaynak.ver(t + i * KARE_S)
            sonuclar.append(self.z.adim())
        return sonuclar

    def etkin(self, t):
        """The active mode, asked for in the simulation from t [s] on (about 1 s)."""
        cevaplar = []
        self.z.kip_iste("etkin", cevap=lambda tamam, mesaj: cevaplar.append((tamam, mesaj)))
        self.kareler(t, 30)
        return cevaplar

    def yeniden(self):
        return [(o, n) for o, n in self.kayit.olaylar if o == "sim yeniden başladı"]


def test_kaynaklardan_yalniz_gz_simdir():
    assert GzKaynagi.sim_saati is True
    assert not getattr(Picamera2Kaynagi, "sim_saati", False)
    assert not getattr(VideoKaynagi, "sim_saati", False)


def test_sim_yeniden_acilinca_shadow_kararlari_surer(tmp_path):
    d = Deneme(tmp_path)
    assert [s.karar for s in d.kareler(90.0, 20)] == ["gonder"] * 20
    yeni = d.kareler(1.0, 50)
    assert [s.karar for s in yeni[:2]] == ["denetim"] * 2  # not sure yet: the old frame rule
    assert [s.karar for s in yeni[2:]] == ["gonder"] * 48
    assert [s.seq for s in yeni[2:]] == list(range(21, 69))  # the shadow's counter goes on
    assert len(d.yeniden()) == 1
    assert sum("sim yeniden başladı" in s.lower() for s in d.yazilan) == 1
    assert [s.karar for s in d.kareler(1.0 + 50 * KARE_S, 5)] == ["gonder"] * 5
    d.kareler(30.0, 5)
    d.kareler(1.0, 10)  # started again once more
    assert len(d.yeniden()) == 2


@pytest.mark.parametrize("geri", [0.1, 1.9, 5.0, 80.0])
def test_tek_geri_kare_eskisi_gibi_reddedilir(tmp_path, geri):
    d = Deneme(tmp_path)
    d.etkin(90.0)
    d.kareler(91.0, 10)
    for n in range(2):  # one frame, then two in a row
        t = 92.0 + n
        assert d.kareler(t, 1)[0].karar == "gonder"
        assert [s.karar for s in d.kareler(t - geri, n + 1)] == ["denetim"] * (n + 1)
        assert [s.karar for s in d.kareler(t + KARE_S, 5)] == ["gonder"] * 5
    assert d.yeniden() == [] and d.z.kip == "etkin"
    zamanlar = [z for z, _ in d.linkler[0].alinan]
    assert zamanlar == sorted(zamanlar)  # never an older picture


def test_az_geri_giden_saat_yeniden_baslama_sayilmaz(tmp_path):
    d = Deneme(tmp_path)
    d.kareler(90.0, 10)
    assert [s.karar for s in d.kareler(89.0, 20)] == ["denetim"] * 20
    assert d.yeniden() == []


def test_ayni_anda_iki_sim_acikken_olay_seli_olmaz(tmp_path):
    d = Deneme(tmp_path)
    d.etkin(90.0)
    for i in range(50):
        d.kareler(92.0 + i * KARE_S, 1)
        assert d.kareler(3.0 + i * KARE_S, 1)[0].karar == "denetim"
    assert d.yeniden() == [] and d.z.kip == "etkin"


def test_sim_olmayan_kaynakta_saat_geri_giderse_hicbir_sey_degismez(tmp_path):
    d = Deneme(tmp_path, PiKaynagi())
    d.etkin(90.0)
    d.kareler(91.0, 5)
    assert [s.karar for s in d.kareler(1.0, 30)] == ["denetim"] * 30
    assert d.yeniden() == [] and d.z.kip == "etkin" and not d.linkler[0].kapandi


def test_active_mode_shadow_a_doner_ve_yeniden_secilince_sayac_1(tmp_path):
    d = Deneme(tmp_path)
    assert d.etkin(90.0)[-1][0] is True and d.z.kip == "etkin"
    d.kareler(91.0, 10)
    eski = d.linkler[0]
    once = len(eski.alinan)
    assert once > 10
    d.kareler(1.0, 30)
    assert d.z.kip == "golge" and d.z.mavlink is None and eski.kapandi
    assert len(eski.alinan) == once  # nothing was sent after the restart
    olay = d.yeniden()
    assert len(olay) == 1 and "shadow mode" in olay[0][1]
    # chosen again in the new simulation: through every step of the change, from counter 1
    assert d.etkin(2.0)[-1][0] is True and d.z.kip == "etkin"
    yeni = d.linkler[1].alinan
    assert [v[4] for _, v in yeni] == [float(i + 1) for i in range(len(yeni))]
    assert all(z < 10e6 for z, _ in yeni)


def test_suren_active_gecisi_iptal_olur(tmp_path):
    d = Deneme(tmp_path)
    cevaplar = []
    d.z.kip_iste("etkin", cevap=lambda tamam, mesaj: cevaplar.append((tamam, mesaj)))
    d.kareler(90.0, 5)
    assert d.z.gecis is not None and d.z.gecis["durum"] == "susuyor"
    d.kareler(1.0, 5)
    assert d.z.gecis is None and d.z.kip == "golge" and d.z.mavlink is None
    assert len(cevaplar) == 1 and cevaplar[0][0] is False
    assert "yeniden başladı" in cevaplar[0][1]
    assert d.linkler[0].alinan == []


def test_eski_simin_bekleyen_karari_yeni_simde_gitmez(tmp_path):
    """A decision waiting in Gecikme when the simulation closed: at the same time of the new
    simulation its age would look fresh."""
    d = Deneme(tmp_path)
    d.z.bozucu.ayarla(gecikme_ms=300)
    d.kareler(40.0, 20)
    assert d.z.bozucu.bekleyen > 0
    d.kayit.satirlar.clear()
    d.kareler(1.0, 3)
    d.kaynak.saat = 41.0  # the new simulation's clock passes the old decisions' time
    d.z.bakim()
    assert not [s for s in d.kayit.satirlar if float(s["t_kare"]) > 30 and s["karar"] == "gonder"]
    assert [s.karar for s in d.kareler(41.5, 20)] == ["gonder"] * 20


def test_gecikme_kuyrugu_kare_gelmeden_de_bosalir():
    b = Bozucu(gecikme_ms=1000)
    b.ekle(20.0, "eski sim")
    assert b.hazir(20.5) == [] and b.bekleyen == 1  # waits for its time
    assert b.hazir(3.0) == []  # the clock went back; no new frame yet
    b.ekle(3.0, "yeni sim")
    assert b.hazir(21.5) == ["yeni sim"]


def test_gecikme_kuyrugunda_eski_kararin_arkasindaki_yeni_karar_beklemez():
    b = Bozucu(gecikme_ms=100)
    b.ekle(20.0, "eski sim")
    b.ekle(3.0, "yeni sim")
    b.hazir(3.2)
    b.ekle(3.3, "yeni sim 2")
    assert b.hazir(3.5) == ["yeni sim 2"]


def test_eski_simin_kutusu_yeni_simin_karesine_verilmez(tmp_path):
    """No box messages in the new simulation: the old boxes must not come back at their times."""
    dinleyici = KutuDinleyici()
    d = Deneme(tmp_path, algilayici=GroundTruthKutu(dinleyici, 0.5, 0.0))
    d.z.kutu_dinleyici = dinleyici
    for i in range(10):
        dinleyici.ekle(90.0 + i * KARE_S, [1102.0, 548.0, 1202.0, 748.0, 1.0])
    assert all(s.kutular for s in d.kareler(90.0, 10))
    d.kareler(1.0, 5)
    assert not any(s.kutular for s in d.kareler(90.0, 10))


def test_yeni_simin_gelmis_kutulari_unutulmaz(tmp_path):
    dinleyici = KutuDinleyici()
    d = Deneme(tmp_path, algilayici=GroundTruthKutu(dinleyici, 0.5, 0.0))
    d.z.kutu_dinleyici = dinleyici
    dinleyici.ekle(90.0, [1102.0, 548.0, 1202.0, 748.0, 1.0])
    d.kareler(90.0, 1)
    for i in range(6):
        dinleyici.ekle(1.0 + i * KARE_S, [1102.0, 548.0, 1202.0, 748.0, 1.0])
    assert all(s.kutular for s in d.kareler(1.0, 6))


def test_gecmis_unutulur_ve_kamera_yeniden_denetlenir(tmp_path):
    d = Deneme(tmp_path)
    k = d.z.kamera
    dogru = (k["genislik"], k["yukseklik"], k["fx"], k["fy"], k["cx"], k["cy"])
    d.kaynak.kamera_bilgisi = dogru
    d.z.golge = GolgeKarsilastirma(KutuDinleyici(), d.z.yon_blogu, 1.0, 10.0, 1, 0.0)
    d.kareler(90.0, 10)
    d.z.golge.ekle(90.4, 0.5)
    assert d.z.kamera_ayni is True and d.z.golge.ortanca == 0.5
    d.algilayici.kutular = []
    d.kareler(1.0, 3)
    assert d.z.onceki is None and d.z.son_yon == (1.0, 0.0, 0.0)
    assert d.z.golge.ortanca is None
    assert d.z.kamera_ayni is None and d.kaynak.kamera_bilgisi is None
    d.kaynak.kamera_bilgisi = (640, 480, 1.0, 1.0, 1.0, 1.0)  # the new simulation's camera
    d.kareler(1.2, 1)
    assert d.z.kamera_ayni is False
    cevaplar = []
    d.z.kip_iste("etkin", cevap=lambda tamam, mesaj: cevaplar.append(tamam))
    assert cevaplar == [False]


def test_hata_suresi_yeni_simde_bastan_sayilir_durmus_zincir_kendiliginden_surmez(tmp_path):
    d = Deneme(tmp_path)
    d.algilayici.hata = True
    d.kareler(90.0, 5)
    assert not d.z.durdu
    d.kareler(1.0, 45)  # failing for more than 1 s of the new simulation
    assert d.z.durdu
    d.algilayici.hata = False
    d.kareler(20.0, 2)
    assert [s.karar for s in d.kareler(1.0, 10)] == ["durdu"] * 10
    assert len(d.yeniden()) == 2


@pytest.mark.parametrize("dogru", [True, False])
def test_yeni_simin_ayni_kamerasi_da_denetlenir(tmp_path, dogru):
    """The new simulation tells the same camera as the old one: it is checked again, so a wrong
    camera never passes as unknown (the check runs only when the source tells another camera)."""
    d = Deneme(tmp_path)
    k = d.z.kamera
    bilgi = (k["genislik"], k["yukseklik"], k["fx"], k["fy"], k["cx"], k["cy"])
    if not dogru:
        bilgi = (640, 480, 1.0, 1.0, 1.0, 1.0)
    d.kaynak.kamera_bilgisi = bilgi
    d.kareler(90.0, 10)
    assert d.z.kamera_ayni is dogru
    d.kareler(1.0, 3)
    d.kaynak.kamera_bilgisi = bilgi  # the new simulation's camera_info
    d.kareler(1.0 + 3 * KARE_S, 1)
    assert d.z.kamera_ayni is dogru
    cevaplar = []
    d.z.kip_iste("etkin", cevap=lambda tamam, mesaj: cevaplar.append(tamam))
    assert cevaplar == ([] if dogru else [False])


def _golge_uyarisi_acik(d):
    """A shadow comparison whose warning is on (median 20 deg over 1 deg), as in a team member's
    trial of a block that forgets the camera tilt."""
    d.z.golge = GolgeKarsilastirma(KutuDinleyici(), d.z.yon_blogu, 1.0, 10.0, 5, 0.0)
    d.kareler(90.0, 5)
    for i in range(6):
        d.z.golge.ekle(90.2 + i * 0.01, 20.0)
    assert d.z.golge.uyari


def _active_cevabi(d, t0):
    cevap = []
    d.z.kip_iste("etkin", cevap=lambda tamam, mesaj: cevap.append((tamam, mesaj)))
    d.kareler(t0, 30)
    return cevap


def test_golge_uyarisi_yeni_simde_sifirlanir_ve_active_secilince_cokmez(tmp_path):
    d = Deneme(tmp_path)
    _golge_uyarisi_acik(d)
    d.kareler(1.0, 5)  # the new simulation: the old comparison is forgotten, its warning too
    assert d.z.golge.ortanca is None and not d.z.golge.uyari
    cevap = _active_cevabi(d, 1.0 + 5 * KARE_S)
    assert cevap and cevap[-1][0] is True and "UYARI" not in cevap[-1][1]
    assert d.z.kip == "etkin"


def test_golge_penceresi_bosken_suren_uyari_active_cevabinda_sayisiz_yazilir(tmp_path):
    # the person out of view longer than the window: too few values, the warning stays on
    d = Deneme(tmp_path)
    _golge_uyarisi_acik(d)
    d.kareler(101.0, 5)
    assert d.z.golge.ortanca is None and d.z.golge.uyari
    cevap = _active_cevabi(d, 101.0 + 5 * KARE_S)
    assert cevap and cevap[-1][0] is True and "UYARI" in cevap[-1][1]
    assert "None" not in cevap[-1][1] and d.z.kip == "etkin"
