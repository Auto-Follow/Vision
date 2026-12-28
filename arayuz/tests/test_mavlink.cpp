// Task group 2: the hand-written MAVLink decoder against frames written by pymavlink (tests/samples/mavlink, made once by
// make_mavlink_samples.py): v1, v2, signed v2, a wrong checksum, QGC's own heartbeat; mode names from AVAILABLE_MODES
// (no number tied to a name in the code); "no heartbeat for 3 s" = PX4 not there. Task group 12: two PX4 forwarded by
// QGC, two PX4 with one system id (telemetry logs with arrival times).
#include "mavlink_decoder.h"
#include "mavlink_source.h"

#include <QFile>
#include <QSet>
#include <QUdpSocket>
#include <QtEndian>
#include <QtTest/QtTest>

#include <algorithm>
#include <cmath>

namespace
{
QByteArray sample(const QString &name)
{
	QFile f(QStringLiteral(AF_TEST_DATA "/mavlink/") + name);
	return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// the size of the MAVLink frame (v1, v2, signed v2) that starts at at
int frameSize(const QByteArray &bytes, int at)
{
	const int len = uchar(bytes[at + 1]);
	return uchar(bytes[at]) == 0xFD ? 12 + len + ((uchar(bytes[at + 2]) & 0x01) ? 13 : 0) : 8 + len;
}

// the MAVLink frames of a byte file one by one
QList<QByteArray> frames(const QByteArray &bytes)
{
	QList<QByteArray> out;

	for (int i = 0; i + 2 < bytes.size(); i += frameSize(bytes, i)) { out << bytes.mid(i, frameSize(bytes, i)); }

	return out;
}

// a telemetry log (.tlog, as QGC and MAVProxy write it): each frame after its arrival time, 8 bytes big-endian [us]
struct Arrival {
	double ms{0};
	QByteArray frame;
};
// the .tlog files are made at test time in the build folder (make_mavlink_samples: rule 9, no logs in the repository)
QList<Arrival> tlog(const QString &name)
{
	QFile f(QStringLiteral(AF_MADE_DATA "/mavlink/") + name);
	const QByteArray bytes = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
	QList<Arrival> out;

	for (int i = 0; i + 10 < bytes.size(); i += 8 + frameSize(bytes, i + 8)) {
		quint64 us = 0;

		for (int k = 0; k < 8; k++) { us = (us << 8) | uchar(bytes[i + k]); }

		out << Arrival{double(us) / 1000.0, bytes.mid(i + 8, frameSize(bytes, i + 8))};
	}

	return out;
}

// what the interface shows at now [ms], for the failure messages
QString shown(const MavlinkDecoder &d, double nowMs)
{
	QStringList names;

	for (const auto &m : d.modes()) { names << m.name; }

	return QStringLiteral("system %1, connected %2, other %3, mode \"%4\", armed %5, battery %6, height %7, attitude %8, list [%9]")
	       .arg(d.sysId()).arg(d.connected(nowMs)).arg(d.otherSysId(nowMs)).arg(d.flightMode()).arg(d.armed()).arg(d.battery())
	       .arg(d.altitude()).arg(d.attitudeSeen()).arg(names.join(", "));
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
	void aSilentVehicleStaysShown();
	void aVehicleOpenedAfterTheOldOneClosedIsShown();
	void inRealFlightTheFirstVehicleStaysShown();
	void twoAutopilotsOnOneSystemId();
	void oneAutopilotOverTwoLinksIsOne();
	void aLossyLinkIsNotTwoAutopilots();
	void aPausedOrSteppedSimIsNotTwoAutopilots();
	void onePx4sLateFramesAreNotTwoAutopilots();
	void twoAutopilotsThatBooted30SecondsApart();
	void knownLimitTwoAutopilotsThatBootedWithin20Seconds();
	void twoLinksOfOnePx4AreCountedApart();
	void theRadioAloneAfterTheUsbCableIsPulled();
	void oneLossyLinkIsOneLinkAndItsLossIsShown();
	void batteryOldAfterThreeOfItsIntervals();
	void batteryOfOneMessage();
	void bridgeModesOnlyInTheSimForTheShownPx4WithoutQgcsList();
	// QGC's telemetry bar, as QGC v5.1.4 computes it
	void qgcBarFromItsMessages();
	void qgcNumbersAsQgcWritesThem();
	void qgcDistanceIsQtsDistanceTo();
	void qgcFlightTimeAndDistanceFollowArmAndDisarm();
	void qgcPositionFromGpsRawIntOnlyWithoutGlobalPosition();
	void gpsOfTheShownPx4();
	void qgcBarOfAnotherPx4StartsAnew();
	// QGC's attitude indicator, "Next WP distance" and battery
	void qgcAttitudeIndicatorReadsRollAndPitchAsQgc();
	void pitchStaysANumberStraightUpAndDown();
	void qgcNextWaypointDistanceAsQgc();
	void qgcBatteryAsQgc();
	// the 3D attitude view: every ATTITUDE of the shown PX4 counted, its rate, and the source's own fast path
	void attitudeCountedWithItsRate();
	void theSourceGivesEveryAttitude();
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

// PX4's own warning level (BATTERY_STATUS.charge_state, an extension byte MAVLink 2 may cut) and when the battery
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
	QCOMPARE(d.battery(), 64);         // BATTERY_STATUS's, as QGC
	QCOMPARE(d.radioMs(), 1000.0);
}

// a PX4 opened again (another build) with a shorter list: its modes only, AUTO FOLLOW gone; a build whose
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

// the sim paused for more than 3 s (PX4's heartbeat stops in lockstep), or the radio out of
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

// texts of exactly 50 and 100 characters (no shorter last chunk) reach Olaylar 1 s after their last chunk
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

// two autopilots forwarded by QGC: the interface stays with the first and says there is a second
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

// QGC forwards system 1 (the real drone: AUTO FOLLOW, armed) and system 2 (a SITL left open:
// Position, disarmed, with a mode list of its own). System 1's radio is out for 3.1 s while system 2 talks, then both
// talk for a minute. QGC 5.1.4 keeps its active vehicle (the first one, MultiVehicleManager) and says "Communication
// lost"; the interface stays with system 1 too and shows nothing of system 2's.
void TestMavlink::aSilentVehicleStaysShown()
{
	const QByteArray two = frames(sample("v2_iki_arac.bin")).value(1); // system 2's heartbeat
	MavlinkDecoder d;
	d.feed(sample("v2_px4.bin"), 1000);
	d.feed(sample("v2_arac2.bin"), 1500);

	for (double at : {2500.0, 3500.0, 4100.0}) { d.feed(two, at); }

	// old code: system 2, "Position", disarmed, battery 71 (system 1's), no list
	QVERIFY2(d.sysId() == 1 && !d.connected(4100) && d.otherSysId(4100) == 2 && d.flightMode() == "AUTO FOLLOW" && d.armed()
		 && d.battery() == 71 && d.modes().size() == 3, qPrintable(shown(d, 4100)));
	QVERIFY(qAbs(d.pitch() - (-0.1)) < 1e-6);   // system 2's attitude not taken

	for (int k = 0; k < 60; k++) {
		d.feed(sample("v2_heartbeat_follow.bin"), 4600 + 1000 * k);
		d.feed(two, 5100 + 1000 * k);
	}

	// old code: system 2 for the whole minute
	QVERIFY2(d.sysId() == 1 && d.connected(64200) && d.otherSysId(64200) == 2 && d.flightMode() == "AUTO FOLLOW" && d.armed()
		 && d.modes().size() == 3, qPrintable(shown(d, 64200)));
}

// the sim: PX4 closed, another instance opened (system 2; its first heartbeat 4 s after system 1's last: never
// heard together). The interface shows it with its own values only: no battery and no height of system 1's, its own
// list. System 1 comes back while system 2 talks: QGC's active vehicle was system 1 all the time (QGC removes a vehicle
// only when its link closes), so it is shown again, with its list (PX4 sends it only on request) and nothing of 2's.
// only in the sim mode (the interface opened with --kip sim, or Simülasyon chosen in the top bar)
void TestMavlink::aVehicleOpenedAfterTheOldOneClosedIsShown()
{
	const QByteArray two = frames(sample("v2_iki_arac.bin")).value(1);
	MavlinkDecoder d;
	d.setSimMode(true);
	d.feed(sample("v2_px4.bin"), 1000);
	d.feed(sample("v2_arac2.bin"), 5000);
	QStringList names;

	for (const auto &m : d.modes()) { names << m.name; }

	// old code: battery 71 and height 9.2, system 1's
	QVERIFY2(d.sysId() == 2 && d.connected(5000) && d.otherSysId(5000) == 0 && d.flightMode() == "Position" && !d.armed()
		 && d.battery() == -1 && d.batteryMs() == 0 && d.altitude() == 0 && d.groundSpeed() == 0
		 && names == QStringList({"Position", "ANOTHER MODE"}), qPrintable(shown(d, 5000)));
	QVERIFY(qAbs(d.pitch() - 0.3) < 1e-6);      // its own attitude

	for (double at : {6000.0, 7000.0, 8000.0}) { d.feed(two, at); }

	d.feed(sample("v2_heartbeat_follow.bin"), 8500);
	// old code: system 2 stays
	QVERIFY2(d.sysId() == 1 && d.connected(8500) && d.otherSysId(8500) == 2 && d.flightMode() == "AUTO FOLLOW" && d.armed()
		 && d.battery() == -1 && !d.attitudeSeen() && d.modes().size() == 3, qPrintable(shown(d, 8500)));
}

// real flight. The drone (system 1: AUTO FOLLOW, armed, 71 %, 9.2 m) is shown; its radio is out for 4 s and
// meanwhile a SITL left open behind it (system 2) is heard for the first time. QGC 5.1.4 keeps its active vehicle (the
// first one: MultiVehicleManager.cc:129-133, the second only gets "Connected to Vehicle n") and says "Communication
// lost"; the interface must not show the SITL's mode and "disarmed" as the drone's, nor say "connected". A decoder not
// told its mode keeps QGC's rule too. Chosen the sim mode later, the sim's exception holds from the next heartbeat.
void TestMavlink::inRealFlightTheFirstVehicleStaysShown()
{
	const QByteArray two = frames(sample("v2_iki_arac.bin")).value(1);

	for (const bool told : {true, false}) {
		MavlinkDecoder d;

		if (told) { d.setSimMode(false); }

		d.feed(sample("v2_px4.bin"), 1000);
		d.feed(sample("v2_arac2.bin"), 5000);
		// old code: system 2, connected, "Position", disarmed, no battery, its list
		QVERIFY2(d.sysId() == 1 && !d.connected(5000) && d.otherSysId(5000) == 2 && d.flightMode() == "AUTO FOLLOW" && d.armed()
			 && d.battery() == 71 && d.altitude() == 9.2 && d.modes().size() == 3, qPrintable(shown(d, 5000)));
		QVERIFY(qAbs(d.pitch() - (-0.1)) < 1e-6);   // system 2's attitude not taken

		for (double at : {6000.0, 7000.0, 8000.0}) { d.feed(two, at); }

		QVERIFY2(d.sysId() == 1 && !d.connected(8000) && d.otherSysId(8000) == 2, qPrintable(shown(d, 8000)));
		d.feed(sample("v2_heartbeat_follow.bin"), 8500);  // the radio back
		QVERIFY2(d.sysId() == 1 && d.connected(8500) && d.otherSysId(8500) == 2 && d.flightMode() == "AUTO FOLLOW" && d.armed()
			 && d.battery() == 71, qPrintable(shown(d, 8500)));
	}

	// the mode changed while system 1 is silent: in the sim system 2 (first heard after 1 had been silent for 3 s) is
	// shown at its next heartbeat; back in real flight, the vehicle shown stays
	MavlinkDecoder d;
	d.setSimMode(false);
	d.feed(sample("v2_px4.bin"), 1000);
	d.feed(two, 5000);
	QCOMPARE(d.sysId(), 1);
	d.setSimMode(true);
	QVERIFY(d.simMode());
	d.feed(two, 6000);
	QVERIFY2(d.sysId() == 2 && d.connected(6000) && d.battery() == -1, qPrintable(shown(d, 6000)));
	d.setSimMode(false);
	d.feed(two, 7000);
	QCOMPARE(d.sysId(), 2);
}

// a real drone (Hold, armed, over a SiK radio) and a SITL of instance 0 left open (Position,
// disarmed, over UDP), both system 1, for 12 s; then the SITL is closed. Their messages cannot be told apart (QGC
// cannot either: one vehicle per system id) and the old code showed the two modes in turn without a word. The clocks in
// their ATTITUDE and GLOBAL_POSITION_INT go back and forth between the drone's and the SITL's: named within 5 s (four
// steps back, each 1 s or more after the last; 1 s before), then all the time the two talk, and no more 10 s after the
// SITL is closed.
void TestMavlink::twoAutopilotsOnOneSystemId()
{
	const QList<Arrival> log = tlog("v2_ayni_numara_iki_arac.tlog");
	QVERIFY(log.size() > 600);
	MavlinkDecoder d;
	double named = -1, lastNamed = -1;
	int quietWhileTwo = 0, other = 0;
	QSet<QString> modes;

	for (const Arrival &a : log) {
		const double now = 1000 + a.ms;
		d.feed(a.frame, now);
		other = std::max(other, d.otherSysId(now));

		if (d.duplicateSysId(now)) {
			named = named < 0 ? a.ms : named;
			lastNamed = a.ms;
		} else if (named >= 0 && a.ms < 12000) {
			quietWhileTwo++;
		}

		if (a.ms < 12000) { modes << d.flightMode(); }
	}

	qInfo("named from %.0f ms to %.0f ms (the SITL's last frame at 12 s); modes shown meanwhile: %s", named, lastNamed,
	      qPrintable(QStringList(modes.values()).join(", ")));
	QVERIFY2(named >= 0 && named < 5000, qPrintable(QString::number(named)));
	QCOMPARE(quietWhileTwo, 0);
	QVERIFY2(lastNamed >= 12000 && lastNamed < 22000, qPrintable(QString::number(lastNamed)));
	QVERIFY(!d.duplicateSysId(1000 + log.last().ms));
	QCOMPARE(d.sysId(), 1);
	QCOMPARE(other, 0);                                  // the "another system" cannot see it
	QVERIFY(modes.contains("Hold") && modes.contains("Position")); // what is shown meanwhile: the two in turn
}

// no false alarm: ONE PX4 heard over USB and over a SiK radio at once (QGC forwards both links). Each link has its
// own sequence counter (PX4: one per MAVLink instance), so the counters jump as with two PX4; the clock is one.
void TestMavlink::oneAutopilotOverTwoLinksIsOne()
{
	const QList<Arrival> log = tlog("v2_tek_arac_iki_baglanti.tlog");
	QVERIFY(log.size() > 1000);
	MavlinkDecoder d;
	int named = 0;

	for (const Arrival &a : log) {
		d.feed(a.frame, 1000 + a.ms);
		named += d.duplicateSysId(1000 + a.ms);
	}

	QCOMPARE(named, 0);
	const QVariantMap link = d.health(1000 + log.last().ms).value("link").toMap();
	qInfo("%d frames; link quality %d %%, links %d, gaps %d, late %d", int(log.size()), link.value("quality").toInt(),
	      link.value("links").toInt(), link.value("gaps").toInt(), link.value("late").toInt());
	// the sequence numbers alone say two: two links, not two PX4 (over the mix of the two Mission Planner's way saw
	// 246 gaps and 259 late frames)
	QCOMPARE(link.value("links").toInt(), 2);
}

// no false alarm on one PX4's bad link: a sample (every 10th frame lost), all at once and frame by frame; and a
// log of 40 s with 15 % lost, a burst of 1.5 s, the link out for 4 s, a wandering delay, repeated and swapped frames,
// and PX4 restarting (its clock and its counter from 0)
void TestMavlink::aLossyLinkIsNotTwoAutopilots()
{
	MavlinkDecoder once, oneByOne;
	once.feed(sample("health_dropped.bin"), 1000);
	QVERIFY(once.attitudeSeen() && !once.duplicateSysId(1000));
	const QList<QByteArray> dropped = frames(sample("health_dropped.bin"));
	int named = 0;

	for (int k = 0; k < dropped.size(); k++) {
		oneByOne.feed(dropped[k], 1000 + 10 * k);
		named += oneByOne.duplicateSysId(1000 + 10 * k);
	}

	QCOMPARE(named, 0);
	QVERIFY(oneByOne.health(1000 + 10 * dropped.size()).value("link").toMap().value("lost").toDouble() > 0);

	const QList<Arrival> log = tlog("v2_tek_arac_kayipli.tlog");
	MavlinkDecoder d;
	bool silent = false;

	for (const Arrival &a : log) {
		const double now = 1000 + a.ms;
		silent = silent || (d.heartbeatSeen() && !d.connected(now));
		d.feed(a.frame, now);
		named += d.duplicateSysId(now);
	}

	QCOMPARE(named, 0);
	QVERIFY(silent);                                     // the link was out for more than 3 s
	const QVariantMap link = d.health(1000 + log.last().ms).value("link").toMap();
	qInfo("%d frames; link quality %d %%, gaps %d, late %d, lost %.0f", int(log.size()), link.value("quality").toInt(),
	      link.value("gaps").toInt(), link.value("late").toInt(), link.value("lost").toDouble());
	QVERIFY2(link.value("gaps").toInt() > 50 && link.value("late").toInt() > 0,
		 qPrintable(QString("gaps %1, late %2").arg(link.value("gaps").toInt()).arg(link.value("late").toInt())));
	QVERIFY(!d.armed() && d.battery() == 63);            // the PX4 after its restart
}

// no false alarm in the sim: one SITL on the sim's clock (lockstep: its time and its sending stop while paused),
// paused for 5 s, six steps of 0.1 s 0.7 s apart, at half speed for 10 s, paused again for 2 s. Its boot moment on
// this clock moves on each time and never comes back.
void TestMavlink::aPausedOrSteppedSimIsNotTwoAutopilots()
{
	const QList<Arrival> log = tlog("v2_sitl_duraklatma.tlog");
	QVERIFY(log.size() > 400);
	MavlinkDecoder d;
	int named = 0;
	bool silent = false;

	for (const Arrival &a : log) {
		const double now = 1000 + a.ms;
		silent = silent || (d.heartbeatSeen() && !d.connected(now));
		d.feed(a.frame, now);
		named += d.duplicateSysId(now);
	}

	QCOMPARE(named, 0);
	QVERIFY(silent);                                     // the pause of 5 s
	QCOMPARE(d.sysId(), 1);
	QCOMPARE(d.flightMode(), QString("Position"));
}

namespace
{
// a telemetry log through a decoder, frame by frame
struct Heard {
	int frames{0}, named{0}, silences{0};              // silences: the shown PX4 not heard for 3 s
	double firstNamed{-1}, lastNamed{-1};
	int stepsBack{0};                                  // ATTITUDE's time stamp went back by more than 3 s
	double farthestBack{0};                            // the farthest of them [ms]
};

Heard hear(MavlinkDecoder &d, const QString &name)
{
	Heard h;
	bool wasConnected = false;
	qint64 last = -1;

	for (const Arrival &a : tlog(name)) {
		const double now = 1000 + a.ms;
		h.frames++;
		h.silences += wasConnected && !d.connected(now);
		d.feed(a.frame, now);
		wasConnected = d.connected(now);

		if (d.duplicateSysId(now)) {
			h.named++;
			h.firstNamed = h.firstNamed < 0 ? a.ms : h.firstNamed;
			h.lastNamed = a.ms;
		}

		if (uchar(a.frame[7]) == 30 && a.frame[8] == 0 && a.frame[9] == 0) { // ATTITUDE: time_boot_ms first
			const qint64 boot = qFromLittleEndian<quint32>(a.frame.constData() + 10);

			if (last - boot > 3000) {
				h.stepsBack++;
				h.farthestBack = std::max(h.farthestBack, double(last - boot));
			}

			last = boot;
		}
	}

	qInfo("%s: %d frames, %d silences of 3 s, the time stamp %d times more than 3 s back (%.0f ms at most); \"two PX4\" on "
	      "%d frames (from %.0f ms to %.0f ms)", qPrintable(name), h.frames, h.silences, h.stepsBack, h.farthestBack, h.named,
	      h.firstNamed, h.lastNamed);
	return h;
}
}

// ONE PX4 whose frames come late is never called two. In turn:
//  - QGC stops forwarding for 3.5 s and 4.5 s (its thread busy) and sends the backlog at once: the boot moment seen
//    jumps late and slides back to where it was;
//  - a SITL at the sim's rates stalls for 4 s twice in 6 s and a full receive buffer keeps only the first 0.4 s of each
//    backlog: the boot moment jumps 4 s back at once, for both message kinds;
//  - over USB and a radio at once: the radio's backlog of 15 s comes over 4 s among USB's fresh frames (and one of 5 s
//    at once): the time stamps go back and forth by up to 15 s;
//  - the same while PX4 restarts: the radio's frames of the old clock among USB's of the new one, over 7 s; and with the
//    USB cable out before the restart, so that the radio's old frames are newer than all USB brought (over 2 s);
//  - a SITL closed and opened again with its number four times, 5 s apart.
void TestMavlink::onePx4sLateFramesAreNotTwoAutopilots()
{
	struct Case {
		const char *name;
		int silences;        // what the log is about: the shown PX4 not heard for 3 s,
		int stepsBack;       // the time stamp back by more than 3 s (at least)
		double farthestMs;   // and the farthest of them (at least)
	};
	const Case cases[] = {
		{"v2_tek_arac_takilma.tlog", 2, 0, 0}, {"v2_tek_sitl_takilma_tasma.tlog", 2, 0, 0},
		{"v2_usb_telsiz_birikti.tlog", 0, 30, 14000}, {"v2_yeniden_baslama_birikti.tlog", 0, 30, 700000},
		{"v2_usb_cekildi_birikti.tlog", 1, 5, 700000}, {"v2_sitl_yeniden_acildi.tlog", 0, 4, 20000},
	};
	QStringList wrong;                                   // all the logs before failing

	for (const Case &c : cases) {
		MavlinkDecoder d;
		const Heard h = hear(d, c.name);
		QVERIFY(h.frames > 500);
		QVERIFY2(h.silences == c.silences && h.stepsBack >= c.stepsBack && h.farthestBack >= c.farthestMs, c.name);
		QCOMPARE(d.sysId(), 1);
		QVERIFY(d.attitudeSeen());

		if (h.named != 0) { wrong << QStringLiteral("%1: \"two PX4\" on %2 frames, from %3 ms").arg(c.name).arg(h.named).arg(h.firstNamed); }
	}

	QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join("; ")));
}

