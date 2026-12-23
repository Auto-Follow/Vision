"""The simulation's camera is 1920 x 1080 by default (05.12: the real camera, Pi 5 + Camera Module 3
at 1920 x 1080, 30 FPS, the whole field of view; Autopilot model.sdf), 2304 x 1296 when the sim is
opened with KAMERA_BOYUTU=2304x1296 (and in the records before 05.12). The chain's pixel to
direction (m10, with the camera profile) must use the camera values of the frames it
gets: a profile of another size gives wrong directions, and the follow mode flies after them."""

import math

import pytest
from sahte_deneme import sahte_deneme

from vision.zincir.bloklar import GovdeDogrultusuYon, kamera_profili_sec, kamera_sozlugu
from vision.zincir.dongu import Zincir
from vision.zincir.kayittan import oynatma_ayari
from vision.zincir.sozlesmeler import Kare, Kutu
from vision.zincir.tarif import ayar_kur, depo_koku, tarif_bul

HFOV = 1.151917  # [rad] model.sdf: the same at both sizes
EGIM = math.radians(35.0)  # the camera looks 35 deg down
KAMERA_DIZINI = depo_koku() / "config" / "kamera"


def gazebo(g, y):
    """camera_info of Gazebo for a camera of g x y pixels and HFOV (W, H, fx, fy, cx, cy): fx from
    the projection matrix in float (as Gazebo's sensor works it out), the middle at (W/2, H/2)."""
    f = float(f"{g / 2 / math.tan(HFOV / 2):.4f}")
    return (g, y, f, f, g / 2, y / 2)


def beklenen_yon(u, v, g, y):
    """The direction to pixel (u, v) of a g x y camera of the model, worked out here on its own:
    the ray in the camera ((u - cx) / fx right, (v - cy) / fy down, 1 forward), the camera's axes in
    the body FRD (forward (cos 35, 0, sin 35), right (0, 1, 0), down (-sin 35, 0, cos 35))."""
    _, _, f, _, cx, cy = gazebo(g, y)
    sag, asagi = (u - cx) / f, (v - cy) / f
    c, s = math.cos(EGIM), math.sin(EGIM)
    d = (c - asagi * s, sag, s + asagi * c)
    n = math.sqrt(sum(x * x for x in d))
    return tuple(x / n for x in d)


def aci(a, b):
    return math.degrees(
        math.acos(max(-1.0, min(1.0, sum(x * y for x, y in zip(a, b, strict=True)))))
    )


def kutu(u, v, yari=20.0):
    return Kutu(u - yari, v - yari, u + yari, v + yari, 1.0)


def test_simin_profilinin_kamerasi_varsayilan_1920x1080():
    ayar = ayar_kur(tarif_bul("ground_truth"))
    k = kamera_sozlugu(ayar["kamera_profili"])
    assert (k["genislik"], k["yukseklik"]) == (1920, 1080)
    assert k["fx"] == k["fy"] == pytest.approx(960 / math.tan(HFOV / 2), abs=1e-3)
    assert (k["cx"], k["cy"]) == (960.0, 540.0)
    assert k["egim_deg"] == pytest.approx(35.0, abs=1e-4)
    # the two cameras of the sim, the default first; 2304 x 1296 is m10 profile as it is
    assert ayar["kamera_profilleri"] == [
        str(KAMERA_DIZINI / "sitl_1920x1080.yaml"),
        str(KAMERA_DIZINI / "sitl.yaml"),
    ]
    assert kamera_sozlugu(ayar["kamera_profilleri"][1])["genislik"] == 2304


