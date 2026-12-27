"""Vision zinciri (m12): yeni blok sablonlari (ornek_bloklar/sablonlar/) ve sablonu kendi
klasorune kopyalamak (template istegi, vision_ayar sablon). Sahte HOME: gercek
~/auto-follow-bloklar/'a hicbir sey yazilmaz."""

import time

import numpy as np
import pytest

from vision.zincir import ayar as ayar_komutu
from vision.zincir.algilayici_sureci import SurecAlgilayici
from vision.zincir.blok_dosyasi import baslik_oku, dene
from vision.zincir.bloklar import DosyaSecici, DosyaYon, GovdeDogrultusuYon, kamera_sozlugu
from vision.zincir.dongu import Zincir
from vision.zincir.sablon import SablonError, kopya_mesaji, sablon_kopyala, sablon_yolu
from vision.zincir.sozlesmeler import Kare, Kutu, aci_deg
from vision.zincir.tarif import ayar_kur, depo_koku, tarif_bul

SITL = str(depo_koku() / "config" / "kamera" / "sitl.yaml")
KAMERA = kamera_sozlugu(SITL)
SLOTLAR = ("algilayici", "hedef_secici", "pikselden_yon")
G, Y = 2304, 1296
KOYU = (1000, 500, 1100, 800)  # the dark rectangle of the test frames (u0, v0, u1, v1) [px]


@pytest.fixture
def ev(tmp_path, monkeypatch):
    """A HOME of the test's own: ~/auto-follow-bloklar/ is under tmp_path."""
    ev = tmp_path / "ev"
    ev.mkdir()
    monkeypatch.setenv("HOME", str(ev))
    return ev


def _resim(koyu=True):
    resim = np.full((Y, G, 3), 150, np.uint8)
    if koyu:
        u0, v0, u1, v1 = KOYU
        resim[v0:v1, u0:u1] = 30
    resim.flags.writeable = False
    return resim


def _iou(a, b):
    g = max(0.0, min(a[2], b[2]) - max(a[0], b[0])) * max(0.0, min(a[3], b[3]) - max(a[1], b[1]))
    alan = (a[2] - a[0]) * (a[3] - a[1]) + (b[2] - b[0]) * (b[3] - b[1]) - g
    return g / alan


def test_sablonlar_denenir_ve_basliklari_var():
    for yuva in SLOTLAR:
        yol = sablon_yolu(yuva)
        durum, neden, _ = dene(yuva, yol, KAMERA, sure_s=20.0)
        assert durum == "HAZIR", (yuva, neden)
        baslik = baslik_oku(yol)
        assert baslik["yazan"] and baslik["ne_yapar"] and baslik["ayarlar"], yuva
        metin = yol.read_text(encoding="utf-8")
        assert "Girdi" in metin and "Çıktı" in metin and "[piksel" in metin  # units in Turkish
    assert "x ileri, y sağa, z aşağı" in sablon_yolu("pikselden_yon").read_text(encoding="utf-8")


def test_yon_sablonu_m10_ile_ayni_ve_ayari_canli():
    yon = DosyaYon(str(sablon_yolu("pikselden_yon")), KAMERA)
    m10 = GovdeDogrultusuYon(SITL)
    kutular = [Kutu(*KOYU, 1.0), Kutu(0, 0, 50, 100, 1.0), Kutu(2200, 1100, 2304, 1296, 1.0)]
    for kutu in kutular:
        assert aci_deg(yon.yon(kutu), m10.yon(kutu)) < 0.01
    yon.ayarlar["egim_duzeltme_deg"] = 3.0  # the slider: the direction turns 3 degrees down
    assert aci_deg(yon.yon(kutular[0]), m10.yon(kutular[0])) == pytest.approx(3.0, abs=0.01)


def test_secici_sablonu_once_en_guvenli_sonra_en_yakin():
    secici = DosyaSecici(str(sablon_yolu("hedef_secici")))
    sol, sag = Kutu(100, 100, 200, 400, 0.9), Kutu(1000, 500, 1100, 800, 0.5)
    assert secici.sec([sol, sag], None) is sol  # no previous box: the most confident
    assert secici.sec([sol, sag], Kutu(990, 490, 1090, 790, 0.5)) is sag  # the nearest one
    secici.ayarlar["en_az_guven"] = 0.95
    assert secici.sec([sol, sag], None) is None  # none confident enough: no target


