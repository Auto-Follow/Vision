"""Makes the small MAVLink byte files of the interface's tests.

The frames come from pymavlink (pinned 2.4.50), an encoder independent of the interface's own
hand-written decoder, so a passing test shows the decoder reads what a real MAVLink library writes.
The telemetry logs (.tlog) carry the arrival time of every frame (r6 K2: two PX4 with one system id;
bb: two links). The .bin files stay in git (written once, here, into tests/samples/mavlink/). The
.tlog files never go into the repository (rule 9: no logs): ctest runs this into the build folder
before the tests that read them (make_mavlink_samples in tests/CMakeLists.txt). The output is the
same byte for byte at every run, and the same as the files that were in git before (6ea944f).

    python3 arayuz/tests/samples/make_mavlink_samples.py [<output folder>]
"""

import math
import random
import struct
import sys
from collections.abc import Callable
from importlib.metadata import PackageNotFoundError, version
from pathlib import Path

PYMAVLINK = "2.4.50"  # Vision/requirements/common.txt and Autopilot's tez/env/requirements-lock.txt
try:
    _found = version("pymavlink")
except PackageNotFoundError:
    _found = None
if _found != PYMAVLINK:
    sys.exit(
        f"make_mavlink_samples: pymavlink {PYMAVLINK} gerekli, {sys.executable} içinde "
        + (f"{_found} var." if _found else "yok.")
        + " Autopilot kurulumundaki 'pip install --user ... tez/env/requirements-lock.txt' adımı"
        " (TEZ_README) bunu kurar."
    )

from pymavlink.dialects.v10 import common as mavlink1  # noqa: E402
from pymavlink.dialects.v20 import development as mavlink2  # noqa: E402

OUT = Path(__file__).resolve().parent / "mavlink"

# PX4 custom_mode = sub mode << 24 | main mode << 16 (px4_custom_mode.h)
HOLD = (3 << 24) | (4 << 16)
EXT1 = (11 << 24) | (4 << 16)  # the first external mode (Kurt's AUTO FOLLOW registers as it)
EXT2 = (12 << 24) | (4 << 16)
FOLLOW_TARGET = (8 << 24) | (4 << 16)
POSITION = 3 << 16
ARMED = mavlink2.MAV_MODE_FLAG_CUSTOM_MODE_ENABLED | mavlink2.MAV_MODE_FLAG_SAFETY_ARMED


def mode(
    index: int, custom_mode: int, name: bytes, standard: int = 0, properties: int = 0
) -> mavlink2.MAVLink_available_modes_message:
    """One AVAILABLE_MODES of four, as PX4 answers QGC's request (a standard mode has no name)."""
    return mavlink2.MAVLink_available_modes_message(
        4, index, standard, custom_mode, properties, name
    )


def px4_frames(mav: mavlink2.MAVLink) -> bytes:
    """One datagram as QGC forwards it: several frames of PX4 (system 1, component 1) in a row."""
    messages = [
        mavlink2.MAVLink_heartbeat_message(
            mavlink2.MAV_TYPE_QUADROTOR,
            mavlink2.MAV_AUTOPILOT_PX4,
            ARMED,
            EXT1,
            mavlink2.MAV_STATE_ACTIVE,
            3,
        ),
        mavlink2.MAVLink_sys_status_message(0, 0, 0, 200, 15800, 1200, 71, 0, 0, 0, 0, 0, 0),
        mavlink2.MAVLink_global_position_int_message(
            1000, 473977420, 85455940, 509200, 9200, 0, 0, 0, 9000
        ),
        mavlink2.MAVLink_attitude_message(1000, 0.05, -0.1, 1.5, 0, 0, 0),
        mavlink2.MAVLink_radio_status_message(234, 200, 90, 30, 30, 7, 0),
        mavlink2.MAVLink_statustext_message(
            mavlink2.MAV_SEVERITY_WARNING, b"Takeoff detected", 0, 0
        ),
        mode(2, HOLD, b"", standard=mavlink2.MAV_STANDARD_MODE_POSITION_HOLD),
        mode(3, EXT1, b"AUTO FOLLOW"),
        mode(
            4, EXT2, b"(Mode not available)", properties=2
        ),  # MAV_MODE_PROPERTY_NOT_USER_SELECTABLE
    ]
    return b"".join(m.pack(mav) for m in messages)


# --- r6 K2 (task group 12): telemetry logs with arrival times -------------------------------------
# A .tlog as QGC and MAVProxy write it: before each frame its arrival time, 8 bytes big-endian [us].
# Every PX4 here has ONE clock: the time fields (time_boot_ms) of all its messages are its boot
# clock at the moment it sent them. Every MAVLink link of a PX4 has its own sequence counter (PX4:
# one channel status per MAVLink instance), so a PX4 seen over USB and over a radio at once sends
# two sequences: as two PX4 with the same system id do.


class Sink:
    """Collects what MAVLink.send() writes: send() (not pack()) numbers the frames (seq + 1
    each)."""

    def __init__(self) -> None:
        self.frames: list[bytes] = []

    def write(self, b: bytes) -> None:
        self.frames.append(bytes(b))


