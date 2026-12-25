"""The trial recipe (tarif) and the profiles of the Vision chain: reading, checking, merging.

    final settings = code defaults < profile (config/profil/<profil>.yaml) < recipe < command line

The command line overrides only three things: --etkin (kip), --profil and --kayit. Every file is
read with yaml.safe_load and checked against one schema: an unknown key or a value of a wrong type
is a TarifError (a ValueError) naming the file and the field, in Turkish (the style of m10's
profile loader). Relative paths in the files are relative to the root of this Vision repository
(the code finds its own config/ folder and never looks outside the repository: rule 7); "~" is
expanded.

A trial recipe of the design (tasarim 3.2), with the chain's part under ``vision_zinciri:``, is read
too: only that part, and its ``golge_kipi`` becomes the kip (the rest belongs to m17 and m20).
"""

import copy
import hashlib
import math
import os
from collections.abc import Callable, Mapping
from dataclasses import dataclass
from pathlib import Path
from typing import Any

import yaml

KIPLER = ("golge", "etkin")
TAKAS_KILITLERI = ("yok", "arm")
RENK_SIRALARI = ("RGB", "BGR")

# Sections with a "tur" (kind): their other keys depend on the kind. A recipe section of another
# kind than the profile's replaces the profile's section instead of being merged into it.
TURLU_BOLUMLER = ("kare_kaynagi", "algilayici", "hedef_secici", "pikselden_yon")


class TarifError(ValueError):
    """A recipe or profile that cannot be used; the message is Turkish and names the field."""


# Names of before 23.12.2026 (m20 spec "Adlandırma düzeni"): a user's own preset, a record's card
# and a request may still have them. Read only: nothing is written with an old name.
ESKI_TUR_ADLARI = {"pikselden_yon": {"ortatepe_m10": "govde_dogrultusu"}}
ESKI_TARIF_ADLARI = {
    "kusursuz": "ground_truth",
    "kusursuz_gecikmeli": "ground_truth_gecikmeli",
    "kusursuz_pi_zamanlamasi": "ground_truth_pi_zamanlamasi",
    "kusursuz_kutu_m10": "ground_truth_govde_dogrultusu",
}


def yeni_tur(bolum: str, tur: Any) -> Any:
    """The kind of a section by its name of today."""
    return ESKI_TUR_ADLARI.get(bolum, {}).get(tur, tur) if isinstance(tur, str) else tur


# --- The schema -----------------------------------------------------------------------------------
# A field is (types, check or None). A section is a dict of fields. None in types: may be null.
Denetim = Callable[[Any], str | None]  # returns the reason in Turkish when the value is wrong


def _aralik(alt: float, ust: float) -> Denetim:
    def denetle(deger: Any) -> str | None:
        if not (math.isfinite(float(deger)) and alt <= float(deger) <= ust):
            return f"{alt:g} ile {ust:g} arasında olmalı"
        return None

    return denetle


def _secenek(*secenekler: str) -> Denetim:
    def denetle(deger: Any) -> str | None:
        return None if deger in secenekler else f"şunlardan biri olmalı: {', '.join(secenekler)}"

    return denetle


def _adres(deger: Any) -> str | None:
    try:
        adres_coz(deger)
    except TarifError as hata:
        return str(hata)
    return None


def _adresler(deger: Any) -> str | None:
    if not deger:
        return "en az bir adres olmalı"
    for adres in deger:
        if not isinstance(adres, str) or _adres(adres) is not None:
            return f"her adres 'makine:port' olmalı, verilen: {adres!r}"
    return None


def _metinler(deger: Any) -> str | None:
    return None if all(isinstance(x, str) for x in deger) else "metin listesi olmalı"


def _tek_satir(deger: Any) -> str | None:
    return None if deger.strip() and "\n" not in deger else "boş olmayan tek bir satır olmalı"


def _ayar_degerleri(deger: Any) -> str | None:
    """The AYARLAR values of a block file in a recipe (spec §30): name -> number. Whether the names
    and the limits are those of the file is checked when the block is built (the file's header)."""
    for ad, sayi in deger.items():
        if not isinstance(ad, str) or not ad.isidentifier():
            return f"ayarın adı bir Python adı olmalı ({ad!r})"
        if isinstance(sayi, bool) or not isinstance(sayi, (int, float)) or not math.isfinite(sayi):
            return f"{ad} bir sayı olmalı ({sayi!r})"
    return None


