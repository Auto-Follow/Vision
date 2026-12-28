#include "block_io.h"

#include "block_catalog.h"
#include "camera_source.h" // nowMs
#include "pipeline.h"      // slotIds, slotName, trNumber
#include "px4_bridge.h"
#include "sim_blocks.h"
#include "vision_status_source.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
constexpr double DIRECTION_TOLERANCE = 1e-3; // the chain's YON_TOLERANSI
constexpr int TEXT_MAX = 90;                 // [characters] a live value's text

bool isNull(const QVariant &v)
{
	return !v.isValid() || v.isNull();
}

bool isNumber(const QVariant &v)
{
	switch (int(v.type())) {
	case QMetaType::Double:
	case QMetaType::Float:
	case QMetaType::Int:
	case QMetaType::UInt:
	case QMetaType::LongLong:
	case QMetaType::ULongLong:
		return true;

	default:
		return false;
	}
}

bool isList(const QVariant &v)
{
	return v.type() == QVariant::List || v.type() == QVariant::StringList;
}

double numberOr(const QVariantMap &map, const char *key, double otherwise)
{
	const QVariant v = map.value(key);
	return isNumber(v) ? v.toDouble() : otherwise;
}

QString cut(const QString &text)
{
	return text.size() > TEXT_MAX ? text.left(TEXT_MAX - 1) + QStringLiteral("…") : text;
}

QString number(double v)
{
	if (!std::isfinite(v)) { return std::isnan(v) ? QStringLiteral("NaN") : v > 0 ? QStringLiteral("∞") : QStringLiteral("-∞"); }

	if (std::fabs(v) < 1e9 && v == std::floor(v)) { return QString::number(qint64(v)); }

	QString text = trNumber(v, std::fabs(v) < 1 ? 3 : std::fabs(v) < 100 ? 2 : 1);

	while (text.endsWith('0')) { text.chop(1); } // 0,360 -> 0,36; 1,50 -> 1,5

	if (text.endsWith(',')) { text.chop(1); }

	return text;
}

QString listMisfit(const QString &name, const QVariant &value, int length, double norm)
{
	if (!isList(value)) { return QStringLiteral("%1 liste olmalı, gelen: %2").arg(name, BlockIo::valueText(value)); }

	const QVariantList list = value.toList();

	if (length >= 0 && list.size() != length) { return QStringLiteral("%1 %2 değer olmalı, gelen %3").arg(name).arg(length).arg(list.size()); }

	if (std::isnan(norm)) { return QString(); }

	double sum = 0;

	for (const QVariant &x : list) {
		if (!isNumber(x)) { return QStringLiteral("%1 sayı olmalı, gelen: %2").arg(name, BlockIo::valueText(value)); }

		if (!std::isfinite(x.toDouble())) { return QStringLiteral("%1 sonlu olmalı, gelen: %2").arg(name, BlockIo::valueText(value)); }

		sum += x.toDouble() * x.toDouble();
	}

	const double size = std::sqrt(sum);
	return std::fabs(size - norm) >= DIRECTION_TOLERANCE ? QStringLiteral("%1 uzunluğu %2 olmalı, gelen %3")
	       .arg(name, number(norm), trNumber(size, 4)) : QString();
}

int lengthOf(const QVariantMap &map)
{
	return isNumber(map.value("len")) ? map.value("len").toInt() : -1;
}

double normOf(const QVariantMap &map)
{
	return numberOr(map, "norm", std::numeric_limits<double>::quiet_NaN());
}

QString recordMisfit(const QVariantMap &end, const QVariant &record)
{
	if (end.contains("len") || end.contains("norm")) {
		const QString why = listMisfit(QStringLiteral("değer"), record, lengthOf(end), normOf(end));

		if (!why.isEmpty()) { return why; }
	}

	for (const QVariant &item : end.value("fields").toList()) {
		const QVariantMap field = item.toMap();

		if (!field.contains("key")) { continue; } // not in the live message (the card says so)

		const QString name = field.value("name").toString();
		bool found = false;
		const QVariant x = BlockIo::valueAt(record, field.value("key").toString(), &found);

		if (!found) { return QStringLiteral("%1 yok").arg(name); }

		if (isNull(x)) { continue; } // empty is allowed: no value this time

		if (field.contains("len") || field.contains("norm")) {
			const QString why = listMisfit(name, x, lengthOf(field), normOf(field));

			if (!why.isEmpty()) { return why; }
		}

		if (!field.contains("min") && !field.contains("max")) { continue; }

		const QVariantList values = isList(x) ? x.toList() : QVariantList{x};

		for (const QVariant &y : values) {
			if (isNull(y)) { continue; }

			if (!isNumber(y)) { return QStringLiteral("%1 sayı olmalı, gelen: %2").arg(name, BlockIo::valueText(y)); }

			const double v = y.toDouble();

			if (!std::isfinite(v)) { return QStringLiteral("%1 sonlu olmalı, gelen: %2").arg(name, number(v)); }

			if (field.contains("min") && v < field.value("min").toDouble()) {
				return QStringLiteral("%1 en az %2 olmalı, gelen %3").arg(name, number(field.value("min").toDouble()), number(v));
			}

			if (field.contains("max") && v > field.value("max").toDouble()) {
				return QStringLiteral("%1 en çok %2 olmalı, gelen %3").arg(name, number(field.value("max").toDouble()), number(v));
			}
		}
	}

	return QString();
}

