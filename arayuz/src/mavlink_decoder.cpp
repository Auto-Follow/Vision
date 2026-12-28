#include "mavlink_decoder.h"

#include <QRegularExpression>
#include <QTime>
#include <QtNumeric>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <numeric>

namespace
{
// message ids and CRC_EXTRA (MAVLink common.xml as built in PX4 v1.17: mavlink_msg_*.h)
constexpr quint32 HEARTBEAT = 0, SYS_STATUS = 1, ATTITUDE = 30, GLOBAL_POSITION_INT = 33, RADIO_STATUS = 109,
		  BATTERY_STATUS = 147, ESTIMATOR_STATUS = 230, VIBRATION = 241, EXTENDED_SYS_STATE = 245, STATUSTEXT = 253, AVAILABLE_MODES = 435;
// QGC's telemetry bar
constexpr quint32 GPS_RAW_INT = 24, ATTITUDE_QUATERNION = 31, VFR_HUD = 74, ALTITUDE = 141, HOME_POSITION = 242;
// QGC's "Next WP distance"
constexpr quint32 NAV_CONTROLLER_OUTPUT = 62;

int crcExtra(quint32 msgId)
{
	switch (msgId) {
	case HEARTBEAT: return 50;
	case SYS_STATUS: return 124;
	case ATTITUDE: return 39;
	case GLOBAL_POSITION_INT: return 104;
	case RADIO_STATUS: return 185;
	case BATTERY_STATUS: return 154;
	case ESTIMATOR_STATUS: return 163;
	case VIBRATION: return 90;
	case EXTENDED_SYS_STATE: return 130;
	case STATUSTEXT: return 83;
	case AVAILABLE_MODES: return 134;
	case GPS_RAW_INT: return 24;
	case ATTITUDE_QUATERNION: return 246;
	case VFR_HUD: return 20;
	case ALTITUDE: return 47;
	case HOME_POSITION: return 104;
	case NAV_CONTROLLER_OUTPUT: return 183;
	default: return -1;
	}
}

void crcAccumulate(quint16 &crc, uchar b)
{
	uchar t = b ^ uchar(crc & 0xff);
	t ^= uchar(t << 4);
	crc = quint16((crc >> 8) ^ (quint16(t) << 8) ^ (quint16(t) << 3) ^ (t >> 4));
}

bool checksumOk(const uchar *frame, int headerLen, int len, quint32 msgId)
{
	quint16 crc = 0xffff;

	for (int k = 1; k < headerLen + len; k++) { crcAccumulate(crc, frame[k]); }

	crcAccumulate(crc, uchar(crcExtra(msgId)));
	return crc == (frame[headerLen + len] | (frame[headerLen + len + 1] << 8));
}

template<typename T> T readLe(const uchar *p, int place)
{
	T value;
	std::memcpy(&value, p + place, sizeof(T)); // MAVLink is little-endian, like this computer
	return value;
}

QString fixedText(const uchar *p, int place, int size)
{
	const char *s = reinterpret_cast<const char *>(p + place);
	return QString::fromUtf8(s, int(strnlen(s, size_t(size))));
}

constexpr int MAV_AUTOPILOT_PX4 = 12, MAV_TYPE_GCS = 6, MAV_COMP_ID_AUTOPILOT1 = 1;
constexpr quint32 MAV_MODE_PROPERTY_NOT_USER_SELECTABLE = 2;
constexpr int CLOCK_SLOTS = 4; // clocks kept per message kind (more PX4 than two, restarts)

// Adapted from QGroundControl v5.1.4, src/Utilities/Math/QGCMath.cc (QGC::limitAngleToPMPIf),
// https://github.com/mavlink/qgroundcontrol. Licence: Apache-2.0 (QGC is offered under Apache-2.0 or GPL-3.0).
// Changed: explicit casts and this project's code style; the same arithmetic, so the values are QGC's.
float limitAngleToPMPIf(double angle)
{
	if (angle > -20 * M_PI && angle < 20 * M_PI) {
		while (angle > double(float(M_PI) + FLT_EPSILON)) { angle -= double(2.0f * float(M_PI)); }

		while (angle <= -double(float(M_PI) + FLT_EPSILON)) { angle += double(2.0f * float(M_PI)); }
	} else {
		angle = double(fmodf(float(angle), float(M_PI)));
	}

	return float(angle);
}
}

// Adapted from the MAVLink C library, mavlink_conversions.h (mavlink_quaternion_to_euler; authors James Goppert and
// Thomas Gubler), as generated for PX4 v1.17 and QGC v5.1.4. Licence: MIT (generated MAVLink code).
// Changed: quaternion to matrix to angles in one function. The matrix stays in float, so the values are QGC's;
// the sine is kept within -1 ... 1 (QGC shows no number there).
void MavlinkDecoder::quaternionToEuler(const float q[4], float &roll, float &pitch, float &yaw)
{
	const double a = q[0], b = q[1], c = q[2], d = q[3];
	const double aSq = a * a, bSq = b * b, cSq = c * c, dSq = d * d;
	float dcm[3][3];
	dcm[0][0] = float(aSq + bSq - cSq - dSq);
	dcm[0][1] = float(2 * (b * c - a * d));
	dcm[0][2] = float(2 * (a * c + b * d));
	dcm[1][0] = float(2 * (b * c + a * d));
	dcm[1][1] = float(aSq - bSq + cSq - dSq);
	dcm[1][2] = float(2 * (c * d - a * b));
	dcm[2][0] = float(2 * (b * d - a * c));
	dcm[2][1] = float(2 * (a * b + c * d));
	dcm[2][2] = float(aSq - bSq - cSq + dSq);
	const float theta = asinf(std::max(-1.0f, std::min(1.0f, -dcm[2][0]))); // the rounding may pass 1
	float phi, psi;

	if (fabsf(theta - float(M_PI_2)) < 1.0e-3f) {
		phi = 0.0f;
		psi = atan2f(dcm[1][2] - dcm[0][1], dcm[0][2] + dcm[1][1]) + phi;
	} else if (fabsf(theta + float(M_PI_2)) < 1.0e-3f) {
		phi = 0.0f;
		psi = atan2f(dcm[1][2] - dcm[0][1], dcm[0][2] + dcm[1][1] - phi);
	} else {
		phi = atan2f(dcm[2][1], dcm[2][2]);
		psi = atan2f(dcm[1][0], dcm[0][0]);
	}

	roll = phi;
	pitch = theta;
	yaw = psi;
}

