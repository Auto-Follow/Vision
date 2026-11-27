"""The contracts between the blocks of the Vision chain: the frame, the box, the three kinds of
blocks and the checks every value given back by a block goes through.

Axes and units (assumption; to be updated when m03/m05 are written):
- pixel: continuous coordinates at full resolution [px], u from the left edge to the right, v from
  the top edge down (the simulation's camera_info and m10's sitl.yaml use cx = W/2, cy = H/2; the
  half pixel to m10's "integer = pixel centre" rule is neglected as in the m10 spec);
- direction: PX4 body FRD (forward, right, down), length 1, the tilt of the camera inside it, the
  tilt of the drone not;
- times [s] on the clock of the frame source (the simulation's clock in the simulation).

The team's own block files speak in plain Python values (a box is the 5-tuple
(u0, v0, u1, v1, guven)); the chain checks and wraps them.
"""

import hashlib
import math
from collections.abc import Sequence
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Protocol, runtime_checkable

import numpy as np

YON_TOLERANSI = (
    1e-3  # |n - 1| allowed for a direction before it is normalized (spec, requirement 3)
)


@dataclass(frozen=True)
class Kare:
    """One frame of the camera.

    resim: H x W x 3, uint8, RGB, read-only; None when the detector needs no pixels (the perfect
    box: the picture is not even decoded). t_cekim [s]: when the frame was taken, on the source's
    clock. kare_no: increasing number given by the source. atlanan: frames dropped before this one
    (only the newest frame is handed on). genislik, yukseklik [px]: the size of the full picture.
    t_duvar_gelis [s]: time.monotonic() when the frame reached the chain.
    """

    t_cekim: float
    kare_no: int
    genislik: int
    yukseklik: int
    resim: np.ndarray | None = field(default=None, compare=False, repr=False)
    atlanan: int = 0
    t_duvar_gelis: float = 0.0


@dataclass(frozen=True)
class Kutu:
    """A person box: pixel edges at full resolution (see the module docstring), confidence 0..1."""

    u0: float
    v0: float
    u1: float
    v1: float
    guven: float

    @property
    def orta(self) -> tuple[float, float]:
        """The middle of the box (u, v) [px]: the point the direction is worked out for."""
        return (self.u0 + self.u1) / 2.0, (self.v0 + self.v1) / 2.0

    @property
    def kosegen(self) -> float:
        """The diagonal of the box [px]."""
        return math.hypot(self.u1 - self.u0, self.v1 - self.v0)

    def demet(self) -> tuple[float, float, float, float, float]:
        """The box as plain numbers (u0, v0, u1, v1, guven): what the team's block files use."""
        return (self.u0, self.v0, self.u1, self.v1, self.guven)


Yon = tuple[float, float, float]  # body FRD unit direction (x forward, y right, z down)


@runtime_checkable
class Algilayici(Protocol):
    """A detector block: the person boxes of a frame, most confident first."""

    ad: str  # "<file>@<first 12 of its sha256>" or the name of a built-in block
    kare_gerekli: bool  # False: the frame's pixels are not needed (they are then not decoded)

    def algila(self, kare: Kare) -> list[Kutu]:
        """The boxes of the frame; raises an exception for a failed frame."""
        ...


@runtime_checkable
class HedefSecici(Protocol):
    """A target selector block: the box to follow in this frame, or None (no target in it)."""

    ad: str

    def sec(self, kutular: list[Kutu], onceki: Kutu | None) -> Kutu | None:
        """One of kutular or None; onceki: the box selected in the frame before (None at first)."""
        ...


@runtime_checkable
class PikseldenYon(Protocol):
    """A pixel to direction block: the body FRD unit direction to the middle of a box."""

    ad: str

    def yon(self, kutu: Kutu) -> Yon | None:
        """The direction, or None when there is no solution (the frame then says nothing)."""
        ...