QString sourceSlot(const QVariant &source)
{
	return source.type() == QVariant::Map ? source.toMap().value("slot").toString() : source.toString();
}

QString nameOf(const QString &slot, const QVariantMap &cards)
{
	const QString name = cards.value(slot).toMap().value("name").toString();

	if (!name.isEmpty()) { return name; }

	return Pipeline::slotIds().contains(slot) ? Pipeline::slotName(slot) : slot;
}

// the name of an end's data and how it travels (labelOf's texts), of an end already chosen
QVariantMap labelOfEnd(QVariantMap end, const QString &side, const QVariantMap &cards, double hz)
{
	const bool own = end.contains("live") || end.contains("no_live") || end.contains("fields");

	// an input with no name and no format of its own: the output it comes from (the same rule as its format in ends())
	if (side == "input" && end.value("signal").toString().isEmpty() && !own) {
		for (const QVariant &source : end.value("from").toList()) {
			const QString from = sourceSlot(source);

			if (cards.contains(from)) {
				end = cards.value(from).toMap().value("output").toMap();
				break;
			}
		}
	}

	const QString signal = end.value("signal").toString().trimmed();

	if (signal.isEmpty()) {
		return QVariantMap{{"signal", QString()}, {"link", QString()}, {"linkReal", QString()}, {"label", QString()}, {"labelReal", QString()}};
	}

	const QString link = end.value("link").toString().trimmed(), real = end.value("link_real").toString().trimmed();
	const QString rate = hz > 0 ? QStringLiteral(" · %1 Hz").arg(number(hz)) : QString();
	const auto join = [&signal, &rate](const QString & carrier) {
		return signal + (carrier.isEmpty() ? QString() : QStringLiteral(" · ") + carrier) + rate;
	};
	return QVariantMap{{"signal", signal}, {"link", link}, {"linkReal", real}, {"label", join(link)},
		{"labelReal", real.isEmpty() ? QString() : join(real)}};
}

// the cards in the catalogue's order (their "order")
QStringList ordered(const QVariantMap &cards)
{
	QStringList ids = cards.keys();
	std::stable_sort(ids.begin(), ids.end(), [&cards](const QString & a, const QString & b) {
		return cards.value(a).toMap().value("order").toDouble() < cards.value(b).toMap().value("order").toDouble();
	});
	return ids;
}

QString sourceTextOf(const QString &slot)
{
	if (Pipeline::slotIds().indexOf(slot) >= 0 && Pipeline::slotIds().indexOf(slot) < 6) {
		return QStringLiteral("Vision zincirinin durum mesajı"); // its port: liveSources, from the one listened on
	}

	if (slot == "takip_modu" || slot == "dron") { return QStringLiteral("PX4 köprüsünün mesajı (sim_px4_kopru)"); }

	if (slot == "rota") { return QStringLiteral("insan eklentisinin (InsanHareket) /auto_follow/sim_durum mesajı"); }

	const QString program = SimBlocks::programOf(slot);
	return program.isEmpty() ? QString() : program + QStringLiteral("'ın /auto_follow/sim_durum mesajı");
}

// a part of the path is null as a whole ("input": null: the chain did not call the block this frame; "auto_follow": null:
// the follow mode does not run): everything in it is empty, the place is not missing
bool emptyOnTheWay(const QVariant &root, const QString &path)
{
	const QStringList parts = path.split('.');

	for (int n = 1; n < parts.size(); n++) {
		bool found = false;
		const QVariant part = BlockIo::valueAt(root, parts.mid(0, n).join('.'), &found);

		if (!found) { return false; }

		if (isNull(part)) { return true; }
	}

	return false;
}