void MavlinkDecoder::feed(const QByteArray &datagram, double nowMs)
{
	// one datagram may hold several frames (QGC forwards them as they come); unknown bytes are skipped
	const auto *p = reinterpret_cast<const uchar *>(datagram.constData());
	const int n = datagram.size();
	int i = 0;

	while (i < n) {
		if (p[i] == 0xFD && i + 12 <= n) { // MAVLink 2: 10 header bytes, payload, 2 checksum bytes, 13 if signed
			const int len = p[i + 1];
			const bool isSigned = p[i + 2] & 0x01;
			const int total = 10 + len + 2 + (isSigned ? 13 : 0);

			if (i + total > n) { return; }

			const quint32 msgId = p[i + 7] | (p[i + 8] << 8) | (quint32(p[i + 9]) << 16);
			frame(msgId, p[i + 5], p[i + 6], p[i + 4], p + i, 10, len, nowMs);
			i += total;
		} else if (p[i] == 0xFE && i + 8 <= n) { // MAVLink 1: 6 header bytes
			const int len = p[i + 1];
			const int total = 6 + len + 2;

			if (i + total > n) { return; }

			const quint32 msgId = p[i + 5];
			frame(msgId, p[i + 3], p[i + 4], p[i + 2], p + i, 6, len, nowMs);
			i += total;
		} else {
			i++;
		}
	}
}

// One whole frame: the link quality counts it first (spec 11: an id the table does not know is still a received packet;
// a known id must pass its checksum), then the messages the interface reads are decoded.
void MavlinkDecoder::frame(quint32 msgId, int sysId, int compId, int seq, const uchar *frame, int headerLen, int len, double nowMs)
{
	const bool known = crcExtra(msgId) >= 0;
	const bool good = !known || checksumOk(frame, headerLen, len, msgId);

	if (!good) {
		_badCrc++;
		return;
	}

	_link.onPacket(sysId, compId, seq, nowMs / 1000.0);
	// QGC counts each of its links apart; what it counted over two links' mix before they were seen is dropped
	_qgc.onPacket(sysId, compId, seq, _link.qgcKeyOfLast(sysId, compId));
	_qgc.forgive(_link.takeForgiven());
	_allFrames++;
	_lastFrameMs = nowMs;

	if (known) { message(msgId, sysId, compId, frame + headerLen, len, nowMs); }
}

