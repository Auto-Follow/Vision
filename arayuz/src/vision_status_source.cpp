#include "vision_status_source.h"

#include "camera_source.h" // nowMs

#include <QUdpSocket>

VisionStatusSource::VisionStatusSource(int port, QObject *parent) : QObject(parent), _port(port), _socket(new QUdpSocket(this))
{
	// ShareAddress: a recorder may listen on the same port at the same time
	_portOpen = _socket->bind(QHostAddress::LocalHost, quint16(port), QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
	connect(_socket, &QUdpSocket::readyRead, this, &VisionStatusSource::read);
	_prevMs = nowMs();
	connect(&_timer, &QTimer::timeout, this, &VisionStatusSource::refresh);
	_timer.setObjectName(QStringLiteral("vision_status")); // named in the speed measurement
	_timer.start(500);
}

void VisionStatusSource::read()
{
	QList<QByteArray> datagrams;

	while (_socket->hasPendingDatagrams()) {
		QByteArray buf;
		buf.resize(int(_socket->pendingDatagramSize()));
		_socket->readDatagram(buf.data(), buf.size());
		datagrams << buf;
	}

	take(datagrams, nowMs());
}

void VisionStatusSource::take(const QList<QByteArray> &datagrams, double nowMs)
{
	VisionStatus newest;

	for (const QByteArray &d : datagrams) {
		VisionStatus s = VisionStatus::parse(d);

		if (!s.valid()) {
			_dropped++;
			continue;
		}

		newest = s;
		_counter++;
	}

	if (!newest.valid()) { return; } // only the newest datagram is shown

	_lastMs = nowMs;
	_status = newest;
	_boxes = _status.boxes();
	_bestConfidence = 0;

	for (int i = 0; i < _boxes.size(); i++) {
		const double confidence = _boxes[i].toList().value(4).toDouble();

		if (i == _status.selected()) {
			_bestConfidence = confidence;
			break;
		}

		_bestConfidence = std::max(_bestConfidence, confidence);
	}

	emit frameChanged();

	if (!_live) { refresh(); }
}

void VisionStatusSource::refresh()
{
	const double now = nowMs();
	const double duration = (now - _prevMs) / 1000.0;
	_frameRate = duration > 0 ? _counter / duration : 0;
	_counter = 0;
	_prevMs = now;
	_live = _lastMs > 0 && now - _lastMs < 1500;
	emit statusChanged();
}
