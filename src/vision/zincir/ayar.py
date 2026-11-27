"""The command vision_ayar: changes a running Vision chain live, through its setting channel.

    vision_ayar                       the settings now
    vision_ayar gecikme 80            the disturber's delay [ms]      (sim only)
    vision_ayar her 2                 one of every N messages          (sim only)
    vision_ayar gorunen 0.7           the perfect box's visible share  (0.05 ... 1)
    vision_ayar guven 0.5             a model's confidence threshold   (0.05 ... 0.95; m08)
    vision_ayar model <dosya> [sinif] a model file (.onnx, .pt): "Model yükle" (m08)
    vision_ayar kip etkin | golge     the kip
    vision_ayar secici <dosya>        a target selector file (yerlesik: back to the built-in one)
    vision_ayar yon <dosya>           a pixel to direction file (yerlesik: m10)
    vision_ayar algilayici <dosya>    a detector file (yerlesik: the recipe's own)
    vision_ayar kayit <klasör>        the record folder (varsayilan: a new one, profile's root)

The answer is written in Turkish. Exit codes: 0 accepted, 1 refused, 2 no chain answered (15 s) or
the command is not one of these. Without an installed entry point: ``python -m vision.zincir.ayar``
from the src/ folder.
"""

import os
import sys
from pathlib import Path
from typing import Any

from vision.zincir.dongu import sayi
from vision.zincir.komut import istek_gonder
from vision.zincir.tarif import VARSAYILAN

KOMUT = "vision_ayar"
CEVAP_SURESI_S = 15.0
SAYISAL = {
    "gecikme": ("gecikme_ms", float),
    "her": ("her", int),
    "gorunen": ("gorunen_esigi", float),
    "guven": ("guven", float),
}
BLOKLAR = {"secici": "hedef_secici", "yon": "pikselden_yon", "algilayici": "algilayici"}


def _kullanim() -> str:
    return (
        f"Kullanım: {KOMUT} [gecikme <ms> | her <N> | gorunen <0..1> | guven <0,05..0,95> | "
        "kip etkin|golge | secici|yon|algilayici <dosya>|yerlesik | model <dosya> [sinif] | "
        "kayit <klasör>|varsayilan]"
    )


def istek_kur(argumanlar: list[str]) -> dict[str, Any]:
    """The request of the command line; ValueError (Turkish) when it is not one."""
    if not argumanlar:
        return {"komut": "durum"}
    if argumanlar[0] == "model" and len(argumanlar) in (2, 3):
        istek: dict[str, Any] = {
            "komut": "model",
            "yol": str(Path(os.path.expanduser(argumanlar[1])).resolve()),
        }
        if len(argumanlar) == 3:
            try:
                istek["sinif"] = int(argumanlar[2])
            except ValueError:
                raise ValueError(f"sinif bir tam sayı olmalı: {argumanlar[2]!r}") from None
        return istek
    if len(argumanlar) != 2:
        raise ValueError(_kullanim())
    ad, deger = argumanlar
    if ad in SAYISAL:
        anahtar, tur = SAYISAL[ad]
        try:
            sayi_ = tur(deger.replace(",", "."))
        except ValueError:
            raise ValueError(f"{ad} için sayı gerekli, verilen: {deger!r}") from None
        return {"komut": "ayar", "ad": anahtar, "deger": sayi_}
    if ad == "kip":
        return {"komut": "kip", "kip": deger}
    if ad in BLOKLAR:
        yol = deger if deger == "yerlesik" else str(Path(os.path.expanduser(deger)).resolve())
        return {"komut": "blok", "blok": BLOKLAR[ad], "yol": yol}
    if ad == "kayit":
        klasor = None if deger == "varsayilan" else str(Path(os.path.expanduser(deger)).resolve())
        return {"komut": "kayit", "klasor": klasor}
    raise ValueError(_kullanim())


def ayarlar_metni(ayarlar: dict[str, Any]) -> str:
    """The settings of the answer to "durum", in Turkish."""
    kip = {"golge": "shadow", "etkin": "active"}.get(ayarlar.get("kip"), ayarlar.get("kip"))
    parcalar = [f"{kip} mode"]
    if ayarlar.get("gecis"):
        parcalar.append(f"geçiş: {ayarlar['gecis']}")
    parcalar.append(f"gecikme {ayarlar.get('gecikme_ms', 0):g} ms")
    parcalar.append(f"her {ayarlar.get('her', 1)}")
    if ayarlar.get("gorunen_esigi") is not None:
        parcalar.append(f"görünen {sayi(ayarlar['gorunen_esigi'])}")
    if ayarlar.get("guven") is not None:
        parcalar.append(f"confidence {sayi(ayarlar['guven'], 2)}")
    satirlar = ["Ayarlar: " + ", ".join(parcalar)]
    for ad, blok in ayarlar.get("bloklar", {}).items():
        satirlar.append(f"  {ad}: {blok}")
    if ayarlar.get("kayit"):
        satirlar.append(f"  kayıt: {ayarlar['kayit']}")
    return "\n".join(satirlar)


def main(
    argv: list[str] | None = None, adres: str | None = None, sure_s: float = CEVAP_SURESI_S
) -> int:
    """The command vision_ayar; returns the exit code."""
    argumanlar = sys.argv[1:] if argv is None else argv
    try:
        istek = istek_kur(argumanlar)
    except ValueError as hata:
        print(f"HATA: {hata}", file=sys.stderr, flush=True)
        return 2
    adres = adres or VARSAYILAN["komut"]["adres"]
    cevap = istek_gonder(adres, istek, sure_s)
    if cevap is None:
        print(
            f"HATA: zincir cevap vermiyor ({adres}, {sure_s:g} s): vision_zinciri çalışıyor mu?",
            file=sys.stderr,
            flush=True,
        )
        return 2
    if istek["komut"] == "durum":
        print(ayarlar_metni(cevap.get("ayarlar", {})), flush=True)
        return 0 if cevap.get("tamam") else 1
    if cevap.get("tamam"):
        print(f"Tamam: {cevap.get('mesaj', '')}", flush=True)
        return 0
    print(f"HATA: {cevap.get('mesaj', '')}", flush=True)
    siniflar = cevap.get("siniflar")
    if isinstance(siniflar, list):  # Ö5: the classes to choose from (vision_ayar model <d> <no>)
        print("Sınıflar: " + ", ".join(f"{i} {ad}" for i, ad in enumerate(siniflar)), flush=True)
    elif isinstance(siniflar, int):
        print(f"Sınıflar: 0–{siniflar - 1} (adları dosyada yok)", flush=True)
    return 1


if __name__ == "__main__":
    sys.exit(main())
