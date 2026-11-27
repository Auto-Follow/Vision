#include "mavlink_source.h"

#include "camera_source.h" // nowMs

#include <QUdpSocket>

#include <cstring>

namespace
{
// CRC_EXTRA of the messages that are decoded (MAVLink common.xml)
constexpr quint32 HEARTBEAT = 0, SYS_STATUS = 1, GLOBAL_POSITION_INT = 33, RADIO_STATUS = 109;

int crcExtra(quint32 msgId)
{
	switch (msgId) {
	case HEARTBEAT: return 50;
	case SYS_STATUS: return 124;
	case GLOBAL_POSITION_INT: return 104;
	case RADIO_STATUS: return 185;
	default: return -1;
	}
}

void crcAccumulate(quint16 &crc, uchar b)
{
	uchar t = b ^ uchar(crc & 0xff);
	t ^= uchar(t << 4);
	crc = quint16((crc >> 8) ^ (quint16(t) << 8) ^ (quint16(t) << 3) ^ (t >> 4));
}

template<typename T> T readLe(const uchar *p, int place)
{
	T value;
	std::memcpy(&value, p + place, sizeof(T)); // MAVLink is little-endian, like this computer
	return value;
}
}

MavlinkSource::MavlinkSource(int port, QObject *parent) : QObject(parent), _port(port)
{
	_reader.setObjectName("mavlink");
	connect(&_reader, &QThread::started, this, [this] { startReading(); }, Qt::DirectConnection);
	_reader.start();
	_prevMs = nowMs();
	connect(&_timer, &QTimer::timeout, this, &MavlinkSource::refresh);
	_timer.start(200);
}

MavlinkSource::~MavlinkSource()
{
	_reader.quit();
	_reader.wait();
}

// Reader thread: the socket is made here so its events are handled by this thread's loop.
void MavlinkSource::startReading()
{
	_socket = new QUdpSocket();
	const bool isOpen = _socket->bind(QHostAddress::LocalHost, quint16(_port));
	{
		QMutexLocker lock(&_lock);
		_o.portOpen = isOpen;
	}
	QObject::connect(_socket, &QUdpSocket::readyRead, _socket, [this] { read(); }, Qt::DirectConnection);
	QObject::connect(&_reader, &QThread::finished, _socket, &QObject::deleteLater, Qt::DirectConnection);
}

void MavlinkSource::read()
{
	while (_socket->hasPendingDatagrams()) {
		QByteArray buf;
		buf.resize(int(_socket->pendingDatagramSize()));
		_socket->readDatagram(buf.data(), buf.size());
		parse(buf);
	}
}

// One datagram may hold several frames (QGC forwards them as they come).
void MavlinkSource::parse(const QByteArray &buf)
{
	const auto *p = reinterpret_cast<const uchar *>(buf.constData());
	const int n = buf.size();
	int i = 0;

	while (i < n) {
		if (p[i] == 0xFD && i + 10 <= n) { // MAVLink 2
			const int len = p[i + 1];
			const bool isSigned = p[i + 2] & 0x01;
			const int total = 10 + len + 2 + (isSigned ? 13 : 0);

			if (i + total > n) { return; }

			const quint32 msgId = p[i + 7] | (p[i + 8] << 8) | (quint32(p[i + 9]) << 16);
			const int extra = crcExtra(msgId);

			if (extra >= 0) {
				quint16 crc = 0xffff;

				for (int k = 1; k < 10 + len; k++) { crcAccumulate(crc, p[i + k]); }

				crcAccumulate(crc, uchar(extra));

				if (crc == (p[i + 10 + len] | (p[i + 11 + len] << 8))) {
					msg(msgId, p[i + 5], p[i + 6], p + i + 10, len);
				}
			}

			i += total;
		} else if (p[i] == 0xFE && i + 6 <= n) { // MAVLink 1
			const int len = p[i + 1];
			const int total = 6 + len + 2;

			if (i + total > n) { return; }

			const quint32 msgId = p[i + 5];
			const int extra = crcExtra(msgId);

			if (extra >= 0) {
				quint16 crc = 0xffff;

				for (int k = 1; k < 6 + len; k++) { crcAccumulate(crc, p[i + k]); }

				crcAccumulate(crc, uchar(extra));

				if (crc == (p[i + 6 + len] | (p[i + 7 + len] << 8))) {
					msg(msgId, p[i + 3], p[i + 4], p + i + 6, len);
				}
			}

			i += total;
		} else {
			i++;
		}
	}
}

void MavlinkSource::msg(quint32 msgId, int sysId, int compId, const uchar *payload, int len)
{
	uchar full[64] = {}; // MAVLink 2 may cut trailing zero bytes: they stay zero here
	std::memcpy(full, payload, size_t(std::min(len, int(sizeof(full)))));
	QMutexLocker lock(&_lock);
	_o.msgCount++;

	switch (msgId) {
	case HEARTBEAT: {
		const uchar kind = full[4], autopilot = full[5];

		// only the autopilot's own heartbeat (not QGC's, not a camera's): MAV_AUTOPILOT_PX4 = 12, not GCS (6)
		if (autopilot != 12 || kind == 6 || compId != 1) { break; }

		_o.lastHeartbeatMs = nowMs();
		_o.sysId = sysId;
		_o.armed = full[6] & 0x80; // MAV_MODE_FLAG_SAFETY_ARMED
		_o.flightMode = px4ModeName(readLe<quint32>(full, 0));
		break;
	}

	case SYS_STATUS:
		if (sysId == _o.sysId) { _o.battery = qint8(full[30]); }

		break;

	case GLOBAL_POSITION_INT:
		if (sysId == _o.sysId) { _o.altitude = readLe<qint32>(full, 16) / 1000.0; }

		break;

	case RADIO_STATUS: // rssi is at byte 4 (rxerrors u16, fixed u16 first); 255 = not known
		_o.radio = full[4] == 255 ? -1 : int(full[4] * 100 / 254);
		break;
	}
}

QString MavlinkSource::px4ModeName(quint32 customMode)
{
	const int mainMode = (customMode >> 16) & 0xff, subMode = (customMode >> 24) & 0xff;

	switch (mainMode) {
	case 1: return "Manual";
	case 2: return "Altitude";
	case 3: return "Position";
	case 5: return "Acro";
	case 6: return "Offboard";
	case 7: return "Stabilized";

	case 4:
		switch (subMode) {
		case 2: return "Takeoff";
		case 3: return "Hold";
		case 4: return "Mission";
		case 5: return "Return";
		case 6: return "Land";
		case 8: return "Follow Target";
		case 9: return "Precision Land";

		// External modes (PX4 1.15+) are numbered from 11 in the order they register; Kurt's AUTO FOLLOW is
		// the only one in this build. m20 should read the names from AVAILABLE_MODES instead.
		case 11: return "AUTO FOLLOW";

		default: return QStringLiteral("Auto %1").arg(subMode);
		}

	default: return QStringLiteral("Mod %1/%2").arg(mainMode).arg(subMode);
	}
}

// Window thread: copy the summary; nothing here waits for the reader except a short lock.
void MavlinkSource::refresh()
{
	{
		QMutexLocker lock(&_lock);
		_g = _o;
	}
	const double now = nowMs();
	_g.connected = _g.lastHeartbeatMs > 0 && now - _g.lastHeartbeatMs < 3000;
	const double duration = (now - _prevMs) / 1000.0;
	_g.msgRate = duration > 0 ? (_g.msgCount - _prevCount) / duration : 0;
	_prevCount = _g.msgCount;
	_prevMs = now;
	emit changed();
}