// the live value of an end in a slot's message: found, value, has (found and not null)
struct Live {
	bool found{false};
	QVariant value;
	bool has{false};
	bool records{false};
	bool messageThere{false};
};

Live liveOf(const QVariantMap &end, const IoSource *source)
{
	Live l;
	QString path = end.value("live").toString();
	l.records = path.endsWith(".*");

	if (l.records) { path.chop(2); }

	l.messageThere = source != nullptr && !source->root.isEmpty();

	if (!l.messageThere || path.isEmpty()) { return l; }

	l.value = BlockIo::valueAt(source->root, path, &l.found);
	l.found = l.found || emptyOnTheWay(source->root, path);
	l.has = l.found && !isNull(l.value);
	return l;
}

// the measured rate of an end (its live path): its own when the source has one, else the rate of the slot's message.
// The bridge (rate not comparable) sends hz null when the topic of its rate is not in PX4's ULog stream: said so; a
// source that tells no rate otherwise says nothing of it
IoEndRate rateOf(const IoSource *source, const QString &livePath)
{
	if (source == nullptr) { return IoEndRate(); }

	const auto own = source->endRates.constFind(livePath);

	if (own != source->endRates.constEnd()) { return *own; }

	if (source->rateComparable) { return IoEndRate{source->hz, QString()}; }

	return IoEndRate{source->hz, source->hz >= 0 ? QStringLiteral("ULog akışının örneklemesi")
			 : QStringLiteral("köprü hız bildirmiyor: topic'i PX4'ün ULog akışında yok")};
}

// the lamp's word: a message that comes with an empty value says what is empty when the card has a word for it
// (lamp_empty: "hedef yok"); "yok" is a message that does not come, or the last frame's while none comes
QString lampText(int fresh, const IoSource *source, const Live &live, const QVariantMap &end)
{
	const QString empty = end.value("lamp_empty").toString();
	const bool comes = source != nullptr && source->stalled.isEmpty() && source->ageMs >= 0 && source->ageMs <= BlockIo::STALE_MS;
	return fresh == BlockIo::Missing && comes && live.found && !live.has && !empty.isEmpty() ? empty : BlockIo::freshText(fresh);
}

QString freshTip(double expectedHz, const IoSource *source, const Live &live, const QVariantMap &end)
{
	QStringList parts;
	const QString note = end.value("lamp_note").toString(); // the lamp follows something else than the data named

	if (!note.isEmpty()) { parts << QStringLiteral("lamba ") + note; }

	if (expectedHz > 0) { parts << QStringLiteral("beklenen %1/sn").arg(number(expectedHz)); }

	const IoEndRate rate = rateOf(source, end.value("live").toString());
	const QString how = rate.how.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(rate.how);

	if (rate.hz >= 0) {
		parts << QStringLiteral("ölçülen %1/sn").arg(trNumber(rate.hz, rate.hz < 10 ? 1 : 0)) + how;
	} else if (!rate.how.isEmpty()) {
		parts << QStringLiteral("ölçülen —") + how;
	}

	if (source != nullptr && source->ageMs >= 0 && live.messageThere) { parts << QStringLiteral("%1 ms önce").arg(qint64(std::lround(source->ageMs))); }

	if (source != nullptr && live.messageThere && !source->stalled.isEmpty()) { parts << source->stalled; }

	if (live.found && !live.has) {
		const QString empty = end.value("empty").toString();
		parts << (empty.isEmpty() ? QStringLiteral("değer boş") : QStringLiteral("boş: ") + empty);
	}

	if (!live.messageThere) { parts << QStringLiteral("mesaj gelmiyor"); }

	return parts.join(QStringLiteral(" · "));
}
}

BlockIo::BlockIo(BlockCatalog *catalog, VisionStatusSource *vision, SimBlocks *sim, Px4Bridge *bridge, QObject *parent)
	: QObject(parent), _catalog(catalog), _vision(vision), _sim(sim), _bridge(bridge)
{
}

QVariant BlockIo::valueAt(const QVariant &root, const QString &path, bool *found)
{
	QVariant value = root;

	for (const QString &part : path.split('.')) {
		if (value.type() == QVariant::Map) {
			const QVariantMap map = value.toMap();
			const auto it = map.constFind(part);

			if (it == map.constEnd()) { *found = false; return QVariant(); }

			value = *it;
		} else if (isList(value)) {
			const QVariantList list = value.toList();
			bool ok = false;
			const int i = part.toInt(&ok);

			if (!ok || part.startsWith('+') || part.startsWith('-') || i < 0 || i >= list.size()) { *found = false; return QVariant(); }

			value = list[i];
		} else {
			*found = false;
			return QVariant();
		}
	}

	*found = true;
	return value;
}

