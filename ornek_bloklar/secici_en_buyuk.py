"""Example block file (target selector): always the biggest box, no lock.

The contract (spec m12, requirement 3): sec(kutular, onceki) -> one of kutular or None;
a box is the 5-tuple (u0, v0, u1, v1, guven) [px, full picture, u right, v down; 0..1].
Try it on a running chain: vision_ayar secici ornek_bloklar/secici_en_buyuk.py
"""


def sec(kutular: list, onceki: tuple | None) -> tuple | None:
    """The box with the largest area, or None when there is none."""
    return max(kutular, key=lambda k: (k[2] - k[0]) * (k[3] - k[1]), default=None)
