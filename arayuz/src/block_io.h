// What goes in and out of every block (blok_io, 12.12; open blocks, kararlar K12). Ahmet: "her bloğun girdisini ve
// çıktısını görebilirsem güzel olur, böylece her bloğun içeriği yani kodu değişse bile zincirin neden bozulmadığını
// kafamda daha iyi canlandırabilirim."
//
// The format of an arrow is written once, in the block catalogue, on the output of the block that makes it: carrier
// (how it travels), hz (how often), rule (what the code checks), fields (name, unit, what, key: where it is in the live
// value) and live (where the live value is in the message the interface already gets) or no_live (why it cannot be
// seen). An input names the blocks it comes from (from: a slot or {slot, when, via}); where an output goes is found from
// the inputs, never written twice. An input has fields of its own only when the chain changes the value on the way (via),
// when nothing makes it, or when the block reports what it took itself (Kurt's mode: the last AF_LOS). Vision's
// tests/test_zincir_blok_bicimi.py and Autopilot's tez/sim/testler/test_blok_bicimi.py check the cards against the real
// code's messages; this class shows them, with the live value checked against the same format (the same rules as
// vision/zincir/katalog.py bicim_denetle: what the card writes, nothing more).
//
// The live messages are the ones the interface already reads: the Vision chain's status (UDP 5610 by default, every
// frame), the SİM row's /auto_follow/sim_durum (twice a second a script) and the PX4 bridge (UDP 5613, ten a second).
// Nothing new is subscribed; the panel asks five times a second (the pipeline's refresh), and only the open card's ends
// are made.
#pragma once

#include <QMap>
#include <QObject>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

class BlockCatalog;
class Px4Bridge;
class SimBlocks;
class VisionStatusSource;

// The rate of one end of a slot (its live path) when it is not the rate of the slot's message: Takip modu's input (the
// AF_LOS that reach PX4) comes 30 a second while the follow mode's status comes 50; Konum kaynağı's input (a new
// position) once a second while it sends 4 messages (the live sim of 13.12)
struct IoEndRate {
	double hz{-1}; // [1/s] measured; -1 = not known ("ölçülen —")
	QString how;   // Turkish: how it was measured, or why it is not known
};

// A slot's newest message as BlockIo reads it
struct IoSource {
	QVariantMap root;          // the message a card's live paths start from (Vision: the packet, its slot as "slot");
	                           // empty: listened to, nothing live (source still says where it would come from)
	double ageMs{-1};          // [ms] since it came; -1 = none
	double hz{-1};             // [1/s] the block's rate as its message tells it; -1 = not told
	double reportMs{0};        // [ms] how often its message comes (0: with every value)
	bool rateComparable{true}; // false: hz is a sampling of the value (the PX4 bridge reads ULog's logged rate)
	bool recorded{false};      // a playback: the block's value is read from the trial's record, nothing live comes
	QString source;            // Turkish: which message it is
	QString stalled;           // Turkish, why: the message comes but its block gets nothing to work on (a Vision chain
	                           // without frames); its values are the last ones, hz is 0
	// an end whose rate differs from hz: its live path ("input") -> its own rate. The tip and measuredHz write it;
	// the lamp keeps the message's (hz, rateComparable): a message that stopped coming stops both
	QMap<QString, IoEndRate> endRates;
};

class BlockIo : public QObject
{
	Q_OBJECT

public:
	enum Fresh { Coming = 0, Late = 1, Missing = 2, NoLamp = -1 };
	static constexpr double STALE_MS = 2000; // [ms] older than this: "yok"

	BlockIo(BlockCatalog *catalog, VisionStatusSource *vision, SimBlocks *sim, Px4Bridge *bridge, QObject *parent = nullptr);

