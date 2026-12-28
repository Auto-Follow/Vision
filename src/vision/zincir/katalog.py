"""The block catalogue of the Vision chain (the open blocks design, K12; spec §13): one small YAML
file per slot, config/bloklar/<slot>.yaml, with the fixed texts of the slot's card: its Turkish
name, what it does, what goes in and out, its options (who owns them, where their code is), its
settings and their limits, its metrics and how they are worked out.

The interface (m20) reads these files itself; the status message does not carry their texts. A
test keeps them the same as the code (option names, setting names, limits, defaults, metric
names). The keys are English (K13) but three, Turkish as in the status: ayarlar
(settings), metrikler (metrics) and gercek (a metric against the ground truth); the texts are
Turkish. The schema (assumption, H23: settled in m20's spec or in m03): the spec's "Varsayımlar".

The cards of other people's blocks (m10) are in these files: nothing is added to
their files (tasarım §5.3).

One schema for the two catalogues: m06's cards of the PX4 and sim side (Autopilot
tez/sim/bloklar/, sy) use four optional additions, known here too: row (the row of the
main view: pipeline, sim, konum), an option's params (PX4 parameter name -> one Turkish line;
their limits come from the build's parameters.json, not from the card), an option's
param_prefix (every PX4 parameter beginning with it is on the card, the params lines are optional
additions) and the swaps build (PX4 is built again) and sim_restart (the
simulation is opened again).

What goes in and out (to see why the chain does not break when a block's
code changes). The format of an arrow belongs to the block that makes it: its output says how the
value travels (carrier), how often, what the code checks (rule), its fields (name, unit, what,
and where the field is in the live value: key) and where the live value is in the message the
interface gets (live; or no_live: why it cannot be seen). An input names the blocks it comes from
(from: a slot, or {slot, when, via}); where an output goes is not written, it is found from the
inputs (one place, so it cannot drift). Every end also names its data (signal: the MAVLink
message, the topic or the value, at most 40 characters) and how it travels (link, and link_real
when the real flight differs): the first words of the card's end, as PX4's architecture
diagram labels its arrows, instead of the neighbouring blocks' names. Beside them stands the
lamp: lamp_empty is its word for a message that comes with an empty value, lamp_note what it
follows when that is not the named data. An input has a format of
its own only when the chain changes the value on the way (via) or nothing makes it. Every new
key is optional for the reader: the tests ask them of our own cards. The interface (m20) shows
them and checks the live value against them (bicim_denetle here is the same check, for the
tests).
"""

import math
import re
from pathlib import Path
from typing import Any

import yaml

from vision.zincir.sozlesmeler import YON_TOLERANSI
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
UC_ALANLARI = {
    "kind": ((str,), True),
    "text": ((str,), True),
    "from": ((list,), False),  # input only: the blocks it comes from
    "carrier": ((str,), False),  # how the value travels
    "hz": ((int, float), False),  # [1/s] how often it is expected
    "rule": ((str,), False),  # what the code checks
    "live": ((str,), False),  # the path of the live value in the message the interface gets
    "no_live": ((str,), False),  # why it cannot be seen live
    "empty": ((str,), False),  # what an empty (null) live value means
    "lamp_empty": ((str,), False),  # the lamp's word for it ("hedef yok"); "yok": no message comes
    "lamp_note": ((str,), False),  # what the lamp follows, when that is not the named data
    "len": ((int,), False),  # the live value is a list of this many
    "norm": ((int, float), False),  # ... of this length (a direction: 1)
    "fields": ((list,), False),
    "signal": ((str,), False),  # the data's name: a MAVLink message, a topic, a value
    "link": ((str,), False),  # how it travels in the sim ("aynı programda", "UDP 14540")
    "link_real": ((str,), False),  # how it travels in the real flight, when that differs
}
SINYAL_EN_COK = 40  # [characters] the data's name is the first words of the card's end line
LAMBA_EN_COK = 12  # [characters] the lamp's word stands in the place of "geliyor" and "gecikiyor"
KAYNAK_ALANLARI = {"slot": ((str,), True), "when": ((str,), False), "via": ((str,), False)}
ALAN_ALANLARI = {
    "name": ((str,), True),
    "unit": ((str,), True),
    "what": ((str,), False),
    "key": ((str, int), False),  # where it is in the live value (a dict's key path, a list's index)
    "len": ((int,), False),
    "norm": ((int, float), False),
    "min": ((int, float), False),
    "max": ((int, float), False),
}
# options[].input: what this option takes when it is not the card's input (the ground truth's box, a
# recorded picture). signal, link and link_real replace the card's; with "from" (another block's
# output, "via" not needed) the card's own format gives way to that output's format
SECENEK_GIRDI_ALANLARI = {
    "signal": ((str,), True),
    "link": ((str,), True),
    "link_real": ((str,), False),
    "link_replay": ((str,), False),  # where a playback reads it from
    "text": ((str,), False),
    "from": ((list,), False),
}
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
    "input": ((dict,), False),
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


