"""Vision zinciri (m12): the state of the preset (ayarlar.preset: degisti, the changed rows,
whether Kaydet may write), the AYARLAR values and the sha256 of block files in a preset file, and
the full sha256 in the events and the status (spec §29-§30). A HOME of the test's own: nothing is
written to the real ~/auto-follow-bloklar/ or ~/auto-follow-kayitlar/."""

import json
import shutil
import time

import pytest
import yaml

from vision.zincir import ana
from vision.zincir.bloklar import (
    DosyaSecici,
    DosyaYon,
    EnGuvenli,
    GovdeDogrultusuYon,
    kamera_sozlugu,
)
from vision.zincir.dongu import Zincir
from vision.zincir.durum import EN_BUYUK_PAKET, durum_paketi
from vision.zincir.preset import sha256_uyarilari
from vision.zincir.sablon import sablon_kopyala, sablon_yolu
from vision.zincir.sozlesmeler import Kare, Kutu, sha256_dosya
from vision.zincir.tarif import TarifError, ayar_kur, depo_koku, tarif_bul

SITL = str(depo_koku() / "config" / "kamera" / "sitl.yaml")
KAMERA = kamera_sozlugu(SITL)
G, Y = 2304, 1296


@pytest.fixture
def ev(tmp_path, monkeypatch):
    ev = tmp_path / "ev"
    ev.mkdir()
    monkeypatch.setenv("HOME", str(ev))
    return ev


class Kaynak:
    kamera_bilgisi = None

    def __init__(self):
        self.no = 0

    def al(self, bekle_s, resim_gerekli):
        self.no += 1
        return Kare(10.0 + 0.1 * self.no, self.no, G, Y)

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


class Algilayici:
    ad = "sahte"
    tur = "kusursuz_kutu"
    kare_gerekli = False
    gorunen_esigi = 0.5

    def algila(self, kare):
        return [Kutu(1000, 500, 1100, 800, 0.9)]


class Kayit:
    """The events of a record (olaylar.txt)."""

    klasor = "/yok"

    def __init__(self):
        self.olaylar = []

    def olay(self, t, olay, not_=""):
        self.olaylar.append((olay, not_))

    def satir(self, *a):
        pass

    def kapat(self):
        pass


def _zincir(ayar=None, secici=None, yon=None):
    ayar = ayar or ayar_kur(tarif_bul("ground_truth"))
    zincir = Zincir(
        ayar,
        Kaynak(),
        Algilayici(),
        secici or EnGuvenli(),
        yon or GovdeDogrultusuYon(SITL),
        yaz=lambda s: None,
    )
    zincir.kayit = Kayit()
    return zincir


def _iste(zincir, istek, sure_s=20.0):
    """A request; a block swap is waited for (the frames go on meanwhile)."""
    cevaplar = []
    zincir.istek_isle(istek, lambda tamam, mesaj, ek=None: cevaplar.append((tamam, mesaj, ek)))
    son = time.monotonic() + sure_s
    while not cevaplar and time.monotonic() < son:
        zincir.adim()
    assert cevaplar, istek
    return cevaplar[0]


def _preset(zincir):
    return zincir.ayarlar()["preset"]


def test_acilista_degismedi_git_preseti(ev):
    zincir = _zincir()
    try:
        p = _preset(zincir)
    finally:
        zincir.kapat()
    assert p["ad"] == "ground_truth" and p["kaynak"] == "git" and p["etiket"] == "ortak"
    assert p["yol"] == str(depo_koku() / "config" / "tarifler" / "ground_truth.yaml")
    assert p["degisti"] is False and p["degisen"] == [] and p["kaydet"] is False
    assert "ortak bir preset (repoda): üstüne yazılmaz; Farklı kaydet" in p["kaydet_neden"]


