#include "mavlink_source.h"

#include "camera_source.h" // nowMs

#include <QUdpSocket>
#include <QVariantMap>

MavlinkSource::MavlinkSource(int port, QObject *parent) : QObject(parent), _port(port)
{
	_reader.setObjectName("mavlink");
	connect(&_reader, &QThread::started, this, [this] { startReading(); }, Qt::DirectConnection);
	_reader.start();
	_prevMs = nowMs();
	connect(&_timer, &QTimer::timeout, this, &MavlinkSource::refresh);
	_timer.setObjectName(QStringLiteral("mavlink_refresh")); // named in the speed measurement
	_timer.start(200); // five summaries a second (spec 10)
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

	while (_socket->hasPendingDatagrams()) {
		buf.resize(int(_socket->pendingDatagramSize()));
		_socket->readDatagram(buf.data(), buf.size());
		QMutexLocker lock(&_lock);
		_decoder.feed(buf, nowMs());
	}
}

// Window thread: copy the summary; nothing here waits for the reader except a short lock.
void MavlinkSource::refresh()
{
	QList<MavlinkDecoder::Text> texts;
	{
		QMutexLocker lock(&_lock);
		texts = _decoder.takeTexts();
		_summary = _decoder;
		_portOpen = _readerPortOpen;
	}
	const double now = nowMs();
	_connected = _summary.connected(now);
	_health = _summary.health(now);
	const double duration = (now - _prevMs) / 1000.0;
	_msgRate = duration > 0 ? (_summary.frames() - _prevFrames) / duration : 0;
	_prevFrames = _summary.frames();
	_prevMs = now;
	emit changed();

	for (const auto &t : texts) { emit textArrived(t.severity, t.text); }
}

QVariantList MavlinkSource::modes() const
{
	QVariantList list;

	for (const auto &m : _summary.modes()) {
		list << QVariantMap{{"name", m.name}, {"customMode", m.customMode}, {"selectable", m.selectable}};
	}

	return list;
}

bool MavlinkSource::hasMode(const QString &name) const
{
	for (const auto &m : _summary.modes()) {
		if (m.name == name) { return m.selectable; }
	}

	return false;
}
