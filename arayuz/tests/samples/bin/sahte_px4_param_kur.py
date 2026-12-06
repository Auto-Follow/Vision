#!/usr/bin/env python3
"""A stand-in sim for the Takip modu card's settings and "Kodu aç"; then starts the command.

Every run starts anew in <work folder> ("ctest --repeat" too):
  autopilot/build/px4_sitl_default/bin/px4-param
      samples/bin/sahte_px4_param (PX4's client, stand-in)
  autopilot/build/px4_sitl_default/parameters.json
      samples/px4_param/parameters.json (the AF_ part of PX4's build)
  autopilot/build/px4_sitl_default/rootfs/
      the stand-in PX4's state: the airframe's defaults (varsayilanlar.json) and two values set
      earlier (kayitli.json, as the parameters.bson of the team's sim on 05.12: AF_ACC_MAX 5,
      AF_VEL_MAX 5)
  autopilot/src/modules/auto_follow/, autopilot/msg/AutoFollowStatus.msg
      short stand-in files (not Kurt's code)
  proc/300/
      a PX4 of that folder in the GZ_PARTITION af_sinama (--px4-yok: none)

--yeni-param: the build has a parameter Kurt added that no catalogue names (AF_YENI);
--eksik-param: one the catalogue names is in neither the build nor PX4 (AF_GND_OFS, a rename);
--af-yok: a build without Kurt's module: its parameters.json has no AF_ at all, nothing set.

    sahte_px4_param_kur.py <work folder> [--px4-yok] [--yeni-param] [--eksik-param] [--af-yok]
        -- <command> [arguments...]
"""

import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

SAMPLES = Path(__file__).resolve().parent.parent
NEW = {
    "category": "Standard",
    "decimalPlaces": 2,
    "default": 0.5,
    "group": "AUTO FOLLOW",
    "max": 1.0,
    "min": 0.0,
    "name": "AF_YENI",
    "shortDesc": "New gain Kurt added (test)",
    "type": "Float",
}
GONE = "AF_GND_OFS"


def main() -> int:
    """Runs the command; its exit code is this one's."""
    work = Path(sys.argv[1])
    options = sys.argv[2 : sys.argv.index("--")]
    command = sys.argv[sys.argv.index("--") + 1 :]
    shutil.rmtree(work, ignore_errors=True)
    autopilot = work / "autopilot"
    build = autopilot / "build" / "px4_sitl_default"
    (build / "bin").mkdir(parents=True)
    shutil.copy(SAMPLES / "bin" / "sahte_px4_param", build / "bin" / "px4-param")
    os.chmod(build / "bin" / "px4-param", 0o755)
    meta = json.loads((SAMPLES / "px4_param" / "parameters.json").read_text())
    if "--yeni-param" in options:
        meta["parameters"].append(NEW)
    if "--eksik-param" in options:
        meta["parameters"] = [p for p in meta["parameters"] if p["name"] != GONE]
    without = "--af-yok" in options
    if without:
        meta["parameters"] = [p for p in meta["parameters"] if not p["name"].startswith("AF_")]
    (build / "parameters.json").write_text(json.dumps(meta, indent=1))
    rootfs = build / "rootfs"
    rootfs.mkdir()
    defaults = "{}" if without else '{"AF_TGT_HGT": 0.86, "AF_TRK_ANG": 35.0}'
    saved = "{}" if without else '{"AF_ACC_MAX": 5.0, "AF_VEL_MAX": 5.0}'
    (rootfs / "varsayilanlar.json").write_text(defaults)
    (rootfs / "kayitli.json").write_text(saved)
    code = SAMPLES / "px4_param"
    shutil.copytree(code / "auto_follow", autopilot / "src" / "modules" / "auto_follow")
    (autopilot / "msg").mkdir()
    shutil.copy(code / "AutoFollowStatus.msg", autopilot / "msg" / "AutoFollowStatus.msg")
    proc = work / "proc"
    proc.mkdir()
    if "--px4-yok" not in options:
        px4 = proc / "300"
        px4.mkdir()
        (px4 / "cmdline").write_bytes(str(build / "bin" / "px4").encode() + b"\0")
        (px4 / "comm").write_text("px4\n")
        (px4 / "environ").write_bytes(b"GZ_PARTITION=af_sinama\0")
        (px4 / "cwd").symlink_to(rootfs)
    return subprocess.call(command)


if __name__ == "__main__":
    sys.exit(main())
