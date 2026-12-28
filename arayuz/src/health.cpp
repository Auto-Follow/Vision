#include "health.h"

#include <algorithm>
#include <functional>

namespace health
{
// --- link quality ---------------------------------------------------------------------------------------------------
int LinkQuality::count(Counters &c, int seq, double now)
{
	if (c.frames == 0) { c.recvSeq = quint8(seq); } // master: the first packet is taken as a duplicate of itself

	// every 5 s (checked only when a packet arrives) both counters * 0.8; float as in Mission Planner (C# float)
	if (std::isnan(c.decayTime) || c.decayTime + DECAY_PERIOD_S < now) {
		c.decayTime = now;
		c.lost = c.lost * DECAY_FACTOR;
		c.notLost = c.notLost * DECAY_FACTOR;
	}

	int counted = 0;
	const int delta = (seq - c.recvSeq) & 0xFF;
	const int behind = 0x100 - delta;
	const quint64 lateBit = behind <= LATE_WINDOW ? (quint64(1) << (behind - 1)) : 0;
	const bool shortGap = !std::isnan(c.lastValid) && (now - c.lastValid) < LATE_MAX_GAP_S;

	if (delta == 0) {
		counted = 0; // a duplicate seq (3DR radio): received, not lost
	} else if (lateBit != 0 && (c.mask & lateBit) == 0 && shortGap) {
		// a late packet fills a hole that was counted as lost when the newer one came
		c.mask |= lateBit;

		if (c.lost >= 1) { c.lost = c.lost - 1.0f; }

		c.latePackets++;
		counted = -1;
	} else {
		const int numLost = delta - 1;

		if (numLost != 0) {
			c.lost = c.lost + float(numLost);
			c.lostEvents++;
		}

		quint64 mask = delta < 64 ? (c.mask << delta) : 0;

		if (delta <= LATE_WINDOW) { mask |= quint64(1) << (delta - 1); }

		c.mask = mask;
		c.recvSeq = quint8(seq);
		counted = numLost;
	}

	c.notLost = c.notLost + 1.0f;
	c.lastValid = now;
	c.frames++;
	return counted;
}

int LinkQuality::onPacket(int sysId, int compId, int seq, double now)
{
	Sender &s = _senders[key(sysId, compId)];
	const int counted = count(s.all, seq, now);
	sortInto(s, seq, now);
	return counted;
}

// the sequence this frame continues (see health.h), and whether the sender is heard over two links
void LinkQuality::sortInto(Sender &s, int seq, double now)
{
	// what QGC's loss counts for this frame under the one link's key (MAVLinkProtocol.cc: a repeat is no loss)
	const int qgcLost = s.twoLinks || s.lastSeq < 0 || seq == s.lastSeq ? 0 : (seq - s.lastSeq - 1) & 0xFF;

	const double forget = s.twoLinks ? TIMEOUT_S : STREAM_FORGET_S;

	for (int k = int(s.streams.size()) - 1; k >= 0; k--) {
		if (now - s.streams[k].c.lastValid > forget) { s.streams.remove(k); }
	}

	int best = -1, bestScore = 0;

	for (int k = 0; k < s.streams.size(); k++) {
		const int delta = (seq - s.streams[k].c.recvSeq) & 0xFF;
		// a jump forward, then a repeat, then a late one; on a tie the sequence of the last frame
		const int score = delta == 0 ? 1 : delta <= STREAM_AHEAD ? delta : 0x100 - delta <= LATE_WINDOW ? STREAM_AHEAD + 0x100 - delta : -1;

		if (score >= 0 && (best < 0 || score < bestScore || (score == bestScore && s.streams[k].id == s.currentId))) {
			best = k;
			bestScore = score;
		}
	}

	const bool started = best < 0;

	if (started) { // a sequence of its own: another link, or one link after a long gap or a restart
		if (s.streams.size() >= STREAMS) {
			s.streams.remove(int(std::min_element(s.streams.cbegin(), s.streams.cend(), [](const Stream & a, const Stream & b) {
				return a.c.lastValid < b.c.lastValid;
			}) - s.streams.cbegin()));
		}

		s.streams.append(Stream{Counters{}, s.nextId++});
		best = int(s.streams.size()) - 1;
	}

	Stream &stream = s.streams[best];
	const double silence = started ? 0.0 : now - stream.c.lastValid;

	if (silence > LINK_HEARD_S) { stream.c = Counters{}; } // perhaps the other link's frame by now: not its old loss

	count(stream.c, seq, now);

	if (!started && s.currentId != 0 && stream.id != s.currentId && silence <= STREAM_FORGET_S) { s.returns << now; } // back to one heard before

	s.currentId = stream.id;

	while (!s.returns.isEmpty() && now - s.returns.first() > TWO_LINKS_WINDOW_S) { s.returns.removeFirst(); }

	if (!s.twoLinks && s.returns.size() >= TWO_LINKS_RETURNS) {
		s.twoLinks = true; // this frame already counts under its sequence's key (qgcKeyOfLast)

		for (Stream &each : s.streams) { each.c.lost = 0; } // counted while the two were still mixed

		for (const auto &l : s.qgcLost) { _forgiven += quint64(l.second); }

		s.qgcLost.clear();
	} else if (s.twoLinks && s.returns.isEmpty()) {
		s.twoLinks = false; // one link again: it goes on with its own counters, not the mix's; QGC's count anew
		s.all = stream.c;
		s.singleKey = s.nextId++;
		s.lastSeq = seq;
	} else if (!s.twoLinks) {
		s.lastSeq = seq;

		if (qgcLost > 0) { s.qgcLost << qMakePair(now, qgcLost); }

		while (!s.qgcLost.isEmpty() && now - s.qgcLost.first().first > TWO_LINKS_WINDOW_S) { s.qgcLost.removeFirst(); }
	}
}

quint64 LinkQuality::takeForgiven()
{
	const quint64 n = _forgiven;
	_forgiven = 0;
	return n;
}

int LinkQuality::qualityOf(const Counters &c, double now)
{
	if (c.notLost == 0) { return -1; }

	if (std::isnan(c.lastValid) || now - c.lastValid > TIMEOUT_S) { return 0; }

	// float / float, then * 100.0 in double; the cast truncates
	const float share = c.notLost / (c.notLost + c.lost);
	return std::min(int(double(share) * 100.0), 100);
}

int LinkQuality::quality(int sysId, int compId, double now) const
{
	const Counters *c = counters(sysId, compId, now);
	return c ? qualityOf(*c, now) : -1;
}

const Counters *LinkQuality::counters(int sysId, int compId, double now) const
{
	const auto found = _senders.constFind(key(sysId, compId));

	if (found == _senders.constEnd()) { return nullptr; }

	if (!found->twoLinks || found->streams.isEmpty()) { return &found->all; }

	const double at = std::isnan(now) ? found->all.lastValid : now;
	const Counters *best = nullptr;
	int bestQuality = -2;

	for (const Stream &stream : found->streams) {
		if (found->all.lastValid - stream.c.lastValid > LINK_HEARD_S) { continue; }

		const int q = qualityOf(stream.c, at);

		if (q > bestQuality) {
			best = &stream.c;
			bestQuality = q;
		}
	}

	return best;
}

int LinkQuality::links(int sysId, int compId) const
{
	const auto found = _senders.constFind(key(sysId, compId));
	return found == _senders.constEnd() ? 0 : found->twoLinks ? 2 : 1;
}

QVector<int> LinkQuality::linkQualities(int sysId, int compId, double now) const
{
	QVector<int> out;
	const auto found = _senders.constFind(key(sysId, compId));

	if (found == _senders.constEnd()) { return out; }

	if (!found->twoLinks) {
		out << qualityOf(found->all, now);
		return out;
	}

	for (const Stream &stream : found->streams) {
		if (now - stream.c.lastValid <= TIMEOUT_S && found->all.lastValid - stream.c.lastValid <= LINK_HEARD_S) {
			out << qualityOf(stream.c, now);
		}
	}

	std::sort(out.begin(), out.end(), std::greater<int>());
	return out;
}

int LinkQuality::qgcKeyOfLast(int sysId, int compId) const
{
	const auto found = _senders.constFind(key(sysId, compId));
	return found == _senders.constEnd() ? 0 : found->twoLinks ? found->currentId : found->singleKey;
}

int bars(int quality)
{
	return quality < 0 ? 0 : int(quality > 20) + int(quality > 50) + int(quality > 80);
}

bool cross(int quality) { return quality == 0; }

void QgcLoss::onPacket(int sysId, int compId, int seq, int link)
{
	received++;
	const qint64 k = LinkQuality::key(sysId, compId) | (qint64(link) << 16);
	int expected = seq;

	if (lastSeq.contains(k)) {
		if (seq == lastSeq.value(k)) { return; } // duplicate: received, not lost, last seq unchanged

		expected = (lastSeq.value(k) + 1) & 0xFF;
	}

	lost += quint64(seq >= expected ? seq - expected : seq + 256 - expected);
	lastSeq[k] = seq;
	runningPercent = (double(lost) / double(received + lost) * 100.0 + runningPercent) * 0.5;
}

// --- levels ---------------------------------------------------------------------------------------------------------
Level worst(std::initializer_list<Level> levels)
{
	Level out = None;

	for (Level l : levels) { out = std::max(out, l); }

	return out;
}

QString levelName(Level level)
{
	switch (level) {
	case Good: return "good";
	case Warn: return "warn";
	case Bad: return "bad";
	default: return "none";
	}
}

// --- vibration ------------------------------------------------------------------------------------------------------
Level accelVibeLevel(double value)
{
	if (!std::isfinite(value)) { return None; }

	return value < ACCEL_VIBE_WARN ? Good : value < ACCEL_VIBE_BAD ? Warn : Bad;
}

std::optional<qint64> clipIncrease(quint32 now, std::optional<quint32> before)
{
	if (!before) { return std::nullopt; }

	return now >= *before ? qint64(now) - qint64(*before) : qint64(now);
}

VibrationView vibrationView(double x, double y, double z, const std::array<quint32, 3> &clipping,
			    const std::optional<std::array<quint32, 3>> &previous, bool accelErrorFlag, bool px4ClippingWarning)
{
	VibrationView v;
	v.coning = x;
	v.gyro = y;
	v.accel = z;
	v.accelLevel = accelVibeLevel(z);
	v.clipping = clipping;
	bool up = false;

	for (int i = 0; i < 3; i++) {
		v.clippingIncrease[size_t(i)] = clipIncrease(clipping[size_t(i)], previous ? std::optional<quint32>((*previous)[size_t(i)]) : std::nullopt);
		up = up || (v.clippingIncrease[size_t(i)] && *v.clippingIncrease[size_t(i)] > 0);
	}

	v.clippingLevel = accelErrorFlag || px4ClippingWarning ? Bad : up ? Warn : Good;
	return v;
}

// --- EKF ------------------------------------------------------------------------------------------------------------
namespace
{
const QStringList &flagNames()
{
	static const QStringList names = {"attitude", "velocity_horiz", "velocity_vert", "pos_horiz_rel", "pos_horiz_abs",
					  "pos_vert_abs", "pos_vert_agl", "const_pos_mode", "pred_pos_horiz_rel",
					  "pred_pos_horiz_abs", "gps_glitch", "accel_error"
					 };
	return names;
}

std::optional<double> finiteOrNone(float x) { return std::isfinite(x) ? std::optional<double>(double(x)) : std::nullopt; }
}

QStringList ekfFlagNames() { return flagNames(); }

Level ekfRatioLevel(std::optional<double> value)
{
	if (!value) { return None; }

	return *value > EKF_RATIO_BAD ? Bad : *value >= EKF_RATIO_WARN ? Warn : Good;
}

EkfView ekfView(const EkfFields &f, bool inAir)
{
	EkfView e;
	const std::array<std::pair<const char *, float>, 6> ratios = {{{"vel_ratio", f.vel}, {"pos_horiz_ratio", f.posHoriz},
			{"pos_vert_ratio", f.posVert}, {"mag_ratio", f.mag}, {"hagl_ratio", f.hagl}, {"tas_ratio", f.tas}
		}
	};
	Level level = None;

	for (const auto &r : ratios) {
		const auto v = finiteOrNone(r.second);
		e.ratios << EkfRatio{QString::fromLatin1(r.first), v, ekfRatioLevel(v)};
		level = std::max(level, ekfRatioLevel(v));
	}

	for (int bit = 0; bit < flagNames().size(); bit++) {
		if (f.flags & (1 << bit)) { e.flagsOn << flagNames()[bit]; }
	}

	if (inAir) {
		for (const char *needed : {"attitude", "velocity_horiz", "velocity_vert", "pos_horiz_rel", "pos_horiz_abs", "pos_vert_abs"}) {
			if (!e.flagsOn.contains(QLatin1String(needed))) { e.problems << QString::fromLatin1(needed) + " off"; }
		}

		if (e.flagsOn.contains("const_pos_mode")) { e.problems << "const_pos_mode on"; }
	}

	for (const char *bad : {"gps_glitch", "accel_error"}) {
		if (e.flagsOn.contains(QLatin1String(bad))) { e.problems << QString::fromLatin1(bad) + " on"; }
	}

	if (e.flagsOn.isEmpty()) { e.problems << "no flag (EKF not running)"; }

	e.flagsLevel = e.problems.isEmpty() ? Good : Bad;
	e.level = std::max(level, e.flagsLevel);
	e.posHorizAccuracy = finiteOrNone(f.posHorizAccuracy);
	e.posVertAccuracy = finiteOrNone(f.posVertAccuracy);
	return e;
}

// --- radio ----------------------------------------------------------------------------------------------------------
std::optional<int> sikDbm(int raw)
{
	if (raw == 255) { return std::nullopt; } // UINT8_MAX: not known

	// Python's round() (half to even) as in the reference; QGC's dBm = raw / 1.9 - 127 limited to [-120, 0]
	return std::max(-120, std::min(0, int(std::nearbyint(raw / 1.9 - 127.0))));
}

RadioView radioView(int rssi, int remrssi, int noise, int remnoise, int txbuf, int rxErrors, int fixed)
{
	auto margin = [](int signal, int floor) {
		return signal == 255 || floor == 255 ? std::nullopt : std::optional<double>((signal - floor) / 2.0);
	};
	return RadioView{sikDbm(rssi), sikDbm(remrssi), margin(rssi, noise), margin(remrssi, remnoise), txbuf, rxErrors, fixed};
}

Level radioLevel(const RadioView &v)
{
	Level worst = None;

	for (const auto &margin : {v.localFadeMargin, v.remoteFadeMargin}) {
		if (!margin) { continue; }

		worst = std::max(worst, *margin <= RADIO_MARGIN_LOST_DB ? Bad : *margin < RADIO_MARGIN_WARN_DB ? Warn : Good);
	}

	return worst == Good && !(v.localFadeMargin && v.remoteFadeMargin) ? None : worst;
}

// --- GPS ------------------------------------------------------------------------------------------------------------
QString gpsFixText(int fix)
{
	switch (fix) {
	case 0: return QStringLiteral("GPS yok");

	case 1: return QStringLiteral("konum yok");

	case 2: return QStringLiteral("2D");

	case 3: return QStringLiteral("3D");

	case 4: return QStringLiteral("3D DGPS");

	case 5: return QStringLiteral("RTK float");

	case 6: return QStringLiteral("RTK fixed");

	default: return QStringLiteral("tür %1").arg(fix);
	}
}

Level gpsLevel(const GpsFix &g)
{
	if (g.fix < GPS_FIX_3D) { return Bad; }

	return (g.satellites >= 0 && g.satellites < GPS_MIN_SATELLITES) || g.hdop > GPS_MAX_DOP ? Warn : Good; // NaN: not known
}

QVariantMap gpsValue(const GpsFix &g)
{
	return {{"has", true}, {"text", g.satellites >= 0 ? QString::number(g.satellites) : QString()}, {"satellites", g.satellites},
		{"fix", g.fix}, {"fixText", gpsFixText(g.fix)}, {"hdop", std::isnan(g.hdop) ? QString() : QString::number(g.hdop, 'f', 1)},
		{"level", levelName(gpsLevel(g))}};
}

// --- age and rate ---------------------------------------------------------------------------------------------------
bool isStale(double ageS, double nominalIntervalS, double minS, double maxS)
{
	return ageS > std::min(std::max(STALE_INTERVALS * nominalIntervalS, minS), maxS);
}

void IntervalTracker::onMessage(double now)
{
	if (!std::isnan(last) && now > last) {
		intervals << now - last;

		if (intervals.size() > size) { intervals.remove(0, intervals.size() - size); }
	}

	last = now;
}

double IntervalTracker::nominal(double defaultS) const
{
	if (intervals.isEmpty()) { return defaultS; }

	QVector<double> s = intervals;
	std::sort(s.begin(), s.end());
	return s[s.size() / 2];
}
}