void MavlinkDecoder::message(quint32 msgId, int sysId, int compId, const uchar *payload, int len, double nowMs)
{
	uchar full[64] = {}; // MAVLink 2 may cut trailing zero bytes: they stay zero here
	std::memcpy(full, payload, size_t(std::min(len, int(sizeof(full)))));
	_frames++;

	// only the shown PX4's own messages count once a heartbeat was seen (not QGC's, not a camera's, not another PX4's)
	const bool fromAutopilot = _sysId == 0 || sysId == _sysId;
	// the clocks of the shown PX4's autopilot (another component may have a clock of its own)
	const bool clockOfShown = _sysId != 0 && sysId == _sysId && compId == MAV_COMP_ID_AUTOPILOT1;

	switch (msgId) {
	case HEARTBEAT: {
		const uchar kind = full[4], autopilot = full[5];

		if (autopilot != MAV_AUTOPILOT_PX4 || kind == MAV_TYPE_GCS || compId != MAV_COMP_ID_AUTOPILOT1) { break; }

		heartbeat(sysId, full, nowMs);
		break;
	}

	case SYS_STATUS:
		if (fromAutopilot) {
			_v.sysStatus.onMessage(qint8(full[30]), nowMs); // battery_remaining [%], -1 = not known

			// BATTERY_STATUS stopped (or says no percent): this one's from now on, before the other counts as old
			if (_v.sysStatus.percent >= 0 && (_v.batteryStatus.percent < 0
							  || _v.batteryStatus.staleAfter(nowMs, _v.sysStatus.rate.nominal(1.0)))) {
				_v.batteryFromStatus = false;
			}
		}

		break;

	case BATTERY_STATUS: // battery_remaining int8 at 35; charge_state (extension) at 40: PX4's own warning level
		if (fromAutopilot && full[32] == 0) { // QGC's battery 0 (BatteryFactGroupListModel.cc:108-111)
			_v.batteryState = full[40];
			_v.batteryStatus.onMessage(qint8(full[35]), nowMs);

			if (_v.batteryStatus.percent >= 0 || _v.sysStatus.percent < 0) { _v.batteryFromStatus = true; }

			qgcBattery(full);
		}

		break;

	case NAV_CONTROLLER_OUTPUT: // QGC (VehicleFactGroup.cc:195-206): wp_dist uint16 at 24
		if (fromAutopilot) {
			_v.qgc.wpDist = readLe<quint16>(full, 24);
			_v.qgc.navSeen = true;
			_v.qgc.navMs = nowMs;
		}

		break;

	case ATTITUDE:
		if (fromAutopilot) {
			_v.roll = readLe<float>(full, 4);
			_v.pitch = readLe<float>(full, 8);
			_v.yaw = readLe<float>(full, 12);
			_v.attitudeSeen = true;

			if (compId == MAV_COMP_ID_AUTOPILOT1) {
				_v.attitudeCount++;
				_v.attitudeMs = nowMs;
				_v.attitudeArrivals.onMessage(nowMs / 1000.0);
			}

			// QGC: only the autopilot's, and not once ATTITUDE_QUATERNION came (VehicleFactGroup.cc:129-145)
			if (compId == MAV_COMP_ID_AUTOPILOT1 && !_v.qgc.quaternionSeen) { qgcAttitude(_v.roll, _v.pitch); }
		}

		if (clockOfShown) { clockAt(_v.attitudeClocks, readLe<quint32>(full, 0), nowMs); } // time_boot_ms

		break;

	case GLOBAL_POSITION_INT:
		if (fromAutopilot) {
			_v.altitude = readLe<qint32>(full, 16) / 1000.0; // relative_alt [mm]
			_v.groundSpeed = std::hypot(readLe<qint16>(full, 20), readLe<qint16>(full, 22)) / 100.0; // vx, vy [cm/s]
		}

		// QGC (Vehicle.cc:855-882): the autopilot's; its height only until an ALTITUDE came; lat/lon 0/0 is no position
		if (fromAutopilot && compId == MAV_COMP_ID_AUTOPILOT1) {
			QgcBar &q = _v.qgc;

			if (!q.altitudeMessage) {
				q.altitude = readLe<qint32>(full, 16) / 1000.0;
				q.altitudeSeen = true;
			}

			const qint32 lat = readLe<qint32>(full, 4), lon = readLe<qint32>(full, 8);

			if (lat != 0 || lon != 0) {
				q.globalPositionSeen = true;
				qgcCoordinate(Coordinate{lat, lon, readLe<qint32>(full, 12), true});
			}
		}

		if (clockOfShown) { clockAt(_v.positionClocks, readLe<quint32>(full, 0), nowMs); } // time_boot_ms

		break;

	case RADIO_STATUS: { // rxerrors u16, fixed u16, rssi, remrssi, txbuf, noise, remnoise u8; 255 = not known
		_radioErrors = readLe<quint16>(full, 0);
		Radio r;
		r.rxErrors = readLe<quint16>(full, 0);
		r.fixed = readLe<quint16>(full, 2);
		r.rssi = full[4];
		r.remrssi = full[5];
		r.txbuf = full[6];
		r.noise = full[7];
		r.remnoise = full[8];
		_radioStatus = r;
		_radioMs = nowMs;
		_radioRate.onMessage(nowMs / 1000.0);
		break;
	}

	case VIBRATION: { // time_usec, vibration_x/y/z (PX4: coning, gyro, accel), clipping_0/1/2
		if (!fromAutopilot) { break; }

		Vibration v;
		v.x = readLe<float>(full, 8);
		v.y = readLe<float>(full, 12);
		v.z = readLe<float>(full, 16);
		v.clipping = {readLe<quint32>(full, 20), readLe<quint32>(full, 24), readLe<quint32>(full, 28)};

		if (_v.vibration) { v.previous = _v.vibration->clipping; }

		_v.vibration = v;
		_v.vibrationMs = nowMs;
		_v.vibrationRate.onMessage(nowMs / 1000.0);
		break;
	}

	case ESTIMATOR_STATUS: { // time_usec, 6 ratios, 2 accuracies (float), flags u16
		if (!fromAutopilot) { break; }

		health::EkfFields f;
		f.vel = readLe<float>(full, 8);
		f.posHoriz = readLe<float>(full, 12);
		f.posVert = readLe<float>(full, 16);
		f.mag = readLe<float>(full, 20);
		f.hagl = readLe<float>(full, 24);
		f.tas = readLe<float>(full, 28);
		f.posHorizAccuracy = readLe<float>(full, 32);
		f.posVertAccuracy = readLe<float>(full, 36);
		f.flags = readLe<quint16>(full, 40);
		_v.ekf = f;
		_v.ekfMs = nowMs;
		_v.ekfRate.onMessage(nowMs / 1000.0);
		break;
	}

	case GPS_RAW_INT: { // time_usec u64, lat, lon, alt, eph u16 (HDOP * 100), epv, vel, cog, fix_type, satellites
		if (!fromAutopilot || compId != MAV_COMP_ID_AUTOPILOT1) { break; }

		// PX4 without a GPS for 1 s sends fix 0 and "not known" (UINT16_MAX, UINT8_MAX: GPS_RAW_INT.hpp)
		const quint16 eph = readLe<quint16>(full, 20);
		_v.gps = health::GpsFix{full[28], full[29] == UINT8_MAX ? -1 : int(full[29]), eph == 0 || eph == UINT16_MAX ? qQNaN() : eph / 100.0};
		_v.gpsMs = nowMs;
		_v.gpsRate.onMessage(nowMs / 1000.0);

		// QGC (Vehicle.cc:829-852): the position from it only while no GLOBAL_POSITION_INT ever came
		if (full[28] >= health::GPS_FIX_3D && !_v.qgc.globalPositionSeen) {
			qgcCoordinate(Coordinate{readLe<qint32>(full, 8), readLe<qint32>(full, 12), readLe<qint32>(full, 16), true});
		}

		break;
	}

	case ATTITUDE_QUATERNION: { // QGC (VehicleFactGroup.cc:160-188): from the first one on, ATTITUDE is not read
		if (!fromAutopilot || compId != MAV_COMP_ID_AUTOPILOT1) { break; }

		_v.qgc.quaternionSeen = true;
		float q[4] = {readLe<float>(full, 4), readLe<float>(full, 8), readLe<float>(full, 12), readLe<float>(full, 16)};
		const float o[4] = {readLe<float>(full, 32), readLe<float>(full, 36), readLe<float>(full, 40), readLe<float>(full, 44)};

		// a tailsitter's representation offset (PX4 sends 0 0 0 0 otherwise): q * offset (the Hamilton product; Qt's
		// operator* rounds its floats in another order: never a multicopter's case)
		if (std::sqrt(double(o[0]) * o[0] + double(o[1]) * o[1] + double(o[2]) * o[2] + double(o[3]) * o[3]) >= 0.5) {
			const float w = q[0] * o[0] - q[1] * o[1] - q[2] * o[2] - q[3] * o[3];
			const float x = q[0] * o[1] + q[1] * o[0] + q[2] * o[3] - q[3] * o[2];
			const float y = q[0] * o[2] + q[2] * o[0] + q[3] * o[1] - q[1] * o[3];
			const float z = q[0] * o[3] + q[3] * o[0] + q[1] * o[2] - q[2] * o[1];
			q[0] = w;
			q[1] = x;
			q[2] = y;
			q[3] = z;
		}

		float roll, pitch, yaw;
		quaternionToEuler(q, roll, pitch, yaw);
		qgcAttitude(roll, pitch);
		break;
	}

	case VFR_HUD: // QGC (VehicleFactGroup.cc:208-226): ground speed and climb rate; NaN shown as 0
		if (fromAutopilot) {
			const float ground = readLe<float>(full, 4), climb = readLe<float>(full, 12);
			_v.qgc.groundSpeed = std::isnan(ground) ? 0 : double(ground);
			_v.qgc.climbRate = std::isnan(climb) ? 0 : double(climb);
			_v.qgc.vfrSeen = true;
		}

		break;

	case ALTITUDE: // QGC (VehicleFactGroup.cc:147-158): altitude_relative, and GLOBAL_POSITION_INT's no more
		if (fromAutopilot) {
			_v.qgc.altitudeMessage = true;
			_v.qgc.altitudeSeen = true;
			_v.qgc.altitude = double(readLe<float>(full, 20));
		}

		break;

	case HOME_POSITION: // QGC (Vehicle.cc:1193-1207)
		if (fromAutopilot && compId == MAV_COMP_ID_AUTOPILOT1) {
			_v.qgc.home = Coordinate{readLe<qint32>(full, 0), readLe<qint32>(full, 4), readLe<qint32>(full, 8), true};
		}

		break;

	case EXTENDED_SYS_STATE:
		if (fromAutopilot) { _v.landedState = full[1]; }

		break;

	case STATUSTEXT: {
		if (!fromAutopilot) { break; }

		const int severity = full[0];
		const QString part = fixedText(full, 1, 50);

		// PX4's own clipping warning (VehicleIMU.cpp: "Accel N clipping, not safe to fly!"): the clipping turns red
		if (part.contains(QLatin1String("clipping, not safe to fly"))) { _v.clipWarningMs = nowMs; }
		const int id = readLe<quint16>(full, 51);

		if (id == 0) {
			_texts << Text{severity, part};
		} else { // a long text in chunks of 50: the last chunk is the shorter one
			Chunked &c = _v.chunks[id];
			c.text += part;
			c.severity = severity;
			c.ms = nowMs;

			if (part.size() < 50) { _texts << Text{severity, _v.chunks.take(id).text}; }
		}

		_texts = _texts.mid(std::max(0, int(_texts.size()) - 100)); // nobody took them: keep the newest only
		break;
	}

	case AVAILABLE_MODES: {
		if (compId != MAV_COMP_ID_AUTOPILOT1) { break; }

		// every PX4's own list, also of one not shown now: PX4 sends it only on request (QGC asks when it first
		// hears a PX4 and when AVAILABLE_MODES_MONITOR's seq changes), and that PX4 may be shown later. A pause of a PX4
		// keeps its list. A list of another length is a new list (a shorter one must not keep the modes
		// it no longer has), and so is one that starts again from its first mode (the same length, other modes). Like
		// QGC, a PX4 restarted with another build shows the old names until a new list comes.
		ModeList &list = _modeLists[sysId];

		if ((list.count != 0 && full[8] != list.count) || full[9] == 1) {
			list.modes.clear();
			list.index.clear();
		}

		list.count = full[8];
		Mode mode;
		mode.customMode = readLe<quint32>(full, 0);
		const quint32 properties = readLe<quint32>(full, 4);
		const QString name = fixedText(full, 11, 35);
		mode.selectable = !(properties & MAV_MODE_PROPERTY_NOT_USER_SELECTABLE);
		mode.name = name.isEmpty() || name.startsWith('(') ? builtinModeName(mode.customMode) : name;
		list.modes[mode.customMode] = mode;
		list.index[mode.customMode] = full[9];
		break;
	}
	}
}

