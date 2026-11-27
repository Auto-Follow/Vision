#include "vision_status_source.h"

#include "camera_source.h" // nowMs

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUdpSocket>

VisionStatusSource::VisionStatusSource(int port, QObject *parent) : QObject(parent), _port(port), _socket(new QUdpSocket(this))
{
	// ShareAddress: a recorder may listen on the same port at the same time
	_portOpen = _socket->bind(QHostAddress::LocalHost, quint16(port), QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
	connect(_socket, &QUdpSocket::readyRead, this, &VisionStatusSource::read);
	_prevMs = nowMs();
	connect(&_timer, &QTimer::timeout, this, &VisionStatusSource::refresh);
	_timer.start(500);
}

// A few small datagrams a second (one per frame of the chain, <= 30/s): read on the window thread.
void VisionStatusSource::read()
{
	QByteArray buf;
	QJsonObject last;

	while (_socket->hasPendingDatagrams()) {
		buf.resize(int(_socket->pendingDatagramSize()));
		_socket->readDatagram(buf.data(), buf.size());
		const QJsonDocument doc = QJsonDocument::fromJson(buf);

		if (doc.isObject()) {
			last = doc.object();
			_counter++;
		}
	}

	if (last.isEmpty()) { return; } // only the newest datagram is shown

	_lastMs = nowMs();
	_boxes = last.value("kutular").toArray().toVariantList();
	_selected = last.value("secilen").isDouble() ? last.value("secilen").toInt() : -1;
	_targetSeen = last.value("hedef_var").toBool();
	_mode = last.value("kip").toString();
	_direction = last.value("yon").toArray().toVariantList();
	_blocks = last.value("bloklar").toObject().toVariantMap();
	_error = last.value("hata").toString();
	_ageMs = last.value("yas_ms").toDouble(-1);
	_detectMs = last.value("sureler").toObject().value("algila_ms").toDouble(-1);
	_bestConfidence = 0;

	for (int i = 0; i < _boxes.size(); i++) {
		const QVariantList box = _boxes[i].toList();
		const double confidence = box.value(4).toDouble();

		if (i == _selected) {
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
