#include "settings_channel.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUdpSocket>

SettingsChannel::SettingsChannel(const QString &address, int timeoutMs, QObject *parent)
	: QObject(parent), _socket(new QUdpSocket(this)), _host(address.section(':', 0, 0)),
	  _port(quint16(address.section(':', 1, 1).toInt())), _timeoutMs(timeoutMs)
{
	_socket->bind(QHostAddress(QHostAddress::LocalHost), 0); // answers come back to this port
	connect(_socket, &QUdpSocket::readyRead, this, &SettingsChannel::read);
	_later.setSingleShot(true);
	connect(&_later, &QTimer::timeout, this, [this] { sendSetting(_laterName, _laterValue); });
}

int SettingsChannel::request(const QVariantMap &fields)
{
	QVariantMap body = fields;
	const int number = _next++;
	body["no"] = number;
	_socket->writeDatagram(QJsonDocument(QJsonObject::fromVariantMap(body)).toJson(QJsonDocument::Compact), _host, _port);
	_sent++;
	_lastSendMs = QDateTime::currentMSecsSinceEpoch();

	auto *timer = new QTimer(this);
	timer->setSingleShot(true);
	static const QStringList slowOnes{"blok", "model", "revert"};
	const bool slow = slowOnes.contains(fields.value("komut").toString());
	connect(timer, &QTimer::timeout, this, [this, number, timer, slow] {
		if (slow && timer->interval() == _timeoutMs && _chainHeard && _chainHeard()) { // it is at work
			timer->start(SLOW_TIMEOUT_MS - _timeoutMs);
			return;
		}

		_pending.remove(number);
		timer->deleteLater();
		_message = QStringLiteral("zincir cevap vermiyor");
		emit waitingChanged();
		emit answered(number, false, _message);
	});
	timer->start(_timeoutMs);
	_pending[number] = timer;
	emit waitingChanged();
	return number;
}

int SettingsChannel::sendSetting(const QString &name, double value)
{
	return request({{"komut", "ayar"}, {"ad", name}, {"deger", value}});
}

void SettingsChannel::setLive(const QString &name, double value)
{
	const qint64 since = QDateTime::currentMSecsSinceEpoch() - _lastSendMs;

	if (since >= MIN_GAP_MS && !_later.isActive()) {
		sendSetting(name, value);
		return;
	}

	// too soon: keep only the newest value and send it when the gap is over
	_laterName = name;
	_laterValue = value;

	if (!_later.isActive()) { _later.start(int(std::max<qint64>(1, MIN_GAP_MS - since))); }
}

int SettingsChannel::commit(const QString &name, double value)
{
	_later.stop();
	return sendSetting(name, value); // the last value always goes
}

void SettingsChannel::read()
{
	while (_socket->hasPendingDatagrams()) {
		QByteArray buf;
		buf.resize(int(_socket->pendingDatagramSize()));
		_socket->readDatagram(buf.data(), buf.size());
		const QJsonObject answer = QJsonDocument::fromJson(buf).object();
		const int number = answer.value("no").toInt(-1);

		if (QTimer *timer = _pending.take(number)) {
			timer->stop();
			timer->deleteLater();
		}

		if (answer.contains("ayarlar")) { _settings = answer.value("ayarlar").toObject().toVariantMap(); }

		_message = answer.value("mesaj").toString();
		emit lastAnswerChanged();
		emit waitingChanged();
		emit answered(number, answer.value("tamam").toBool(), _message);
		emit this->answer(number, answer.toVariantMap());
	}
}

void SettingsChannel::forget()
{
	if (_settings.isEmpty() && _message.isEmpty()) { return; }

	_settings.clear();
	_message.clear();
	emit lastAnswerChanged();
}