// two PX4 that booted 30 s apart (a noisy radio, 5 % lost, and a SITL) are named within 6 s and stay named
void TestMavlink::twoAutopilotsThatBooted30SecondsApart()
{
	MavlinkDecoder d;
	const Heard h = hear(d, "v2_ayni_numara_30sn.tlog");
	QVERIFY2(h.named > 0 && h.firstNamed < 6000, qPrintable(QString::number(h.firstNamed)));
	int after = 0;

	for (const Arrival &a : tlog("v2_ayni_numara_30sn.tlog")) { after += a.ms >= h.firstNamed; }

	QVERIFY2(h.named >= after - 2, qPrintable(QStringLiteral("named on %1 of %2 frames").arg(h.named).arg(after)));
}

// a KNOWN LIMIT, not a wish: two PX4 that booted less than CLOCK_MATCH_MS (20 s) apart cannot be told from one PX4
// heard over USB and over a radio that gives out its backlog (v2_usb_telsiz_birikti.tlog), so they are not named: a
// false "two PX4" in flight is worse than a missed one. A rule that tells them apart may change this test.
void TestMavlink::knownLimitTwoAutopilotsThatBootedWithin20Seconds()
{
	MavlinkDecoder d;
	const Heard h = hear(d, "v2_ayni_numara_10sn.tlog");
	QVERIFY(h.stepsBack > 30);
	QCOMPARE(h.named, 0);
}

