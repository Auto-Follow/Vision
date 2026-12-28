// What the PX4 bridge tells about PX4's inside, in the sim (open blocks, kararlar K12; m06 requirement 14, Adım 52a;
// spec requirement 7 "Takip modu kartı"). sim_px4_kopru reads PX4's own ULog streamed over its one extra MAVLink link
// and sends two slots on UDP 127.0.0.1:5613, ten a second each, one JSON datagram a slot, with the keys of the SİM boxes'
// message (surum, program, t_sim, slot, option, name, status, reason, ms, input, output, ayarlar, metrikler,
// gercek): "takip_modu" (the follow mode's auto_follow_status split into his mode's four steps and its state machine,
// every sample since the last message in output.series, the PX4 parameters of the running mode) and "dron" (wanted and
// measured speed, tilt, rate). Its request channel (UDP 127.0.0.1:5612) takes {"request": "mode", "mode":
// "follow_target"} and answers the sender with PX4's COMMAND_ACK: the interface opens no MAVLink link.
//
// This class keeps the newest message of each slot (1 s without one: the bridge does not run), the last 10 s of the
// samples for the card's graph (PX4's clock; going back means PX4 started again: the samples start anew), how often
// each change of the state machine happened, and turns the follow mode's fields into the card's Turkish lines, so the
// rules are tested without a window. The follow mode's code is not touched: his field names are read as he wrote them.
// A few small datagrams a second: read on the window thread. Assumption (m06 requirement 14; the schema moves with
// H23): update when that is written.
#pragma once

#include <QHostAddress>
#include <QMap>
#include <QObject>
#include <QPair>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

class QUdpSocket;

class Px4Bridge : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool live READ live NOTIFY changed)                   // a message of any slot in the last 1 s
	Q_PROPERTY(bool portOpen READ portOpen CONSTANT)
	Q_PROPERTY(int port READ port CONSTANT)
	Q_PROPERTY(int received READ received NOTIFY changed)
	Q_PROPERTY(int dropped READ dropped NOTIFY changed)              // not JSON, no slot or too big
	Q_PROPERTY(bool waiting READ waiting NOTIFY requestChanged)      // a Follow Target request without an answer yet
	Q_PROPERTY(QString answer READ answer NOTIFY requestChanged)     // the last answer, Turkish
	Q_PROPERTY(QString answerResult READ answerResult NOTIFY requestChanged) // accepted, rejected, … , timeout
	Q_PROPERTY(bool sticksOn READ sticksOn NOTIFY sticksChanged)     // the on-screen sticks go to PX4
	Q_PROPERTY(QVariantMap sticks READ sticks NOTIFY sticksChanged)  // {roll, pitch, yaw, throttle}, each -1 … 1

