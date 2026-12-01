"""Reference implementations of the m20 health indicators: link quality, vibration, EKF status.

Pure computation, standard library only, no I/O: the interface agent ports this to C++ and the tests
in test_saglik_ref.py are the specification (same inputs, same outputs). Sources for every rule are
in the report (rapor.md); the short source note is next to each constant.

Time is always passed in by the caller (seconds, monotonic clock), never read here."""

from __future__ import annotations

import math
import struct
from collections.abc import Iterable
from dataclasses import dataclass, field

# --------------------------------------------------------------------------------------------------
# Link quality: Mission Planner's algorithm (linkqualitygcs) MissionPlanner master 1a36122003
# ExtLibs/ArduPilot/Mavlink/MAVLinkInterface.cs:5069-5245 (seq check, 5 s decay), :5475
# (lastvalidpacket), CurrentState.cs:4683-4694 (percentage, 10 s timeout); release 1.3.83
# (b78a7495fe) MAVLinkInterface.cs:5038-5044, 5103-5155 (older seq check).
# --------------------------------------------------------------------------------------------------

MP_DECAY_PERIOD_S = 5.0  # packetlosttimer.AddSeconds(5)
MP_DECAY_FACTOR = 0.8  # packetslost * 0.8f, packetsnotlost * 0.8f
MP_LATE_WINDOW = 64  # latePacketWindow (master only)
MP_LATE_MAX_GAP_S = (
    1.0  # sincePreviousPacketIsShort: < 1 s since the previous valid packet (master only)
)
MP_TIMEOUT_S = 10.0  # linkqualitygcs = 0 after 10 s without a valid packet
MASK64 = (1 << 64) - 1


def f32(x: float) -> float:
    """Round to a 32-bit float: Mission Planner keeps packetslost / packetsnotlost as C# float (use
    float in C++)."""
    return struct.unpack("f", struct.pack("f", x))[0]


VARIANT_MASTER = "master"  # Mission Planner master / beta (late packets are not counted as lost)
VARIANT_1383 = "1.3.83"  # Mission Planner 1.3.83 stable release


@dataclass
class MpCounters:
    """MAVState fields of one (sysid, compid) that the link quality uses."""

    recv_seq: int  # recvpacketcount: seq of the newest packet
    recv_mask: int = 0  # recvpacketmask: bit n set = seq (recv_seq - n - 1) received (master)
    lost: float = 0.0  # packetslost
    not_lost: float = 0.0  # packetsnotlost
    decay_time: float | None = None  # packetlosttimer (None = DateTime.MinValue)
    last_valid: float | None = None  # lastvalidpacket (None = never)
    lost_events: int = 0  # synclost (number of gaps), for the details text only


class MpLinkQuality:
    """Mission Planner's link quality, one counter set per (sysid, compid).

    Call on_packet() for every frame that passed the CRC check (and the signature check, if signed),
    in the order they arrive. quality() is what Mission Planner's HUD shows for the selected
    vehicle."""

    def __init__(self, variant: str = VARIANT_MASTER) -> None:
        if variant not in (VARIANT_MASTER, VARIANT_1383):
            raise ValueError(f"unknown variant {variant!r}")
        self.variant = variant
        self.counters: dict[tuple[int, int], MpCounters] = {}

    def on_packet(self, sysid: int, compid: int, seq: int, now: float) -> int:
        """Count one valid frame; returns the number of packets counted as lost by it (for
        tests/events)."""
        key = (sysid, compid)
        c = self.counters.get(key)
        if c is None:
            # master: "the first packet is taken as a dup of itself"; 1.3.83: recvpacketcount = seq
            # - 1
            c = MpCounters(recv_seq=seq if self.variant == VARIANT_MASTER else (seq - 1) & 0xFF)
            self.counters[key] = c

        # update packet loss statistics: every 5 s (checked only when a packet arrives) both
        # counters * 0.8
        if c.decay_time is None or c.decay_time + MP_DECAY_PERIOD_S < now:
            c.decay_time = now
            c.lost = f32(c.lost * f32(MP_DECAY_FACTOR))
            c.not_lost = f32(c.not_lost * f32(MP_DECAY_FACTOR))

        if self.variant == VARIANT_MASTER:
            counted = self._seq_master(c, seq, now)
        else:
            counted = self._seq_1383(c, seq)
        c.not_lost = f32(c.not_lost + 1)
        c.last_valid = now
        return counted

    @staticmethod
    def _seq_master(c: MpCounters, seq: int, now: float) -> int:
        delta = (seq - c.recv_seq) & 0xFF
        packets_behind = 0x100 - delta
        late_bit = (1 << (packets_behind - 1)) if packets_behind <= MP_LATE_WINDOW else 0
        short = c.last_valid is not None and (now - c.last_valid) < MP_LATE_MAX_GAP_S
        if delta == 0:
            return 0  # duplicate seq (3DR radio bug workaround): received, not lost
        if late_bit != 0 and (c.recv_mask & late_bit) == 0 and short:
            # a late packet fills a hole that was counted as lost when the newer one came
            c.recv_mask |= late_bit
            if c.lost >= 1:
                c.lost = f32(c.lost - 1)
            return -1
        num_lost = delta - 1
        if num_lost:
            c.lost = f32(c.lost + num_lost)
            c.lost_events += 1
        mask = (c.recv_mask << delta) & MASK64 if delta < 64 else 0
        if delta <= MP_LATE_WINDOW:
            mask |= 1 << (delta - 1)
        c.recv_mask = mask
        c.recv_seq = seq
        return num_lost

    @staticmethod
    def _seq_1383(c: MpCounters, seq: int) -> int:
        expected = (c.recv_seq + 1) % 0x100
        num_lost = 0
        if seq != expected and seq != c.recv_seq:  # second part: 3DR radio duplicate seq
            # Kept exactly as in 1.3.83, including its two faults: a late packet counts ~255 lost,
            # and a gap right after seq 255 counts 256 too many ("seq < recvpacketcount + 1" with
            # expected already 0).
            if seq < c.recv_seq + 1:
                num_lost = 0x100 - expected + seq
            else:
                num_lost = seq - expected
            c.lost = f32(c.lost + num_lost)
            c.lost_events += 1
        c.recv_seq = seq
        return num_lost

    def quality(self, sysid: int, compid: int, now: float) -> int | None:
        """linkqualitygcs [%] as Mission Planner shows it; None = no packet from this sender yet."""
        c = self.counters.get((sysid, compid))
        if c is None or c.not_lost == 0:
            return None
        if c.last_valid is None or (now - c.last_valid) > MP_TIMEOUT_S:
            return 0
        # float / float, then * 100.0 in double; the (ushort) cast truncates
        q = int(f32(c.not_lost / f32(c.not_lost + c.lost)) * 100.0)
        return min(q, 100)


