"""m08: "Model yükle" (the check of a model file, the swap at a frame boundary, the old model
going on after a refusal), the live confidence threshold and Ö5 (sinif). The models are tiny fake
ONNX files written by the tests (sahte_onnx): no weights in the repository (rule 9)."""

import time
import zipfile

import numpy as np
import pytest
from sahte_onnx import sahte_model

from vision.algilama import ModelError
from vision.algilama.model_denetimi import on_denetim, tur_bul
from vision.algilama.ultralytics_pt import PAKET_YOK
from vision.zincir import ana
from vision.zincir.algilayici_sureci import SurecAlgilayici
from vision.zincir.ayar import istek_kur
from vision.zincir.bloklar import EnGuvenli, GovdeDogrultusuYon
from vision.zincir.dongu import Zincir
from vision.zincir.kayit import Kayit
from vision.zincir.sozlesmeler import Kare
from vision.zincir.tarif import ayar_kur, depo_koku

SITL = str(depo_koku() / "config" / "kamera" / "sitl.yaml")
G, Y = 640, 360  # small frames: the fake model's boxes are in network pixels anyway
KISI = [320, 192, 64, 128]  # [x, y, w, h] in the 384 x 640 network input


class KareKaynagi:
    """Grey frames 0.05 s apart on a clock of its own."""

    kamera_bilgisi = None

    def __init__(self):
        self.no = 0
        self.resim = np.full((Y, G, 3), 114, np.uint8)
        self.resim.flags.writeable = False

    def ac(self):
        pass

    def al(self, bekle_s, resim_gerekli):
        time.sleep(0.005)
        self.no += 1
        return Kare(
            10.0 + 0.05 * self.no, self.no, G, Y, self.resim, t_duvar_gelis=time.monotonic()
        )

    def simdi(self):
        return 10.0 + 0.05 * self.no + 0.01

    def bak(self):
        pass

    def bitti(self):
        return False

    def sayaclar(self):
        return {"atlanan": 0}

    def kapat(self):
        pass


def _zincir(tmp_path, model, profil="sim"):
    tarif = tmp_path / "t.yaml"
    tarif.write_text(
        f"ad: t\nprofil: {profil}\nalgilayici: {{tur: opencv_onnx, model: {model}, "
        "is_parcacigi: 1}\n"
    )
    ayar = ayar_kur(tarif)
    algilayici = SurecAlgilayici(ayar["algilayici"], (Y, G))
    z = Zincir(
        ayar, KareKaynagi(), algilayici, EnGuvenli(), GovdeDogrultusuYon(SITL), yaz=lambda s: None
    )
    z.kayit = Kayit(tmp_path / "kayit", {"tarif": "t"})
    return z


def _iste(zincir, istek, sure_s=30.0):
    """A request at the frame boundary; the frames go on until its answer comes."""
    cevaplar = []
    zincir.istek_isle(istek, lambda tamam, mesaj, ek=None: cevaplar.append((tamam, mesaj, ek)))
    bitis = time.monotonic() + sure_s
    while not cevaplar and time.monotonic() < bitis:
        zincir.adim()
    assert cevaplar, f"cevap gelmedi: {istek}"
    return cevaplar[0]


@pytest.mark.parametrize(
    "dosya, profil, neden",
    [
        ("a.txt", "sim", "model dosyası .onnx ya da .pt olmalı"),
        ("a.hef", "sim", "Hailo modeli yalnız Pi'de çalışır"),
        ("a.pt", "pi", "önce .hef'e çevrilmeli"),
        ("a.hef", "pi", "Hailo bloğu henüz yok"),
        ("a.txt", "pi", "model dosyası .onnx olmalı"),
    ],
)
def test_uzanti_ve_profil_kurali(dosya, profil, neden):
    izinli = ["dosya", "opencv_onnx"] if profil == "pi" else None
    with pytest.raises(ModelError, match=neden):
        tur_bul(dosya, profil, izinli)


def test_pt_zip_imzasi_ve_paket(tmp_path, monkeypatch):
    sahte = tmp_path / "bozuk.pt"
    sahte.write_bytes(b"\x80\x02 not a zip")
    with pytest.raises(ModelError, match=r"\.pt biçiminde \(zip\) değil"):
        on_denetim(sahte, "sim")
    gecerli = tmp_path / "zip.pt"
    with zipfile.ZipFile(gecerli, "w") as z:
        z.writestr("archive/data.pkl", b"")
    monkeypatch.setattr("vision.algilama.model_denetimi.paket_var", lambda: False)
    with pytest.raises(ModelError) as hata:
        on_denetim(gecerli, "sim")
    assert str(hata.value) == PAKET_YOK


def test_bozuk_onnx_reddedilir_eski_model_surer(tmp_path):
    iyi = sahte_model(tmp_path / "iyi.onnx", [[*KISI, 0.9]])
    bozuk = tmp_path / "bozuk.onnx"
    bozuk.write_bytes(np.random.default_rng(3).bytes(2048))
    zincir = _zincir(tmp_path, iyi)
    try:
        eski, pid = zincir.algilayici, zincir.algilayici.surec.pid
        tamam, mesaj, _ = _iste(zincir, {"komut": "model", "yol": str(bozuk)})
        assert tamam is False and "geçerli bir ONNX dosyası değil" in mesaj
        assert zincir.algilayici is eski and eski.surec.is_alive() and eski.surec.pid == pid
        assert zincir.ayarlar()["model"]["ad"].startswith("iyi.onnx@")
        assert zincir.adim() is None or zincir.son.kutular  # still finding the person
    finally:
        zincir.kapat()


