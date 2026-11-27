"""The YOLOv8 detection head's output turned into person boxes, as Ultralytics does it (spec
requirement 2): a pure function of the network output, testable without a network.

    network input   the frame letterboxed into giris = (height, width) [px]: scaled by
                    r = min(height / H, width / W), the rest padded with grey (114), the padding
                    split between the two sides (Ultralytics' LetterBox, rounding included)
    network output  (1, 4 + nc, N): for every one of N anchors the box middle, width and height
                    [network px] and the scores of the nc classes
    boxes           threshold -> greedy NMS (IoU 0.7, fixed: not a setting) -> letterbox undone ->
                    clipped to the frame -> boxes of at least 1 px -> most confident first

The live confidence threshold (spec requirement 5): the detector process decodes at GUVEN_ALT and
the chain keeps the boxes >= the threshold of the moment. For a greedy NMS this is the same as
decoding at that threshold: the boxes above it are visited first and only boxes above it can
suppress them. So the threshold changes from the next frame on and the network is not touched.
"""

import math
from dataclasses import dataclass

import numpy as np

from vision.algilama import ModelError

NMS_IOU = 0.7  # Ultralytics' default (a2 4.3); fixed
GUVEN_ALT = 0.05  # the lowest threshold the chain accepts: what the detector process decodes at
GUVEN_ARALIGI = (0.05, 0.95)
GRI = 114  # Ultralytics' padding colour
COCO_SINIF_SAYISI = 80

Kutu5 = tuple[float, float, float, float, float]  # (u0, v0, u1, v1, guven) [px], 0..1


@dataclass(frozen=True)
class Olcek:
    """How a frame of genislik x yukseklik sits in the network input: scale r, padding sol, ust."""

    r: float
    sol: int
    ust: int
    genislik: int
    yukseklik: int


def letterbox_olcegi(genislik: int, yukseklik: int, giris: tuple[int, int]) -> Olcek:
    """The scale and padding of Ultralytics' LetterBox (center, no upscaling limit)."""
    h_net, w_net = giris
    r = min(h_net / yukseklik, w_net / genislik)
    nw, nh = round(genislik * r), round(yukseklik * r)
    sol = round((w_net - nw) / 2 - 0.1)
    ust = round((h_net - nh) / 2 - 0.1)
    return Olcek(r, sol, ust, genislik, yukseklik)


def letterbox(resim: np.ndarray, giris: tuple[int, int]) -> tuple[np.ndarray, Olcek]:
    """The frame (H x W x 3) in the network input: scaled (linear) and padded with grey."""
    import cv2

    yukseklik, genislik = resim.shape[:2]
    olcek = letterbox_olcegi(genislik, yukseklik, giris)
    nw, nh = round(genislik * olcek.r), round(yukseklik * olcek.r)
    tuval = np.full((giris[0], giris[1], 3), GRI, np.uint8)
    kucuk = (
        resim
        if (nw, nh) == (genislik, yukseklik)
        else cv2.resize(resim, (nw, nh), interpolation=cv2.INTER_LINEAR)
    )
    tuval[olcek.ust : olcek.ust + nh, olcek.sol : olcek.sol + nw] = kucuk
    return tuval, olcek


def cikti_matrisi(cikti: np.ndarray) -> np.ndarray:
    """The output (1, 4 + nc, N) as an N x (4 + nc) matrix; ModelError for another shape."""
    cikti = np.asarray(cikti)
    if cikti.ndim != 3 or cikti.shape[0] != 1 or cikti.shape[1] < 5 or cikti.shape[2] < 1:
        raise ModelError(
            f"modelin çıkışı YOLOv8 algılama biçiminde değil: (1, 4 + sınıf, N) bekleniyordu, "
            f"çıkış {tuple(cikti.shape)}"
        )
    return cikti[0].T


def sinif_sec(nc: int, sinif: int | None = None, adlar: list[str] | None = None) -> int:
    """The class that is the person (K2, spec requirements 2 and 3; Ö5):

    sinif given     that one (0 <= sinif < nc)
    one class       class 0 whatever its name (v0.1's is "Persona")
    names known     the one named "person" (any case)
    80 classes      class 0 (COCO's "person"; an ONNX file read by OpenCV has no names)
    otherwise       ModelError with siniflar (the names, or the number of classes)
    """
    if sinif is not None:
        if isinstance(sinif, bool) or not isinstance(sinif, int) or not 0 <= sinif < nc:
            raise ModelError(
                f"sınıf {sinif!r} yok: modelde {nc} sınıf var (0–{nc - 1})", adlar or nc
            )
        return sinif
    if nc == 1:
        return 0
    if adlar:
        for i, ad in enumerate(adlar):
            if ad.strip().lower() == "person":
                return i
    if nc == COCO_SINIF_SAYISI and not adlar:
        return 0
    raise ModelError(
        f"modelde {nc} sınıf var ve hangisinin insan olduğu bilinmiyor: tarifte ya da istekte "
        "'sinif' verilmeli",
        adlar or nc,
    )


