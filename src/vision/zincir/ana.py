"""The command vision_zinciri: runs the Vision chain of a trial recipe.

    vision_zinciri                       the recipes in git and how to use the command
    vision_zinciri <tarif>               a recipe of config/tarifler/ by its name, or a YAML path
    vision_zinciri <tarif> --etkin       starts in the active kip (AF_LOS is sent to PX4)

Only three things can be given on the command line (everything else is in the recipe): --etkin,
--profil sim|pi and --kayit <klasör>. Exit codes: 0 done, 1 the run failed, 2 the recipe cannot be
used. Without an installed entry point: ``python -m vision.zincir <tarif>`` from the src/ folder.
"""

import argparse
import sys
from typing import Any

from vision.zincir.tarif import KomutSatiri, TarifError, ayar_kur, tarif_bul, tarif_listesi

KOMUT = "vision_zinciri"


def _ayristirici() -> argparse.ArgumentParser:
    ayristirici = argparse.ArgumentParser(
        prog=KOMUT,
        description="Vision zinciri: deneme tarifindeki blokları çalıştırır (m12).",
    )
    ayristirici.add_argument(
        "tarif", nargs="?", help="tarifin adı (config/tarifler/) ya da YAML yolu"
    )
    ayristirici.add_argument(
        "--etkin", action="store_true", help="etkin kipte başla: AF_LOS gönderilir"
    )
    ayristirici.add_argument("--profil", help="tarifteki profilin yerine (sim | pi)")
    ayristirici.add_argument("--kayit", help="kayıt klasörü (4. adımın deneme klasörü)")
    return ayristirici


def kullanim() -> str:
    """The recipes and one line of usage, in Turkish."""
    return (
        f"Tarifler: {', '.join(tarif_listesi()) or '(yok)'}\n"
        f"Kullanım: {KOMUT} <tarif>   (etkin kip için sonuna --etkin)"
    )


def _ozet(ayar: dict[str, Any]) -> str:
    """What the chain will run, in two lines."""
    bloklar = " → ".join(
        ayar[bolum]["tur"]
        for bolum in ("kare_kaynagi", "algilayici", "hedef_secici", "pikselden_yon")
    )
    kip = (
        "etkin (AF_LOS gönderilir)"
        if ayar["kip"] == "etkin"
        else "gölge (PX4'e bir şey gönderilmez)"
    )
    return f"Tarif {ayar['ad']} ({ayar['profil']} profili): {bloklar}\nKip: {kip}"


def main(argv: list[str] | None = None) -> int:
    """The command vision_zinciri; returns the exit code."""
    argumanlar = _ayristirici().parse_args(argv)
    try:
        if argumanlar.tarif is None:
            print(kullanim(), flush=True)
            return 0
        ayar = ayar_kur(
            tarif_bul(argumanlar.tarif),
            KomutSatiri(etkin=argumanlar.etkin, profil=argumanlar.profil, kayit=argumanlar.kayit),
        )
    except TarifError as hata:
        print(f"HATA: {hata}", file=sys.stderr, flush=True)
        return 2
    print(_ozet(ayar), flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