def test_gecerli_takas_kare_sinirinda_eski_surec_kapanir(tmp_path):
    bir = sahte_model(tmp_path / "bir.onnx", [[*KISI, 0.9]])
    iki = sahte_model(tmp_path / "iki.onnx", [[*KISI, 0.6], [100, 192, 64, 128, 0.4]])
    zincir = _zincir(tmp_path, bir)
    try:
        eski = zincir.algilayici
        tamam, mesaj, _ = _iste(zincir, {"komut": "model", "yol": str(iki)})
        assert (
            tamam is True and mesaj.startswith("model iki.onnx@") and "yüklendi ve sınandı" in mesaj
        )
        assert not eski.surec.is_alive()  # the old process closed at the swap
        bilgi = zincir.ayarlar()
        assert bilgi["model"]["ad"].startswith("iki.onnx@") and len(bilgi["model"]["sha256"]) == 64
        assert bilgi["son_takas"]["hatali"] == 0 and bilgi["son_takas"]["sure_s"] > 0
        sonuc = None
        while sonuc is None:
            sonuc = zincir.adim()
        assert [round(k.guven, 1) for k in sonuc.kutular] == [0.6, 0.4]  # the new model's boxes
        # the recipe's own model was closed: "yerlesik" is now the new one
        assert zincir.yerlesik["algilayici"] is zincir.algilayici
    finally:
        zincir.kapat()
    olaylar = (tmp_path / "kayit" / "olaylar.txt").read_text()
    assert "model takası" in olaylar and "model kabul" in olaylar


def test_canli_guven_esigi_surec_ayni(tmp_path):
    model = sahte_model(tmp_path / "m.onnx", [[*KISI, 0.7], [100, 192, 64, 128, 0.3]])
    zincir = _zincir(tmp_path, model)
    try:
        pid = zincir.algilayici.surec.pid
        sonuc = None
        while sonuc is None:
            sonuc = zincir.adim()
        assert len(sonuc.kutular) == 2  # 0.7 and 0.3 at the default 0.25
        tamam, mesaj, _ = _iste(zincir, {"komut": "ayar", "ad": "guven", "deger": 0.5})
        assert tamam is True and mesaj == "confidence eşiği 0,50 (önceki 0,25) (sonraki kareden)"
        sonuc = None
        while sonuc is None:
            sonuc = zincir.adim()
        assert [round(k.guven, 1) for k in sonuc.kutular] == [0.7]
        assert zincir.algilayici.surec.pid == pid and zincir.ayarlar()["guven"] == 0.5
        for deger in (0.99, -1, "x"):
            tamam, mesaj, _ = _iste(zincir, {"komut": "ayar", "ad": "guven", "deger": deger})
            assert tamam is False and "confidence eşiği" in mesaj
        assert zincir.algilayici.guven == 0.5
    finally:
        zincir.kapat()
    olaylar = (tmp_path / "kayit" / "olaylar.txt").read_text()
    assert "confidence eşiği 0,50 (önceki 0,25)" in olaylar


def test_o5_sinif_belirsiz_ret_ve_sinifla_kabul(tmp_path):
    bir = sahte_model(tmp_path / "bir.onnx", [[*KISI, 0.9]])
    uc = sahte_model(tmp_path / "uc.onnx", [[*KISI, 0.1, 0.8, 0.1]], adlar=["kedi", "kisi", "at"])
    zincir = _zincir(tmp_path, bir)
    try:
        tamam, mesaj, ek = _iste(zincir, {"komut": "model", "yol": str(uc)})
        assert tamam is False and "hangisinin insan olduğu bilinmiyor" in mesaj
        assert ek == {"siniflar": ["kedi", "kisi", "at"]}
        assert zincir.algilayici.ad.startswith("bir.onnx@")
        tamam, mesaj, _ = _iste(zincir, {"komut": "model", "yol": str(uc), "sinif": 1})
        assert tamam is True and zincir.algilayici.ad.startswith("uc.onnx@")
    finally:
        zincir.kapat()


def test_acilista_gecmeyen_model_cikis_2_ve_vision_ayar(tmp_path, capsys):
    tarif = tmp_path / "t.yaml"
    tarif.write_text(
        f"ad: t\nprofil: sim\nalgilayici: {{tur: opencv_onnx, model: {tmp_path}/x.txt}}\n"
    )
    assert ana.main([str(tarif)]) == 2
    assert "model dosyası .onnx ya da .pt olmalı" in capsys.readouterr().err
    assert istek_kur(["guven", "0,5"]) == {"komut": "ayar", "ad": "guven", "deger": 0.5}
    istek = istek_kur(["model", str(tmp_path / "m.onnx"), "2"])
    assert istek == {"komut": "model", "yol": str(tmp_path / "m.onnx"), "sinif": 2}
