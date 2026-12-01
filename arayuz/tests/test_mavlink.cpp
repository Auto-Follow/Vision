// Task group 2: the hand-written MAVLink decoder against frames written by pymavlink (tests/samples/mavlink, made once by
// make_mavlink_samples.py): v1, v2, signed v2, a wrong checksum, QGC's own heartbeat; mode names from AVAILABLE_MODES
// (no number tied to a name in the code); "no heartbeat for 3 s" = PX4 not there.
#include "mavlink_decoder.h"

#include <QFile>
#include <QtTest/QtTest>

namespace
{
QByteArray sample(const QString &name)
{
	QFile f(QStringLiteral(AF_TEST_DATA "/mavlink/") + name);
	return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
}

class TestMavlink : public QObject
{
	Q_OBJECT

private slots:
	void v2FramesOfOneDatagram();
	void modeNamesComeFromAvailableModes();
	void v1AndSigned();
	void badChecksumAndGroundStationAreIgnored();
	void heartbeatTimeout();
	void batteryWarningLevel();
	void anotherPx4sModeList();
	void aPauseKeepsTheModeList();
	void aNewListOfTheSameLengthReplacesTheOld();
	void textsOfFiftyAndHundred();
	void twoAutopilots();
};

void TestMavlink::v2FramesOfOneDatagram()
{
	MavlinkDecoder d;
	const QByteArray bytes = sample("v2_px4.bin");
	QVERIFY(!bytes.isEmpty());
	d.feed(bytes, 1000);
	QCOMPARE(d.frames(), quint64(9));
	QCOMPARE(d.badChecksums(), quint64(0));
	QCOMPARE(d.sysId(), 1);
	QVERIFY(d.armed());
	QCOMPARE(d.battery(), 71);
	QCOMPARE(d.altitude(), 9.2);
	QVERIFY(d.attitudeSeen());
	QVERIFY(qAbs(d.pitch() - (-0.1)) < 1e-6);
	QCOMPARE(d.health(1000).value("radio").toMap().value("remoteMargin").toDouble(), 85.0);
	QCOMPARE(d.radioErrors(), 7);
	const auto texts = d.takeTexts();
	QCOMPARE(texts.size(), 1);
	QCOMPARE(texts[0].severity, 4);
	QCOMPARE(texts[0].text, QString("Takeoff detected"));
	QVERIFY(d.takeTexts().isEmpty()); // taken once
}

void TestMavlink::modeNamesComeFromAvailableModes()
{
	const quint32 ext1 = (11u << 24) | (4u << 16), ext2 = (12u << 24) | (4u << 16), hold = (3u << 24) | (4u << 16);

	// before AVAILABLE_MODES: an external mode has no name, only its place
	QCOMPARE(MavlinkDecoder::builtinModeName(ext1), QString("Dış mod 1"));
	QCOMPARE(MavlinkDecoder::builtinModeName(hold), QString("Hold"));
	QCOMPARE(MavlinkDecoder::builtinModeName((8u << 24) | (4u << 16)), QString("Follow Target"));

	MavlinkDecoder d;
	d.feed(sample("v2_px4.bin"), 1000);
	QCOMPARE(d.flightMode(), QString("AUTO FOLLOW")); // the heartbeat says ext1, the name came from PX4's list
	QCOMPARE(d.modeName(hold), QString("Hold"));      // a standard mode has no name in the message: PX4's fixed one
	const auto modes = d.modes();
	QCOMPARE(modes.size(), 3);
	QCOMPARE(modes[0].name, QString("Hold"));         // in PX4's order
	QCOMPARE(modes[1].name, QString("AUTO FOLLOW"));
	QVERIFY(modes[1].selectable);
	QCOMPARE(modes[2].customMode, ext2);
	QVERIFY(!modes[2].selectable);                    // "(Mode not available)": not registered, not offered
	QCOMPARE(modes[2].name, QString("Dış mod 2"));
}

void TestMavlink::v1AndSigned()
{
	MavlinkDecoder d;
	d.feed(sample("v1_px4.bin"), 1000);
	QCOMPARE(d.frames(), quint64(2));
	QVERIFY(!d.armed());
	QCOMPARE(d.flightMode(), QString("Position"));
	QCOMPARE(d.battery(), 42);

	d.feed(sample("v2_signed.bin"), 1100);            // the 13 signature bytes are skipped, the frame is read
	QCOMPARE(d.frames(), quint64(3));
	QCOMPARE(d.flightMode(), QString("Follow Target"));
}

void TestMavlink::badChecksumAndGroundStationAreIgnored()
{
	MavlinkDecoder d;
	d.feed(sample("v2_gcs.bin"), 1000);               // QGC's heartbeat is not PX4's
	QVERIFY(!d.heartbeatSeen());
	d.feed(sample("v2_bad_crc.bin"), 1000);
	QVERIFY(!d.heartbeatSeen());
	QVERIFY(!d.armed());
	QCOMPARE(d.badChecksums(), quint64(1));
	d.feed(sample("v1_px4.bin") + sample("v2_px4.bin").left(20), 1000); // good frames, then a cut one at the end
	QVERIFY(d.heartbeatSeen());
	QCOMPARE(d.frames(), quint64(3));                 // QGC's heartbeat and the two v1 frames; not the cut one
}

void TestMavlink::heartbeatTimeout()
{
	MavlinkDecoder d;
	QVERIFY(!d.connected(0));
	d.feed(sample("v2_px4.bin"), 10000);
	QVERIFY(d.connected(10000));
	QVERIFY(d.connected(12999));
	QVERIFY(!d.connected(13000));                     // 3 s without a heartbeat: PX4 is not there
	d.feed(sample("v1_px4.bin"), 14000);
	QVERIFY(d.connected(14500));
}

// r4 O3: PX4's own warning level (BATTERY_STATUS.charge_state, an extension byte MAVLink 2 may cut) and when the battery
// was last heard of; pymavlink's frame
void TestMavlink::batteryWarningLevel()
{
	MavlinkDecoder d;
	QCOMPARE(d.batteryState(), -1);
	QCOMPARE(d.batteryMs(), 0.0);
	d.feed(sample("v2_px4.bin"), 1000);
	QCOMPARE(d.batteryMs(), 1000.0);   // SYS_STATUS
	QCOMPARE(d.batteryState(), -1);
	d.feed(sample("v2_battery_low.bin"), 2500);
	QCOMPARE(d.badChecksums(), quint64(0));
	QCOMPARE(d.batteryState(), 2);     // MAV_BATTERY_CHARGE_STATE_LOW
	QCOMPARE(d.batteryMs(), 2500.0);
	QCOMPARE(d.battery(), 71);         // the percentage stays SYS_STATUS's
	QCOMPARE(d.radioMs(), 1000.0);
}

// r4 D1: a PX4 opened again (another build) with a shorter list: its modes only, AUTO FOLLOW gone; a build whose
// AUTO FOLLOW is the second external mode: the name is there, but not as EXTERNAL1 ("mode ext1" would pick another)
void TestMavlink::anotherPx4sModeList()
{
	auto names = [](const MavlinkDecoder &d) {
		QStringList out;

		for (const auto &m : d.modes()) { out << m.name; }

		return out;
	};
	MavlinkDecoder d;
	d.feed(sample("v2_px4.bin"), 1000);
	QVERIFY(names(d).contains("AUTO FOLLOW"));
	d.feed(sample("v2_modes_kisa.bin"), 1500);  // the same system, a list of one
	QVERIFY2(!names(d).contains("AUTO FOLLOW"), qPrintable(names(d).join(", ")));   // old code: still offered
	QCOMPARE(d.modes().size(), 1);
	MavlinkDecoder e;
	e.feed(sample("v2_px4.bin"), 1000);
	e.feed(sample("v2_modes_ext2.bin"), 9000);  // PX4 back after 8 s without a heartbeat: another build
	quint32 autoFollow = 0;

	for (const auto &m : e.modes()) {
		if (m.name == "AUTO FOLLOW") { autoFollow = m.customMode; }
	}

	QCOMPARE(autoFollow, (12u << 24) | (4u << 16)); // EXTERNAL2: not what "mode ext1" selects
	QCOMPARE(e.modes().size(), 3);
}

// task group 12 (r6 K1): the sim paused for more than 3 s (PX4's heartbeat stops in lockstep), or the radio out of
// reach. The same PX4 comes back and does not send its list again: PX4 sends AVAILABLE_MODES only on request, and QGC
// asks at its first connection and when AVAILABLE_MODES_MONITOR's seq changes. So the list stays, as in QGC.
void TestMavlink::aPauseKeepsTheModeList()
{
	MavlinkDecoder d;
	d.feed(sample("v2_px4.bin"), 1000);
	QCOMPARE(d.flightMode(), QString("AUTO FOLLOW"));

	for (double at : {1000.0 + 3100, 4100.0 + 60000}) { // a pause of 3.1 s, then one of a minute
		d.feed(sample("v2_heartbeat_follow.bin"), at);
		QVERIFY(d.connected(at));
		QCOMPARE(d.flightMode(), QString("AUTO FOLLOW"));  // old code: "Dış mod 1"
		QCOMPARE(d.modes().size(), 3);                      // old code: none, so AUTO FOLLOW cannot be chosen
	}
}

// task group 12: the list is kept, so a new one must replace it although it is as long as the old one (QGC asked again)
void TestMavlink::aNewListOfTheSameLengthReplacesTheOld()
{
	MavlinkDecoder d;
	d.feed(sample("v2_px4.bin"), 1000);                // a list of 4 with AUTO FOLLOW (its first mode not received)
	d.feed(sample("v2_modes_yeni4.bin"), 1500);        // another list of 4, from its first mode
	QStringList names;

	for (const auto &m : d.modes()) { names << m.name; }

	QVERIFY2(!names.contains("AUTO FOLLOW"), qPrintable(names.join(", ")));
	QVERIFY2(names.contains("ANOTHER MODE"), qPrintable(names.join(", ")));
	QCOMPARE(d.modes().size(), 4);
}

// r4 D2: texts of exactly 50 and 100 characters (no shorter last chunk) reach Olaylar 1 s after their last chunk
void TestMavlink::textsOfFiftyAndHundred()
{
	MavlinkDecoder d;
	d.feed(sample("v2_px4.bin"), 1000);
	d.takeTexts(1000);
	d.feed(sample("v2_statustext_50.bin"), 1100);
	QList<MavlinkDecoder::Text> t = d.takeTexts(1200);
	QCOMPARE(t.size(), 1);                     // the 49 one at once
	QCOMPARE(t[0].text, QString(49, 'Q'));
	t = d.takeTexts(2200);                     // old code: never
	QCOMPARE(t.size(), 2);
	QStringList got{t[0].text, t[1].text};
	got.sort();
	QCOMPARE(got[0], QString(50, 'A') + QString(50, 'B'));
	QCOMPARE(got[1], QString("Preflight Fail: ekf2 missing data, check sensors!!"));
	QVERIFY(d.takeTexts(5000).isEmpty());
}

// r4 D3: two autopilots forwarded by QGC: the interface stays with the first and says there is a second
void TestMavlink::twoAutopilots()
{
	MavlinkDecoder d;
	d.feed(sample("v2_iki_arac.bin"), 1000);
	QCOMPARE(d.sysId(), 1);                    // old code: 2 (the last heartbeat's)
	QVERIFY(d.armed());
	QCOMPARE(d.flightMode(), QString("Hold"));
	QCOMPARE(d.otherSysId(1500), 2);
	QCOMPARE(d.otherSysId(5000), 0);           // gone for 3 s: no other any more
}

QTEST_GUILESS_MAIN(TestMavlink)
#include "test_mavlink.moc"
