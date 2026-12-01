"""m08 GG2: the optional ultralytics_pt detector. The tests that need Ultralytics (not in the
Vision requirements: H8) or a model file are skipped without them."""

import os
import sys
from pathlib import Path

import numpy as np
import pytest

from vision.algilama import ModelError
from vision.algilama import ultralytics_pt as upt
from vision.zincir.tarif import ayar_kur, depo_koku, tarif_bul

MODELLER = Path(os.environ.get("VISION_MODELLER", "~/auto-follow-modeller")).expanduser()


def test_paket_yokken_turkce_ret_ve_ortam_ice_aktarmadan_once(monkeypatch):
    for ad in (*upt.ORTAM, "YOLO_CONFIG_DIR"):
        monkeypatch.delenv(ad, raising=False)
    monkeypatch.setitem(sys.modules, "ultralytics", None)  # import ultralytics -> ImportError
    with pytest.raises(ModelError) as hata:
        upt.UltralyticsAlgilayici({"tur": "ultralytics_pt", "model": "/yok/v0.2.pt"})
    assert str(hata.value) == upt.PAKET_YOK
    # the environment was set before the import was tried
    for anahtar, deger in upt.ORTAM.items():
        assert os.environ[anahtar] == deger
    klasor = Path(os.environ["YOLO_CONFIG_DIR"])
    assert klasor.is_dir()
    assert not klasor.is_relative_to(Path.home()) and not klasor.is_relative_to(depo_koku())


def test_sinif_kurali_model_names():
    assert upt.pt_sinif_sec({0: "Persona"}) == 0  # one class: whatever its name (v0.1)
    assert upt.pt_sinif_sec({0: "car", 1: "PERSON"}) == 1
    assert upt.pt_sinif_sec(["car", "dog"], 1) == 1
    with pytest.raises(ModelError, match="hangisinin insan olduğu bilinmiyor") as hata:
        upt.pt_sinif_sec({0: "car", 1: "dog"})
    assert hata.value.siniflar == ["car", "dog"]  # Ö5: the names to choose from


def test_v02_pt_tarifi():
    ayar = ayar_kur(tarif_bul("v02_pt"))
    alg = ayar["algilayici"]
    assert alg["tur"] == "ultralytics_pt" and alg["imgsz"] == 640 and alg["guven"] == 0.25
    assert alg["model"].endswith("person_detection_model_v0.2.pt")


@pytest.mark.skipif(not upt.paket_var(), reason="Ultralytics kurulu değil (H8)")
def test_pt_gri_karede_ve_onnx_ile_ayni():
    pt, onnx = MODELLER / "person_detection_model_v0.2.pt", MODELLER / "v0.2_384x640.onnx"
    if not (pt.is_file() and onnx.is_file()):
        pytest.skip("model dosyaları yok")
    from vision.algilama.onnx_opencv import OnnxAlgilayici

    gri = np.full((1296, 2304, 3), 114, np.uint8)
    a = upt.UltralyticsAlgilayici({"model": str(pt), "is_parcacigi": 2})
    b = OnnxAlgilayici({"model": str(onnx), "is_parcacigi": 2})
    assert a.algila(gri) == [] and b.algila(gri) == []