def nms(xyxy: np.ndarray, skor: np.ndarray, esik: float = NMS_IOU) -> list[int]:
    """Greedy NMS (as torchvision's, which Ultralytics uses): the indices kept, most confident
    first; a box overlapping a kept one by IoU > esik is dropped."""
    sira = np.argsort(-skor, kind="stable")
    alan = np.maximum(0.0, xyxy[:, 2] - xyxy[:, 0]) * np.maximum(0.0, xyxy[:, 3] - xyxy[:, 1])
    tut: list[int] = []
    while sira.size:
        i = int(sira[0])
        tut.append(i)
        diger = sira[1:]
        iw = np.maximum(
            0.0, np.minimum(xyxy[i, 2], xyxy[diger, 2]) - np.maximum(xyxy[i, 0], xyxy[diger, 0])
        )
        ih = np.maximum(
            0.0, np.minimum(xyxy[i, 3], xyxy[diger, 3]) - np.maximum(xyxy[i, 1], xyxy[diger, 1])
        )
        kesisim = iw * ih
        birlesim = alan[i] + alan[diger] - kesisim
        iou = np.divide(kesisim, birlesim, out=np.zeros_like(kesisim), where=birlesim > 0)
        sira = diger[iou <= esik]
    return tut


def coz(
    cikti: np.ndarray,
    sinif: int,
    olcek: Olcek,
    guven: float = GUVEN_ALT,
    nms_iou: float = NMS_IOU,
) -> list[Kutu5]:
    """The person boxes of one network output (see the module docstring), most confident first,
    in pixels of the full frame. With many classes an anchor counts only if the person is its best
    class (as Ultralytics: one class per anchor)."""
    p = cikti_matrisi(cikti)
    nc = p.shape[1] - 4
    if not 0 <= sinif < nc:
        raise ModelError(f"sınıf {sinif} yok: modelde {nc} sınıf var")
    skor = p[:, 4 + sinif]
    tut = skor >= guven
    if nc > 1:
        tut &= np.argmax(p[:, 4:], axis=1) == sinif
    p, skor = p[tut].astype(np.float64), skor[tut].astype(np.float64)
    if not len(p):
        return []
    xyxy = np.stack(
        [
            p[:, 0] - p[:, 2] / 2,
            p[:, 1] - p[:, 3] / 2,
            p[:, 0] + p[:, 2] / 2,
            p[:, 1] + p[:, 3] / 2,
        ],
        axis=1,
    )
    kutular: list[Kutu5] = []
    for i in nms(xyxy, skor, nms_iou):
        u0, v0, u1, v1 = xyxy[i]
        u0 = min(max((u0 - olcek.sol) / olcek.r, 0.0), olcek.genislik)
        u1 = min(max((u1 - olcek.sol) / olcek.r, 0.0), olcek.genislik)
        v0 = min(max((v0 - olcek.ust) / olcek.r, 0.0), olcek.yukseklik)
        v1 = min(max((v1 - olcek.ust) / olcek.r, 0.0), olcek.yukseklik)
        g = float(skor[i])
        if u1 - u0 >= 1.0 and v1 - v0 >= 1.0 and math.isfinite(g):
            kutular.append((float(u0), float(v0), float(u1), float(v1), min(max(g, 0.0), 1.0)))
    return sorted(kutular, key=lambda k: -k[4])


def esikle(kutular: list[Kutu5], guven: float) -> list[Kutu5]:
    """The boxes at or above the threshold (the chain's side of the live threshold)."""
    return [k for k in kutular if k[4] >= guven]


def guven_denetle(deger: object) -> float:
    """A confidence threshold from a recipe or a request; ValueError (Turkish) outside 0.05–0.95."""
    if isinstance(deger, bool) or not isinstance(deger, (int, float)) or not math.isfinite(deger):
        raise ValueError(f"confidence eşiği bir sayı olmalı, verilen: {deger!r}")
    alt, ust = GUVEN_ARALIGI
    if not alt <= deger <= ust:
        raise ValueError(
            f"confidence eşiği {alt:g} ile {ust:g} arasında olmalı, verilen: {deger:g}"
        )
    return float(deger)
