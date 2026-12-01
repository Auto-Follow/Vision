#!/usr/bin/env python3
"""Writes health_cases.json: inputs and the outputs of sa's reference implementation (saglik_ref.py,
a copy of Deneme/saglik_gostergeleri/kod/saglik_ref.py, 29.11) for tests/test_health.cpp: the same
inputs must give the same percentages, counters and levels in C++. Deterministic (seeded); run again
only when the reference changes.
  python3 -I make_health_samples.py
"""

import json
import math
import random
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import saglik_ref as s  # noqa: E402


def link_case(name: str, events: list, checkpoints_every: int = 250) -> dict:
    """events: [(sysid, compid, seq, t)]; checkpoints: state of (1, 1) after event i (and of the
    others)."""
    lq = s.MpLinkQuality(s.VARIANT_MASTER)
    qgc = s.QgcLoss()
    out = []
    returned = 0
    for i, (sysid, compid, seq, t) in enumerate(events):
        returned += lq.on_packet(sysid, compid, seq, t)
        qgc.on_packet(sysid, compid, seq)
        if (i + 1) % checkpoints_every == 0 or i + 1 == len(events):
            point = {
                "i": i,
                "returned": returned,
                "qgc_lost": qgc.total_lost,
                "qgc_received": qgc.total_received,
                "senders": [],
            }
            for (sid, cid), c in sorted(lq.counters.items()):
                point["senders"].append(
                    {
                        "sysid": sid,
                        "compid": cid,
                        "lost": c.lost,
                        "not_lost": c.not_lost,
                        "lost_events": c.lost_events,
                        "recv_seq": c.recv_seq,
                        "quality": lq.quality(sid, cid, t),
                        "quality_9_9": lq.quality(sid, cid, t + 9.9),
                        "quality_10_1": lq.quality(sid, cid, t + 10.1),
                    }
                )
            out.append(point)
    return {
        "name": name,
        "events": [[a, b, c, round(d, 6)] for a, b, c, d in events],
        "checkpoints": out,
    }


def random_loss(
    seed: int, p: float, n: int, rate_hz: float, jitter: float = 0.0, reorder: float = 0.0
) -> list:
    rng = random.Random(seed)
    events, t = [], 0.0
    pending = None
    for seq in range(n):
        t += 1.0 / rate_hz + (rng.random() * jitter)
        if rng.random() < p:
            continue
        ev = (1, 1, seq & 0xFF, round(t, 6))
        if reorder and pending is None and rng.random() < reorder:
            pending = ev  # held back: arrives after the next one (a late packet)
            continue
        events.append(ev)
        if pending is not None:
            events.append((1, 1, pending[2], round(t + 0.0001, 6)))
            pending = None
    return events


def bursts(seed: int, n: int) -> list:
    rng = random.Random(seed)
    events, t, seq = [], 0.0, 0
    while len(events) < n:
        t += 0.005
        seq += 1
        if rng.random() < 0.01:  # an outage of 5..400 packets (longer than 256: the 8-bit limit)
            k = rng.randint(5, 400)
            seq += k
            t += k * 0.005
        events.append((1, 1, seq & 0xFF, round(t, 6)))
    return events


