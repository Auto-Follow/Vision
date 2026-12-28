"""The team's own block files (.py): loading them as modules, and trying them first in a process
of their own.

A block file has one function with a fixed name (spec requirement 3): algila(resim) for a detector,
sec(kutular, onceki) for a target selector, piksel_to_yon(u, v, kamera) for a pixel to direction
block. It runs with the rights of the user: only the team's files are loaded (no sandbox, tasarim
3.5).

Optional header lines (the open blocks, K12; spec §14), read without running the file (Python's own
parser, plain values only):

    YAZAN = "<who wrote it>"
    NE_YAPAR = "<what it does, a sentence or two>"
    AYARLAR = {"<name>": {"varsayilan": x, "en_az": a, "en_cok": b, "adim": s}, ...}

With AYARLAR the function is called with ayarlar=<the values now> (a dict); the interface shows
every setting as a slider and the setting channel changes it live.
"""

import ast
import importlib.util
import math
import multiprocessing as mp
import os
import queue
import time
import traceback
from pathlib import Path
from types import ModuleType
from typing import Any

import numpy as np

from vision.zincir.sozlesmeler import kutu_denetle, yon_denetle

ISLEVLER = {"algilayici": "algila", "hedef_secici": "sec", "pikselden_yon": "piksel_to_yon"}
BASLIK_ADLARI = ("YAZAN", "NE_YAPAR", "AYARLAR")
AYAR_ANAHTARLARI = ("varsayilan", "en_az", "en_cok", "adim")


def _ayar_tanimi(dosya: str, ad: Any, tanim: Any) -> dict[str, float]:
    """One entry of AYARLAR checked: numbers, en_az < en_cok, the default between them."""
    yer = f"{dosya}: AYARLAR[{ad!r}]"
    if not isinstance(ad, str) or not ad.isidentifier():
        raise ValueError(f"{yer}: ayarın adı bir Python adı olmalı (ör. 'esik')")
    if not isinstance(tanim, dict):
        raise ValueError(f"{yer}: {{'varsayilan': x, 'en_az': a, 'en_cok': b}} olmalı")
    for anahtar in tanim:
        if anahtar not in AYAR_ANAHTARLARI:
            raise ValueError(
                f"{yer}: {anahtar!r} bilinmiyor; izinli: {', '.join(AYAR_ANAHTARLARI)}"
            )
    for anahtar in AYAR_ANAHTARLARI[:3]:
        if anahtar not in tanim:
            raise ValueError(f"{yer}: {anahtar} eksik")
    for anahtar, deger in tanim.items():
        sayi_mi = isinstance(deger, (int, float)) and not isinstance(deger, bool)
        if not sayi_mi or not math.isfinite(deger):
            raise ValueError(f"{yer}: {anahtar} sayı olmalı, verilen: {deger!r}")
    if not tanim["en_az"] < tanim["en_cok"]:
        raise ValueError(f"{yer}: en_az en_cok'tan küçük olmalı")
    if not tanim["en_az"] <= tanim["varsayilan"] <= tanim["en_cok"]:
        raise ValueError(f"{yer}: varsayilan en_az ile en_cok arasında olmalı")
    adim = tanim.get("adim", round((tanim["en_cok"] - tanim["en_az"]) / 100, 6))
    if adim <= 0:
        raise ValueError(f"{yer}: adim 0'dan büyük olmalı")
    return {**tanim, "adim": adim}


def baslik_oku(dosya: str | Path) -> dict[str, Any]:
    """The header lines of a block file, read without running it: {"yazan", "ne_yapar",
    "ayarlar"} (None, None, {} when a line is not there). ValueError (Turkish) for a line that is
    not a plain value of the right kind. A file Python cannot parse gives an empty header: loading
    it then tells why."""
    yol = Path(dosya)
    bos: dict[str, Any] = {"yazan": None, "ne_yapar": None, "ayarlar": {}}
    try:
        agac = ast.parse(yol.read_text(encoding="utf-8"), filename=str(yol))
    except (OSError, UnicodeDecodeError, SyntaxError, ValueError):
        return bos
    degerler: dict[str, Any] = {}
    for dugum in agac.body:
        if isinstance(dugum, ast.Assign):
            hedefler, deger = dugum.targets, dugum.value
        elif isinstance(dugum, ast.AnnAssign) and dugum.value is not None:
            hedefler, deger = [dugum.target], dugum.value
        else:
            continue
        for hedef in hedefler:
            if isinstance(hedef, ast.Name) and hedef.id in BASLIK_ADLARI:
                try:
                    degerler[hedef.id] = ast.literal_eval(deger)
                except (ValueError, SyntaxError, TypeError):
                    raise ValueError(
                        f"{yol.name}: {hedef.id} düz bir değer olmalı "
                        "(dosya çalıştırılmadan okunur)"
                    ) from None
    baslik = dict(bos)
    for ad, anahtar in (("YAZAN", "yazan"), ("NE_YAPAR", "ne_yapar")):
        if ad in degerler:
            if not isinstance(degerler[ad], str):
                raise ValueError(f"{yol.name}: {ad} bir metin olmalı, verilen: {degerler[ad]!r}")
            baslik[anahtar] = degerler[ad]
    if "AYARLAR" in degerler:
        ayarlar = degerler["AYARLAR"]
        if not isinstance(ayarlar, dict):
            raise ValueError(
                f"{yol.name}: AYARLAR bir sözlük olmalı: "
                "{'ad': {'varsayilan': x, 'en_az': a, 'en_cok': b, 'adim': s}}"
            )
        baslik["ayarlar"] = {ad: _ayar_tanimi(yol.name, ad, t) for ad, t in ayarlar.items()}
    return baslik


