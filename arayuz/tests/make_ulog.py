#!/usr/bin/env python3
"""Writes a small PX4 log (px4.ulg) into a sample trial folder, on the trial's own clock.

docs.px4.io, "ULog File Format". A made-up flight: 3 m/s, 9.0 m above home, nose 10 down, the
battery at %50; 12 satellites; the follow mode follows; armed 60 s before the first picture.

    make_ulog.py <trial folder>
"""

import csv
import math
import struct
import sys
from pathlib import Path

FORMATS = {
    "home_position": "uint64_t timestamp;double lat;double lon;float z;bool valid_alt;"
    "bool valid_hpos;",
    "vehicle_local_position": "uint64_t timestamp;float z;float vx;float vy;float vz;bool z_valid;"
    "bool v_z_valid;",
    "vehicle_global_position": "uint64_t timestamp;double lat;double lon;",
    "vehicle_attitude": "uint64_t timestamp;float[4] q;",
    "battery_status": "uint64_t timestamp;float voltage_v;float current_a;float remaining;"
    "bool connected;uint8_t warning;",
    "vehicle_status": "uint64_t timestamp;uint64_t armed_time;uint8_t arming_state;",
    "sensor_gps": "uint64_t timestamp;float hdop;uint8_t fix_type;uint8_t satellites_used;",
    "auto_follow_status": "uint64_t timestamp;uint8_t state;",
}
IDS = {name: number for number, name in enumerate(FORMATS)}
LAT, LON = 37.74, 29.09


def message(kind: str, body: bytes) -> bytes:
    """One ULog message: its size, its type, its body."""
    return struct.pack("<Hc", len(body), kind.encode()) + body


def data(name: str, t: float, layout: str, *values: float) -> bytes:
    """One topic's message at t [s]."""
    return message("D", struct.pack("<HQ" + layout, IDS[name], round(t * 1e6), *values))


def main() -> int:
    """Writes the log; the exit code."""
    folder = Path(sys.argv[1])
    with (folder / "kamera_kareler.csv").open(encoding="utf-8") as f:
        times = [float(row["t_sim"]) for row in csv.DictReader(f)]
    start, end = times[0] - 0.5, times[-1] + 0.5
    out = [b"ULog\x01\x12\x35\x01" + struct.pack("<Q", round(start * 1e6))]
    out += [message("F", f"{name}:{fields}".encode()) for name, fields in FORMATS.items()]
    out += [message("A", struct.pack("<BH", 0, IDS[name]) + name.encode()) for name in FORMATS]
    out.append(data("home_position", start - 50, "ddf??", LAT, LON, 0.5, True, True))
    armed = round((times[0] - 60) * 1e6)
    out.append(data("vehicle_status", start, "QB", armed, 2))
    half = math.radians(-10) / 2
    for i in range(int((end - start) * 50)):
        t = start + i / 50
        out.append(data("vehicle_attitude", t, "4f", math.cos(half), 0, math.sin(half), 0))
        if i % 5 == 0:
            north = 20 + 3 * (t - start)
            out.append(data("vehicle_local_position", t, "4f??", -8.5, 3, 0, 0.2, True, True))
            out.append(data("vehicle_global_position", t, "dd", LAT + north / 111195, LON))
            out.append(data("battery_status", t, "3f?B", 15.3, -1, 0.5, True, 0))
            out.append(data("auto_follow_status", t, "B", 1))
        if i % 50 == 0:
            out.append(data("sensor_gps", t, "f2B", 0.8, 3, 12))
    (folder / "px4.ulg").write_bytes(b"".join(out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
