"""The team's own block files (.py): loading them as modules.

A block file has one function with a fixed name (spec requirement 3): algila(resim) for a detector,
sec(kutular, onceki) for a target selector, piksel_to_yon(u, v, kamera) for a pixel to direction
block. It runs with the rights of the user: only the team's files are loaded (no sandbox, tasarim
3.5).
"""

import importlib.util
from pathlib import Path
from types import ModuleType

ISLEVLER = {"algilayici": "algila", "hedef_secici": "sec", "pikselden_yon": "piksel_to_yon"}


def yukle(dosya: str | Path) -> ModuleType:
    """Imports a .py file as a module of its own (not added to sys.modules). Raises ImportError
    (Turkish message) when the file cannot be opened as Python, and whatever the file raises."""
    yol = Path(dosya)
    if yol.suffix != ".py" or not yol.is_file():
        raise ImportError(f"{yol} bir .py dosyası değil ya da yok")
    spec = importlib.util.spec_from_file_location(f"vision_blok_{yol.stem}", yol)
    if spec is None or spec.loader is None:
        raise ImportError(f"{yol} bir Python dosyası olarak açılamadı")
    modul = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(modul)
    return modul


def islev_al(dosya: str | Path, tur: str) -> object:
    """The function a block file of kind tur must have; ImportError (Turkish) if it is not there."""
    ad = ISLEVLER[tur]
    islev = getattr(yukle(dosya), ad, None)
    if not callable(islev):
        raise ImportError(f"{Path(dosya).name} dosyasında {ad}(...) işlevi yok")
    return islev
