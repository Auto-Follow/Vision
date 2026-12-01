"""What an ONNX file says about itself, read without the onnx package (OpenCV does not read it):
the top-level fields of the ModelProto are walked (the big graph is skipped, not read) and the
metadata_props (field 14) are returned. Ultralytics' exporter writes there, among others,
task ("detect"), names ("{0: 'person', ...}") and imgsz ("[384, 640]").

A file that is not a protocol buffer at all (random bytes, a text) is a ModelError: the first step
of the check of "Model yükle" for an .onnx file.
"""

import ast
from pathlib import Path
from typing import BinaryIO

from vision.algilama import ModelError

METADATA_ALANI = 14  # ModelProto.metadata_props
GRAF_ALANI = 7  # ModelProto.graph


def _varint(f: BinaryIO) -> int | None:
    """One base-128 varint; None at the end of the file (before its first byte)."""
    sonuc, kayma = 0, 0
    while True:
        b = f.read(1)
        if not b:
            if kayma == 0:
                return None
            raise ValueError("dosya bir sayının ortasında bitti")
        sonuc |= (b[0] & 0x7F) << kayma
        if not b[0] & 0x80:
            return sonuc
        kayma += 7
        if kayma > 63:
            raise ValueError("sayı çok uzun")


def _alanlar(veri: bytes) -> dict[int, bytes]:
    """The length-delimited fields of a small message (a StringStringEntryProto)."""
    import io

    f = io.BytesIO(veri)
    alanlar: dict[int, bytes] = {}
    while (etiket := _varint(f)) is not None:
        alan, tur = etiket >> 3, etiket & 7
        if tur == 2:
            uzunluk = _varint(f) or 0
            alanlar[alan] = f.read(uzunluk)
        elif tur == 0:
            _varint(f)
        else:
            raise ValueError(f"beklenmeyen alan türü {tur}")
    return alanlar


def onnx_bilgisi(dosya: str | Path) -> dict[str, str]:
    """The metadata of an ONNX file (key -> text); {} for an ONNX file without any. Raises
    ModelError when the file is not an ONNX model (no graph, or not a protocol buffer)."""
    yol = Path(dosya)
    boyut = yol.stat().st_size
    bilgi: dict[str, str] = {}
    graf = False
    try:
        with yol.open("rb") as f:
            while (etiket := _varint(f)) is not None:
                alan, tur = etiket >> 3, etiket & 7
                if alan == 0:
                    raise ValueError("alan numarası 0")
                if tur == 0:
                    _varint(f)
                elif tur == 1:
                    f.seek(8, 1)
                elif tur == 5:
                    f.seek(4, 1)
                elif tur == 2:
                    uzunluk = _varint(f)
                    if uzunluk is None or f.tell() + uzunluk > boyut:
                        raise ValueError("alan dosyadan uzun")
                    if alan == METADATA_ALANI:
                        giris = _alanlar(f.read(uzunluk))
                        anahtar = giris.get(1, b"").decode("utf-8", "replace")
                        bilgi[anahtar] = giris.get(2, b"").decode("utf-8", "replace")
                    else:
                        graf |= alan == GRAF_ALANI
                        f.seek(uzunluk, 1)
                else:
                    raise ValueError(f"beklenmeyen alan türü {tur}")
                if f.tell() > boyut:
                    raise ValueError("dosya beklenenden kısa")
    except (ValueError, UnicodeDecodeError) as hata:
        raise ModelError(f"{yol.name} geçerli bir ONNX dosyası değil ({hata})") from None
    if not graf:
        raise ModelError(f"{yol.name} geçerli bir ONNX dosyası değil (içinde ağ yok)")
    return bilgi


def sinif_adlari(bilgi: dict[str, str]) -> list[str] | None:
    """The class names of the metadata ("{0: 'person', 1: 'car'}"), in order; None without."""
    metin = bilgi.get("names")
    if not metin:
        return None
    try:
        adlar = ast.literal_eval(metin)
    except (ValueError, SyntaxError):
        return None
    if isinstance(adlar, dict) and all(isinstance(k, int) for k in adlar):
        return [str(adlar[k]) for k in sorted(adlar)]
    if isinstance(adlar, list):
        return [str(a) for a in adlar]
    return None


def giris_boyutu(bilgi: dict[str, str]) -> tuple[int, int] | None:
    """The input size of the metadata ("[384, 640]": height, width); None without."""
    try:
        boyut = ast.literal_eval(bilgi.get("imgsz", ""))
    except (ValueError, SyntaxError):
        return None
    if (
        isinstance(boyut, (list, tuple))
        and len(boyut) == 2
        and all(isinstance(x, int) and x > 0 for x in boyut)
    ):
        return int(boyut[0]), int(boyut[1])
    return None