def _kaynaklari_denetle(dosya: str, uc: str, kaynaklar: list[Any]) -> None:
    for i, kaynak in enumerate(kaynaklar):
        if not isinstance(kaynak, str):
            _denetle(dosya, f"{uc}.from[{i}].", kaynak, KAYNAK_ALANLARI)


def _sinyali_denetle(dosya: str, uc: str, veri: dict[str, Any]) -> None:
    if len(veri.get("signal", "")) > SINYAL_EN_COK:
        raise KatalogError(
            f"{dosya}: {uc}.signal en çok {SINYAL_EN_COK} karakter: {veri['signal']!r}"
        )


def _secenek_girdisi_denetle(dosya: str, uc: str, veri: Any) -> None:
    """The input of an option that takes other data than its card's input (options[].input)."""
    _denetle(dosya, f"{uc}.", veri, SECENEK_GIRDI_ALANLARI)
    _kaynaklari_denetle(dosya, uc, veri.get("from", []))
    _sinyali_denetle(dosya, uc, veri)


def _uc_denetle(dosya: str, uc: str, veri: Any) -> None:
    """An input or output of a card: its keys, its sources, its fields."""
    _denetle(dosya, f"{uc}.", veri, UC_ALANLARI)
    if "from" in veri:
        if uc != "input":
            raise KatalogError(
                f"{dosya}: output.from olmaz: nereye gittiği girdilerin from'undan çıkar"
            )
        _kaynaklari_denetle(dosya, uc, veri["from"])
    if "live" in veri and "no_live" in veri:
        raise KatalogError(f"{dosya}: {uc}: live ile no_live birlikte olmaz")
    if "live" in veri and "*" in veri["live"].split(".")[:-1]:
        raise KatalogError(f"{dosya}: {uc}.live: * yalnız sonda olur (kayıt listesi)")
    if "lamp_empty" in veri and "empty" not in veri:
        raise KatalogError(f"{dosya}: {uc}: lamp_empty yalnız empty ile birlikte olur")
    if len(veri.get("lamp_empty", "")) > LAMBA_EN_COK:
        raise KatalogError(f"{dosya}: {uc}.lamp_empty en çok {LAMBA_EN_COK} karakter")
    _sinyali_denetle(dosya, uc, veri)
    if "hz" in veri and not veri["hz"] > 0:
        raise KatalogError(f"{dosya}: {uc}.hz 0'dan büyük olmalı [1/sn]")
    adlar: set[str] = set()
    for i, alan in enumerate(veri.get("fields", [])):
        _denetle(dosya, f"{uc}.fields[{i}].", alan, ALAN_ALANLARI)
        if alan["name"] in adlar:
            raise KatalogError(f"{dosya}: {uc}.fields: '{alan['name']}' iki kez")
        adlar.add(alan["name"])


def canli_deger(kok: Any, yol: str) -> tuple[bool, Any]:
    """The value at a path of a live message ("slot.output.dir", "a.b.0"): (found, value). A dict
    part is a key, a list part an index; a path that leads nowhere is (False, None), an empty value
    on the way is (True, None) only at its end."""
    deger = kok
    for parca in yol.split("."):
        if isinstance(deger, dict) and parca in deger:
            deger = deger[parca]
        elif isinstance(deger, list) and re.fullmatch(r"\d+", parca) and int(parca) < len(deger):
            deger = deger[int(parca)]
        else:
            return False, None
    return True, deger


def _sayi_mi(x: Any) -> bool:
    return isinstance(x, (int, float)) and not isinstance(x, bool)


