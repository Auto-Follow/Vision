// The playback's PX4 telemetry (FlightLog): a ULog written here byte by byte (docs.px4.io, "ULog File Format"), its
// values as QGC would have shown them at the moment asked; a cut-off or damaged file; the trial's files in order.
#include "flight_log.h"
#include "trial_timeline.h"

#include <QDir>
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

#include <cstring>

namespace
{
class Writer
{
public:
	Writer()
	{
		static const char MAGIC[8] = {'U', 'L', 'o', 'g', 0x01, 0x12, 0x35, 0x01};
		_out.append(MAGIC, 8).append(8, '\0');
		message('F', "home_position:uint64_t timestamp;double lat;double lon;float z;bool valid_alt;bool valid_hpos;uint8_t[6] _padding0;");
		message('F', "vehicle_local_position:uint64_t timestamp;float z;float vx;float vy;float vz;bool z_valid;bool v_z_valid;");
		message('F', "vehicle_global_position:uint64_t timestamp;double lat;double lon;");
		message('F', "vehicle_attitude:uint64_t timestamp;uint64_t timestamp_sample;float[4] q;");
		message('F', "battery_status:uint64_t timestamp;float voltage_v;float current_a;float remaining;bool connected;uint8_t warning;");
		message('F', "vehicle_status:uint64_t timestamp;uint64_t armed_time;uint8_t arming_state;");
		message('F', "sensor_gps:uint64_t timestamp;float hdop;uint8_t fix_type;uint8_t satellites_used;");
		message('F', "auto_follow_status:uint64_t timestamp;uint8_t state;");
		message('F', "inner:float[2] a;uint8_t b;");
		message('F', "other:uint64_t timestamp;inner[2] in;float last;");
		const char *names[] = {"home_position", "vehicle_local_position", "vehicle_global_position", "vehicle_attitude", "battery_status",
				       "vehicle_status", "other"};

		for (quint16 id = 0; id < 7; id++) { subscribe(id, names[id], 0); }

		subscribe(7, "battery_status", 1); // a second battery: not the one QGC shows
		subscribe(8, "sensor_gps", 0);
		subscribe(9, "sensor_gps", 1);     // a second GPS: not the one GPS_RAW_INT sends
		subscribe(10, "auto_follow_status", 0);
	}

	template<typename... T> void data(quint16 id, double t, T... values)
	{
		QByteArray body = bytes(id) + bytes(quint64(std::llround(t * 1e6)));
		(void)std::initializer_list<int>{(body.append(bytes(values)), 0)...};
		message('D', body);
	}
	void message(char type, const QByteArray &body) { _out.append(bytes(quint16(body.size()))).append(type).append(body); }
	QByteArray out() const { return _out; }
	bool save(const QString &file) const
	{
		QFile f(file);
		return f.open(QIODevice::WriteOnly) && f.write(_out) == _out.size();
	}

private:
	template<typename T> static QByteArray bytes(T v) { return QByteArray(reinterpret_cast<const char *>(&v), sizeof(v)); }
	void subscribe(quint16 id, const char *name, quint8 multi)
	{
		message('A', bytes(multi) + bytes(id) + QByteArray(name));
	}
	QByteArray _out;
};

constexpr quint8 YES = 1, NO = 0;
constexpr double LAT = 37.74, LON = 29.09; // some place

QString text(const QVariantMap &m, const char *key) { return m.value(QString::fromLatin1(key)).toMap().value("text").toString(); }
bool has(const QVariantMap &m, const char *key) { return m.value(QString::fromLatin1(key)).toMap().value("has").toBool(); }

// armed at 100 s, the log from 110 s to 120 s: 5 m/s to the north, 9 m above home, nose 10 down, 20 right wing down
Writer flight(double from = 110, double to = 120, double armedAt = 100)
{
	Writer w;
	w.data(0, 90, LAT, LON, 1.5f, YES, YES, quint32(0), quint16(0));
	w.data(5, from - 0.4, quint64(armedAt * 1e6), quint8(2));
	const double r = 20 * M_PI / 360, p = -10 * M_PI / 360;

	for (int i = 0; from + i * 0.01 <= to + 1e-9; i++) {
		const double t = from + i * 0.01;
		w.data(3, t, quint64(0), float(cos(r) * cos(p)), float(sin(r) * cos(p)), float(cos(r) * sin(p)), float(-sin(r) * sin(p)));

		if (i % 10 == 0) {
			w.data(1, t, -7.5f, 3.0f, 4.0f, -0.52f, YES, YES);
			w.data(2, t, LAT + 5 * (t - from) / 111195.0, LON);
		}

		if (i % 50 == 0) {
			w.data(4, t, 15.31f, -1.0f, 0.504f, YES, quint8(1));
			w.data(7, t, 3.0f, 9.0f, 0.01f, YES, quint8(3));
			w.data(6, t, 1.0f, 2.0f, NO, 3.0f, 4.0f, NO, 5.0f);
		}
	}

	return w;
}
}