def mp_bars(quality: int | None) -> int:
    """Number of green bars Mission Planner's HUD draws (HUD.cs:2830-2843): > 80, > 50, > 20."""
    if quality is None:
        return 0
    return (quality > 20) + (quality > 50) + (quality > 80)


def mp_cross(quality: int | None) -> bool:
    """Mission Planner draws a red cross over the percentage when it is 0 (HUD.cs:2847)."""
    return quality == 0


# --------------------------------------------------------------------------------------------------
# QGroundControl v5.1.4's loss percentage (for comparison only),
# src/Comms/MAVLinkProtocol.cc:152-183: cumulative since the link was opened, per link (channel);
# expected seq per (sysid, compid).
# --------------------------------------------------------------------------------------------------


@dataclass
class QgcLoss:
    total_received: int = 0
    total_lost: int = 0
    running_percent: float = 0.0
    last_seq: dict[tuple[int, int], int] = field(default_factory=dict)

    def on_packet(self, sysid: int, compid: int, seq: int) -> None:
        self.total_received += 1
        key = (sysid, compid)
        if key not in self.last_seq:
            expected = seq
        elif seq == self.last_seq[key]:
            return  # duplicate: received, not lost, last seq unchanged
        else:
            expected = (self.last_seq[key] + 1) & 0xFF
        lost = seq - expected if seq >= expected else seq + 256 - expected
        self.total_lost += lost
        self.last_seq[key] = seq
        current = self.total_lost / (self.total_received + self.total_lost) * 100.0
        self.running_percent = (current + self.running_percent) * 0.5


# --------------------------------------------------------------------------------------------------
# VIBRATION (#241) as PX4 v1.17 fills it: src/modules/mavlink/streams/VIBRATION.hpp:72-118
#   vibration_x = delta_angle_coning_metric [rad^2], vibration_y = gyro_vibration_metric [rad/s],
#   vibration_z = accel_vibration_metric [m/s^2] of the IMU whose accel is the selected one;
#   clipping_0/1/2 = accel_clipping[0]+[1]+[2] of vehicle_imu_status instances 0/1/2 (cumulative
#   since boot).
# --------------------------------------------------------------------------------------------------

ACCEL_VIBE_WARN = (
    4.905  # m/s^2: Flight Review green/orange (0.5 g), configured_plots.py:704-706 (PX4 >= 1.13)
)
ACCEL_VIBE_BAD = 9.81  # m/s^2: Flight Review orange/red (1 g)
PX4_CLIP_NOTIFY_COUNT = (
    1000  # VehicleIMU.cpp:390-399 "Accel N clipping, not safe to fly!" (+1000, >= 3 s apart)
)

GOOD, WARN, BAD, NONE = "good", "warn", "bad", "none"