// A PX4's heartbeat: which PX4 is shown (task group 12). QGC 5.1.4 makes the first vehicle it hears the active
// one; a later one only gets "Connected to Vehicle n" (MultiVehicleManager.cc:129-133). A silent vehicle is not
// removed: after 3.5 s QGC says "Communication lost" and it stays the active one (VehicleLinkManager.cc:100-156,
// _autoDisconnect false); QGC removes a vehicle only when its link closes (a UDP link: never by itself), then the
// first one left becomes active (MultiVehicleManager.cc:200-205). The interface does the same, with one exception for
// the sim, where it has no vehicle list to choose from:
//  - the shown PX4 stays shown while it is silent, whatever another PX4 says (a real drone's radio out of reach and a
//    SITL left open behind it: no value of the SITL's is shown);
//  - only in the sim mode (in real flight the drone's radio out for 3 s would show a SITL first heard
//    meanwhile, "connected"; QGC does not): a PX4 first heard when the shown one had already been silent for 3 s (not
//    connected: PX4 closed in the sim and another instance opened) is shown in its place;
//  - a PX4 heard before the shown one (left by the rule above) is shown again as soon as it talks: QGC's active
//    vehicle was it all the time.
void MavlinkDecoder::heartbeat(int sysId, const uchar *full, double nowMs)
{
	auto found = _vehicles.find(sysId);

	if (found == _vehicles.end()) { found = _vehicles.insert(sysId, Vehicle{int(_vehicles.size()), nowMs, nowMs}); }

	Vehicle &heard = found.value();
	heard.lastMs = nowMs;

	if (_sysId != 0 && sysId != _sysId) {
		const Vehicle shown = _vehicles.value(_sysId);
		const bool earlier = heard.order < shown.order;
		const bool replaces = _simMode && !connected(nowMs) && heard.firstMs >= shown.lastMs + HEARTBEAT_TIMEOUT_MS;

		if (!earlier && !replaces) { return; }

		_v = Values(); // nothing of the old one's stays; its mode list stays its own (_modeLists)
	}

	_sysId = sysId;
	const bool firstSight = _v.lastHeartbeatMs == 0;
	const bool armed = full[6] & 0x80; // MAV_MODE_FLAG_SAFETY_ARMED
	_v.lastHeartbeatMs = nowMs;
	_v.customMode = readLe<quint32>(full, 0);

	// QGC's Vehicle::_updateArmed (Vehicle.cc:1209-1232): an arm starts the flight time and the flight distance
	// from 0 and a new trajectory (_flightTimerStart 1615-1621, TrajectoryPoints::start); a disarm stops both
	if (armed && !_v.armed) {
		QgcBar &q = _v.qgc;
		q.armedAtFirstSight = firstSight;
		q.everArmed = true;
		q.armMs = nowMs;
		q.disarmMs = 0;
		q.flightDistance = 0;
		q.lastPoint = Coordinate();
	} else if (!armed && _v.armed) {
		_v.qgc.disarmMs = nowMs;
	}

	_v.armed = armed;
}

