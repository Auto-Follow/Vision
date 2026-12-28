#include "flight_log.h"

#include "mavlink_decoder.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QtEndian>

#include <algorithm>
#include <cstring>

namespace
{
constexpr double DEG = 180.0 / M_PI;
constexpr double STEP_M = 2.0;             // QGC's TrajectoryPoints: a step shorter than this is not counted

// The tables below are constants, no static QHash: a worker left behind may read at the program's end, where that is destroyed.
int sizeOf(const QString &type)
{
	static constexpr struct { const char *name; int size; } SIZES[] = {{"int8_t", 1}, {"uint8_t", 1}, {"bool", 1}, {"char", 1},
		{"int16_t", 2}, {"uint16_t", 2}, {"int32_t", 4}, {"uint32_t", 4}, {"float", 4}, {"int64_t", 8}, {"uint64_t", 8},
		{"double", 8}};

	for (const auto &s : SIZES) {
		if (type == QLatin1String(s.name)) { return s.size; }
	}

	return 0;
}

struct Field { int offset{-1}; QString type; };
using Fields = QHash<QString, Field>;

// "name:type field;type[3] field;..." -> each field's place in a message; false: a type this reader does not know
bool fieldsOf(const QHash<QString, QString> &formats, const QString &name, Fields *fields, int *size, int depth = 0)
{
	const auto format = formats.constFind(name);

	if (format == formats.constEnd() || depth > 4) { return false; }

	int offset = 0;

	for (const QString &part : format->split(';', Qt::SkipEmptyParts)) {
		const int space = part.indexOf(' ');

		if (space < 0) { return false; }

		QString type = part.left(space);
		int count = 1;
		const int bracket = type.indexOf('[');

		if (bracket >= 0) {
			count = type.mid(bracket + 1, type.size() - bracket - 2).toInt();
			type = type.left(bracket);
		}

		int one = sizeOf(type);

		if (one == 0 && !fieldsOf(formats, type, nullptr, &one, depth + 1)) { return false; }

		if (fields) { fields->insert(part.mid(space + 1), Field{offset, type}); }

		offset += one * count;
	}

	*size = offset;
	return true;
}

template<typename T> T readLe(const uchar *p)
{
	return qFromLittleEndian<T>(p);
}

// one topic's messages: a field by its name, NAN when the message does not have it
struct Topic {
	enum Kind { OTHER, ATTITUDE, LOCAL, GLOBAL, HOME, BATTERY, STATUS, GPS, FOLLOW } kind{OTHER};
	Fields fields;

	double value(const uchar *data, int size, const QString &name, int index = 0) const
	{
		const auto field = fields.constFind(name);

		if (field == fields.constEnd()) { return NAN; }

		const int width = sizeOf(field->type), at = field->offset + index * width;

		if (width == 0 || at + width > size) { return NAN; }

		const uchar *p = data + at;

		if (field->type == "float") { return double(readLe<float>(p)); }

		if (field->type == "double") { return readLe<double>(p); }

		if (field->type == "uint64_t") { return double(readLe<quint64>(p)); }

		if (field->type == "int64_t") { return double(readLe<qint64>(p)); }

		if (field->type == "uint32_t") { return double(readLe<quint32>(p)); }

		if (field->type == "int32_t") { return double(readLe<qint32>(p)); }

		if (field->type == "uint16_t") { return double(readLe<quint16>(p)); }

		if (field->type == "int16_t") { return double(readLe<qint16>(p)); }

		return field->type == "int8_t" ? double(qint8(*p)) : double(*p);
	}
};

Topic::Kind kindOf(const QString &name)
{
	static constexpr struct { const char *name; Topic::Kind kind; } KINDS[] = {{"vehicle_attitude", Topic::ATTITUDE},
		{"vehicle_local_position", Topic::LOCAL}, {"vehicle_global_position", Topic::GLOBAL}, {"home_position", Topic::HOME},
		{"battery_status", Topic::BATTERY}, {"vehicle_status", Topic::STATUS}, {"sensor_gps", Topic::GPS}, {"auto_follow_status", Topic::FOLLOW}};

	for (const auto &k : KINDS) {
		if (name == QLatin1String(k.name)) { return k.kind; }
	}

	return Topic::OTHER;
}

// the last entry at or before t; nullptr: none
template<typename T> const T *at(const QVector<T> &track, double t)
{
	auto it = std::upper_bound(track.constBegin(), track.constEnd(), t, [](double x, const T &e) { return x < e.t; });
	return it == track.constBegin() ? nullptr : &*(it - 1);
}

template<typename T> const T *near(const QVector<T> &track, double t, double nearS = FlightLog::NEAR_S)
{
	const T *e = at(track, t);

	if (!e && !track.isEmpty() && track.first().t - t <= nearS) { return &track.first(); } // the log begins a moment later

	return e && t - e->t <= nearS ? e : nullptr;
}
}