def test_blok_gecikme_ve_dosya_ayari_satirlari(ev):
    kopya = sablon_kopyala("pikselden_yon")["yol"]
    zincir = _zincir()
    try:
        tamam, _, _ = _iste(zincir, {"komut": "blok", "blok": "pikselden_yon", "yol": kopya})
        assert tamam
        p = _preset(zincir)
        assert p["degisti"] is True and len(p["degisen"]) == 1
        satir = p["degisen"][0]
        sha = sha256_dosya(kopya)
        assert satir == {
            "slot": "pikselden_yon", "ad": "Pikselden yön", "once": "Gövde doğrultusu (Vision)",
            "simdi": f"Kendi .py dosyam: yon_benim.py@{sha[:12]}, egim_duzeltme_deg 0",
            "tur": "yeniden_baslar", "degisen": ["secenek"],
        }  # fmt: skip
        assert _iste(zincir, {"komut": "ayar", "ad": "gecikme_ms", "deger": 80})[0]
        satirlar = {s["slot"]: s for s in _preset(zincir)["degisen"]}
        assert satirlar["bozucu"]["tur"] == "canli" and satirlar["bozucu"]["degisen"] == [
            "gecikme_ms"
        ]
        assert satirlar["bozucu"]["once"] == "kapalı" and satirlar["bozucu"]["simdi"] == (
            "80 ms, her 1 karede"
        )
        assert _iste(zincir, {"komut": "ayar", "ad": "gecikme_ms", "deger": 0})[0]
        assert [s["slot"] for s in _preset(zincir)["degisen"]] == ["pikselden_yon"]  # back
        assert _iste(zincir, {"komut": "blok", "blok": "pikselden_yon", "yol": "yerlesik"})[0]
        assert _preset(zincir)["degisti"] is False  # the preset's own block again
        olaylar = [o for o in zincir.kayit.olaylar if o[0] == "blok takıldı"]
    finally:
        zincir.kapat()
    assert olaylar[0] == ("blok takıldı", f"pikselden_yon: {kopya} sha256 {sha}")
    assert olaylar[1][1].startswith("pikselden_yon: govde_dogrultusu+sitl.yaml@")
    assert olaylar[1][1].endswith("(preset'in kendi bloğu)")


def test_dosyanin_ayari_canli_satir(ev, tmp_path):
    yol = sablon_kopyala("hedef_secici")["yol"]
    zincir = _zincir(secici=DosyaSecici(yol))
    try:
        assert _preset(zincir)["degisti"] is False  # the preset's file block, its defaults
        istek = {"komut": "ayar", "yuva": "hedef_secici", "ad": "en_az_guven", "deger": 0.6}
        assert _iste(zincir, istek)[0]
        p = _preset(zincir)
        slot = next(s for s in durum_paketi(zincir)["yuvalar"] if s["slot"] == "hedef_secici")
    finally:
        zincir.kapat()
    assert p["degisen"][0]["tur"] == "canli"
    assert p["degisen"][0]["degisen"] == ["ayarlar.en_az_guven"]
    assert p["degisen"][0]["once"].endswith("en_az_guven 0,25")  # the template's default
    assert p["degisen"][0]["simdi"].endswith("en_az_guven 0,6")
    assert slot["file"]["sha256"] == sha256_dosya(yol)  # the full one in the status


def _kendi_preseti(ev, ad, veri):
    klasor = ev / "auto-follow-kayitlar" / "tarifler"
    klasor.mkdir(parents=True, exist_ok=True)
    yol = klasor / f"{ad}.yaml"
    yol.write_text(yaml.safe_dump(veri, allow_unicode=True))
    return yol


def _kusursuz():
    return yaml.safe_load(tarif_bul("ground_truth").read_text(encoding="utf-8"))


def test_preset_dosyasinda_ayarlar_ve_sha256(ev):
    kopya = sablon_kopyala("pikselden_yon")["yol"]
    veri = _kusursuz()
    veri["ad"] = "yon_denemesi"
    veri["pikselden_yon"] = {
        "tur": "dosya", "yol": kopya, "sha256": sha256_dosya(kopya),
        "ayarlar": {"egim_duzeltme_deg": 3.0},
    }  # fmt: skip
    yol = _kendi_preseti(ev, "yon_denemesi", veri)
    ayar = ayar_kur(yol)
    yon = ana.YONLER["dosya"](ayar, None)
    assert yon.ayarlar == {"egim_duzeltme_deg": 3.0}
    zincir = _zincir(ayar, yon=yon)
    try:
        p = _preset(zincir)
        assert sha256_uyarilari(ayar, zincir) == []
    finally:
        zincir.kapat()
    assert p["kaynak"] == "kendi" and p["etiket"] == "kişisel" and p["yol"] == str(yol)
    assert p["degisti"] is False and p["kaydet"] is False and p["kaydet_neden"] == "değişiklik yok"
    # the file changed since the preset was saved: a warning, not a refusal
    with open(kopya, "a", encoding="utf-8") as f:
        f.write("# benim satirim\n")
    yon2 = ana.YONLER["dosya"](ayar, None)
    zincir = _zincir(ayar, yon=yon2)
    try:
        uyarilar = sha256_uyarilari(ayar, zincir)
    finally:
        zincir.kapat()
    assert len(uyarilar) == 1 and "preset kaydedildiğinden beri değişmiş" in uyarilar[0]
    assert uyarilar[0].startswith("pikselden_yon: ~/auto-follow-bloklar/yon_benim.py")


