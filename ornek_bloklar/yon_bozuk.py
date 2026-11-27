"""Example block file that is broken on purpose: it gives NaN. The check in a separate process
refuses it and the block in use goes on.
Try it on a running chain: vision_ayar yon ornek_bloklar/yon_bozuk.py
"""


def piksel_to_yon(u: float, v: float, kamera: dict) -> tuple[float, float, float]:
    """Always NaN."""
    return float("nan"), 0.0, 0.0