public:
	static constexpr int MAX_BYTES = 8192;   // the bridge keeps a datagram at most 8 KB (m06 Adım 52f)
	static constexpr double STALE_MS = 1000; // [ms] the bridge sends ten a second
	static constexpr double SERIES_S = 10;   // [s] of PX4's clock in the card's graph
	static constexpr double LOS_RATE_MS = 2000; // [ms] of messages behind losRate

	// where the messages come (0 = none, tests); requestAddress "<ip>:<port>"; timeoutMs: an unanswered request
	Px4Bridge(int port, const QString &requestAddress, int timeoutMs = 5000, QObject *parent = nullptr);

	bool live() const;
	bool portOpen() const { return _portOpen; }
	int port() const { return _port; }
	int received() const { return _received; }
	int dropped() const { return _dropped; }
	bool waiting() const { return _waiting; }
	QString answer() const { return _answer; }
	QString answerResult() const { return _answerResult; }
	// PX4 is gone: what it answered (or was asked) is not the next PX4's
	Q_INVOKABLE void forget();

	// one datagram (the socket, the tests); false when thrown away
	bool take(const QByteArray &text, double nowMs);
	// the newest message of a slot ("takip_modu", "dron"), empty when none came or it is older than STALE_MS
	QVariantMap message(const QString &slot, double nowMs) const;
	Q_INVOKABLE QVariantMap messageOf(const QString &slot) const;
	// [ms] since a slot's newest message came, -1 when none (the cards' and the arrows' freshness)
	double ageMs(const QString &slot, double nowMs) const;
	// [1/s] how fast the sequence number of the last AF_LOS that reached PX4 grows (Takip modu's input los_seq, written
	// before the follow mode's check: the rejected ones and the ones lost on the way are counted too), over the last
	// LOS_RATE_MS of the bridge's messages (their arrival: a real second, as the chain's rates); -1 when it cannot be
	// told (no input, less than half a second of it, no fresh message). A sequence that goes back starts it anew
	double losRate(double nowMs) const;
	// PX4's mode list the bridge asked for on its own link (the Dron message's
	// output.available_modes: {system, seq, modes}); empty without a fresh Dron message or a whole list
	QVariantMap availableModes(double nowMs) const;
	QVariantMap availableModes() const;
	// the last SERIES_S seconds: {t: [s, 0 = the newest sample], speed: [m/s], tilt: [deg], state: [the follow
	// mode's state]}
	Q_INVOKABLE QVariantMap series() const;
	// how often each change of the state machine happened since PX4 opened: {"1>2": n, ...} (the follow mode's numbers)
	Q_INVOKABLE QVariantMap transitions() const { return _transitions; }

	// asks the bridge to switch PX4 to Follow Target; false when nothing could be sent
	Q_INVOKABLE bool requestFollowTarget();

	// The on-screen sticks (Kumanda, sim only): while they are on, their positions go to the bridge STICKS_HZ times a
	// second, which hands each to PX4 as MANUAL_CONTROL. PX4 calls the RC lost after 1 s of silence (COM_RC_LOSS_T in
	// the sim); the bridge repeats nothing.
	static constexpr int STICKS_HZ = 20;
	static constexpr double STICKS_SETTLE_MS = 2000; // [ms] after on, off or a move: what PX4 took may still be the old
	bool sticksOn() const { return _sticksOn; }
	QVariantMap sticks() const;
	Q_INVOKABLE void setSticksOn(bool on); // on and off start from the centre
	Q_INVOKABLE void moveSticks(double roll, double pitch, double yaw, double throttle);
	// the RC PX4 listens to now (the Dron message's manual_control: {valid, roll, …}); empty when none is told
	static QVariantMap takenSticks(const QVariantMap &drone);
	Q_INVOKABLE QVariantMap takenSticksOf(const QVariantMap &drone) const { return takenSticks(drone); }
	// why the sticks do not steer, or that another RC does; "" when all is well. quietMs: since the last on, off or move
	static QString sticksProblem(bool on, const QVariantMap &sent, const QVariantMap &drone, double quietMs);
	Q_INVOKABLE QString sticksProblemOf(const QVariantMap &drone) const;

	// The follow mode's states (AutoFollowStatus.msg STATE_*): 0 PASİF, 1 TAKİP, 2 KAYIP_BEKLE, 3 HOLD isteği
	static QString stateText(int state);
	// his check results (CHECK_*): "KABUL", "hedef yok", "RET: <why>"
	static QString checkText(const QString &checkName);
	// the card's four step boxes: [{key, title, head, lines: [..], level}]; truthRange [m] and truthSpeed [m/s] are the
	// ground truth beside the filter (negative = not known)
	static QVariantList stepBoxes(const QVariantMap &follow, double truthRange, double truthSpeed);
	// "Giren: …\nÇıkan: …" of Takip modu and Dron
	// running: sim_px4_kopru runs although no message came (it waits for PX4): "no message", not "not running"
	static QString flowText(const QString &slot, const QVariantMap &message, bool running = false);
	// the Dron card's lines: wanted ↔ measured speed, tilt, rate
	static QStringList droneLines(const QVariantMap &drone);
	// the Turkish words of an answer {"result", "reason"}
	static QString answerText(const QVariantMap &answer);
	// The follow mode's estimated target (target_est_ned, PX4's local NED [m]) in Gazebo's world (x east, y north
	// [m]); the local frame starts at Gazebo's (0, 0) unless the drone's local position (output.pos) says where
	// (spec "Varsayımlar")
	static QVariantMap estimateInWorld(const QVariantMap &follow, const QVariantMap &drone, double droneX, double droneY);
	// the estimate of the mode that flies, in Gazebo's world: the follow mode's while his mode is active, Follow
	// Target's (follow_target_estimator.pos_est, the same local frame) while it flies and its estimate is valid;
	// empty otherwise. {x, y, assumed, who ("AUTO FOLLOW" | "Follow Target")}
	static QVariantMap modeEstimate(const QVariantMap &follow, const QVariantMap &drone, double droneX, double droneY);
	// what PX4's own Follow Target says of itself (output.follow_target: its estimator and status topics), Turkish
	static QStringList followTargetLines(const QVariantMap &follow);

	// why the follow mode refuses the newest AF_LOS ("yön eski (AF_DATA_TOUT)"); "" when it takes it or there is no target
	static QString rejectText(const QVariantMap &follow);
	Q_INVOKABLE QString rejectTextOf(const QVariantMap &follow) const { return rejectText(follow); }
	Q_INVOKABLE QVariantList stepBoxesOf(const QVariantMap &follow, double truthRange, double truthSpeed) const
	{
		return stepBoxes(follow, truthRange, truthSpeed);
	}
	Q_INVOKABLE QString flowTextOf(const QString &slot, const QVariantMap &message, bool running = false) const
	{
		return flowText(slot, message, running);
	}
	Q_INVOKABLE QStringList droneLinesOf(const QVariantMap &drone) const { return droneLines(drone); }
	Q_INVOKABLE QString stateTextOf(int state) const { return stateText(state); }
	Q_INVOKABLE QVariantMap estimateInWorldOf(const QVariantMap &follow, const QVariantMap &drone, double droneX,
						  double droneY) const
	{
		return estimateInWorld(follow, drone, droneX, droneY);
	}
	Q_INVOKABLE QVariantMap modeEstimateOf(const QVariantMap &follow, const QVariantMap &drone, double droneX,
					       double droneY) const
	{
		return modeEstimate(follow, drone, droneX, droneY);
	}
	Q_INVOKABLE QStringList followTargetLinesOf(const QVariantMap &follow) const { return followTargetLines(follow); }
	// the fields of the follow mode's auto_follow_status that the bridge places in no step (its
	// output.auto_follow.other: a new one), "name = value" by name; empty when there is none. No name of his is here:
	// whatever he adds is listed as it comes. The bridge gives no units for them, so none is written.
	static QStringList otherFields(const QVariantMap &follow);
	Q_INVOKABLE QStringList otherFieldsOf(const QVariantMap &follow) const { return otherFields(follow); }