namespace
{
// what Durum's Bağlantı reads (health.link), frame by frame through a telemetry log
struct LinkRun {
	int frames{0}, notGreenAfter{0}, maxLinks{0};
	double firstTwoLinksMs{-1};
	QVariantMap last;
};
LinkRun runLink(const QList<Arrival> &log, double greenFromMs, double greenUntilMs = 1e18)
{
	LinkRun r;
	MavlinkDecoder d;

	for (const Arrival &a : log) {
		const double now = 1000 + a.ms;
		d.feed(a.frame, now);
		const QVariantMap link = d.health(now).value("link").toMap();
		const int links = link.value("links").toInt();
		r.maxLinks = std::max(r.maxLinks, links);

		if (r.firstTwoLinksMs < 0 && links == 2) { r.firstTwoLinksMs = a.ms; }

		if (a.ms >= greenFromMs && a.ms < greenUntilMs) { r.notGreenAfter += link.value("bars").toInt() < 3; }

		r.frames++;
		r.last = link;
	}

	return r;
}

QString linkText(const QVariantMap &link)
{
	QStringList each;

	for (const QVariant &q : link.value("linkQualities").toList()) { each << QString::number(q.toInt()); }

	return QStringLiteral("quality %1 %, bars %2, links %3 [%4], lost %5 / received %6, gaps %7, late %8, QGC %9 %")
	       .arg(link.value("quality").toInt()).arg(link.value("bars").toInt()).arg(link.value("links").toInt())
	       .arg(each.join(", ")).arg(link.value("lost").toDouble(), 0, 'f', 1).arg(link.value("received").toDouble(), 0, 'f', 1)
	       .arg(link.value("gaps").toInt()).arg(link.value("late").toInt()).arg(link.value("qgcPercent").toDouble(), 0, 'f', 1);
}
}

