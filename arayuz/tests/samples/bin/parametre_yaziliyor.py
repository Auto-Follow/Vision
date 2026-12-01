#!/usr/bin/env python3
"""Stand-in for PX4 rewriting its parameter file while the interface's process finder scans (r7 B2).

PX4 v1.17.0 writes parameters.bson in place: open(O_WRONLY | O_CREAT | O_TRUNC), then the document
(src/lib/parameters/parameters.cpp:814). A scan in between reads an empty or cut short file. This
copies the fake /proc tree of samples/proc_px4_28 (instance 28, its real parameter file: system 29)
into a work folder, starts the command and passes its output on; when the command prints a line with
"PARAMETRE_YARIM" the file is emptied as PX4's open does, and when it prints "PARAMETRE_TAM" written
back whole. The scenario keeps the file empty longer than a scan's interval (1 s), so that at least
one scan reads it so: in PX4 the moment is short and rare.

    parametre_yaziliyor.py <work folder for the /proc copy> -- <command> [arguments...]
"""

import os
import shutil
import subprocess
import sys
from pathlib import Path

SAMPLE = Path(__file__).resolve().parent.parent / "proc_px4_28"


def main() -> int:
    """Runs the command; its exit code is this one's."""
    work = Path(sys.argv[1])
    command = sys.argv[sys.argv.index("--") + 1 :]
    shutil.rmtree(work, ignore_errors=True)
    shutil.copytree(SAMPLE, work, symlinks=True)
    parameters = work / "px4_rootfs" / "parameters.bson"
    whole = parameters.read_bytes()
    child = subprocess.Popen(command, stdout=subprocess.PIPE)

    for line in child.stdout:
        sys.stdout.buffer.write(line)
        sys.stdout.flush()

        if b"PARAMETRE_YARIM" in line:
            os.close(os.open(parameters, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o666))
            print("sahte PX4: parameters.bson boşaltıldı (yazılıyor)", flush=True)
        elif b"PARAMETRE_TAM" in line:
            parameters.write_bytes(whole)
            print("sahte PX4: parameters.bson yeniden tam", flush=True)

    return child.wait()


if __name__ == "__main__":
    sys.exit(main())