QString BlockIo::misfit(const QVariantMap &end, const QVariant &value)
{
	if (isNull(value)) { return QString(); }

	QVariantList records{value};

	if (end.value("live").toString().endsWith(".*")) {
		if (!isList(value)) { return QStringLiteral("kayıt listesi olmalı, gelen: %1").arg(valueText(value)); }

		records = value.toList();
	}

	for (int i = 0; i < records.size(); i++) {
		const QString why = recordMisfit(end, records[i]);

		if (!why.isEmpty()) { return records.size() > 1 ? QStringLiteral("%1. kayıt: %2").arg(i + 1).arg(why) : why; }
	}

	return QString();
}

int BlockIo::freshness(bool hasValue, double ageMs, double hz, double expectedHz, double reportMs, bool rateComparable)
{
	if (!hasValue || ageMs < 0 || ageMs > STALE_MS || (hz >= 0 && hz == 0)) { return Missing; }

	const double period = expectedHz > 0 ? 1000.0 / expectedHz : 0;

	if (ageMs > std::max({3 * period, 1.5 * reportMs, 300.0})) { return Late; }

	if (rateComparable && expectedHz > 0 && hz >= 0 && hz < 0.5 * expectedHz) { return Late; }

	return Coming;
}

QString BlockIo::freshText(int fresh)
{
	switch (fresh) {
	case Coming: return QStringLiteral("geliyor");

	case Late: return QStringLiteral("gecikiyor");

	case Missing: return QStringLiteral("yok");

	default: return QString();
	}
}

QString BlockIo::valueText(const QVariant &value)
{
	if (isNull(value)) { return QStringLiteral("—"); }

	if (value.type() == QVariant::Bool) { return value.toBool() ? QStringLiteral("evet") : QStringLiteral("hayır"); }

	if (isNumber(value)) { return number(value.toDouble()); }

	if (isList(value)) {
		const QVariantList list = value.toList();
		const bool flat = list.size() <= 8 && std::all_of(list.begin(), list.end(), [](const QVariant & x) {
			return !isList(x) && x.type() != QVariant::Map;
		});

		if (!flat) { return QStringLiteral("%1 öğe").arg(list.size()); }

		QStringList parts;

		for (const QVariant &x : list) { parts << valueText(x); }

		return cut(QStringLiteral("(") + parts.join(QStringLiteral(" · ")) + QStringLiteral(")"));
	}

	if (value.type() == QVariant::Map) {
		const QVariantMap map = value.toMap();
		QStringList parts;

		for (auto it = map.begin(); it != map.end(); ++it) {
			const bool nested = it.value().type() == QVariant::Map;
			parts << it.key() + QStringLiteral(" ") + (nested ? QStringLiteral("{…}") : valueText(it.value()));
		}

		return cut(parts.join(QStringLiteral(" · ")));
	}

	return cut(value.toString());
}

QVariantList BlockIo::peersOf(const QString &slot, const QString &side, const QVariantMap &cards)
{
	QVariantList peers;
	auto peer = [&cards](const QString & other, const QVariant & source) {
		const QVariantMap s = source.toMap();
		return QVariantMap{{"slot", other}, {"name", nameOf(other, cards)}, {"when", s.value("when").toString()},
			{"via", s.value("via").toString()}, {"known", cards.contains(other)}};
	};

	if (side == "input") {
		for (const QVariant &source : cards.value(slot).toMap().value("input").toMap().value("from").toList()) {
			peers << peer(sourceSlot(source), source);
		}

		return peers;
	}

	for (const QString &other : ordered(cards)) {
		for (const QVariant &source : cards.value(other).toMap().value("input").toMap().value("from").toList()) {
			if (sourceSlot(source) == slot) { peers << peer(other, source); }
		}
	}

	return peers;
}

QVariantMap BlockIo::runningInput(const QString &slot, const QVariantMap &cards, const QMap<QString, IoSource> &sources)
{
	const QVariantMap card = cards.value(slot).toMap();
	QVariantMap end = card.value("input").toMap();
	const QVariantMap root = sources.value(slot).root;
	// Vision's status carries the slot under "slot"; the bridge's and the sim's message is the slot's own
	const QString option = (root.contains("yuvalar") ? root.value("slot").toMap() : root).value("option").toString();

	if (option.isEmpty()) { return end; }

	for (const QVariant &item : card.value("options").toList()) {
		const QVariantMap o = item.toMap();

		if (o.value("option").toString() != option || !o.contains("input")) { continue; }

		const QVariantMap own = o.value("input").toMap();
		QStringList replaced{"signal", "link", "link_real"};

		if (own.contains("from")) { // other data: the card's own format is not its format
			replaced << "carrier" << "hz" << "rule" << "live" << "no_live" << "empty" << "len" << "norm" << "fields";
		}

		for (const QString &key : replaced) { end.remove(key); }

		for (auto it = own.begin(); it != own.end(); ++it) { end[it.key()] = it.value(); }

		const QVariantList from = own.value("from").toList();

		if (!from.isEmpty() && own.contains("link_replay") && sources.value(sourceSlot(from.first())).recorded) {
			end["link"] = own.value("link_replay");
		}

		break;
	}

	return end;
}