// QGC's Vehicle::coordinateChanged, sent only for a new coordinate (Vehicle.cc:876-880); while armed QGC's
// TrajectoryPoints::_vehicleCoordinateChanged (TrajectoryPoints.cc:11-41) adds a step to the flight distance only when
// it is longer than 2 m from the last point counted, and only then moves that point
void MavlinkDecoder::qgcCoordinate(const Coordinate &c)
{
	QgcBar &q = _v.qgc;

	if (c == q.position) { return; }

	q.position = c;

	if (!_v.armed) { return; }

	if (!q.lastPoint.valid) {
		q.lastPoint = c;
		return;
	}

	const double step = qgcDistance(q.lastPoint.lat / 1e7, q.lastPoint.lon / 1e7, c.lat / 1e7, c.lon / 1e7);

	if (step > QGC_TRAJECTORY_TOLERANCE_M) {
		q.flightDistance += step;
		q.lastPoint = c;
	}
}

// QGC's VehicleFactGroup::_handleAttitudeWorker (VehicleFactGroup.cc:108-127)
void MavlinkDecoder::qgcAttitude(float roll, float pitch)
{
	_v.qgc.roll = double(limitAngleToPMPIf(roll)) * (180.0 / M_PI); // qRadiansToDegrees
	_v.qgc.pitch = double(limitAngleToPMPIf(pitch)) * (180.0 / M_PI);
	_v.qgc.attitudeSeen = true;
}

// QGC's BatteryFactGroup::_handleBatteryStatus (BatteryFactGroupListModel.cc:103-143): the cells added up to
// the first UINT16_MAX, then the extension's up to the first 0; -1 = not known
void MavlinkDecoder::qgcBattery(const uchar *full)
{
	double voltage = qQNaN();

	for (int i = 0; i < 10; i++) {
		const quint16 cell = readLe<quint16>(full, 10 + 2 * i);

		if (cell == UINT16_MAX) { break; }

		voltage = (i == 0 ? 0.0 : voltage) + cell / 1000.0;
	}

	for (int i = 0; i < 4; i++) {
		const quint16 cell = readLe<quint16>(full, 41 + 2 * i);

		if (cell == 0) { break; }

		voltage += cell / 1000.0; // NaN stays NaN, as in QGC
	}

	const qint16 current = readLe<qint16>(full, 30);
	const qint8 remaining = qint8(full[35]);
	_v.qgc.batteryVoltage = voltage;
	_v.qgc.batteryCurrent = current == -1 ? qQNaN() : current / 100.0;
	_v.qgc.batteryPercent = remaining == -1 ? qQNaN() : double(remaining);
	_v.qgc.chargeState = full[40];
	_v.qgc.batterySeen = true;
}

double MavlinkDecoder::qgcDistance(double lat1, double lon1, double lat2, double lon2)
{
	// Qt 6's QGeoCoordinate::distanceTo (qgeocoordinate.cpp): haversine on a sphere of the earth's mean radius
	constexpr double EARTH_MEAN_RADIUS_KM = 6371.0072;
	const double toRad = M_PI / 180.0;
	const double dlat = (lat2 - lat1) * toRad, dlon = (lon2 - lon1) * toRad;
	double hLat = std::sin(dlat / 2.0), hLon = std::sin(dlon / 2.0);
	hLat *= hLat;
	hLon *= hLon;
	const double y = hLat + std::cos(lat1 * toRad) * std::cos(lat2 * toRad) * hLon;
	const double x = 2 * std::asin(std::sqrt(y));
	return x * EARTH_MEAN_RADIUS_KM * 1000;
}

QString MavlinkDecoder::qgcNumber(double value, int decimals)
{
	if (std::isnan(value)) { return QString(); }

	QString text = QStringLiteral("%1").arg(value, 0, 'f', decimals);
	static const QRegularExpression negativeZero(QStringLiteral("^-0\\.0+$")); // Fact.cc:375-381

	if (negativeZero.match(text).hasMatch() || text == QLatin1String("-0")) { text = text.mid(1); }

	return text;
}

