// The Vision chain's settings channel (m12 spec requirement 8; UDP 5611, 127.0.0.1 in the sim): a request is one JSON
// datagram {"komut": "<name>", ..., "no": <n>}, the answer comes back to the sender as {"tamam": bool, "mesaj":
// "<Turkish>", "ayarlar": {...}, "no": <n>}. A slider sends at most 5 requests a second while it is dragged and the last
// value surely when it is let go; the value shown is the one in the chain's answer. 15 s without an answer (a block, a
// model: 45 s): "zincir cevap vermiyor"; an answer that comes later still is given. Assumption H15 (update when m05 is written).
#pragma once

#include <QHostAddress>
#include <QMap>
#include <QObject>
#include <QTimer>
#include <QVariantMap>

#include <functional>

class QUdpSocket;

class SettingsChannel : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QVariantMap settings READ settings NOTIFY lastAnswerChanged) // the chain's settings in its last answer
	Q_PROPERTY(QString message READ message NOTIFY lastAnswerChanged)       // its last answer, Turkish
	Q_PROPERTY(bool waiting READ waiting NOTIFY waitingChanged)       // a request without an answer yet
	Q_PROPERTY(int sent READ sent NOTIFY waitingChanged)

public:
	static constexpr int MIN_GAP_MS = 200;      // 5 requests a second while a slider is dragged
	// a block, a model, the preset's own blocks: the chain tries and starts them before it answers (tarif.py: a .py
	// file 10 + 20 s, a .pt model 30 s at most); only while the chain is heard, a silent one is given up as before
	static constexpr int SLOW_TIMEOUT_MS = 45000;

	// address "<ip>:<port>"; timeoutMs: when an unanswered request is given up
	explicit SettingsChannel(const QString &address, int timeoutMs = 15000, QObject *parent = nullptr);

	QVariantMap settings() const { return _settings; }
	QString message() const { return _message; }
	bool waiting() const { return !_pending.isEmpty(); }
	int sent() const { return _sent; }

	void setChainHeard(std::function<bool()> heard) { _chainHeard = std::move(heard); } // do its status packets come

	Q_INVOKABLE int request(const QVariantMap &fields);              // the request's number
	Q_INVOKABLE void setLive(const QString &name, double value);     // a slider moves
	Q_INVOKABLE int commit(const QString &name, double value);       // a slider is let go; the request's number
	// the chain stopped or another one started: its last answer is no longer what runs
	Q_INVOKABLE void forget();

signals:
	void answered(int number, bool ok, const QString &message);
	void answer(int number, const QVariantMap &fields); // the whole answer (save_as: var, oneri; template: yol, kart ...)
	void waitingChanged();
	void lastAnswerChanged();

private:
	void read();
	int sendSetting(const QString &name, double value);

	QUdpSocket *_socket;
	QHostAddress _host;
	quint16 _port{0};
	int _timeoutMs;
	std::function<bool()> _chainHeard;
	int _next{1}, _sent{0};
	QMap<int, QTimer *> _pending;
	QVariantMap _settings;
	QString _message;
	qint64 _lastSendMs{0};
	QTimer _later;          // a slider value that came too soon after the last request
	QString _laterName;
	double _laterValue{0};
};
