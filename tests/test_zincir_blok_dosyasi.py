"""Vision zinciri (m12): kendi blok dosyalari (ayri surecte sinama, alt surecte algilayici) ve
guvenlik kurallari."""

import os
import time

import numpy as np
import pytest

from vision.zincir.algilayici_sureci import SurecAlgilayici
from vision.zincir.blok_dosyasi import dene
from vision.zincir.bloklar import DosyaSecici, EnGuvenli, GovdeDogrultusuYon, kamera_sozlugu
from vision.zincir.dongu import HATA_SURESI_S, Zincir
from vision.zincir.sozlesmeler import Kare, Kutu
from vision.zincir.tarif import ayar_kur, depo_koku, tarif_bul

SITL = str(depo_koku() / "config" / "kamera" / "sitl.yaml")
KAMERA = kamera_sozlugu(SITL)
ORNEKLER = depo_koku() / "ornek_bloklar"


def _dosya(tmp_path, ad, metin):
    yol = tmp_path / ad
    yol.write_text(metin)
    return yol


@pytest.mark.parametrize(
    ("tur", "metin", "neden"),
    [
        ("pikselden_yon", "def piksel_to_yon(u, v, kamera)\n    return 1, 0, 0\n", "SyntaxError"),
        (
            "pikselden_yon",
            "def baska(u, v, kamera):\n    return 1, 0, 0\n",
            "piksel_to_yon(...) işlevi yok",
        ),
        (
            "pikselden_yon",
            "def piksel_to_yon(u, v, kamera):\n    return float('nan'), 0, 0\n",
            "yön sonlu",
        ),
        (
            "hedef_secici",
            "def sec(kutular, onceki):\n    return (1, 2, 3, 4, 0.5)\n",
            "kutulardan birini",
        ),
        ("hedef_secici", "def sec(kutular, onceki):\n    while True:\n        pass\n", "takıldı"),
        ("hedef_secici", "import os\ndef sec(kutular, onceki):\n    os._exit(3)\n", "süreç çöktü"),
        ("algilayici", "def algila(resim):\n    return [(0, 0, 10, 10, 2.0)]\n", "confidence'ı 0"),
    ],
)
def test_ayri_surecte_sinama_hatalari(tmp_path, tur, metin, neden):
    yol = _dosya(tmp_path, "blok.py", metin)
    t0 = time.monotonic()
    durum, mesaj, sure = dene(tur, yol, KAMERA, sure_s=2.0)
    assert durum == "HATA" and neden in mesaj
    assert time.monotonic() - t0 < 5.0  # the caller never hangs


@pytest.mark.parametrize(
    "govde, satir, neden",
    [
        ("    a = 1\n    return [k[9] for k in [(1, 2)]]\n", 3, "IndexError"),
        ("    return [\n", 2, "SyntaxError"),
        ("    return [(0, 0, 10, 10, 2.0)]\n", None, "confidence"),  # the answer is wrong: no line
    ],
)
def test_hata_dosyanin_satirini_soyler(tmp_path, monkeypatch, govde, satir, neden):
    _dosya(tmp_path, "blok.py", "def algila(resim):\n" + govde)
    monkeypatch.chdir(tmp_path)  # a relative path too
    durum, mesaj, _ = dene("algilayici", "blok.py", KAMERA)
    assert durum == "HATA" and neden in mesaj
    if satir is None:
        assert "satır" not in mesaj
    else:
        assert mesaj.startswith(f"blok.py satır {satir}: {neden}: ") and "line" not in mesaj