// ONE PX4 over USB and a SiK radio at once. QGC counts each of its links apart (MAVLinkProtocol.cc:
// _updateCounters per mavlinkChannel) and forwards both: the interface gets two sequences of one sender mixed, and
// Mission Planner's way over the mix counted the other link's frames as lost (3 %, red). Each sequence is counted
// apart: the better link is shown (USB, 100 %), the radio's own loss (5 %) stays in the list.
void TestMavlink::twoLinksOfOnePx4AreCountedApart()
{
	const LinkRun r = runLink(tlog("v2_tek_arac_iki_baglanti.tlog"), 3000);
	qInfo("%d frames; two links seen at %.0f ms; frames after 3 s not green %d; %s", r.frames, r.firstTwoLinksMs,
	      r.notGreenAfter, qPrintable(linkText(r.last)));
	QVERIFY2(r.last.value("quality").toInt() >= 95, qPrintable(linkText(r.last)));
	QCOMPARE(r.last.value("bars").toInt(), 3);
	QCOMPARE(r.notGreenAfter, 0);
	QCOMPARE(r.last.value("links").toInt(), 2);
	QVERIFY(r.firstTwoLinksMs >= 0 && r.firstTwoLinksMs < 3000);
	const QVariantList each = r.last.value("linkQualities").toList();
	QCOMPARE(each.size(), 2);
	QVERIFY2(each[1].toInt() >= 85 && each[1].toInt() < 100, qPrintable(linkText(r.last))); // the radio's own loss
	QVERIFY2(r.last.value("qgcPercent").toDouble() < 10, qPrintable(linkText(r.last)));
}

// USB and radio for 25 s with their counters close at first (12 and 15), then the USB cable is pulled: green all
// along, and 10 s after the last frame of USB one link again, with the radio's own quality (its 5 % loss), not the mix's
void TestMavlink::theRadioAloneAfterTheUsbCableIsPulled()
{
	const QList<Arrival> log = tlog("v2_usb_cikiyor.tlog");
	QVERIFY(log.size() > 1500);
	const LinkRun r = runLink(log, 8000);
	qInfo("%d frames; two links seen at %.0f ms; frames after 8 s not green %d; at the end: %s", r.frames, r.firstTwoLinksMs,
	      r.notGreenAfter, qPrintable(linkText(r.last)));
	QVERIFY(r.firstTwoLinksMs >= 0 && r.firstTwoLinksMs < 8000);
	QCOMPARE(r.notGreenAfter, 0);
	QCOMPARE(r.last.value("links").toInt(), 1);
	QVERIFY2(r.last.value("quality").toInt() >= 85 && r.last.value("quality").toInt() < 100, qPrintable(linkText(r.last)));
}