@pytest.mark.parametrize(
    "u, v, aci_derece",
    [
        (960.0, 540.0, 0.0),  # the middle of the picture: the optical axis, 35 deg down
        (0.0, 540.0, 33.0),  # the left edge: half of the horizontal field of view (66 deg)
        (
            1919.5,
            540.0,
            32.986,
        ),  # the middle of the last pixel on the right (m10 takes up to W - 0.5)
        (960.0, 0.0, 20.07),  # the top edge: half of the vertical field of view (40.13 deg)
        (1919.5, 1079.5, 36.673),  # the lower right corner
    ],
)
def test_m10_yonu_1920x1080_karesinde_dogru(u, v, aci_derece):
    """The follow mode flies after this direction: m10 with the sim profile on a box of the 1920 x
    1080 frame gives the direction to that pixel (the middle of the picture: the optical axis)."""
    blok = GovdeDogrultusuYon(ayar_kur(tarif_bul("ground_truth"))["kamera_profili"])
    yon = blok.yon(kutu(u, v))
    assert yon == pytest.approx(beklenen_yon(u, v, 1920, 1080), abs=1e-6)
    eksen = (math.cos(EGIM), 0.0, math.sin(EGIM))
    assert aci(yon, eksen) == pytest.approx(aci_derece, abs=0.01)
    if u > 960:
        assert yon[1] > 0  # right of the nose


def test_2304_profili_1920_karesinde_yanlis_yon_verirdi():
    """Why the profile has to be the frames' own: the middle of a 1920 x 1080 frame through the
    2304 x 1296 profile (cx 1152, cy 648) is a point 6 deg off the optical axis."""
    eski = GovdeDogrultusuYon(str(KAMERA_DIZINI / "sitl.yaml"))
    hata = aci(eski.yon(kutu(960.0, 540.0)), beklenen_yon(960.0, 540.0, 1920, 1080))
    assert hata > 6.0


def test_profil_secimi_kameranin_boyu_ve_degerleriyle():
    profiller = ayar_kur(tarif_bul("ground_truth"))["kamera_profilleri"]
    assert kamera_profili_sec(profiller, gazebo(1920, 1080)) == profiller[0]
    assert kamera_profili_sec(profiller, gazebo(2304, 1296)) == profiller[1]
    assert (
        kamera_profili_sec(profiller, (2304, 1296, 1773.925, 1773.925, 1152.0, 648.0))
        == profiller[1]
    )
    assert kamera_profili_sec(profiller, (1280, 720, 900.0, 900.0, 640.0, 360.0)) is None
    # the right size with other values (another field of view) is no camera of the sim
    assert kamera_profili_sec(profiller, (1920, 1080, 1200.0, 1200.0, 960.0, 540.0)) is None
    assert kamera_profili_sec([], gazebo(1920, 1080)) is None


class SahteKaynak:
    def __init__(self, kamera_bilgisi, g, y, n=3):
        self.kamera_bilgisi = kamera_bilgisi
        self.kareler = [Kare(1.0 + 0.033 * i, i + 1, g, y) for i in range(n)]

    def al(self, bekle_s, resim_gerekli):
        return self.kareler.pop(0) if self.kareler else None

    def bak(self):
        pass

    def bitti(self):
        return not self.kareler

    def sayaclar(self):
        return {}

    def simdi(self):
        return 1.0


class OrtaKutu:
    kare_gerekli = False
    ad = "orta"

    def algila(self, kare):
        return [kutu(kare.genislik / 2, kare.yukseklik / 2)]


def zincir(bilgi, g, y):
    ayar = ayar_kur(tarif_bul("ground_truth"))
    cikti = []
    from vision.zincir.bloklar import EnGuvenli

    z = Zincir(
        ayar,
        SahteKaynak(bilgi, g, y),
        OrtaKutu(),
        EnGuvenli(),
        GovdeDogrultusuYon(ayar["kamera_profili"]),
        yaz=cikti.append,
    )
    return z, cikti


@pytest.mark.parametrize(
    "g, y, profil", [(1920, 1080, "sitl_1920x1080.yaml"), (2304, 1296, "sitl.yaml")]
)
def test_canli_zincir_kaynagin_kamerasinin_profilini_kullanir(g, y, profil):
    """The sim opened with either size: the chain takes the profile of the camera camera_info tells,
    before the frame is worked; the middle of the frame is then the optical axis (AYNI)."""
    z, cikti = zincir(gazebo(g, y), g, y)
    sonuc = z.adim()
    assert z.kamera_ayni is True
    assert z.ayar["kamera_profili"] == str(KAMERA_DIZINI / profil)
    assert (z.kamera["genislik"], z.kamera["yukseklik"]) == (g, y)
    assert sonuc.yon == pytest.approx((math.cos(EGIM), 0.0, math.sin(EGIM)), abs=1e-6)
    assert any("aynı" in s for s in cikti)
    assert any("Kamera profili seçildi" in s for s in cikti) == (g == 2304)  # told when it changes