def _sha256(deger: Any) -> str | None:
    """The full sha256 of a file the recipe names: 64 hex digits."""
    if len(deger) == 64 and all(c in "0123456789abcdef" for c in deger):
        return None
    return "64 haneli küçük harfli onaltılık sha256 olmalı"


def _giris(deger: Any) -> str | None:
    """The network input [height, width] of a model: two positive multiples of 32 (YOLOv8)."""
    if (
        len(deger) == 2
        and all(isinstance(x, int) and not isinstance(x, bool) for x in deger)
        and all(32 <= x <= 4096 and x % 32 == 0 for x in deger)
    ):
        return None
    return "[yükseklik, genişlik] olmalı: 32'nin katı iki tam sayı (ör. [384, 640])"


METIN, SAYI, TAM, BOOL, LISTE, SOZLUK = (str,), (int, float), (int,), (bool,), (list,), (dict,)

KAYNAK_ALANLARI: dict[str, dict[str, tuple]] = {
    "gz": {
        "dunya": (METIN, None),
        "dron": (METIN, None),
        "goruntu_konusu": (METIN, None),  # {dunya} and {dron} are filled in
        "bilgi_konusu": (METIN, None),
        "saat_konusu": (METIN, None),
    },
    "picamera2": {
        "genislik": (TAM, _aralik(1, 10000)),
        "yukseklik": (TAM, _aralik(1, 10000)),
        "kare_hizi": (SAYI, _aralik(1, 120)),
        "renk_sirasi": (METIN, _secenek(*RENK_SIRALARI)),
    },
    "video": {
        "dosya": (METIN, None),
        "her_kare": (BOOL, None),
        "kare_hizi": ((*SAYI, type(None)), None),  # None: the file's own frame rate
    },
    # playback of a trial folder (spec §20): its video on the sim clock of its frames
    "kayittan": {
        "klasor": (METIN, None),  # the trial folder (read only)
        "hiz": (METIN, _secenek("gercek", "kare")),  # real time | every frame in order
        "bitince": (METIN, _secenek("bekle", "cik")),  # after the last frame: wait | end the run
        "duraklat": (BOOL, None),  # start paused on the first frame
    },
}
# m08: the fields of the two model kinds (spec requirements 2, 3 and 6)
_MODEL_ALANLARI: dict[str, tuple] = {
    "model": (METIN, None),  # the model file (outside the repository: rule 9)
    "guven": (SAYI, _aralik(0.05, 0.95)),  # the confidence threshold; changes live (vision_ayar)
    "sinif": ((*TAM, type(None)), _aralik(0, 100000)),  # null: the class rule of yolo_cikti
    "is_parcacigi": (TAM, _aralik(1, 64)),  # threads of OpenCV / torch
    "baslama_s": (SAYI, _aralik(0.1, 300)),  # load + trial inference at most this long
    "sha256": (METIN, _sha256),  # of the model file when the preset was saved (spec §30)
}
# a user's block file (spec §30): its path, its AYARLAR values, its sha256 when the preset was saved
_DOSYA_ALANLARI: dict[str, tuple] = {
    "yol": (METIN, None),
    "ayarlar": (SOZLUK, _ayar_degerleri),
    "sha256": (METIN, _sha256),
}
ALGILAYICI_ALANLARI: dict[str, dict[str, tuple]] = {
    "kusursuz_kutu": {"gorunen_esigi": (SAYI, _aralik(0.05, 1.0))},
    "dosya": {
        **_DOSYA_ALANLARI,
        "deneme_s": (SAYI, _aralik(0.1, 120)),
        "baslama_s": (SAYI, _aralik(0.1, 300)),
    },
    # null giris: the size written in the ONNX file, else 384 x 640
    "opencv_onnx": {**_MODEL_ALANLARI, "giris": ((list, type(None)), _giris)},
    "ultralytics_pt": {**_MODEL_ALANLARI, "imgsz": (TAM, _aralik(32, 4096))},
}
SECICI_ALANLARI: dict[str, dict[str, tuple]] = {"en_guvenli": {}, "dosya": dict(_DOSYA_ALANLARI)}
YON_ALANLARI: dict[str, dict[str, tuple]] = {
    "govde_dogrultusu": {},
    "sim_gercek_yon": {},  # the true direction of the sim (open blocks, spec §16)
    "dosya": dict(_DOSYA_ALANLARI),
}
TURLER: dict[str, dict[str, dict[str, tuple]]] = {
    "kare_kaynagi": KAYNAK_ALANLARI,
    "algilayici": ALGILAYICI_ALANLARI,
    "hedef_secici": SECICI_ALANLARI,
    "pikselden_yon": YON_ALANLARI,
}