def structured() -> list:
    cases = []
    ev = [(1, 1, q & 0xFF, round(i * 0.01, 6)) for i, q in enumerate(range(17, 17 + 3000))]
    cases.append(link_case("in_order_wraps", ev, 500))
    ev = [
        (1, 1, q, round(i * 0.01, 6))
        for i, q in enumerate([10, 11, 13, 12, 14, 15, 15, 16, 20, 18, 19, 21])
    ]
    cases.append(link_case("late_dup_gap", ev, 1))
    ev = [(1, 1, q, t) for q, t in [(10, 0.0), (11, 0.01), (13, 0.02), (12, 2.5), (14, 2.51)]]
    cases.append(link_case("late_after_pause_is_wrap", ev, 1))
    ev = [(1, 1, q & 0xFF, round(i * 0.01, 6)) for i, q in enumerate(range(500))]
    t = 500 * 0.01
    ev.append((1, 1, 600 & 0xFF, round(t, 6)))
    ev += [(1, 1, q & 0xFF, round(t + 0.01 + i * 0.01, 6)) for i, q in enumerate(range(601, 3601))]
    cases.append(link_case("decay_after_restart", ev, 250))
    ev, t = [], 0.0
    for i in range(1000):
        ev.append((1, 1, i & 0xFF, round(t, 6)))
        if i % 3 == 0:
            ev.append((51, 68, (i // 3) & 0xFF, round(t, 6)))
        t += 0.01
    cases.append(link_case("two_senders", ev, 250))
    ev = [(1, 1 if i % 2 else 100, i & 0xFF, round(i * 0.01, 6)) for i in range(2000)]
    cases.append(link_case("two_compids_one_counter", ev, 500))
    ev = [(1, 1, q & 0xFF, round(i * 0.01, 6)) for i, q in enumerate(range(100))]
    ev += [
        (1, 1, q & 0xFF, round(20.0 + i * 0.01, 6)) for i, q in enumerate(range(100, 300))
    ]  # 19 s silence
    cases.append(link_case("silence_then_back", ev, 50))
    return cases


def vibration_cases() -> list:
    rng = random.Random(7)
    out, prev = [], None
    for _ in range(60):
        x = rng.choice([0.0, 1e-11, 0.0012, rng.random() * 1e-3])
        y = rng.random() * 0.1
        z = rng.choice([0.0, 4.9, 4.905, 9.80, 9.81, 12.0, rng.random() * 15, float("nan")])
        clip = tuple(rng.choice([0, 120, 150, 4, 70000, 4294967295]) for _ in range(3))
        flag, warn = rng.random() < 0.15, rng.random() < 0.1
        v = s.vibration_view(x, y, z, clip, prev, accel_error_flag=flag, px4_clipping_warning=warn)
        out.append(
            {
                "x": x,
                "y": y,
                "z": None if math.isnan(z) else z,
                "clipping": list(clip),
                "previous": None if prev is None else list(prev),
                "flag": flag,
                "warn": warn,
                "accel_level": v.accel_level,
                "increase": list(v.clipping_increase),
                "clipping_level": v.clipping_level,
            }
        )
        prev = clip if rng.random() < 0.8 else None
    return out


def ekf_cases() -> list:
    rng = random.Random(11)
    out = []
    names = [
        "vel_ratio",
        "pos_horiz_ratio",
        "pos_vert_ratio",
        "mag_ratio",
        "hagl_ratio",
        "tas_ratio",
    ]
    for _ in range(80):
        f = {
            n: rng.choice([0.0, 0.12, 0.49, 0.5, 0.71, 1.0, 1.01, 1.6, 2.0, float("nan")])
            for n in names
        }
        f["pos_horiz_accuracy"] = rng.choice([0.4, float("nan")])
        f["pos_vert_accuracy"] = rng.choice([0.6, float("nan")])
        f["flags"] = rng.choice(
            [
                0,
                1 | 2 | 4 | 8 | 16 | 32 | 256 | 512,
                1 | 2 | 4 | 8 | 32 | 128,
                1 | 2 | 4 | 8 | 16 | 32 | 1024 | 2048,
                rng.randrange(0, 4096),
            ]
        )
        in_air = rng.random() < 0.5
        e = s.ekf_view(f, in_air)
        out.append(
            {
                "fields": {
                    k: (None if isinstance(v, float) and math.isnan(v) else v) for k, v in f.items()
                },
                "in_air": in_air,
                "levels": [r.level for r in e.ratios],
                "values": [r.value for r in e.ratios],
                "flags_on": e.flags_on,
                "problems": e.problems,
                "flags_level": e.flags_level,
                "level": e.level,
                "pos_horiz_accuracy": e.pos_horiz_accuracy_m,
                "pos_vert_accuracy": e.pos_vert_accuracy_m,
            }
        )
    return out


def radio_cases() -> dict:
    out = {"dbm": [s.sik_dbm(r) for r in range(256)], "views": []}
    for args in [
        (120, 110, 40, 255, 95, 3, 1),
        (255, 255, 255, 255, 100, 0, 0),
        (200, 180, 60, 70, 50, 12, 4),
    ]:
        r = s.radio_view(*args)
        out["views"].append(
            {
                "args": list(args),
                "local_dbm": r.local_dbm,
                "remote_dbm": r.remote_dbm,
                "local_margin": r.local_fade_margin_db,
                "remote_margin": r.remote_fade_margin_db,
            }
        )
    return out


def interval_cases() -> list:
    rng = random.Random(3)
    out = []
    for _ in range(10):
        times, t = [], 0.0
        for _ in range(rng.randint(0, 15)):
            t += rng.choice([0.2, 0.5, 2.0, 10.0, 10.2, 35.0]) * (0.9 + 0.2 * rng.random())
            times.append(round(t, 6))
        tr = s.IntervalTracker()
        for x in times:
            tr.on_message(x)
        nominal = tr.nominal(default=1.0)
        ages = [0.5, 2.9, 3.1, 25.0, 31.0, 100.0]
        out.append(
            {
                "times": times,
                "nominal": nominal,
                "stale": [s.is_stale(a, nominal) for a in ages],
                "ages": ages,
            }
        )
    return out


def main() -> None:
    cases = structured()
    cases += [
        link_case(f"random_{p}", random_loss(1 + i, p, 6000, 200.0), 500)
        for i, p in enumerate((0.05, 0.2, 0.5))
    ]
    cases.append(
        link_case(
            "random_jitter_reorder",
            random_loss(9, 0.1, 6000, 100.0, jitter=0.004, reorder=0.03),
            500,
        )
    )
    cases.append(link_case("bursts_beyond_256", bursts(5, 8000), 500))
    data = {
        "source": "saglik_ref.py (sa, 29.11), Mission Planner master",
        "link": cases,
        "vibration": vibration_cases(),
        "ekf": ekf_cases(),
        "radio": radio_cases(),
        "interval": interval_cases(),
    }
    (HERE / "health_cases.json").write_text(json.dumps(data, separators=(",", ":")) + "\n")
    print(
        "health_cases.json:",
        len(cases),
        "link cases,",
        sum(len(c["events"]) for c in cases),
        "frames",
    )


if __name__ == "__main__":
    main()