QString MavlinkDecoder::qgcElapsed(double seconds)
{
	return QTime(0, 0, 0, 0).addSecs(int(seconds)).toString(QStringLiteral("hh:mm:ss")); // Fact.cc:409-419
}

double MavlinkDecoder::attitudeRate(double nowMs) const
{
	if (_v.attitudeMs <= 0 || nowMs - _v.attitudeMs > ATTITUDE_RATE_GONE_MS) { return 0; }

	const auto &intervals = _v.attitudeArrivals.intervals;
	const double sum = std::accumulate(intervals.begin(), intervals.end(), 0.0);
	return intervals.isEmpty() || sum <= 0 ? 0 : intervals.size() / sum;
}

QVariantMap MavlinkDecoder::qgcValues(double nowMs) const
{
	const QgcBar &q = _v.qgc;
	const auto value = [](bool has, const QString &text) { return QVariantMap{{"has", has}, {"text", has ? text : QString()}}; };
	// the attitude indicator's number as well [deg]
	const auto angle = [&value](bool has, const QString &text, double deg) {
		QVariantMap m = value(has, text);
		m["value"] = has ? deg : 0.0;
		return m;
	};
	const bool altitudeValid = q.altitudeSeen && !std::isnan(q.altitude);
	const bool both = q.position.valid && q.home.valid;
	// Vehicle.cc:1628-1631: every second the time since the arm, whole seconds; a disarm stops it (1623-1626)
	const double flightS = q.everArmed ? ((q.disarmMs > 0 ? q.disarmMs : nowMs) - q.armMs) / 1000.0 : 0;
	QVariantMap m;
	m["groundSpeed"] = value(q.vfrSeen, qgcNumber(q.groundSpeed, 1));
	m["climbRate"] = value(q.vfrSeen, qgcNumber(q.climbRate, 1));
	m["altitude"] = value(altitudeValid, qgcNumber(q.altitude, 1));
	m["homeDistance"] = value(both, both ? qgcNumber(qgcDistance(q.position.lat / 1e7, q.position.lon / 1e7, q.home.lat / 1e7,
							       q.home.lon / 1e7), 1) : QString());
	m["pitch"] = angle(q.attitudeSeen, qgcNumber(q.pitch, 1), q.pitch);
	m["roll"] = angle(q.attitudeSeen, qgcNumber(q.roll, 1), q.roll);
	m["flightTime"] = value(q.everArmed, qgcElapsed(std::max(0.0, flightS)));
	m["flightDistance"] = value(q.everArmed, qgcNumber(q.flightDistance, 1));
	// VehicleFact.json:152-157: no decimals; PX4 sends it only while the topic changes (NAV_CONTROLLER_OUTPUT.hpp)
	QVariantMap next = value(q.navSeen, qgcNumber(q.wpDist, 0));
	next["stale"] = q.navSeen && nowMs - q.navMs > 3000;
	m["nextWaypointDistance"] = next;
	// BatteryFact.json: percent no decimals, voltage and current two
	QVariantMap battery = value(q.batterySeen, qgcNumber(q.batteryPercent, 0));
	battery["voltage"] = q.batterySeen ? qgcNumber(q.batteryVoltage, 2) : QString();
	battery["current"] = q.batterySeen ? qgcNumber(q.batteryCurrent, 2) : QString();
	battery["chargeState"] = q.batterySeen ? q.chargeState : 0;
	m["battery"] = battery;
	QVariantMap gps = _v.gps ? health::gpsValue(*_v.gps) : QVariantMap{{"has", false}};
	gps["stale"] = _v.gps && health::isStale((nowMs - _v.gpsMs) / 1000.0, _v.gpsRate.nominal(1.0), health::GPS_STALE_MIN_S,
			health::GPS_STALE_MAX_S);
	m["gps"] = gps;
	m["armed"] = _v.armed;
	m["everArmed"] = q.everArmed;
	m["armedAtFirstSight"] = q.armedAtFirstSight;
	m["homeSeen"] = q.home.valid;
	m["positionSeen"] = q.position.valid;
	m["altitudeInvalid"] = q.altitudeSeen && std::isnan(q.altitude);
	return m;
}

int MavlinkDecoder::otherSysId(double nowMs) const
{
	int other = 0;
	double newest = 0;

	for (auto it = _vehicles.constBegin(); it != _vehicles.constEnd(); ++it) {
		if (it.key() != _sysId && nowMs - it->lastMs < HEARTBEAT_TIMEOUT_MS && it->lastMs > newest) {
			other = it.key();
			newest = it->lastMs;
		}
	}

	return other;
}

