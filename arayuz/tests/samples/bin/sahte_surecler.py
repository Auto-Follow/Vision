#!/usr/bin/env python3
"""A fake /proc tree that changes while a scenario runs: processes start and stop when the scenario
says so.

Copies a sample tree (samples/proc_*) into a work folder, starts the command and passes its output
on. A line of the command with "SUREC_EKLE <pid>" copies samples/proc_parcalar/<pid> into the tree
(that process starts), a line with "SUREC_SIL <pid>" removes it (it stops). The scenario prints
these lines ({"print": ...}); the interface's process finder, reading the work folder as /proc,
sees the change at its next scan (1 s). No real process is ever made.

    sahte_surecler.py <work folder for the tree> <sample tree> -- <command> [arguments...]
"""

import re
import shutil
import subprocess
import sys
from pathlib import Path

PIECES = Path(__file__).resolve().parent.parent / "proc_parcalar"
ORDER = re.compile(rb"SUREC_(EKLE|SIL) (\d+)")


def main() -> int:
    """Runs the command; its exit code is this one's."""
    work = Path(sys.argv[1])
    sample = Path(sys.argv[2])
    command = sys.argv[sys.argv.index("--") + 1 :]
    shutil.rmtree(work, ignore_errors=True)
    shutil.copytree(sample, work, symlinks=True)
    child = subprocess.Popen(command, stdout=subprocess.PIPE)

    for line in child.stdout:
        sys.stdout.buffer.write(line)
        sys.stdout.flush()
        order = ORDER.search(line)

        if order is None:
            continue

        pid = order.group(2).decode()

        if order.group(1) == b"EKLE":
            shutil.copytree(PIECES / pid, work / pid)
            print(f"sahte süreçler: {pid} başladı", flush=True)
        else:
            shutil.rmtree(work / pid, ignore_errors=True)
            print(f"sahte süreçler: {pid} durdu", flush=True)

    return child.wait()


if __name__ == "__main__":
    sys.exit(main())
