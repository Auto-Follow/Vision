"""Stand-in for the chain's block file reader (Vision m12 §29) in the interface's tests (spec 14e).

The card is the file's first line, "# YAZAN NE_YAPAR AYAR en_az en_cok"; a file whose name has
"yavas" takes 1.5 s to read.
"""

import pathlib
import time


def baslik_oku(yol: str) -> dict:
    """{yazan, ne_yapar, ayarlar} of the stand-in's one-line header."""
    if "yavas" in yol:
        time.sleep(1.5)
    words = pathlib.Path(yol).read_text(encoding="utf-8").split()[1:6]
    yazan, ne_yapar, ayar, en_az, en_cok = words
    limits = {
        "varsayilan": float(en_az),
        "en_az": float(en_az),
        "en_cok": float(en_cok),
        "adim": 0.5,
    }
    return {"yazan": yazan, "ne_yapar": ne_yapar, "ayarlar": {ayar: limits}}