QStringList FlightLog::filesIn(const QString &folder)
{
	QStringList files;

	for (int n = 1;; n++) {
		const QString file = folder + (n == 1 ? QStringLiteral("/px4.ulg") : QStringLiteral("/px4_%1.ulg").arg(n));

		if (!QFileInfo(file).isFile()) { return files; }

		files << file;
	}
}

FlightLog FlightLog::read(const QStringList &files)
{
	FlightLog log;

	if (files.isEmpty()) {
		log.problem = QStringLiteral("bu denemede PX4 kaydı (px4.ulg) yok");
		return log;
	}

	for (const QString &file : files) {
		if (!log.readFile(file) && log.problem.isEmpty()) {
			log.problem = QStringLiteral("PX4 kaydı okunamadı: %1").arg(QFileInfo(file).fileName());
		}
	}

	return log;
}

bool FlightLog::readFile(const QString &file)
{
	QFile f(file);

	if (!f.open(QIODevice::ReadOnly) || f.size() < 16) { return false; }

	// mapped, not copied: most of a log is topics that are stepped over
	const qint64 size = f.size();
	const uchar *data = f.map(0, size);
	static const uchar MAGIC[7] = {'U', 'L', 'o', 'g', 0x01, 0x12, 0x35};

	if (!data || std::memcmp(data, MAGIC, sizeof(MAGIC)) != 0) { return false; }

	QHash<QString, QString> formats;
	QHash<int, Topic> topics;                  // by msg_id
	double lastLat = NAN, lastLon = NAN;       // the last point counted for the flight distance
	double flown = global.isEmpty() ? 0 : global.last().flown;
	qint64 pos = 16;

	while (pos + 3 <= size) {
		const int length = readLe<quint16>(data + pos);
		const char type = char(data[pos + 2]);
		const uchar *body = data + pos + 3;

		if (pos + 3 + length > size) { break; }    // cut off (PX4 was killed): what came before it stays

		pos += 3 + length;

		if (type == 'F') {
			const QString text = QString::fromLatin1(reinterpret_cast<const char *>(body), length);
			const int colon = text.indexOf(':');

			if (colon > 0) { formats.insert(text.left(colon), text.mid(colon + 1)); }

			continue;
		}

		if (type == 'A' && length > 3) {
			const QString name = QString::fromLatin1(reinterpret_cast<const char *>(body + 3), length - 3);
			Topic topic;
			topic.kind = body[0] == 0 ? kindOf(name) : Topic::OTHER; // only the first instance, as the streams
			int whole = 0;

			if (topic.kind != Topic::OTHER && fieldsOf(formats, name, &topic.fields, &whole)) {
				topics.insert(readLe<quint16>(body + 1), topic);
			}

			continue;
		}

		if (type != 'D' || length < 10) {
			if (type == 0 || !strchr("BFIMPQARDLCSO", type)) { break; } // not a message: a damaged file

			continue;
		}

		const auto topic = topics.constFind(readLe<quint16>(body));

		if (topic == topics.constEnd()) { continue; }

		const uchar *d = body + 2;
		const int n = length - 2;
		const auto value = [&topic, d, n](const char *name, int index = 0) { return topic->value(d, n, QString::fromLatin1(name), index); };
		const double t = value("timestamp") / 1e6;

		switch (topic->kind) {
		case Topic::ATTITUDE: {
			if (!attitude.isEmpty() && t - attitude.last().t < ATTITUDE_EVERY_S) { break; }

			const double w = value("q", 0), x = value("q", 1), y = value("q", 2), z = value("q", 3);

			if (std::isnan(w + x + y + z)) { break; }

			// matrix::Eulerf(Quatf): what PX4's ATTITUDE stream sends
			const double yaw = std::atan2(2 * (w * z + x * y), 1 - 2 * (y * y + z * z)) * DEG;
			attitude.push_back({t, float(std::atan2(2 * (w * x + y * z), 1 - 2 * (x * x + y * y)) * DEG),
					    float(std::asin(std::clamp(2 * (w * y - z * x), -1.0, 1.0)) * DEG), float(yaw)});
			break;
		}

		case Topic::LOCAL: {
			if (!local.isEmpty() && t - local.last().t < OTHER_EVERY_S) { break; }

			const double vx = value("vx"), vy = value("vy");
			local.push_back({t, float(std::sqrt(vx * vx + vy * vy)), value("v_z_valid") > 0 ? float(-value("vz")) : 0.0f,
					 value("z_valid") > 0 ? float(value("z")) : NAN});
			break;
		}

		case Topic::GLOBAL: {
			if (!global.isEmpty() && t - global.last().t < OTHER_EVERY_S) { break; }

			const double lat = value("lat"), lon = value("lon");

			if (std::isnan(lat) || std::isnan(lon)) { break; }

			// QGC's flight distance (MavlinkDecoder::qgcCoordinate): while armed, in steps longer than 2 m
			if (!armed.isEmpty() && armed.last().armed) {
				const double step = std::isnan(lastLat) ? 0 : MavlinkDecoder::qgcDistance(lastLat, lastLon, lat, lon);

				if (std::isnan(lastLat) || step > STEP_M) {
					flown += step;
					lastLat = lat;
					lastLon = lon;
				}
			}

			global.push_back({t, lat, lon, flown});
			break;
		}

		case Topic::HOME: {
			const bool place = value("valid_hpos") > 0, height = value("valid_alt") > 0;
			home.push_back({t, place ? value("lat") : NAN, place ? value("lon") : NAN, height ? float(value("z")) : NAN});
			break;
		}

		case Topic::BATTERY: {
			if (!battery.isEmpty() && t - battery.last().t < OTHER_EVERY_S) { break; }

			const bool connected = value("connected") > 0;
			const int warning = int(value("warning"));
			battery.push_back({t, connected ? float(std::round(value("remaining") * 100)) : NAN,
					   connected ? float(value("voltage_v")) : NAN, connected ? float(value("current_a")) : NAN,
					   warning >= 0 && warning <= 6 ? warning + 1 : 0}); // BATTERY_STATUS.hpp: the same order, one more
			break;
		}

		case Topic::STATUS: {
			const bool now = int(value("arming_state")) == 2; // vehicle_status_s::ARMING_STATE_ARMED
			const double since = value("armed_time") / 1e6;

			if (!armed.isEmpty() && armed.last().armed == now && (!now || std::abs(armed.last().since - since) < 0.001)) { break; }

			if (now) { // an arm starts the distance from 0, as QGC does
				flown = 0;
				lastLat = lastLon = NAN;
			}

			armed.push_back({t, now, now ? since : 0, now && armed.isEmpty() && t - since > NEAR_S});
			break;
		}

		case Topic::GPS: {
			if (!gps.isEmpty() && t - gps.last().t < OTHER_EVERY_S) { break; }

			const double hdop = value("hdop");
			gps.push_back({t, {int(value("fix_type")), int(value("satellites_used")), hdop > 0 ? hdop : NAN}});
			break;
		}

		case Topic::FOLLOW: {
			const double state = value("state");

			if (!std::isnan(state) && (follow.isEmpty() || follow.last().state != int(state))) { follow.push_back({t, int(state)}); }

			break;
		}

		case Topic::OTHER: break;
		}
	}

	return true;
}