// one time stamp (time_boot_ms) of the shown PX4. arrival - time since boot = when it booted, on this clock (plus
// the link's delay, which wanders: within CLOCK_MATCH_MS it is the same clock). The nearest clock seen takes it. The time
// going back to a clock that was left, again and again = two clocks in turn = two PX4: one PX4 has one clock. A restart,
// a paused sim (its clock stops: PX4 SITL runs on the sim's time), losses, repeats and frames out of order never do that.
// nor do one PX4's late frames (every return counted before, also a step forward; tolerance 3 s):
//  - QGC stalls and sends its backlog: in order, so the time never goes back (only a step back counts, not one forward);
//  - a radio beside USB gives out its backlog among USB's fresh frames: up to CLOCK_MATCH_MS late it is the same clock,
//    and a frame not newer than its clock's newest says nothing (a restarted PX4's frames of before, still coming);
//  - a longer backlog given out fast: the steps back count only DUPLICATE_STEP_MS or more apart.
// Not told apart: two PX4 that booted less than CLOCK_MATCH_MS apart.
void MavlinkDecoder::clockAt(Clocks &c, quint32 bootMs, double nowMs)
{
	const double offset = nowMs - double(bootMs);
	int best = -1;

	for (int k = 0; k < c.known.size(); k++) {
		const double distance = std::abs(offset - c.known[k].offsetMs);

		if (distance <= CLOCK_MATCH_MS && (best < 0 || distance < std::abs(offset - c.known[best].offsetMs))) { best = k; }
	}

	if (best >= 0 && bootMs <= c.known[best].newestBootMs) { return; } // late (another link's), or repeated

	const bool back = best >= 0 && best != c.current && bootMs + CLOCK_MATCH_MS < c.known[c.current].newestBootMs;

	if (back && (_v.clockReturns.isEmpty() || nowMs - _v.clockReturns.last() >= DUPLICATE_STEP_MS)) {
		_v.clockReturns << nowMs;

		while (_v.clockReturns.size() > DUPLICATE_RETURNS) { _v.clockReturns.removeFirst(); }
	}

	if (best < 0) { // a clock not seen: PX4 restarted, the sim was paused, or another PX4; the oldest slot makes room
		if (c.known.size() < CLOCK_SLOTS) {
			c.known.append(Clocks::Slot{});
			best = int(c.known.size()) - 1;
		} else {
			best = int(std::min_element(c.known.cbegin(), c.known.cend(), [](const Clocks::Slot & a, const Clocks::Slot & b) {
				return a.lastMs < b.lastMs;
			}) - c.known.cbegin());
		}
	}

	c.known[best] = Clocks::Slot{offset, nowMs, bootMs};
	c.current = best;
}

bool MavlinkDecoder::duplicateSysId(double nowMs) const
{
	return _v.clockReturns.size() >= DUPLICATE_RETURNS && nowMs - _v.clockReturns.first() < DUPLICATE_WINDOW_MS;
}

QString MavlinkDecoder::modeName(quint32 customMode) const
{
	const auto list = _modeLists.constFind(_sysId);

	if (list != _modeLists.constEnd()) {
		const auto found = list->modes.constFind(customMode);

		if (found != list->modes.constEnd()) { return found->name; }
	}

	if (!qgcListed() && bridgeListed()) {
		for (const Mode &m : _bridgeModes) {
			if (m.customMode == customMode) { return m.name; }
		}
	}

	return builtinModeName(customMode);
}

void MavlinkDecoder::setBridgeModes(const QVariantMap &available)
{
	_bridgeSysId = available.value("system").toInt();
	_bridgeModes.clear();

	for (const QVariant &item : available.value("modes").toList()) {
		const QVariantMap m = item.toMap();
		bool ok = false;
		const quint32 customMode = quint32(m.value("custom_mode").toLongLong(&ok));

		if (!ok) { continue; }

		Mode mode;
		mode.customMode = customMode;
		const QString name = m.value("name").toString();
		// the same rule as for AVAILABLE_MODES (a standard mode has no name; "(Mode not available)")
		mode.name = name.isEmpty() || name.startsWith('(') ? builtinModeName(customMode) : name;
		mode.selectable = m.value("selectable", true).toBool();
		_bridgeModes << mode;
	}
}

QString MavlinkDecoder::modesSource() const
{
	return qgcListed() ? QStringLiteral("qgc") : bridgeListed() ? QStringLiteral("kopru") : QString();
}

QList<MavlinkDecoder::Mode> MavlinkDecoder::modes() const
{
	if (!qgcListed() && bridgeListed()) { return _bridgeModes; }

	const ModeList list = _modeLists.value(_sysId);
	QList<Mode> out = list.modes.values();
	std::sort(out.begin(), out.end(), [&list](const Mode & a, const Mode & b) {
		return list.index.value(a.customMode) < list.index.value(b.customMode);
	});
	return out;
}

QList<MavlinkDecoder::Text> MavlinkDecoder::takeTexts(double nowMs)
{
	// a text of exactly 50 or 100 characters has no shorter last chunk (PX4 sends no empty one): MAVLink says it
	// ends when no chunk comes for a while; QGC waits too. 1 s after its last chunk it is whole.
	if (nowMs >= 0) {
		for (auto it = _v.chunks.begin(); it != _v.chunks.end();) {
			if (nowMs - it->ms >= CHUNK_WAIT_MS) {
				_texts << Text{it->severity, it->text};
				it = _v.chunks.erase(it);
			} else {
				++it;
			}
		}
	}

	QList<Text> taken;
	taken.swap(_texts);
	return taken;
}

QString MavlinkDecoder::builtinModeName(quint32 customMode)
{
	const int mainMode = (customMode >> 16) & 0xff, subMode = (customMode >> 24) & 0xff;

	switch (mainMode) {
	case 1: return "Manual";
	case 2: return "Altitude";
	case 5: return "Acro";
	case 6: return "Offboard";
	case 7: return "Stabilized";
	case 10: return "Termination";

	case 3:
		switch (subMode) {
		case 1: return "Orbit";
		case 2: return "Position Slow";
		default: return "Position";
		}

	case 4:
		switch (subMode) {
		case 1: return "Ready";
		case 2: return "Takeoff";
		case 3: return "Hold";
		case 4: return "Mission";
		case 5: return "Return";
		case 6: return "Land";
		case 8: return "Follow Target";
		case 9: return "Precision Land";
		case 10: return "VTOL Takeoff";

		default:
			// external modes (PX4 1.15+) get a name only through AVAILABLE_MODES: no number is tied to a name here
			if (subMode >= 11 && subMode <= 18) { return QStringLiteral("Dış mod %1").arg(subMode - 10); }

			return QStringLiteral("Auto %1").arg(subMode);
		}

	default: return QStringLiteral("Mod %1/%2").arg(mainMode).arg(subMode);
	}
}

