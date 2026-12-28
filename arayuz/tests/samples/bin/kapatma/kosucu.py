#!/usr/bin/env python3
"""Runs one scenario of the easy shutdown (05.12) with real stand-ins beside the interface.

The other scenarios read a fake /proc tree, to which no signal can go (ProcessFinder::signalKind).
Stopping things is what is tested here, so the interface reads the real /proc, in a Gazebo partition
of its own (GZ_PARTITION af_kapatma_<work folder>): it sees and signals only the stand-ins of this
run (sahte_govde.sh), never another program. Every stand-in, and everything the interface starts,
carries this run's mark (AF_SAHTE_ISARET) in its environment; at the end this runner looks for
marked processes, says which still run and stops them (SIGTERM, then SIGKILL), so a failed test
leaves nothing behind. It signals only its own child (the interface) and processes with its mark.

    kosucu.py --is <work folder> [options] -- <interface command...>

  --ac <spec>             a stand-in started before the interface (repeated): px4, gz,
                          zincir:<argument>, kayit:<name>, kutu, konum, kopru (sim_kutu_paylas,
                          sim_konum_paylas, sim_px4_kopru), oynatma (a second vision_zinciri, named
                          oynatma in the events: it plays a trial folder given relative to its own
                          working folder, after an option that takes a value), yon
                          (sim_yon_paylas, started from a terminal), qgc (QGroundControl:
                          argv[0] its AppImage, run by bash). "@baska" after it: in
                          another Gazebo partition, named <kind>_baska in the events (the
                          interface must never signal it)
  --inatci <a,b>          stand-ins that do not leave on Ctrl+C (only SIGTERM stops them)
  --gecikme <name>=<s>    seconds a stand-in takes to leave after Ctrl+C (repeated)
  --kalmali <a,b|hepsi>   stand-ins that must still run when the interface has left; every
                          other one must be gone
  --sira <a,b+c,...>      every stand-in of a group gets its first stop signal (SIGINT or
                          SIGTERM) after every stand-in of the group before it left
  --sinyalsiz <a,b>       stand-ins that must get no signal at all while the interface runs
  --olay "<name> <event>" must have happened (repeated), e.g. "zincir SIGTERM"
  --satir <text>          the interface must print it (repeated)
  --yok-satir <text>      the interface must not print it (repeated)
  --cikis <code>          the interface's exit code (default 0)
  --en-gec <s>            the interface must have left within this many seconds (default 80)
  --en-erken-sinyal <s>   the interface must have left this soon after the last SINYAL
  --dosyada <file>::<text>  the file must hold the text once the interface has left (repeated)

Lines the interface prints (a scenario's "print" steps) are orders:
  SAHTE_AC <spec>         start a stand-in now
  SAHTE_KAPAT <name>      Ctrl+C to that stand-in (PX4's window closed by hand: the sim closes by
                          itself)
  SINYAL <HUP|INT|TERM>   that signal to the interface (a closed terminal, Ctrl+C in it, kill)
"""

import argparse
import os
import queue
import re
import shutil
import signal
import subprocess
import sys
import threading
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
AUTOPILOT = HERE.parent.parent / "autopilot"  # samples/autopilot: an Autopilot folder for "Simi aç"
HELPERS = {"kutu": "sim_kutu_paylas", "konum": "sim_konum_paylas", "kopru": "sim_px4_kopru"}
QML_WARNINGS = ("Binding loop", "TypeError", "ReferenceError", "Unable to assign", "is not a type")
SIGNALS = {"HUP": signal.SIGHUP, "INT": signal.SIGINT, "TERM": signal.SIGTERM}


