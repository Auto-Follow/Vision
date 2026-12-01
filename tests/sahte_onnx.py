"""A tiny fake detection model for the tests (m08): an ONNX file written byte by byte, without the
onnx package and without any trained weights (rule 9: no model weights in the repository).

The network takes images (1, 3, H, W) and gives back a constant (1, 4 + nc, N): the anchors given
(box middle, width, height [network px] and the class scores), whatever the picture. The input is
used (its mean times 0 is added) so that OpenCV keeps it. Ultralytics' metadata (task, imgsz,
names) is written too, as its exporter does.
"""

import struct
from pathlib import Path

import numpy as np


def _varint(n: int) -> bytes:
    cikti = bytearray()
    while True:
        b = n & 0x7F
        n >>= 7
        if n:
            cikti.append(b | 0x80)
        else:
            cikti.append(b)
            return bytes(cikti)


def _anahtar(alan: int, tur: int) -> bytes:
    return _varint(alan << 3 | tur)


def _sayi(alan: int, n: int) -> bytes:
    return _anahtar(alan, 0) + _varint(n)


def _bayt(alan: int, veri: bytes | str) -> bytes:
    if isinstance(veri, str):
        veri = veri.encode()
    return _anahtar(alan, 2) + _varint(len(veri)) + veri


def _tensor(ad: str, dizi: np.ndarray) -> bytes:
    dizi = np.ascontiguousarray(dizi, np.float32)
    boyutlar = b"".join(_sayi(1, d) for d in dizi.shape)
    return boyutlar + _sayi(2, 1) + _bayt(8, ad) + _bayt(9, dizi.tobytes())


def _deger_bilgisi(ad: str, sekil: tuple[int, ...]) -> bytes:
    boyutlar = b"".join(_bayt(1, _sayi(1, d)) for d in sekil)
    tensor_turu = _sayi(1, 1) + _bayt(2, boyutlar)
    return _bayt(1, ad) + _bayt(2, _bayt(1, tensor_turu))


def _dugum(tur: str, girisler: list[str], cikis: str, nitelikler: bytes = b"") -> bytes:
    return (
        b"".join(_bayt(1, g) for g in girisler)
        + _bayt(2, cikis)
        + _bayt(3, f"{tur}_{cikis}")
        + _bayt(4, tur)
        + nitelikler
    )


def sahte_model(
    yol: Path,
    capalar: list[list[float]],
    giris: tuple[int, int] = (384, 640),
    adlar: list[str] | None = None,
    gorev: str = "detect",
    ust_bilgi: bool = True,
) -> Path:
    """Writes the fake model: capalar = one [x, y, w, h, score_0, ..., score_nc-1] per anchor."""
    cikti = np.asarray(capalar, np.float32).T[None]  # (1, 4 + nc, N)
    nc = cikti.shape[1] - 4
    adlar = adlar if adlar is not None else [f"sinif{i}" for i in range(nc)]
    eksenler = _bayt(5, _bayt(1, "axes") + _sayi(20, 7) + b"".join(_sayi(8, a) for a in (1, 2, 3)))
    eksenler += _bayt(5, _bayt(1, "keepdims") + _sayi(20, 2) + _sayi(3, 0))
    graf = (
        _bayt(1, _dugum("ReduceMean", ["images"], "ortalama", eksenler))
        + _bayt(1, _dugum("Mul", ["ortalama", "sifir"], "hic"))
        + _bayt(1, _dugum("Add", ["sabit", "hic"], "output0"))
        + _bayt(2, "sahte")
        + _bayt(5, _tensor("sifir", np.zeros((1,), np.float32)))
        + _bayt(5, _tensor("sabit", cikti))
        + _bayt(11, _deger_bilgisi("images", (1, 3, *giris)))
        + _bayt(12, _deger_bilgisi("output0", tuple(cikti.shape)))
    )
    model = _sayi(1, 8) + _bayt(2, "vision-test") + _bayt(8, _bayt(1, "") + _sayi(2, 17))
    model += _bayt(7, graf)
    if ust_bilgi:
        bilgi = {
            "task": gorev,
            "imgsz": f"[{giris[0]}, {giris[1]}]",
            "names": repr(dict(enumerate(adlar))),
        }
        for k, v in bilgi.items():
            model += _bayt(14, _bayt(1, k) + _bayt(2, v))
    yol.write_bytes(model)
    return yol


def float_baytlari(*x: float) -> bytes:
    return struct.pack(f"<{len(x)}f", *x)