SEMA: dict[str, Any] = {
    "ad": (METIN, None),
    "aciklama": (METIN, _tek_satir),  # one Turkish line for the preset list (spec §18)
    "profil": (METIN, None),
    "kip": (METIN, _secenek(*KIPLER)),
    # the kinds: checked by TURLER after the merge
    "kare_kaynagi": "turlu",
    "algilayici": "turlu",
    "hedef_secici": "turlu",
    "pikselden_yon": "turlu",
    "izinli_kaynaklar": (LISTE, _metinler),
    "izinli_algilayicilar": (LISTE, _metinler),
    "kamera_profili": (METIN, None),  # m10's camera profile (config/kamera/*.yaml)
    # the cameras the source may have (sim: 1920x1080 and 2304x1296); the chain takes the one the
    # frames come from (camera_info, a record's card), the first is kamera_profili's default
    "kamera_profilleri": (LISTE, _metinler),
    "kusursuz_kutu": {  # null: no perfect box in this profile (pi)
        None: True,
        "konu": (METIN, None),
        "bekleme_ms": (SAYI, _aralik(0, 1000)),
    },
    "bozucu": {"gecikme_ms": (SAYI, _aralik(0, 1000)), "her": (TAM, _aralik(1, 30))},
    "bozucu_izni": (BOOL, None),
    "gonderici": {
        "en_eski_s": (SAYI, _aralik(0.01, 5.0)),
        "yok_bekletme_s": (SAYI, _aralik(0, 1.0)),  # optional, a trial: see dongu.py, "bekle"
    },
    "mavlink": {
        "baglanti": (METIN, None),
        "baud": (TAM, _aralik(1200, 4_000_000)),
        "golgede_dinle": (BOOL, None),
        "kalp_atisi_bekle_s": (SAYI, _aralik(0.1, 60)),
        "susma_s": (SAYI, _aralik(0, 5)),
    },
    "takas_kilidi": (METIN, _secenek(*TAKAS_KILITLERI)),
    "durum": {"adresler": (LISTE, _adresler)},
    "komut": {"adres": (METIN, _adres)},
    "kayit": {
        "kok": (METIN, None),
        "klasor": ((*METIN, type(None)), None),
        "karsilastirma": (METIN, None),  # the root of the comparisons on a record (spec §24)
    },
    "golge": {
        "uyari_deg": (SAYI, _aralik(0.01, 90)),
        "pencere_s": (SAYI, _aralik(0.5, 600)),
        "en_az": (TAM, _aralik(1, 100000)),
    },
}

