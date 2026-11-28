"""What changes when another preset (recipe) is chosen (the open blocks design, tasarim 4.7 and its
picture r5; m12 spec §18): for the six slots of the pipeline, in their order, the option and the
settings now and after, and how the change takes effect, from the catalogue's swap types:

    ayni            the same option and settings
    canli           only live settings of the same option (the setting channel, from the next frame)
    yeniden_baslar  another option, or a setting that is not live: the block is built again (no
                    direction for ~1-2 s; the interface warns while AUTO FOLLOW flies)
    tarif           a setting that changes only with the recipe (the chain is started again)

The interface (m20) shows these rows; the texts are Turkish, the keys of a row are code names
(slot, ad, simdi, sonra, tur, degisen).
"""

from pathlib import Path
from typing import Any

from vision.zincir.katalog import katalog_oku
from vision.zincir.slotlar import SLOTLAR, TEK_SECENEK

TURLER = ("ayni", "canli", "yeniden_baslar", "tarif")  # from the lightest to the heaviest
_AYAR_TURU = {"live": "canli", "recipe": "tarif", "restart": "yeniden_baslar"}


def _bolum(ayar: dict[str, Any], slot: str) -> tuple[str, dict[str, Any]]:
    """(option, settings) of a slot in the settings of a run (ayar_kur)."""
    veri = dict(ayar.get(slot) or {})
    secenek = TEK_SECENEK.get(slot) or veri.pop("tur")
    return secenek, veri


def _sayi(x: Any) -> str:
    return f"{x:g}".replace(".", ",") if isinstance(x, (int, float)) else str(x)


def _metin(slot: str, secenek: str, veri: dict[str, Any], kart: dict[str, Any]) -> str:
    """A short Turkish text of a slot's option and settings."""
    if slot == "bozucu":
        if veri.get("gecikme_ms", 0) == 0 and veri.get("her", 1) == 1:
            return "kapalı"
        return f"{_sayi(veri.get('gecikme_ms', 0))} ms, her {veri.get('her', 1)} karede"
    ad = next((s["name"] for s in kart["options"] if s["option"] == secenek), secenek)
    ekler = [Path(str(veri[k])).name for k in ("model", "yol") if k in veri]
    ekler += [
        f"{ayar['name'][:1].lower()}{ayar['name'][1:]} {_sayi(veri[k])}"
        for k, ayar in kart["settings"].items()
        if k in veri and slot != "gonderici"
    ]
    return f"{ad}: {', '.join(ekler)}" if ekler else ad


def tarif_farki(
    simdiki: dict[str, Any], yeni: dict[str, Any], katalog: dict[str, dict[str, Any]] | None = None
) -> list[dict[str, Any]]:
    """The rows of the six slots, in the pipeline's order, between two settings (ayar_kur)."""
    katalog = katalog or katalog_oku()
    satirlar = []
    for slot in SLOTLAR:
        kart = katalog[slot]
        s_simdi, v_simdi = _bolum(simdiki, slot)
        s_yeni, v_yeni = _bolum(yeni, slot)
        degisen = sorted(k for k in set(v_simdi) | set(v_yeni) if v_simdi.get(k) != v_yeni.get(k))
        if s_simdi != s_yeni:
            tur = "canli" if kart["swap"] == "live" else "yeniden_baslar"
        elif not degisen:
            tur = "ayni"
        else:
            # a setting not in the card (a model file, the drone's name ...) builds the block again
            turler = [
                _AYAR_TURU.get(kart["settings"].get(k, {}).get("swap", "restart"), "yeniden_baslar")
                for k in degisen
            ]
            tur = max(turler, key=TURLER.index)
        satirlar.append(
            {
                "slot": slot,
                "ad": kart["name"],
                "simdi": _metin(slot, s_simdi, v_simdi, kart),
                "sonra": _metin(slot, s_yeni, v_yeni, kart),
                "tur": tur,
                "degisen": degisen if s_simdi == s_yeni else ["secenek"],
            }
        )
    return satirlar
