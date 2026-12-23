// What the Vision chain tells about every frame it worked on: one JSON datagram per frame (and one a second without
// frames) on UDP (127.0.0.1:5610 in the sim; in real flight the ground computer's address, m24; assumption H15, update
// when m05/m24 is written). Read generally (VisionStatus): only the newest datagram is kept, a datagram over 8 KB or
// one that is not JSON is thrown away and counted, a missing field is "bilinmiyor". A few small datagrams a second:
// read on the window thread.
#pragma once

#include "vision_status.h"

#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <deque>
#include <utility>

class QUdpSocket;

// A playback's last results by the frame they are of. The chain's packet comes before the video's frame is decoded
// (a few ms; after a jump some hundred ms), so what is drawn on the picture is the result of the frame on the screen,
// not the newest one (r5 B5). Kept as packets: nothing is converted until a frame is asked.
class PlayedResults
{
public:
	static constexpr int KEEP = 90;             // more than the 45 frames the video decodes without a jump (ReplayVideo)

	void add(const VisionStatus &status);       // a result of the same frame is replaced; not a playback: all are forgotten
	const VisionStatus *of(int frame) const;    // nullptr: the chain told nothing about this frame
	int size() const { return int(_results.size()); }

private:
	std::deque<std::pair<int, VisionStatus>> _results; // frame, its packet
	QString _folder;                                   // the trial they are of
};

class VisionStatusSource : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool live READ live NOTIFY statusChanged)                 // a datagram in the last 1.5 s
	Q_PROPERTY(bool heard READ heard NOTIFY statusChanged)               // a datagram in the last 10 s (a slow frame)
	Q_PROPERTY(bool portOpen READ portOpen CONSTANT)
	Q_PROPERTY(int port READ port CONSTANT)
	Q_PROPERTY(double frameRate READ frameRate NOTIFY statusChanged)     // [datagrams/s] received
	Q_PROPERTY(int dropped READ dropped NOTIFY statusChanged)            // thrown away: too big or not JSON
	Q_PROPERTY(double ageMs READ ageMs NOTIFY frameChanged)              // [ms] age of the direction when sent, -1
	Q_PROPERTY(bool targetSeen READ targetSeen NOTIFY frameChanged)
	Q_PROPERTY(QVariantList boxes READ boxes NOTIFY frameChanged)
	Q_PROPERTY(int selected READ selected NOTIFY frameChanged)           // index in kutular, -1 = none
	Q_PROPERTY(double bestConfidence READ bestConfidence NOTIFY frameChanged) // [0-1] of the chosen box (or the best)
	Q_PROPERTY(QVariantList direction READ direction NOTIFY frameChanged)    // [x, y, z] or empty
	Q_PROPERTY(QVariantList directionPixel READ directionPixel NOTIFY frameChanged) // [u, v] Pikselden yön's input, or empty
	Q_PROPERTY(QString error READ error NOTIFY frameChanged)
	Q_PROPERTY(QVariantMap packet READ packet NOTIFY frameChanged)       // the whole newest datagram
	// parts of the newest datagram for the window's bindings (spec 14a): reading the whole datagram converts all of it
	// (5 KB in a playback, 30 a second, several bindings); null when the datagram has no such part
	Q_PROPERTY(QVariant replayPart READ replayPart NOTIFY frameChanged)         // "oynatma" (a playback, Vision m12 §20)
	Q_PROPERTY(QVariant comparisonPart READ comparisonPart NOTIFY frameChanged) // "karsilastirma" (§24)
	Q_PROPERTY(QVariant presetPart READ presetPart NOTIFY frameChanged)         // "ayarlar.preset" (§30)
	Q_PROPERTY(QString recipe READ recipe NOTIFY frameChanged)                  // "tarif": the preset that runs
	Q_PROPERTY(double frameTime READ frameTime NOTIFY frameChanged)       // [s] t_kare: the sim time of the packet's frame, -1
	Q_PROPERTY(int version READ version NOTIFY frameChanged)             // "surum" of the newest datagram

public:
	static constexpr double LIVE_MS = 1500; // [ms] a datagram younger than this: the chain is live
	static constexpr double HEARD_MS = 10000; // [ms] ... or only silent for a moment (one slow frame of a playback)

	explicit VisionStatusSource(int port, QObject *parent = nullptr);

	bool live() const { return _live; }
	bool heard() const { return _heard; }
	bool portOpen() const { return _portOpen; }
	int port() const { return _port; }
	double lastMs() const { return _lastMs; } // [ms] steady clock (nowMs()) of the newest datagram, 0 = none
	double frameRate() const { return _frameRate; }
	int dropped() const { return _dropped; }
	double ageMs() const { return _status.ageMs(); }
	bool targetSeen() const { return _status.targetSeen(); }
	QVariantList boxes() const { return _boxes; }
	int selected() const { return _status.selected(); }
	double bestConfidence() const { return _bestConfidence; }
	QVariantList direction() const { return _status.direction(); }
	QVariantList directionPixel() const { return _status.directionPixel(); }
	QString error() const { return _status.error(); }
	QVariantMap packet() const { return _status.object().toVariantMap(); }
	QVariant replayPart() const { return part(_status.object().value("oynatma")); }
	QVariant comparisonPart() const { return part(_status.object().value("karsilastirma")); }
	QVariant presetPart() const { return part(_status.object().value("ayarlar").toObject().value("preset")); }
	QString recipe() const { return _status.object().value("tarif").toString(); }
	static QVariant part(const QJsonValue &v) { return v.isObject() ? QVariant(v.toObject().toVariantMap()) : QVariant(); }
	int version() const { return _status.version(); }
	double frameTime() const { return _status.frameTime(); }
	Q_INVOKABLE QVariantMap slotInfo(const QString &id) const { return _status.slotById(id); }

	// a playback: what the chain found in this frame of the video: {pixel, boxes, selected, compare (a live comparison's
	// two outputs, or null)}; empty when the chain told nothing about the frame
	Q_INVOKABLE QVariantMap playedResult(int frame) const;

	Q_INVOKABLE QString fieldText(const QString &path) const { return _status.text(path); }
	Q_INVOKABLE QVariantMap shadowReturnLine(const QString &lastEvent) const { return VisionStatus::shadowReturnLine(lastEvent); }

	// the newest good datagram among these; the others are counted (public for the tests)
	void take(const QList<QByteArray> &datagrams, double nowMs);

signals:
	void statusChanged();
	void frameChanged();
	// "kip" changed between two datagrams of a live chain (every datagram is looked at, not only
	// the newest of a read); lastEvent: the changed datagram's "son_olay". A chain that falls silent (not live) is
	// forgotten without a signal: the next one's first kip is no change.
	void modeChanged(const QString &before, const QString &after, const QString &lastEvent);

private:
	void read();
	void refresh();

	int _port;
	QUdpSocket *_socket;
	bool _portOpen{false};
	QTimer _timer;
	double _lastMs{0};
	int _counter{0}, _dropped{0};
	double _prevMs{0};

	bool _live{false}, _heard{false};
	double _frameRate{0}, _bestConfidence{0};
	VisionStatus _status;
	PlayedResults _played;
	QVariantList _boxes;
	QString _mode; // "kip" of the last datagram while live
};