# Below the profile. The profile files still write their values out (they are the documentation).
VARSAYILAN: dict[str, Any] = {
    "kip": "golge",
    "hedef_secici": {"tur": "en_guvenli"},
    "pikselden_yon": {"tur": "govde_dogrultusu"},
    "kusursuz_kutu": None,
    "bozucu": {"gecikme_ms": 0, "her": 1},
    "bozucu_izni": False,
    "gonderici": {"en_eski_s": 0.5},
    "mavlink": {
        "baud": 921600,
        "golgede_dinle": False,
        "kalp_atisi_bekle_s": 5.0,
        "susma_s": 0.6,  # The follow mode forgets the old counter after 0.5 s of silence
    },
    "takas_kilidi": "yok",
    "durum": {"adresler": ["127.0.0.1:5610"]},
    "komut": {"adres": "127.0.0.1:5611"},
    "kayit": {
        "kok": "~/auto-follow-kayitlar/vision",
        "klasor": None,
        "karsilastirma": "~/auto-follow-kayitlar/karsilastirmalar",
    },
    "golge": {"uyari_deg": 1.0, "pencere_s": 10.0, "en_az": 10},
}
# Per kind, the values a section gets when the files do not give them.
TUR_VARSAYILAN: dict[str, dict[str, dict[str, Any]]] = {
    "kare_kaynagi": {
        "video": {"her_kare": False, "kare_hizi": None},
        "kayittan": {"hiz": "gercek", "bitince": "bekle", "duraklat": False},
        "picamera2": {"renk_sirasi": "RGB"},
    },
    "algilayici": {
        "kusursuz_kutu": {"gorunen_esigi": 0.5},  # sim-yon's rule: at least half of the person
        "dosya": {"deneme_s": 10.0, "baslama_s": 20.0},
        "opencv_onnx": {
            "guven": 0.25,
            "sinif": None,
            "is_parcacigi": 4,
            "baslama_s": 20.0,
            "giris": None,
        },
        "ultralytics_pt": {
            "guven": 0.25,
            "sinif": None,
            "is_parcacigi": 4,
            "baslama_s": 30.0,
            "imgsz": 640,
        },
    },
}
# fields of a kind a section may leave out (the others the files or the defaults must give)
ISTEGE_BAGLI = ("ayarlar", "sha256")
ZORUNLU = ("ad", "profil", "kare_kaynagi", "algilayici", "kamera_profili", "mavlink.baglanti")
# Fields that are paths: relative ones are relative to the repository root (see module docstring).
YOLLAR = ("kamera_profili", "kayit.kok", "kayit.klasor", "kayit.karsilastirma")
TURLU_YOLLAR = {
    "kare_kaynagi": ("dosya", "klasor"),
    "algilayici": ("yol", "model"),
    "hedef_secici": ("yol",),
    "pikselden_yon": ("yol",),
}


# --- The repository -------------------------------------------------------------------------------


def depo_koku() -> Path:
    """The root of this Vision repository: the folder above src/ that has config/ (an editable
    install of the repository; a copy of the package elsewhere has no recipes)."""
    kok = Path(__file__).resolve().parents[3]
    if not (kok / "config").is_dir() or not (kok / "pyproject.toml").is_file():
        raise TarifError(
            f"Vision deposunun config/ klasörü bulunamadı ({kok}); paket depodan "
            "'pip install -e . --no-deps' ile kurulmalı"
        )
    return kok


def tarif_klasoru() -> Path:
    """config/tarifler/ of the repository."""
    return depo_koku() / "config" / "tarifler"


def tarif_listesi() -> list[str]:
    """The names of the recipes in git (config/tarifler/*.yaml), sorted."""
    return sorted(p.stem for p in tarif_klasoru().glob("*.yaml"))


# the user's own presets (Farklı kaydet, spec §30-§31): outside the repository, "~" at call time
KENDI_TARIF_KLASORU = "~/auto-follow-kayitlar/tarifler"
ESKI_KENDI_TARIF_KLASORU = "~/auto_follow_kayitlar/tarifler"  # of before 23.12.2026: only read


def kendi_tarif_klasoru() -> Path:
    """~/auto-follow-kayitlar/tarifler/, where the user's own presets are written ("~" expanded
    now: the tests give a HOME of their own)."""
    return Path(os.path.expanduser(KENDI_TARIF_KLASORU))


def kendi_tarif_klasorleri() -> tuple[Path, Path]:
    """The folders the user's own presets are read from: today's, then the one of before."""
    return kendi_tarif_klasoru(), Path(os.path.expanduser(ESKI_KENDI_TARIF_KLASORU))


def kendi_tarif_yollari() -> dict[str, Path]:
    """name -> file of the user's own presets, by name (today's folder first)."""
    yollar: dict[str, Path] = {}
    for klasor in kendi_tarif_klasorleri():
        for yol in klasor.glob("*.yaml"):
            yollar.setdefault(yol.stem, yol)
    return dict(sorted(yollar.items()))


