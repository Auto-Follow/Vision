"""The team's own block files (.py): loading them as modules, and trying them first in a process
of their own.

A block file has one function with a fixed name (spec requirement 3): algila(resim) for a detector,
sec(kutular, onceki) for a target selector, piksel_to_yon(u, v, kamera) for a pixel to direction
block. It runs with the rights of the user: only the team's files are loaded (no sandbox, tasarim
3.5).
"""

import importlib.util
import multiprocessing as mp
import queue
import time
from pathlib import Path
from types import ModuleType
from typing import Any

import numpy as np

from vision.zincir.sozlesmeler import kutu_denetle, yon_denetle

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


# --- The check in a separate process (spec requirement 9; visuals/02-blok-takma-akisi.png) ----

DENEME_KUTULARI = [(100.0, 100.0, 200.0, 400.0, 0.9), (1000.0, 500.0, 1100.0, 800.0, 0.5)]


def _dene_cocuk(tur: str, dosya: str, kamera: dict[str, float], kuyruk: Any) -> None:
    """In the child process: load the file, find its function, call it on the trial input, check
    the answer with the chain's own checks."""
    try:
        islev = islev_al(dosya, tur)
        g, y = int(kamera["genislik"]), int(kamera["yukseklik"])
        if tur == "pikselden_yon":
            pikseller = ((kamera["cx"], kamera["cy"]), (0.0, 0.0), (g - 1.0, y - 1.0))
            cikti: Any = [yon_denetle(islev(u, v, dict(kamera))) for u, v in pikseller]
        elif tur == "hedef_secici":
            secilen = islev(list(DENEME_KUTULARI), None)
            if secilen is not None and tuple(float(x) for x in secilen) not in DENEME_KUTULARI:
                raise ValueError(
                    f"sec() verilen kutulardan birini ya da None döndürmeli, verilen: {secilen!r}"
                )
            cikti = secilen
        else:
            gri = np.full((y, g, 3), 114, np.uint8)
            gri.flags.writeable = False
            cikti = [kutu_denetle(k, g, y).demet() for k in islev(gri)]
        kuyruk.put(("HAZIR", repr(cikti)[:120]))
    except BaseException as hata:  # every failure of a user file is reported; none ends the caller
        kuyruk.put(("HATA", f"{type(hata).__name__}: {hata}"))


def dene(
    tur: str, dosya: str | Path, kamera: dict[str, float], sure_s: float = 10.0
) -> tuple[str, str, float]:
    """Tries a block file in a separate process within sure_s: ("HAZIR" | "HATA", reason, seconds).
    A file that hangs, kills its process or answers wrongly never stops the caller (p1: a broken
    file in 0.04 s, an endless loop closed after its time)."""
    baglam = mp.get_context("spawn")
    kuyruk = baglam.Queue()
    surec = baglam.Process(target=_dene_cocuk, args=(tur, str(dosya), dict(kamera), kuyruk))
    surec.daemon = True
    t0 = time.monotonic()
    surec.start()
    try:
        while True:
            try:
                durum, neden = kuyruk.get(timeout=0.05)
                return durum, neden, time.monotonic() - t0
            except queue.Empty:
                pass
            if not surec.is_alive():
                try:  # the answer may have been put just before the process ended
                    durum, neden = kuyruk.get(timeout=0.2)
                    return durum, neden, time.monotonic() - t0
                except queue.Empty:
                    neden = f"süreç çöktü (çıkış kodu {surec.exitcode})"
                    return "HATA", neden, time.monotonic() - t0
            if time.monotonic() - t0 > sure_s:
                neden = f"{sure_s:g} s içinde bitmedi (takıldı); süreç kapatıldı"
                return "HATA", neden, time.monotonic() - t0
    finally:
        if surec.is_alive():
            surec.terminate()
            surec.join(1.0)
        if surec.is_alive():
            surec.kill()
        surec.join(1.0)
        kuyruk.close()