	// the value at a dotted path ("slot.output.dir", "a.0.b"): a map's key, a list's index; found = false when it leads
	// nowhere (a null at its end is found)
	static QVariant valueAt(const QVariant &root, const QString &path, bool *found);
	// "" when the value fits the end's format, else what does not (Turkish); null fits (the end's "empty" says what it
	// means). A live path ending in ".*" is a list of records, each checked.
	static QString misfit(const QVariantMap &end, const QVariant &value);
	// 0 coming, 1 late, 2 missing: no value, older than STALE_MS, or a rate of 0. Late: older than three expected
	// periods, one and a half reports and 300 ms, or (comparable) less than half the expected rate.
	static int freshness(bool hasValue, double ageMs, double hz, double expectedHz, double reportMs, bool rateComparable = true);
	static QString freshText(int fresh);
	// a value as a person reads it: numbers with a decimal comma, a list "(a · b · c)", true "evet", null "—"
	static QString valueText(const QVariant &value);
	// the blocks an end is joined to: an input's from, an output's consumers (found from every input's from), in the
	// catalogue's order: [{slot, name, when, via}]
	static QVariantList peersOf(const QString &slot, const QString &side, const QVariantMap &cards);
	// a card's two ends with their live values: [{side, title, kind, text, peers, carrier, rule, empty, expectedHz,
	// signal, link, linkReal, label, labelReal, fields [{name, unit, what, value, inMessage}], records, liveText, hasValue, measuredHz, ageMs, stalled, fresh, freshText,
	// freshTip, fit (1 fits, 0 not, -1 no value), fitText, formatFrom, formatFromName, source, note}]
	static QVariantList ends(const QString &slot, const QVariantMap &cards, const QMap<QString, IoSource> &sources);
	// the data's name and its carrier (20.12): {signal, link, linkReal, label "signal · link[ · 30 Hz]", labelReal (the
	// real flight's carrier, "" when it is the same)}. An input with no format of its own takes them from the output it
	// comes from, as it takes its format; an end with no signal (a card of before) gives empty texts, and the card shows
	// it as it did. A rate above 0 is added ("· 30 Hz": the rate of the end's format, its producer's for an input that
	// writes none).
	static QVariantMap labelOf(const QString &slot, const QString &side, const QVariantMap &cards, double hz = -1);
	// a slot's input as its running option takes it (the option its newest message tells): the card's input, or with
	// options[].input that option's (review of 21.12): its signal, link and text; with "from" also the format, the live
	// value and the lamp are that block's output's (the ground truth's box instead of the picture, FOLLOW_TARGET instead
	// of AF_LOS). A playback reads it from the record (link_replay)
	static QVariantMap runningInput(const QString &slot, const QVariantMap &cards, const QMap<QString, IoSource> &sources);
	// arrows whose kinds differ with no "via" written (both cards present), Turkish, one line each
	static QStringList edgeProblems(const QVariantMap &cards);
	// the seven arrows of the pipeline: [{fresh, freshText, freshTip, label, labelReal}] (what arrives at the next block:
	// its input's own live value when it has one, else the previous block's output; the label likewise: the next
	// block's input's name when it writes one, else the previous block's output's). An arrow carries what the previous
	// block makes even while the next block's running option takes other data: the label then adds that and what it takes
	static QVariantList arrowStates(const QVariantMap &cards, const QMap<QString, IoSource> &sources);
	static QVariantList withFreshness(const QVariantList &arrows, const QVariantList &states);

	QMap<QString, IoSource> liveSources(double nowMs) const;

	// QML
	Q_INVOKABLE QVariantList endsOf(const QString &slot) const;
	Q_INVOKABLE QVariantList arrowsWithFreshness(const QVariantList &arrows) const;
	Q_INVOKABLE QStringList edgeProblemsOf() const;
	Q_INVOKABLE QVariantMap endLabelOf(const QString &slot, const QString &side) const;

private:
	BlockCatalog *_catalog;
	VisionStatusSource *_vision;
	SimBlocks *_sim;
	Px4Bridge *_bridge;
	// the newest Vision datagram as a map, made once per datagram: reading it converts all of it (spec 14a), and a refresh
	// reads it for the card and again for the arrows
	mutable double _packetMs{-1};
	mutable QVariantMap _packet;
};
