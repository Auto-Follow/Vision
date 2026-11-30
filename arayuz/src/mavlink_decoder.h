// Reads MAVLink frames (v1, v2, signed v2), checks their checksum and keeps what the interface shows about PX4:
// heartbeat (armed, custom_mode), the names of the flight modes (AVAILABLE_MODES), battery (SYS_STATUS), height
// (GLOBAL_POSITION_INT), attitude (ATTITUDE), the telemetry radio (RADIO_STATUS) and PX4's text messages (STATUSTEXT);
// for the health indicators (spec 11) VIBRATION, ESTIMATOR_STATUS, EXTENDED_SYS_STATE and the link quality of every frame.
// No socket, no thread and no clock of its own: the caller gives the time, so the tests run it on recorded bytes.
// Assumption (update when m05/m24 is written): PX4 is system <any>, component 1, autopilot MAV_AUTOPILOT_PX4.
#pragma once

#include "health.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QVariantMap>

class MavlinkDecoder
{
public:
	struct Text {
		int severity{6};   // MAV_SEVERITY: 0 emergency ... 3 error, 4 warning, 6 info, 7 debug
		QString text;
	};
	struct Mode {
		quint32 customMode{0};
		QString name;          // from AVAILABLE_MODES, else PX4's fixed name of the mode
		bool selectable{true}; // PX4 says "not user selectable" for an external mode that did not register
	};

	static constexpr double HEARTBEAT_TIMEOUT_MS = 3000; // spec 2: no heartbeat for 3 s = PX4 not there

	void feed(const QByteArray &datagram, double nowMs);

	bool connected(double nowMs) const { return _lastHeartbeatMs > 0 && nowMs - _lastHeartbeatMs < HEARTBEAT_TIMEOUT_MS; }
	bool heartbeatSeen() const { return _lastHeartbeatMs > 0; }
	QString flightMode() const { return heartbeatSeen() ? modeName(_customMode) : QString(); }
	QString modeName(quint32 customMode) const;
	quint32 customMode() const { return _customMode; }
	bool armed() const { return _armed; }
	int sysId() const { return _sysId; }
	// another PX4's heartbeat in the last 3 s (its system id), 0 = none (r4 D3)
	int otherSysId(double nowMs) const { return _otherSysId != 0 && nowMs - _otherMs < HEARTBEAT_TIMEOUT_MS ? _otherSysId : 0; }
	double altitude() const { return _altitude; }     // [m] above home (relative_alt)
	double groundSpeed() const { return _groundSpeed; } // [m/s] from GLOBAL_POSITION_INT vx, vy
	double roll() const { return _roll; }             // [rad] FRD body vs. NED
	double pitch() const { return _pitch; }           // [rad]
	double yaw() const { return _yaw; }               // [rad]
	bool attitudeSeen() const { return _attitudeSeen; }
	int battery() const { return _battery; }          // [%], -1 = not known
	int radio() const { return _radio; }              // [%] RSSI of the telemetry radio, -1 = none
	int radioErrors() const { return _radioErrors; }  // received packets with errors (RADIO_STATUS rxerrors)
	// PX4's battery warning level, BATTERY_STATUS.charge_state (MAV_BATTERY_CHARGE_STATE: 1 ok, 2 low, 3 critical,
	// 4 emergency, 5 failed, 6 unhealthy, 7 charging); 0 = not said, -1 = no BATTERY_STATUS yet
	int batteryState() const { return _batteryState; }
	double batteryMs() const { return _batteryMs; }   // when the battery was last heard of (SYS_STATUS / BATTERY_STATUS), 0 = never
	double radioMs() const { return _radioMs; }       // when the last RADIO_STATUS came, 0 = never
	quint64 frames() const { return _frames; }        // good frames of the messages decoded here
	quint64 allFrames() const { return _allFrames; }  // every whole frame the link quality counted (spec 11)
	const health::LinkQuality &link() const { return _link; }
	// the health indicators at this moment (spec 11): link, vibration, ekf, radio; levels as "good" / "warn" / "bad" /
	// "none"; ages in seconds. now: the same steady clock as feed() [ms]
	QVariantMap health(double nowMs) const;
	quint64 badChecksums() const { return _badCrc; }
	QList<Mode> modes() const;                        // in PX4's order (mode_index)
	static constexpr double CHUNK_WAIT_MS = 1000;     // a chunked text with no chunk for this long is whole
	// STATUSTEXTs since the last call; with the time [ms], also the chunked ones whose end was not marked (r4 D2)
	QList<Text> takeTexts(double nowMs = -1);

	// PX4's fixed name of a mode (px4_custom_mode.h, as QGC shows it); an external mode without a name: "Dış mod <n>"
	static QString builtinModeName(quint32 customMode);

private:
	void frame(quint32 msgId, int sysId, int compId, int seq, const uchar *frame, int headerLen, int len, double nowMs);
	void message(quint32 msgId, int sysId, int compId, const uchar *payload, int len, double nowMs);

	double _lastHeartbeatMs{0};
	quint32 _customMode{0};
	bool _armed{false}, _attitudeSeen{false};
	int _sysId{0}, _battery{-1}, _radio{-1}, _radioErrors{0}, _batteryState{-1};
	double _batteryMs{0}, _otherMs{0};
	int _otherSysId{0};
	double _altitude{0}, _groundSpeed{0}, _roll{0}, _pitch{0}, _yaw{0};
	quint64 _frames{0}, _badCrc{0};
	QHash<quint32, Mode> _modes;       // by custom_mode
	QHash<quint32, int> _modeIndex;    // custom_mode -> mode_index
	int _modeCount{0};                 // number_modes of the list being read
	QList<Text> _texts;
	struct Chunked { QString text; int severity{6}; double ms{0}; };
	QHash<int, Chunked> _chunks;       // STATUSTEXT id -> text so far (long texts come in chunks), when the last came

	// spec 11: every whole frame counts for the link quality BEFORE the decoder's own id filter (an id it does not know
	// is still a received packet: QGC checked its CRC when it forwarded it)
	health::LinkQuality _link;
	health::QgcLoss _qgc;
	quint64 _allFrames{0};
	double _lastFrameMs{0};
	struct Vibration {
		double x{0}, y{0}, z{0};
		std::array<quint32, 3> clipping{};
		std::optional<std::array<quint32, 3>> previous;
	};
	std::optional<Vibration> _vibration;
	std::optional<health::EkfFields> _ekf;
	struct Radio { int rssi{255}, remrssi{255}, noise{255}, remnoise{255}, txbuf{0}, rxErrors{0}, fixed{0}; };
	std::optional<Radio> _radioStatus;
	double _vibrationMs{0}, _ekfMs{0}, _radioMs{0}, _clipWarningMs{0};
	health::IntervalTracker _vibrationRate, _ekfRate, _radioRate;
	int _landedState{0};               // EXTENDED_SYS_STATE: 0 unknown, 1 on ground, 2 in air, 3 takeoff, 4 landing
};
