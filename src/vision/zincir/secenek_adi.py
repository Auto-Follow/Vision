"""Command line options by their old names: a renamed option goes on working and says its new name.
The names of before 23.12.2026 go after the next tag (tez-sitl-*): m20 spec "Adlandırma düzeni".
"""

import argparse
import sys
from typing import Any


class _EskiAd(argparse.Action):
    """The old name of an option: does what the option does and says its new name."""

    def __init__(self, option_strings: list[str], dest: str, asil: Any = None, **ayar: Any) -> None:
        super().__init__(option_strings, dest, **ayar)
        self.asil = asil

    def __call__(
        self,
        parser: argparse.ArgumentParser,
        namespace: argparse.Namespace,
        values: Any,
        option_string: str | None = None,
    ) -> None:
        yeni = self.asil.option_strings[0]
        print(
            f"Not: {option_string} seçeneğinin yeni adı {yeni}; eskisi bir süre daha çalışır.",
            file=sys.stderr,
            flush=True,
        )
        self.asil(parser, namespace, values, option_string)


def eski_ad(ayristirici: Any, eski: str, asil: argparse.Action) -> None:
    """ayristirici (a parser or a group) also takes the option asil by the name eski, which is not
    in --help."""
    ayristirici.add_argument(
        eski,
        dest=asil.dest,
        type=asil.type,
        choices=asil.choices,
        action=_EskiAd,
        asil=asil,
        default=argparse.SUPPRESS,
        help=argparse.SUPPRESS,
    )
