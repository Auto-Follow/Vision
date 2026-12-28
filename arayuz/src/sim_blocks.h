// The SİM row and the position line of the pipeline, live (open blocks, kararlar K12; spec requirement 6; m06
// requirement 13, Adım 51). Three of the sim's own programs tell their state on one Gazebo topic,
// /auto_follow/sim_durum (gz.msgs.StringMsg, one JSON line, one slot a message, twice a second each): sim_kutu_paylas
// (slot ground_truth), sim_kayit (kayit) and sim_konum_paylas (konum_kaynagi). A message has the keys of one "yuvalar"
// element of the Vision chain's status version 2 (slot, option, name, status, reason, ms, input, output, ayarlar,
// metrikler, gercek) and an envelope (surum, program, t_sim); kayit adds "warnings". The other two boxes have no
// message of their own (m06's decision): Dünya ve insan is the world and the person's height, Rota is the plugin's
// /model/insan/bolum; both come from SceneSource.
//
// This class keeps the newest message of every slot with the time it came, and turns them into the chips' lines and the
// cards' sentences (Turkish, decimal comma), so the rules are tested without a window. A slot that sent nothing for 2 s
// is "bilgi yok": its program does not run. Assumption (m06 requirement 13; the schema moves with H23 to where the chain's
// status version 2 is settled): update when that is written.
//
// The gz-transport callback only queues the text; the window thread parses it five times a second (a few small
// messages a second; never a wait on the window thread).
#pragma once

#include "gz_guard.h"

#include <QByteArray>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <memory>

#include <gz/msgs/stringmsg.pb.h>
#include <gz/transport/Node.hh>

// What the scene says (SceneSource, the settings, the flight mode) for the two boxes without a message of their own.
struct SimRowInputs {
	QString world;               // Gazebo's world ("duz_alan")
	double personHeight{-1};     // [m] /model/insan/boy, -1 = not told
	bool sceneLive{false};       // poses arrived in the last 2 s (the sim runs)
	QString route, section;      // /model/insan/bolum
	int percent{-1};             // [%] of the route, -1 = no route
	QString flightMode;          // PX4's flight mode (the position line: Follow Target)
	QVariantMap cards;           // the block catalogue: slot -> card (names, orders)
	double nowMs{0};             // [ms] steady clock (nowMs())
	bool replaying{false};       // a recorded trial plays: nothing of the running sim is shown beside it
};

class SimBlocks : public QObject
{
	Q_OBJECT
	Q_PROPERTY(int received READ received NOTIFY changed)   // messages kept
	Q_PROPERTY(int dropped READ dropped NOTIFY changed)     // not JSON, no slot or too big

public:
	static constexpr int MAX_BYTES = 8192;      // m06 keeps a message under 2 KB; anything over 8 KB is thrown away
	static constexpr double STALE_MS = 2000;    // [ms] no message of a slot for this long: its program does not run
	static const char *TOPIC;                   // "/auto_follow/sim_durum"

	// listen: subscribe to the Gazebo topic (false in tests and with --gz-yok)
	explicit SimBlocks(bool listen, QObject *parent = nullptr);
	~SimBlocks() override;

	int received() const { return _received; }
	int dropped() const { return _dropped; }

	// one message's text (the gz callback through the queue, the tests, the scenario driver); false when thrown away
	bool take(const QByteArray &text, double nowMs);
	// the scenario driver's way in (off-screen tests feed recorded messages without Gazebo)
	Q_INVOKABLE void takeText(const QString &text);

	// the newest message of a slot, empty when none came or it is older than STALE_MS
	QVariantMap message(const QString &slot, double nowMs) const;
	Q_INVOKABLE QVariantMap messageOf(const QString &slot) const;
	// [ms] since a slot's newest message came, -1 when none (the cards' and the arrows' freshness)
	double ageMs(const QString &slot, double nowMs) const;

