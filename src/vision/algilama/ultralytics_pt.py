"""The optional detector of the laptop (m08, spec requirement 3): Ultralytics + PyTorch on the CPU
with a .pt file, the way of the old simulation and of Ortatepe's training environment. It runs
inside the chain's detector process (kind "ultralytics_pt") and is imported only when chosen: the
default way (opencv_onnx) needs no torch.

The packages are not in the Vision requirements (H8: where torch / Ultralytics are pinned is not
decided); without them the model is refused in Turkish and the chain goes on with its old one.

A .pt file is a pickle and could run code: Ultralytics' restricted loading (ULTRALYTICS_SAFE_LOAD)
and its sha256 in the records. Ultralytics must not install packages, go online or write its
settings into the home folder or the repository: the environment is set before it is imported.
"""

import atexit
import importlib.util
import os
import shutil
import tempfile
from pathlib import Path
from typing import Any

import numpy as np

from vision.algilama import ModelError
from vision.algilama.yolo_cikti import GUVEN_ALT, NMS_IOU, Kutu5, sinif_sec
from vision.zincir.sozlesmeler import blok_adi

PAKET_YOK = "Ultralytics kurulu değil: .pt yerine aynı modelin .onnx'ini seçin (sürüm kararı H8)"
ORTAM = {
    "ULTRALYTICS_SAFE_LOAD": "1",
    "YOLO_OFFLINE": "1",
    "YOLO_AUTOINSTALL": "0",
    "YOLO_VERBOSE": "0",
}
VARSAYILAN_IMGSZ = 640


def paket_var() -> bool:
    """Ultralytics and torch can be imported (without importing them)."""
    return all(importlib.util.find_spec(ad) is not None for ad in ("ultralytics", "torch"))


def ortam_kur() -> str:
    """The environment Ultralytics reads when it is imported; its settings folder is a new
    temporary one (removed when the process ends). Returns that folder."""
    os.environ.update(ORTAM)
    klasor = tempfile.mkdtemp(prefix="vision-yolo-")
    atexit.register(shutil.rmtree, klasor, True)
    os.environ["YOLO_CONFIG_DIR"] = klasor
    return klasor


def pt_sinif_sec(adlar: Any, sinif: int | None = None) -> int:
    """The person class of a .pt model from model.names (dict or list): one class -> 0, else the
    one named person, else 'sinif'; ModelError with the names (Ö5) otherwise."""
    if isinstance(adlar, dict):
        adlar = [str(adlar[k]) for k in sorted(adlar)]
    adlar = [str(a) for a in adlar or []]
    if not adlar:
        raise ModelError("modelin sınıf adları yok (model.names boş)")
    return sinif_sec(len(adlar), sinif, adlar)


class UltralyticsAlgilayici:
    """Ultralytics + .pt in the detector process: algila(resim RGB) -> boxes at GUVEN_ALT."""

    def __init__(self, ayar: dict[str, Any]) -> None:
        self.ayar_klasoru = ortam_kur()  # before the import (Ultralytics reads it then)
        try:
            import torch
            from ultralytics import YOLO
        except ImportError:
            raise ModelError(PAKET_YOK) from None
        import cv2

        yol = str(ayar["model"])
        self.n = int(ayar.get("is_parcacigi") or 4)
        self._torch, self._cv2 = torch, cv2
        torch.set_num_threads(self.n)
        self.model = YOLO(yol)
        gorev = getattr(self.model, "task", "detect")
        if gorev != "detect":
            raise ModelError(f"model bir algılama modeli değil (görevi '{gorev}'): YOLOv8 detect")
        self.sinif = pt_sinif_sec(self.model.names, ayar.get("sinif"))
        adlar = self.model.names
        if isinstance(adlar, dict):
            adlar = [adlar[k] for k in sorted(adlar)]
        self.adlar = [str(a) for a in adlar or []]
        self.imgsz = int(ayar.get("imgsz") or VARSAYILAN_IMGSZ)
        self.ad = blok_adi(Path(yol))

    def kart(self) -> dict[str, Any]:
        """The model card (m08 requirement 9). Ultralytics chooses the network input and the scale
        itself (a rectangle of imgsz): input, scale and offset are not known here (None)."""
        return {
            "classes": list(self.adlar),
            "classes_n": len(self.adlar),
            "class": self.sinif,
            "input": None,
            "imgsz": self.imgsz,
        }

    def algila(self, resim: np.ndarray) -> list[Kutu5]:
        # Ultralytics takes a NumPy frame as OpenCV does: BGR
        bgr = self._cv2.cvtColor(np.asarray(resim), self._cv2.COLOR_RGB2BGR)
        sonuc = self.model.predict(
            bgr,
            imgsz=self.imgsz,
            conf=GUVEN_ALT,
            iou=NMS_IOU,
            classes=[self.sinif],
            device="cpu",
            verbose=False,
        )[0]
        self._torch.set_num_threads(self.n)  # Ultralytics sets it again on its first call
        kutular: list[Kutu5] = []
        for (u0, v0, u1, v1), g in zip(
            sonuc.boxes.xyxy.numpy(), sonuc.boxes.conf.numpy(), strict=True
        ):
            if u1 - u0 >= 1.0 and v1 - v0 >= 1.0:
                kutular.append((float(u0), float(v0), float(u1), float(v1), min(float(g), 1.0)))
        return sorted(kutular, key=lambda k: -k[4])
