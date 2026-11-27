"""The block catalogue of the Vision chain (the open blocks design, K12; spec §13): one small YAML
file per slot, config/bloklar/<slot>.yaml, with the fixed texts of the slot's card: its Turkish
name, what it does, what goes in and out, its options (who owns them, where their code is), its
settings and their limits, its metrics and how they are worked out.

The interface (m20) reads these files itself; the status message does not carry their texts. A
test keeps them the same as the code (option names, setting names, limits, defaults, metric
names). The keys are English (K13), the texts Turkish. The schema (assumption, H23: settled in
m20's spec or in m03): the spec's "Varsayımlar".

The cards of other people's blocks (Yusuf Ortatepe's m10) are in these files: nothing is added to
their files (tasarım §5.3, H26).
"""

from pathlib import Path
from typing import Any

import yaml

from vision.zincir.tarif import depo_koku

TAKASLAR = ("live", "restart")  # how a change of option takes effect
AYAR_TAKASLARI = ("live", "recipe")  # a setting: from the next frame, or in the recipe only

# key -> (types, required)
KART_ALANLARI: dict[str, tuple[tuple[type, ...], bool]] = {
    "slot": ((str,), True),
    "order": ((int,), True),
    "name": ((str,), True),
    "code_name": ((str,), True),
    "what": ((str,), True),
    "input": ((dict,), True),
    "output": ((dict,), True),
    "swap": ((str,), True),
    "options": ((list,), True),
    "settings": ((dict,), True),
    "metrics": ((dict,), True),
}
UC_ALANLARI = {"kind": ((str,), True), "text": ((str,), True)}
SECENEK_ALANLARI = {
    "option": ((str,), True),
    "name": ((str,), True),
    "owner": ((str,), True),
    "item": ((str,), True),
    "code": ((str,), True),
    "only": ((str,), False),
    "settings": ((list,), False),
    "function": ((str,), False),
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
    "ground_truth": ((bool,), True),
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
    if veri["swap"] not in TAKASLAR:
        raise KatalogError(f"{dosya}: swap şunlardan biri olmalı: {', '.join(TAKASLAR)}")
    for i, secenek in enumerate(veri["options"]):
        _denetle(dosya, f"options[{i}].", secenek, SECENEK_ALANLARI)
        for ad in secenek.get("settings", []):
            if ad not in veri["settings"]:
                raise KatalogError(f"{dosya}: options[{i}].settings: '{ad}' settings'te yok")
    for ad, ayar in veri["settings"].items():
        _denetle(dosya, f"settings.{ad}.", ayar, AYAR_ALANLARI)
        if ayar["swap"] not in AYAR_TAKASLARI:
            raise KatalogError(
                f"{dosya}: settings.{ad}.swap şunlardan biri olmalı: {', '.join(AYAR_TAKASLARI)}"
            )
        if not ayar["min"] <= ayar["default"] <= ayar["max"]:
            raise KatalogError(f"{dosya}: settings.{ad}.default min ile max arasında olmalı")
    for ad, metrik in veri["metrics"].items():
        _denetle(dosya, f"metrics.{ad}.", metrik, METRIK_ALANLARI)
    if veri["slot"] != yol.stem:
        raise KatalogError(f"{dosya}: slot '{veri['slot']}' dosyanın adıyla aynı olmalı")
    return veri


def katalog_oku(klasor: Path | None = None) -> dict[str, dict[str, Any]]:
    """Every card of the folder (default config/bloklar/) by its slot, in the pipeline's order."""
    klasor = klasor or katalog_klasoru()
    kartlar = [kart_oku(yol) for yol in sorted(klasor.glob("*.yaml"))]
    return {kart["slot"]: kart for kart in sorted(kartlar, key=lambda k: k["order"])}
