#!/usr/bin/env python3
"""Opens the interface a second time on the status port of a running one (both off screen).

    ikinci_acilis.py <work folder> <samples folder> <status port> -- <interface command...>

The first one (scenarios/second_opening_first.json) sends itself the chain's packets and checks that
none is missing while the second one is there. The second one must say that the interface is already
open and leave; on another status port (a test beside the user's interface) it must open. A killed
interface must not keep the next one from opening.
"""

import signal
import subprocess
import sys
import time
from pathlib import Path

work, samples, port = Path(sys.argv[1]), Path(sys.argv[2]), int(sys.argv[3])
command = sys.argv[5:]
work.mkdir(parents=True, exist_ok=True)
failed: list[str] = []


def start(name: str, scenario: str, status_port: int) -> subprocess.Popen[bytes]:
    layout = work / f"{name}.ini"
    layout.write_text("")
    log = open(work / f"{name}.log", "w", encoding="utf-8")
    words = [*command, "--senaryo", str(samples.parent / "scenarios" / scenario)]
    words += ["--duzen", str(layout), "--cikti", str(work), "--durum-port", str(status_port)]
    return subprocess.Popen(words, stdout=log, stderr=subprocess.STDOUT)


def check(ok: bool, why: str) -> None:
    print(("geçti: " if ok else "BAŞARISIZ: ") + why, flush=True)
    if not ok:
        failed.append(why)


def text(name: str) -> str:
    return (work / f"{name}.log").read_text(encoding="utf-8", errors="replace")


first = start("birinci", "second_opening_first.json", port)
for _ in range(100):
    if "birinci açık" in text("birinci"):
        break
    time.sleep(0.1)
second = start("ikinci", "second_opening_second.json", port)
other = start("baska_port", "second_opening_second.json", port + 1)
check(second.wait(30) == 3, "ikinci açılış 3 koduyla bitiyor")
check("zaten açık" in text("ikinci"), "ikinci açılış nedenini söylüyor")
check("ikinci açıldı" not in text("ikinci"), "ikinci pencere hiç kurulmuyor")
check(other.wait(30) == 0, "başka durum portunda ikinci arayüz açılıyor")
check(first.wait(60) == 0, "birincinin hiçbir paketi eksik değil")
print(text("birinci"))

killed = start("oldurulen", "second_opening_first.json", port)
for _ in range(100):
    if "birinci açık" in text("oldurulen"):
        break
    time.sleep(0.1)
killed.send_signal(signal.SIGKILL)
killed.wait(10)
after = start("sonraki", "second_opening_second.json", port)
check(after.wait(30) == 0, "öldürülen arayüz yenisini engellemiyor")
sys.exit(1 if failed else 0)