@dataclass
class VibrationView:
    coning_rad2: float
    gyro_vibe_rad_s: float
    accel_vibe_m_s2: float
    accel_level: str
    clipping: tuple[int, int, int]
    clipping_increase: tuple[
        int | None, int | None, int | None
    ]  # since the previous VIBRATION; None = first
    clipping_level: str


def accel_vibe_level(value: float) -> str:
    if not math.isfinite(value):
        return NONE
    if value < ACCEL_VIBE_WARN:
        return GOOD
    if value < ACCEL_VIBE_BAD:
        return WARN
    return BAD


def clip_increase(new: int, old: int | None) -> int | None:
    """Increase of a cumulative uint32 counter; a smaller value means PX4 restarted (counts from 0
    again)."""
    if old is None:
        return None
    return new - old if new >= old else new


def vibration_view(
    vibration_x: float,
    vibration_y: float,
    vibration_z: float,
    clipping: tuple[int, int, int],
    previous_clipping: tuple[int, int, int] | None,
    accel_error_flag: bool = False,
    px4_clipping_warning: bool = False,
) -> VibrationView:
    """What the Health panel shows for one VIBRATION message.

    clipping level: bad when PX4 itself says so (ESTIMATOR_STATUS flag ACCEL_ERROR, i.e. EKF
    bad_acc_vertical or bad_acc_clipping, or the STATUSTEXT "Accel N clipping, not safe to fly!");
    warn when any count went up since the previous message; good otherwise."""
    inc = tuple(
        clip_increase(clipping[i], previous_clipping[i] if previous_clipping else None)
        for i in range(3)
    )
    if accel_error_flag or px4_clipping_warning:
        clip_level = BAD
    elif any(x is not None and x > 0 for x in inc):
        clip_level = WARN
    else:
        clip_level = GOOD
    return VibrationView(
        coning_rad2=vibration_x,
        gyro_vibe_rad_s=vibration_y,
        accel_vibe_m_s2=vibration_z,
        accel_level=accel_vibe_level(vibration_z),
        clipping=clipping,
        clipping_increase=inc,  # type: ignore[arg-type]
        clipping_level=clip_level,
    )


# --------------------------------------------------------------------------------------------------
# ESTIMATOR_STATUS (#230) as PX4 v1.17 fills it: streams/ESTIMATOR_STATUS.hpp:44-56 (primary
# instance); ratios = EKF2.cpp:1818-1840 -> ekf_helper.cpp:408-650: sqrt(|low-pass(sign(innov) *
# innov^2/(gate^2 var))|), tau 0.5 s (ekf.h:1066-1112). 1.0 = at the gate; the filtered value is
# limited to [0, 2]. NaN = not fused.
# --------------------------------------------------------------------------------------------------

EKF_RATIO_WARN = (
    0.5  # PX4 docs tuning_the_ecl_ekf.md:750, MAVLink common.xml ESTIMATOR_STATUS, EKF2.cpp:1851
)
EKF_RATIO_BAD = 1.0  # > 1: the measurement is rejected (ekf.h:1130 test_ratio > 1)

# (field, Turkish label, English label as in Mission Planner / PX4)
EKF_RATIOS = (
    ("vel_ratio", "Hız", "Velocity"),
    ("pos_horiz_ratio", "Yatay konum", "Position (Horiz)"),
    ("pos_vert_ratio", "Yükseklik", "Position (Vert)"),
    ("mag_ratio", "Pusula / burun yönü", "Compass"),
    ("hagl_ratio", "Yerden yükseklik", "Terrain"),
    ("tas_ratio", "Hava hızı", "Airspeed"),
)

# ESTIMATOR_STATUS_FLAGS (MAVLink common.xml); names as Mission Planner prints them
# (EKFStatus.cs:43-50).
EKF_FLAGS = (
    (1, "attitude"),
    (2, "velocity_horiz"),
    (4, "velocity_vert"),
    (8, "pos_horiz_rel"),
    (16, "pos_horiz_abs"),
    (32, "pos_vert_abs"),
    (64, "pos_vert_agl"),
    (128, "const_pos_mode"),
    (256, "pred_pos_horiz_rel"),
    (512, "pred_pos_horiz_abs"),
    (1024, "gps_glitch"),
    (2048, "accel_error"),
)
# Must be on in flight for our multicopter with GNSS (Mission Planner marks the last three red when
# off).
EKF_FLAGS_NEEDED = (
    "attitude",
    "velocity_horiz",
    "velocity_vert",
    "pos_horiz_rel",
    "pos_horiz_abs",
    "pos_vert_abs",
)
EKF_FLAGS_BAD_WHEN_ON = ("gps_glitch", "accel_error")


@dataclass
class EkfRatio:
    field: str
    value: float | None  # None = NaN: the measurement is not being fused
    level: str


