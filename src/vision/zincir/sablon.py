"""The templates of new blocks (the open blocks design, tasarim 4.8 and its picture r8; m12 spec
§27-§28): one short working block file for every slot a user's file can go into, in
ornek_bloklar/sablonlar/<slot>.py, and the copy of one into the user's own block folder
(~/auto_follow_bloklar/, K12 A4: outside the repository).

A copy never overwrites a file: without a name the first free one of <word>_benim.py, _2, _3 ...;
with a name that is taken a refusal that proposes a free one. The copy is written in "create only"
mode, so two requests at the same time cannot overwrite each other either. The setting channel's
"template" request and "vision_ayar sablon" (without a chain) both call sablon_kopyala.
"""

import os
import re
import unicodedata
from pathlib import Path
from typing import Any

from vision.zincir.blok_dosyasi import ISLEVLER, baslik_oku
from vision.zincir.tarif import depo_koku

BLOK_KLASORU = "~/auto_follow_bloklar"  # the user's own block files (K12 A4); "~" at call time
# slot -> the word of vision_ayar for it (also the start of the copy's name: r8's yon_benim.py)
SOZCUKLER = {"algilayici": "algilayici", "hedef_secici": "secici", "pikselden_yon": "yon"}
AD_DESENI = re.compile(r"[A-Za-z0-9_]{1,60}")
_TURKCE = str.maketrans("çğıöşüÇĞİÖŞÜ", "cgiosuCGIOSU")


class SablonError(ValueError):
    """A template that cannot be copied; Turkish message; oneri: a free name to propose or None."""

    def __init__(self, mesaj: str, oneri: str | None = None) -> None:
        super().__init__(mesaj)
        self.oneri = oneri


def sablon_yolu(yuva: str) -> Path:
    """The template of a slot in the repository (ornek_bloklar/sablonlar/<slot>.py)."""
    if yuva not in ISLEVLER:
        raise SablonError(
            f"şablon yalnız şu slotlar için var: {', '.join(ISLEVLER)} (verilen: {yuva!r})"
        )
    return depo_koku() / "ornek_bloklar" / "sablonlar" / f"{yuva}.py"


def blok_klasoru() -> Path:
    """~/auto_follow_bloklar/ ("~" expanded now: the tests give a HOME of their own)."""
    return Path(os.path.expanduser(BLOK_KLASORU))


def kisa_yol(yol: str | Path) -> str:
    """A path for a Turkish message: the home folder written as "~"."""
    ev = os.path.expanduser("~")
    metin = str(yol)
    return "~" + metin[len(ev) :] if metin == ev or metin.startswith(ev + os.sep) else metin


def duz_ad(ad: str) -> str:
    """A name with plain letters only (Turkish letters to Latin ones, anything else to "_")."""
    metin = unicodedata.normalize("NFC", ad.strip()).translate(_TURKCE)
    return re.sub(r"[^A-Za-z0-9_]+", "_", metin).strip("_") or "benim"


def _bos_ad(klasor: Path, gov: str) -> str:
    """The first free name gov, gov_2, gov_3 ... in klasor."""
    no = 1
    while (klasor / f"{gov if no == 1 else f'{gov}_{no}'}.py").exists():
        no += 1
    return gov if no == 1 else f"{gov}_{no}"


def sablon_kopyala(
    yuva: str, ad: str | None = None, klasor: str | Path | None = None
) -> dict[str, Any]:
    """Copies the template of a slot into the user's block folder (made if missing): {"yol" (the
    copy, absolute), "yuva", "ad" (its stem), "yeni_ad" (the default name was taken, another was
    chosen), "kart" (its header lines, read without running it)}. Raises SablonError (Turkish,
    with a free name to propose when the name given is taken); never overwrites a file."""
    kaynak = sablon_yolu(yuva)
    hedef_klasor = Path(klasor) if klasor is not None else blok_klasoru()
    varsayilan = f"{SOZCUKLER[yuva]}_benim"
    if ad is None or ad == "":
        gov = _bos_ad(hedef_klasor, varsayilan)
        yeni_ad = gov != varsayilan
    else:
        gov = ad[:-3] if ad.endswith(".py") else ad
        if not AD_DESENI.fullmatch(gov):
            raise SablonError(
                f"ad yalnız harf, rakam ve _ olabilir (1–60 harf, Türkçe harf yok): {ad!r}",
                _bos_ad(hedef_klasor, duz_ad(gov)[:60]),
            )
        yeni_ad = False
    hedef = hedef_klasor / f"{gov}.py"
    try:
        hedef_klasor.mkdir(parents=True, exist_ok=True)
        with hedef.open("xb") as f:  # create only: an existing file is never overwritten
            f.write(kaynak.read_bytes())
    except FileExistsError:
        oneri = _bos_ad(hedef_klasor, gov)
        raise SablonError(
            f"{kisa_yol(hedef)} zaten var: üstüne yazılmaz. Önerilen ad: {oneri}", oneri
        ) from None
    except OSError as hata:
        raise SablonError(f"şablon kopyalanamadı ({kisa_yol(hedef)}): {hata}") from hata
    return {
        "yol": str(hedef.resolve()),
        "yuva": yuva,
        "ad": gov,
        "yeni_ad": yeni_ad,
        "kart": baslik_oku(hedef),
    }


def kopya_mesaji(sonuc: dict[str, Any]) -> str:
    """The Turkish answer of a copy: where it is and how to put it into its slot."""
    yol = kisa_yol(sonuc["yol"])
    ek = f" ({SOZCUKLER[sonuc['yuva']]}_benim.py doluydu)" if sonuc["yeni_ad"] else ""
    return (
        f"şablon kopyalandı: {yol}{ek}; takmak için: vision_ayar {SOZCUKLER[sonuc['yuva']]} {yol}"
    )
