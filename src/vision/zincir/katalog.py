"""The block catalogue of the Vision chain (the open blocks design, K12; spec §13): one small YAML
file per slot, config/bloklar/<slot>.yaml, with the fixed texts of the slot's card: its Turkish
name, what it does, what goes in and out, its options (who owns them, where their code is), its
settings and their limits, its metrics and how they are worked out.

The interface (m20) reads these files itself; the status message does not carry their texts. A
test keeps them the same as the code (option names, setting names, limits, defaults, metric
names). The keys are English (K13) but three, Turkish as in the status (Ahmet, 28.11): ayarlar
(settings), metrikler (metrics) and gercek (a metric against the ground truth); the texts are
Turkish. The schema (assumption, H23: settled in m20's spec or in m03): the spec's "Varsayımlar".

The cards of other people's blocks (Yusuf Ortatepe's m10) are in these files: nothing is added to
their files (tasarım §5.3, H26).

One schema for the two catalogues: m06's cards of the PX4 and sim side (Autopilot
tez/sim/bloklar/, sy, 28.11) use four optional additions, known here too: row (the row of the
main view: pipeline, sim, konum), an option's params (PX4 parameter name -> one Turkish line;
their limits come from the build's parameters.json, not from the card), an option's
param_prefix (every PX4 parameter beginning with it is on the card, the params lines are optional
additions; kartaf, 06.12) and the swaps build (PX4 is built again) and sim_restart (the
simulation is opened again).
"""

import re
from pathlib import Path
from typing import Any

import yaml

from vision.zincir.tarif import depo_koku

TAKASLAR = ("live", "restart", "build", "sim_restart")  # how a change of option takes effect
# a setting: from the next frame, in the recipe only, the block restarts, the sim is opened again
AYAR_TAKASLARI = ("live", "recipe", "restart", "sim_restart")
SIRALAR = ("pipeline", "sim", "konum")  # the rows of the main view (tasarım §4.2)

# key -> (types, required)
KART_ALANLARI: dict[str, tuple[tuple[type, ...], bool]] = {
    "slot": ((str,), True),
    "order": ((int,), True),
    "row": ((str,), False),
    "name": ((str,), True),
    "code_name": ((str,), True),
    "what": ((str,), True),
    "input": ((dict,), True),
    "output": ((dict,), True),
    "swap": ((str,), True),
    "options": ((list,), True),
    "ayarlar": ((dict,), True),
    "metrikler": ((dict,), True),
}
UC_ALANLARI = {"kind": ((str,), True), "text": ((str,), True)}
SECENEK_ALANLARI = {
    "option": ((str,), True),
    "name": ((str,), True),
    "owner": ((str,), True),
    "item": ((str,), True),
    "code": ((str,), True),
    "only": ((str,), False),
    "ayarlar": ((list,), False),
    "function": ((str,), False),
    "params": ((dict,), False),
    "param_prefix": ((str,), False),
}
AYAR_ALANLARI = {
    "name": ((str,), True),
    "default": ((int, float), True),
    "min": ((int, float), True),
    "max": ((int, float), True),
    "step": ((int, float), True),
    "unit": ((str,), True),
    "swap": ((str,), True),
    "what": ((str,), True),
}
METRIK_ALANLARI = {
    "name": ((str,), True),
    "how": ((str,), True),
    "unit": ((str,), True),
    "gercek": ((bool,), True),
}


class KatalogError(ValueError):
    """A catalogue file that cannot be used; Turkish message naming the file and the field."""


def katalog_klasoru() -> Path:
    """config/bloklar/ of this Vision repository."""
    return depo_koku() / "config" / "bloklar"