signals:
	void changed();
	void requestChanged();
	void sticksChanged();
	void answered(const QString &result, const QString &text);

private:
	struct Kept {
		QVariantMap message;
		double atMs{0};
	};

	void read();
	void readAnswers();
	void keepSamples(const QVariantMap &series);

	int _port;
	QUdpSocket *_socket{nullptr}, *_requestSocket{nullptr};
	bool _portOpen{false};
	QHostAddress _requestHost;
	quint16 _requestPort{0};
	QMap<QString, Kept> _slots;
	QVector<QPair<double, double>> _losSeq; // (arrival [ms], los_seq) of the last LOS_RATE_MS
	void keepLosSeq(const QVariantMap &input, double nowMs);
	int _received{0}, _dropped{0};
	QVector<double> _t, _speed, _tilt;
	QVector<int> _state;
	int _lastState{-1};
	QVariantMap _transitions;
	bool _dirty{false}, _wasLive{false};
	QTimer _tick;
	QTimer _answerTimer;
	bool _waiting{false};
	QString _answer, _answerResult;
	void sendSticks();
	bool _sticksOn{false};
	double _roll{0}, _pitch{0}, _yaw{0}, _throttle{0};
	double _sticksAtMs{-1e9}; // when they were last turned on or off, or moved
	QTimer _sticksTimer;
};
