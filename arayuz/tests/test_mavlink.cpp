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
	QCOMPARE(d.radio(), 234 * 100 / 254);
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

QTEST_GUILESS_MAIN(TestMavlink)
#include "test_mavlink.moc"
