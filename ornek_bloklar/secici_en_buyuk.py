"""Example block file (target selector): the biggest box whose confidence is at least en_az_guven
(0: always the biggest box), no lock.

The contract (spec m12, requirement 3): sec(kutular, onceki) -> one of kutular or None;
a box is the 5-tuple (u0, v0, u1, v1, confidence) [px, full picture, u right, v down; 0..1].
The header lines (spec m12, §14) are read without running the file; with AYARLAR the chain calls
sec(kutular, onceki, ayarlar={"en_az_guven": ...}) and the setting changes live.
Try it on a running chain: vision_ayar secici ornek_bloklar/secici_en_buyuk.py
"""

YAZAN = "Ahmet Kazal (m12 örneği)"
NE_YAPAR = (
    "Kutulardan alanı en büyük olanı seçer; confidence'ı en_az_guven'den düşük kutulara bakmaz. "
    "Kilitlenmez: her karede yeniden seçer."
)
AYARLAR = {"en_az_guven": {"varsayilan": 0.0, "en_az": 0.0, "en_cok": 1.0, "adim": 0.05}}


def sec(kutular: list, onceki: tuple | None, ayarlar: dict) -> tuple | None:
    """The box with the largest area among those confident enough, or None when there is none."""
    uygun = [k for k in kutular if k[4] >= ayarlar["en_az_guven"]]
    return max(uygun, key=lambda k: (k[2] - k[0]) * (k[3] - k[1]), default=None)
