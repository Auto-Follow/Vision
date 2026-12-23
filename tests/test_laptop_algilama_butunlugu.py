"""m08: the gaps of groups 1-3 — the whole command on a recorded video with a model recipe,
the swap lock of the pi profile for the model and threshold requests, the status fields."""

import socket

import cv2
import numpy as np
import yaml
from sahte_onnx import sahte_model

from vision.zincir import ana
from vision.zincir.algilayici_sureci import SurecAlgilayici
from vision.zincir.bloklar import EnGuvenli, GovdeDogrultusuYon
from vision.zincir.dongu import KILIT_MESAJI, Zincir
from vision.zincir.durum import durum_paketi
from vision.zincir.tarif import ayar_kur, depo_koku

SITL = str(depo_koku() / "config" / "kamera" / "sitl.yaml")


def _bos_kapi():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("127.0.0.1", 0))
    kapi = s.getsockname()[1]
    s.close()
    return kapi


def test_komut_videoda_model_tarifiyle(tmp_path, capsys):
    model = sahte_model(tmp_path / "sahte.onnx", [[320, 192, 64, 128, 0.9]])
    video = tmp_path / "v.avi"
    yazici = cv2.VideoWriter(str(video), cv2.VideoWriter_fourcc(*"MJPG"), 10, (640, 360))
    for _ in range(5):
        yazici.write(np.full((360, 640, 3), 114, np.uint8))
    yazici.release()
    tarif = tmp_path / "t.yaml"
    tarif.write_text(
        "ad: video_model\nprofil: sim\nkusursuz_kutu: null\n"
        f"kare_kaynagi: {{tur: video, dosya: {video}, her_kare: true}}\n"
        f"algilayici: {{tur: opencv_onnx, model: {model}, guven: 0.5, is_parcacigi: 1}}\n"
        f"durum: {{adresler: ['127.0.0.1:{_bos_kapi()}']}}\n"
        f"komut: {{adres: '127.0.0.1:{_bos_kapi()}'}}\n"
    )
    assert ana.main([str(tarif), "--kayit", str(tmp_path / "kayit")]) == 0
    cikti = capsys.readouterr().out
    assert "Algılayıcı hazır: sahte.onnx@" in cikti and "Zincir durdu: 5 kare işlendi" in cikti
    satirlar = (tmp_path / "kayit" / "algilama.csv").read_text().splitlines()[1:]
    assert len(satirlar) == 5 and all(",1,0,0.900," in s for s in satirlar)  # one box, selected
    kayit = yaml.safe_load((tmp_path / "kayit" / "tarif.yaml").read_text())
    assert len(kayit["bloklar"]["algilayici"]["sha256"]) == 64
    assert kayit["tarif"]["algilayici"]["guven"] == 0.5


def test_pi_takas_kilidi_model_ve_guven(tmp_path):
    model = sahte_model(tmp_path / "m.onnx", [[320, 192, 64, 128, 0.9]])
    tarif = tmp_path / "pi.yaml"
    tarif.write_text(f"ad: p\nprofil: pi\nalgilayici: {{tur: opencv_onnx, model: {model}}}\n")
    ayar = ayar_kur(tarif)
    algilayici = SurecAlgilayici(ayar["algilayici"], (360, 640))
    zincir = Zincir(
        ayar, None, algilayici, EnGuvenli(), GovdeDogrultusuYon(SITL), yaz=lambda s: None
    )
    try:
        cevaplar = []
        for istek in (
            {"komut": "model", "yol": str(model)},
            {"komut": "ayar", "ad": "guven", "deger": 0.5},
        ):
            zincir.istek_isle(istek, lambda t, m, ek=None: cevaplar.append((t, m)))
        assert cevaplar == [(False, KILIT_MESAJI), (False, KILIT_MESAJI)]  # PX4's state not known
        assert algilayici.guven == 0.25
    finally:
        algilayici.kapat()


def test_durumda_guven_ve_model(tmp_path):
    model = sahte_model(tmp_path / "m.onnx", [[320, 192, 64, 128, 0.9]])
    tarif = tmp_path / "t.yaml"
    tarif.write_text(f"ad: t\nprofil: sim\nalgilayici: {{tur: opencv_onnx, model: {model}}}\n")
    ayar = ayar_kur(tarif)
    algilayici = SurecAlgilayici(ayar["algilayici"], (360, 640))

    class Kaynak:
        def sayaclar(self):
            return {}

    zincir = Zincir(
        ayar, Kaynak(), algilayici, EnGuvenli(), GovdeDogrultusuYon(SITL), yaz=lambda s: None
    )
    try:
        paket = durum_paketi(zincir)
        assert paket["ayarlar"]["guven"] == 0.25
        assert paket["ayarlar"]["model"]["ad"].startswith("m.onnx@")
        assert paket["ayarlar"]["model"]["sha256"] == algilayici.sha256
        assert paket["ayarlar"]["son_takas"] is None
    finally:
        algilayici.kapat()
