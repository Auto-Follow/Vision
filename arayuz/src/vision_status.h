// One status datagram of the Vision chain, read generally: the whole JSON object is kept, so a field the interface
// does not know yet is not lost, and a field that is missing is shown as "bilinmiyor", never guessed. Fields the
// interface uses today (m12 spec G8; assumption H15, update when m05 is written): kutular [[u0, v0, u1, v1, guven],
// ...] in full-size pixels, secilen, yon [x, y, z] (body FRD), hedef_var, yas_ms, sureler, hata. Version 2 (open blocks,
// kararlar K12; m12 spec requirement 12) adds "yuvalar" (the six slots of the pipeline: slot, option, name, status,
// reason, hz, ms, input, output, ayarlar, metrikler, gercek) and "gercek" ({box, direction}); four of the new names
// are Turkish by Ahmet's decision of 28.11 (yuvalar, metrikler, gercek, ayarlar), the others English.
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QVariantList>

class VisionStatus
{
public:
	static constexpr int MAX_BYTES = 8192; // m12 G8: a status datagram is < 8 KB; a bigger one is thrown away

	// An empty status (valid() false) when the datagram is too big or not a JSON object; why says which.
	static VisionStatus parse(const QByteArray &datagram, QString *why = nullptr);

	bool valid() const { return _valid; }
	const QJsonObject &object() const { return _object; }
	bool has(const QString &path) const;       // "sureler.algila_ms": a dotted path into nested objects
	QString text(const QString &path) const;   // the value as Turkish text, "bilinmiyor" when missing or null

	QVariantList boxes() const;                // [[u0, v0, u1, v1, guven], ...]; malformed boxes are left out
	int selected() const;                      // index in kutular, -1 = none or not known
	QVariantList direction() const;            // [x, y, z] or empty
	bool targetSeen() const;
	double ageMs() const;                      // [ms], -1 = not known
	QString error() const;                     // empty when none
	int version() const;                       // "surum": 1, 2 ...; 1 when not told
	QVariantList directionPixel() const;       // [u, v] full-size pixels: the point Pikselden yön turned into a direction; empty: none
	int playedFrame() const;                   // a playback: the frame of kamera.mkv this result is of (oynatma.kare_no), -1 = none
	double frameTime() const;                  // [s] "t_kare": the sim time of the frame worked on, -1 = not known
	QVariantList slotList() const;             // version 2's "yuvalar" (empty in version 1)
	QVariantMap slotById(const QString &id) const; // one slot, empty when the chain does not tell it

	// the Olaylar line for the chain going from active to shadow mode ("kip" etkin -> golge) that
	// the interface did not ask for. lastEvent: that packet's "son_olay" (empty when none). {text, kind (as Olaylar: 1
	// information, 2 warning), wait}: wait when the reason is not the chain's own, so the line can wait until a new
	// chain process (a restart's first packet may come before the process finder sees it) can be told apart.
	static QVariantMap shadowReturnLine(const QString &lastEvent);

private:
	QJsonValue value(const QString &path) const;

	bool _valid{false};
	QJsonObject _object;
};