def px4_messages(
    boot_ms: int,
    start_ms: int,
    end_ms: int,
    rates: dict,
    custom_mode: int,
    armed: bool,
    battery: int,
) -> list:
    """What one PX4 sends from start_ms to end_ms (the ground's clock [ms]): [(send time, message)]
    in time order. boot_ms: its boot clock at the ground's moment 0. rates: messages a second of
    heartbeat, attitude, position, battery."""
    base = mavlink2.MAV_MODE_FLAG_CUSTOM_MODE_ENABLED | (
        mavlink2.MAV_MODE_FLAG_SAFETY_ARMED if armed else 0
    )
    out = []
    for phase, (name, hz) in enumerate(rates.items()):
        step = 1000.0 / hz
        t = start_ms + phase * 7.0
        while t < end_ms:
            clock = int(boot_ms + t)
            if name == "heartbeat":
                m = mavlink2.MAVLink_heartbeat_message(
                    mavlink2.MAV_TYPE_QUADROTOR,
                    mavlink2.MAV_AUTOPILOT_PX4,
                    base,
                    custom_mode,
                    mavlink2.MAV_STATE_ACTIVE,
                    3,
                )
            elif name == "attitude":
                m = mavlink2.MAVLink_attitude_message(clock, 0.02, -0.05, 1.2, 0, 0, 0)
            elif name == "position":
                m = mavlink2.MAVLink_global_position_int_message(
                    clock, 473977420, 85455940, 509200, 9200, 120, 0, 0, 9000
                )
            else:
                m = mavlink2.MAVLink_sys_status_message(
                    0, 0, 0, 200, 15800, 1200, battery, 0, 0, 0, 0, 0, 0
                )
            out.append((t, m))
            t += step
    out.sort(key=lambda item: item[0])
    return out


def over_link(
    sys_id: int,
    first_seq: int,
    messages: list,
    delay: Callable[[float], float],
    lost: Callable[[float], bool],
) -> list:
    """The messages through one MAVLink link of the PX4 (its own sequence counter): [(arrival [ms],
    frame)]. A serial link keeps the order: a frame never arrives before the one sent before it.
    delay(t), lost(t): per frame."""
    sink = Sink()
    mav = mavlink2.MAVLink(sink, srcSystem=sys_id, srcComponent=1)
    mav.seq = first_seq
    out, last = [], 0.0
    for t, m in messages:
        mav.send(m)  # the counter goes on also for a frame the link loses
        frame = sink.frames.pop()
        if lost(t):
            continue
        last = max(last, t + delay(t))
        out.append((last, frame))
    return out


def write_tlog(path: Path, frames: list) -> None:
    frames = sorted(
        frames, key=lambda item: item[0]
    )  # stable: frames of the same moment keep their order
    path.write_bytes(
        b"".join(struct.pack(">Q", int(round(at * 1000))) + frame for at, frame in frames)
    )


DRONE_RATES = {
    "heartbeat": 1,
    "attitude": 10,
    "position": 4,
    "battery": 1,
}  # PX4 "normal" over a SiK radio
SITL_RATES = {
    "heartbeat": 1,
    "attitude": 15,
    "position": 5,
    "battery": 1,
}  # PX4 "normal" over UDP (mavlink_main.cpp)


def same_id_two_autopilots() -> list:
    """A real drone (powered 12 min ago, Hold, armed, over a SiK radio) and a SITL of instance 0
    left open (Position, disarmed, over UDP), both system 1, for 12 s; then the SITL is closed and
    the drone alone for 14 s."""
    rnd = random.Random(20261201)
    drone = over_link(
        1,
        17,
        px4_messages(734000, 0, 26000, DRONE_RATES, HOLD, True, 64),
        lambda t: 120 + rnd.uniform(-30, 30),
        lambda t: rnd.random() < 0.02,
    )
    sitl = over_link(
        1,
        203,
        px4_messages(41000, 0, 12000, SITL_RATES, POSITION, False, 100),
        lambda t: 1,
        lambda t: False,
    )
    return drone + sitl


def one_autopilot_two_links() -> list:
    """ONE PX4 (one clock) over USB and over a SiK radio at once for 20 s: two sequence counters.
    The radio's delay wanders between 150 and 600 ms, 5 % of its frames are lost."""
    rnd = random.Random(20261202)
    usb = over_link(
        1,
        0,
        px4_messages(
            734000,
            0,
            20000,
            {"heartbeat": 1, "attitude": 25, "position": 10, "battery": 2},
            HOLD,
            True,
            64,
        ),
        lambda t: 1,
        lambda t: False,
    )
    walk = [300.0]

    def radio_delay(t: float) -> float:
        walk[0] = min(600.0, max(150.0, walk[0] + rnd.uniform(-40, 40)))
        return walk[0]

    radio = over_link(
        1,
        140,
        px4_messages(734000, 0, 20000, DRONE_RATES, HOLD, True, 64),
        radio_delay,
        lambda t: rnd.random() < 0.05,
    )
    return usb + radio


def one_autopilot_lossy_link() -> list:
    """ONE PX4 over a bad SiK radio for 40 s: 15 % of the frames lost, a burst of 1.5 s lost (8 s),
    the link out for 4 s (15-19 s: no heartbeat for more than 3 s), a delay wandering between 80 and
    400 ms, every 37th frame twice (a radio repeats it) and every 53rd swapped with the next; PX4
    restarts at 28 s (back at 29.5 s: its clock and its counter from 0)."""
    rnd = random.Random(20261203)
    walk = [150.0]

    def delay(t: float) -> float:
        walk[0] = min(400.0, max(80.0, walk[0] + rnd.uniform(-25, 25)))
        return walk[0]

    def lost(t: float) -> bool:
        return 8000 <= t < 9500 or 15000 <= t < 19000 or rnd.random() < 0.15

    before = over_link(
        1, 90, px4_messages(734000, 0, 28000, DRONE_RATES, HOLD, True, 64), delay, lost
    )
    after = over_link(
        1, 0, px4_messages(-29500, 29500, 40000, DRONE_RATES, HOLD, False, 63), delay, lost
    )
    frames = before + after
    out = []
    for k, (at, frame) in enumerate(frames):
        out.append((at, frame))
        if k % 37 == 36:
            out.append((at + 5, frame))
    for k in range(52, len(out) - 1, 53):  # the later frame first (its arrival time with it)
        out[k], out[k + 1] = (out[k][0], out[k + 1][1]), (out[k + 1][0], out[k][1])
    return out


