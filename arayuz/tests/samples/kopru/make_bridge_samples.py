#!/usr/bin/env python3
"""Writes made-up PX4 bridge messages (m06 requirement 14, Adım 52a schema) for the tests.

The fields of auto_follow_status are Kurt's (msg/AutoFollowStatus.msg), split as the bridge's
STEPS table does; the numbers agree with one another (a person 11.8 m ahead, 9.2 m height).
Run from anywhere: python3 make_bridge_samples.py
"""

import copy
import json
import math
from pathlib import Path

HERE = Path(__file__).resolve().parent


def follow(t0: float, states: list[int], check_name: str = "CHECK_OK") -> dict:
    n = len(states)
    t = [round(t0 - 0.02 * (n - 1 - i), 2) for i in range(n)]
    state_now = states[-1]
    # Kurt's module leaves NaN where it has nothing to say (AutoFollow.cpp); the bridge sends NaN as
    # null. KAYIP_BEKLE and HOLD: it asks to stand still (a real 0), no law, no range.
    # PASİF: nothing.
    following, passive = state_now == 1, state_now == 0
    return {
        "surum": 1,
        "program": "sim_px4_kopru",
        "t_sim": t[-1],
        "slot": "takip_modu",
        "option": "auto_follow",
        "name": "px4_kopru.py",
        "status": "running",
        "reason": None,
        "hz": 50.0,
        "ms": None,
        "input": {"los_seq": 3381, "los_age": 16.0, "los_target": state_now == 1},
        "output": {
            "source": "ulog_akisi",
            "mode": "AUTO FOLLOW",
            "nav_state": 23,
            "armed": True,
            "auto_follow": {
                "state_name": [
                    "STATE_PASIF",
                    "STATE_TAKIP",
                    "STATE_KAYIP_BEKLE",
                    "STATE_HOLD_ISTENDI",
                ][state_now],
                "check_name": check_name,
                "check": {
                    "los_timestamp": 152360000,
                    "los_frd": [0.84, -0.01, 0.55],
                    "los_age": 16.0,
                    "los_seq": 3381,
                    "los_target": state_now == 1,
                    "check_result": 0 if check_name == "CHECK_OK" else 6,
                    "accept_count": 5940,
                    "reject_name_count": 0,
                    "reject_nonfinite_count": 0,
                    "reject_norm_count": 0,
                    "reject_seq_count": 1,
                    "reject_age_count": 2,
                    "reject_position_count": 0,
                    "reject_depression_count": 0,
                    "reject_range_count": 0,
                    "no_target_count": 67,
                    "latency": 20.0,
                },
                "geometry": {
                    "los_ned": [0.84, 0.02, 0.55],
                    "depression": math.radians(33.0),
                    "height_diff": 8.34,
                    "range_meas": 12.84,
                    "target_meas_ned": [41.3, 13.1],
                },
                "filter": {
                    "target_est_ned": [41.2, 13.0],
                    "target_vel_ned": [1.58, 0.21],
                    "filter_updated": True,
                },
                "guidance": {
                    "range_est": 12.7 if following else None,
                    "range_desired": 11.4 if following else None,
                    "vel_cmd_law": [3.6, 0.4] if following else [None, None],
                    "vel_cmd": [3.38, 0.36]
                    if following
                    else [None, None]
                    if passive
                    else [0.0, 0.0],
                    "yaw_cmd": None if passive else math.radians(7.0),
                    "yaw_frozen": False,
                    "alt_hold_z": None if passive else -9.2,
                },
                "state_machine": {
                    "mode_nav_state": 23,
                    "mode_active": True,
                    "state": state_now,
                    "time_since_valid": 0.02 if state_now == 1 else 0.2,
                    "lost_time": 0.0 if state_now == 1 else 0.2,
                    "hold_request_count": 0,
                },
                "other": {},
            },
            "follow_target": None,
            "series": {
                "t": t,
                "speed_cmd": [3.4 if s == 1 else None if s == 0 else 0.0 for s in states],
                "tilt_deg": [6.0 if s == 1 else 21.0 for s in states],
                "state": states,
            },
            "last_request": None,
        },
        "ayarlar": {
            "AF_TRK_ANG": 35.0,
            "AF_TGT_HGT": 0.86,
            "AF_K_DIST": 0.8,
            "AF_K_FF": 1.0,
            "AF_VEL_MAX": 5.0,
            "AF_ACC_MAX": 3.0,
            "AF_ALPHA": 0.5,
            "AF_BETA": 0.1,
            "AF_DATA_TOUT": 500.0,
            "AF_LOST_T": 1.0,
        },
        "metrikler": {
            "window_s": 30,
            "in_view_share": 98.7,
            "lost_count": 26,
            "lost_max_s": 0.24,
            "range_err_m": -0.12,
            "tilt_max_deg": 25.0,
            "rate_max_dps": 160.0,
            "hold_count": 0,
        },
        "gercek": True,
    }


def drone(t: float) -> dict:
    return {
        "surum": 1,
        "program": "sim_px4_kopru",
        "t_sim": t,
        "slot": "dron",
        "option": "px4",
        "name": "px4_kopru.py",
        "status": "running",
        "reason": None,
        "hz": 50.0,
        "ms": None,
        # Kurt's mode asks for a height, not for a vertical speed
        "input": {"vel_sp": [3.38, 0.36, None]},
        "output": {
            "source": "ulog_akisi",
            "mode": "AUTO FOLLOW",
            "nav_state": 23,
            "armed": True,
            "vel": [3.29, 0.31, 0.01],
            "speed_sp": 3.4,
            "speed": 3.3,
            "tilt_deg": 6.0,
            "rate_dps": 12.0,
        },
        "ayarlar": {
            "MPC_XY_VEL_MAX": 12.0,
            "MPC_ACC_HOR": 3.0,
            "MPC_JERK_AUTO": 4.0,
            "MPC_TILTMAX_AIR": 45.0,
        },
        "metrikler": {"window_s": 30, "vel_err_median": 0.08, "tilt_max_deg": 25.0},
        "gercek": False,
    }


