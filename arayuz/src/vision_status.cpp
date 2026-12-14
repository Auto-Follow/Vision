#include "vision_status.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QStringList>

VisionStatus VisionStatus::parse(const QByteArray &datagram, QString *why)
{
	VisionStatus status;

	if (datagram.size() > MAX_BYTES) {
		if (why) { *why = QStringLiteral("paket çok büyük (%1 bayt > %2)").arg(datagram.size()).arg(MAX_BYTES); }

		return status;
	}

	QJsonParseError error;
	const QJsonDocument doc = QJsonDocument::fromJson(datagram, &error);

	if (!doc.isObject()) {
		if (why) { *why = "JSON nesnesi değil: " + error.errorString(); }

		return status;
	}

	status._valid = true;
	status._object = doc.object();
	return status;
}

QJsonValue VisionStatus::value(const QString &path) const
{
	QJsonValue v = _object;

	for (const QString &key : path.split('.')) {
		if (!v.isObject()) { return QJsonValue(QJsonValue::Undefined); }

		v = v.toObject().value(key);
	}

	return v;
}

bool VisionStatus::has(const QString &path) const
{
	const QJsonValue v = value(path);
	return !v.isUndefined() && !v.isNull();
}

QString VisionStatus::text(const QString &path) const
{
	const QJsonValue v = value(path);

	if (v.isUndefined() || v.isNull()) { return "bilinmiyor"; }

	if (v.isBool()) { return v.toBool() ? "evet" : "hayır"; }

	if (v.isDouble()) {
		const double d = v.toDouble();
		return d == double(qint64(d)) ? QString::number(qint64(d)) : QLocale(QLocale::Turkish).toString(d, 'f', 2);
	}

	if (v.isString()) { return v.toString().isEmpty() ? QStringLiteral("—") : v.toString(); }

	return QString::fromUtf8(QJsonDocument::fromVariant(v.toVariant()).toJson(QJsonDocument::Compact));
}

QVariantList VisionStatus::boxes() const
{
	QVariantList list;

	for (const QJsonValue &b : _object.value("kutular").toArray()) {
		const QJsonArray box = b.toArray();

		if (box.size() >= 5) { list.append(QVariant(box.toVariantList())); } // one element per box, not its numbers
	}

	return list;
}

int VisionStatus::selected() const
{
	const QJsonValue v = _object.value("secilen");
	return v.isDouble() ? v.toInt() : -1;
}

QVariantList VisionStatus::direction() const
{
	const QJsonArray d = _object.value("yon").toArray();
	return d.size() == 3 ? d.toVariantList() : QVariantList();
}

bool VisionStatus::targetSeen() const
{
	return _object.value("hedef_var").toBool();
}

double VisionStatus::ageMs() const
{
	return _object.value("yas_ms").toDouble(-1);
}

QString VisionStatus::error() const
{
	return _object.value("hata").toString();
}

int VisionStatus::version() const
{
	return _object.value("surum").toInt(1);
}

QVariantList VisionStatus::slotList() const
{
	return _object.value("yuvalar").toArray().toVariantList();
}

QVariantMap VisionStatus::slotById(const QString &id) const
{
	for (const QJsonValue &v : _object.value("yuvalar").toArray()) {
		if (v.toObject().value("slot").toString() == id) { return v.toObject().toVariantMap(); }
	}

	return QVariantMap();
}

QVariantList VisionStatus::directionPixel() const
{
	for (const QJsonValue &v : _object.value("yuvalar").toArray()) {
		const QJsonObject slot = v.toObject();

		if (slot.value("slot").toString() != "pikselden_yon") { continue; }

		const QJsonArray uv = slot.value("input").toObject().value("uv").toArray();
		return uv.size() == 2 && uv[0].isDouble() && uv[1].isDouble() ? uv.toVariantList() : QVariantList();
	}

	return QVariantList();
}

int VisionStatus::playedFrame() const
{
	return _object.value("oynatma").toObject().value("kare_no").toInt(-1);
}

double VisionStatus::frameTime() const
{
	return _object.value("t_kare").toDouble(-1);
}


QVariantMap VisionStatus::shadowReturnLine(const QString &lastEvent)
{
	static const QString todo = QStringLiteral("Yön PX4'e gitmiyor; yeniden göndermek için PX4'e gönder → Active mode");

	// the chain accepted a request the interface did not send (vision_ayar kip golge in a terminal): "kip golge kabul: …"
	if (lastEvent.startsWith(QStringLiteral("kip golge"))) {
		return {{"text", QStringLiteral("Zincir shadow mode'a geçti: istek arayüzün dışından geldi (ör. terminalde "
						"vision_ayar). Yön PX4'e gitmiyor")},
			{"kind", 1}, {"wait", false}};
	}

	// the chain's event (Vision m12, dongu.py): "sim yeniden başladı: sim saati 812,4 s'den 0,6 s'ye döndü; önceki simin
	// kareleri …; active mode kapandı, …": the first part tells which sim; the rest is the chain's own advice, said here
	// in the interface's words
	static const QString simRestart = QStringLiteral("sim yeniden başladı");

	if (lastEvent.startsWith(simRestart)) {
		QString clock = lastEvent.mid(simRestart.size());
		clock = clock.startsWith(QStringLiteral(": ")) ? clock.mid(2).section(';', 0, 0).trimmed() : QString();
		return {{"text", QStringLiteral("Zincir shadow mode'a döndü: sim yeniden başladı")
					 + (clock.isEmpty() ? QString() : " (" + clock + ")") + ". " + todo},
			{"kind", 2}, {"wait", false}};
	}

	return {{"text", QStringLiteral("Zincir kendiliğinden shadow mode'a döndü (")
				 + (lastEvent.isEmpty() ? QStringLiteral("zincir nedenini söylemedi") : "zincirin son olayı: " + lastEvent)
				 + "). " + todo},
		{"kind", 2}, {"wait", true}};
}