def kendi_tarif_listesi() -> list[str]:
    """The names of the user's own presets, sorted (none when the folders are missing)."""
    return list(kendi_tarif_yollari())


def tarif_aciklamalari() -> dict[str, str]:
    """name -> the one-line aciklama of every recipe in git ("" without one or if unreadable)."""
    aciklamalar = {}
    for ad in tarif_listesi():
        try:
            aciklamalar[ad] = dosya_oku(tarif_klasoru() / f"{ad}.yaml").get("aciklama", "")
        except TarifError:
            aciklamalar[ad] = ""
    return aciklamalar


def tarif_bul(ad_ya_da_yol: str) -> Path:
    """A recipe by its name, first in config/tarifler/ (git, the same on every machine), then in
    the user's own (kendi_tarif_yollari; spec §31: a name means the same thing everywhere, so git
    comes first), then as an old name of git's (ESKI_TARIF_ADLARI), or by a path (it has a "/" or
    ends in .yaml / .yml; relative to the current folder)."""
    if "/" in ad_ya_da_yol or ad_ya_da_yol.endswith((".yaml", ".yml")):
        yol = Path(ad_ya_da_yol).expanduser()
        if not yol.is_file():
            raise TarifError(f"'{ad_ya_da_yol}' dosyası yok")
        return yol.resolve()
    yol = tarif_klasoru() / f"{ad_ya_da_yol}.yaml"
    if yol.is_file():
        return yol
    kendi = kendi_tarif_yollari()
    if ad_ya_da_yol in kendi:
        return kendi[ad_ya_da_yol]
    if ad_ya_da_yol in ESKI_TARIF_ADLARI:
        return tarif_klasoru() / f"{ESKI_TARIF_ADLARI[ad_ya_da_yol]}.yaml"
    ek = f"; kişisel preset'ler: {', '.join(kendi)}" if kendi else ""
    raise TarifError(
        f"'{ad_ya_da_yol}' adında preset yok. "
        f"Preset'ler: {', '.join(tarif_listesi()) or '(yok)'}{ek}"
    )


def depo_yolu(deger: str) -> str:
    """A path of a recipe or profile: "~" expanded, relative ones under the repository root."""
    yol = Path(os.path.expanduser(deger))
    return str(yol if yol.is_absolute() else depo_koku() / yol)


def adres_coz(adres: Any) -> tuple[str, int]:
    """'host:port' -> (host); TarifError when it is not one."""
    if not isinstance(adres, str) or adres.count(":") != 1:
        raise TarifError(f"adres 'makine:port' olmalı, verilen: {adres!r}")
    makine, kapi = adres.split(":")
    if not makine or not kapi.isdigit() or not 0 < int(kapi) < 65536:
        raise TarifError(f"adres 'makine:port' olmalı (port 1–65535), verilen: {adres!r}")
    return makine, int(kapi)


# --- Reading and checking -------------------------------------------------------------------------


def _yaml_oku(yol: Path) -> Any:
    try:
        with yol.open(encoding="utf-8") as f:
            return yaml.safe_load(f)
    except yaml.YAMLError as hata:
        raise TarifError(f"{yol}: geçerli YAML değil: {hata}") from hata
    except UnicodeDecodeError as hata:  # saved on Windows as cp1254
        raise TarifError(f"{yol}: UTF-8 değil; düzenleyicide UTF-8 olarak kaydet") from hata
    except OSError as hata:
        raise TarifError(f"{yol}: okunamadı: {hata}") from hata


def _tur_adi(turler: tuple) -> str:
    """The kinds of a field in Turkish, for the error messages."""
    adlar: list[str] = []
    for tur in turler:
        if tur in (int, float):
            ad = "sayı" if float in turler else "tam sayı"
        else:
            ad = {str: "metin", bool: "true/false", list: "liste", dict: "sözlük"}.get(
                tur, "boş (null)"
            )
        if ad not in adlar:
            adlar.append(ad)
    return " ya da ".join(adlar)