class TestFlightLog : public QObject
{
	Q_OBJECT

private slots:
	void theValuesAreQgcs();
	void theGpsAndTheFollowModesState();
	void theFlightTimeAndDistanceStartAtTheArm();
	void aDamagedFileGivesWhatIsBeforeTheDamage();
	void withoutALogItSaysSo();
	void twoFilesOfOneTrialFollowEachOther();
	void theTimeLineReadsItBesideItself();
};

void TestFlightLog::theValuesAreQgcs()
{
	QTemporaryDir dir;
	QVERIFY(flight().save(dir.path() + "/px4.ulg"));
	const FlightLog log = FlightLog::read(FlightLog::filesIn(dir.path()));
	QCOMPARE(log.problem, QString());
	QVERIFY(log.attitude.size() > 450 && log.attitude.size() < 560); // thinned from 1000 to ~50 a second

	const QVariantMap m = log.valuesAt(115);
	QCOMPARE(text(m, "groundSpeed"), QString("5.0"));
	QCOMPARE(text(m, "climbRate"), QString("0.5"));
	QCOMPARE(text(m, "altitude"), QString("9.0"));      // z -7.5 m, home's 1.5 m
	QCOMPARE(text(m, "pitch"), QString("-10.0"));
	QCOMPARE(text(m, "roll"), QString("20.0"));
	QCOMPARE(text(m, "flightTime"), QString("00:00:15"));
	QVERIFY(std::abs(m.value("homeDistance").toMap().value("value").toDouble() - 25) < 0.2);
	QVERIFY(std::abs(m.value("flightDistance").toMap().value("value").toDouble() - 25) < 2.6); // steps longer than 2 m
	QCOMPARE(m.value("flownFromStart").toBool(), true);

	const QVariantMap power = m.value("battery").toMap(); // battery 0's
	QCOMPARE(power.value("text").toString(), QString("50"));
	QCOMPARE(power.value("voltage").toString(), QString("15.31"));
	QCOMPARE(power.value("current").toString(), QString("-1.00"));
	QCOMPARE(power.value("chargeState").toInt(), 2);

	const QVariantMap a = m.value("attitude").toMap();
	QVERIFY(a.value("has").toBool() && std::abs(a.value("yaw").toDouble()) < 0.01);

	// a moment outside the log is not filled with its nearest value
	QVERIFY(log.valuesAt(90).isEmpty());
	QVERIFY(log.valuesAt(123).isEmpty());
	QVERIFY(!log.valuesAt(109.5).isEmpty()); // the log begins just after the trial's first picture
}

void TestFlightLog::theGpsAndTheFollowModesState()
{
	QTemporaryDir dir;
	Writer w = flight();
	QVERIFY(w.save(dir.path() + "/px4.ulg"));
	const QVariantMap without = FlightLog::read(FlightLog::filesIn(dir.path())).valuesAt(115); // a log without the two
	QVERIFY(!has(without, "gps"));
	QCOMPARE(without.value("followState").toInt(), -1);

	for (int k = 0; k <= 5; k++) { // once a second until 115 s, as PX4 logs it
		w.data(8, 110 + k, 0.7f, quint8(k < 3 ? 3 : 2), quint8(k < 3 ? 10 : 4));
		w.data(9, 110 + k, 9.0f, quint8(0), quint8(0));
	}

	for (const auto &[t, state] : {std::pair{110.0, 0}, {112.0, 1}, {112.02, 1}, {114.0, 2}}) { w.data(10, t, quint8(state)); }

	QVERIFY(w.save(dir.path() + "/px4.ulg"));
	const FlightLog log = FlightLog::read(FlightLog::filesIn(dir.path()));
	QCOMPARE(log.follow.size(), 3);                         // the changes only
	const auto gps = [&log](double t) { return log.valuesAt(t).value("gps").toMap(); };
	QCOMPARE(gps(111.9).value("text").toString(), QString("10"));
	QCOMPARE(gps(111.9).value("level").toString(), QString("good"));
	QCOMPARE(gps(113.5).value("fixText").toString(), QString("2D"));
	QCOMPARE(gps(113.5).value("level").toString(), QString("bad"));
	QVERIFY(gps(117.4).value("has").toBool());
	QVERIFY(!gps(117.6).value("has").toBool());             // the last one is of 115 s: not this moment's
	QCOMPARE(log.valuesAt(111).value("followState").toInt(), 0);
	QCOMPARE(log.valuesAt(113.9).value("followState").toInt(), 1);
	QCOMPARE(log.valuesAt(118).value("followState").toInt(), 2);
}