@dataclass
class EkfView:
    ratios: list[EkfRatio]
    flags_on: list[str]
    flags_level: str
    problems: list[str]
    level: str  # worst of all
    pos_horiz_accuracy_m: float | None
    pos_vert_accuracy_m: float | None


def ekf_ratio_level(value: float | None) -> str:
    if value is None:
        return NONE
    if value > EKF_RATIO_BAD:
        return BAD
    if value >= EKF_RATIO_WARN:
        return WARN
    return GOOD


def _finite_or_none(x: float) -> float | None:
    return x if math.isfinite(x) else None


def worst(levels: Iterable[str]) -> str:
    order = {NONE: 0, GOOD: 1, WARN: 2, BAD: 3}
    out = NONE
    for lv in levels:
        if order[lv] > order[out]:
            out = lv
    return out


def ekf_view(fields: dict, in_air: bool) -> EkfView:
    """fields: the decoded ESTIMATOR_STATUS (names as in MAVLink). in_air from
    EXTENDED_SYS_STATE.landed_state (or HEARTBEAT armed): on the ground at rest PX4 sets
    const_pos_mode and may not have position flags yet."""
    ratios = []
    for name, _tr, _en in EKF_RATIOS:
        v = _finite_or_none(float(fields[name]))
        ratios.append(EkfRatio(name, v, ekf_ratio_level(v)))
    flags = int(fields["flags"])
    on = [n for bit, n in EKF_FLAGS if flags & bit]
    problems = []
    if in_air:
        problems += [f"{n} off" for n in EKF_FLAGS_NEEDED if n not in on]
        if "const_pos_mode" in on:
            problems.append("const_pos_mode on")
    problems += [f"{n} on" for n in EKF_FLAGS_BAD_WHEN_ON if n in on]
    if not on:
        problems.append("no flag (EKF not running)")
    flags_level = BAD if problems else GOOD
    return EkfView(
        ratios=ratios,
        flags_on=on,
        flags_level=flags_level,
        problems=problems,
        level=worst([r.level for r in ratios] + [flags_level]),
        pos_horiz_accuracy_m=_finite_or_none(float(fields["pos_horiz_accuracy"])),
        pos_vert_accuracy_m=_finite_or_none(float(fields["pos_vert_accuracy"])),
    )


# --------------------------------------------------------------------------------------------------
# RADIO_STATUS (#109) from a SiK radio (sysid '3' = 51, compid 'D' = 68; SiK
# Firmware/radio/mavlink.c:53-54, 190-199). QGC v5.1.4 RadioStatusFactGroup.cc: dBm = raw / 1.9 -
# 127 limited to [-120, 0] for SiK. ArduPilot SiK docs: fade margin [dB] ~ (rssi - noise) / 2.
# --------------------------------------------------------------------------------------------------

SIK_SYSID = 51
SIK_COMPID = 68


def sik_dbm(raw: int) -> int | None:
    if raw == 255:
        return None  # UINT8_MAX: unknown (common.xml)
    return max(-120, min(0, round(raw / 1.9 - 127.0)))


@dataclass
class RadioView:
    local_dbm: int | None
    remote_dbm: int | None
    local_fade_margin_db: float | None
    remote_fade_margin_db: float | None
    txbuf_percent: int
    rxerrors: int
    fixed: int


def radio_view(
    rssi: int, remrssi: int, noise: int, remnoise: int, txbuf: int, rxerrors: int, fixed: int
) -> RadioView:
    def margin(sig: int, nse: int) -> float | None:
        if sig == 255 or nse == 255:
            return None
        return (sig - nse) / 2.0

    return RadioView(
        local_dbm=sik_dbm(rssi),
        remote_dbm=sik_dbm(remrssi),
        local_fade_margin_db=margin(rssi, noise),
        remote_fade_margin_db=margin(remrssi, remnoise),
        txbuf_percent=txbuf,
        rxerrors=rxerrors,
        fixed=fixed,
    )


# --------------------------------------------------------------------------------------------------
# Staleness: every value is shown with "n s ago"; it turns grey when older than 3 nominal intervals.
# --------------------------------------------------------------------------------------------------

STALE_INTERVALS = 3.0
STALE_MIN_S = 3.0


def is_stale(age_s: float, nominal_interval_s: float) -> bool:
    return age_s > max(STALE_INTERVALS * nominal_interval_s, STALE_MIN_S)


@dataclass
class IntervalTracker:
    """Median of the last arrival intervals of one message, i.e. its real rate on this link."""

    size: int = 9
    last: float | None = None
    intervals: list[float] = field(default_factory=list)

    def on_message(self, now: float) -> None:
        if self.last is not None and now > self.last:
            self.intervals.append(now - self.last)
            del self.intervals[: -self.size]
        self.last = now

    def nominal(self, default: float) -> float:
        if not self.intervals:
            return default
        s = sorted(self.intervals)
        return s[len(s) // 2]