def _alan_denetle(dosya: str, yol: str, deger: Any, tanim: tuple) -> None:
    turler, denetim = tanim
    # bool is an int in Python: it is accepted only where a bool is asked for
    dogru_tur = isinstance(deger, turler) and (not isinstance(deger, bool) or bool in turler)
    if not dogru_tur:
        raise TarifError(f"{dosya}: {yol} {_tur_adi(turler)} olmalı, verilen: {deger!r}")
    if deger is not None and denetim is not None:
        neden = denetim(deger)
        if neden is not None:
            raise TarifError(f"{dosya}: {yol} {neden}, verilen: {deger!r}")


def _bolum_denetle(dosya: str, on_ek: str, veri: Any, sema: Mapping[str, Any]) -> None:
    if veri is None and sema.get(None):
        return
    if not isinstance(veri, dict):
        ad = on_ek.rstrip(".") or "dosya"
        raise TarifError(f"{dosya}: {ad} 'anahtar: değer' bölümü olmalı, verilen: {veri!r}")
    izinli = [k for k in sema if k is not None]
    for anahtar, deger in veri.items():
        yol = f"{on_ek}{anahtar}"
        if anahtar not in sema or anahtar is None:
            raise TarifError(f"{dosya}: {yol} bilinmeyen anahtar; izinli: {', '.join(izinli)}")
        tanim = sema[anahtar]
        if tanim == "turlu":
            _turlu_denetle(dosya, yol, deger, TURLER[anahtar], tur_zorunlu=False)
        elif isinstance(tanim, dict):
            _bolum_denetle(dosya, f"{yol}.", deger, tanim)
        else:
            _alan_denetle(dosya, yol, deger, tanim)


def _turlu_denetle(
    dosya: str, yol: str, veri: Any, turler: Mapping[str, dict], tur_zorunlu: bool
) -> None:
    """A section with a kind: its "tur" must be one of turler, its other keys those of that kind
    (or, without a kind in this file, those of any kind: the kind comes from another file)."""
    if not isinstance(veri, dict):
        raise TarifError(f"{dosya}: {yol} 'anahtar: değer' bölümü olmalı, verilen: {veri!r}")
    tur = veri.get("tur")
    if tur is None:
        if tur_zorunlu:
            raise TarifError(f"{dosya}: {yol}.tur eksik; türler: {', '.join(turler)}")
        alanlar = {k: v for alt in turler.values() for k, v in alt.items()}
    elif tur not in turler:
        raise TarifError(f"{dosya}: {yol}.tur bilinmiyor: {tur!r}; türler: {', '.join(turler)}")
    else:
        alanlar = turler[tur]
    for anahtar, deger in veri.items():
        if anahtar == "tur":
            continue
        if anahtar not in alanlar:
            izinli = ", ".join(["tur", *alanlar]) if tur else "tur ve türlerin alanları"
            raise TarifError(f"{dosya}: {yol}.{anahtar} bilinmeyen anahtar; izinli: {izinli}")
        _alan_denetle(dosya, f"{yol}.{anahtar}", deger, alanlar[anahtar])


def _kisa_bicim(veri: dict[str, Any]) -> dict[str, Any]:
    """`hedef_secici: en_guvenli` is short for `hedef_secici: {tur: en_guvenli}` (any kind); an
    old name of a kind is read as today's."""
    veri = dict(veri)
    for bolum in TURLU_BOLUMLER:
        if isinstance(veri.get(bolum), str):
            veri[bolum] = {"tur": veri[bolum]}
        if isinstance(veri.get(bolum), dict) and "tur" in veri[bolum]:
            veri[bolum] = {**veri[bolum], "tur": yeni_tur(bolum, veri[bolum]["tur"])}
    return veri