def _liste_denetle(ad: str, deger: Any, uzunluk: int | None, norm: float | None) -> str | None:
    if not isinstance(deger, list):
        return f"{ad} liste olmalı, gelen: {deger!r}"
    if uzunluk is not None and len(deger) != uzunluk:
        return f"{ad} {uzunluk} değer olmalı, gelen {len(deger)}"
    if norm is not None:
        if not all(_sayi_mi(x) for x in deger):
            return f"{ad} sayı olmalı, gelen: {deger!r}"
        if not all(math.isfinite(x) for x in deger):
            return f"{ad} sonlu olmalı, gelen: {deger!r}"
        boy = math.sqrt(sum(x * x for x in deger))
        if abs(boy - norm) >= YON_TOLERANSI:
            return f"{ad} uzunluğu {norm:g} olmalı, gelen {boy:.4f}"
    return None


def _kayit_denetle(uc: dict[str, Any], kayit: Any) -> str | None:
    if "len" in uc or "norm" in uc:
        neden = _liste_denetle("değer", kayit, uc.get("len"), uc.get("norm"))
        if neden:
            return neden
    for alan in uc.get("fields", []):
        if "key" not in alan:
            continue  # not in the live message (the card says so)
        ad = alan["name"]
        bulundu, deger = canli_deger(kayit, str(alan["key"]))
        if not bulundu:
            return f"{ad} yok"
        if deger is None:
            continue  # empty is allowed: no value this time
        if "len" in alan or "norm" in alan:
            neden = _liste_denetle(ad, deger, alan.get("len"), alan.get("norm"))
            if neden:
                return neden
        if "min" in alan or "max" in alan:
            sayilar = deger if isinstance(deger, list) else [deger]
            for x in sayilar:
                if x is None:
                    continue
                if not _sayi_mi(x):
                    return f"{ad} sayı olmalı, gelen: {x!r}"
                if not math.isfinite(x):
                    return f"{ad} sonlu olmalı, gelen: {x!r}"
                if "min" in alan and x < alan["min"]:
                    return f"{ad} en az {alan['min']:g} olmalı, gelen {x:g}"
                if "max" in alan and x > alan["max"]:
                    return f"{ad} en çok {alan['max']:g} olmalı, gelen {x:g}"
    return None


def bicim_denetle(uc: dict[str, Any], deger: Any) -> str | None:
    """None when a live value fits an end's format, else the first thing that does not (Turkish).
    An empty value (null) fits: the end's "empty" says what it means. A live path ending in ".*"
    is a list of records, each checked. Only what the card writes is checked: a field without a
    key, the order of a box's edges (kutu_denetle) are the code's business."""
    if deger is None:
        return None
    kayitlar = [deger]
    if uc.get("live", "").endswith(".*"):
        if not isinstance(deger, list):
            return f"kayıt listesi olmalı, gelen: {deger!r}"
        kayitlar = deger
    for i, kayit in enumerate(kayitlar):
        neden = _kayit_denetle(uc, kayit)
        if neden:
            return f"{i + 1}. kayıt: {neden}" if len(kayitlar) > 1 else neden
    return None


def kart_oku(yol: Path) -> dict[str, Any]:
    """One card, checked against the schema. Raises KatalogError."""
    dosya = str(yol)
    try:
        veri = yaml.safe_load(yol.read_text(encoding="utf-8"))
    except (OSError, yaml.YAMLError) as hata:
        raise KatalogError(f"{dosya}: okunamadı: {hata}") from hata
    _denetle(dosya, "", veri, KART_ALANLARI)
    for uc in ("input", "output"):
        _uc_denetle(dosya, uc, veri[uc])
    if "row" in veri and veri["row"] not in SIRALAR:
        raise KatalogError(f"{dosya}: row şunlardan biri olmalı: {', '.join(SIRALAR)}")
    if veri["swap"] not in TAKASLAR:
        raise KatalogError(f"{dosya}: swap şunlardan biri olmalı: {', '.join(TAKASLAR)}")
    for i, secenek in enumerate(veri["options"]):
        _denetle(dosya, f"options[{i}].", secenek, SECENEK_ALANLARI)
        if "input" in secenek:
            _secenek_girdisi_denetle(dosya, f"options[{i}].input", secenek["input"])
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
