// Reads MAVLink frames (v1, v2, signed v2), checks their checksum and keeps what the interface shows about PX4:
// heartbeat (armed, custom_mode), the names of the flight modes (AVAILABLE_MODES), battery (BATTERY_STATUS, else SYS_STATUS), height
// (GLOBAL_POSITION_INT), attitude (ATTITUDE), the telemetry radio (RADIO_STATUS) and PX4's text messages (STATUSTEXT);
// for the health indicators (spec 11) VIBRATION, ESTIMATOR_STATUS, EXTENDED_SYS_STATE and the link quality of every frame.
// No socket, no thread and no clock of its own: the caller gives the time, so the tests run it on recorded bytes.
// Assumption (update when m05/m24 is written): PX4 is system <any>, component 1, autopilot MAV_AUTOPILOT_PX4.
// Two PX4 forwarded by QGC (task group 12): one is shown, the one QGC 5.1.4 shows by itself (the first
// heard; see heartbeat(); in the sim one exception, setSimMode()); another one shown = nothing of the old one's values
// stays. Two PX4 with the same system id cannot be told apart (QGC cannot either): duplicateSysId() says so.
#pragma once

#include "health.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QVariantMap>
#include <QVector>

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

	static void quaternionToEuler(const float q[4], float &roll, float &pitch, float &yaw); // [rad], as QGC
	static constexpr double HEARTBEAT_TIMEOUT_MS = 3000; // spec 2: no heartbeat for 3 s = PX4 not there

	void feed(const QByteArray &datagram, double nowMs);
	// the interface's mode, sim or real flight (the window's: --kip, the top bar). The one exception to QGC's
	// rule of which PX4 is shown (a PX4 first heard after the shown one fell silent takes its place: heartbeat()) holds
	// only in the sim; in real flight QGC's rule alone. Not told: real flight (no vehicle shown that QGC does not show)
	void setSimMode(bool sim) { _simMode = sim; }
	bool simMode() const { return _simMode; }

	// the PX4 shown: its heartbeat in the last 3 s
	bool connected(double nowMs) const { return _v.lastHeartbeatMs > 0 && nowMs - _v.lastHeartbeatMs < HEARTBEAT_TIMEOUT_MS; }
	bool heartbeatSeen() const { return _v.lastHeartbeatMs > 0; }
	QString flightMode() const { return heartbeatSeen() ? modeName(_v.customMode) : QString(); }
	QString modeName(quint32 customMode) const;
	quint32 customMode() const { return _v.customMode; }
	bool armed() const { return _v.armed; }
	int sysId() const { return _sysId; }               // system id of the PX4 shown, 0 = none yet
	// another PX4's heartbeat in the last 3 s (its system id; the newest one's), 0 = none
	int otherSysId(double nowMs) const;
	// two PX4 send with the shown system id (a SITL of instance 0 and a real Pixhawk are both system 1, rcS:140
	// and mavlink_params.c): the boot clock in their ATTITUDE or GLOBAL_POSITION_INT went back and forth between two
	// values in the last 10 s. The values shown are then a mix of the two. One PX4 has one clock, also when it is
	// heard over two links at once (USB and a radio: two sequence counters, so the counters alone cannot tell).
	// a false "two PX4" in flight is worse than a late or a missed one: named after about 4 s, and only if the
	// two booted more than CLOCK_MATCH_MS apart (a radio's backlog beside USB can be 15 s late: clockAt())
	bool duplicateSysId(double nowMs) const;
	static constexpr double CLOCK_MATCH_MS = 20000;      // one clock: (arrival - time since boot) within this
	static constexpr double DUPLICATE_WINDOW_MS = 10000;
	static constexpr int DUPLICATE_RETURNS = 4;          // steps back to a clock left before, within the window
	static constexpr double DUPLICATE_STEP_MS = 1000;    // each this long or longer after the one counted before it
	double altitude() const { return _v.altitude; }     // [m] above home (relative_alt)
	double groundSpeed() const { return _v.groundSpeed; } // [m/s] from GLOBAL_POSITION_INT vx, vy
	double roll() const { return _v.roll; }             // [rad] FRD body vs. NED
	double pitch() const { return _v.pitch; }           // [rad]
	double yaw() const { return _v.yaw; }               // [rad]
	bool attitudeSeen() const { return _v.attitudeSeen; }
	// the 3D attitude view: ATTITUDE messages of the shown PX4's autopilot so far (a new one: a new picture), and their
	// rate [1/s]: the mean of the last ATTITUDE_RATE_INTERVALS intervals of their arrival, 0 after ATTITUDE_RATE_GONE_MS
	// without one (now: the same steady clock as feed() [ms])
	quint64 attitudeCount() const { return _v.attitudeCount; }
	double attitudeRate(double nowMs) const;
	static constexpr int ATTITUDE_RATE_INTERVALS = 30;
	static constexpr double ATTITUDE_RATE_GONE_MS = 2000;
	// [%], -1 = not known. QGC's: BATTERY_STATUS of battery 0 (PX4 rounds it; SYS_STATUS's is rounded up, one more at
	// times: 19 % on Değerler's Battery gauge and 20 % in Durum). SYS_STATUS's while BATTERY_STATUS never came, says no percent
	// or stopped coming
	int battery() const { return batterySource().percent; }
	int radioErrors() const { return _radioErrors; }    // received packets with errors (RADIO_STATUS rxerrors)
	// PX4's battery warning level, BATTERY_STATUS.charge_state (MAV_BATTERY_CHARGE_STATE: 1 ok, 2 low, 3 critical,
	// 4 emergency, 5 failed, 6 unhealthy, 7 charging); 0 = not said, -1 = no BATTERY_STATUS yet. Kept when BATTERY_STATUS
	// stops: a low battery does not recover in the air
	int batteryState() const { return _v.batteryState; }
	double batteryMs() const { return batterySource().ms; }   // when the message battery() is from last came, 0 = never
	// the battery is old after 3 of its measured intervals, at least 5 s (a slow radio sends it every 3.5 s and
	// more rarely) and at most 20 s; of that message alone: two that come together would halve the interval
	double batteryInterval() const { return batterySource().rate.nominal(1.0); }
	bool batteryStale(double nowMs) const { return batterySource().ms > 0 && batterySource().staleAfter(nowMs, 0); }
	double radioMs() const { return _radioMs; }         // when the last RADIO_STATUS came, 0 = never
	quint64 frames() const { return _frames; }          // good frames of the messages decoded here
	quint64 allFrames() const { return _allFrames; }    // every whole frame the link quality counted (spec 11)
	const health::LinkQuality &link() const { return _link; }
	// the health indicators at this moment (spec 11): link, vibration, ekf, radio; levels as "good" / "warn" / "bad" /
	// "none"; ages in seconds. now: the same steady clock as feed() [ms]
	QVariantMap health(double nowMs) const;
	quint64 badChecksums() const { return _badCrc; }
	QList<Mode> modes() const;                        // the shown PX4's, in its order (mode_index)
	// only in the sim, PX4's mode list as the PX4 bridge asked for it on its own MAVLink link
	// (the Dron message's output.available_modes: {system, seq, modes: [{custom_mode, name, selectable, ...}]}; empty:
	// none). PX4 sends AVAILABLE_MODES only when asked and QGC asks only when it connects: an interface opened after QGC
	// never gets QGC's. Used only while QGC's list of the shown PX4 did not come, and only for the
	// PX4 of that system id; a standard mode named as in QGC's list (builtinModeName)
	void setBridgeModes(const QVariantMap &available);
	QString modesSource() const;                      // whose list modes() is: "qgc", "kopru" or "" (none)
	static constexpr double CHUNK_WAIT_MS = 1000;     // a chunked text with no chunk for this long is whole
	// STATUSTEXTs since the last call; with the time [ms], also the chunked ones whose end was not marked
	QList<Text> takeTexts(double nowMs = -1);

	// PX4's fixed name of a mode (px4_custom_mode.h, as QGC shows it); an external mode without a name: "Dış mod <n>"
	static QString builtinModeName(quint32 customMode);

	// the values of QGC's telemetry bar (QGC v5.1.4's default for a multicopter, and Pitch, Roll), from
	// the same PX4 messages and in the same way as QGC (VehicleFactGroup.cc, Vehicle.cc, TrajectoryPoints.cc; the
	// .cpp names the lines), so the interface and QGC side by side show the same numbers. For each of groundSpeed,
	// climbRate, altitude, homeDistance, pitch, roll, flightTime, flightDistance: {has, text} (text as QGC writes
	// it: one decimal, "-0.0" as "0.0"; the flight time "hh:mm:ss"); and armed, everArmed (an arm seen since this
	// PX4 was first heard), armedAtFirstSight (it was armed when first heard: the flight counts from then, as in a
	// QGC opened in flight), homeSeen, positionSeen, altitudeInvalid (PX4 sent NaN: no valid height).
	// pitch and roll also carry their value [deg] (QGC's attitude indicator); nextWaypointDistance
	// {has, text, stale} (QGC's "Next WP distance": NAV_CONTROLLER_OUTPUT.wp_dist, whole metres; stale: none for over
	// 3 s); battery {has, text (percent), voltage, current, chargeState} (QGC's BatteryFactGroup of battery id 0, from
	// BATTERY_STATUS only: percent and current "" when PX4 sent -1, voltage "" without a cell); gps (health::gpsValue, from
	// GPS_RAW_INT) and its {stale}: PX4 stopped sending it (three of its intervals).
	// now: the same steady clock as feed() [ms]
	QVariantMap qgcValues(double nowMs) const;
	static QString qgcNumber(double value, int decimals); // Fact::_variantToString; "" for NaN
	static QString qgcElapsed(double seconds);             // Fact::_variantToString of an elapsed time
	// QGeoCoordinate::distanceTo (Qt 6, the Qt of QGC v5.1.4): great circle, the height not counted [m]
	static double qgcDistance(double lat1, double lon1, double lat2, double lon2);
	static constexpr double QGC_TRAJECTORY_TOLERANCE_M = 2.0; // TrajectoryPoints.h: _distanceTolerance