def dosya_oku(yol: Path, profil_mi: bool = False) -> dict[str, Any]:
    """A recipe or profile file, checked against the schema. A design trial recipe (its chain part
    under vision_zinciri:) gives only that part, with golge_kipi as kip."""
    veri = _yaml_oku(yol)
    if veri is None:
        veri = {}
    if not isinstance(veri, dict):
        raise TarifError(f"{yol}: 'anahtar: değer' biçiminde olmalı")
    if not profil_mi and "vision_zinciri" in veri:
        kok = veri
        veri = kok["vision_zinciri"]
        if not isinstance(veri, dict):
            raise TarifError(f"{yol}: vision_zinciri 'anahtar: değer' bölümü olmalı")
        veri = dict(veri)
        if "golge_kipi" in kok:
            if not isinstance(kok["golge_kipi"], bool):
                raise TarifError(
                    f"{yol}: golge_kipi true/false olmalı, verilen: {kok['golge_kipi']!r}"
                )
            veri.setdefault("kip", "golge" if kok["golge_kipi"] else "etkin")
        if isinstance(kok.get("ad"), str):
            veri.setdefault("ad", kok["ad"])
    veri = _kisa_bicim(veri)
    _bolum_denetle(str(yol), "", veri, SEMA)
    return veri


def birlestir(alt: Mapping[str, Any], ust: Mapping[str, Any]) -> dict[str, Any]:
    """ust over alt: sections merged key by key; a kinded section of another kind replaces it."""
    sonuc = copy.deepcopy(dict(alt))
    for anahtar, deger in ust.items():
        eski = sonuc.get(anahtar)
        if isinstance(eski, dict) and isinstance(deger, dict):
            farkli_tur = (
                anahtar in TURLU_BOLUMLER
                and "tur" in deger
                and "tur" in eski
                and deger["tur"] != eski["tur"]
            )
            sonuc[anahtar] = copy.deepcopy(deger) if farkli_tur else birlestir(eski, deger)
        else:
            sonuc[anahtar] = copy.deepcopy(deger)
    return sonuc


def _al(veri: Mapping[str, Any], yol: str) -> Any:
    for parca in yol.split("."):
        if not isinstance(veri, Mapping) or parca not in veri:
            return None
        veri = veri[parca]
    return veri


def _koy(veri: dict[str, Any], yol: str, deger: Any) -> None:
    *ust, son = yol.split(".")
    for parca in ust:
        veri = veri.setdefault(parca, {})
    veri[son] = deger


@dataclass(frozen=True)
class KomutSatiri:
    """The three things the command line may override (None: not given)."""

    etkin: bool = False
    profil: str | None = None
    kayit: str | None = None  # a folder, relative to the current folder


def profil_yolu(ad: str) -> Path:
    """config/profil/<ad>.yaml of the repository."""
    yol = depo_koku() / "config" / "profil" / f"{ad}.yaml"
    if not yol.is_file():
        adlar = sorted(p.stem for p in yol.parent.glob("*.yaml"))
        raise TarifError(f"'{ad}' adında profil yok. Profiller: {', '.join(adlar)}")
    return yol


def ayar_kur(tarif_yolu: Path, komut_satiri: KomutSatiri | None = None) -> dict[str, Any]:
    """The final settings of a run: defaults < profile < recipe < command line, checked, with every
    path made absolute. Raises TarifError. dosyalar.tarif_sha256: the recipe file's sha256, taken
    before it is read (a change in between shows as a change at Kaydet, never as the file read:
    spec §30)."""
    try:
        sha256 = hashlib.sha256(Path(tarif_yolu).read_bytes()).hexdigest()
    except OSError:
        sha256 = None  # dosya_oku says why in Turkish
    ayar = ayar_kur_veriden(dosya_oku(tarif_yolu), tarif_yolu, komut_satiri)
    ayar["dosyalar"]["tarif_sha256"] = sha256
    return ayar


def veri_denetle(veri: dict[str, Any], kaynak: Path) -> dict[str, Any]:
    """A recipe made in code (the playback of a trial folder, spec §22) against the same schema as
    a file; kaynak names it in the messages."""
    veri = _kisa_bicim(veri)
    _bolum_denetle(str(kaynak), "", veri, SEMA)
    return veri