QVariantMap BlockIo::labelOf(const QString &slot, const QString &side, const QVariantMap &cards, double hz)
{
	return labelOfEnd(cards.value(slot).toMap().value(side).toMap(), side, cards, hz);
}

QStringList BlockIo::edgeProblems(const QVariantMap &cards)
{
	QStringList problems;

	for (const QString &slot : ordered(cards)) {
		const QVariantMap input = cards.value(slot).toMap().value("input").toMap();

		for (const QVariant &source : input.value("from").toList()) {
			const QString from = sourceSlot(source);

			if (!cards.contains(from)) { continue; } // the other repository's catalogue may not be here

			const QString made = cards.value(from).toMap().value("output").toMap().value("kind").toString(),
				      taken = input.value("kind").toString();

			if (made != taken && source.toMap().value("via").toString().isEmpty()) {
				problems << QStringLiteral("%1 → %2: tür uyuşmuyor (%3 çıkıyor, %4 bekleniyor) ve dönüşümü (via) yazılı değil; Autopilot ile Vision'ın sürümleri farklı olabilir")
					 .arg(nameOf(from, cards), nameOf(slot, cards), made, taken);
			}
		}
	}

	return problems;
}

QVariantList BlockIo::ends(const QString &slot, const QVariantMap &cards, const QMap<QString, IoSource> &sources)
{
	const QVariantMap card = cards.value(slot).toMap();
	QVariantList out;

	if (card.isEmpty()) { return out; }

	// a card of before (input and output with kind and text only): the card shows its old line
	static const QStringList FORMAT_KEYS = {"from", "carrier", "hz", "rule", "live", "no_live", "fields"};
	const auto described = [&card](const char *side) {
		const QVariantMap end = card.value(side).toMap();
		return std::any_of(FORMAT_KEYS.begin(), FORMAT_KEYS.end(), [&end](const QString & k) { return end.contains(k); });
	};

	if (!described("input") && !described("output")) { return out; }

	const QStringList problems = edgeProblems(cards);

	for (const QString &side : {QStringLiteral("input"), QStringLiteral("output")}) {
		const QVariantMap end = side == "input" ? runningInput(slot, cards, sources) : card.value(side).toMap();
		QVariantMap e{{"side", side}, {"title", side == "input" ? QStringLiteral("GİRDİ") : QStringLiteral("ÇIKTI")},
			{"kind", end.value("kind")}, {"text", end.value("text")}, {"peers", peersOf(slot, side, cards)}};
		// an input without a format of its own shows the format of the block it comes from (the arrow's format)
		QVariantMap format = end;
		QString formatSlot = slot;
		const bool own = end.contains("live") || end.contains("no_live") || end.contains("fields");

		if (side == "input" && !own) {
			for (const QVariant &source : end.value("from").toList()) {
				const QString from = sourceSlot(source);

				if (cards.contains(from)) {
					format = cards.value(from).toMap().value("output").toMap();
					formatSlot = from;
					e["formatFrom"] = from;
					e["formatFromName"] = nameOf(from, cards);
					break;
				}
			}
		}

		const double expectedHz = numberOr(format, "hz", -1);
		const QVariantMap label = labelOfEnd(end, side, cards, expectedHz);

		for (auto it = label.begin(); it != label.end(); ++it) { e[it.key()] = it.value(); }

		e["carrier"] = format.value("carrier").toString();
		e["rule"] = format.value("rule").toString();
		e["empty"] = format.value("empty").toString();
		e["expectedHz"] = expectedHz;
		const auto found = sources.constFind(formatSlot);
		const IoSource *source = found != sources.constEnd() ? &found.value() : nullptr;
		e["source"] = source != nullptr && !source->source.isEmpty() ? source->source : sourceTextOf(formatSlot);
		const Live live = format.contains("live") ? liveOf(format, source) : Live();
		const QVariant record = live.records ? (isList(live.value) && !live.value.toList().isEmpty() ? live.value.toList().first() : QVariant())
					: live.value;
		QVariantList fields;
		QStringList summary; // "u 1136 px · v 587 px": the card's short line
		bool keyed = false;

		for (const QVariant &item : format.value("fields").toList()) {
			const QVariantMap f = item.toMap();
			const bool inMessage = f.contains("key");
			keyed = keyed || inMessage;
			QString value;

			if (!inMessage) {
				value = QStringLiteral("mesajda yok");
			} else if (live.has && !isNull(record)) {
				bool found = false;
				const QVariant v = valueAt(record, f.value("key").toString(), &found);
				value = found ? valueText(v) : QStringLiteral("yok (beklenen alan gelmedi)");
				const QString unit = f.value("unit").toString();
				// "evet / hayır", "1 / 0": the values it may have, not a unit; the value says which ("evet")
				const bool listsValues = unit.contains(QStringLiteral(" / "));
				summary << f.value("name").toString() + ' ' + value + (unit.isEmpty() || unit == "-" || listsValues ? QString() : ' ' + unit);
			}

			fields << QVariantMap{{"name", f.value("name")}, {"unit", f.value("unit")}, {"what", f.value("what")},
				{"value", value}, {"inMessage", inMessage}};
		}

		e["fields"] = fields;
		e["records"] = live.records && isList(live.value) ? live.value.toList().size() : -1;
		e["hasValue"] = live.has;
		e["measuredHz"] = rateOf(source, format.value("live").toString()).hz;
		e["ageMs"] = source != nullptr && live.messageThere ? source->ageMs : -1;
		e["stalled"] = source != nullptr && live.messageThere ? source->stalled : QString();
		QString liveText, fitText;
		int fit = -1, fresh = NoLamp;

		if (format.contains("no_live")) {
			liveText = QStringLiteral("canlı değer yok: ") + format.value("no_live").toString();
		} else if (!format.contains("live")) {
			liveText = QStringLiteral("kartta canlı değerin yeri (live) yazılı değil");
		} else {
			fresh = freshness(live.has, source != nullptr ? source->ageMs : -1, source != nullptr ? source->hz : -1, expectedHz,
					  source != nullptr ? source->reportMs : 0, source == nullptr || source->rateComparable);

			if (source != nullptr && source->recorded) {
				liveText = QStringLiteral("kayıttan okunur: canlı değer yok");
				fresh = NoLamp;
			} else if (!live.messageThere) {
				liveText = QStringLiteral("mesaj gelmiyor: ") + e["source"].toString();
			} else if (!live.found) {
				liveText = QStringLiteral("mesajda yok: ") + format.value("live").toString();
				fit = 0;
				fitText = QStringLiteral("biçim uymuyor: kartın yazdığı yer (%1) mesajda yok").arg(format.value("live").toString());
			} else if (!live.has) {
				const QString empty = format.value("empty").toString();
				liveText = empty.isEmpty() ? QStringLiteral("boş (değer yok)") : QStringLiteral("boş: ") + empty;
				fit = 1;
				fitText = QStringLiteral("boş değer: biçime uyar");
			} else {
				if (live.records) {
					const int n = live.value.toList().size();
					liveText = n == 0 ? (format.value("empty").toString().isEmpty() ? QStringLiteral("liste boş") : format.value("empty").toString())
						   : QStringLiteral("%1 kayıt · ilki aşağıda").arg(n);
				} else if (!keyed) {
					liveText = valueText(live.value);
				}

				const QString why = misfit(format, live.value);
				fit = why.isEmpty() ? 1 : 0;
				fitText = why.isEmpty() ? QStringLiteral("biçim uygun") : QStringLiteral("biçim uymuyor: ") + why;
			}
		}

		e["liveText"] = liveText;
		e["summary"] = live.has && !summary.isEmpty() ? (live.records ? QStringLiteral("%1 kayıt · ilki: ").arg(live.value.toList().size()) : QString())
			       + summary.join(QStringLiteral(" · ")) : liveText;
		e["fit"] = fit;
		e["fitText"] = fitText;
		e["fresh"] = fresh;
		e["freshText"] = lampText(fresh, source, live, format);
		e["freshTip"] = fresh == NoLamp ? QString() : freshTip(expectedHz, source, live, format);
		QStringList notes;

		if (side == "input") {
			const QString me = nameOf(slot, cards);

			for (const QString &p : problems) {
				if (p.contains(QStringLiteral("→ ") + me + QStringLiteral(":"))) { notes << p; }
			}
		}

		e["note"] = notes.join('\n');
		out << e;
	}

	return out;
}

