"""m08 GG1: the YOLOv8 output decode (pure), the ONNX file's information, the opencv_onnx detector
and the model recipes. A tiny fake model is written by the tests (sahte_onnx); the real model files
are used only when they are there (outside the repository: rule 9)."""

import os
from pathlib import Path

import numpy as np
import pytest
from sahte_onnx import sahte_model

from vision.algilama import ModelError
from vision.algilama.onnx_bilgisi import giris_boyutu, onnx_bilgisi, sinif_adlari
from vision.algilama.yolo_cikti import coz, esikle, letterbox, letterbox_olcegi, sinif_sec
from vision.zincir.algilayici_sureci import SurecAlgilayici
from vision.zincir.tarif import TarifError, ayar_kur, tarif_bul

W, H = 2304, 1296
OLCEK = letterbox_olcegi(W, H, (384, 640))  # r = 640 / 2304, 12 px grey above and below
MODELLER = Path(os.environ.get("VISION_MODELLER", "~/auto-follow-modeller")).expanduser()


def _cikti(*capalar):
    """(1, 4 + nc, N) from anchors [x, y, w, h, scores...] in network pixels."""
    return np.asarray(capalar, np.float32).T[None]


def test_tek_sinif_letterbox_geri_alinir():
    assert (OLCEK.sol, OLCEK.ust) == (0, 12) and OLCEK.r == pytest.approx(640 / 2304)
    kutular = coz(_cikti([320, 192, 64, 128, 0.9]), 0, OLCEK)
    assert len(kutular) == 1
    u0, v0, u1, v1, g = kutular[0]
    r = 640 / 2304
    assert (u0, v0, u1, v1) == pytest.approx((288 / r, 116 / r, 352 / r, 244 / r))
    assert g == pytest.approx(0.9)
    # the same frame through letterbox: grey padding, the picture scaled into the middle
    resim = np.zeros((H, W, 3), np.uint8)
    tuval, olcek = letterbox(resim, (384, 640))
    assert tuval.shape == (384, 640, 3) and olcek == OLCEK
    assert (tuval[:12] == 114).all() and (tuval[372:] == 114).all() and (tuval[12:372] == 0).all()


def test_coco_yalniz_en_iyi_sinifi_insan_olanlar():
    insan = [320, 192, 64, 128, 0.8] + [0.1] * 79
    araba = [100, 100, 40, 40, 0.6, 0.0, 0.9] + [0.0] * 77  # person 0.6 but car is its best class
    assert sinif_sec(80) == 0
    kutular = coz(_cikti(insan, araba), sinif_sec(80), OLCEK, 0.25)
    assert len(kutular) == 1 and kutular[0][4] == pytest.approx(0.8)
    # with names (Ultralytics' metadata) the class named person, any case
    assert sinif_sec(3, None, ["car", "Person", "dog"]) == 1


def test_nms_ayni_kisi_tek_ayri_kisiler_iki_kutu():
    ayni = coz(_cikti([320, 192, 64, 128, 0.9], [322, 193, 64, 128, 0.8]), 0, OLCEK)
    assert len(ayni) == 1 and ayni[0][4] == pytest.approx(0.9)
    ayri = coz(_cikti([100, 192, 64, 128, 0.7], [500, 192, 64, 128, 0.9]), 0, OLCEK)
    assert [round(k[4], 1) for k in ayri] == [0.9, 0.7]  # most confident first


def test_esik_sonradan_uygulanir_ve_nms_ile_ayni():
    cikti = _cikti([320, 192, 64, 128, 0.3], [100, 192, 64, 128, 0.6], [102, 193, 64, 128, 0.4])
    alt = coz(cikti, 0, OLCEK, 0.05)
    assert [round(k[4], 1) for k in esikle(alt, 0.25)] == [0.6, 0.3]
    assert [round(k[4], 1) for k in esikle(alt, 0.5)] == [0.6]
    # decoding at the threshold gives the same boxes (greedy NMS): the live threshold is exact
    for esik in (0.25, 0.35, 0.5):
        assert esikle(alt, esik) == coz(cikti, 0, OLCEK, esik)