// No false alarm: ONE link that loses badly is one link, and its loss is shown as before (Mission Planner's way
// over every frame of the sender: the values below are the old code's). The radio of a recorded log (15 %,
// a burst, 4 s out, repeats, swaps, a restart), a fast link of the sim's rate losing as badly, the every-10th-frame
// sample frame by frame, and a paused and stepped SITL.
void TestMavlink::oneLossyLinkIsOneLinkAndItsLossIsShown()
{
	struct Old { QString name; int quality, gaps, late; double lost, qgc; };
	const QList<Old> old{{"v2_tek_arac_kayipli.tlog", 35, 90, 7, 384.4, 84.5}, {"v2_tek_arac_hizli_kayipli.tlog", 62, 392, 96, 826.0, 89.9},
		{"v2_sitl_duraklatma.tlog", 100, 0, 0, 0.0, 0.0}};

	for (const Old &o : old) {
		const LinkRun r = runLink(tlog(o.name), 1e18);
		qInfo("%s: %d frames, most links %d; at the end: %s", qPrintable(o.name), r.frames, r.maxLinks, qPrintable(linkText(r.last)));
		QVERIFY2(r.maxLinks <= 1, qPrintable(o.name));
		QCOMPARE(r.last.value("quality").toInt(), o.quality);
		QCOMPARE(r.last.value("gaps").toInt(), o.gaps);
		QCOMPARE(r.last.value("late").toInt(), o.late);
		QCOMPARE(qRound(r.last.value("lost").toDouble() * 10), qRound(o.lost * 10));
		QCOMPARE(qRound(r.last.value("qgcPercent").toDouble() * 10), qRound(o.qgc * 10));
	}

	MavlinkDecoder oneByOne;
	const QList<QByteArray> dropped = frames(sample("health_dropped.bin"));
	int maxLinks = 0;

	for (int k = 0; k < dropped.size(); k++) {
		oneByOne.feed(dropped[k], 1000 + 10 * k);
		maxLinks = std::max(maxLinks, oneByOne.health(1000 + 10 * k).value("link").toMap().value("links").toInt());
	}

	const QVariantMap link = oneByOne.health(1000 + 10 * dropped.size()).value("link").toMap();
	qInfo("health_dropped.bin: %d frames, most links %d; at the end: %s", int(dropped.size()), maxLinks, qPrintable(linkText(link)));
	QVERIFY(maxLinks <= 1);
	QCOMPARE(link.value("quality").toInt(), 90);
	QCOMPARE(link.value("lost").toDouble(), 29.0);
}

// the battery is old after 3 of its measured intervals, at least 5 s. SYS_STATUS every 6.5 s (a 1200 B/s
// radio whose buffer filled) is never old while it keeps coming; when it stops it is old after 19.5 s; before its
// interval is known (one message) after 5 s; every 3.5 s (measured) after 10.5 s, never between two
void TestMavlink::batteryOldAfterThreeOfItsIntervals()
{
	const QByteArray battery = sample("v2_batarya_58.bin");

	for (const double every : {6500.0, 3500.0}) {
		MavlinkDecoder d;
		d.feed(battery, 1000);
		QVERIFY(!d.batteryStale(1000 + 4900));
		QVERIFY(d.batteryStale(1000 + 5100));                          // one message: 1 s assumed, 5 s at least
		int stale = 0;

		for (int k = 1; k <= 5; k++) {
			d.feed(battery, 1000 + every * k);

			for (double t = 1000 + every * k; t < 1000 + every * (k + 1); t += 100) { stale += k < 5 && d.batteryStale(t); }
		}

		QCOMPARE(stale, 0);
		QCOMPARE(d.batteryInterval(), every / 1000.0);
		const double last = 1000 + every * 5, limit = std::max(3 * every, 5000.0);
		QVERIFY(!d.batteryStale(last + limit - 100));
		QVERIFY(d.batteryStale(last + limit + 100));
		QCOMPARE(d.battery(), 58);
	}

	QVERIFY(!MavlinkDecoder().batteryStale(1e9));                      // never heard of: not "old" (Durum says "—")

	// a radio that loses most of its frames: every 13 s, three of them would be 39 s; old after 20 s at the latest
	MavlinkDecoder d;

	for (int k = 0; k <= 5; k++) { d.feed(battery, 1000 + 13000 * k); }

	QCOMPARE(d.batteryInterval(), 13.0);
	QVERIFY(!d.batteryStale(66000 + 19900));
	QVERIFY(d.batteryStale(66000 + 20100));
}

// 19.3 %: PX4 rounds it up in SYS_STATUS (20) and to the nearest in BATTERY_STATUS (19), which QGC and the Battery gauge
// show. Durum's is the same one, whichever comes first; SYS_STATUS's only while BATTERY_STATUS is not there. The interval
// is that message's own: both at one rate, 0.1 s apart (MAV_0_MODE's low bandwidth), never look old in turn
void TestMavlink::batteryOfOneMessage()
{
	const QByteArray status = sample("v2_batarya_durum_19.bin"), sys = sample("v2_batarya_sys_20.bin");
	MavlinkDecoder d;
	d.feed(sys, 1000);
	QCOMPARE(d.battery(), 20);         // nothing else yet
	QCOMPARE(d.batteryState(), -1);
	int wrong = 0, old = 0;

	for (int k = 0; k < 40; k++) {
		const double t = 1100 + 2000 * k;
		d.feed(status, t);
		wrong += d.battery() != 19;
		d.feed(sys, t + 100);
		wrong += d.battery() != 19;

		for (double at = t; at < t + 2000; at += 100) { old += d.batteryStale(at); }
	}

	QCOMPARE(wrong, 0);
	QCOMPARE(old, 0);
	QCOMPARE(d.batteryInterval(), 2.0);
	QCOMPARE(d.qgcValues(0).value("battery").toMap().value("text").toString(), QString("19"));

	// BATTERY_STATUS stops, SYS_STATUS goes on: taken over before the old one counts as old; its warning level stays
	const double last = 1100 + 2000 * 39;
	QCOMPARE(d.batteryMs(), last);
	old = 0;

	for (double t = last + 100; t <= last + 20000; t += 100) {
		if (std::fmod(t - last - 100, 2000) == 0) { d.feed(sys, t); }

		old += d.batteryStale(t);
	}

	QCOMPARE(old, 0);
	QCOMPARE(d.battery(), 20);
	QCOMPARE(d.batteryState(), 1);
	d.feed(status, last + 21000);      // ... and it comes back
	QCOMPARE(d.battery(), 19);

	// a second battery is not the one shown
	MavlinkDecoder two;
	two.feed(sample("v2_qgc_batarya.bin"), 1000); // battery 0 (76 %, critical), then battery 1 (10 %, ok)
	QCOMPARE(two.battery(), 76);
	QCOMPARE(two.batteryState(), 3);
}

// opened after QGC, the interface never gets PX4's AVAILABLE_MODES; in the sim
// the PX4 bridge asks for them on its own link and sends them in its Dron message. Used only in the sim, only for the
// PX4 shown (its system id), only while QGC's list did not come; named by the same rule as QGC's
void TestMavlink::bridgeModesOnlyInTheSimForTheShownPx4WithoutQgcsList()
{
	const quint32 ext1 = (11u << 24) | (4u << 16), ext2 = (12u << 24) | (4u << 16), position = 3u << 16;
	auto mode = [](quint32 custom, const QString &name, bool selectable) {
		return QVariantMap{{"custom_mode", double(custom)}, {"name", name}, {"selectable", selectable}};
	};
	QVariantMap available{{"system", 1}, {"seq", 1},
		{"modes", QVariantList{mode(position, "", true), mode(ext1, "AUTO FOLLOW", true), mode(ext2, "(Mode not available)", false)}}};

	MavlinkDecoder real; // real flight (no bridge there): QGC's rule alone
	real.feed(sample("v2_heartbeat_follow.bin"), 1000);
	real.setBridgeModes(available);
	QCOMPARE(real.flightMode(), QString("Dış mod 1"));
	QVERIFY(real.modes().isEmpty());
	QCOMPARE(real.modesSource(), QString());

	MavlinkDecoder d;
	d.setSimMode(true);
	d.feed(sample("v2_heartbeat_follow.bin"), 1000);
	QCOMPARE(d.flightMode(), QString("Dış mod 1")); // old code: so, whatever the bridge says
	d.setBridgeModes(available);
	QCOMPARE(d.flightMode(), QString("AUTO FOLLOW"));
	QCOMPARE(d.modesSource(), QString("kopru"));
	const auto modes = d.modes();
	QCOMPARE(modes.size(), 3);                          // in PX4's order
	QCOMPARE(modes[0].name, QString("Position"));       // a standard mode has no name: PX4's fixed one
	QVERIFY(modes[1].selectable);
	QCOMPARE(modes[2].name, QString("Dış mod 2"));      // not registered: not offered
	QVERIFY(!modes[2].selectable);

	available["system"] = 29;                           // another PX4's list
	d.setBridgeModes(available);
	QCOMPARE(d.flightMode(), QString("Dış mod 1"));
	QVERIFY(d.modes().isEmpty());

	available["system"] = 1;
	d.setBridgeModes(available);
	d.feed(sample("v2_modes_ext2.bin"), 1500);          // QGC's list came too: it wins (EXT1 is ANOTHER MODE there)
	QCOMPARE(d.modesSource(), QString("qgc"));
	QCOMPARE(d.modeName(ext1), QString("ANOTHER MODE"));
	QCOMPARE(d.modes().size(), 3);

	MavlinkDecoder e;
	e.setSimMode(true);
	e.feed(sample("v2_heartbeat_follow.bin"), 1000);
	e.setBridgeModes(available);
	e.setBridgeModes({});                               // the bridge stopped
	QCOMPARE(e.flightMode(), QString("Dış mod 1"));
	QCOMPARE(e.modesSource(), QString());
}