def _sayi(deger: Any, ad: str) -> float:
    """A real number (not a bool, not a text) as float; ValueError naming the value otherwise."""
    if isinstance(deger, (bool, str, bytes)):
        raise ValueError(f"{ad} sayı olmalı, verilen: {deger!r}")
    try:
        return float(deger)
    except (TypeError, ValueError):
        raise ValueError(f"{ad} sayı olmalı, verilen: {deger!r}") from None


def kutu_denetle(deger: Any, genislik: int, yukseklik: int) -> Kutu:
    """A box given back by a block, checked (spec requirement 3): five finite numbers, 0 <= u0,
    u1 - u0 >= 1, u1 <= W (the same for v), confidence 0..1. A Kutu is checked the same way.

    Raises ValueError with the reason (in Turkish: it is shown to the user).
    """
    if isinstance(deger, Kutu):
        deger = deger.demet()
    if not isinstance(deger, (Sequence, np.ndarray)) or isinstance(deger, (str, bytes)):
        raise ValueError(f"kutu (u0, v0, u1, v1, confidence) olmalı, verilen: {deger!r}")
    if len(deger) != 5:
        raise ValueError(f"kutu 5 sayı olmalı (u0, v0, u1, v1, confidence), verilen: {deger!r}")
    u0, v0, u1, v1, guven = (_sayi(x, "kutunun her değeri") for x in deger)
    if not all(math.isfinite(x) for x in (u0, v0, u1, v1, guven)):
        raise ValueError(f"kutuda sonlu olmayan sayı var: {deger!r}")
    if not (0.0 <= u0 and u1 - u0 >= 1.0 and u1 <= genislik):
        raise ValueError(
            f"kutu yatayda resmin dışında ya da 1 px'ten dar (G = {genislik}): {deger!r}"
        )
    if not (0.0 <= v0 and v1 - v0 >= 1.0 and v1 <= yukseklik):
        raise ValueError(
            f"kutu dikeyde resmin dışında ya da 1 px'ten kısa (Y = {yukseklik}): {deger!r}"
        )
    if not 0.0 <= guven <= 1.0:
        raise ValueError(f"kutunun confidence'ı 0 ile 1 arasında olmalı: {deger!r}")
    return Kutu(u0, v0, u1, v1, guven)


def yon_denetle(deger: Any) -> Yon:
    """A direction given back by a block, checked: three finite numbers of length 1 within
    YON_TOLERANSI, then normalized. Raises ValueError with the reason."""
    if not isinstance(deger, (Sequence, np.ndarray)) or isinstance(deger, (str, bytes)):
        raise ValueError(f"yön (x, y, z) olmalı, verilen: {deger!r}")
    if len(deger) != 3:
        raise ValueError(f"yön 3 sayı olmalı (x, y, z), verilen: {deger!r}")
    x, y, z = (_sayi(c, "yönün her değeri") for c in deger)
    n = math.sqrt(x * x + y * y + z * z)
    if not (math.isfinite(n) and abs(n - 1.0) < YON_TOLERANSI):
        raise ValueError(f"yön sonlu ve uzunluğu 1 olmalı, verilen: {deger!r}")
    return x / n, y / n, z / n


def aci_deg(a: Yon, b: Yon) -> float:
    """The angle between two unit directions [deg] (atan2 form: exact also for tiny angles)."""
    capraz = (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
    nokta = a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
    return math.degrees(math.atan2(math.hypot(*capraz), nokta))


def sha256_dosya(dosya: str | Path) -> str:
    """The sha256 of a file (hex)."""
    ozet = hashlib.sha256()
    with Path(dosya).open("rb") as f:
        for parca in iter(lambda: f.read(1 << 20), b""):
            ozet.update(parca)
    return ozet.hexdigest()


def blok_adi(dosya: str | Path) -> str:
    """The name of a block or model file in records and status: "<file>@<first 12 of sha256>"."""
    return f"{Path(dosya).name}@{sha256_dosya(dosya)[:12]}"