void TestFlightLog::theFlightTimeAndDistanceStartAtTheArm()
{
	Writer w = flight(110, 112, 109.7); // armed as the log begins
	w.data(5, 112.1, quint64(0), quint8(1));   // disarmed at 112.1 s
	w.data(2, 114, LAT, LON);
	w.data(3, 114, quint64(0), 1.0f, 0.0f, 0.0f, 0.0f);
	w.data(5, 115, quint64(115 * 1000000), quint8(2)); // and armed again
	w.data(2, 116, LAT, LON);
	w.data(3, 116, quint64(0), 1.0f, 0.0f, 0.0f, 0.0f);
	QTemporaryDir dir;
	QVERIFY(w.save(dir.path() + "/px4.ulg"));
	const FlightLog log = FlightLog::read(FlightLog::filesIn(dir.path()));
	QCOMPARE(log.valuesAt(111).value("flownFromStart").toBool(), false);
	QCOMPARE(text(log.valuesAt(114.2), "flightTime"), QString("00:00:02")); // it stands after the disarm
	QVERIFY(log.valuesAt(114.2).value("flightDistance").toMap().value("value").toDouble() > 5);
	QCOMPARE(text(log.valuesAt(116), "flightTime"), QString("00:00:01"));
	QCOMPARE(text(log.valuesAt(116), "flightDistance"), QString("0.0"));

	Writer never;
	never.data(5, 10, quint64(0), quint8(1));
	never.data(1, 10, -0.0f, 0.0f, 0.0f, 0.0f, YES, YES);
	QVERIFY(never.save(dir.path() + "/px4.ulg"));
	const QVariantMap m = FlightLog::read(FlightLog::filesIn(dir.path())).valuesAt(10);
	QVERIFY(!has(m, "flightTime") && !has(m, "flightDistance") && !has(m, "homeDistance") && !has(m, "battery"));
	QCOMPARE(text(m, "altitude"), QString("0.0")); // no home: from the local origin, as PX4 sends it; not "-0.0"
}

void TestFlightLog::aDamagedFileGivesWhatIsBeforeTheDamage()
{
	QTemporaryDir dir;
	const QByteArray whole = flight().out();
	const auto read = [&dir](const QByteArray &bytes) {
		QFile f(dir.path() + "/px4.ulg");
		f.open(QIODevice::WriteOnly);
		f.write(bytes);
		f.close();
		return FlightLog::read(FlightLog::filesIn(dir.path()));
	};
	const FlightLog half = read(whole.left(whole.size() / 2 + 5)); // PX4 was killed
	QCOMPARE(text(half.valuesAt(112), "groundSpeed"), QString("5.0"));
	QVERIFY(half.valuesAt(118).isEmpty());

	QByteArray damaged = whole;
	std::memset(damaged.data() + whole.size() / 2, 0, 4000);
	QCOMPARE(text(read(damaged).valuesAt(112), "groundSpeed"), QString("5.0"));

	QCOMPARE(read("not a log at all, only text").problem, QString("PX4 kaydı okunamadı: px4.ulg"));
	QCOMPARE(read(QByteArray()).problem, QString("PX4 kaydı okunamadı: px4.ulg"));

	// any byte of the head changed: no crash, no endless loop
	for (int i = 16; i < 700; i++) {
		QByteArray one = flight(110, 110.2).out();
		one[i] = char(one[i] ^ 0x55);
		read(one).valuesAt(110.1);
	}
}

void TestFlightLog::withoutALogItSaysSo()
{
	QTemporaryDir dir;
	const FlightLog log = FlightLog::read(FlightLog::filesIn(dir.path()));
	QCOMPARE(log.problem, QString("bu denemede PX4 kaydı (px4.ulg) yok"));
	QVERIFY(log.valuesAt(5).isEmpty());
}

void TestFlightLog::twoFilesOfOneTrialFollowEachOther()
{
	QTemporaryDir dir;
	QVERIFY(flight(110, 115).save(dir.path() + "/px4.ulg"));
	QVERIFY(flight(115.3, 120).save(dir.path() + "/px4_2.ulg"));
	QCOMPARE(FlightLog::filesIn(dir.path()).size(), 2);
	const FlightLog log = FlightLog::read(FlightLog::filesIn(dir.path()));
	QCOMPARE(text(log.valuesAt(112), "flightTime"), QString("00:00:12"));
	QCOMPARE(text(log.valuesAt(118), "flightTime"), QString("00:00:18"));
	const double before = log.valuesAt(114.9).value("flightDistance").toMap().value("value").toDouble();
	const double after = log.valuesAt(119.9).value("flightDistance").toMap().value("value").toDouble();
	QVERIFY2(after > before + 15, qPrintable(QString("%1 -> %2").arg(before).arg(after))); // it goes on, not from 0
}

void TestFlightLog::theTimeLineReadsItBesideItself()
{
	QTemporaryDir dir;
	QVERIFY(flight().save(dir.path() + "/px4.ulg"));
	TrialTimeline line;
	QSignalSpy read(&line, &TrialTimeline::telemetryLoaded);
	line.load(dir.path());
	QVERIFY(!line.telemetryReady());
	QTRY_VERIFY_WITH_TIMEOUT(line.telemetryReady(), 5000);
	QCOMPARE(line.telemetryProblem(), QString());
	QCOMPARE(line.telemetryAt(115).value("groundSpeed").toMap().value("text").toString(), QString("5.0"));
	line.load(QString()); // the playback ended
	QTRY_VERIFY_WITH_TIMEOUT(line.telemetryAt(115).isEmpty(), 5000);
}

QTEST_GUILESS_MAIN(TestFlightLog)
#include "test_flight_log.moc"