// the eight values of QGC's telemetry bar from the messages QGC reads them from (QGC v5.1.4:
// VehicleFactGroup.cc, Vehicle.cc): VFR_HUD's ground speed and climb rate, ALTITUDE's altitude_relative over
// GLOBAL_POSITION_INT's relative_alt, ATTITUDE_QUATERNION's attitude over ATTITUDE's, the distance from
// GLOBAL_POSITION_INT's position to HOME_POSITION
void TestMavlink::qgcBarFromItsMessages()
{
	MavlinkDecoder d;
	const auto text = [&d](const char *key, double now) { return d.qgcValues(now).value(key).toMap().value("text").toString(); };
	const auto has = [&d](const char *key) { return d.qgcValues(1000).value(key).toMap().value("has").toBool(); };

	QVERIFY(!has("groundSpeed") && !has("altitude") && !has("homeDistance") && !has("pitch") && !has("flightTime"));
	d.feed(sample("v2_px4.bin"), 1000);                // armed when first heard: GLOBAL_POSITION_INT, ATTITUDE
	QCOMPARE(text("altitude", 1000), QString("9.2"));  // no ALTITUDE yet: relative_alt
	QCOMPARE(text("roll", 1000), QString("2.9"));      // ATTITUDE 0.05 rad
	QCOMPARE(text("pitch", 1000), QString("-5.7"));    // -0.1 rad
	QVERIFY(!has("groundSpeed") && !has("climbRate")); // no VFR_HUD yet
	QVERIFY(!has("homeDistance"));
	QVERIFY(d.qgcValues(1000).value("positionSeen").toBool() && !d.qgcValues(1000).value("homeSeen").toBool());
	QVERIFY(d.qgcValues(1000).value("armedAtFirstSight").toBool());
	QCOMPARE(text("flightTime", 1000), QString("00:00:00"));
	QCOMPARE(text("flightTime", 62500), QString("00:01:01")); // from the first heartbeat heard, still armed
	QCOMPARE(text("flightDistance", 1000), QString("0.0"));

	d.feed(sample("v2_qgc_vfr_hud.bin"), 1100);        // groundspeed 3.27, climb -0.46
	QCOMPARE(text("groundSpeed", 1100), QString("3.3"));
	QCOMPARE(text("climbRate", 1100), QString("-0.5"));
	d.feed(sample("v2_qgc_altitude.bin"), 1200);       // altitude_relative 12.34
	QCOMPARE(text("altitude", 1200), QString("12.3"));
	d.feed(sample("v2_px4.bin"), 1300);                // GLOBAL_POSITION_INT's 9.2 no more
	QCOMPARE(text("altitude", 1300), QString("12.3"));
	d.feed(sample("v2_qgc_home.bin"), 1400);           // home 25 m south, 1 m west
	QCOMPARE(text("homeDistance", 1400), QString("27.1"));
	d.feed(sample("v2_qgc_quaternion.bin"), 1500);     // roll 10, pitch -5, yaw 90 [deg]
	QCOMPARE(text("roll", 1500), QString("10.0"));
	QCOMPARE(text("pitch", 1500), QString("-5.0"));
	d.feed(sample("v2_px4.bin"), 1600);                // ATTITUDE no more
	QCOMPARE(text("roll", 1600), QString("10.0"));
	QCOMPARE(text("pitch", 1600), QString("-5.0"));
	QVERIFY(qAbs(d.roll() - 0.05) < 1e-6);             // the interface's own attitude (Dronun eğimi) is still ATTITUDE's

	d.feed(sample("v2_qgc_altitude_nan.bin"), 1700);   // PX4 without a valid height: NaN (QGC: "--.-")
	QVERIFY(!has("altitude"));
	QVERIFY(d.qgcValues(1700).value("altitudeInvalid").toBool());
}

void TestMavlink::qgcNumbersAsQgcWritesThem()
{
	QCOMPARE(MavlinkDecoder::qgcNumber(-0.04, 1), QString("0.0")); // Fact.cc: no "-0.0"
	QCOMPARE(MavlinkDecoder::qgcNumber(-0.06, 1), QString("-0.1"));
	QCOMPARE(MavlinkDecoder::qgcNumber(12.34, 1), QString("12.3"));
	QCOMPARE(MavlinkDecoder::qgcNumber(1234.56, 1), QString("1234.6"));
	QCOMPARE(MavlinkDecoder::qgcNumber(std::nan(""), 1), QString());
	QCOMPARE(MavlinkDecoder::qgcElapsed(0), QString("00:00:00"));
	QCOMPARE(MavlinkDecoder::qgcElapsed(3725.9), QString("01:02:05")); // whole seconds, not rounded
}

// the numbers on the right: Qt 6.11.1's QGeoCoordinate::distanceTo out of QGroundControl-v5.1.4-x86_64.AppImage
//
void TestMavlink::qgcDistanceIsQtsDistanceTo()
{
	QVERIFY(qAbs(MavlinkDecoder::qgcDistance(47.3977420, 8.5455940, 47.3975170, 8.5454540) - 27.147484719) < 1e-6);
	QVERIFY(qAbs(MavlinkDecoder::qgcDistance(47.3979670, 8.5457340, 47.3975170, 8.5454540) - 54.294951971) < 1e-6);
	QVERIFY(qAbs(MavlinkDecoder::qgcDistance(47.0, 8.5, 48.0, 8.5) - 111195.052308265) < 1e-6);
}