def test_calisan_blogun_hatasi_satirini_soyler(tmp_path):
    """A running block's error of one frame: the detector's from its own process, the selector's."""
    alg = _dosya(
        tmp_path,
        "alg.py",
        "def algila(resim):\n"
        "    if resim.max() > 200:\n"
        "        raise KeyError('x')\n"
        "    return []\n",
    )
    algilayici = SurecAlgilayici({"tur": "dosya", "yol": str(alg), "baslama_s": 20.0}, (48, 64))
    zincir = Zincir(
        ayar_kur(tarif_bul("ground_truth")),
        ZamanliKaynak(),
        algilayici,
        EnGuvenli(),
        GovdeDogrultusuYon(SITL),
        yaz=lambda s: None,
    )
    try:
        kare = Kare(1.0, 1, 64, 48, resim=np.full((48, 64, 3), 255, np.uint8))
        assert zincir._bloklar(kare)[3] == "algılayıcı: alg.py satır 3: KeyError: 'x'"
    finally:
        algilayici.kapat()
    sec = _dosya(tmp_path, "sec.py", "def sec(kutular, onceki):\n    return kutular[7]\n")
    zincir.algilayici, zincir.secici = IyiAlgilayici(), DosyaSecici(str(sec))
    hata = zincir._bloklar(Kare(1.1, 2, 2304, 1296))[3]
    assert hata.startswith("hedef seçici: sec.py satır 2: IndexError: ")


def test_ornek_bloklar_sinanir():
    for tur, ad, beklenen in [
        ("hedef_secici", "secici_en_buyuk.py", "HAZIR"),
        ("pikselden_yon", "yon_pinhole.py", "HAZIR"),
        ("pikselden_yon", "yon_egimsiz.py", "HAZIR"),  # passes every check: the shadow catches it
        ("pikselden_yon", "yon_bozuk.py", "HATA"),
    ]:
        durum, mesaj, _ = dene(tur, ORNEKLER / ad, KAMERA, sure_s=10.0)
        assert durum == beklenen, (ad, mesaj)


def test_dosya_algilayici_alt_surecte_salt_okunur_kare(tmp_path):
    yol = _dosya(
        tmp_path,
        "alg.py",
        f"import os\n"
        f"def algila(resim):\n"
        f"    if os.getpid() == {os.getpid()}:\n"
        f"        raise RuntimeError('ana süreçte çalıştı')\n"
        f"    g = 1.0 if not resim.flags.writeable else 0.0\n"
        f"    return [(0.0, 0.0, float(resim.shape[1]), float(resim.shape[0]), g)]\n",
    )
    algilayici = SurecAlgilayici({"tur": "dosya", "yol": str(yol), "baslama_s": 20.0}, (48, 64))
    try:
        assert algilayici.kare_gerekli is True and algilayici.ad.startswith("alg.py@")
        resim = np.zeros((48, 64, 3), np.uint8)
        kutular = algilayici.algila(Kare(1.0, 1, 64, 48, resim=resim))
        assert kutular == [(0.0, 0.0, 64.0, 48.0, 1.0)]  # in its own process, read-only frame
    finally:
        algilayici.kapat()
    assert not algilayici.surec.is_alive()


class ZamanliKaynak:
    """Frames 0.1 s apart on a clock of its own."""

    kamera_bilgisi = None

    def __init__(self):
        self.no = 0

    def ac(self):
        pass

    def al(self, bekle_s, resim_gerekli):
        self.no += 1
        resim = np.zeros((48, 64, 3), np.uint8) if resim_gerekli else None
        return Kare(10.0 + 0.1 * self.no, self.no, 2304, 1296, resim=resim)

    def simdi(self):
        return 10.0 + 0.1 * self.no + 0.02

    def bak(self):
        pass

    def bitti(self):
        return False

    def sayaclar(self):
        return {}

    def kapat(self):
        pass


class BozukAlgilayici:
    ad = "bozuk"
    kare_gerekli = False

    def algila(self, kare):
        raise RuntimeError("bozuk algılayıcı")


class IyiAlgilayici:
    ad = "iyi"
    kare_gerekli = False

    def algila(self, kare):
        return [Kutu(1102.0, 548.0, 1202.0, 748.0, 1.0)]


def _bekle_cevap(zincir, cevaplar, sure_s=15.0):
    bitis = time.monotonic() + sure_s
    while not cevaplar and time.monotonic() < bitis:
        zincir.adim()
        time.sleep(0.005)  # frames as from a camera, not as fast as the loop can go
    return cevaplar


