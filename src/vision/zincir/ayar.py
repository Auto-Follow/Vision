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
    vision_ayar oynat | duraklat      a playback (spec §23): play, pause
    vision_ayar git <kare> | t=<s>    a playback: to a frame (its number in the video) or a time
    vision_ayar hiz gercek | kare     a playback: real time, or every frame
    vision_ayar karsilastir <slot> <A> <B> [taban=<preset>]  compare on the record (spec §24)
    vision_ayar karsilastir <slot> <B> canli  live shadow comparison of a cheap slot (§24b)
    vision_ayar karsilastir dur       stops the comparison running
    vision_ayar sablon yon|secici|algilayici [ad]   copies the template of a slot into
                                      ~/auto_follow_bloklar/ (spec §28; needs no chain)
    vision_ayar farkli_kaydet <ad> [ustune_yaz]   the slots now as your own preset (spec §30)
    vision_ayar kaydet [ustune_yaz]   over your own preset in use (never over git's; ustune_yaz:
                                      also when the file has changed since it was opened)
    vision_ayar geri_al               back to the preset chosen last
    vision_ayar presetler             git's presets and yours (spec §31; needs no chain)
    vision_ayar --help | -h           this usage (exit 0; needs no chain)

The answer is written in Turkish. Exit codes: 0 accepted, 1 refused, 2 no chain answered (15 s;
a block, a model, geri_al 45 s) or the command is not one of these. Without an installed entry
point: ``python -m vision.zincir.ayar`` from the src/ folder.
"""

import os
import sys
from pathlib import Path
from typing import Any

from vision.zincir.dongu import sayi
from vision.zincir.komut import istek_gonder
from vision.zincir.sablon import SOZCUKLER, SablonError, kopya_mesaji, sablon_kopyala
from vision.zincir.tarif import VARSAYILAN

KOMUT = "vision_ayar"
CEVAP_SURESI_S = 15.0
YAVAS_CEVAP_SURESI_S = 45.0  # a block, a model: the chain tries and starts it first (30 s at most)
YAVAS_KOMUTLAR = ("blok", "model", "revert")
SAYISAL = {
    "gecikme": ("gecikme_ms", float),
    "her": ("her", int),
    "gorunen": ("gorunen_esigi", float),
    "guven": ("guven", float),
}
BLOKLAR = {"secici": "hedef_secici", "yon": "pikselden_yon", "algilayici": "algilayici"}
# the words of "sablon": the block words and the slot ids
SABLON_YUVALARI = {**{s: y for y, s in SOZCUKLER.items()}, **{y: y for y in SOZCUKLER}}


def _kullanim() -> str:
    return (
        f"Kullanım: {KOMUT} [gecikme <ms> | her <N> | gorunen <0..1> | guven <0,05..0,95> | "
        "kip etkin|golge | secici|yon|algilayici <dosya>|yerlesik | model <dosya> [sinif] | "
        "kayit <klasör>|varsayilan | oynat | duraklat | git <kare>|t=<s> | hiz gercek|kare | "
        "karsilastir <slot> <A> <B> [taban=<preset>] | karsilastir <slot> <B> canli | "
        "karsilastir dur | sablon yon|secici|algilayici [ad] | farkli_kaydet <ad> [ustune_yaz] | "
        "kaydet [ustune_yaz] | geri_al | presetler]"
    )


def presetler() -> int:
    """vision_ayar presetler: the list of git's presets and the user's own, without a chain."""
    from vision.zincir.preset import preset_listesi

    liste = preset_listesi()
    for kaynak, baslik in (
        ("git", "Herkeste aynı (git, config/tarifler/):"),
        ("kendi", "Senin (~/auto_follow_kayitlar/tarifler/):"),
    ):
        grup = [p for p in liste if p["kaynak"] == kaynak]
        print(baslik if grup else f"{baslik} (yok)", flush=True)
        genislik = max((len(p["ad"]) for p in grup), default=0)
        for p in grup:
            gizli = " (gizli: git'te aynı adlı preset var)" if p["gizli"] else ""
            print(f"  {p['ad']:<{genislik}}  {p['aciklama']}{gizli}".rstrip(), flush=True)
    return 0


def sablon(argumanlar: list[str]) -> int:
    """vision_ayar sablon <slot> [ad]: the copy is made here, without a chain (copying a file
    needs none); returns the exit code."""
    if len(argumanlar) not in (1, 2) or argumanlar[0] not in SABLON_YUVALARI:
        print(f"HATA: Kullanım: {KOMUT} sablon yon|secici|algilayici [ad]", file=sys.stderr)
        return 2
    try:
        sonuc = sablon_kopyala(SABLON_YUVALARI[argumanlar[0]], (argumanlar + [None])[1])
    except SablonError as hata:
        print(f"HATA: {hata}", flush=True)
        return 1
    print(f"Tamam: {kopya_mesaji(sonuc)}", flush=True)
    return 0


def _karsilastir_istegi(argumanlar: list[str]) -> dict[str, Any]:
    if argumanlar == ["dur"]:
        return {"komut": "compare", "dur": True}
    if len(argumanlar) == 3 and argumanlar[2] == "canli":
        return {"komut": "compare", "tur": "canli", "yuva": argumanlar[0], "b": _yol(argumanlar[1])}
    if len(argumanlar) == 4 and argumanlar[3].startswith("taban="):
        istek = _karsilastir_istegi(argumanlar[:3])
        istek["taban"] = _yol(argumanlar[3][len("taban=") :])
        return istek
    if len(argumanlar) == 3:
        yuva, a, b = argumanlar
        return {"komut": "compare", "yuva": yuva, "a": _yol(a), "b": _yol(b)}
    raise ValueError(_kullanim())


def _yol(deger: str) -> str:
    """A file option made absolute (the chain runs elsewhere); a name stays as it is."""
    if deger.endswith((".py", ".onnx", ".pt", ".yaml", ".yml")) or "/" in deger:
        return str(Path(os.path.expanduser(deger)).resolve())
    return deger


def istek_kur(argumanlar: list[str]) -> dict[str, Any]:
    """The request of the command line; ValueError (Turkish) when it is not one."""
    if not argumanlar:
        return {"komut": "durum"}
    if argumanlar[0] == "karsilastir":
        return _karsilastir_istegi(argumanlar[1:])
    if argumanlar in (["oynat"], ["duraklat"]):
        return {"komut": "play" if argumanlar[0] == "oynat" else "pause"}
    if argumanlar in (["kaydet"], ["geri_al"]):
        return {"komut": "save" if argumanlar[0] == "kaydet" else "revert"}
    if argumanlar == ["kaydet", "ustune_yaz"]:
        return {"komut": "save", "ustune_yaz": True}
    if argumanlar[0] == "farkli_kaydet" and len(argumanlar) in (2, 3):
        istek_ = {"komut": "save_as", "ad": argumanlar[1]}
        if len(argumanlar) == 3:
            if argumanlar[2] != "ustune_yaz":
                raise ValueError(f"farkli_kaydet <ad> [ustune_yaz], verilen: {argumanlar[2]!r}")
            istek_["ustune_yaz"] = True
        return istek_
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
    if ad == "git":
        try:
            if deger.startswith("t="):
                return {"komut": "seek", "t": float(deger[2:].replace(",", "."))}
            return {"komut": "seek", "kare_no": int(deger)}
        except ValueError:
            raise ValueError(f"git <kare> ya da git t=<s> olmalı, verilen: {deger!r}") from None
    if ad == "hiz":
        return {"komut": "speed", "hiz": deger}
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
    p = ayarlar.get("preset")
    if p:
        degisen = ", ".join(s["ad"] for s in p.get("degisen") or [])
        satirlar.append(
            f"  preset: {p.get('ad')} ({p.get('etiket')})"
            + (f", değişti: {degisen}" if degisen else ", değişmedi")
        )
    o = ayarlar.get("oynatma")
    if o:
        satirlar.append(
            f"  kayıttan oynatma: {o.get('deneme')}, kare {o.get('kare_no')} / {o.get('toplam')}, "
            f"{o.get('durum')}, hız {o.get('hiz')}"
        )
    return "\n".join(satirlar)


def main(
    argv: list[str] | None = None, adres: str | None = None, sure_s: float | None = None
) -> int:
    """The command vision_ayar; returns the exit code."""
    argumanlar = sys.argv[1:] if argv is None else argv
    if argumanlar in (["--help"], ["-h"]):
        print(_kullanim(), flush=True)
        return 0
    if argumanlar[:1] == ["sablon"]:
        return sablon(argumanlar[1:])
    if argumanlar == ["presetler"]:
        return presetler()
    try:
        istek = istek_kur(argumanlar)
    except ValueError as hata:
        print(f"HATA: {hata}", file=sys.stderr, flush=True)
        return 2
    adres = adres or VARSAYILAN["komut"]["adres"]
    if sure_s is None:
        sure_s = YAVAS_CEVAP_SURESI_S if istek["komut"] in YAVAS_KOMUTLAR else CEVAP_SURESI_S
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
    oneri = cevap.get("oneri")
    if isinstance(oneri, str) and oneri not in cevap.get("mesaj", ""):
        print(f"Önerilen ad: {oneri}", flush=True)
    siniflar = cevap.get("siniflar")
    if isinstance(siniflar, list):  # Ö5: the classes to choose from (vision_ayar model <d> <no>)
        print("Sınıflar: " + ", ".join(f"{i} {ad}" for i, ad in enumerate(siniflar)), flush=True)
    elif isinstance(siniflar, int):
        print(f"Sınıflar: 0–{siniflar - 1} (adları dosyada yok)", flush=True)
    return 1


if __name__ == "__main__":
    sys.exit(main())