def _denetle(dosya: str, yer: str, veri: Any, alanlar: dict[str, tuple]) -> None:
    if not isinstance(veri, dict):
        raise KatalogError(f"{dosya}: {yer or 'dosya'} 'anahtar: değer' bölümü olmalı")
    for anahtar in veri:
        if anahtar not in alanlar:
            raise KatalogError(
                f"{dosya}: {yer}{anahtar} bilinmeyen anahtar; izinli: {', '.join(alanlar)}"
            )
    for anahtar, (turler, zorunlu) in alanlar.items():
        if anahtar not in veri:
            if zorunlu:
                raise KatalogError(f"{dosya}: {yer}{anahtar} eksik")
            continue
        deger = veri[anahtar]
        if not isinstance(deger, turler) or (isinstance(deger, bool) and bool not in turler):
            raise KatalogError(f"{dosya}: {yer}{anahtar} türü yanlış: {deger!r}")


def kart_oku(yol: Path) -> dict[str, Any]:
    """One card, checked against the schema. Raises KatalogError."""
    dosya = str(yol)
    try:
        veri = yaml.safe_load(yol.read_text(encoding="utf-8"))
    except (OSError, yaml.YAMLError) as hata:
        raise KatalogError(f"{dosya}: okunamadı: {hata}") from hata
    _denetle(dosya, "", veri, KART_ALANLARI)
    for uc in ("input", "output"):
        _denetle(dosya, f"{uc}.", veri[uc], UC_ALANLARI)
    if "row" in veri and veri["row"] not in SIRALAR:
        raise KatalogError(f"{dosya}: row şunlardan biri olmalı: {', '.join(SIRALAR)}")
    if veri["swap"] not in TAKASLAR:
        raise KatalogError(f"{dosya}: swap şunlardan biri olmalı: {', '.join(TAKASLAR)}")
    for i, secenek in enumerate(veri["options"]):
        _denetle(dosya, f"options[{i}].", secenek, SECENEK_ALANLARI)
        for ad, satir in secenek.get("params", {}).items():
            if not isinstance(ad, str) or not isinstance(satir, str):
                raise KatalogError(
                    f"{dosya}: options[{i}].params: 'PX4 parametresi: Türkçe satır' olmalı, "
                    f"verilen: {ad!r}: {satir!r}"
                )
        onek = secenek.get("param_prefix")
        if onek is not None and not re.fullmatch(r"[A-Z][A-Z0-9]*_", onek):
            raise KatalogError(
                f"{dosya}: options[{i}].param_prefix bir PX4 parametre adının başı olmalı "
                f"(ör. AF_), verilen: {onek!r}"
            )
        for ad in secenek.get("ayarlar", []):
            if ad not in veri["ayarlar"]:
                raise KatalogError(f"{dosya}: options[{i}].ayarlar: '{ad}' ayarlar'da yok")
    for ad, ayar in veri["ayarlar"].items():
        _denetle(dosya, f"ayarlar.{ad}.", ayar, AYAR_ALANLARI)
        if ayar["swap"] not in AYAR_TAKASLARI:
            raise KatalogError(
                f"{dosya}: ayarlar.{ad}.swap şunlardan biri olmalı: {', '.join(AYAR_TAKASLARI)}"
            )
        if not ayar["min"] <= ayar["default"] <= ayar["max"]:
            raise KatalogError(f"{dosya}: ayarlar.{ad}.default min ile max arasında olmalı")
    for ad, metrik in veri["metrikler"].items():
        _denetle(dosya, f"metrikler.{ad}.", metrik, METRIK_ALANLARI)
    if veri["slot"] != yol.stem:
        raise KatalogError(f"{dosya}: slot '{veri['slot']}' dosyanın adıyla aynı olmalı")
    return veri


def katalog_oku(klasor: Path | None = None) -> dict[str, dict[str, Any]]:
    """Every card of the folder (default config/bloklar/) by its slot, in the pipeline's order."""
    klasor = klasor or katalog_klasoru()
    kartlar = [kart_oku(yol) for yol in sorted(klasor.glob("*.yaml"))]
    return {kart["slot"]: kart for kart in sorted(kartlar, key=lambda k: k["order"])}