QVariantList BlockIo::arrowStates(const QVariantMap &cards, const QMap<QString, IoSource> &sources)
{
	QVariantList states;
	const QStringList &ids = Pipeline::slotIds();

	for (int i = 0; i + 1 < ids.size(); i++) {
		const QVariantMap made = cards.value(ids[i]).toMap().value("output").toMap(),
				  taken = cards.value(ids[i + 1]).toMap().value("input").toMap();
		const bool atNext = taken.contains("live");
		const QVariantMap end = atNext ? taken : made;
		const QString slot = atNext ? ids[i + 1] : ids[i];
		// what it carries: the next block's input's name, else the previous block's output's
		QVariantMap label = labelOf(ids[i + 1], "input", cards);

		if (label.value("signal").toString().isEmpty()) { label = labelOf(ids[i], "output", cards); }

		QVariantMap names{{"label", label.value("label")}, {"labelReal", label.value("labelReal")}};
		// the next block's running option takes other data (its input comes from another block): said under the arrow's own
		const QVariantMap running = runningInput(ids[i + 1], cards, sources);

		if (running.value("from") != taken.value("from")) {
			const QVariantMap takes = labelOfEnd(running, "input", cards, -1);

			for (const QString &key : {QStringLiteral("label"), QStringLiteral("labelReal")}) {
				const QString carried = names.value(key).toString();
				QString other = takes.value(key).toString();

				if (other.isEmpty()) { other = takes.value("label").toString(); }

				if (carried.isEmpty() || other.isEmpty()) { continue; } // no name written: the arrow's text as it is

				names[key] = carried + QStringLiteral("\nkullanılmıyor: %1 şu an bunu alıyor: %2").arg(nameOf(ids[i + 1], cards), other);
			}
		}


		if (!end.contains("live")) {
			states << QVariantMap{{"fresh", int(NoLamp)}, {"freshText", QString()}, {"freshTip", QString()}, {"label", names["label"]},
				{"labelReal", names["labelReal"]}};
			continue;
		}

		const auto found = sources.constFind(slot);
		const IoSource *source = found != sources.constEnd() ? &found.value() : nullptr;
		const Live live = liveOf(end, source);
		const double expectedHz = numberOr(end, "hz", numberOr(made, "hz", -1));
		const int fresh = freshness(live.has, source != nullptr ? source->ageMs : -1, source != nullptr ? source->hz : -1, expectedHz,
					    source != nullptr ? source->reportMs : 0, source == nullptr || source->rateComparable);
		states << QVariantMap{{"fresh", fresh}, {"freshText", lampText(fresh, source, live, end)},
			{"freshTip", freshTip(expectedHz, source, live, end)},
			{"label", names["label"]}, {"labelReal", names["labelReal"]}};
	}

	return states;
}

