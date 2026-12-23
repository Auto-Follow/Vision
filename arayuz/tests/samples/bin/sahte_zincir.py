#!/usr/bin/env python3
"""Stand-in for the Vision chain in the interface's scenarios: the settings channel's other end.

It starts the interface (the command after "--"), sends it the status packet ten times a second as
the chain does, answers its requests over UDP (Vision m12, komut.py) and ends when the interface
ends: nothing is left running. It is not the chain: no camera, no model, no PX4; what it answers is
in a rules file. The texts of the refusals there are the chain's own (Vision m12, dongu.py).

    sahte_zincir.py <rules.json> [--uretilen <folder>] [--calisma <folder>]
        -- <interface> <its arguments...>

The ports are the interface's own --durum-port and --ayar-adresi. In the rules, the status and the
interface's arguments "@CALISMA@" is the work folder (--calisma, else a temporary one that is
deleted at the end), "@SENARYO@" the scenario file's folder (the scenario's "scenarioDir") and
"@URETILEN@" the samples made at test time in the build folder (--uretilen: AF_MADE_DATA, e.g. the
sample trial with its kamera.mkv, never in the repository).

The rules file: {"durum_dosyasi": "<status json, relative to the rules file>", "durum": {fields
merged into it}, "klasorler": [folders to make first], "kurallar": [rule, ...]}. The rules are used
in order, once each:
    "istek":    the fields the request must have, all of them but "no"
    "cevap":    the answer's fields (null: no answer at all, a chain that hangs)
    "yaz":      {file: text} written before the answer
    "bagla":    {link: folder}: the folder is made, the link points at it (an old link is replaced)
    "sil":      [link or file, ...]: removed (a program ends, sim_kayit removes denemeler/aktif)
    "durum":    fields merged into the status packet (from then on)
    "gecikme":  seconds until the answer goes (a slow block or model); the status goes on meanwhile
    "son_paket": true: one more status packet first, before the rule's changes (a stopping chain's)
    "sus":      seconds without a status packet and with the settings channel closed (a chain that
                started opens both together): a request of the chain's own is lost meanwhile
A request whose "komut" starts with "sinama_" is not the chain's: it is how a scenario asks for
what somebody else does outside the interface (an editor saves a file, sim_kayit makes a folder).

Exit code: the interface's; 1 when a request came that the next rule does not expect or when a rule
was left; 2 when it could not start; 124 when the interface did not end in time.
"""

import argparse
import json
import os
import socket
import subprocess
import sys
import tempfile
import time
from collections.abc import Callable
from pathlib import Path
from typing import Any

STATUS_EVERY_S = 0.1
MOST_S = 80.0  # under the scenarios' ctest TIMEOUT (90 s): the interface is ended, not orphaned


def merge(into: dict[str, Any], fields: dict[str, Any]) -> None:
    """Writes fields over into, dictionaries inside each other too."""
    for key, value in fields.items():
        if isinstance(value, dict) and isinstance(into.get(key), dict):
            merge(into[key], value)
        else:
            into[key] = value


def replace_link(link: Path, folder: Path) -> None:
    """Points link at folder, as sim_kayit does with denemeler/aktif (in one step)."""
    folder.mkdir(parents=True, exist_ok=True)
    new = link.with_name(link.name + ".yeni")
    new.unlink(missing_ok=True)
    new.symlink_to(folder)
    os.replace(new, link)


class FakeChain:
    """The settings channel's other end and the status packets."""

    def __init__(
        self, rules: dict[str, Any], status: dict[str, Any], send: Callable[[bytes], object]
    ) -> None:
        self.rules = list(rules["kurallar"])
        self.status = status
        self.send = send  # sends one datagram to the interface's status port
        self.problems: list[str] = []
        self.later: list[tuple[float, dict[str, Any], Any]] = []  # "gecikme": (when, answer, to)
        self.quiet_until = 0.0  # time.monotonic() before which the chain is not up yet ("sus")

    def quiet(self) -> bool:
        """Whether the chain has not opened its status and settings channel yet."""
        return time.monotonic() < self.quiet_until

    def send_status(self) -> None:
        """Sends the status packet as it is now."""
        self.send(json.dumps(self.status, ensure_ascii=False).encode())

    def answer(self, request: dict[str, Any], sender: Any) -> dict[str, Any] | None:
        """The next rule's answer (None: none, or a late one kept for due()); a request it does not
        expect is refused and noted, one sent before the chain opened its channel is lost (None) and
        noted."""
        fields = {k: v for k, v in request.items() if k != "no"}
        print(f"sahte zincir: istek {json.dumps(fields, ensure_ascii=False)}", flush=True)
        if self.quiet() and not str(fields.get("komut", "")).startswith("sinama_"):
            self.problems.append(f"istek zincir kanalını açmadan geldi, kayboldu: {fields}")
            return None
        if not self.rules or self.rules[0]["istek"] != fields:
            expected = self.rules[0]["istek"] if self.rules else "hiçbiri"
            self.problems.append(f"beklenmeyen istek {fields} (beklenen: {expected})")
            return {
                "no": request.get("no"),
                "tamam": False,
                "mesaj": "sahte zincir: beklenmeyen istek",
            }
        rule = self.rules.pop(0)
        if rule.get("son_paket"):
            self.send_status()
        for file, text in rule.get("yaz", {}).items():
            Path(file).parent.mkdir(parents=True, exist_ok=True)
            Path(file).write_text(text, encoding="utf-8")
        for link, folder in rule.get("bagla", {}).items():
            replace_link(Path(link), Path(folder))
        for gone in rule.get("sil", []):
            Path(gone).unlink(missing_ok=True)
        merge(self.status, rule.get("durum", {}))
        if "sus" in rule:
            self.quiet_until = time.monotonic() + float(rule["sus"])
        if rule["cevap"] is None:
            return None
        answer = {**rule["cevap"], "no": request.get("no")}
        if "gecikme" in rule:
            self.later.append((time.monotonic() + float(rule["gecikme"]), answer, sender))
            return None
        return answer

    def due(self) -> list[tuple[dict[str, Any], Any]]:
        """The late answers whose time has come."""
        now = time.monotonic()
        ready = [(answer, sender) for at, answer, sender in self.later if at <= now]
        self.later = [entry for entry in self.later if entry[0] > now]
        return ready