// v2_qgc_ucus.tlog (make_mavlink_samples.py qgc_flight): armed at 2 s, 30 steps of 0.70 m north from 2.4 s, 30 of
// 0.72 m east, still; disarmed at 30 s, moved on; armed again at 36 s and 1.4 m. The expected numbers: QGC's algorithm
// with QGC's Qt (qgc_referans.py), at the same moments
void TestMavlink::qgcFlightTimeAndDistanceFollowArmAndDisarm()
{
	const QList<Arrival> log = tlog("v2_qgc_ucus.tlog");
	QVERIFY(log.size() > 200);
	struct Check { double ms; bool armed; QString time; double flown, home; };
	const QList<Check> checks{
		{1500, false, QString(), 0, 0},
		{2600, true, "00:00:00", 0, 0.700528830},
		{8300, true, "00:00:06", 18.914278397, 21.015864886},
		{20000, true, "00:00:17", 40.222695646, 30.030592471},
		{29900, true, "00:00:27", 40.222695646, 30.030592471},
		{33000, false, "00:00:28", 40.222695646, 37.553202499}, // stopped at the disarm, the moves after it not counted
		{35900, false, "00:00:28", 40.222695646, 41.073354007},
		{36500, true, "00:00:00", 0, 42.274476816},             // a new arm starts both from 0
		{39500, true, "00:00:03", 0, 42.274476816},             // 1.4 m: below QGC's 2 m
	};
	MavlinkDecoder d;
	int next = 0;

	for (const Arrival &a : log) {
		while (next < checks.size() && checks[next].ms < a.ms) {
			const Check &c = checks[next++];
			const QVariantMap q = d.qgcValues(c.ms);
			const QString at = QStringLiteral("at %1 ms").arg(c.ms);
			QVERIFY2(d.armed() == c.armed, qPrintable(at));
			QVERIFY2(q.value("everArmed").toBool() == !c.time.isEmpty(), qPrintable(at));
			QVERIFY2(!q.value("armedAtFirstSight").toBool(), qPrintable(at));

			if (!c.time.isEmpty()) {
				QCOMPARE(q.value("flightTime").toMap().value("text").toString(), c.time);
				QCOMPARE(q.value("flightDistance").toMap().value("text").toString(), MavlinkDecoder::qgcNumber(c.flown, 1));
			} else {
				QVERIFY2(!q.value("flightTime").toMap().value("has").toBool(), qPrintable(at)); // never armed: "—"
			}

			QCOMPARE(q.value("homeDistance").toMap().value("text").toString(), MavlinkDecoder::qgcNumber(c.home, 1));
		}

		d.feed(a.frame, a.ms);
	}

	QCOMPARE(next, int(checks.size()));
}

// GPS_RAW_INT: satellites, fix and HDOP; PX4 without a GPS; a message that stops coming is not a live value
void TestMavlink::gpsOfTheShownPx4()
{
	MavlinkDecoder d;
	d.feed(sample("v2_px4.bin"), 1000);
	const auto gps = [&d](double now) { return d.qgcValues(now).value("gps").toMap(); };
	QVERIFY(!gps(1000).value("has").toBool() && !gps(60000).value("stale").toBool());

	for (int k = 0; k < 5; k++) { d.feed(sample("v2_qgc_gps_raw.bin"), 2000 + 1000 * k); }

	QCOMPARE(gps(6000).value("text").toString(), QString("10"));
	QCOMPARE(gps(6000).value("fixText").toString(), QString("3D"));
	QCOMPARE(gps(6000).value("hdop").toString(), QString("0.9"));
	QCOMPARE(gps(6000).value("level").toString(), QString("good"));
	QVERIFY(!gps(10900).value("stale").toBool());
	QVERIFY(gps(11100).value("stale").toBool());           // 5 s without it
	d.feed(sample("v2_gps_zayif.bin"), 12000);             // 5 satellites, HDOP 3.1
	QCOMPARE(gps(12000).value("level").toString(), QString("warn"));
	QVERIFY(!gps(12000).value("stale").toBool());
	d.feed(sample("v2_gps_yok.bin"), 13000);               // PX4 lost its GPS: fix 0, the rest not known
	QCOMPARE(gps(13000).value("level").toString(), QString("bad"));
	QCOMPARE(gps(13000).value("satellites").toInt(), -1);
	QCOMPARE(gps(13000).value("hdop").toString(), QString());
}

void TestMavlink::qgcPositionFromGpsRawIntOnlyWithoutGlobalPosition()
{
	MavlinkDecoder d;
	const auto home = [&d] { return d.qgcValues(1000).value("homeDistance").toMap().value("text").toString(); };
	d.feed(sample("v2_heartbeat_disarmed.bin"), 1000);
	d.feed(sample("v2_qgc_home.bin"), 1000);
	QCOMPARE(home(), QString());
	d.feed(sample("v2_qgc_gps_raw.bin"), 1000);        // a 3D fix, no GLOBAL_POSITION_INT yet: QGC takes it
	QCOMPARE(home(), QString("54.3"));
	d.feed(sample("v2_px4.bin"), 1000);
	QCOMPARE(home(), QString("27.1"));
	d.feed(sample("v2_qgc_gps_raw.bin"), 1000);        // no more once GLOBAL_POSITION_INT came
	QCOMPARE(home(), QString("27.1"));
}

void TestMavlink::qgcBarOfAnotherPx4StartsAnew()
{
	MavlinkDecoder d;
	d.setSimMode(true);
	d.feed(sample("v2_px4.bin"), 1000);
	d.feed(sample("v2_qgc_vfr_hud.bin"), 1000);
	d.feed(sample("v2_qgc_home.bin"), 1000);
	QVERIFY(d.qgcValues(1000).value("groundSpeed").toMap().value("has").toBool());
	d.feed(sample("v2_arac2.bin"), 6000);              // the shown PX4 silent for 5 s, another one heard: shown
	QCOMPARE(d.sysId(), 2);
	const QVariantMap q = d.qgcValues(6000);
	QVERIFY(!q.value("groundSpeed").toMap().value("has").toBool());
	QVERIFY(!q.value("homeSeen").toBool());
	QVERIFY(!q.value("everArmed").toBool());
	QCOMPARE(q.value("pitch").toMap().value("text").toString(), QString("17.2")); // its own ATTITUDE (0.3 rad)
}

// the numbers of the attitude indicator: roll and pitch [deg] from the bar's message (ATTITUDE_QUATERNION,
// before it ATTITUDE), as QGC v5.1.4's QGCAttitudeWidget reads them (VehicleFactGroup.cc:108-127)
void TestMavlink::qgcAttitudeIndicatorReadsRollAndPitchAsQgc()
{
	MavlinkDecoder d;
	const auto item = [&d](const char *key) { return d.qgcValues(1000).value(key).toMap(); };

	d.feed(sample("v2_px4.bin"), 1000);                // ATTITUDE: roll 0.05, pitch -0.1 rad
	QVERIFY(qAbs(item("roll").value("value").toDouble() - 2.8647890) < 1e-5);
	QVERIFY(qAbs(item("pitch").value("value").toDouble() + 5.7295780) < 1e-5);
	d.feed(sample("v2_qgc_ufuk.bin"), 1100);           // ATTITUDE_QUATERNION: roll 20, pitch -10 [deg]
	QVERIFY(qAbs(item("roll").value("value").toDouble() - 20.0) < 1e-3);
	QVERIFY(qAbs(item("pitch").value("value").toDouble() + 10.0) < 1e-3);
	QCOMPARE(item("roll").value("text").toString(), QString("20.0"));
	QCOMPARE(item("pitch").value("text").toString(), QString("-10.0"));
	d.feed(sample("v2_px4.bin"), 1200);                // ATTITUDE no more
	QCOMPARE(item("roll").value("text").toString(), QString("20.0"));
}