def test_canli_zincir_bilinmeyen_kamerada_farkli_der_ve_profili_degistirmez():
    z, cikti = zincir((1280, 720, 900.0, 900.0, 640.0, 360.0), 1280, 720)
    z.adim()
    assert z.kamera_ayni is False
    assert z.ayar["kamera_profili"] == str(KAMERA_DIZINI / "sitl_1920x1080.yaml")
    assert any("farklı" in s for s in cikti)


def test_sim_yeniden_baska_boyda_acilinca_zincir_yeni_kameraya_gecer():
    """The chain left running while the sim is opened again with the other size (camera_info
    changes): the next frame is worked with the new camera's profile."""
    z, cikti = zincir(gazebo(1920, 1080), 1920, 1080)
    z.adim()
    assert z.ayar["kamera_profili"].endswith("sitl_1920x1080.yaml")
    z.kaynak.kamera_bilgisi = gazebo(2304, 1296)
    z.kaynak.kareler = [Kare(5.0, 9, 2304, 1296)]
    sonuc = z.adim()
    assert z.ayar["kamera_profili"].endswith("sitl.yaml") and z.kamera_ayni is True
    assert sonuc.yon == pytest.approx((math.cos(EGIM), 0.0, math.sin(EGIM)), abs=1e-6)


def test_eski_2304_kaydi_kendi_kamerasinin_profiliyle_oynatilir(tmp_path):
    """A record of before 05.12 (2304 x 1296 on its card) is played with the 2304 x 1296 profile,
    a 1920 x 1080 one with the default: the directions and metrics of old records stay as they
    were."""
    eski = oynatma_ayari(sahte_deneme(tmp_path / "eski"))
    assert eski["kamera_profili"] == str(KAMERA_DIZINI / "sitl.yaml")
    assert any("2304×1296" in n for n in eski["oynatma"]["notlar"])
    kamera = dict(
        zip(("genislik", "yukseklik", "fx", "fy", "cx", "cy"), gazebo(1920, 1080), strict=True)
    )
    yeni = oynatma_ayari(
        sahte_deneme(tmp_path / "yeni", kart={"sim": {"rota": "takip_testi", "kamera": kamera}})
    )
    assert yeni["kamera_profili"] == str(KAMERA_DIZINI / "sitl_1920x1080.yaml")
    assert not any("kamera" in n for n in yeni["oynatma"]["notlar"])


def test_kayit_metrikleri_dogru_kutuyu_kaydin_kamerasina_kirpar(tmp_path, monkeypatch):
    """The true box is cut to the record's picture: 1920 x 1080 for a new record (a box reaching to
    u 2100 ends at 1920), 2304 x 1296 for one that does not tell its camera (before 05.12)."""
    from vision.zincir import karsilastir
    from vision.zincir import kayit_metrikleri as km

    g = {"box_u_min": "1800", "box_v_min": "900", "box_u_max": "2100", "box_v_max": "1200"}
    assert km.dogru_kutu(g, (1920, 1080)) == (1800.0, 900.0, 1920.0, 1080.0)
    assert km.dogru_kutu(g) == (1800.0, 900.0, 2100.0, 1200.0)  # the old camera: all inside
    # Karşılaştır gives the metrics the camera of the record compared on
    kamera = dict(
        zip(("genislik", "yukseklik", "fx", "fy", "cx", "cy"), gazebo(1920, 1080), strict=True)
    )
    deneme = sahte_deneme(tmp_path / "d", kart={"sim": {"rota": "takip_testi", "kamera": kamera}})
    boyutlar = []

    def kare_sonuclari(kosu, gercek, boyut=km.ESKI_KAMERA):
        boyutlar.append(boyut)
        raise StopIteration

    monkeypatch.setattr(km, "kare_sonuclari", kare_sonuclari)
    with pytest.raises(StopIteration):
        karsilastir.metrikleri_yaz(deneme, "algilayici", {}, tmp_path / "cikti")
    assert boyutlar == [(1920, 1080)]
