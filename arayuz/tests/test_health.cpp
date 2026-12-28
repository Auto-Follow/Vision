// Task group 9: the health indicators (spec 11). The Python reference implementation (samples/saglik/saglik_ref.py, a
// copy of the Python reference) is the specification: (1) its recorded cases (samples/saglik/health_cases.json, made
// by make_health_samples.py) must give the same percentages, float counters and levels here, frame by frame; (2) the
// behaviours of its tests (test_saglik_ref.py) are written again below; (3) the decoder counts every whole frame before
// its own id filter (frames of ids it does not know are not losses), a bad checksum is not a frame, a SiK radio's v1
// RADIO_STATUS is a sender of its own (samples/mavlink/health_*.bin, written by pymavlink).
#include "health.h"
#include "mavlink_decoder.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest/QtTest>

using namespace health;

namespace
{
QJsonObject cases()
{
	static QJsonObject data;

	if (data.isEmpty()) {
		QFile f(QStringLiteral(AF_TEST_DATA "/saglik/health_cases.json"));

		if (f.open(QIODevice::ReadOnly)) { data = QJsonDocument::fromJson(f.readAll()).object(); }
	}

	return data;
}

QByteArray sample(const QString &name)
{
	QFile f(QStringLiteral(AF_TEST_DATA "/mavlink/") + name);
	return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// feed (1, 1) the seqs at dt apart from t0; returns the time after the last
double feed(LinkQuality &lq, const QList<int> &seqs, double t0 = 0.0, double dt = 0.01)
{
	double t = t0;

	for (int q : seqs) {
		lq.onPacket(1, 1, q & 0xFF, t);
		t += dt;
	}

	return t;
}

QList<int> range(int from, int to)
{
	QList<int> out;

	for (int i = from; i < to; i++) { out << i; }

	return out;
}

int jsonQuality(const QJsonValue &v) { return v.isNull() ? -1 : v.toInt(); }
}

class TestHealth : public QObject
{
	Q_OBJECT

private slots:
	void sameAsTheReferenceFrameByFrame();
	void vibrationEkfRadioIntervalSameAsTheReference();
	void linkQualityBehaviours();
	void barsCrossAndQgcLoss();
	void vibrationEkfRadioBehaviours();
	void twoLinksEndAfterTheUsbCableIsPulled();
	void gpsByPx4sLimits();
	void decoderCountsFramesItDoesNotKnow();
	void decoderHealthSummary();
};

// USB (50 frames a second, none lost) and a radio that loses half of its frames, then the cable is pulled. The radio's
// 8-bit counter comes round to the sequence USB left, and a frame goes there again and again: before, "two links" went
// on for minutes. Now one link again soon after TWO_LINKS_WINDOW_S, and USB's 100 % is not shown as the radio's.
// Synthetic frames, no recording
void TestHealth::twoLinksEndAfterTheUsbCableIsPulled()
{
	struct Frame { double t; int seq; bool usb; };

	for (const double rate : {16.0, 40.0, 100.0, 250.0}) {
		QVector<Frame> log;

		for (int k = 0; k < 1500; k++) { log << Frame{k / 50.0, k & 0xFF, true}; } // 30 s

		quint32 dice = 12345; // which frames the radio loses: the same in every run

		for (int n = 0; n < int(90 * rate); n++) {
			dice = dice * 1664525u + 1013904223u;

			if ((dice >> 16) & 1) { log << Frame{n / rate + 0.001, (n + 100) & 0xFF, false}; }
		}

		std::stable_sort(log.begin(), log.end(), [](const Frame & a, const Frame & b) { return a.t < b.t; });
		LinkQuality link, radio; // radio: its frames alone
		bool two = false;
		double lastTwo = 0;
		int after = 0, tooHigh = 0;
		const QString at = QString::number(rate) + "/s";

		for (const Frame &f : log) {
			link.onPacket(1, 1, f.seq, f.t);

			if (!f.usb) { radio.onPacket(1, 1, f.seq, f.t); }

			if (link.links(1, 1) == 2) {
				two = true;
				lastTwo = f.t;
			}

			if (f.t > 20 && f.t < 30) { QVERIFY2(link.links(1, 1) == 2, qPrintable(at)); } // both talk

			if (f.t > 33) { // USB is silent for 3 s: how often the bar is far above the radio's own
				after++;
				tooHigh += link.quality(1, 1, f.t) > radio.quality(1, 1, f.t) + 30;
			}
		}

		QVERIFY2(two, qPrintable(at));
		QVERIFY2(lastTwo < 30 + 2 * TWO_LINKS_WINDOW_S, qPrintable(at + ": two links until " + QString::number(lastTwo)));
		QVERIFY2(tooHigh * 20 <= after, qPrintable(at + QStringLiteral(": too high in %1 of %2 frames").arg(tooHigh).arg(after)));
		QVERIFY2(std::abs(link.quality(1, 1, 90) - radio.quality(1, 1, 90)) <= 15,
			 qPrintable(at + QStringLiteral(": %1 %, the radio alone %2 %").arg(link.quality(1, 1, 90)).arg(radio.quality(1, 1, 90))));
	}
}

// (1) the recorded cases: every checkpoint of every case, every sender
void TestHealth::sameAsTheReferenceFrameByFrame()
{
	const QJsonArray link = cases().value("link").toArray();
	QVERIFY(link.size() >= 10);
	int checked = 0;

	for (const QJsonValue &cv : link) {
		const QJsonObject c = cv.toObject();
		const QJsonArray events = c.value("events").toArray(), points = c.value("checkpoints").toArray();
		LinkQuality lq;
		QgcLoss qgc;
		int returned = 0, p = 0;

		for (int i = 0; i < events.size() && p < points.size(); i++) {
			const QJsonArray e = events[i].toArray();
			const double t = e[3].toDouble();
			returned += lq.onPacket(e[0].toInt(), e[1].toInt(), e[2].toInt(), t);
			qgc.onPacket(e[0].toInt(), e[1].toInt(), e[2].toInt());
			const QJsonObject point = points[p].toObject();

			if (point.value("i").toInt() != i) { continue; }

			p++;
			const QString where = c.value("name").toString() + " #" + QString::number(i);
			QVERIFY2(returned == point.value("returned").toInt(), qPrintable(where));
			QVERIFY2(qgc.lost == quint64(point.value("qgc_lost").toInt()), qPrintable(where));
			QVERIFY2(qgc.received == quint64(point.value("qgc_received").toInt()), qPrintable(where));

			for (const QJsonValue &sv : point.value("senders").toArray()) {
				const QJsonObject s = sv.toObject();
				const int sys = s.value("sysid").toInt(), comp = s.value("compid").toInt();
				const Counters *k = lq.counters(sys, comp);
				QVERIFY2(k != nullptr, qPrintable(where));
				// float counters bit for bit (the JSON holds the float's exact value as a double)
				QVERIFY2(k->lost == float(s.value("lost").toDouble()), qPrintable(where + " lost " + QString::number(k->lost)));
				QVERIFY2(k->notLost == float(s.value("not_lost").toDouble()), qPrintable(where));
				QVERIFY2(k->lostEvents == s.value("lost_events").toInt(), qPrintable(where));
				QVERIFY2(k->recvSeq == s.value("recv_seq").toInt(), qPrintable(where));
				QVERIFY2(lq.quality(sys, comp, t) == jsonQuality(s.value("quality")), qPrintable(where));
				QVERIFY2(lq.quality(sys, comp, t + 9.9) == jsonQuality(s.value("quality_9_9")), qPrintable(where));
				QVERIFY2(lq.quality(sys, comp, t + 10.1) == jsonQuality(s.value("quality_10_1")), qPrintable(where));
				QVERIFY2(lq.links(sys, comp) == 1, qPrintable(where + " two links")); // one link stays one link
				checked++;
			}
		}

		QVERIFY2(p == points.size(), qPrintable(c.value("name").toString()));
	}

	QVERIFY(checked > 100);
}

void TestHealth::vibrationEkfRadioIntervalSameAsTheReference()
{
	for (const QJsonValue &vv : cases().value("vibration").toArray()) {
		const QJsonObject v = vv.toObject();
		const QJsonArray clip = v.value("clipping").toArray(), inc = v.value("increase").toArray();
		std::optional<std::array<quint32, 3>> prev;

		if (!v.value("previous").isNull()) {
			const QJsonArray p = v.value("previous").toArray();
			prev = std::array<quint32, 3> {quint32(p[0].toDouble()), quint32(p[1].toDouble()), quint32(p[2].toDouble())};
		}

		const double z = v.value("z").isNull() ? std::nan("") : v.value("z").toDouble();
		const VibrationView view = vibrationView(v.value("x").toDouble(), v.value("y").toDouble(), z,
		{quint32(clip[0].toDouble()), quint32(clip[1].toDouble()), quint32(clip[2].toDouble())}, prev,
		v.value("flag").toBool(), v.value("warn").toBool());
		QCOMPARE(levelName(view.accelLevel), v.value("accel_level").toString());
		QCOMPARE(levelName(view.clippingLevel), v.value("clipping_level").toString());

		for (int i = 0; i < 3; i++) {
			if (inc[i].isNull()) { QVERIFY(!view.clippingIncrease[size_t(i)]); }
			else { QCOMPARE(double(*view.clippingIncrease[size_t(i)]), inc[i].toDouble()); }
		}
	}

	for (const QJsonValue &ev : cases().value("ekf").toArray()) {
		const QJsonObject e = ev.toObject(), f = e.value("fields").toObject();
		auto num = [&f](const char *k) { return f.value(k).isNull() ? std::nanf("") : float(f.value(k).toDouble()); };
		EkfFields fields{num("vel_ratio"), num("pos_horiz_ratio"), num("pos_vert_ratio"), num("mag_ratio"), num("hagl_ratio"),
				 num("tas_ratio"), num("pos_horiz_accuracy"), num("pos_vert_accuracy"), quint16(f.value("flags").toInt())};
		const EkfView view = ekfView(fields, e.value("in_air").toBool());
		const QJsonArray levels = e.value("levels").toArray(), values = e.value("values").toArray();

		for (int i = 0; i < 6; i++) {
			QCOMPARE(levelName(view.ratios[i].level), levels[i].toString());

			if (values[i].isNull()) { QVERIFY(!view.ratios[i].value); }
			else { QVERIFY(qAbs(*view.ratios[i].value - values[i].toDouble()) < 1e-6); }
		}

		QStringList on, problems;

		for (const QJsonValue &x : e.value("flags_on").toArray()) { on << x.toString(); }

		for (const QJsonValue &x : e.value("problems").toArray()) { problems << x.toString(); }

		QCOMPARE(view.flagsOn, on);
		QCOMPARE(view.problems, problems);
		QCOMPARE(levelName(view.flagsLevel), e.value("flags_level").toString());
		QCOMPARE(levelName(view.level), e.value("level").toString());
		QCOMPARE(bool(view.posHorizAccuracy), !e.value("pos_horiz_accuracy").isNull());
	}

	const QJsonObject radio = cases().value("radio").toObject();
	const QJsonArray dbm = radio.value("dbm").toArray();
	QCOMPARE(dbm.size(), 256);

	for (int raw = 0; raw < 256; raw++) {
		const auto d = sikDbm(raw);
		QVERIFY2(dbm[raw].isNull() ? !d : d && *d == dbm[raw].toInt(), qPrintable(QString::number(raw)));
	}

	for (const QJsonValue &rv : radio.value("views").toArray()) {
		const QJsonObject r = rv.toObject();
		const QJsonArray a = r.value("args").toArray();
		const RadioView view = radioView(a[0].toInt(), a[1].toInt(), a[2].toInt(), a[3].toInt(), a[4].toInt(), a[5].toInt(), a[6].toInt());
		QCOMPARE(bool(view.localFadeMargin), !r.value("local_margin").isNull());
		QCOMPARE(bool(view.remoteFadeMargin), !r.value("remote_margin").isNull());

		if (view.localFadeMargin) { QCOMPARE(*view.localFadeMargin, r.value("local_margin").toDouble()); }
	}

	for (const QJsonValue &iv : cases().value("interval").toArray()) {
		const QJsonObject c = iv.toObject();
		IntervalTracker tr;

		for (const QJsonValue &t : c.value("times").toArray()) { tr.onMessage(t.toDouble()); }

		const double nominal = tr.nominal(1.0);
		QCOMPARE(nominal, c.value("nominal").toDouble());
		const QJsonArray ages = c.value("ages").toArray(), stale = c.value("stale").toArray();

		for (int i = 0; i < ages.size(); i++) { QCOMPARE(isStale(ages[i].toDouble(), nominal), stale[i].toBool()); }
	}
}

// (2) test_saglik_ref.py's behaviours (Mission Planner master)
void TestHealth::linkQualityBehaviours()
{
	{   // in order, 11 wraps of the 8-bit seq: 100 %, nothing lost
		LinkQuality lq;
		const double t = feed(lq, range(17, 17 + 3000));
		QCOMPARE(lq.quality(1, 1, t), 100);
		QCOMPARE(lq.counters(1, 1)->lost, 0.0f);
	}
	{   // the first packet of a sender is not a loss; an unknown sender has no value
		LinkQuality lq;
		QCOMPARE(lq.onPacket(1, 1, 200, 0.0), 0);
		QCOMPARE(lq.quality(1, 1, 0.0), 100);
		QCOMPARE(lq.quality(2, 1, 0.0), -1);
	}
	{   // a gap counts the missing seqs, also across the wrap
		LinkQuality lq;
		feed(lq, {10, 11, 12});
		QCOMPARE(lq.onPacket(1, 1, 16, 1.0), 3);
		LinkQuality w;
		feed(w, {250, 251, 252, 253, 254});
		QCOMPARE(w.onPacket(1, 1, 2, 1.0), 3);
	}
	{   // steady random loss shows the drop rate (±3 points); a simple LCG, the reference's cases cover Python's random
		for (double p : {0.05, 0.2, 0.5}) {
			LinkQuality lq;
			quint32 x = 12345;
			double t = 0;

			for (int seq = 0; seq < 60 * 200; seq++) {
				x = x * 1664525u + 1013904223u;

				if (double(x >> 8) / double(1 << 24) >= p) { lq.onPacket(1, 1, seq & 0xFF, t); }

				t += 0.005;
			}

			QVERIFY2(qAbs(lq.quality(1, 1, t) - (1 - p) * 100) <= 3, qPrintable(QString::number(p)));
		}
	}
	{   // forgotten by 0.8 every 5 s: 99 lost at once (a PX4 restart), then 30 s clean
		LinkQuality lq;
		double t = feed(lq, range(0, 500));
		lq.onPacket(1, 1, 600 & 0xFF, t);
		const int q0 = lq.quality(1, 1, t);
		t = feed(lq, range(601, 601 + 3000), t + 0.01);
		QVERIFY(q0 < 90);
		QVERIFY(lq.quality(1, 1, t) >= 98);
	}
	{   // 10 s without a packet: 0 and the red cross
		LinkQuality lq;
		const double t = feed(lq, range(0, 100));
		QCOMPARE(lq.quality(1, 1, t + 9.9), 100);
		QCOMPARE(lq.quality(1, 1, t + 10.1), 0);
		QVERIFY(cross(lq.quality(1, 1, t + 10.1)));
	}
	{   // a duplicate seq is not a loss; a late packet fills its hole; after a pause it is a wrap, not late
		LinkQuality lq;
		feed(lq, {5, 6, 6, 7});
		QCOMPARE(lq.counters(1, 1)->lost, 0.0f);
		LinkQuality late;
		feed(late, {10, 11, 13});
		QCOMPARE(late.counters(1, 1)->lost, 1.0f);
		QCOMPARE(late.onPacket(1, 1, 12, 0.05), -1);
		QCOMPARE(late.counters(1, 1)->lost, 0.0f);
		late.onPacket(1, 1, 14, 0.06);
		QCOMPARE(late.counters(1, 1)->lost, 0.0f);
		LinkQuality pause;
		feed(pause, {10, 11, 13});
		QCOMPARE(pause.onPacket(1, 1, 12, 2.5), 254);
	}
	{   // senders apart; two compids numbered by one counter look 50 % lossy each
		LinkQuality lq;
		double t = 0;

		for (int i = 0; i < 1000; i++) {
			lq.onPacket(1, 1, i & 0xFF, t);

			if (i % 3 == 0) { lq.onPacket(51, 68, (i / 3) & 0xFF, t); }

			t += 0.01;
		}

		QCOMPARE(lq.quality(1, 1, t), 100);
		QCOMPARE(lq.quality(51, 68, t), 100);
		LinkQuality two;
		t = 0;

		for (int i = 0; i < 2000; i++) {
			two.onPacket(1, i % 2 ? 1 : 100, i & 0xFF, t);
			t += 0.01;
		}

		QCOMPARE(two.quality(1, 1, t), 50);
	}
}

void TestHealth::barsCrossAndQgcLoss()
{
	const QList<QPair<int, int>> table = {{0, 0}, {20, 0}, {21, 1}, {50, 1}, {51, 2}, {80, 2}, {81, 3}, {100, 3}, {-1, 0}};

	for (const auto &qb : table) { QCOMPARE(bars(qb.first), qb.second); }

	QVERIFY(cross(0));
	QVERIFY(!cross(-1));
	QgcLoss g;

	for (int i = 0; i < 100; i++) { g.onPacket(1, 1, i); }

	g.onPacket(1, 1, 110);
	QCOMPARE(g.lost, quint64(10));

	for (int i = 111; i < 1111; i++) { g.onPacket(1, 1, i & 0xFF); }

	QVERIFY(qAbs(g.percent() - 10.0 / 1111 * 100) < 1e-9);
	QVERIFY(qAbs(g.runningPercent - g.percent()) / g.percent() < 0.01); // QGC does not forget
}

void TestHealth::vibrationEkfRadioBehaviours()
{
	QCOMPARE(accelVibeLevel(0.0), Good);
	QCOMPARE(accelVibeLevel(4.9), Good);
	QCOMPARE(accelVibeLevel(4.905), Warn);
	QCOMPARE(accelVibeLevel(9.80), Warn);
	QCOMPARE(accelVibeLevel(9.81), Bad);
	QCOMPARE(accelVibeLevel(std::nan("")), None);
	const VibrationView v = vibrationView(0.0012, 0.031, 2.4, {0, 0, 0}, std::nullopt);
	QCOMPARE(v.coning, 0.0012);   // PX4's meaning: coning, gyro, accel (not X / Y / Z)
	QCOMPARE(v.gyro, 0.031);
	QCOMPARE(v.accelLevel, Good);
	const VibrationView first = vibrationView(0, 0, 1, {120, 0, 0}, std::nullopt);
	QVERIFY(!first.clippingIncrease[0]);
	QCOMPARE(first.clippingLevel, Good);
	const VibrationView up = vibrationView(0, 0, 1, {150, 0, 0}, std::array<quint32, 3> {120, 0, 0});
	QCOMPARE(*up.clippingIncrease[0], qint64(30));
	QCOMPARE(up.clippingLevel, Warn);
	const VibrationView restarted = vibrationView(0, 0, 1, {4, 0, 0}, std::array<quint32, 3> {150, 0, 0});
	QCOMPARE(*restarted.clippingIncrease[0], qint64(4)); // PX4 restarted: the new value is the increase
	QCOMPARE(vibrationView(0, 0, 1, {150, 0, 0}, std::array<quint32, 3> {150, 0, 0}, true).clippingLevel, Bad);
	QCOMPARE(vibrationView(0, 0, 1, {150, 0, 0}, std::array<quint32, 3> {150, 0, 0}, false, true).clippingLevel, Bad);

	QCOMPARE(ekfRatioLevel(0.49), Good);
	QCOMPARE(ekfRatioLevel(0.5), Warn);
	QCOMPARE(ekfRatioLevel(1.0), Warn);
	QCOMPARE(ekfRatioLevel(1.01), Bad);
	const quint16 all = 1 | 2 | 4 | 8 | 16 | 32 | 256 | 512;
	EkfFields f{0.1f, 0.2f, 0.3f, 0.1f, std::nanf(""), std::nanf(""), 0.4f, 0.6f, all};
	EkfView e = ekfView(f, true);
	QVERIFY(!e.ratios[4].value);              // NaN: not fused, not 0
	QCOMPARE(e.ratios[4].level, None);
	QCOMPARE(e.level, Good);
	f.flags = 1 | 2 | 4 | 8 | 32 | 128;       // pos_horiz_abs off, const_pos_mode on, in the air
	e = ekfView(f, true);
	QVERIFY(e.problems.contains("pos_horiz_abs off") && e.problems.contains("const_pos_mode on"));
	QCOMPARE(e.level, Bad);
	f.flags = all | 128;                      // const_pos_mode on the ground is normal
	QVERIFY(ekfView(f, false).problems.isEmpty());
	f.flags = 1 | 2 | 4 | 8 | 16 | 32 | 1024 | 2048;
	QCOMPARE(ekfView(f, false).problems, QStringList({"gps_glitch on", "accel_error on"}));
	f.flags = all;
	f.mag = 0.7f;
	QCOMPARE(ekfView(f, true).level, Warn);
	f.posHoriz = 1.6f;
	QCOMPARE(ekfView(f, true).level, Bad);
	f.flags = 0;
	QCOMPARE(ekfView(f, false).problems, QStringList({"no flag (EKF not running)"}));

	QCOMPARE(*sikDbm(0), -120);
	QCOMPARE(*sikDbm(100), int(std::nearbyint(100 / 1.9 - 127)));
	QVERIFY(!sikDbm(255));
	const RadioView r = radioView(120, 110, 40, 255, 95, 3, 1);
	QCOMPARE(*r.localFadeMargin, 40.0);
	QVERIFY(!r.remoteFadeMargin);

	// Durum's Telsiz: the worse direction decides, whichever it is; (signal - noise) / 2 at each limit and beside it
	auto levelOf = [](int rssi, int noise, int remrssi, int remnoise) {
		return radioLevel(radioView(rssi, remrssi, noise, remnoise, 90, 0, 0));
	};
	QCOMPARE(levelOf(200, 30, 200, 30), Good);
	QCOMPARE(levelOf(200, 30, 60, 50), Good);   // 5 dB: not below the limit
	QCOMPARE(levelOf(200, 30, 59, 50), Warn);   // 4.5 dB on the drone's side
	QCOMPARE(levelOf(59, 50, 200, 30), Warn);   // the same on the ground's side
	QCOMPARE(levelOf(200, 30, 51, 50), Warn);   // 0.5 dB
	QCOMPARE(levelOf(200, 30, 50, 50), Bad);    // 0 dB: the signal is at the noise
	QCOMPARE(levelOf(40, 50, 59, 50), Bad);     // -5 dB and 4.5 dB
	QCOMPARE(levelOf(200, 30, 255, 30), None);  // the drone's side not known: never good
	QCOMPARE(levelOf(200, 30, 200, 255), None); // its noise not known
	QCOMPARE(levelOf(59, 50, 255, 255), Warn);  // the known direction is weak
	QCOMPARE(levelOf(255, 255, 50, 50), Bad);
	QCOMPARE(levelOf(255, 255, 255, 255), None);

	IntervalTracker tr;

	for (double t : {0.0, 10.0, 20.0, 30.2, 40.0}) { tr.onMessage(t); }

	const double nominal = tr.nominal(1.0);
	QVERIFY(qAbs(nominal - 10) <= 0.3);
	QVERIFY(!isStale(25.0, nominal) && isStale(31.0, nominal));
	QVERIFY(isStale(3.1, 0.2) && !isStale(2.9, 0.2)); // never stale under 3 s
	QCOMPARE(IntervalTracker().nominal(2.0), 2.0);
}

// (3) the decoder: every whole frame counts before its id filter
void TestHealth::decoderCountsFramesItDoesNotKnow()
{
	const QByteArray mixed = sample("health_mixed.bin"), dropped = sample("health_dropped.bin");
	QVERIFY(!mixed.isEmpty() && !dropped.isEmpty());
	MavlinkDecoder d;
	d.feed(mixed, 1000);
	QCOMPARE(d.allFrames(), quint64(301));      // a heartbeat + 300, most of them ids the decoder does not know
	// ... the ones it reads: heartbeat, ATTITUDE, ESTIMATOR_STATUS, EXTENDED_SYS_STATE, VIBRATION and (since task group
	// 11) BATTERY_STATUS: 1 + 30 + 30 + 30 + 2 + 30; the 178 others are not decoded
	QCOMPARE(d.frames(), quint64(123));
	const Counters *c = d.link().counters(1, 1);
	QVERIFY(c != nullptr);
	QCOMPARE(c->lost, 0.0f);                    // unknown ids are not losses
	QCOMPARE(d.link().quality(1, 1, 1.0), 100);

	MavlinkDecoder g;                           // every 10th frame dropped: 30, the last one after the end (not seen)
	g.feed(dropped, 1000);
	QCOMPARE(g.link().counters(1, 1)->lost, 29.0f);
	QCOMPARE(g.link().counters(1, 1)->lostEvents, 29);

	QByteArray broken = mixed;                  // a broken byte in a known frame (the heartbeat): not a frame at all
	broken[10] = char(broken[10] ^ 0x5a);
	MavlinkDecoder b;
	b.feed(broken, 1000);
	QCOMPARE(b.badChecksums(), quint64(1));
	QCOMPARE(b.allFrames(), quint64(300));

	MavlinkDecoder r;                           // a SiK radio's v1 RADIO_STATUS: a sender of its own
	r.feed(mixed + sample("health_radio_v1.bin"), 1000);
	QCOMPARE(r.link().quality(SIK_SYSID, SIK_COMPID, 1.0), 100);
	QCOMPARE(r.link().quality(1, 1, 1.0), 100);
}

void TestHealth::decoderHealthSummary()
{
	MavlinkDecoder d;
	d.feed(sample("health_mixed.bin") + sample("health_radio_v1.bin"), 1000);
	QVariantMap h = d.health(1500);
	const QVariantMap link = h.value("link").toMap(), vib = h.value("vibration").toMap(), ekf = h.value("ekf").toMap(),
			  radio = h.value("radio").toMap();
	QCOMPARE(link.value("quality").toInt(), 100);
	QCOMPARE(link.value("bars").toInt(), 3);
	QCOMPARE(link.value("level").toString(), QString("good"));
	QVERIFY(vib.value("seen").toBool());
	QVERIFY(qAbs(vib.value("accel").toDouble() - 6.2) < 1e-5);
	QCOMPARE(vib.value("accelLevel").toString(), QString("warn"));
	QCOMPARE(vib.value("increase").toList()[0].toDouble(), 2.0); // 3 -> 5
	QCOMPARE(vib.value("clippingLevel").toString(), QString("warn"));
	QVERIFY(ekf.value("inAir").toBool());       // EXTENDED_SYS_STATE: in the air
	QCOMPARE(ekf.value("level").toString(), QString("warn")); // the compass ratio 0.71
	QVERIFY(ekf.value("ratios").toList()[4].toMap().value("value").isNull()); // hagl NaN: not fused
	QCOMPARE(radio.value("localDbm").toInt(), int(std::nearbyint(120 / 1.9 - 127)));
	QCOMPARE(radio.value("localMargin").toDouble(), 40.0);
	QVERIFY(!vib.value("stale").toBool());

	h = d.health(1000 + 11000);                 // 11 s later: the link 0 with the cross, the values stale
	QCOMPARE(h.value("link").toMap().value("quality").toInt(), 0);
	QVERIFY(h.value("link").toMap().value("cross").toBool());
	QVERIFY(h.value("ekf").toMap().value("stale").toBool());
}

void TestHealth::gpsByPx4sLimits()
{
	using namespace health;
	QCOMPARE(int(gpsLevel({3, 10, 0.7})), int(Good));
	QCOMPARE(int(gpsLevel({6, 6, 2.5})), int(Good));      // the limits themselves are enough for PX4
	QCOMPARE(int(gpsLevel({3, 5, 0.7})), int(Warn));
	QCOMPARE(int(gpsLevel({3, 10, 2.6})), int(Warn));
	QCOMPARE(int(gpsLevel({2, 12, 0.7})), int(Bad));
	QCOMPARE(int(gpsLevel({3, -1, qQNaN()})), int(Good)); // what is not known does not warn
	const QVariantMap none = gpsValue({0, -1, qQNaN()});
	QCOMPARE(none.value("text").toString(), QString());   // not "-1", not "0"
	QCOMPARE(none.value("hdop").toString(), QString());
	QCOMPARE(none.value("fixText").toString(), QString("GPS yok"));
}

QTEST_GUILESS_MAIN(TestHealth)
#include "test_health.moc"
