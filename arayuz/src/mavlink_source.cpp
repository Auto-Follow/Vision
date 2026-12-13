#include "mavlink_source.h"

#include "camera_source.h" // nowMs

#include <QMetaProperty>
#include <QUdpSocket>
#include <QVariantMap>

#include <cmath>

MavlinkSource::MavlinkSource(int port, QObject *parent) : QObject(parent), _port(port)
{
	_reader.setObjectName("mavlink");
	connect(&_reader, &QThread::started, this, [this] { startReading(); }, Qt::DirectConnection);
	_reader.start();
	_prevMs = nowMs();
	connect(&_timer, &QTimer::timeout, this, &MavlinkSource::tick);
	_timer.setObjectName(QStringLiteral("mavlink_refresh")); // named in the speed measurement
	_timer.start(100); // five summaries and five health summaries a second (spec 10, 14a)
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
	// a datagram dropped here would count as a lost packet in our own link quality (spec 11): a big receive buffer
	_socket->setSocketOption(QAbstractSocket::ReceiveBufferSizeSocketOption, 1 << 20);
	{
		QMutexLocker lock(&_lock);
		_readerPortOpen = isOpen;
	}
	QObject::connect(_socket, &QUdpSocket::readyRead, _socket, [this] { read(); }, Qt::DirectConnection);
	QObject::connect(&_reader, &QThread::finished, _socket, &QObject::deleteLater, Qt::DirectConnection);
}

void MavlinkSource::read()
{
	QByteArray buf;
	bool ask = false;

	while (_socket->hasPendingDatagrams()) {
		buf.resize(int(_socket->pendingDatagramSize()));
		_socket->readDatagram(buf.data(), buf.size());
		QMutexLocker lock(&_lock);
		const quint64 before = _decoder.attitudeCount();
		_decoder.feed(buf, nowMs());

		// a new ATTITUDE: the window takes it at its next event (one request at a time: a busy window gets the newest)
		if (_decoder.attitudeCount() != before && !_attitudePending) {
			_attitudePending = true;
			ask = true;
		}
	}

	if (ask) { QMetaObject::invokeMethod(this, [this] { takeAttitude(); }, Qt::QueuedConnection); }
}

// Window thread: the newest ATTITUDE (roll, pitch, yaw in degrees) for the 3D attitude view.
void MavlinkSource::takeAttitude()
{
	double roll, pitch, yaw;
	quint64 count;
	{
		QMutexLocker lock(&_lock);
		_attitudePending = false;
		roll = _decoder.roll();
		pitch = _decoder.pitch();
		yaw = _decoder.yaw();
		count = _decoder.attitudeCount();
	}

	if (count == _attitudeCount) { return; }

	_attitudeCount = count;
	constexpr double DEG = 180.0 / M_PI;
	_attitude = QVariantMap{{"has", true}, {"roll", roll * DEG}, {"pitch", pitch * DEG}, {"yaw", yaw * DEG}};
	emit attitudeChanged();
}

void MavlinkSource::tick()
{
	// the name tells the speed measurement which of the two ran (it reads the name after the event)
	_healthTurn = !_healthTurn;
	_timer.setObjectName(_healthTurn ? QStringLiteral("mavlink_health") : QStringLiteral("mavlink_refresh"));

	if (_healthTurn) { refreshHealth(); } else { refresh(); }
}

// Window thread: copy the summary; nothing here waits for the reader except a short lock.
void MavlinkSource::refresh()
{
	QList<MavlinkDecoder::Text> texts;
	{
		QMutexLocker lock(&_lock);
		texts = _decoder.takeTexts(nowMs());
		_summary = _decoder;
		_portOpen = _readerPortOpen;
	}
	const double now = nowMs();
	_connected = _summary.connected(now);
	_batteryAge = _summary.batteryMs() > 0 ? (now - _summary.batteryMs()) / 1000.0 : -1;
	_batteryStale = _summary.batteryStale(now);
	_radioAge = _summary.radioMs() > 0 ? (now - _summary.radioMs()) / 1000.0 : -1;
	_otherSysId = _summary.otherSysId(now);
	_duplicateSysId = _summary.duplicateSysId(now);
	_qgc = _summary.qgcValues(now);
	_attitudeRate = _summary.attitudeRate(now);

	if (_duplicateSysId) { _summary.setBridgeModes({}); } // two PX4 with the shown id: whose list it is, nobody knows
	const double duration = (now - _prevMs) / 1000.0;
	_msgRate = duration > 0 ? (_summary.frames() - _prevFrames) / duration : 0;
	_prevFrames = _summary.frames();
	_prevMs = now;
	emit changed();

	for (const auto &t : texts) { emit textArrived(t.severity, t.text); }
}

// Window thread: the health summary from a fresh copy (the telemetry getters keep the copy of refresh()).
void MavlinkSource::refreshHealth()
{
	MavlinkDecoder snapshot;
	{
		QMutexLocker lock(&_lock);
		snapshot = _decoder;
	}
	_health = snapshot.health(nowMs());
	emit healthChanged();
}

void MavlinkSource::setSimMode(bool sim)
{
	{
		QMutexLocker lock(&_lock);
		_decoder.setSimMode(sim);
	}

	if (sim != _simMode) {
		_simMode = sim;
		emit changed();
	}
}

void MavlinkSource::followMode(QObject *window)
{
	_modeWindow = window;
	const QMetaObject *meta = window->metaObject();
	const QMetaProperty mode = meta->property(meta->indexOfProperty("mode"));

	if (mode.hasNotifySignal()) {
		connect(window, mode.notifySignal(), this, metaObject()->method(metaObject()->indexOfSlot("readWindowMode()")));
	}

	readWindowMode();
}

void MavlinkSource::readWindowMode()
{
	if (_modeWindow) { setSimMode(_modeWindow->property("mode").toString() == QLatin1String("sim")); }
}

void MavlinkSource::setBridgeModes(const QVariantMap &available)
{
	if (available == _bridgeModes) { return; }

	_bridgeModes = available;
	QMutexLocker lock(&_lock);
	_decoder.setBridgeModes(available);
}

QVariantList MavlinkSource::modes() const
{
	QVariantList list;

	for (const auto &m : _summary.modes()) {
		list << QVariantMap{{"name", m.name}, {"customMode", m.customMode}, {"selectable", m.selectable}};
	}

	return list;
}

bool MavlinkSource::isFirstExternalMode(const QString &name) const
{
	constexpr quint32 EXTERNAL1 = (11u << 24) | (4u << 16); // px4_custom_mode.h: AUTO, sub mode EXTERNAL1

	for (const auto &m : _summary.modes()) {
		if (m.name == name) { return m.customMode == EXTERNAL1; }
	}

	return false;
}

bool MavlinkSource::hasMode(const QString &name) const
{
	for (const auto &m : _summary.modes()) {
		if (m.name == name) { return m.selectable; }
	}

	return false;
}