QVariantMap MavlinkDecoder::health(double nowMs) const
{
	using namespace health;
	const double now = nowMs / 1000.0;
	auto level = [](Level l) { return levelName(l); };
	auto opt = [](const std::optional<double> &v) { return v ? QVariant(*v) : QVariant(); };
	auto optInt = [](const std::optional<int> &v) { return v ? QVariant(*v) : QVariant(); };
	auto age = [nowMs](double atMs) { return (nowMs - atMs) / 1000.0; };
	QVariantMap out;
	out["t"] = now; // [s] steady clock (CLOCK_MONOTONIC): an end-to-end test lines it up with a relay's log

	// the link: the autopilot's sender (its heartbeat: PX4, component 1); before it, the busiest sender
	{
		int sys = _sysId, comp = MAV_COMP_ID_AUTOPILOT1;
		const Counters *c = _sysId != 0 ? _link.counters(sys, comp, now) : nullptr;
		QVariantMap m;
		const int q = c ? _link.quality(sys, comp, now) : -1;
		m["seen"] = _allFrames > 0;
		m["autopilot"] = c != nullptr;
		m["quality"] = q;
		m["bars"] = bars(q);
		m["cross"] = cross(q);
		m["lost"] = c ? double(c->lost) : 0.0;
		m["received"] = c ? double(c->notLost) : 0.0;
		m["gaps"] = c ? c->lostEvents : 0;
		m["late"] = c ? c->latePackets : 0;
		m["frames"] = double(c ? c->frames : 0);
		m["allFrames"] = double(_allFrames);
		m["lastAgo"] = c && !std::isnan(c->lastValid) ? now - c->lastValid : -1.0;
		m["qgcPercent"] = _qgc.percent();
		m["qgcLost"] = double(_qgc.lost);
		m["qgcReceived"] = double(_qgc.received);
		m["level"] = q < 0 ? "none" : bars(q) >= 3 ? "good" : bars(q) == 2 ? "warn" : "bad";
		// one PX4 over two links at once (USB and a radio): the better one above, each one's here (best first)
		m["links"] = c ? _link.links(sys, comp) : 0;
		QVariantList each;

		if (c) {
			for (int linkQuality : _link.linkQualities(sys, comp, now)) { each << linkQuality; }
		}

		m["linkQualities"] = each;
		out["link"] = m;
	}

	const bool inAir = _v.landedState == 2 || _v.landedState == 3 || _v.landedState == 4 || (_v.landedState == 0 && _v.armed);
	const bool accelError = _v.ekf && (_v.ekf->flags & 2048);
	{
		QVariantMap m;
		m["seen"] = bool(_v.vibration);

		if (_v.vibration) {
			const Vibration &vib = *_v.vibration;
			const VibrationView v = vibrationView(vib.x, vib.y, vib.z, vib.clipping, vib.previous, accelError,
							      _v.clipWarningMs > 0 && nowMs - _v.clipWarningMs < 30000);
			const double nominal = _v.vibrationRate.nominal(10.0);
			m["age"] = age(_v.vibrationMs);
			m["nominal"] = nominal;
			m["stale"] = isStale(age(_v.vibrationMs), nominal);
			m["coning"] = v.coning;
			m["gyro"] = v.gyro;
			m["accel"] = v.accel;
			m["accelLevel"] = level(v.accelLevel);
			QVariantList clip, inc;

			for (size_t i = 0; i < 3; i++) {
				clip << double(v.clipping[i]);
				inc << (v.clippingIncrease[i] ? QVariant(double(*v.clippingIncrease[i])) : QVariant());
			}

			m["clipping"] = clip;
			m["increase"] = inc;
			m["clippingLevel"] = level(v.clippingLevel);
			m["level"] = level(std::max(v.accelLevel, v.clippingLevel));
		}

		out["vibration"] = m;
	}
	{
		QVariantMap m;
		m["seen"] = bool(_v.ekf);
		m["inAir"] = inAir;

		if (_v.ekf) {
			const EkfView e = ekfView(*_v.ekf, inAir);
			const double nominal = _v.ekfRate.nominal(2.0);
			m["age"] = age(_v.ekfMs);
			m["nominal"] = nominal;
			m["stale"] = isStale(age(_v.ekfMs), nominal);
			QVariantList ratios;

			for (const auto &r : e.ratios) { ratios << QVariantMap{{"field", r.field}, {"value", opt(r.value)}, {"level", level(r.level)}}; }

			m["ratios"] = ratios;
			QVariantList flags;

			for (const QString &name : ekfFlagNames()) { flags << QVariantMap{{"name", name}, {"on", e.flagsOn.contains(name)}}; }

			m["flags"] = flags;
			m["problems"] = e.problems;
			m["flagsLevel"] = level(e.flagsLevel);
			m["level"] = level(e.level);
			m["posHorizAccuracy"] = opt(e.posHorizAccuracy);
			m["posVertAccuracy"] = opt(e.posVertAccuracy);
		}

		out["ekf"] = m;
	}
	{
		QVariantMap m;
		m["seen"] = bool(_radioStatus);

		if (_radioStatus) {
			const RadioView r = radioView(_radioStatus->rssi, _radioStatus->remrssi, _radioStatus->noise, _radioStatus->remnoise,
						      _radioStatus->txbuf, _radioStatus->rxErrors, _radioStatus->fixed);
			const double nominal = _radioRate.nominal(1.0);
			m["age"] = age(_radioMs);
			m["nominal"] = nominal;
			m["stale"] = isStale(age(_radioMs), nominal);
			m["localDbm"] = optInt(r.localDbm);
			m["remoteDbm"] = optInt(r.remoteDbm);
			m["localMargin"] = opt(r.localFadeMargin);
			m["remoteMargin"] = opt(r.remoteFadeMargin);
			m["level"] = level(radioLevel(r));
			m["txbuf"] = r.txbuf;
			m["rxErrors"] = r.rxErrors;
			m["fixed"] = r.fixed;
		}

		out["radio"] = m;
	}
	return out;
}