@pytest.mark.parametrize(
    "cikti, sinif, neden",
    [
        (_cikti([320, 192, 64, 128, 0.9, 0.1, 0.1]), None, "hangisinin insan olduğu bilinmiyor"),
        (np.zeros((1, 84)), 0, "YOLOv8 algılama biçiminde değil"),
        (np.zeros((1, 4, 100)), 0, "YOLOv8 algılama biçiminde değil"),
    ],
)
def test_bilinmeyen_sinif_ve_bicim_reddedilir(cikti, sinif, neden):
    with pytest.raises(ModelError, match=neden) as hata:
        coz(cikti, sinif if sinif is not None else sinif_sec(cikti.shape[1] - 4), OLCEK)
    if sinif is None:
        assert hata.value.siniflar == 3  # Ö5: the number of classes (no names in the output)
    with pytest.raises(ModelError, match="sınıf 5 yok"):
        sinif_sec(3, 5, ["a", "b", "c"])


def test_kirpma_en_az_bir_piksel_ve_sira():
    kutular = coz(
        _cikti(
            [10, 192, 64, 128, 0.5],  # out of the left edge: clipped at 0
            [630, 380, 64, 64, 0.7],  # out of the bottom right: clipped at W, H
            [320, 192, 0.1, 0.1, 0.95],  # < 1 px in the full frame: dropped
        ),
        0,
        OLCEK,
    )
    assert [round(k[4], 1) for k in kutular] == [0.7, 0.5]
    for u0, v0, u1, v1, _ in kutular:
        assert 0 <= u0 and u1 <= W and 0 <= v0 and v1 <= H and u1 - u0 >= 1 and v1 - v0 >= 1


def test_onnx_bilgisi_ve_sahte_model_alt_surecte(tmp_path):
    yol = sahte_model(tmp_path / "sahte.onnx", [[320, 192, 64, 128, 0.9]], adlar=["Persona"])
    bilgi = onnx_bilgisi(yol)
    assert bilgi["task"] == "detect" and giris_boyutu(bilgi) == (384, 640)
    assert sinif_adlari(bilgi) == ["Persona"]
    bozuk = tmp_path / "bozuk.onnx"
    bozuk.write_bytes(np.random.default_rng(1).bytes(4096))
    with pytest.raises(ModelError, match="geçerli bir ONNX dosyası değil"):
        onnx_bilgisi(bozuk)
    # the kind in the detector process: ready, then the boxes of a frame (threshold on this side)
    ayar = {"tur": "opencv_onnx", "model": str(yol), "guven": 0.25, "is_parcacigi": 1}
    algilayici = SurecAlgilayici(ayar, (H, W))
    try:
        assert algilayici.ad.startswith("sahte.onnx@") and algilayici.guven == 0.25
        from vision.zincir.sozlesmeler import Kare

        resim = np.full((H, W, 3), 114, np.uint8)
        kutular = algilayici.algila(Kare(0.0, 1, W, H, resim))
        assert len(kutular) == 1 and kutular[0][4] == pytest.approx(0.9)
    finally:
        algilayici.kapat()


def test_tarifler_ve_gercek_model_dosyasi(tmp_path):
    for ad in ("coco_onnx", "v01_onnx", "v02_onnx", "v03_onnx", "pi_v02_onnx"):
        ayar = ayar_kur(tarif_bul(ad))
        alg = ayar["algilayici"]
        assert alg["tur"] == "opencv_onnx" and alg["guven"] == 0.25 and alg["giris"] == [384, 640]
        assert alg["model"].startswith(str(Path("~/auto-follow-modeller").expanduser()))
        assert ayar["hedef_secici"]["tur"] == "en_guvenli"  # K11: one person
    yanlis = tmp_path / "yanlis.yaml"
    yanlis.write_text("profil: sim\nalgilayici: {tur: opencv_onnx, model: x.onnx, guven: 0.99}\n")
    with pytest.raises(TarifError, match="guven 0.05 ile 0.95 arasında"):
        ayar_kur(yanlis)
    gercek = MODELLER / "v0.2_384x640.onnx"
    if not gercek.is_file():
        pytest.skip(f"{gercek} yok (model dosyaları depoda değil)")
    algilayici = SurecAlgilayici({"tur": "opencv_onnx", "model": str(gercek)}, (H, W))
    try:
        from vision.zincir.sozlesmeler import Kare

        gri = np.full((H, W, 3), 114, np.uint8)
        assert algilayici.algila(Kare(0.0, 1, W, H, gri)) == []
    finally:
        algilayici.kapat()