def test_algilayici_sablonu_koyu_dikdortgeni_bulur():
    algilayici = SurecAlgilayici(
        {"tur": "dosya", "yol": str(sablon_yolu("algilayici")), "baslama_s": 20.0}, (Y, G)
    )
    try:
        kutular = algilayici.algila(Kare(1.0, 1, G, Y, resim=_resim()))
        assert len(kutular) == 1 and _iou(kutular[0], KOYU) > 0.95 and kutular[0][4] == 1.0
        assert algilayici.algila(Kare(1.1, 2, G, Y, resim=_resim(koyu=False))) == []
    finally:
        algilayici.kapat()


class KoyuKaynak:
    """Frames with the dark rectangle, 0.1 s apart."""

    kamera_bilgisi = None

    def __init__(self):
        self.no = 0

    def ac(self):
        pass

    def al(self, bekle_s, resim_gerekli):
        self.no += 1
        return Kare(10.0 + 0.1 * self.no, self.no, G, Y, resim=_resim() if resim_gerekli else None)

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


def test_uc_sablon_zincirde_hedef_ve_yon_uretir():
    algilayici = SurecAlgilayici(
        {"tur": "dosya", "yol": str(sablon_yolu("algilayici")), "baslama_s": 20.0}, (Y, G)
    )
    zincir = Zincir(
        ayar_kur(tarif_bul("ground_truth")),
        KoyuKaynak(),
        algilayici,
        DosyaSecici(str(sablon_yolu("hedef_secici"))),
        DosyaYon(str(sablon_yolu("pikselden_yon")), KAMERA),
        yaz=lambda s: None,
    )
    try:
        sonuclar = [zincir.adim() for _ in range(3)]
    finally:
        zincir.kapat()
    assert all(s.karar == "gonder" and s.hedef_var for s in sonuclar)
    assert aci_deg(sonuclar[-1].yon, GovdeDogrultusuYon(SITL).yon(sonuclar[-1].secilen)) < 0.01


def test_el_degmemis_kopya_yeniden_verilir(ev):
    klasor = ev / "auto-follow-bloklar"
    ilk = sablon_kopyala("pikselden_yon")
    tekrar = sablon_kopyala("pikselden_yon")  # pressed twice: the same file, nothing new
    assert ilk["vardi"] is False and tekrar["vardi"] is True and tekrar["yol"] == ilk["yol"]
    assert "zaten var, yenisi açılmadı: ~/auto-follow-bloklar/yon_benim.py" in kopya_mesaji(tekrar)
    (klasor / "yon_benim.py").write_text("# benim\n")
    ikinci = sablon_kopyala("pikselden_yon")  # the first one is the user's now
    assert ikinci["ad"] == "yon_benim_2" and ikinci["vardi"] is False
    assert sablon_kopyala("pikselden_yon")["ad"] == "yon_benim_2"
    (klasor / "yon_benim_eski.py").write_bytes(sablon_yolu("pikselden_yon").read_bytes())
    (klasor / "yon_benim_2.py").write_text("# bu da\n")
    assert sablon_kopyala("pikselden_yon")["ad"] == "yon_benim_3"  # a name of the user's is not it
    adli = sablon_kopyala("pikselden_yon", "baska")  # a name given: always that file
    assert adli["ad"] == "baska" and adli["vardi"] is False