def port_of(arguments: list[str], name: str) -> int:
    """The port in the last "<name> [<ip>:]<port>" of the interface's arguments."""
    last = len(arguments) - 1 - arguments[::-1].index(name)
    return int(arguments[last + 1].rsplit(":", 1)[-1])


def run(rules_file: Path, work: str, made: str, command: list[str]) -> int:
    """Runs the interface with the stand-in chain; the exit code."""

    scenario = Path(command[command.index("--senaryo") + 1]).absolute().parent

    def filled(text: str) -> str:
        return (
            text.replace("@CALISMA@", work)
            .replace("@SENARYO@", str(scenario))
            .replace("@URETILEN@", made)
        )

    rules = json.loads(filled(rules_file.read_text(encoding="utf-8")))
    status_file = rules_file.parent / rules["durum_dosyasi"]
    status = json.loads(filled(status_file.read_text(encoding="utf-8")))
    merge(status, rules.get("durum", {}))
    for folder in rules.get("klasorler", []):
        Path(folder).mkdir(parents=True, exist_ok=True)
    command = [filled(c) for c in command]
    to_interface = ("127.0.0.1", port_of(command, "--durum-port"))

    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as channel:
        channel.bind(("127.0.0.1", port_of(command, "--ayar-adresi")))
        channel.settimeout(STATUS_EVERY_S / 2)
        chain = FakeChain(rules, status, lambda packet: channel.sendto(packet, to_interface))
        interface = subprocess.Popen(command)
        end, next_status = time.monotonic() + MOST_S, 0.0
        try:
            while interface.poll() is None:
                now = time.monotonic()
                if now > end:
                    print(f"HATA: arayüz {MOST_S:g} sn'de bitmedi", flush=True)
                    return 124
                if now >= next_status and not chain.quiet():
                    chain.send_status()
                    next_status = now + STATUS_EVERY_S
                for late, to in chain.due():
                    channel.sendto(json.dumps(late, ensure_ascii=False).encode(), to)
                try:
                    data, sender = channel.recvfrom(65507)
                except TimeoutError:
                    continue
                answer = chain.answer(json.loads(data), sender)
                if answer is not None:
                    channel.sendto(json.dumps(answer, ensure_ascii=False).encode(), sender)
        finally:
            if interface.poll() is None:
                interface.kill()
                interface.wait()

    chain.problems += [f"gelmeyen istek {r['istek']}" for r in chain.rules]
    for problem in chain.problems:
        print(f"BAŞARISIZ (sahte zincir): {problem}", flush=True)
    return interface.returncode or (1 if chain.problems else 0)


def main() -> int:
    """Reads the command line."""
    split = sys.argv.index("--") if "--" in sys.argv else len(sys.argv)
    parser = argparse.ArgumentParser(description="Arayüz senaryoları için sahte Vision zinciri.")
    parser.add_argument("kurallar", type=Path)
    parser.add_argument("--calisma", type=Path)
    parser.add_argument("--uretilen", type=Path)
    options = parser.parse_args(sys.argv[1:split])
    command = sys.argv[split + 1 :]
    if not command:
        parser.error("'--' ve arayüzün komutu gerekli")
    made = str(options.uretilen) if options.uretilen is not None else "@URETILEN@"
    try:
        if options.calisma is not None:
            return run(options.kurallar, str(options.calisma), made, command)
        with tempfile.TemporaryDirectory(prefix="af_sahte_zincir_") as work:
            return run(options.kurallar, work, made, command)
    except (OSError, ValueError, KeyError) as error:
        print(f"HATA: sahte zincir çalışamadı: {error!r}", flush=True)
        return 2


if __name__ == "__main__":
    sys.exit(main())
