"""Vision zinciri (m12): kayit klasoru ve dosyalari."""

import csv
import errno
import shutil

import pytest
import yaml

from vision.zincir import ana
from vision.zincir.bloklar import EnGuvenli, GovdeDogrultusuYon
from vision.zincir.dongu import Zincir
from vision.zincir.durum import durum_paketi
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
    ayar = ayar_kur(tarif_bul("ground_truth"), KomutSatiri(kayit=str(tmp_path / "deneme")))
    kutu = Kutu(1102.0, 548.0, 1202.0, 748.0, 1.0)
    kareler = [Kare(5.0 + 0.033 * i, i + 1, 2304, 1296) for i in range(3)]
    zincir = Zincir(
        ayar,
        ListeKaynagi(kareler),
        SiraliAlgilayici([[kutu], [], [kutu]]),
        EnGuvenli(),
        GovdeDogrultusuYon(SITL),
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
    assert tarif["bloklar"]["pikselden_yon"]["ad"].startswith("govde_dogrultusu+sitl.yaml@")
    assert tarif["vision_commit"] and tarif["tarif"]["ad"] == "ground_truth"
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


# --- a record that cannot be written any more (disk full, folder deleted) ----------------------


class SayanGonderici:
    """An active sender: what reaches PX4 is only counted."""

    gercek = True

    def __init__(self):
        self.seq = 0

    def gonder(self, t_kare, yon, hedef_var, yas_ms):
        self.seq += 1
        return self.seq


def _kayitli_zincir(tmp_path, yaz, kare_sayisi=60):
    ayar = ayar_kur(tarif_bul("ground_truth"), KomutSatiri(kayit=str(tmp_path / "deneme")))
    kutu = Kutu(1102.0, 548.0, 1202.0, 748.0, 1.0)
    kareler = [Kare(5.0 + 0.033 * i, i + 1, 2304, 1296) for i in range(kare_sayisi)]
    zincir = Zincir(
        ayar,
        ListeKaynagi(kareler),
        SiraliAlgilayici([[kutu]] * kare_sayisi),
        EnGuvenli(),
        GovdeDogrultusuYon(SITL),
        yaz=yaz,
    )
    zincir.kayit = ana.kayit_ac(ayar, zincir)
    zincir.kip, zincir.gonderici = "etkin", SayanGonderici()
    for _ in range(5):
        zincir.adim()
    assert zincir.gonderici.seq == 5
    return zincir


def _bir_kez_soylendi(zincir, yazilan, neden):
    hatalar = [s for s in yazilan if s.startswith("HATA: kayıt yazılamıyor")]
    assert len(hatalar) == 1 and neden in hatalar[0]
    assert durum_paketi(zincir)["kayit"] is None


def test_kayit_klasoru_silinince_zincir_ve_af_los_surer(tmp_path):
    yazilan = []
    zincir = _kayitli_zincir(tmp_path, yazilan.append)
    shutil.rmtree(tmp_path / "deneme")
    zincir.olay("bir olay", "klasör yokken")
    zincir.calistir()
    assert zincir.gonderici.seq == 60  # every frame's AF_LOS went
    _bir_kez_soylendi(zincir, yazilan, "silinmiş")
    zincir.kapat()


def test_silinen_klasor_olay_yazilmadan_da_fark_edilir(tmp_path, monkeypatch):
    monkeypatch.setattr("vision.zincir.kayit.YAZMA_ARALIGI_S", 0.0)
    yazilan = []
    zincir = _kayitli_zincir(tmp_path, yazilan.append)
    shutil.rmtree(tmp_path / "deneme")  # the open files still take the rows: nobody would see them
    for _ in range(3):
        zincir.adim()
    _bir_kez_soylendi(zincir, yazilan, "silinmiş")
    zincir.kapat()


def test_disk_dolunca_zincir_ve_af_los_surer(tmp_path):
    yazilan = []
    zincir = _kayitli_zincir(tmp_path, yazilan.append, kare_sayisi=400)
    dolu = open("/dev/full", "w", encoding="utf-8")  # every write: "No space left on device"
    zincir.kayit._dosyalar["algilama"].close()
    zincir.kayit._dosyalar["algilama"] = dolu
    zincir.kayit._yazicilar["algilama"].writer = csv.writer(dolu)
    zincir.calistir()
    assert zincir.gonderici.seq == 400
    _bir_kez_soylendi(zincir, yazilan, "disk dolu")
    assert dolu.closed
    zincir.kapat()


def test_yazilamayan_kayittan_yeni_klasore_gecilir(tmp_path):
    yazilan, cevaplar = [], []
    zincir = _kayitli_zincir(tmp_path, yazilan.append)
    zincir.kayit_kur = lambda klasor: Kayit(klasor, {})
    shutil.rmtree(tmp_path / "deneme")
    zincir.istek_isle(
        {"komut": "kayit", "klasor": str(tmp_path / "yeni")}, lambda *c: cevaplar.append(c)
    )
    assert cevaplar[0][0] is True
    assert durum_paketi(zincir)["kayit"] == str(tmp_path / "yeni")
    zincir.calistir()
    zincir.kapat()
    assert len((tmp_path / "yeni" / "af_los.csv").read_text().splitlines()) == 1 + 55


def test_gunluk_yazilamayinca_da_zincir_surer(tmp_path):
    def yaz(metin):  # the log file is on the same full disk
        raise OSError(errno.ENOSPC, "No space left on device")

    zincir = _kayitli_zincir(tmp_path, yaz)
    shutil.rmtree(tmp_path / "deneme")
    zincir.olay("bir olay")
    zincir.calistir()
    assert zincir.gonderici.seq == 60
    zincir.kapat()


def test_acilamayan_kayit_nedenini_soyler(tmp_path):
    (tmp_path / "dosya").write_text("")
    with pytest.raises(KayitError, match="kayıt klasörü kullanılamıyor"):
        Kayit(tmp_path / "dosya" / "deneme", {})  # as without permission: an OSError