// the nose straight up or down: the rounding of float made the sine a little over 1 and pitch no number at all
void TestMavlink::pitchStaysANumberStraightUpAndDown()
{
	for (const double pitch : {M_PI_2, -M_PI_2}) {
		for (int r = -180; r < 180; r += 5) {
			for (int y = -180; y < 180; y += 5) {
				const double a = r * M_PI / 360, b = pitch / 2, c = y * M_PI / 360;
				const float q[4] = {float(cos(a) * cos(b) * cos(c) + sin(a) * sin(b) * sin(c)),
						    float(sin(a) * cos(b) * cos(c) - cos(a) * sin(b) * sin(c)),
						    float(cos(a) * sin(b) * cos(c) + sin(a) * cos(b) * sin(c)),
						    float(cos(a) * cos(b) * sin(c) - sin(a) * sin(b) * cos(c))};
				float roll, p, yaw;
				MavlinkDecoder::quaternionToEuler(q, roll, p, yaw);
				QVERIFY2(std::isfinite(p) && std::isfinite(roll) && std::isfinite(yaw),
					 qPrintable(QString("roll %1 yaw %2").arg(r).arg(y)));
				QVERIFY(std::abs(p - pitch) < 1e-3);
			}
		}
	}
}

// QGC's "Next WP distance": NAV_CONTROLLER_OUTPUT.wp_dist, no decimals (VehicleFactGroup.cc:195-206,
// VehicleFact.json:152-157); PX4 sends it only while its topic changes: none for 3 s = stale
void TestMavlink::qgcNextWaypointDistanceAsQgc()
{
	MavlinkDecoder d;
	const auto next = [&d](double nowMs) { return d.qgcValues(nowMs).value("nextWaypointDistance").toMap(); };

	d.feed(sample("v2_px4.bin"), 500);
	QCOMPARE(next(500).value("has").toBool(), false);   // a multicopter's PX4: never sent
	QCOMPARE(next(500).value("stale").toBool(), false);
	d.feed(sample("v2_qgc_sonraki_nokta.bin"), 1000);
	QCOMPARE(next(1500).value("has").toBool(), true);
	QCOMPARE(next(1500).value("text").toString(), QString("137"));
	QCOMPARE(next(1500).value("stale").toBool(), false);
	QCOMPARE(next(4100).value("stale").toBool(), true);
	QCOMPARE(next(4100).value("text").toString(), QString("137")); // QGC keeps the last
}

// QGC's battery (BatteryFactGroupListModel.cc:103-143): battery id 0 only; the cells added up; -1 = not
// known (QGC: NaN), so the SITL's -1 A (sent as -100 cA) stays -1.00 A; PX4's own level in charge_state
void TestMavlink::qgcBatteryAsQgc()
{
	MavlinkDecoder d;
	const auto battery = [&d]() { return d.qgcValues(1000).value("battery").toMap(); };

	QCOMPARE(battery().value("has").toBool(), false);
	d.feed(sample("v2_qgc_batarya.bin"), 1000);          // battery 0, then a battery 1 (10 %)
	QCOMPARE(battery().value("has").toBool(), true);
	QCOMPARE(battery().value("text").toString(), QString("76"));
	QCOMPARE(battery().value("voltage").toString(), QString("16.10"));
	QCOMPARE(battery().value("current").toString(), QString("12.34"));
	QCOMPARE(battery().value("chargeState").toInt(), 3); // MAV_BATTERY_CHARGE_STATE_CRITICAL
	d.feed(sample("v2_qgc_batarya_sim.bin"), 1100);
	QCOMPARE(battery().value("text").toString(), QString("100"));
	QCOMPARE(battery().value("voltage").toString(), QString("16.20"));
	QCOMPARE(battery().value("current").toString(), QString("-1.00"));
	QCOMPARE(battery().value("chargeState").toInt(), 1);
	d.feed(sample("v2_battery_low.bin"), 1200);           // current -1: not known
	QCOMPARE(battery().value("text").toString(), QString("64"));
	QCOMPARE(battery().value("voltage").toString(), QString("16.00"));
	QCOMPARE(battery().value("current").toString(), QString());
	QCOMPARE(battery().value("chargeState").toInt(), 2);
}

// the 3D attitude view reads PX4's ATTITUDE (Mission Planner's source; PX4 v1.17 sends it 15 times a second on a
// ground station's link, mavlink_main.cpp:1412): each of the shown PX4's counted; the rate is the mean of the last
// intervals of their arrival, 0 after 2 s without one; ATTITUDE_QUATERNION does not count
void TestMavlink::attitudeCountedWithItsRate()
{
	MavlinkDecoder d;
	QCOMPARE(d.attitudeCount(), quint64(0));
	QCOMPARE(d.attitudeRate(0), 0.0);
	d.feed(sample("v2_heartbeat_disarmed.bin"), 900);

	for (int i = 0; i < 16; i++) { d.feed(sample(i % 2 ? "v2_attitude_3d_2.bin" : "v2_attitude_3d.bin"), 1000 + i * 1000.0 / 15); }

	QCOMPARE(d.attitudeCount(), quint64(16));
	QVERIFY2(qAbs(d.attitudeRate(2100) - 15) < 0.01, qPrintable(QString::number(d.attitudeRate(2100))));
	QVERIFY(qAbs(d.roll() - qDegreesToRadians(-30.0)) < 1e-6);   // the last: roll -30, pitch 15, yaw -90
	QVERIFY(qAbs(d.pitch() - qDegreesToRadians(15.0)) < 1e-6);
	QVERIFY(qAbs(d.yaw() - qDegreesToRadians(-90.0)) < 1e-6);
	QCOMPARE(d.attitudeRate(1000 + 15 * 1000.0 / 15 + 2001), 0.0);
	d.feed(sample("v2_qgc_ufuk.bin"), 5000);
	QCOMPARE(d.attitudeCount(), quint64(16));
}

// the source hands every ATTITUDE to the window as it comes (attitudeChanged, newest only), not 5 times a second with
// the summary; roll, pitch, yaw in degrees; nothing new without a new ATTITUDE
void TestMavlink::theSourceGivesEveryAttitude()
{
	MavlinkSource source(24445 + 397);
	QTRY_VERIFY_WITH_TIMEOUT(source.portOpen(), 3000);
	QCOMPARE(source.attitude().value("has").toBool(), false);
	QSignalSpy spy(&source, &MavlinkSource::attitudeChanged);
	QUdpSocket out;
	out.writeDatagram(sample("v2_heartbeat_disarmed.bin"), QHostAddress::LocalHost, quint16(source.port()));

	for (int i = 0; i < 8; i++) {
		out.writeDatagram(sample(i % 2 ? "v2_attitude_3d_2.bin" : "v2_attitude_3d.bin"), QHostAddress::LocalHost, quint16(source.port()));
		QTest::qWait(50);
	}

	QTRY_VERIFY_WITH_TIMEOUT(source.attitude().value("has").toBool(), 2000);
	QTest::qWait(100);
	// eight ATTITUDE in 400 ms: about one each (the summary would give two)
	QVERIFY2(spy.count() >= 6, qPrintable(QString::number(spy.count())));
	const QVariantMap a = source.attitude();
	QVERIFY2(qAbs(a.value("roll").toDouble() + 30) < 1e-3, qPrintable(a.value("roll").toString()));
	QVERIFY(qAbs(a.value("pitch").toDouble() - 15) < 1e-3);
	QVERIFY(qAbs(a.value("yaw").toDouble() + 90) < 1e-3);
	const int seen = spy.count();
	QTest::qWait(500);
	QCOMPARE(spy.count(), seen);
	QVERIFY2(source.attitudeRate() > 8 && source.attitudeRate() < 40, qPrintable(QString::number(source.attitudeRate())));
}

QTEST_GUILESS_MAIN(TestMavlink)
#include "test_mavlink.moc"
