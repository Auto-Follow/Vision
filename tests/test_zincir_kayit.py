"""Vision zinciri (m12) GG3: kayit klasoru ve dosyalari."""

import csv

import pytest
import yaml

from vision.zincir import ana
from vision.zincir.bloklar import EnGuvenli, OrtatepeM10Yon
from vision.zincir.dongu import Zincir
from vision.zincir.kayit import (
    AF_LOS_SUTUNLARI,
    ALGILAMA_SUTUNLARI,
    Kayit,
    KayitError,
    varsayilan_klasor,
)
from vision.zincir.sozlesmeler import Kare, Kutu, sha256_dosya
from vision.zincir.tarif import KomutSatiri, ayar_kur, depo_koku, tarif_bul

SITL = str(depo_koku() / "config" / "kamera" / "sitl.yaml")


class ListeKaynagi:
    kamera_bilgisi = None

    def __init__(self, kareler):
        self.kareler, self.son = list(kareler), None

    def ac(self):
        pass

    def al(self, bekle_s, resim_gerekli):
        if not self.kareler:
            return None
        self.son = self.kareler.pop(0)
        return self.son

    def simdi(self):
        return None if self.son is None else self.son.t_cekim + 0.02

    def bak(self):
        pass

    def bitti(self):
        return not self.kareler

    def sayaclar(self):
        return {}

    def kapat(self):
        pass


class SiraliAlgilayici:
    ad = "sirali"
    kare_gerekli = False

    def __init__(self, sira):
        self.sira = list(sira)

    def algila(self, kare):
        return self.sira.pop(0)


def test_kayit_klasoru_dosyalar_ezilmez(tmp_path):
    ayar = ayar_kur(tarif_bul("kusursuz"), KomutSatiri(kayit=str(tmp_path / "deneme")))
    kutu = Kutu(1102.0, 548.0, 1202.0, 748.0, 1.0)
    kareler = [Kare(5.0 + 0.033 * i, i + 1, 2304, 1296) for i in range(3)]
    zincir = Zincir(
        ayar,
        ListeKaynagi(kareler),
        SiraliAlgilayici([[kutu], [], [kutu]]),
        EnGuvenli(),
        OrtatepeM10Yon(SITL),
        yaz=lambda s: None,
    )
    zincir.kayit = ana.kayit_ac(ayar, zincir)
    zincir.olay("zincir başladı")
    zincir.calistir()
    zincir.kapat()
    klasor = tmp_path / "deneme"
    assert sorted(p.name for p in klasor.iterdir()) == [
        "af_los.csv",
        "algilama.csv",
        "olaylar.txt",
        "tarif.yaml",
    ]
    with (klasor / "algilama.csv").open() as f:
        satirlar = list(csv.DictReader(f))
        assert list(satirlar[0]) == ALGILAMA_SUTUNLARI
    assert [s["kutu_sayisi"] for s in satirlar] == ["1", "0", "1"]
    with (klasor / "af_los.csv").open() as f:
        satirlar = list(csv.DictReader(f))
        assert list(satirlar[0]) == AF_LOS_SUTUNLARI
    assert [(s["seq"], s["karar"], s["hedef"], s["gonderildi"]) for s in satirlar] == [
        ("1", "gonder", "1", "0"),  # shadow: the counter it would have, nothing sent
        ("2", "yok", "0", "0"),
        ("3", "gonder", "1", "0"),
    ]
    assert float(satirlar[0]["yas_ms"]) == pytest.approx(20.0, abs=0.1)
    tarif = yaml.safe_load((klasor / "tarif.yaml").read_text())
    assert tarif["bloklar"]["pikselden_yon"]["sha256"] == sha256_dosya(SITL)
    assert tarif["bloklar"]["pikselden_yon"]["ad"].startswith("ortatepe_m10+sitl.yaml@")
    assert tarif["vision_commit"] and tarif["tarif"]["ad"] == "kusursuz"
    olaylar = (klasor / "olaylar.txt").read_text().splitlines()
    assert olaylar[0].startswith("# olaylar.txt")
    assert "t_sim\tkaynak\tolay\tnot" in olaylar
    assert any("\tvision\tzincir başladı\t" in s for s in olaylar)
    assert any("\tvision\tzincir durdu\t" in s for s in olaylar)

    # a folder with the chain's files is never written over; another program's olaylar.txt is kept
    with pytest.raises(KayitError, match="ezilmez"):
        Kayit(klasor, {})
    paylasilan = tmp_path / "deneme_klasoru"
    paylasilan.mkdir()
    (paylasilan / "olaylar.txt").write_text(
        "# başka programın başlığı\n1.000\tkayit\tkayıt başladı\t\n"
    )
    k = Kayit(paylasilan, {})
    k.olay(2.0, "zincir başladı")
    k.kapat()
    assert (paylasilan / "olaylar.txt").read_text().splitlines()[-2:] == [
        "1.000\tkayit\tkayıt başladı\t",
        "2.000\tvision\tzincir başladı\t",
    ]
    # the default folder: <date>_<time>_<recipe>, a new one every time
    a = varsayilan_klasor(tmp_path, "kuşursuz deneme")
    assert a.name.endswith("_kusursuz_deneme") and not a.exists()
