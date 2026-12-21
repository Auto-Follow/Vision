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

		_played.add(s); // every one: the video may stop at a frame between two newest ones

		const QString mode = s.object().value("kip").toString();

		if (mode != _mode) {
			const QString before = _mode;
			_mode = mode;
			emit modeChanged(before, mode, s.object().value("son_olay").toString());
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

QVariantMap VisionStatusSource::playedResult(int frame) const
{
	const VisionStatus *s = _played.of(frame);

	if (!s) { return QVariantMap(); }

	const QJsonObject compare = s->object().value("karsilastirma").toObject();
	return {{"pixel", s->directionPixel()}, {"boxes", QVariant(s->boxes())}, {"selected", s->selected()},
		{"compare", part(compare.value("tur").toString() == "canli" ? compare.value("son") : QJsonValue())}};
}

void PlayedResults::add(const VisionStatus &status)
{
	const QString folder = status.object().value("oynatma").toObject().value("klasor").toString();

	if (folder != _folder) { _results.clear(); } // another trial, or no playback any more

	_folder = folder;
	const int frame = status.playedFrame();

	if (frame < 0) { return; } // not a playback, or between a jump and its frame

	for (auto &r : _results) {
		if (r.first == frame) {
			r.second = status;
			return;
		}
	}

	_results.emplace_back(frame, status);

	if (int(_results.size()) > KEEP) { _results.pop_front(); }
}

const VisionStatus *PlayedResults::of(int frame) const
{
	for (const auto &r : _results) {
		if (r.first == frame) { return &r.second; }
	}

	return nullptr;
}

void VisionStatusSource::refresh()
{
	const double now = nowMs();
	const double duration = (now - _prevMs) / 1000.0;
	_frameRate = duration > 0 ? _counter / duration : 0;
	_counter = 0;
	_prevMs = now;
	_live = _lastMs > 0 && now - _lastMs < LIVE_MS;
	_heard = _lastMs > 0 && now - _lastMs < HEARD_MS;

	if (!_live) {
		_played = PlayedResults(); // the next chain's results are its own (another preset, the same trial)
		_mode.clear();             // and its first kip is no change of this one's
	}

	emit statusChanged();
}
