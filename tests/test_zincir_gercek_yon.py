"""Vision zinciri (m12) GG11: "simin gercek yonu" secenegi (pikselden_yon: sim_gercek_yon; acik
bloklar, K12, spec §16). Sahte yayinci: kusursuz kutu dinleyicisine 8 (ya da 5) degerli mesaj."""

import math

import pytest

from vision.zincir import ana
from vision.zincir.bloklar import EnGuvenli, KusursuzKutu, KutuDinleyici, SimGercekYon
from vision.zincir.dongu import Zincir
from vision.zincir.durum import durum_paketi
from vision.zincir.sozlesmeler import Kare
from vision.zincir.tarif import TarifError, ayar_kur

KUTU = [1102.0, 548.0, 1202.0, 748.0, 1.0]
LOS = (0.81, 0.02, 0.585)  # float32-like, not quite unit: the chain normalizes it


class Kaynak:
    kamera_bilgisi = None

    def __init__(self, dinleyici, yonlu=True):
        self.no, self.t = 0, 20.0
        self.dinleyici, self.yonlu = dinleyici, yonlu

    def ac(self):
        pass

    def al(self, bekle_s, resim_gerekli):
        self.no += 1
        self.t += 1 / 30
        # the fake publisher: the message of this frame, stamped with the frame's time
        self.dinleyici.ekle(self.t, KUTU + (list(LOS) if self.yonlu else []))
        return Kare(self.t, self.no, 2304, 1296)

    def simdi(self):
        return self.t + 0.02

    def bak(self):
        pass

    def bitti(self):
        return False

    def sayaclar(self):
        return {"atlanan": 0}

    def kapat(self):
        pass


def _tarif(tmp_path, profil="sim"):
    yol = tmp_path / "gt.yaml"
    algilayici = "kusursuz_kutu" if profil == "sim" else "{tur: dosya, yol: /yok.py}"
    yol.write_text(
        f"ad: gt\nprofil: {profil}\nalgilayici: {algilayici}\nhedef_secici: en_guvenli\n"
        "pikselden_yon: sim_gercek_yon\n"
    )
    return yol


def _zincir(tmp_path, yonlu=True):
    dinleyici = KutuDinleyici()
    ayar = ayar_kur(_tarif(tmp_path))
    z = Zincir(
        ayar,
        Kaynak(dinleyici, yonlu),
        KusursuzKutu(dinleyici, 0.5, 0.01),
        EnGuvenli(),
        SimGercekYon(dinleyici, 0.01),
        yaz=lambda s: None,
    )
    z.kutu_dinleyici = dinleyici
    return z


def _slot(paket, ad):
    return next(s for s in paket["slots"] if s["slot"] == ad)


def test_sekiz_degerli_mesajla_yon_ve_metrikler(tmp_path):
    zincir = _zincir(tmp_path)
    try:
        for _ in range(5):
            sonuc = zincir.adim()
        zincir.metrikler.son_hesap = -math.inf
        paket = durum_paketi(zincir)
    finally:
        zincir.kapat()
    n = math.sqrt(sum(c * c for c in LOS))
    assert sonuc.karar == "gonder"
    assert sonuc.yon_bu == pytest.approx(tuple(c / n for c in LOS), abs=1e-9)
    yon = _slot(paket, "pikselden_yon")
    assert yon["option"] == "sim_gercek_yon" and yon["status"] == "running"
    assert yon["reason"] is None and yon["ground_truth"] is True
    assert yon["metrics"]["alone_median_deg"] == pytest.approx(0.0, abs=1e-4)
    assert yon["metrics"]["err_median_deg"] == pytest.approx(0.0, abs=1e-4)
    assert paket["ground_truth"] == {"box": True, "direction": True}


def test_bes_degerli_mesajda_veri_yok(tmp_path):
    zincir = _zincir(tmp_path, yonlu=False)
    try:
        sonuc = zincir.adim()
        paket = durum_paketi(zincir)
    finally:
        zincir.kapat()
    assert len(sonuc.kutular) == 1  # the perfect box still works with the first five numbers
    assert sonuc.karar == "bekle" and sonuc.yon_bu is None
    yon = _slot(paket, "pikselden_yon")
    assert yon["status"] == "no_data" and "8 değer" in yon["reason"]
    assert paket["ground_truth"] == {"box": True, "direction": False}


def test_pi_profilinde_ret_simde_kurulur(tmp_path):
    with pytest.raises(TarifError, match="simin gerçek yönü yalnız simde"):
        ayar_kur(_tarif(tmp_path, profil="pi"))
    ayar = ayar_kur(_tarif(tmp_path))
    zincir = ana.zincir_kur(ayar)  # nothing is opened until calistir
    assert isinstance(zincir.yon_blogu, SimGercekYon)
    assert zincir.yon_blogu.dinleyici is zincir.kutu_dinleyici