def sim_wall_ms(sim: float) -> float:
    """The ground's clock at a moment of the sim's clock: real time for 10 s, paused (❚❚) for 5 s,
    six steps (▸|) of 0.1 s each 0.7 s apart, at half speed (RTF 0.5) for 5 s of sim time, real time
    again with a pause of 2 s."""
    if sim < 10000:
        return sim
    if sim < 10600:
        step = int((sim - 10000) // 100)
        return 15000 + 700 * step + (sim - 10000 - 100 * step) * 0.05
    if sim < 15600:
        return 19200 + (sim - 10600) * 2
    if sim < 18000:
        return 29200 + (sim - 15600)
    return 33600 + (sim - 18000)


def one_sitl_paused_and_stepped() -> list:
    """ONE SITL (instance 0) over UDP, on the sim's clock (PX4 SITL in lockstep: its time and its
    sending stop while the sim is paused): see sim_wall_ms. Its boot moment on the ground's clock
    moves by 5 s, by the steps, by the slow part and by 2 s, and never comes back."""
    return over_link(
        1,
        0,
        px4_messages(0, 0, 22600, SITL_RATES, POSITION, False, 100),
        lambda t: sim_wall_ms(t) - t + 1,
        lambda t: False,
    )


# --- bb (task group 12): the link quality over two links, a fast lossy link, the battery's interval
def usb_then_radio_alone() -> list:
    """ONE PX4 over USB and over a SiK radio for 25 s, then the USB cable is pulled and the radio
    goes on alone for 20 s. The two sequence counters start close (12 and 15): they cannot be told
    apart by their values at first. The radio loses 5 % of its frames, its delay wanders between 150
    and 600 ms."""
    rnd = random.Random(20261204)
    usb = over_link(
        1,
        12,
        px4_messages(
            734000,
            0,
            25000,
            {"heartbeat": 1, "attitude": 25, "position": 10, "battery": 2},
            HOLD,
            True,
            64,
        ),
        lambda t: 1,
        lambda t: False,
    )
    walk = [300.0]

    def radio_delay(t: float) -> float:
        walk[0] = min(600.0, max(150.0, walk[0] + rnd.uniform(-40, 40)))
        return walk[0]

    radio = over_link(
        1,
        15,
        px4_messages(734000, 0, 45000, DRONE_RATES, HOLD, True, 64),
        radio_delay,
        lambda t: rnd.random() < 0.05,
    )
    return usb + radio


def one_fast_lossy_link() -> list:
    """ONE PX4 over a fast link (UDP of the sim: attitude and position 50 a second) that loses badly
    for 40 s: 10 % of the frames, bursts of 0.3 s every 4 s, the link out for 1 s (12 s) and for 4 s
    (25 s), every 41st frame twice and every 29th swapped with the next; PX4 restarts at 33 s (back
    at 34 s)."""
    rnd = random.Random(20261205)
    rates = {"heartbeat": 1, "attitude": 50, "position": 50, "battery": 1}

    def lost(t: float) -> bool:
        return (t % 4000) < 300 or 12000 <= t < 13000 or 25000 <= t < 29000 or rnd.random() < 0.10

    before = over_link(
        1, 40, px4_messages(91000, 0, 33000, rates, POSITION, True, 80), lambda t: 2, lost
    )
    after = over_link(
        1, 0, px4_messages(-34000, 34000, 40000, rates, POSITION, False, 79), lambda t: 2, lost
    )
    out = []
    for k, (at, frame) in enumerate(before + after):
        out.append((at, frame))
        if k % 41 == 40:
            out.append((at + 1, frame))
    for k in range(28, len(out) - 1, 29):
        out[k], out[k + 1] = (out[k][0], out[k + 1][1]), (out[k + 1][0], out[k][1])
    return out


# --- ak (task group 12, r8): one PX4 whose frames come late by more than 3 s at times (no false
# "two PX4")
def stalled(
    stalls: list, base_delay: Callable[[float], float], kept_ms: float = 1e18
) -> tuple[Callable[[float], float], Callable[[float], bool]]:
    """A link's delay(t), lost(t) when the forwarding stops now and then: stalls [(start, length)]
    [ms]. What was sent during a stall waits and comes at its end, in order, all at once; of it only
    what was sent in its first kept_ms survives (a full receive buffer keeps the oldest and drops
    the newer ones)."""

    def delay(t: float) -> float:
        for start, length in stalls:
            if start <= t < start + length:
                return start + length - t
        return base_delay(t)

    def lost(t: float) -> bool:
        return any(start + kept_ms <= t < start + length for start, length in stalls)

    return delay, lost


def one_autopilot_qgc_stalls() -> list:
    """ONE PX4 over a SiK radio for 40 s (its delay wandering between 150 and 600 ms, 2 % lost)
    while QGC stops forwarding twice, for 3.5 s at 6 s and for 4.5 s at 14 s (its thread busy): what
    PX4 sent meanwhile comes at once when it goes on. The boot moment seen jumps 3.5 and 4.5 s late
    and slides back to where it was."""
    rnd = random.Random(20261206)
    walk = [300.0]

    def radio_delay(t: float) -> float:
        walk[0] = min(600.0, max(150.0, walk[0] + rnd.uniform(-40, 40)))
        return walk[0]

    delay, stall_lost = stalled([(6000, 3500), (14000, 4500)], radio_delay)
    return over_link(
        1,
        60,
        px4_messages(734000, 0, 40000, DRONE_RATES, HOLD, True, 64),
        delay,
        lambda t: stall_lost(t) or rnd.random() < 0.02,
    )


def one_sitl_stalls_overflowing() -> list:
    """ONE SITL over UDP at the sim's rates (attitude and position 50 a second) for 30 s while the
    forwarding stops for 4 s twice, at 6 s and at 12 s, and a full receive buffer keeps only the
    first 0.4 s of each backlog: after it the boot moment jumps 4 s back at once, to a clock seen
    before (r8: one return of each message kind per stall)."""
    delay, lost = stalled([(6000, 4000), (12000, 4000)], lambda t: 2, kept_ms=400)
    return over_link(
        1,
        0,
        px4_messages(
            91000,
            0,
            30000,
            {"heartbeat": 1, "attitude": 50, "position": 50, "battery": 1},
            POSITION,
            False,
            80,
        ),
        delay,
        lost,
    )


USB_RATES = {
    "heartbeat": 1,
    "attitude": 10,
    "position": 5,
    "battery": 1,
}  # kept low: the logs stay small


def radio_backlog(stalls: list, seed: int) -> Callable[[float], float]:
    """A SiK radio's delay(t) (wandering between 150 and 600 ms) that holds what PX4 sends during
    each stall (start, length, drain) [ms] and gives it out, in order, evenly over drain ms after
    the stall's end."""
    rnd = random.Random(seed)
    walk = [300.0]

    def delay(t: float) -> float:
        walk[0] = min(600.0, max(150.0, walk[0] + rnd.uniform(-40, 40)))
        for start, length, drain in stalls:
            if start <= t < start + length:
                return start + length + (t - start) * drain / length - t
        return walk[0]

    return delay


def radio_backlog_beside_usb() -> list:
    """ONE PX4 over USB and a SiK radio at once for 42 s. The radio stalls for 15 s (from 4 s; its
    backlog comes over 4 s, the old frames among USB's fresh ones) and for 5 s (from 30 s; the
    backlog at once): the time stamps go back and forth by up to 15 s."""
    usb = over_link(
        1,
        0,
        px4_messages(734000, 0, 42000, USB_RATES, HOLD, True, 64),
        lambda t: 2,
        lambda t: False,
    )
    radio = over_link(
        1,
        90,
        px4_messages(734000, 0, 42000, DRONE_RATES, HOLD, True, 64),
        radio_backlog([(4000, 15000, 4000), (30000, 5000, 50)], 20261207),
        lambda t: False,
    )
    return usb + radio


def restart_with_a_radio_backlog(usb_out_ms: float, back_ms: float, stall: tuple) -> list:
    """ONE PX4 over USB and a SiK radio that restarts at 18 s (back at back_ms, its clock and its
    counters from 0) while the radio holds frames of before: they come among USB's frames of the new
    clock. usb_out_ms: the USB cable is out from then until the restart (what the radio holds is
    then newer than all USB brought)."""
    boot = -back_ms + 1500
    rates = (USB_RATES, DRONE_RATES)
    delays = (lambda t: 2, radio_backlog([stall], 20261208))
    frames = []
    for n, (rate, delay) in enumerate(zip(rates, delays, strict=True)):
        end = usb_out_ms if n == 0 else 18000
        before = px4_messages(734000, 0, end, rate, HOLD, True, 64)
        after = px4_messages(boot, back_ms, 36000, rate, HOLD, False, 63)
        link = over_link(1, 60 * n, before, delay, lambda t: False)
        frames += link + [
            (max(at, link[-1][0]), frame)
            for at, frame in over_link(1, 0, after, delay, lambda t: False)
        ]
    return frames


def one_sitl_opened_again() -> list:
    """ONE SITL (instance 0) at a time: open for 25 s, then closed and opened again four times, 4 s
    each."""
    frames = over_link(
        1,
        0,
        px4_messages(0, 1500, 25000, SITL_RATES, POSITION, False, 100),
        lambda t: 1,
        lambda t: False,
    )
    for k in range(4):
        start = 26000 + 5000 * k
        frames += over_link(
            1,
            0,
            px4_messages(-start + 1000, start, start + 4000, SITL_RATES, POSITION, False, 100),
            lambda t: 1,
            lambda t: False,
        )
    return frames


def same_id_booted_apart(apart_ms: int) -> list:
    """TWO PX4, both system 1, for 14 s: a drone over a noisy SiK radio (its delay between 100 and
    1100 ms, 5 % lost) and a SITL that booted apart_ms after it."""
    rnd = random.Random(20261209)
    drone = over_link(
        1,
        17,
        px4_messages(60000, 0, 14000, DRONE_RATES, HOLD, True, 64),
        lambda t: 600 + rnd.uniform(-500, 500),
        lambda t: rnd.random() < 0.05,
    )
    sitl = over_link(
        1,
        203,
        px4_messages(60000 - apart_ms, 0, 14000, SITL_RATES, POSITION, False, 100),
        lambda t: 1,
        lambda t: False,
    )
    return drone + sitl


# --- tlm (07.12): QGC's telemetry bar (QGC v5.1.4: VehicleFactGroup.cc, Vehicle.cc) -------------
# PX4's home of the samples, 25 m south and 1 m west of px4_frames()' GLOBAL_POSITION_INT
HOME_LAT, HOME_LON, HOME_ALT_MM = 473975170, 85454540, 488000


def quaternion(roll_deg: float, pitch_deg: float, yaw_deg: float) -> list:
    """[w, x, y, z] of a ZYX Euler rotation (as PX4's matrix::Quatf(Eulerf))."""
    r, p, y = (math.radians(a) / 2 for a in (roll_deg, pitch_deg, yaw_deg))
    cr, sr, cp, sp, cy, sy = (
        math.cos(r),
        math.sin(r),
        math.cos(p),
        math.sin(p),
        math.cos(y),
        math.sin(y),
    )
    return [
        cr * cp * cy + sr * sp * sy,
        sr * cp * cy - cr * sp * sy,
        cr * sp * cy + sr * cp * sy,
        cr * cp * sy - sr * sp * cy,
    ]


def home_position() -> mavlink2.MAVLink_home_position_message:
    return mavlink2.MAVLink_home_position_message(
        HOME_LAT, HOME_LON, HOME_ALT_MM, 0, 0, 0, [1, 0, 0, 0], 0, 0, 0
    )


def heartbeat_of(armed: bool) -> mavlink2.MAVLink_heartbeat_message:
    return mavlink2.MAVLink_heartbeat_message(
        mavlink2.MAV_TYPE_QUADROTOR,
        mavlink2.MAV_AUTOPILOT_PX4,
        ARMED if armed else mavlink2.MAV_MODE_FLAG_CUSTOM_MODE_ENABLED,
        POSITION,
        mavlink2.MAV_STATE_ACTIVE if armed else mavlink2.MAV_STATE_STANDBY,
        3,
    )


def qgc_flight() -> list:
    """40 s of one PX4 (system 1) at PX4's "normal" rates (heartbeat 1 Hz, GLOBAL_POSITION_INT
    5 Hz, HOME_POSITION 0.5 Hz): disarmed until 2 s; armed from 2 s to 30 s: from 2.4 s 30 steps
    north (63e-7 deg each, about 0.70 m: QGC counts the flight distance only in jumps over 2 m),
    30 steps east (95e-7 deg, about 0.72 m), standing still (the same coordinate again: no
    change); disarmed at 30 s, then 20 steps north (not counted); armed again at 36 s and 2 steps
    north (1.4 m: below QGC's 2 m)."""
    out = []
    for t in range(0, 40001, 1000):
        out.append((t, heartbeat_of(2000 <= t < 30000 or t >= 36000)))
    for t in range(100, 40001, 2000):
        out.append((t, home_position()))
    lat, lon, alt = HOME_LAT, HOME_LON, HOME_ALT_MM
    for t in range(0, 40001, 200):
        if 2400 <= t <= 8200:
            lat += 63
            alt += 300
        elif 8400 <= t <= 14200:
            lon += 95
        elif 30200 <= t <= 34000 or 36200 <= t <= 36400:
            lat += 63
        out.append(
            (
                t,
                mavlink2.MAVLink_global_position_int_message(
                    t, lat, lon, alt, alt - HOME_ALT_MM, 0, 0, 0, 0
                ),
            )
        )
    out.sort(key=lambda item: item[0])
    return over_link(1, 0, out, lambda t: 3.0, lambda t: False)


def main() -> None:
    """Writes every sample file into the folder given, else into tests/samples/mavlink/."""
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else OUT
    out.mkdir(parents=True, exist_ok=True)
    mav2 = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)
    (out / "v2_px4.bin").write_bytes(px4_frames(mav2))

    # RADIO_STATUS: the ground radio hears well (fade margin 102 dB), the radio on the drone does
    # not. Fields: rssi, remrssi, txbuf, noise, remnoise, rxerrors, fixed; margin = (signal - noise)
    # / 2, 255 = not known
    for name, fields in {
        "v2_radio_remote_weak.bin": (234, 60, 90, 30, 52, 7, 0),  # 4 dB
        "v2_radio_remote_noise.bin": (234, 50, 90, 30, 52, 7, 0),  # -1 dB: below the noise
        "v2_radio_remote_unknown.bin": (234, 255, 90, 30, 255, 7, 0),
    }.items():
        sender = mavlink2.MAVLink(None, srcSystem=51, srcComponent=68)  # the SiK ground radio
        (out / name).write_bytes(mavlink2.MAVLink_radio_status_message(*fields).pack(sender))

    mav1 = mavlink1.MAVLink(None, srcSystem=1, srcComponent=1)
    v1 = [
        mavlink1.MAVLink_heartbeat_message(
            mavlink1.MAV_TYPE_QUADROTOR,
            mavlink1.MAV_AUTOPILOT_PX4,
            mavlink1.MAV_MODE_FLAG_CUSTOM_MODE_ENABLED,
            POSITION,
            mavlink1.MAV_STATE_STANDBY,
            3,
        ),
        mavlink1.MAVLink_sys_status_message(0, 0, 0, 200, 15800, 1200, 42, 0, 0, 0, 0, 0, 0),
    ]
    (out / "v1_px4.bin").write_bytes(b"".join(m.pack(mav1) for m in v1))

    signed = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)
    signed.signing.secret_key = bytes(range(32))
    signed.signing.link_id = 1
    signed.signing.sign_outgoing = True
    signed.signing.timestamp = 1
    heartbeat = mavlink2.MAVLink_heartbeat_message(
        mavlink2.MAV_TYPE_QUADROTOR,
        mavlink2.MAV_AUTOPILOT_PX4,
        mavlink2.MAV_MODE_FLAG_CUSTOM_MODE_ENABLED,
        FOLLOW_TARGET,
        mavlink2.MAV_STATE_ACTIVE,
        3,
    )
    (out / "v2_signed.bin").write_bytes(heartbeat.pack(signed))

    # a frame with a wrong checksum (last byte changed): "armed, Hold", must be thrown away
    bad = bytearray(
        mavlink2.MAVLink_heartbeat_message(
            mavlink2.MAV_TYPE_QUADROTOR,
            mavlink2.MAV_AUTOPILOT_PX4,
            ARMED,
            HOLD,
            mavlink2.MAV_STATE_ACTIVE,
            3,
        ).pack(mavlink2.MAVLink(None, srcSystem=1, srcComponent=1))
    )
    bad[-1] ^= 0x5A
    (out / "v2_bad_crc.bin").write_bytes(bytes(bad))

    # r4 O3: PX4's own battery warning level (BATTERY_STATUS.charge_state LOW) while SYS_STATUS says
    # 64 %
    low = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)
    (out / "v2_battery_low.bin").write_bytes(
        mavlink2.MAVLink_battery_status_message(
            0,
            0,
            0,
            2500,
            [16000] + [65535] * 9,
            -1,
            100,
            -1,
            64,
            0,
            mavlink2.MAV_BATTERY_CHARGE_STATE_LOW,
            [0, 0, 0, 0],
            0,
            0,
        ).pack(low)
    )

    # r4 D1: the same system opens another PX4 build: its list is shorter (no AUTO FOLLOW); and a
    # build whose AUTO FOLLOW registered as the SECOND external mode ("commander mode ext1" would
    # select another one)
    def modes_of(count: int, items: list) -> bytes:
        m2 = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)
        out = mavlink2.MAVLink_heartbeat_message(
            mavlink2.MAV_TYPE_QUADROTOR,
            mavlink2.MAV_AUTOPILOT_PX4,
            mavlink2.MAV_MODE_FLAG_CUSTOM_MODE_ENABLED,
            HOLD,
            mavlink2.MAV_STATE_STANDBY,
            3,
        ).pack(m2)
        for index, (custom, name, standard) in enumerate(items, start=1):
            out += mavlink2.MAVLink_available_modes_message(
                count, index, standard, custom, 0, name
            ).pack(m2)
        return out

    (out / "v2_modes_kisa.bin").write_bytes(
        modes_of(1, [(HOLD, b"", mavlink2.MAV_STANDARD_MODE_POSITION_HOLD)])
    )
    (out / "v2_modes_ext2.bin").write_bytes(
        modes_of(
            3,
            [
                (HOLD, b"", mavlink2.MAV_STANDARD_MODE_POSITION_HOLD),
                (EXT1, b"ANOTHER MODE", 0),
                (EXT2, b"AUTO FOLLOW", 0),
            ],
        )
    )

    # task group 12 (r6 K1): the same PX4's heartbeat alone (AUTO FOLLOW, armed), as after a pause:
    # no list with it; and a new list of the same length as v2_px4.bin's (4) without AUTO FOLLOW,
    # from its first mode on
    hb = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)
    (out / "v2_heartbeat_follow.bin").write_bytes(
        mavlink2.MAVLink_heartbeat_message(
            mavlink2.MAV_TYPE_QUADROTOR,
            mavlink2.MAV_AUTOPILOT_PX4,
            ARMED,
            EXT1,
            mavlink2.MAV_STATE_ACTIVE,
            3,
        ).pack(hb)
    )
    (out / "v2_modes_yeni4.bin").write_bytes(
        modes_of(
            4,
            [
                (POSITION, b"", mavlink2.MAV_STANDARD_MODE_POSITION_HOLD),
                (HOLD, b"", 0),
                (FOLLOW_TARGET, b"", 0),
                (EXT1, b"ANOTHER MODE", 0),
            ],
        )
    )

    # task group 12 (r6 N8): the same PX4 disarmed (Hold), as on the ground before a take-off and
    # after a landing
    (out / "v2_heartbeat_disarmed.bin").write_bytes(
        mavlink2.MAVLink_heartbeat_message(
            mavlink2.MAV_TYPE_QUADROTOR,
            mavlink2.MAV_AUTOPILOT_PX4,
            mavlink2.MAV_MODE_FLAG_CUSTOM_MODE_ENABLED,
            HOLD,
            mavlink2.MAV_STATE_STANDBY,
            3,
        ).pack(mavlink2.MAVLink(None, srcSystem=1, srcComponent=1))
    )

    # r4 D2: PX4 v1.17 sends a text of exactly 50 (or 100) characters with no shorter last chunk
    # (STATUSTEXT.hpp)
    st = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)
    fifty, hundred = b"Preflight Fail: ekf2 missing data, check sensors!!", b"A" * 50 + b"B" * 50
    texts = [(7, 0, fifty), (8, 0, b"Q" * 49), (9, 0, hundred[:50]), (9, 1, hundred[50:])]
    (out / "v2_statustext_50.bin").write_bytes(
        b"".join(
            mavlink2.MAVLink_statustext_message(mavlink2.MAV_SEVERITY_WARNING, t, i, c).pack(st)
            for i, c, t in texts
        )
    )

    # r4 D3: QGC forwards two autopilots (system 1: Hold, armed; system 2: Position, disarmed), turn
    # by turn
    one, two = (mavlink2.MAVLink(None, srcSystem=n, srcComponent=1) for n in (1, 2))
    hb1 = mavlink2.MAVLink_heartbeat_message(
        mavlink2.MAV_TYPE_QUADROTOR,
        mavlink2.MAV_AUTOPILOT_PX4,
        ARMED,
        HOLD,
        mavlink2.MAV_STATE_ACTIVE,
        3,
    )
    hb2 = mavlink2.MAVLink_heartbeat_message(
        mavlink2.MAV_TYPE_QUADROTOR,
        mavlink2.MAV_AUTOPILOT_PX4,
        mavlink2.MAV_MODE_FLAG_CUSTOM_MODE_ENABLED,
        POSITION,
        mavlink2.MAV_STATE_STANDBY,
        3,
    )
    (out / "v2_iki_arac.bin").write_bytes(
        hb1.pack(one) + hb2.pack(two) + hb1.pack(one) + hb2.pack(two)
    )

    # r4 D3: the sim's PX4 of instance 28 is system 29 (PX4 v1.17.0's rcS: MAV_SYS_ID = instance +
    # 1): v2_px4.bin's frames from that system
    (out / "v2_px4_sistem29.bin").write_bytes(
        px4_frames(mavlink2.MAVLink(None, srcSystem=29, srcComponent=1))
    )
    # r6 K3 (task group 12): system 2 (a SITL of instance 1: Position, disarmed) with its attitude
    # and a mode list of its own; no battery, no height (nothing of system 1's may be shown for it)
    sitl2 = mavlink2.MAVLink(None, srcSystem=2, srcComponent=1)
    (out / "v2_arac2.bin").write_bytes(
        b"".join(
            m.pack(sitl2)
            for m in [
                hb2,
                mavlink2.MAVLink_attitude_message(5000, 0.0, 0.3, -1.0, 0, 0, 0),
                mavlink2.MAVLink_available_modes_message(
                    2, 1, mavlink2.MAV_STANDARD_MODE_POSITION_HOLD, POSITION, 0, b""
                ),
                mavlink2.MAVLink_available_modes_message(2, 2, 0, EXT1, 0, b"ANOTHER MODE"),
            ]
        )
    )

    # r6 K2: two PX4 with the same system id; and, for no false alarm, one PX4 over two links and
    # one over a bad link
    write_tlog(out / "v2_ayni_numara_iki_arac.tlog", same_id_two_autopilots())
    write_tlog(out / "v2_tek_arac_iki_baglanti.tlog", one_autopilot_two_links())
    write_tlog(out / "v2_tek_arac_kayipli.tlog", one_autopilot_lossy_link())
    write_tlog(out / "v2_sitl_duraklatma.tlog", one_sitl_paused_and_stepped())

    # bb: one PX4 over USB and a radio, then the radio alone; a fast lossy link (no two links may be
    # seen); the first 6 s of v2_tek_arac_iki_baglanti.tlog without arrival times (one datagram for
    # a scenario); a battery of 58 % alone (SYS_STATUS only: a slow link sends it seldom)
    write_tlog(out / "v2_usb_cikiyor.tlog", usb_then_radio_alone())
    write_tlog(out / "v2_tek_arac_hizli_kayipli.tlog", one_fast_lossy_link())
    both = sorted(one_autopilot_two_links(), key=lambda item: item[0])
    (out / "v2_iki_baglanti_6sn.bin").write_bytes(
        b"".join(frame for at, frame in both if at < 6000)
    )
    battery = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)
    (out / "v2_batarya_58.bin").write_bytes(
        mavlink2.MAVLink_sys_status_message(0, 0, 0, 200, 15800, 1200, 58, 0, 0, 0, 0, 0, 0).pack(
            battery
        )
    )

    # ak (r8): one PX4 whose frames come more than 3 s late at times: QGC stalls; the backlog
    # flushed or mostly lost
    write_tlog(out / "v2_tek_arac_takilma.tlog", one_autopilot_qgc_stalls())
    write_tlog(out / "v2_tek_sitl_takilma_tasma.tlog", one_sitl_stalls_overflowing())
    # ak: one PX4 over USB and a radio whose backlog comes among USB's frames; the same while PX4
    # restarts (the old frames over 8 s; the USB cable out 4 s before, the old frames over 2 s); a
    # SITL opened again four times; and two PX4 that booted 30 s apart (named) and 10 s apart
    # (cannot be told from one PX4's late frames)
    write_tlog(out / "v2_usb_telsiz_birikti.tlog", radio_backlog_beside_usb())
    write_tlog(
        out / "v2_yeniden_baslama_birikti.tlog",
        restart_with_a_radio_backlog(18000, 19500, (8000, 12000, 8000)),
    )
    write_tlog(
        out / "v2_usb_cekildi_birikti.tlog",
        restart_with_a_radio_backlog(14000, 19500, (12000, 10000, 2000)),
    )
    write_tlog(out / "v2_sitl_yeniden_acildi.tlog", one_sitl_opened_again())
    write_tlog(out / "v2_ayni_numara_30sn.tlog", same_id_booted_apart(30000))
    write_tlog(out / "v2_ayni_numara_10sn.tlog", same_id_booted_apart(10000))

    # QGC's own heartbeat (a ground station, system 255): not the autopilot's
    gcs = mavlink2.MAVLink(None, srcSystem=255, srcComponent=190)
    (out / "v2_gcs.bin").write_bytes(
        mavlink2.MAVLink_heartbeat_message(
            mavlink2.MAV_TYPE_GCS,
            mavlink2.MAV_AUTOPILOT_INVALID,
            0,
            0,
            mavlink2.MAV_STATE_ACTIVE,
            3,
        ).pack(gcs)
    )

    # task group 12 (the Durum texts): two PX4 with the number 1 (one powered 12 min ago, one 41 s
    # ago), one datagram per second for a scenario: a heartbeat, then their ATTITUDE in turn (the
    # clock goes back at every second frame)
    same = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)
    for second in range(5):
        frames = [hb1.pack(same)]
        for boot_ms in (734000, 41000, 734020, 41020):
            frames.append(
                mavlink2.MAVLink_attitude_message(
                    boot_ms + 1000 * second, 0.0, 0.0, 0.0, 0, 0, 0
                ).pack(same)
            )
        (out / f"v2_ayni_numara_{second + 1}.bin").write_bytes(b"".join(frames))

    # tlm (07.12): the messages of QGC's telemetry bar, one file each (a test feeds them in its own
    # order), and all of them after px4_frames() in one datagram for a scenario
    bar = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)
    vfr = mavlink2.MAVLink_vfr_hud_message(
        airspeed=0.0, groundspeed=3.27, heading=90, throttle=41, alt=497.5, climb=-0.46
    )
    altitude = mavlink2.MAVLink_altitude_message(
        1000000, 497.4, 497.5, 12.34, 12.34, float("nan"), float("nan")
    )
    altitude_nan = mavlink2.MAVLink_altitude_message(
        1200000, 497.4, float("nan"), float("nan"), float("nan"), float("nan"), float("nan")
    )
    attitude_q = mavlink2.MAVLink_attitude_quaternion_message(
        1000, *quaternion(10.0, -5.0, 90.0), 0, 0, 0, [0, 0, 0, 0]
    )
    gps_raw = mavlink2.MAVLink_gps_raw_int_message(
        1000000, 3, 473979670, 85457340, 509200, 90, 120, 0, 0, 10
    )
    singles = {
        "v2_qgc_vfr_hud.bin": vfr,
        "v2_qgc_altitude.bin": altitude,
        "v2_qgc_altitude_nan.bin": altitude_nan,
        "v2_qgc_home.bin": home_position(),
        "v2_qgc_quaternion.bin": attitude_q,
        "v2_qgc_gps_raw.bin": gps_raw,
    }
    for name, message in singles.items():
        (out / name).write_bytes(message.pack(bar))
    (out / "v2_qgc_degerler.bin").write_bytes(
        px4_frames(mavlink2.MAVLink(None, srcSystem=1, srcComponent=1))
        + b"".join(m.pack(bar) for m in (vfr, altitude, home_position(), attitude_q))
    )
    write_tlog(out / "v2_qgc_ucus.tlog", qgc_flight())

    # the GPS gauge: few satellites and a high HDOP; and what PX4 sends without a GPS (fix 0, the
    # rest "not known": GPS_RAW_INT.hpp). Their own sender, as the ones below
    gps = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)
    for name, (fix, eph, satellites) in {
        "v2_gps_zayif.bin": (3, 310, 5),
        "v2_gps_yok.bin": (0, 65535, 255),
    }.items():
        (out / name).write_bytes(
            mavlink2.MAVLink_gps_raw_int_message(
                2000000, fix, 473979670, 85457340, 509200, eph, eph, 65535, 65535, satellites
            ).pack(gps)
        )

    # ufk (07.12): for QGC's attitude indicator: roll 20, pitch -10 (and yaw 135.4); a steep one
    # (roll -45, pitch 30: the drawing stays in its place). Its own sender: the frames above keep
    # their sequence numbers
    instruments = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)
    for name, (roll, pitch, yaw) in {
        "v2_qgc_ufuk.bin": (20.0, -10.0, 135.4),
        "v2_qgc_ufuk_dik.bin": (-45.0, 30.0, 0.0),
    }.items():
        (out / name).write_bytes(
            mavlink2.MAVLink_attitude_quaternion_message(
                1100, *quaternion(roll, pitch, yaw), 0, 0, 0, [0, 0, 0, 0]
            ).pack(instruments)
        )

    # ufk (07.12): QGC's "Next WP distance" (NAV_CONTROLLER_OUTPUT.wp_dist 137 m) and its battery 0:
    # one battery at 19.3 %, as PX4 says it: rounded in BATTERY_STATUS, rounded up in SYS_STATUS
    share = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)
    (out / "v2_batarya_durum_19.bin").write_bytes(
        mavlink2.MAVLink_battery_status_message(
            0,
            0,
            0,
            2500,
            [14400] + [65535] * 9,
            1200,
            100,
            -1,
            19,
            0,
            mavlink2.MAV_BATTERY_CHARGE_STATE_OK,
            [0, 0, 0, 0],
            0,
            0,
        ).pack(share)
    )
    (out / "v2_batarya_sys_20.bin").write_bytes(
        mavlink2.MAVLink_sys_status_message(0, 0, 0, 200, 14400, 1200, 20, 0, 0, 0, 0, 0, 0).pack(
            share
        )
    )

    # four cells (16.10 V), 12.34 A, 76 %, PX4's level CRITICAL, then a battery 1 QGC keeps apart;
    # and the battery of PX4's SITL (battery_simulator: the whole voltage in the first cell, no
    # current sensor: -1 A sent as -100 cA)
    (out / "v2_qgc_sonraki_nokta.bin").write_bytes(
        mavlink2.MAVLink_nav_controller_output_message(0, 0, 90, 90, 137, 0, 0, 0).pack(instruments)
    )
    cells = [4100, 4050, 4000, 3950] + [65535] * 6
    (out / "v2_qgc_batarya.bin").write_bytes(
        mavlink2.MAVLink_battery_status_message(
            0,
            0,
            0,
            2500,
            cells,
            1234,
            500,
            -1,
            76,
            0,
            mavlink2.MAV_BATTERY_CHARGE_STATE_CRITICAL,
            [0, 0, 0, 0],
            0,
            0,
        ).pack(instruments)
        + mavlink2.MAVLink_battery_status_message(
            1,
            0,
            0,
            2500,
            [12000] + [65535] * 9,
            200,
            100,
            -1,
            10,
            0,
            mavlink2.MAV_BATTERY_CHARGE_STATE_OK,
            [0, 0, 0, 0],
            0,
            0,
        ).pack(instruments)
    )
    (out / "v2_qgc_batarya_sim.bin").write_bytes(
        mavlink2.MAVLink_battery_status_message(
            0,
            0,
            0,
            32767,
            [16200] + [65535] * 9,
            -100,
            0,
            -1,
            100,
            0,
            mavlink2.MAV_BATTERY_CHARGE_STATE_OK,
            [0, 0, 0, 0],
            0,
            0,
        ).pack(instruments)
    )

    # the 3D attitude view: PX4's ATTITUDE (not the quaternion: the view reads ATTITUDE, as
    # Mission Planner), roll 20, pitch -10, yaw 135 and roll -30, pitch 15, yaw -90 [deg];
    # rates 0. Its own sender
    view = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)
    for name, (boot, roll, pitch, yaw) in {
        "v2_attitude_3d.bin": (1200, 20.0, -10.0, 135.0),
        "v2_attitude_3d_2.bin": (1267, -30.0, 15.0, -90.0),
    }.items():
        (out / name).write_bytes(
            mavlink2.MAVLink_attitude_message(
                boot, math.radians(roll), math.radians(pitch), math.radians(yaw), 0, 0, 0
            ).pack(view)
        )


if __name__ == "__main__":
    main()
