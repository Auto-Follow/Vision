"""Makes the MAVLink byte files of the health tests (task group 9; run once, the files stay in git),
with pymavlink (pinned 2.4.50) as an encoder independent of the interface's own decoder.

  mavlink/health_mixed.bin    PX4 (1/1): a heartbeat, then 300 frames whose ids the decoder
                              mostly does NOT know (BATTERY_STATUS, SCALED_IMU, HIGHRES_IMU, ...)
                              between ATTITUDE, VIBRATION (2x), ESTIMATOR_STATUS and
                              EXTENDED_SYS_STATE: none is lost, the link must stay 100 %
  mavlink/health_dropped.bin  the same stream without every 10th frame after the heartbeat: 30
                              lost in 30 gaps
  mavlink/health_radio_v1.bin a SiK radio's RADIO_STATUS (51/68, MAVLink v1), 3 frames in a row

    python3 arayuz/tests/samples/make_health_mavlink.py
"""

import math
from pathlib import Path

from pymavlink.dialects.v10 import common as mavlink1
from pymavlink.dialects.v20 import development as mavlink2

OUT = Path(__file__).resolve().parent / "mavlink"


class Sink:
    """Collects what MAVLink.send() writes: send() (not pack()) numbers the frames (seq + 1
    each)."""

    def __init__(self) -> None:
        self.frames: list[bytes] = []

    def write(self, b: bytes) -> None:
        self.frames.append(bytes(b))


def px4_stream() -> list[bytes]:
    sink = Sink()
    mav = mavlink2.MAVLink(sink, srcSystem=1, srcComponent=1)
    mav.send(
        mav.heartbeat_encode(
            mavlink2.MAV_TYPE_QUADROTOR,
            mavlink2.MAV_AUTOPILOT_PX4,
            mavlink2.MAV_MODE_FLAG_CUSTOM_MODE_ENABLED | mavlink2.MAV_MODE_FLAG_SAFETY_ARMED,
            (3 << 24) | (4 << 16),
            mavlink2.MAV_STATE_ACTIVE,
        )
    )
    for i in range(300):
        k = i % 10
        if k == 0:
            m = mav.attitude_encode(i, 0.01, -0.1, 1.5, 0, 0, 0)
        elif k == 1:
            m = mav.battery_status_encode(0, 0, 0, 2500, [4000] * 10, 100, 1000, 2000, 71)
        elif k == 2:
            m = mav.scaled_imu_encode(i, 1, 2, 3, 4, 5, 6, 7, 8, 9)
        elif k == 3:
            m = mav.highres_imu_encode(i, 0, 0, -9.8, 0, 0, 0, 0, 0, 0, 1000, 0, 0, 20, 0)
        elif k == 4 and i in (4, 154):
            clip = 3 if i == 4 else 5
            m = mav.vibration_encode(i, 1.5e-4, 0.031, 6.2, clip, 0, 0)
        elif k == 5:
            m = mav.estimator_status_encode(
                i,
                1 | 2 | 4 | 8 | 16 | 32 | 256 | 512,
                0.12,
                0.21,
                0.33,
                0.71,
                math.nan,
                math.nan,
                0.4,
                0.6,
            )
        elif k == 6:
            m = mav.extended_sys_state_encode(0, mavlink2.MAV_LANDED_STATE_IN_AIR)
        elif k == 7:
            m = mav.local_position_ned_encode(i, 1, 2, -9, 0, 0, 0)
        else:
            m = mav.servo_output_raw_encode(i, 0, 1500, 1500, 1500, 1500, 0, 0, 0, 0)
        mav.send(m)
    return sink.frames


def main() -> None:
    frames = px4_stream()
    (OUT / "health_mixed.bin").write_bytes(b"".join(frames))
    kept = [f for i, f in enumerate(frames) if i == 0 or i % 10 != 0]
    (OUT / "health_dropped.bin").write_bytes(b"".join(kept))
    radio_sink = Sink()
    radio = mavlink1.MAVLink(radio_sink, srcSystem=51, srcComponent=68)
    for _ in range(3):
        radio.send(radio.radio_status_encode(120, 110, 95, 40, 255, 3, 1))
    (OUT / "health_radio_v1.bin").write_bytes(b"".join(radio_sink.frames))
    print(len(frames), "frames;", len(frames) - len(kept), "dropped")


if __name__ == "__main__":
    main()