def test_kopya_ad_secer_ve_ustune_yazmaz(ev):
    klasor = ev / "auto-follow-bloklar"
    ilk = sablon_kopyala("pikselden_yon")
    assert ilk["yol"] == str(klasor / "yon_benim.py") and ilk["yeni_ad"] is False
    assert (klasor / "yon_benim.py").read_bytes() == sablon_yolu("pikselden_yon").read_bytes()
    assert ilk["kart"]["ayarlar"]["egim_duzeltme_deg"]["varsayilan"] == 0.0
    (klasor / "yon_benim.py").write_text("# benim degisikligim\n")
    ikinci = sablon_kopyala("pikselden_yon")  # the default name is taken: the next free one
    assert ikinci["yol"] == str(klasor / "yon_benim_2.py") and ikinci["yeni_ad"] is True
    with pytest.raises(SablonError, match="zaten var: üstüne yazılmaz") as hata:
        sablon_kopyala("pikselden_yon", "yon_benim")
    assert hata.value.oneri == "yon_benim_3"
    assert (klasor / "yon_benim.py").read_text() == "# benim degisikligim\n"  # untouched
    assert sablon_kopyala("hedef_secici", "denemem.py")["yol"] == str(klasor / "denemem.py")
    assert sablon_kopyala("algilayici")["yol"] == str(klasor / "algilayici_benim.py")
    with pytest.raises(SablonError, match="yalnız harf") as hata:
        sablon_kopyala("hedef_secici", "seçici benim")
    assert hata.value.oneri == "secici_benim"
    with pytest.raises(SablonError, match="yalnız harf"):
        sablon_kopyala("hedef_secici", "../disari")
    with pytest.raises(SablonError, match="yalnız şu slotlar"):
        sablon_kopyala("bozucu")
    assert sorted(p.name for p in klasor.iterdir()) == [
        "algilayici_benim.py", "denemem.py", "yon_benim.py", "yon_benim_2.py",
    ]  # fmt: skip


def test_template_istegi(ev):
    zincir = Zincir(
        ayar_kur(tarif_bul("ground_truth")),
        KoyuKaynak(),
        DosyaYok(),
        DosyaSecici(str(sablon_yolu("hedef_secici"))),
        GovdeDogrultusuYon(SITL),
        yaz=lambda s: None,
    )
    cevaplar = []

    def cevap(tamam, mesaj, ek=None):
        cevaplar.append((tamam, mesaj, ek or {}))

    zincir.istek_isle({"komut": "template", "yuva": "hedef_secici"}, cevap)
    tamam, mesaj, ek = cevaplar[-1]
    assert tamam and ek["yol"] == str(ev / "auto-follow-bloklar" / "secici_benim.py")
    assert "takmak için: vision_ayar secici ~/auto-follow-bloklar/secici_benim.py" in mesaj
    assert ek["yuva"] == "hedef_secici" and ek["kart"]["yazan"] == "adını yaz"
    zincir.istek_isle({"komut": "template", "yuva": "hedef_secici", "ad": "secici_benim"}, cevap)
    tamam, mesaj, ek = cevaplar[-1]
    assert not tamam and ek["oneri"] == "secici_benim_2" and "üstüne yazılmaz" in mesaj
    zincir.istek_isle({"komut": "template", "yuva": "gonderici"}, cevap)
    assert cevaplar[-1][0] is False
    assert zincir.secici.ad.startswith("hedef_secici.py@")  # the chain itself did not change


class DosyaYok:
    ad = "sahte"
    kare_gerekli = False

    def algila(self, kare):
        return []


def test_vision_ayar_sablon_zincir_olmadan(ev, capsys):
    t0 = time.monotonic()
    assert ayar_komutu.main(["sablon", "yon"], adres="127.0.0.1:9") == 0
    assert time.monotonic() - t0 < 2.0  # no chain asked
    cikti = capsys.readouterr().out
    assert "Tamam: şablon kopyalandı: ~/auto-follow-bloklar/yon_benim.py" in cikti
    assert (ev / "auto-follow-bloklar" / "yon_benim.py").is_file()
    assert ayar_komutu.main(["sablon", "yon", "yon_benim"], adres="127.0.0.1:9") == 1
    assert "Önerilen ad: yon_benim_2" in capsys.readouterr().out
    assert ayar_komutu.main(["sablon", "secici"], adres="127.0.0.1:9") == 0
    assert ayar_komutu.main(["sablon"], adres="127.0.0.1:9") == 2
    assert ayar_komutu.main(["sablon", "bozucu"], adres="127.0.0.1:9") == 2
