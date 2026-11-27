#include "mavlink_decoder.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
// message ids and CRC_EXTRA (MAVLink common.xml as built in PX4 v1.17: mavlink_msg_*.h)
constexpr quint32 HEARTBEAT = 0, SYS_STATUS = 1, ATTITUDE = 30, GLOBAL_POSITION_INT = 33, RADIO_STATUS = 109,
		  STATUSTEXT = 253, AVAILABLE_MODES = 435;

int crcExtra(quint32 msgId)
{
	switch (msgId) {
	case HEARTBEAT: return 50;
	case SYS_STATUS: return 124;
	case ATTITUDE: return 39;
	case GLOBAL_POSITION_INT: return 104;
	case RADIO_STATUS: return 185;
	case STATUSTEXT: return 83;
	case AVAILABLE_MODES: return 134;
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

			if (crcExtra(msgId) >= 0) {
				if (checksumOk(p + i, 10, len, msgId)) { message(msgId, p[i + 5], p[i + 6], p + i + 10, len, nowMs); }
				else { _badCrc++; }
			}

			i += total;
		} else if (p[i] == 0xFE && i + 8 <= n) { // MAVLink 1: 6 header bytes
			const int len = p[i + 1];
			const int total = 6 + len + 2;

			if (i + total > n) { return; }

			const quint32 msgId = p[i + 5];

			if (crcExtra(msgId) >= 0) {
				if (checksumOk(p + i, 6, len, msgId)) { message(msgId, p[i + 3], p[i + 4], p + i + 6, len, nowMs); }
				else { _badCrc++; }
			}

			i += total;
		} else {
			i++;
		}
	}
}

void MavlinkDecoder::message(quint32 msgId, int sysId, int compId, const uchar *payload, int len, double nowMs)
{
	uchar full[64] = {}; // MAVLink 2 may cut trailing zero bytes: they stay zero here
	std::memcpy(full, payload, size_t(std::min(len, int(sizeof(full)))));
	_frames++;

	// only the autopilot's own messages count once its heartbeat was seen (not QGC's, not a camera's)
	const bool fromAutopilot = _sysId == 0 || sysId == _sysId;

	switch (msgId) {
	case HEARTBEAT: {
		const uchar kind = full[4], autopilot = full[5];

		if (autopilot != MAV_AUTOPILOT_PX4 || kind == MAV_TYPE_GCS || compId != MAV_COMP_ID_AUTOPILOT1) { break; }

		_lastHeartbeatMs = nowMs;
		_sysId = sysId;
		_armed = full[6] & 0x80; // MAV_MODE_FLAG_SAFETY_ARMED
		_customMode = readLe<quint32>(full, 0);
		break;
	}

	case SYS_STATUS:
		if (fromAutopilot) { _battery = qint8(full[30]); } // battery_remaining [%], -1 = not known

		break;

	case ATTITUDE:
		if (fromAutopilot) {
			_roll = readLe<float>(full, 4);
			_pitch = readLe<float>(full, 8);
			_yaw = readLe<float>(full, 12);
			_attitudeSeen = true;
		}

		break;

	case GLOBAL_POSITION_INT:
		if (fromAutopilot) {
			_altitude = readLe<qint32>(full, 16) / 1000.0; // relative_alt [mm]
			_groundSpeed = std::hypot(readLe<qint16>(full, 20), readLe<qint16>(full, 22)) / 100.0; // vx, vy [cm/s]
		}

		break;

	case RADIO_STATUS: // rxerrors u16, fixed u16, rssi u8 ...; rssi 255 = not known
		_radioErrors = readLe<quint16>(full, 0);
		_radio = full[4] == 255 ? -1 : int(full[4] * 100 / 254);
		break;

	case STATUSTEXT: {
		if (!fromAutopilot) { break; }

		const int severity = full[0];
		const QString part = fixedText(full, 1, 50);
		const int id = readLe<quint16>(full, 51);

		if (id == 0) {
			_texts << Text{severity, part};
		} else { // a long text in chunks of 50: the last chunk is the shorter one
			_chunks[id] += part;

			if (part.size() < 50) { _texts << Text{severity, _chunks.take(id)}; }
		}

		_texts = _texts.mid(std::max(0, int(_texts.size()) - 100)); // nobody took them: keep the newest only
		break;
	}

	case AVAILABLE_MODES: {
		if (!fromAutopilot) { break; }

		Mode mode;
		mode.customMode = readLe<quint32>(full, 0);
		const quint32 properties = readLe<quint32>(full, 4);
		const QString name = fixedText(full, 11, 35);
		mode.selectable = !(properties & MAV_MODE_PROPERTY_NOT_USER_SELECTABLE);
		mode.name = name.isEmpty() || name.startsWith('(') ? builtinModeName(mode.customMode) : name;
		_modes[mode.customMode] = mode;
		_modeIndex[mode.customMode] = full[9];
		break;
	}
	}
}

QString MavlinkDecoder::modeName(quint32 customMode) const
{
	const auto found = _modes.constFind(customMode);
	return found != _modes.constEnd() ? found->name : builtinModeName(customMode);
}

QList<MavlinkDecoder::Mode> MavlinkDecoder::modes() const
{
	QList<Mode> list = _modes.values();
	std::sort(list.begin(), list.end(), [this](const Mode & a, const Mode & b) {
		return _modeIndex.value(a.customMode) < _modeIndex.value(b.customMode);
	});
	return list;
}

QList<MavlinkDecoder::Text> MavlinkDecoder::takeTexts()
{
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
