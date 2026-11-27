// One status datagram of the Vision chain, read generally: the whole JSON object is kept, so a field the interface
// does not know yet is not lost, and a field that is missing is shown as "bilinmiyor", never guessed. Fields the
// interface uses today (m12 spec G8; assumption H15, update when m05 is written): kutular [[u0, v0, u1, v1, guven],
// ...] in full-size pixels, secilen, yon [x, y, z] (body FRD), hedef_var, yas_ms, sureler, hata. What each block of
// the chain tells about itself waits for the "open blocks" design and is not read here.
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

private:
	QJsonValue value(const QString &path) const;

	bool _valid{false};
	QJsonObject _object;
};
