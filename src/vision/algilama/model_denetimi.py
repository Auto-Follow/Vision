"""The check a model file goes through before the chain takes it ("Model yükle", spec requirement
4), in this order:

    1 the extension and the profile's rule        here, at once
    2 a .pt is a zip (PyTorch's format)            here, at once; and Ultralytics must be there (H8)
      an .onnx is a protocol buffer with a graph   here, at once (onnx_bilgisi)
    3 loaded in a new detector process (safe load) algilayici_sureci.SurecAlgilayici, in a thread
    4 its task is detection                        in that process
    5 the class rule                               in that process (yolo_cikti.sinif_sec)
    6 a trial inference on a grey frame            in that process, within baslama_s (20 s)
    7 taken at a frame boundary; the old process closes   dongu.Zincir

A file that fails any step is refused with its Turkish reason and the old model goes on: the chain
is never left without its model. The same check runs at the start for the recipe's model (the
chain then ends with exit code 2).
"""

from collections.abc import Sequence
from pathlib import Path

from vision.algilama import ModelError
from vision.algilama.onnx_bilgisi import onnx_bilgisi
from vision.algilama.ultralytics_pt import PAKET_YOK, paket_var

UZANTI_TURLERI = {".onnx": "opencv_onnx", ".pt": "ultralytics_pt"}
# profile, extension -> the reason of the refusal (spec requirement 6)
RETLER = {
    ("sim", ".hef"): "Hailo modeli yalnız Pi'de çalışır; aynı modelin .onnx ya da .pt'sini seçin",
    ("pi", ".pt"): ".pt Pi'de çalışmaz: önce .hef'e çevrilmeli (m07)",
    ("pi", ".hef"): "Hailo bloğu henüz yok: m07 / m23",
}
ZIP_IMZASI = b"PK\x03\x04"


def tur_bul(yol: str | Path, profil: str, izinli: Sequence[str] | None = None) -> str:
    """Step 1: the detector kind of a model file in a profile; ModelError (Turkish) otherwise."""
    uzanti = Path(yol).suffix.lower()
    if (profil, uzanti) in RETLER:
        raise ModelError(RETLER[(profil, uzanti)])
    tur = UZANTI_TURLERI.get(uzanti)
    izinli_turler = [t for t in UZANTI_TURLERI.values() if izinli is None or t in izinli]
    if tur is None or tur not in izinli_turler:
        uzantilar = [u for u, t in UZANTI_TURLERI.items() if t in izinli_turler]
        if not uzantilar:
            raise ModelError(f"'{profil}' profilinde model algılayıcısı yok")
        raise ModelError(f"model dosyası {' ya da '.join(uzantilar)} olmalı")
    return tur


def on_denetim(yol: str | Path, profil: str, izinli: Sequence[str] | None = None) -> str:
    """Steps 1 and 2 (no process is started): the kind of the file, or ModelError."""
    tur = tur_bul(yol, profil, izinli)
    dosya = Path(yol)
    if not dosya.is_file():
        raise ModelError(f"{yol} dosyası yok")
    if tur == "ultralytics_pt":
        with dosya.open("rb") as f:
            if f.read(4) != ZIP_IMZASI:
                raise ModelError(
                    f"{dosya.name} PyTorch'un .pt biçiminde (zip) değil: bozuk ya da başka "
                    "bir dosya"
                )
        if not paket_var():
            raise ModelError(PAKET_YOK)
    else:
        onnx_bilgisi(dosya)
    return tur