def test_blok_istegi_kare_sinirinda_ve_hata_kurali(tmp_path):
    ayar = ayar_kur(tarif_bul("ground_truth"))
    zincir = Zincir(
        ayar,
        ZamanliKaynak(),
        BozukAlgilayici(),
        EnGuvenli(),
        GovdeDogrultusuYon(SITL),
        yaz=lambda s: None,
    )
    zincir.blok_deneme_s = 5.0
    kararlar = [zincir.adim().karar for _ in range(int(HATA_SURESI_S / 0.1) + 3)]
    assert kararlar[0] == "yok"  # a failed frame: no boxes, "no target"
    assert kararlar[-1] == "durdu"  # 1 s of failures without a break: sending stops

    # a broken direction file: refused, the old block goes on (and the chain still stops)
    cevaplar = []
    zincir.istek_isle(
        {"komut": "blok", "blok": "pikselden_yon", "yol": str(ORNEKLER / "yon_bozuk.py")},
        lambda t, m: cevaplar.append((t, m)),
    )
    assert _bekle_cevap(zincir, cevaplar)[0][0] is False
    assert "yön sonlu" in cevaplar[0][1] and zincir.yon_blogu.ad.startswith("govde_dogrultusu")

    # a good selector file: taken at a frame boundary, sending starts again
    zincir.algilayici = IyiAlgilayici()  # (the broken detector "repaired" by hand)
    cevaplar.clear()
    zincir.istek_isle(
        {"komut": "blok", "blok": "hedef_secici", "yol": str(ORNEKLER / "secici_en_buyuk.py")},
        lambda t, m: cevaplar.append((t, m)),
    )
    assert _bekle_cevap(zincir, cevaplar)[0][0] is True
    assert zincir.secici.ad.startswith("secici_en_buyuk.py@")
    assert zincir.adim().karar == "gonder"
    cevaplar.clear()
    zincir.istek_isle(
        {"komut": "blok", "blok": "hedef_secici", "yol": "yerlesik"},
        lambda t, m: cevaplar.append((t, m)),
    )
    assert _bekle_cevap(zincir, cevaplar)[0] == (True, "hedef seçici en_guvenli (yerleşik)")


def test_alt_surec_olunce_ayni_kural(tmp_path):
    yol = _dosya(
        tmp_path,
        "olen.py",
        "import os\nn = [0]\ndef algila(resim):\n    n[0] += 1\n"
        "    if n[0] > 3:\n        os._exit(1)\n"
        "    return [(1102.0, 548.0, 1202.0, 748.0, 1.0)]\n",
    )
    ayar = ayar_kur(tarif_bul("ground_truth"))
    algilayici = SurecAlgilayici({"tur": "dosya", "yol": str(yol), "baslama_s": 20.0}, (48, 64))
    zincir = Zincir(
        ayar, ZamanliKaynak(), algilayici, EnGuvenli(), GovdeDogrultusuYon(SITL), yaz=lambda s: None
    )
    try:
        kararlar = [zincir.adim().karar for _ in range(20)]
    finally:
        algilayici.kapat()
    assert kararlar[:2] == ["gonder", "gonder"]  # the warm-up was the first call
    assert "durdu" in kararlar and kararlar[-1] == "durdu"
    assert "süreci kapandı" in zincir.son.hata


def test_gec_cevap_sonraki_karenin_kutusu_olmaz(tmp_path, monkeypatch):
    """The box's x says which frame it was found in; frame 1 takes longer than a frame may."""
    monkeypatch.setattr("vision.zincir.algilayici_sureci.KARE_SURESI_S", 0.8)
    yol = _dosya(
        tmp_path,
        "yavas.py",
        "import time\n"
        "TUR = 'algilayici'\n"
        "def algila(resim):\n"
        "    no = int(resim[0, 0, 0])\n"
        "    if no == 1:\n"
        "        time.sleep(1.2)\n"
        "    return [(no * 10.0, 10.0, no * 10.0 + 20.0, 60.0, 0.9)]\n",
    )
    algilayici = SurecAlgilayici({"tur": "dosya", "yol": str(yol), "baslama_s": 20.0}, (120, 160))
    try:
        kareler = [
            Kare(10.0 + no, no, 160, 120, np.full((120, 160, 3), no, np.uint8)) for no in (1, 2, 3)
        ]
        with pytest.raises(RuntimeError, match="cevap vermedi"):
            algilayici.algila(kareler[0])
        assert algilayici.algila(kareler[1])[0][0] == 20.0
        assert algilayici.algila(kareler[2])[0][0] == 30.0
    finally:
        algilayici.kapat()
