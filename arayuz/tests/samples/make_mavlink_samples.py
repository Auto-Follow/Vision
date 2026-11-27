"""Makes the small MAVLink byte files of the interface's tests (run once; the files stay in git).

The frames come from pymavlink (pinned 2.4.50), an encoder independent of the interface's own
hand-written decoder, so a passing test shows the decoder reads what a real MAVLink library writes.
Nothing here runs in the tests.

    python3 arayuz/tests/samples/make_mavlink_samples.py
"""

from pathlib import Path

from pymavlink.dialects.v10 import common as mavlink1
from pymavlink.dialects.v20 import development as mavlink2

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


def main() -> None:
    """Writes every sample file into tests/samples/mavlink/."""
    OUT.mkdir(exist_ok=True)
    mav2 = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)
    (OUT / "v2_px4.bin").write_bytes(px4_frames(mav2))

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
    (OUT / "v1_px4.bin").write_bytes(b"".join(m.pack(mav1) for m in v1))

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
    (OUT / "v2_signed.bin").write_bytes(heartbeat.pack(signed))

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
    (OUT / "v2_bad_crc.bin").write_bytes(bytes(bad))

    # QGC's own heartbeat (a ground station, system 255): not the autopilot's
    gcs = mavlink2.MAVLink(None, srcSystem=255, srcComponent=190)
    (OUT / "v2_gcs.bin").write_bytes(
        mavlink2.MAVLink_heartbeat_message(
            mavlink2.MAV_TYPE_GCS,
            mavlink2.MAV_AUTOPILOT_INVALID,
            0,
            0,
            mavlink2.MAV_STATE_ACTIVE,
            3,
        ).pack(gcs)
    )


if __name__ == "__main__":
    main()
