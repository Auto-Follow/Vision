"""The default detector of the laptop (m08, kararlar K2): OpenCV DNN with an ONNX file of a
YOLOv8 detection model. It runs inside the chain's detector process (algilayici_sureci, kind
"opencv_onnx"); OpenCV is the one the Vision requirements pin already: no new package, no PyTorch.

The network input: giris = (height, width) of the recipe; without one, the size written in the
file by Ultralytics' exporter; without that, 384 x 640 (Ultralytics runs a .pt on 16:9 frames with
this rectangle: the same boxes, a2). The frame is RGB, which is what the network was trained on:
no channel swap. The class rule and the decode: yolo_cikti.
"""

from pathlib import Path
from typing import Any

import numpy as np

from vision.algilama import ModelError
from vision.algilama.onnx_bilgisi import giris_boyutu, onnx_bilgisi, sinif_adlari
from vision.algilama.yolo_cikti import GUVEN_ALT, Kutu5, coz, letterbox, sinif_sec
from vision.zincir.sozlesmeler import blok_adi

VARSAYILAN_GIRIS = (384, 640)
VARSAYILAN_IS_PARCACIGI = 4


def giris_sec(tarifteki: Any, bilgi: dict[str, str]) -> tuple[int, int]:
    """The network input size: the recipe's, which must agree with the file's when the file has
    one; else the file's; else VARSAYILAN_GIRIS."""
    dosyadaki = giris_boyutu(bilgi)
    if tarifteki is None:
        return dosyadaki or VARSAYILAN_GIRIS
    giris = (int(tarifteki[0]), int(tarifteki[1]))
    if dosyadaki is not None and giris != dosyadaki:
        raise ModelError(
            f"tarifteki giriş {giris[0]}×{giris[1]}, modelin girişi {dosyadaki[0]}×{dosyadaki[1]}: "
            "tariften 'giris'i kaldırın ya da düzeltin"
        )
    return giris


class OnnxAlgilayici:
    """OpenCV DNN + ONNX in the detector process: algila(resim) -> boxes at GUVEN_ALT (the chain
    keeps those at or above its live threshold)."""

    def __init__(self, ayar: dict[str, Any]) -> None:
        import cv2

        yol = str(ayar["model"])
        bilgi = onnx_bilgisi(yol)
        gorev = bilgi.get("task")
        if gorev not in (None, "detect"):
            raise ModelError(f"model bir algılama modeli değil (görevi '{gorev}'): YOLOv8 detect")
        self.giris = giris_sec(ayar.get("giris"), bilgi)
        self.adlar = sinif_adlari(bilgi)
        self._istenen_sinif = ayar.get("sinif")
        self.sinif: int | None = None  # set on the first frame (the number of classes is known)
        self.nc: int | None = None  # the number of classes, known on the first frame
        cv2.setNumThreads(int(ayar.get("is_parcacigi") or VARSAYILAN_IS_PARCACIGI))
        try:
            self.net = cv2.dnn.readNetFromONNX(yol)
        except cv2.error as hata:
            raise ModelError(f"{Path(yol).name} OpenCV ile açılamadı: {hata}") from None
        cikislar = list(self.net.getUnconnectedOutLayersNames())
        if len(cikislar) != 1:
            raise ModelError(
                f"modelin {len(cikislar)} çıkışı var (segmentasyon ya da başka bir görev): yalnız "
                "YOLOv8 algılama modeli kullanılır"
            )
        self.ad = blok_adi(yol)
        self._cv2 = cv2

    def kart(self) -> dict[str, Any]:
        """The model card for the status (m08 requirement 9): class names (None without them in
        the file), their number, the person class and the network input [H, W]; known after the
        first frame (the warm-up)."""
        return {
            "classes": None if self.adlar is None else list(self.adlar),
            "classes_n": self.nc if self.adlar is None else len(self.adlar),
            "class": self.sinif,
            "input": [int(self.giris[0]), int(self.giris[1])],
        }

    def ham(self, resim: np.ndarray) -> tuple[np.ndarray, Any]:
        """The network output of a frame and how the frame sits in the input."""
        cv2 = self._cv2
        tuval, olcek = letterbox(resim, self.giris)
        blob = cv2.dnn.blobFromImage(
            tuval, 1 / 255.0, (self.giris[1], self.giris[0]), swapRB=False, crop=False
        )
        self.net.setInput(blob)
        return np.asarray(self.net.forward()), olcek

    def algila(self, resim: np.ndarray) -> list[Kutu5]:
        cikti, olcek = self.ham(resim)
        if self.sinif is None:
            nc = int(np.asarray(cikti).shape[1]) - 4 if np.asarray(cikti).ndim == 3 else 0
            if nc < 1:
                coz(cikti, 0, olcek)  # raises the Turkish reason for the shape
            self.sinif = sinif_sec(nc, self._istenen_sinif, self.adlar)
            self.nc = nc
        return coz(cikti, self.sinif, olcek, GUVEN_ALT)