@pytest.mark.parametrize(
    "bolum, neden",
    [
        ({"ayarlar": {"egim_duzeltme_deg": 30.0}}, "-10 ile 10 arasında olmalı"),
        ({"ayarlar": {"yok_boyle": 1.0}}, "AYARLAR'da 'yok_boyle' yok"),
        ({"ayarlar": {"egim_duzeltme_deg": "uc"}}, "bir sayı olmalı"),
        ({"sha256": "abc"}, "64 haneli"),
        ({"ayarlar": [1]}, "sözlük olmalı"),
    ],
)
def test_preset_dosyasinda_kotu_ayarlar(ev, bolum, neden):
    kopya = sablon_kopyala("pikselden_yon")["yol"]
    veri = _kusursuz()
    veri["pikselden_yon"] = {"tur": "dosya", "yol": kopya, **bolum}
    yol = _kendi_preseti(ev, "kotu", veri)
    with pytest.raises((TarifError, ValueError), match=neden):
        ayar = ayar_kur(yol)
        ana.bloklari_dene(ayar)


def test_kaynak_dosya_ve_kendi_degisince_kaydet(ev, tmp_path):
    baska = tmp_path / "baska.yaml"
    shutil.copy(tarif_bul("ground_truth"), baska)
    zincir = _zincir(ayar_kur(baska))
    try:
        p = _preset(zincir)
    finally:
        zincir.kapat()
    assert (
        p["kaynak"] == "dosya"
        and p["kaydet"] is False
        and "bir dosyadan açıldı" in (p["kaydet_neden"])
    )
    yol = _kendi_preseti(ev, "benim", {**_kusursuz(), "ad": "benim"})
    zincir = _zincir(ayar_kur(yol))
    try:
        assert _iste(zincir, {"komut": "ayar", "ad": "gorunen_esigi", "deger": 0.7})[0]
        p = _preset(zincir)
    finally:
        zincir.kapat()
    assert p["kaynak"] == "kendi" and p["degisti"] and p["kaydet"] is True
    assert p["kaydet_neden"] is None
    assert p["degisen"][0]["slot"] == "algilayici" and p["degisen"][0]["tur"] == "canli"


def test_oynatmanin_preseti_deneme(ev):
    ayar = ayar_kur(tarif_bul("ground_truth"))
    ayar["oynatma"] = {"preset": "kayittaki", "preset_yolu": None, "degisen": {}}
    zincir = _zincir(ayar)
    try:
        p = _preset(zincir)
    finally:
        zincir.kapat()
    assert p["kaynak"] == "deneme" and p["etiket"] == "kayıttan oynatma" and p["yol"] is None
    assert "kayıttan oynatmanın preset'i" in p["kaydet_neden"]
    ayar["oynatma"] = {"preset": "ground_truth", "preset_yolu": str(tarif_bul("ground_truth"))}
    zincir = _zincir(ayar)
    try:
        assert _preset(zincir)["kaynak"] == "git"
    finally:
        zincir.kapat()


def test_uc_dosya_blogu_degismisken_paket_8_kb(ev):
    secici = sablon_kopyala("hedef_secici")["yol"]
    yon = sablon_kopyala("pikselden_yon")["yol"]
    zincir = _zincir()
    try:
        assert _iste(zincir, {"komut": "blok", "blok": "hedef_secici", "yol": secici})[0]
        assert _iste(zincir, {"komut": "blok", "blok": "pikselden_yon", "yol": yon})[0]
        assert _iste(zincir, {"komut": "ayar", "ad": "gecikme_ms", "deger": 80})[0]
        assert _iste(zincir, {"komut": "ayar", "ad": "gorunen_esigi", "deger": 0.7})[0]
        zincir.adim()
        paket = durum_paketi(zincir)
    finally:
        zincir.kapat()
    assert len(paket["ayarlar"]["preset"]["degisen"]) == 4
    assert len(json.dumps(paket, ensure_ascii=False, separators=(",", ":")).encode()) <= (
        EN_BUYUK_PAKET
    )


def test_satirlar_yalniz_degisince_hesaplanir(ev, monkeypatch):
    zincir = _zincir()
    try:
        assert _iste(zincir, {"komut": "ayar", "ad": "gecikme_ms", "deger": 80})[0]
        ilk = _preset(zincir)
        import vision.zincir.tarif_farki as tf

        monkeypatch.setattr(tf, "tarif_farki", lambda *a, **k: pytest.fail("again"))
        for _ in range(30):  # 30 packets a second: the same answer, nothing worked out again
            assert _preset(zincir) is ilk
    finally:
        zincir.kapat()


def test_kayitta_dosyanin_tam_sha256si(ev):
    yon = sablon_kopyala("pikselden_yon")["yol"]
    zincir = _zincir(yon=DosyaYon(yon, KAMERA))
    try:
        bilgi = ana.blok_bilgisi(zincir)
    finally:
        zincir.kapat()
    assert bilgi["pikselden_yon"] == {
        "ad": f"yon_benim.py@{sha256_dosya(yon)[:12]}", "dosya": yon, "sha256": sha256_dosya(yon),
    }  # fmt: skip
    assert sablon_yolu("pikselden_yon").read_bytes() == open(yon, "rb").read()