class Run:
    """One run: the stand-ins, the interface, what they said."""

    def __init__(self, arguments: argparse.Namespace) -> None:
        self.arguments = arguments
        self.work = Path(arguments.is_)
        self.folder = self.work / "sahte"
        shutil.rmtree(self.folder, ignore_errors=True)
        self.folder.mkdir(parents=True)
        (self.folder / "olaylar.txt").touch()
        self.mark = f"kapatma-{os.getpid()}-{time.time_ns()}"
        self.env = dict(os.environ)
        # the work folder's name and this runner's number: one scenario run from two build folders
        # at once (without the lock script) never shares a partition
        self.env["GZ_PARTITION"] = arguments.bolum or f"af_kapatma_{self.work.name}_{os.getpid()}"
        self.env["AF_SAHTE_ISARET"] = self.mark
        self.env["AF_SAHTE_KLASOR"] = str(self.folder)
        self.env["AF_SAHTE_INATCI"] = arguments.inatci
        for pair in arguments.gecikme:
            name, seconds = pair.split("=", 1)
            self.env[f"AF_SAHTE_GECIKME_{name}"] = seconds
        self.children: list[subprocess.Popen] = []
        self.output: list[str] = []
        self.failures: list[str] = []
        self.last_signal = -1.0

    def say(self, text: str) -> None:
        print(f"koşucu: {text}", flush=True)

    def fail(self, text: str) -> None:
        self.failures.append(text)
        print(f"koşucu: BAŞARISIZ: {text}", flush=True)

    def start(self, spec: str) -> None:
        """A stand-in in a session of its own (as one started in a terminal), its output into the
        work folder."""
        kind, _, value = spec.partition(":")
        env = self.env
        cwd = None
        if spec.endswith("@baska"):
            kind, value = kind.removesuffix("@baska"), value.removesuffix("@baska")
            env = dict(self.env)
            env["GZ_PARTITION"] = self.env["GZ_PARTITION"] + "_baska"
            env["AF_SAHTE_AD_BASKA"] = kind + "_baska"
        if kind == "px4":
            command = [
                str(AUTOPILOT / "build/px4_sitl_default/bin/px4"),
                str(HERE / "sahte_px4"),
                "-i",
                "0",
            ]
            executable = "/bin/bash"  # argv[0] is PX4's path, as the process finder knows PX4
        elif kind == "gz":
            command, executable = (
                [str(HERE / "sahte_gz"), "gz", "sim", "-s", "-r", "duz_alan.sdf"],
                None,
            )
        elif kind == "zincir":
            command, executable = [str(HERE / "vision_zinciri"), value or "v01_onnx"], None
        elif kind == "oynatma":
            command, executable = (
                [str(HERE / "vision_zinciri"), "--taban", "v01_onnx", "kayitlar"],
                None,
            )
            cwd = HERE.parent.parent  # samples
            env = {**env, "AF_SAHTE_AD_BASKA": "oynatma"}
        elif kind == "kayit":
            command, executable = [str(HERE / "sim_kayit"), value or "deneme"], None
        elif kind in HELPERS:
            command, executable = [str(HERE / HELPERS[kind])], None
        elif kind == "yon":
            command, executable = [str(HERE / "sim_yon_paylas")], None
        elif kind == "qgc":
            # argv[0] is QGC's AppImage, as the process finder knows QGC; its short name stays bash
            command = [str(self.work / "QGroundControl.AppImage"), str(HERE / "sahte_qgc")]
            executable = "/bin/bash"
        else:
            self.fail(f"bilinmeyen sahte süreç: {spec}")
            return
        with (self.folder / f"{kind}.log").open("ab") as log:
            self.children.append(
                subprocess.Popen(
                    command,
                    executable=executable,
                    env=env,
                    cwd=cwd,
                    stdin=subprocess.DEVNULL,
                    stdout=log,
                    stderr=subprocess.STDOUT,
                    start_new_session=True,
                )
            )
        self.say(f"sahte {spec} başlatıldı")

    def events(self) -> list[tuple[float, str, str, int]]:
        """olaylar.txt: (time, name, event, pid)."""
        found = []
        for line in (self.folder / "olaylar.txt").read_text(encoding="utf-8").splitlines():
            parts = line.split()
            if len(parts) == 4:
                found.append((float(parts[0]), parts[1], parts[2], int(parts[3])))
        return found

    def marked(self) -> list[int]:
        """The processes that carry this run's mark (its stand-ins and what the interface started),
        not this one."""
        found = []
        mark = f"AF_SAHTE_ISARET={self.mark}".encode()
        for entry in Path("/proc").iterdir():
            if not entry.name.isdigit() or int(entry.name) == os.getpid():
                continue
            try:
                if mark in (entry / "environ").read_bytes().split(b"\0"):
                    found.append(int(entry.name))
            except OSError:
                continue
        return found

    def signal_stand_in(self, name: str, number: int) -> None:
        """A signal to a running stand-in of this run, found by its name in olaylar.txt and checked
        by its mark."""
        pids = {pid for _, n, event, pid in self.events() if n == name and event == "basladi"}
        sent = [pid for pid in pids if pid in self.marked()]
        for pid in sent:
            os.kill(pid, number)
        self.say(
            f"{name}: {signal.Signals(number).name} gönderildi ({sent})"
            if sent
            else f"{name} çalışmıyor"
        )

    def order(self, line: str, app: subprocess.Popen) -> None:
        """An order the scenario printed."""
        found = re.search(r"\b(SAHTE_AC|SAHTE_KAPAT|SINYAL) (\S+)", line)
        if found is None or line.startswith("koşucu:"):
            return
        word, value = found.groups()
        if word == "SAHTE_AC":
            self.start(value)
        elif word == "SAHTE_KAPAT":
            self.signal_stand_in(value, signal.SIGINT)
        elif value in SIGNALS and app.poll() is None:
            app.send_signal(SIGNALS[value])
            self.last_signal = time.monotonic()
            self.say(f"arayüze SIG{value} gönderildi")

    def run(self, command: list[str]) -> int:
        for spec in self.arguments.ac:
            self.start(spec)
        if self.arguments.ac:
            time.sleep(0.5)  # their first line written: the interface's first scan finds them
        started = time.monotonic()
        app = subprocess.Popen(
            command, env=self.env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT
        )
        lines: queue.Queue = queue.Queue()

        def read() -> None:
            assert app.stdout is not None
            for raw in app.stdout:
                lines.put(raw.decode("utf-8", errors="replace").rstrip("\n"))
            lines.put(None)

        threading.Thread(target=read, daemon=True).start()
        ended = False
        while not ended:
            try:
                line = lines.get(timeout=0.1)
            except queue.Empty:
                line = ""
            if line is None:
                ended = True
            elif line:
                print(line, flush=True)
                self.output.append(line)
                self.order(line, app)
            for child in self.children:
                child.poll()  # no zombie: the process finder must see a stand-in that left as gone
            if time.monotonic() - started > self.arguments.en_gec and app.poll() is None:
                self.fail(f"arayüz {self.arguments.en_gec:g} sn'de kapanmadı")
                app.kill()
        code = app.wait()
        took = time.monotonic() - started
        self.say(f"arayüz kapandı: çıkış {code}, {took:.1f} sn")
        if self.last_signal >= 0 and self.arguments.en_erken_sinyal is not None:
            after = time.monotonic() - self.last_signal
            if after > self.arguments.en_erken_sinyal:
                most = self.arguments.en_erken_sinyal
                self.fail(f"son sinyalden {after:.1f} sn sonra kapandı (en çok {most:g})")
        if code != self.arguments.cikis:
            self.fail(f"çıkış kodu {code}, beklenen {self.arguments.cikis}")
        time.sleep(0.6)  # a stand-in that has just been told to leave writes its last line
        self.check()
        self.clean()
        return 1 if self.failures else 0

    def check(self) -> None:
        events = self.events()
        print("koşucu: sahte süreçlerin olayları:", flush=True)
        start = events[0][0] if events else 0.0
        for t, name, event, pid in events:
            print(f"  {t - start:7.2f} sn  {name:7s} {event} ({pid})", flush=True)
        names = {pid: name for _, name, event, pid in events if event == "basladi"}
        alive = sorted({names[pid] for pid in self.marked() if pid in names})
        self.say(f"arayüzden sonra çalışan sahte süreçler: {', '.join(alive) or 'yok'}")
        started = sorted(set(names.values()))
        kept = self.arguments.kalmali
        wanted = started if kept == "hepsi" else [n for n in kept.split(",") if n]
        for name in started:
            if name in wanted and name not in alive:
                self.fail(f"{name} çalışmayı sürdürmeliydi, durmuş")
            if name not in wanted and name in alive:
                self.fail(f"{name} arkada kaldı")
        self.check_order(events)
        for name in [n for n in self.arguments.sinyalsiz.split(",") if n]:
            got = [e for _, n, e, _ in events if n == name and e.startswith("SIG")]
            if got:
                self.fail(f"{name} sinyal almamalıydı: {got}")
        for wanted_event in self.arguments.olay:
            name, event = wanted_event.split()
            if not any(n == name and e == event for _, n, e, _ in events):
                self.fail(f"olmadı: {wanted_event}")
        text = "\n".join(self.output)
        for wanted_line in self.arguments.satir:
            if wanted_line not in text:
                self.fail(f"arayüz şunu yazmadı: {wanted_line}")
        for unwanted in self.arguments.yok_satir:
            if unwanted in text:
                self.fail(f"arayüz şunu yazmamalıydı: {unwanted}")
        for pair in self.arguments.dosyada:
            file, _, wanted_text = pair.partition("::")
            try:
                held = Path(file).read_text(encoding="utf-8", errors="replace")
            except OSError as error:
                held = ""
                self.fail(f"{file} okunamadı: {error}")
            if wanted_text not in held:
                self.fail(f"{file} şunu içermiyor: {wanted_text}")
        if "BAŞARISIZ (adım" in text:
            self.fail("senaryonun bir denetimi geçmedi (yukarıda)")
        for warning in QML_WARNINGS:
            if warning in text:
                self.fail(f"QML uyarısı: {warning}")

    def check_order(self, events: list[tuple[float, str, str, int]]) -> None:
        if not self.arguments.sira:
            return
        groups = [group.split("+") for group in self.arguments.sira.split(",")]

        def first(name: str, kinds: tuple[str, ...]) -> float | None:
            times = [t for t, n, e, _ in events if n == name and e in kinds]
            return min(times) if times else None

        for before, after in zip(groups, groups[1:], strict=False):
            for a in before:
                left = first(a, ("cikti",))
                if left is None:
                    self.fail(f"sıra: {a} hiç çıkmadı")
                    continue
                for b in after:
                    told = first(b, ("SIGINT", "SIGTERM"))
                    if told is None:
                        self.fail(f"sıra: {b} hiç durdurulmadı")
                    elif told < left:
                        self.fail(f"sıra: {b}, {a} çıkmadan durduruldu ({left - told:.2f} sn önce)")
        self.say(f"sıra denetlendi: {self.arguments.sira}")

    def clean(self) -> None:
        """Whatever of this run still runs: SIGTERM, then SIGKILL (only processes with this run's
        mark)."""
        left = self.marked()
        for pid in left:
            try:
                os.kill(pid, signal.SIGTERM)
            except OSError:
                pass
        deadline = time.monotonic() + 3
        while self.marked() and time.monotonic() < deadline:
            for child in self.children:
                child.poll()
            time.sleep(0.1)
        for pid in self.marked():
            try:
                os.kill(pid, signal.SIGKILL)
            except OSError:
                pass
        for child in self.children:
            try:
                child.wait(2)
            except subprocess.TimeoutExpired:
                pass
        if left:
            self.say(f"koşudan kalan {len(left)} süreç kapatıldı")


def main() -> int:
    """The interface's command after "--"; 0 when every check passed."""
    split = sys.argv.index("--")
    parser = argparse.ArgumentParser()
    parser.add_argument("--is", dest="is_", required=True)
    parser.add_argument("--bolum", default="")
    parser.add_argument("--ac", action="append", default=[])
    parser.add_argument("--inatci", default="")
    parser.add_argument("--gecikme", action="append", default=[])
    parser.add_argument("--kalmali", default="")
    parser.add_argument("--sira", default="")
    parser.add_argument("--sinyalsiz", default="")
    parser.add_argument("--olay", action="append", default=[])
    parser.add_argument("--satir", action="append", default=[])
    parser.add_argument("--yok-satir", dest="yok_satir", action="append", default=[])
    parser.add_argument("--cikis", type=int, default=0)
    parser.add_argument("--en-gec", dest="en_gec", type=float, default=80)
    parser.add_argument("--en-erken-sinyal", dest="en_erken_sinyal", type=float, default=None)
    parser.add_argument("--dosyada", action="append", default=[])
    arguments = parser.parse_args(sys.argv[1:split])
    return Run(arguments).run(sys.argv[split + 1 :])


if __name__ == "__main__":
    sys.exit(main())