	// the six chips, in order: dunya_insan, rota, ground_truth, kayit, konum_kaynagi, follow_target. A chip:
	// {slot, order, name (the card's), chipName (short), codeName, level (0 good, 1 off / no information, 2 warning,
	// 3 stopped), live, metrics, truthSource (it is the ground truth), groundTruth (its metrics are against it), reason,
	// program}
	QVariantList chips(const SimRowInputs &in) const;
	// what a card shows of a SİM slot: the message (or what stands for it), with "option" so the card can mark the
	// running option; empty fields when nothing is known
	QVariantMap cardInfo(const QString &slot, const SimRowInputs &in) const;
	// "Giren: …\nÇıkan: …" of a SİM slot
	QString flowText(const QString &slot, const SimRowInputs &in) const;

	static bool isSimSlot(const QString &slot);
	static QString programOf(const QString &slot);    // the short command that sends the slot's message
	// the record's files in a fixed order: [{name, mb (-1 = not written), present}]
	static QVariantList recordFiles(const QVariantMap &message);
	// a point of Gazebo's world (x east, y north [m]) in the drone's frame: {ahead, right} [m]
	static QVariantMap toDroneFrame(double x, double y, double droneX, double droneY, double droneYaw);
	static QString clockText(double seconds);         // 161 -> "02:41"
	// the Kamera card's "yayın" lines (design §6, m06 Adım 53q; spec 14c): the stream GstCameraSystem sends to QGC and
	// the record keeps. Live: the Kayıt box's message (output.video, output.stream, metrikler.missing_frames) and the
	// active trial's card; a playback: the played trial's card (Records' row "stream"). What is not measured says so,
	// never "0" or "%0"; with neither: "kayıt sürerken ölçülür".
	static QStringList streamLines(const QVariantMap &recordMessage, const QVariantMap &trialStream, bool replaying);

	// QML: the same with the window's values; scene = {world, personHeight, sceneLive, route, section, percent,
	// flightMode, replaying}
	static SimRowInputs inputsFrom(const QVariantMap &scene, const QVariantMap &cards, double nowMs);
	Q_INVOKABLE QVariantList chipsOf(const QVariantMap &scene) const;
	// the block catalogue, given when it is read: not with every call (QML converts the whole of it each time)
	void setCards(const QVariantMap &cards) { _cards = cards; }
	Q_INVOKABLE QVariantMap cardInfoOf(const QString &slot, const QVariantMap &scene) const;
	Q_INVOKABLE QString flowTextOf(const QString &slot, const QVariantMap &scene) const;
	Q_INVOKABLE bool isSimSlotOf(const QString &slot) const { return isSimSlot(slot); }
	Q_INVOKABLE QString programOfSlot(const QString &slot) const { return programOf(slot); }
	Q_INVOKABLE QString clockTextOf(double seconds) const { return clockText(seconds); }
	Q_INVOKABLE QVariantList recordFilesOf(const QVariantMap &message) const { return recordFiles(message); }
	Q_INVOKABLE QStringList streamLinesOf(const QVariantMap &recordMessage, const QVariantMap &trialStream, bool replaying) const
	{
		return streamLines(recordMessage, trialStream, replaying);
	}
	Q_INVOKABLE QVariantMap droneFrame(double x, double y, double droneX, double droneY, double droneYaw) const
	{
		return toDroneFrame(x, y, droneX, droneY, droneYaw);
	}

signals:
	void changed();

private:
	struct Kept {
		QVariantMap message;
		double atMs{0};
	};

	void arrived(const gz::msgs::StringMsg &msg);   // gz-transport thread
	void drain();                                   // window thread, 5 a second

	std::unique_ptr<gz::transport::Node> _node;
	std::shared_ptr<GzGuard> _guard{std::make_shared<GzGuard>()}; // its callbacks go through it (gz_guard.h)
	QMutex _lock;
	QList<QByteArray> _queue;
	int _queueDropped{0};
	QTimer _timer;
	QMap<QString, Kept> _slots;
	QVariantMap _cards;
	int _received{0}, _dropped{0};
};
