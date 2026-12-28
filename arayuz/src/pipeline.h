// The pipeline (open blocks, kararlar K12; spec requirement 6): eight boxes in a fixed order, Kamera → İnsanı bul →
// Hedefi seç → Pikselden yön → Gecikme / gürültü → PX4'e gönder → Takip modu → Dron. The first six are the Vision
// chain's slots (m12 requirement 11), read from its status version 2 ("yuvalar"); the last two are PX4's side, read from the
// PX4 bridge's message in the sim (m06 requirement 14) and from QGC's forwarding when it does not come (real flight). This class only turns those numbers into the boxes' lines (Turkish, with a
// decimal comma), so that the rules are tested without a window; the panel draws them.
//
// A box: {order, slot, name, codeName, option, optionText, owner ("sim" | "vision" | "follow" | "px4"), level (0 good,
// 1 off / no information, 2 warning, 3 stopped), live, brief, metrics, groundTruth (bool), reason}. "brief" is the live
// line shortened to a box's width (absent: "live" is short already): what it leaves out is in the box's option line, on
// the arrow beside it or in its metrics; the card shows "live".
// An arrow between box i and i + 1: {text, flowing}.
#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

struct PipelineInputs {
	bool sim{true};
	bool chainRunning{false};   // vision_zinciri found by the process finder
	bool statusLive{false};     // a status datagram in the last 1.5 s
	QVariantMap packet;         // the newest status datagram (version 1 or 2)
	QVariantMap cards;          // the block catalogue: slot -> card (may be empty)
	bool px4Connected{false};
	QString flightMode;
	double tiltDeg{0};          // [deg] from level
	double altitude{0};         // [m]
	QVariantMap follow, drone;  // the PX4 bridge's newest "takip_modu" and "dron" (empty: no message from the bridge)
	bool bridgeRunning{false};  // sim_px4_kopru runs (it may still wait for PX4: running, yet no message)
};

class Pipeline : public QObject
{
	Q_OBJECT

public:
	using QObject::QObject;

	static const QStringList &slotIds();       // the eight slots in order (the last two are PX4's)
	static QString slotName(const QString &slot);     // Turkish name ("İnsanı bul")
	static QString slotCodeName(const QString &slot); // the code's word ("algılayıcı")
	static QString optionText(const QString &slot, const QString &option, const QString &name);

	// a metric's / a setting's label as a person reads it (K13 terms), its unit; an unknown key: "_" -> " "
	static QString percentText(double share);         // a 0-1 share: "%99,6", never "%100" unless all of it
	static QString metricLabel(const QString &key);
	static QString metricUnit(const QString &key);    // "%" (a share 0–1), "ms", "°" or ""
	static QString settingLabel(const QString &key);
	// what goes into a slot and what comes out, as two Turkish lines ("Giren: …", "Çıkan: …")
	static QString flowText(const QString &slot, const QVariantMap &packet);

	static QVariantList boxes(const PipelineInputs &in);
	static QVariantList arrows(const PipelineInputs &in);

	// QML: the same with the window's values
	Q_INVOKABLE QVariantList boxes(bool sim, bool chainRunning, bool statusLive, const QVariantMap &packet, bool px4Connected,
				       const QString &flightMode, double tiltDeg, double altitude, const QVariantMap &follow,
				       const QVariantMap &drone, bool bridgeRunning = false) const;
	Q_INVOKABLE QVariantList arrows(bool sim, bool chainRunning, bool statusLive, const QVariantMap &packet,
					bool px4Connected, const QString &flightMode, const QVariantMap &follow,
					const QVariantMap &drone) const;
	Q_INVOKABLE QString slotNameOf(const QString &slot) const { return slotName(slot); }
	Q_INVOKABLE QString optionTextOf(const QString &slot, const QString &option) const { return optionText(slot, option, QString()); }
	Q_INVOKABLE QString metricLabelOf(const QString &key) const { return metricLabel(key); }
	Q_INVOKABLE QString metricUnitOf(const QString &key) const { return metricUnit(key); }
	Q_INVOKABLE QString settingLabelOf(const QString &key) const { return settingLabel(key); }
	Q_INVOKABLE QString flowTextOf(const QString &slot, const QVariantMap &packet) const { return flowText(slot, packet); }

	// A playback (spec 8b): the chain re-runs a trial's frames. Kamera says which frame of kamera.mkv, the chain's
	// blocks are marked as re-running, PX4'e gönder sends nothing, Takip modu and Dron show the flight's record at
	// that moment (values: TrialTimeline::valuesAt — mode, section, speed, tiltDeg, range, visible).
	static QVariantList replayBoxes(const QVariantList &boxes, const QVariantMap &replay, const QVariantMap &values);
	static QVariantList replayArrows(const QVariantList &arrows, const QVariantMap &replay);
	Q_INVOKABLE QVariantList boxesInReplay(const QVariantList &boxes, const QVariantMap &replay, const QVariantMap &values) const
	{
		return replayBoxes(boxes, replay, values);
	}
	Q_INVOKABLE QVariantList arrowsInReplay(const QVariantList &arrows, const QVariantMap &replay) const
	{
		return replayArrows(arrows, replay);
	}

	// the block catalogue, given when it is read: not with every call (QML converts the whole of it each time)
	void setCards(const QVariantMap &cards) { _cards = cards; }

private:
	QVariantMap _cards;
};

// Turkish number with a decimal comma ("17,8")
QString trNumber(double value, int digits);
