"""Vision zinciri (m12): blok dosyasinin baslik satirlari YAZAN, NE_YAPAR, AYARLAR (acik
bloklar, K12): calistirilmadan okunur, ayarlar= ile cagrilir, canli degisir, durumda gorunur."""

import time

import numpy as np
import pytest

from vision.zincir.algilayici_sureci import SurecAlgilayici
from vision.zincir.blok_dosyasi import baslik_oku, dene
from vision.zincir.bloklar import (
    DosyaSecici,
    DosyaYon,
    EnGuvenli,
    GovdeDogrultusuYon,
    kamera_sozlugu,
)
from vision.zincir.dongu import Zincir
from vision.zincir.durum import durum_paketi
from vision.zincir.sozlesmeler import Kare, Kutu, sha256_dosya
from vision.zincir.tarif import ayar_kur, depo_koku

SITL = str(depo_koku() / "config" / "kamera" / "sitl.yaml")
KAMERA = kamera_sozlugu(SITL)
ORNEK = depo_koku() / "ornek_bloklar"
SECICI = '''"""A selector with settings."""
YAZAN = "Deneme Kişi"
NE_YAPAR = "Confidence'ı en_az_guven'den büyük en büyük kutu."
AYARLAR = {"en_az_guven": {"varsayilan": 0.3, "en_az": 0.0, "en_cok": 1.0, "adim": 0.05}}


def sec(kutular, onceki, ayarlar):
    uygun = [k for k in kutular if k[4] >= ayarlar["en_az_guven"]]
    return max(uygun, key=lambda k: (k[2] - k[0]) * (k[3] - k[1]), default=None)
'''


def _yaz(tmp_path, ad, metin):
    yol = tmp_path / ad
    yol.write_text(metin)
    return str(yol)


def test_baslik_calistirilmadan_okunur(tmp_path):
    iz = tmp_path / "calisti"
    yol = _yaz(
        tmp_path,
        "yan_etkili.py",
        f'import pathlib\npathlib.Path("{iz}").write_text("x")\nYAZAN = "A"\nNE_YAPAR = "B"\n'
        'AYARLAR = {"k": {"varsayilan": 1, "en_az": 0, "en_cok": 2}}\n'
        "def sec(kutular, onceki, ayarlar):\n    return None\n",
    )
    baslik = baslik_oku(yol)
    assert not iz.exists()  # the file did not run
    assert baslik["yazan"] == "A" and baslik["ne_yapar"] == "B"
    assert baslik["ayarlar"] == {"k": {"varsayilan": 1, "en_az": 0, "en_cok": 2, "adim": 0.02}}
    bos = baslik_oku(_yaz(tmp_path, "bos.py", "def sec(kutular, onceki):\n    return None\n"))
    assert bos == {"yazan": None, "ne_yapar": None, "ayarlar": {}}


@pytest.mark.parametrize(
    "satir, neden",
    [
        ("AYARLAR = [1, 2]", "AYARLAR bir sözlük olmalı"),
        ('AYARLAR = {"k": {"varsayilan": "a", "en_az": 0, "en_cok": 1}}', "sayı olmalı"),
        (
            'AYARLAR = {"k": {"varsayilan": 5, "en_az": 0, "en_cok": 1}}',
            "en_az ile en_cok arasında",
        ),
        ('AYARLAR = {"k": {"en_az": 0, "en_cok": 1}}', "varsayilan eksik"),
        ("YAZAN = 3", "YAZAN bir metin olmalı"),
        ("YAZAN = isim()", "düz bir değer olmalı"),
    ],
)
def test_bozuk_baslik_turkce_ret(tmp_path, satir, neden):
    yol = _yaz(
        tmp_path, "b.py", satir + "\ndef sec(kutular, onceki, ayarlar=None):\n    return None\n"
    )
    with pytest.raises(ValueError, match=neden):
        baslik_oku(yol)
    durum, mesaj, _ = dene("hedef_secici", yol, KAMERA, 5.0)  # the separate check refuses it too
    assert durum == "HATA" and neden in mesaj