QVariantList BlockIo::withFreshness(const QVariantList &arrows, const QVariantList &states)
{
	QVariantList out = arrows;

	for (int i = 0; i < out.size() && i < states.size(); i++) {
		QVariantMap arrow = out[i].toMap();
		const QVariantMap state = states[i].toMap();

		for (auto it = state.begin(); it != state.end(); ++it) { arrow[it.key()] = it.value(); }

		out[i] = arrow;
	}

	return out;
}

QMap<QString, IoSource> BlockIo::liveSources(double nowMs) const
{
	QMap<QString, IoSource> sources;

	// the port is the one listened on (--durum-port; 5610 by default), not one written here (the live sim of 13.12: 27643)
	const QString visionText = _vision != nullptr ? QStringLiteral("Vision zincirinin durum mesajı (UDP %1)").arg(_vision->port()) : QString();
	const bool visionLive = _vision != nullptr && _vision->lastMs() > 0 && nowMs - _vision->lastMs() < VisionStatusSource::LIVE_MS;

	// none came, or the chain stopped and left its last status in VisionStatusSource: its six slots have no message and
	// the cards say "mesaj gelmiyor" with the port, as those of the bridge and of the sim do (a paused chain still sends
	// it every second)
	if (_vision != nullptr && !visionLive) {
		for (int i = 0; i < 6; i++) {
			IoSource s;
			s.source = visionText;
			sources[Pipeline::slotIds()[i]] = s;
		}
	}

	if (visionLive) {
		if (_vision->lastMs() != _packetMs) {
			_packet = _vision->packet();
			_packetMs = _vision->lastMs();
		}

		const QVariantMap &packet = _packet;
		const QString &text = visionText;
		// the sim paused (or the camera stopped): the chain gets no frame but sends its status every second, so it is
		// live; its slots' rates (the last 2 s) are null. A chain that tells its frame rate (kare_kaynagi has "hz") and
		// tells null gets no frame: every slot's values are the last frame's (rate 0, the lamp "yok"). A chain that
		// tells no rate, and a playback (paused on purpose), are as before; a slot of its own with a null rate while
		// frames come (pikselden_yon without a target) is the frame's empty value, not this
		QVariantMap frames;

		for (const QVariant &item : packet.value("yuvalar").toList()) {
			if (item.toMap().value("slot").toString() == "kare_kaynagi") { frames = item.toMap(); }
		}

		const bool noFrame = packet.value("oynatma").type() != QVariant::Map && frames.contains("hz") && frames.value("hz").isNull();

		for (const QVariant &item : packet.value("yuvalar").toList()) {
			const QVariantMap slotMap = item.toMap();
			IoSource s;
			s.root = packet;
			s.root["slot"] = slotMap;
			s.ageMs = nowMs - _vision->lastMs();
			s.hz = noFrame ? 0 : numberOr(slotMap, "hz", -1);
			s.source = text;

			if (noFrame) { s.stalled = QStringLiteral("kare gelmiyor (son 2 sn): sim duraklamış ya da kamera durmuş; değerler son karenin"); }

			sources[slotMap.value("slot").toString()] = s;
		}

		// the chain plays a recorded trial: the sim's and the bridge's messages are of a sim that runs now, another flight;
		// its ground truth options read the trial's own record
		if (packet.value("oynatma").type() == QVariant::Map) {
			IoSource record;
			record.recorded = true;
			record.source = QStringLiteral("denemenin kaydı");
			sources["ground_truth"] = record;
			return sources;
		}
	}

	if (_sim != nullptr) {
		for (const QString &slot : {QStringLiteral("ground_truth"), QStringLiteral("kayit"), QStringLiteral("konum_kaynagi"), QStringLiteral("rota")}) {
			const QVariantMap message = _sim->message(slot, nowMs);

			if (message.isEmpty()) { continue; }

			IoSource s;
			s.root = message;
			s.ageMs = _sim->ageMs(slot, nowMs);
			s.hz = numberOr(message, "hz", -1);
			s.reportMs = 500;
			s.source = sourceTextOf(slot);

			// its hz is the rate of the FOLLOW_TARGET messages it sends (its output); a new position comes once every
			// --guncelleme s and its message does not tell when
			if (slot == "konum_kaynagi") { s.endRates["input"] = IoEndRate{-1, QStringLiteral("mesaj yeni konumun hızını taşımıyor")}; }

			sources[slot] = s;
		}
	}

	if (_bridge != nullptr) {
		for (const QString &slot : {QStringLiteral("takip_modu"), QStringLiteral("dron")}) {
			const QVariantMap message = _bridge->message(slot, nowMs);

			if (message.isEmpty()) { continue; }

			IoSource s;
			s.root = message;
			s.ageMs = _bridge->ageMs(slot, nowMs);
			s.hz = numberOr(message, "hz", -1);
			s.reportMs = 100;
			s.rateComparable = false; // the ULog stream's samples: the logger's own intervals, not the topic's rate
			s.source = sourceTextOf(slot);

			// Takip modu's hz is the follow mode's status (every cycle), Dron's the measured motion: not the rate of their
			// inputs. The AF_LOS that reach PX4: from their sequence number; the speed asked: not in the message
			if (slot == "takip_modu") {
				s.endRates["input"] = IoEndRate{_bridge->losRate(nowMs), QStringLiteral("AF_LOS sıra no'sunun artışından")};
			} else {
				s.endRates["input"] = IoEndRate{-1, QStringLiteral("mesaj hız isteğinin hızını taşımıyor")};
			}

			sources[slot] = s;
		}
	}

	return sources;
}

QVariantList BlockIo::endsOf(const QString &slot) const
{
	return ends(slot, _catalog != nullptr ? _catalog->cards() : QVariantMap(), liveSources(nowMs()));
}

QVariantList BlockIo::arrowsWithFreshness(const QVariantList &arrows) const
{
	return withFreshness(arrows, arrowStates(_catalog != nullptr ? _catalog->cards() : QVariantMap(), liveSources(nowMs())));
}

QStringList BlockIo::edgeProblemsOf() const
{
	return edgeProblems(_catalog != nullptr ? _catalog->cards() : QVariantMap());
}

QVariantMap BlockIo::endLabelOf(const QString &slot, const QString &side) const
{
	return labelOf(slot, side, _catalog != nullptr ? _catalog->cards() : QVariantMap());
}