def varsayilan_ayarlar(baslik: dict[str, Any] | None) -> dict[str, float]:
    """The values a block file starts with: the defaults of its AYARLAR."""
    return {ad: t["varsayilan"] for ad, t in (baslik or {}).get("ayarlar", {}).items()}


def ayarlari_kur(
    baslik: dict[str, Any] | None, verilen: dict[str, Any] | None, dosya: str | Path
) -> dict[str, float]:
    """The values a block file starts with: its AYARLAR defaults with the values a preset gives
    (spec §30). ValueError (Turkish) for a name the file's AYARLAR has not or a value out of its
    limits."""
    degerler = varsayilan_ayarlar(baslik)
    tanimlar = (baslik or {}).get("ayarlar", {})
    for ad, deger in (verilen or {}).items():
        if ad not in tanimlar:
            liste = ", ".join(tanimlar) or "yok"
            raise ValueError(f"{Path(dosya).name}: AYARLAR'da {ad!r} yok (ayarları: {liste})")
        tanim = tanimlar[ad]
        sayi_mi = isinstance(deger, (int, float)) and not isinstance(deger, bool)
        if not sayi_mi or not math.isfinite(deger):
            raise ValueError(f"{Path(dosya).name}: {ad} bir sayı olmalı, verilen: {deger!r}")
        if not tanim["en_az"] <= deger <= tanim["en_cok"]:
            raise ValueError(
                f"{Path(dosya).name}: {ad} {tanim['en_az']:g} ile {tanim['en_cok']:g} arasında "
                f"olmalı, verilen: {deger!r}"
            )
        degerler[ad] = deger
    return degerler


def ayarli_cagri(baslik: dict[str, Any] | None, ayarlar: dict[str, float]) -> dict[str, Any]:
    """The keyword arguments of a call of a block file's function: ayarlar= only with AYARLAR."""
    return {"ayarlar": dict(ayarlar)} if baslik and baslik["ayarlar"] else {}


class BlokError(RuntimeError):
    """An error of a block in another process: its words are ready (hata_metni gave them there)."""


def hata_metni(hata: BaseException, dosya: str | Path | None = None) -> str:
    """An exception in words. When it went through the user's block file, that file's name and line
    come first (a status packet carries only the first 200 characters of a reason)."""
    if isinstance(hata, BlokError):
        return str(hata)
    metin = f"{type(hata).__name__}: {hata}"
    if dosya is None:
        return metin
    yol = os.path.abspath(dosya)  # what an imported file's code calls itself
    if isinstance(hata, SyntaxError) and hata.filename == yol:  # not run yet: no traceback line
        satir, metin = hata.lineno, f"{type(hata).__name__}: {hata.msg}"
    else:
        gecilen = [
            no for f, no in traceback.walk_tb(hata.__traceback__) if f.f_code.co_filename == yol
        ]
        satir = gecilen[-1] if gecilen else None
    return metin if satir is None else f"{Path(yol).name} satır {satir}: {metin}"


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


def _dene_cocuk(
    tur: str, dosya: str, kamera: dict[str, float], kuyruk: Any, ayarlar: dict | None = None
) -> None:
    """In the child process: load the file, find its function, call it on the trial input (with
    the AYARLAR values a preset gives, else the defaults), check the answer with the chain's own
    checks."""
    try:
        baslik = baslik_oku(dosya)  # a broken header line is refused before the file runs
        ek = ayarli_cagri(baslik, ayarlari_kur(baslik, ayarlar, dosya))
        islev = islev_al(dosya, tur)
        g, y = int(kamera["genislik"]), int(kamera["yukseklik"])
        if tur == "pikselden_yon":
            pikseller = ((kamera["cx"], kamera["cy"]), (0.0, 0.0), (g - 1.0, y - 1.0))
            cikti: Any = [yon_denetle(islev(u, v, dict(kamera), **ek)) for u, v in pikseller]
        elif tur == "hedef_secici":
            secilen = islev(list(DENEME_KUTULARI), None, **ek)
            if secilen is not None and tuple(float(x) for x in secilen) not in DENEME_KUTULARI:
                raise ValueError(
                    f"sec() verilen kutulardan birini ya da None döndürmeli, verilen: {secilen!r}"
                )
            cikti = secilen
        else:
            gri = np.full((y, g, 3), 114, np.uint8)
            gri.flags.writeable = False
            cikti = [kutu_denetle(k, g, y).demet() for k in islev(gri, **ek)]
        kuyruk.put(("HAZIR", repr(cikti)[:120]))
    except BaseException as hata:  # every failure of a user file is reported; none ends the caller
        kuyruk.put(("HATA", hata_metni(hata, dosya)))


def dene(
    tur: str,
    dosya: str | Path,
    kamera: dict[str, float],
    sure_s: float = 10.0,
    ayarlar: dict[str, Any] | None = None,
) -> tuple[str, str, float]:
    """Tries a block file in a separate process within sure_s: ("HAZIR" | "HATA", reason, seconds).
    A file that hangs, kills its process or answers wrongly never stops the caller (the prototype: a
    broken file in 0.04 s, an endless loop closed after its time)."""
    baglam = mp.get_context("spawn")
    kuyruk = baglam.Queue()
    surec = baglam.Process(
        target=_dene_cocuk, args=(tur, str(dosya), dict(kamera), kuyruk, dict(ayarlar or {}))
    )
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
                neden = f"{sure_s:g} sn içinde bitmedi (takıldı); süreç kapatıldı"
                return "HATA", neden, time.monotonic() - t0
    finally:
        if surec.is_alive():
            surec.terminate()
            surec.join(1.0)
        if surec.is_alive():
            surec.kill()
        surec.join(1.0)
        kuyruk.close()
