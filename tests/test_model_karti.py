"""m08 (acik bloklar, K12): model karti durum mesajinin Insani bul slotunda (siniflar, insan
sinifi, ag girisi; olcek ve gri kenar karenin boyundan). Sahte ONNX: depoda agirlik yok."""

import numpy as np
import pytest
from sahte_onnx import sahte_model

from vision.zincir.algilayici_sureci import SurecAlgilayici
from vision.zincir.bloklar import EnGuvenli, GovdeDogrultusuYon
from vision.zincir.dongu import Zincir
from vision.zincir.durum import durum_paketi
from vision.zincir.sozlesmeler import Kare
from vision.zincir.tarif import ayar_kur, depo_koku

SITL = str(depo_koku() / "config" / "kamera" / "sitl.yaml")
G, Y = 2304, 1296  # the simulation's frame: 384 x 640 network input, scale 0.2778, border 12 px
KISI = [320, 192, 64, 128, 0.9]


class TekKare:
    kamera_bilgisi = None

    def __init__(self):
        self.no = 0
        self.resim = np.full((Y, G, 3), 114, np.uint8)

    def ac(self):
        pass

    def al(self, bekle_s, resim_gerekli):
        self.no += 1
        return Kare(1.0 + 0.05 * self.no, self.no, G, Y, self.resim)

    def simdi(self):
        return 1.0 + 0.05 * self.no + 0.01

    def bak(self):
        pass

    def bitti(self):
        return False

    def sayaclar(self):
        return {"atlanan": 0}

    def kapat(self):
        pass


def _slot(paket, ad):
    return next(s for s in paket["yuvalar"] if s["slot"] == ad)


def _zincir(tmp_path, model):
    tarif = tmp_path / "t.yaml"
    tarif.write_text(
        f"ad: t\nprofil: sim\nalgilayici: {{tur: opencv_onnx, model: {model}, is_parcacigi: 1}}\n"
    )
    ayar = ayar_kur(tarif)
    algilayici = SurecAlgilayici(ayar["algilayici"], (Y, G))
    return Zincir(ayar, TekKare(), algilayici, EnGuvenli(), GovdeDogrultusuYon(SITL), yaz=print)


def test_onnx_model_karti_olcek_ve_kenar(tmp_path):
    yol = sahte_model(
        tmp_path / "coco.onnx", [[*KISI[:4], 0.1, 0.9, 0.2]], adlar=["car", "person", "dog"]
    )
    zincir = _zincir(tmp_path, yol)
    try:
        assert zincir.algilayici.kart == {
            "classes": ["car", "person", "dog"], "classes_n": 3, "class": 1, "input": [384, 640],
        }  # fmt: skip
        zincir.adim()
        model = _slot(durum_paketi(zincir), "algilayici")["model"]
    finally:
        zincir.kapat()
    assert model["scale"] == pytest.approx(0.2778, abs=1e-4) and model["offset"] == [0, 12]
    assert model["class"] == 1 and model["input"] == [384, 640]


def test_uzun_sinif_listesi_kirpilir_model_olmayan_null(tmp_path):
    adlar = ["person"] + [f"{'x' * 40}{i}" for i in range(149)]
    yol = sahte_model(tmp_path / "cok.onnx", [[*KISI[:4], 0.9] + [0.0] * 149], adlar=adlar)
    zincir = _zincir(tmp_path, yol)
    try:
        zincir.adim()
        model = _slot(durum_paketi(zincir), "algilayici")["model"]
    finally:
        zincir.kapat()
    assert len(model["classes"]) == 100 and model["classes_n"] == 150
    assert max(len(a) for a in model["classes"]) == 32 and model["classes"][0] == "person"
    # a detector that is not a model: no card
    zincir = Zincir(
        ayar_kur(depo_koku() / "config" / "tarifler" / "ground_truth.yaml"),
        TekKare(),
        EnGuvenli(),  # anything without a card
        EnGuvenli(),
        GovdeDogrultusuYon(SITL),
        yaz=print,
    )
    assert zincir.model_karti() is None


def test_model_takasindan_sonra_kart_yeni_modelin(tmp_path):
    bir = sahte_model(tmp_path / "bir.onnx", [[*KISI]], adlar=["Persona"])
    iki = sahte_model(tmp_path / "iki.onnx", [[*KISI[:4], 0.9, 0.1]], adlar=["person", "car"])
    zincir = _zincir(tmp_path, bir)
    try:
        assert zincir.algilayici.kart["classes"] == ["Persona"]
        cevaplar = []
        zincir.istek_isle(
            {"komut": "model", "yol": str(iki)},
            lambda tamam, mesaj, ek=None: cevaplar.append((tamam, mesaj)),
        )
        for _ in range(2000):
            if cevaplar:
                break
            zincir.adim()
        assert cevaplar and cevaplar[0][0] is True, cevaplar
        zincir.adim()
        model = _slot(durum_paketi(zincir), "algilayici")["model"]
    finally:
        zincir.kapat()
    assert model["classes"] == ["person", "car"] and model["class"] == 0