def write(name: str, message: dict) -> None:
    (HERE / name).write_text(json.dumps(message, ensure_ascii=False) + "\n", encoding="utf-8")


write("takip_modu.json", follow(152.36, [1] * 5))
write("dron.json", drone(152.36))
# a loss and back: TAKIP -> KAYIP_BEKLE -> TAKIP within the samples of one message (0.06 s brake)
write("takip_modu_kayip.json", follow(152.56, [1, 1, 2, 2, 2, 1, 1, 1, 1, 1]))
lost = follow(152.76, [1, 2, 2, 2, 2], "CHECK_NO_TARGET")
write("takip_modu_kayip_bekle.json", lost)
# road C: px4-listener, a sample every ~0.2 s, no parameters, no Follow Target topics
c = copy.deepcopy(follow(153.0, [1]))
c["status"] = "warning"
c["reason"] = "canlı akış yok: px4-listener (saniyede ~5)"
c["hz"] = 4.7
c["output"]["source"] = "px4_listener"
c["ayarlar"] = {}
write("takip_modu_c.json", c)
# Follow Target flies (PX4's own mode): Kurt's mode waits (PASİF); PX4's estimator and status
# topics in output.follow_target
ft = copy.deepcopy(follow(160.0, [0] * 5))
ft["option"] = "follow_target"
ft["output"]["mode"] = "Follow Target"
ft["output"]["nav_state"] = 19
ft["output"]["auto_follow"]["state_machine"]["mode_active"] = False
ft["output"]["follow_target"] = {
    "target": {"lat": 47.3977, "lon": 8.5456, "alt": 488.1, "vx": 1.5, "vy": 0.3, "vz": 0.0},
    "estimator": {
        "valid": True,
        "stale": False,
        "pos_est": [40.0, 14.0, 0.1],
        "vel_est": [1.5, 0.3, 0.0],
        "prediction_count": 4100,
        "fusion_count": 812,
    },
    "status": {
        "tracked_target_course": math.radians(11.0),
        "follow_angle": math.radians(180.0),
        "orbit_angle_setpoint": math.radians(191.0),
        "angular_rate_setpoint": 0.0,
        "desired_position_raw": [28.7, 11.8, -9.0],
        "in_emergency_ascent": False,
        "gimbal_pitch": math.radians(-35.0),
    },
}
ft["ayarlar"] = {"FLW_TGT_DST": 11.4, "FLW_TGT_HT": 9.0, "FLW_TGT_FA": 180.0, "FLW_TGT_MAX_VEL": 2}
write("takip_modu_ft.json", ft)


# the RC PX4 listens to (output.manual_control): none, the on-screen sticks in the middle, the right
# one pushed forward
for name, pitch in (("yok", None), ("orta", 0.0), ("ileri", 0.5)):
    m = drone(152.36)
    taken = {"valid": True, "roll": 0.0, "pitch": pitch, "yaw": 0.0, "throttle": 0.0}
    m["output"]["manual_control"] = None if pitch is None else taken
    write(f"dron_kumanda_{name}.json", m)


# mk (01.12, m06 Adım 62): the Dron message with PX4's mode list the bridge asked for on its
# own MAVLink link (output.available_modes): a multicopter PX4 v1.17 with Kurt's mode registered
# as its first external mode, in PX4's order. A standard mode comes without a name, as PX4 sends
# it (AVAILABLE_MODES.hpp); the interface names it.
def custom_mode(main: int, sub: int = 0) -> int:
    return main << 16 | sub << 24


def available_modes(system: int, ext1: str = "AUTO FOLLOW") -> dict:
    rows = [  # nav_state, custom mode, name as PX4 sends it, standard mode
        (0, custom_mode(1), "Manual", 0),
        (1, custom_mode(2), "", 2),
        (2, custom_mode(3), "", 1),
        (3, custom_mode(4, 4), "", 4),
        (4, custom_mode(4, 3), "Hold", 0),
        (5, custom_mode(4, 5), "", 3),
        (10, custom_mode(5), "Acro", 0),
        (14, custom_mode(6), "Offboard", 0),
        (15, custom_mode(7), "Stabilized", 0),
        (17, custom_mode(4, 2), "", 9),
        (18, custom_mode(4, 6), "", 8),
        (19, custom_mode(4, 8), "Follow Target", 0),
        (20, custom_mode(4, 9), "Precision Landing", 0),
        (21, custom_mode(3, 1), "", 5),
        (23, custom_mode(4, 11), ext1, 0),
    ]
    modes = [
        {
            "custom_mode": custom,
            "nav_state": nav_state,
            "name": name,
            "standard_mode": standard,
            "external": nav_state >= 23,
            "selectable": True,
        }
        for nav_state, custom, name, standard in rows
    ]
    return {"system": system, "seq": 1, "modes": modes}


listed = drone(152.36)
listed["output"]["available_modes"] = available_modes(1)
write("dron_modlar.json", listed)
# the same list of another PX4 (system 29): not the one QGC forwards, not to be used for it
other = drone(152.36)
other["output"]["available_modes"] = available_modes(29)
write("dron_modlar_sistem29.json", other)
# the bridge's list names the first external mode otherwise: QGC's own list wins when both came
renamed = drone(152.36)
renamed["output"]["available_modes"] = available_modes(1, "KOPRU ADI")
write("dron_modlar_baska_ad.json", renamed)