private:
	struct Chunked { QString text; int severity{6}; double ms{0}; };
	struct Vibration {
		double x{0}, y{0}, z{0};
		std::array<quint32, 3> clipping{};
		std::optional<std::array<quint32, 3>> previous;
	};
	// the boot moments of the clocks heard in one message kind (arrival - time since boot), the newest four
	struct Clocks {
		struct Slot { double offsetMs{0}, lastMs{0}; quint32 newestBootMs{0}; };
		QVector<Slot> known;
		int current{-1};      // the slot of the last time stamp taken (a late one is not)
	};
	// a coordinate as PX4 sends it (degrees * 1e7, height [mm]); QGC compares the whole (QGeoCoordinate ==)
	struct Coordinate {
		qint32 lat{0}, lon{0}, alt{0};
		bool valid{false};
		bool operator==(const Coordinate &o) const { return valid == o.valid && lat == o.lat && lon == o.lon && alt == o.alt; }
	};
	// what QGC keeps of a vehicle for its telemetry bar (QGC's Vehicle and VehicleFactGroup)
	struct QgcBar {
		bool vfrSeen{false}, altitudeSeen{false}, altitudeMessage{false}, attitudeSeen{false}, quaternionSeen{false};
		bool globalPositionSeen{false};
		double groundSpeed{0}, climbRate{0}, altitude{0}, roll{0}, pitch{0}; // [m/s], [m], [deg]
		// NAV_CONTROLLER_OUTPUT (QGC: VehicleFactGroup's distanceToNextWP) and battery id 0 (BatteryFactGroup)
		bool navSeen{false}, batterySeen{false};
		double wpDist{0}, navMs{0};     // [m]; when it came [ms]
		double batteryPercent{0}, batteryVoltage{0}, batteryCurrent{0}; // [%], [V], [A]; NaN = not known
		int chargeState{0};             // MAV_BATTERY_CHARGE_STATE
		Coordinate position, home, lastPoint;
		bool everArmed{false}, armedAtFirstSight{false};
		double armMs{0}, disarmMs{0};   // the last arm and the disarm after it (0 = still armed)
		double flightDistance{0};       // [m]
	};
	// a message that says the battery's percentage
	struct BatterySource {
		int percent{-1};
		double ms{0};
		health::IntervalTracker rate;
		void onMessage(int remaining, double nowMs)
		{
			percent = remaining;
			ms = nowMs;
			rate.onMessage(nowMs / 1000.0);
		}
		// old at nowMs, or before moreS from then
		bool staleAfter(double nowMs, double moreS) const
		{
			return health::isStale((nowMs - ms) / 1000.0 + moreS, rate.nominal(1.0), health::BATTERY_STALE_MIN_S,
					       health::BATTERY_STALE_MAX_S);
		}
	};
	// everything shown of one PX4: another PX4 shown = all of it anew (no value of two vehicles mixed)
	struct Values {
		double lastHeartbeatMs{0};
		quint32 customMode{0};
		bool armed{false}, attitudeSeen{false};
		int batteryState{-1};
		BatterySource batteryStatus, sysStatus;
		bool batteryFromStatus{false};  // which of the two is shown
		double altitude{0}, groundSpeed{0}, roll{0}, pitch{0}, yaw{0};
		std::optional<health::GpsFix> gps; // GPS_RAW_INT, and when it came
		double gpsMs{0};
		health::IntervalTracker gpsRate;
		quint64 attitudeCount{0};      // the 3D attitude view: ATTITUDE of the autopilot, and when they came
		double attitudeMs{0};
		health::IntervalTracker attitudeArrivals{ATTITUDE_RATE_INTERVALS, std::numeric_limits<double>::quiet_NaN(), {}};
		QHash<int, Chunked> chunks;    // STATUSTEXT id -> text so far (long texts come in chunks), when the last came
		std::optional<Vibration> vibration;
		std::optional<health::EkfFields> ekf;
		double vibrationMs{0}, ekfMs{0}, clipWarningMs{0};
		health::IntervalTracker vibrationRate, ekfRate;
		int landedState{0};            // EXTENDED_SYS_STATE: 0 unknown, 1 on ground, 2 in air, 3 takeoff, 4 landing
		Clocks attitudeClocks, positionClocks;
		QList<double> clockReturns;    // when the time went back to a clock left before (the newest DUPLICATE_RETURNS)
		QgcBar qgc;
	};
	struct Vehicle { int order{0}; double firstMs{0}, lastMs{0}; };
	struct ModeList {
		QHash<quint32, Mode> modes;    // by custom_mode
		QHash<quint32, int> index;     // custom_mode -> mode_index
		int count{0};                  // number_modes of the list being read
	};

	void frame(quint32 msgId, int sysId, int compId, int seq, const uchar *frame, int headerLen, int len, double nowMs);
	void message(quint32 msgId, int sysId, int compId, const uchar *payload, int len, double nowMs);
	void heartbeat(int sysId, const uchar *payload, double nowMs);
	void clockAt(Clocks &clocks, quint32 bootMs, double nowMs);
	void qgcCoordinate(const Coordinate &c);
	void qgcAttitude(float roll, float pitch);
	void qgcBattery(const uchar *full);
	const BatterySource &batterySource() const { return _v.batteryFromStatus ? _v.batteryStatus : _v.sysStatus; }

	int _sysId{0};
	bool _simMode{false};
	Values _v;
	QHash<int, Vehicle> _vehicles;     // every PX4 heard (system id): its place in the order heard, first and last heartbeat
	QHash<int, ModeList> _modeLists;   // every PX4's own (system id): PX4 sends it only on request
	int _bridgeSysId{0};               // the system id of the PX4 bridge's list (setBridgeModes), 0 = none
	QList<Mode> _bridgeModes;          // in PX4's order
	bool qgcListed() const { return !_modeLists.value(_sysId).modes.isEmpty(); }
	bool bridgeListed() const { return _simMode && _bridgeSysId != 0 && _bridgeSysId == _sysId && !_bridgeModes.isEmpty(); }

	// the link's, not a vehicle's: kept when another PX4 is shown
	quint64 _frames{0}, _badCrc{0};
	QList<Text> _texts;
	// spec 11: every whole frame counts for the link quality BEFORE the decoder's own id filter (an id it does not know
	// is still a received packet: QGC checked its CRC when it forwarded it); per sender (system, component)
	health::LinkQuality _link;
	health::QgcLoss _qgc;
	quint64 _allFrames{0};
	double _lastFrameMs{0};
	struct Radio { int rssi{255}, remrssi{255}, noise{255}, remnoise{255}, txbuf{0}, rxErrors{0}, fixed{0}; };
	std::optional<Radio> _radioStatus; // the SiK radio's (system 51), not PX4's
	int _radioErrors{0};
	double _radioMs{0};
	health::IntervalTracker _radioRate;
};