QVariantMap FlightLog::valuesAt(double t) const
{
	const Attitude *a = near(attitude, t);
	const Local *l = near(local, t);
	const Global *g = near(global, t);
	const Battery *b = near(battery, t);

	if (!a && !l && !b) { return {}; }

	const Home *h = at(home, t);
	const auto number = [](double v, int decimals) {
		const QString text = MavlinkDecoder::qgcNumber(v, decimals);
		return QVariantMap{{"has", !text.isEmpty()}, {"text", text}, {"value", std::isnan(v) ? 0.0 : v}};
	};
	QVariantMap m;
	m["groundSpeed"] = number(l ? double(l->speed) : NAN, 1);
	m["climbRate"] = number(l ? double(l->climb) : NAN, 1);
	m["altitude"] = number(l ? double(h && !std::isnan(h->down) ? h->down - l->down : -l->down) : NAN, 1);
	m["homeDistance"] = number(g && h && !std::isnan(h->lat) ? MavlinkDecoder::qgcDistance(g->lat, g->lon, h->lat, h->lon) : NAN, 1);
	m["pitch"] = number(a ? double(a->pitch) : NAN, 1);
	m["roll"] = number(a ? double(a->roll) : NAN, 1);
	m["homeSeen"] = h != nullptr && !std::isnan(h->lat);

	// the flight time: since the arm; after a disarm it stands (QGC)
	double flight = NAN;
	bool cut = false;

	if (const Armed *now = at(armed, t)) {
		if (now->armed) {
			flight = t - now->since;
			cut = now->cut;
		} else if (now != armed.constBegin()) {
			flight = now->t - (now - 1)->since;
			cut = (now - 1)->cut;
		}
	}

	m["flightTime"] = QVariantMap{{"has", !std::isnan(flight)}, {"text", std::isnan(flight) ? QString() : MavlinkDecoder::qgcElapsed(std::max(0.0, flight))}};
	m["flightDistance"] = number(!std::isnan(flight) && g ? g->flown : NAN, 1);
	m["flownFromStart"] = cut;
	QVariantMap power = number(b ? double(b->percent) : NAN, 0);
	power["voltage"] = b ? MavlinkDecoder::qgcNumber(double(b->volt), 2) : QString();
	power["current"] = b ? MavlinkDecoder::qgcNumber(double(b->ampere), 2) : QString();
	power["chargeState"] = b ? b->state : 0;
	m["battery"] = power;
	const Gps *s = near(gps, t, GPS_NEAR_S);
	m["gps"] = s ? health::gpsValue(s->fix) : QVariantMap{{"has", false}};
	const Follow *f = at(follow, t);
	m["followState"] = f ? f->state : -1;
	m["attitude"] = QVariantMap{{"has", a != nullptr}, {"roll", a ? double(a->roll) : 0.0}, {"pitch", a ? double(a->pitch) : 0.0},
				    {"yaw", a ? double(a->yaw) : 0.0}};
	return m;
}