def test_ayarli_secici_ve_yon_ayarlar_ile_cagrilir(tmp_path):
    yol = _yaz(tmp_path, "s.py", SECICI)
    assert dene("hedef_secici", yol, KAMERA, 5.0)[0] == "HAZIR"
    secici = DosyaSecici(yol)
    assert secici.ayarlar == {"en_az_guven": 0.3} and secici.baslik["yazan"] == "Deneme Kişi"
    buyuk_az = Kutu(0.0, 0.0, 500.0, 500.0, 0.2)
    kucuk = Kutu(600.0, 0.0, 610.0, 10.0, 0.9)
    assert secici.sec([buyuk_az, kucuk], None) == kucuk
    secici.ayarlar["en_az_guven"] = 0.1
    assert secici.sec([buyuk_az, kucuk], None) == buyuk_az
    yon = _yaz(
        tmp_path,
        "y.py",
        'AYARLAR = {"olcek": {"varsayilan": 1.0, "en_az": 0.5, "en_cok": 2.0}}\n'
        "def piksel_to_yon(u, v, kamera, ayarlar):\n    return (1.0, 0.0, 0.0)\n",
    )
    assert dene("pikselden_yon", yon, KAMERA, 5.0)[0] == "HAZIR"
    assert DosyaYon(yon, KAMERA).yon(kucuk) == (1.0, 0.0, 0.0)
    # without AYARLAR the function is called as before (no ayarlar=)
    assert dene("hedef_secici", str(ORNEK / "secici_en_buyuk.py"), KAMERA, 5.0)[0] == "HAZIR"


class Kaynak:
    kamera_bilgisi = None

    def __init__(self, resim=None):
        self.no, self.resim = 0, resim

    def ac(self):
        pass

    def al(self, bekle_s, resim_gerekli):
        time.sleep(0.002)
        self.no += 1
        return Kare(1.0 + self.no / 30, self.no, 2304, 1296, self.resim)

    def simdi(self):
        return 1.0 + self.no / 30 + 0.01

    def bak(self):
        pass

    def bitti(self):
        return False

    def sayaclar(self):
        return {"atlanan": 0}

    def kapat(self):
        pass


class Algilayici:
    ad = "kutular"
    kare_gerekli = False

    def algila(self, kare):
        return [Kutu(0.0, 0.0, 500.0, 500.0, 0.2), Kutu(600.0, 0.0, 610.0, 10.0, 0.9)]


def _iste(zincir, istek):
    cevaplar = []
    zincir.istek_isle(istek, lambda tamam, mesaj, ek=None: cevaplar.append((tamam, mesaj)))
    return cevaplar[0]


def test_canli_ayar_istegi_ve_durumda_dosya_karti(tmp_path):
    ayar = ayar_kur(depo_koku() / "config" / "tarifler" / "ground_truth.yaml")
    yol = _yaz(tmp_path, "s.py", SECICI)
    zincir = Zincir(
        ayar, Kaynak(), Algilayici(), DosyaSecici(yol), GovdeDogrultusuYon(SITL), yaz=lambda s: None
    )
    try:
        assert zincir.adim().secilen.guven == 0.9
        istek = {"komut": "ayar", "yuva": "hedef_secici", "ad": "en_az_guven", "deger": 0.1}
        assert _iste(zincir, istek) == (True, "hedef seçici en_az_guven 0,1 (sonraki kareden)")
        assert zincir.adim().secilen.guven == 0.2  # the next frame: the bigger box
        tamam, mesaj = _iste(zincir, {**istek, "deger": 3})
        assert tamam is False and "0 ile 1 arasında" in mesaj
        tamam, mesaj = _iste(zincir, {**istek, "ad": "yok"})
        assert tamam is False and "'yok' ayarı yok" in mesaj
        tamam, mesaj = _iste(zincir, {**istek, "yuva": "pikselden_yon"})
        assert tamam is False  # m10 has no file settings
        slot = next(s for s in durum_paketi(zincir)["yuvalar"] if s["slot"] == "hedef_secici")
    finally:
        zincir.kapat()
    assert slot["ayarlar"] == {"en_az_guven": 0.1} and slot["option"] == "dosya"
    assert slot["file"] == {
        "path": yol, "author": "Deneme Kişi",
        "what": "Confidence'ı en_az_guven'den büyük en büyük kutu.",
        "sha256": sha256_dosya(yol),  # full (spec §30)
    }  # fmt: skip
    zincir.secici = EnGuvenli()  # nothing else: the file's settings go with its block


def test_algilayici_dosyasi_alt_surecte_ayarlar_alir(tmp_path):
    yol = _yaz(
        tmp_path,
        "a.py",
        'AYARLAR = {"n": {"varsayilan": 1, "en_az": 1, "en_cok": 5, "adim": 1}}\n'
        "def algila(resim, ayarlar):\n"
        "    n = int(ayarlar['n'])\n"
        "    return [(10.0 * i, 0.0, 10.0 * i + 5.0, 5.0, 0.5) for i in range(n)]\n",
    )
    algilayici = SurecAlgilayici({"tur": "dosya", "yol": yol}, (1296, 2304))
    resim = np.zeros((1296, 2304, 3), np.uint8)
    try:
        assert algilayici.ayarlar == {"n": 1}
        assert len(algilayici.algila(Kare(0.0, 1, 2304, 1296, resim))) == 1
        algilayici.ayarlar["n"] = 3  # the next frame carries it to the process
        assert len(algilayici.algila(Kare(0.1, 2, 2304, 1296, resim))) == 3
    finally:
        algilayici.kapat()