def ayar_kur_veriden(
    tarif: dict[str, Any], tarif_yolu: Path, komut_satiri: KomutSatiri | None = None
) -> dict[str, Any]:
    """ayar_kur for a recipe already read and checked (dosya_oku or veri_denetle)."""
    komut_satiri = komut_satiri or KomutSatiri()
    tarif = dict(tarif)
    tarif.setdefault("ad", tarif_yolu.stem)
    profil_adi = komut_satiri.profil or tarif.get("profil") or "sim"
    profil_dosyasi = profil_yolu(profil_adi)
    profil = dosya_oku(profil_dosyasi, profil_mi=True)
    ayar = birlestir(birlestir(VARSAYILAN, profil), tarif)
    ayar["profil"] = profil_adi
    if komut_satiri.etkin:
        ayar["kip"] = "etkin"
    if komut_satiri.kayit is not None:
        ayar["kayit"]["klasor"] = str(Path(komut_satiri.kayit).expanduser().resolve())

    for alan in ZORUNLU:
        if _al(ayar, alan) is None:
            raise TarifError(
                f"{tarif_yolu}: {alan} eksik (ne preset'te ne '{profil_adi}' profilinde var)"
            )
    for bolum, turler in TURLER.items():
        _turlu_denetle(f"{tarif_yolu} + {profil_adi} profili", bolum, ayar[bolum], turler, True)
    _profil_kurallari(ayar, tarif_yolu)
    for bolum, turler in TURLER.items():
        veri = ayar[bolum]
        ayar[bolum] = {**TUR_VARSAYILAN.get(bolum, {}).get(veri["tur"], {}), **veri}
        gerekli = [k for k in turler[veri["tur"]] if k not in ayar[bolum] and k not in ISTEGE_BAGLI]
        if gerekli:
            raise TarifError(
                f"{tarif_yolu}: {bolum} ({veri['tur']}) için eksik: {', '.join(gerekli)}"
            )
    for alan in YOLLAR:
        deger = _al(ayar, alan)
        if isinstance(deger, str):
            _koy(ayar, alan, depo_yolu(deger))
    if isinstance(ayar.get("kamera_profilleri"), list):
        ayar["kamera_profilleri"] = [depo_yolu(y) for y in ayar["kamera_profilleri"]]
    for bolum, alanlar in TURLU_YOLLAR.items():
        for alan in alanlar:
            if isinstance(ayar[bolum].get(alan), str):
                ayar[bolum][alan] = depo_yolu(ayar[bolum][alan])
    ayar["dosyalar"] = {"tarif": str(tarif_yolu), "profil": str(profil_dosyasi)}
    return ayar


def _profil_kurallari(ayar: dict[str, Any], tarif_yolu: Path) -> None:
    """What the profile allows: the kind of the frame source and of the detector, the disturber."""
    profil = ayar["profil"]
    kaynak = ayar["kare_kaynagi"]["tur"]
    if "izinli_kaynaklar" in ayar and kaynak not in ayar["izinli_kaynaklar"]:
        raise TarifError(
            f"{tarif_yolu}: '{kaynak}' kare kaynağı '{profil}' profilinde yok; izinli: "
            f"{', '.join(ayar['izinli_kaynaklar'])}"
        )
    algilayici = ayar["algilayici"]["tur"]
    if "izinli_algilayicilar" in ayar and algilayici not in ayar["izinli_algilayicilar"]:
        raise TarifError(
            f"{tarif_yolu}: '{algilayici}' algılayıcısı '{profil}' profilinde kullanılamaz; "
            f"izinli: {', '.join(ayar['izinli_algilayicilar'])}"
        )
    if algilayici == "kusursuz_kutu" and ayar["kusursuz_kutu"] is None:
        raise TarifError(
            f"{tarif_yolu}: ground truth kutusu yalnız simde var ('{profil}' profilinde topic yok)"
        )
    if ayar["pikselden_yon"]["tur"] == "sim_gercek_yon" and ayar["kusursuz_kutu"] is None:
        raise TarifError(
            f"{tarif_yolu}: ground truth yönü yalnız simde var ('{profil}' profilinde topic yok)"
        )
    bozucu = ayar["bozucu"]
    if not ayar["bozucu_izni"] and (bozucu["gecikme_ms"] != 0 or bozucu["her"] != 1):
        raise TarifError(
            f"{tarif_yolu}: bozucu '{profil}' profilinde kapalı: gecikme_ms 0 ve her 1 olmalı"
        )
