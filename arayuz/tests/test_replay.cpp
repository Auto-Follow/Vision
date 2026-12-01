// Task group 6B: playback and compare. The trial is the stand-in samples/kayitlar/denemeler/..._tam_deneme: a 48-frame
// H.264 MKV (64 × 36, 4:4:4 like the sim's stream) whose frame n is grey 20 + 4n (so a decoded frame tells its number), the
// CSVs and olaylar.txt in m06's form; the comparison's metrikler.json is ko's real one (Vision m12 GG18, run 1).
#include "camera_source.h"
#include "recorded_scene.h"
#include "replay_video.h"
#include "trial_timeline.h"

#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QtTest/QtTest>

#include <cmath>

namespace
{
const QString TRIAL = QStringLiteral(AF_TEST_DATA) + "/kayitlar/denemeler/2026-11-28_02-11-31_tam_deneme";
const QString COMPARE = QStringLiteral(AF_TEST_DATA)
			+ "/kayitlar/karsilastirmalar/2026-11-29_00-32-12_2026-11-28_02-11-31_tam_deneme_algilayici_coco_onnx_v02_onnx";

// the frame number written into the picture: luma 20 + 4n decodes to grey 2.33 + 4.66n (measured with gst-launch on
// this very file: frames 0, 1, 2, 10, 20, 47 -> 2, 7, 12, 49, 96, 221)
int frameInPicture(const QImage &image)
{
	if (image.isNull()) { return -1; }

	const QColor c = image.pixelColor(image.width() / 2, image.height() / 2);
	return int(std::lround((c.red() - 2.33) / 4.66));
}

bool waitShown(ReplayVideo &video, int frame, int ms = 10000)
{
	QElapsedTimer t;
	t.start();

	while (video.shownFrame() != frame && t.elapsed() < ms) { QTest::qWait(10); }

	return video.shownFrame() == frame;
}
}

class TestReplay : public QObject
{
	Q_OBJECT

private slots:
	// the asked frame is the frame shown: in order (no jump), forwards far and backwards (a jump each)
	void showsTheAskedFrame()
	{
		CameraSource camera("/sinama/yok", QString(), QString(), false);
		ReplayVideo video(&camera);
		camera.setReplay(true, "kamera.mkv");
		video.open(TRIAL + "/kamera.mkv");
		video.show(0);
		QVERIFY(waitShown(video, 0));
		QCOMPARE(video.error(), QString());
		QCOMPARE(video.width(), 64);
		QCOMPARE(video.height(), 36);
		QCOMPARE(frameInPicture(camera.newest().image), 0);
		const int seeksAtStart = video.seeks();

		for (int n : {1, 2, 3, 10}) {
			video.show(n);
			QVERIFY2(waitShown(video, n), qPrintable(QString("kare %1").arg(n)));
			QCOMPARE(frameInPicture(camera.newest().image), n);
		}

		QCOMPARE(video.seeks(), seeksAtStart); // the next frames: pulled, not sought
		video.show(47);
		QVERIFY(waitShown(video, 47));
		QCOMPARE(frameInPicture(camera.newest().image), 47);
		QCOMPARE(video.seeks(), seeksAtStart);   // 37 ahead is still "the next frames" (≤ 45)
		video.show(5);
		QVERIFY(waitShown(video, 5));
		QCOMPARE(frameInPicture(camera.newest().image), 5);
		QCOMPARE(video.seeks(), seeksAtStart + 1);
		video.show(30);
		QVERIFY(waitShown(video, 30));
		QCOMPARE(frameInPicture(camera.newest().image), 30);
		// the camera says it shows the recorded video, with the video's own size
		QTest::qWait(600);
		QVERIFY(camera.replay());
		QVERIFY(camera.live());
		QCOMPARE(camera.frameWidth(), 64);
		QVERIFY(camera.path().startsWith("kayıttan"));
		// past the end: said in Turkish, nothing breaks
		video.show(60);
		QTRY_VERIFY_WITH_TIMEOUT(video.error().contains("60"), 10000);
		video.close();
		camera.setReplay(false);
		QVERIFY(!camera.replay());
	}

	void aMissingVideoIsSaid()
	{
		CameraSource camera("/sinama/yok", QString(), QString(), false);
		ReplayVideo video(&camera);
		video.open(TRIAL + "/yok.mkv");
		QTRY_VERIFY_WITH_TIMEOUT(!video.error().isEmpty(), 10000);
		QVERIFY(video.error().startsWith("video açılamadı"));
	}

	// the time line: sections, losses, modes from the trial's files; a moment's values; frame <-> time
	void readsTheTrial()
	{
		const TrialTimeline::Data d = TrialTimeline::read(TRIAL);
		QCOMPARE(d.problem, QString());
		QCOMPARE(d.frameTimes.size(), 48);
		QCOMPARE(d.tStart, 66.848);
		QVERIFY(qAbs(d.tEnd - (66.848 + 47 / 30.0)) < 0.001);
		QCOMPARE(d.sections.size(), 2);
		QCOMPARE(d.sections[0].toMap().value("name").toString(), QString("yerinde"));
		QCOMPARE(d.sections[0].toMap().value("t0").toDouble(), 66.2);
		QCOMPARE(d.sections[0].toMap().value("t1").toDouble(), 66.8);
		QCOMPARE(d.sections[1].toMap().value("name").toString(), QString("duz"));
		QCOMPARE(d.losses.size(), 1);   // visible 0.2 from 67.20 to 67.50 (0.3 s)
		QVERIFY(qAbs(d.losses[0].toMap().value("t0").toDouble() - 67.2) < 0.011);
		QVERIFY(qAbs(d.losses[0].toMap().value("t1").toDouble() - 67.5) < 0.011);
		QCOMPARE(d.modes.size(), 3);
		QCOMPARE(d.modes[1].toMap().value("name").toString(), QString("Follow Target"));
		TrialTimeline t;
		QSignalSpy loaded(&t, &TrialTimeline::loaded);
		t.load(TRIAL);
		QVERIFY(loaded.wait(10000));
		QVERIFY(t.ready());
		const QVariantMap v = t.valuesAt(66.5);
		QCOMPARE(v.value("mode").toString(), QString("Follow Target"));
		QCOMPARE(v.value("section").toString(), QString("yerinde"));
		QVERIFY(qAbs(v.value("speed").toDouble() - 1.5) < 0.02);
		QVERIFY(qAbs(v.value("tiltDeg").toDouble() - std::acos(std::cos(0.1) * std::cos(-0.05)) * 180 / M_PI) < 0.01);
		QCOMPARE(t.valuesAt(67.9).value("mode").toString(), QString("Hold"));
		QVERIFY(t.valuesAt(67.3).value("visible").toDouble() < 0.5);
		QCOMPARE(t.frameAt(66.848 + 10 / 30.0 + 0.004), 10);
		QVERIFY(qAbs(t.timeOf(10) - (66.848 + 10 / 30.0)) < 0.001);
		QCOMPARE(t.frameAt(0), 0);
		QCOMPARE(t.frameAt(1e6), 47);
	}

	// a comparison: the table, null direction numbers stay null with the reason, sections in the route's order, marks
	// spec 14b: the playback's scene from the trial's ground truth, as the live scene says it (the stand-in's rows: the
	// drone at 9.2 m facing east, the person 8 m ahead and 4.12 m to the right)
	void sceneOfTheRecording()
	{
		const TrialTimeline::Data d = TrialTimeline::read(TRIAL);
		QCOMPARE(d.scene.size(), d.t.size());
		const TrialTimeline::SceneRow row = d.scene[76]; // t = 67.52
		QCOMPARE(row.t, 67.52);
		const RecordedScene::Values v = RecordedScene::valuesOf(row);
		QVERIFY(v.live && v.droneSeen && v.personSeen);
		QVERIFY(std::abs(v.ahead - 8.0) < 1e-9);
		QVERIFY(std::abs(v.rightM - 4.12) < 1e-9);
		QVERIFY(std::abs(v.distance - std::hypot(8.0, 4.12)) < 1e-9);
		QVERIFY(std::abs(v.angle - std::atan2(4.12, 8.0) * 180 / M_PI) < 1e-9);
		QCOMPARE(v.altitude, 9.2);
		QVERIFY(std::abs(v.tilt - std::acos(std::cos(0.1) * std::cos(-0.05)) * 180 / M_PI) < 1e-9);
		QCOMPARE(v.droneSpeed, 2.52);
		QCOMPARE(v.personSpeed, 1.5);
		QCOMPARE(v.personHeight, 1.72);
		QVERIFY(v.boxLive);
		QCOMPARE(v.box, (QVariantList{1500.0, 700.0, 1640.0, 1050.0, 1.0}));
		QCOMPARE(v.routeText, QString("takip_testi duz %40"));
		QCOMPARE(v.percent, 40);
		// facing north (yaw 90°, Gazebo: from east to the left) with the person 3 m east: 3 m to the right, none ahead;
		// no box (behind the camera), no route
		TrialTimeline::SceneRow north;
		north.t = 1;
		north.droneX = 10;
		north.droneY = 0;
		north.droneZ = 5;
		north.droneYaw = M_PI / 2;
		north.personX = 13;
		north.personY = 0;
		const RecordedScene::Values n = RecordedScene::valuesOf(north);
		QVERIFY(std::abs(n.ahead) < 1e-9);
		QVERIFY(std::abs(n.rightM - 3) < 1e-9);
		QVERIFY(std::abs(n.angle - 90) < 1e-9);
		QVERIFY(!n.boxLive && n.box.isEmpty());
		QCOMPARE(n.percent, -1);
		QCOMPARE(n.routeText, QString("rota yok"));
		// no drone in the row: nothing is drawn
		QVERIFY(!RecordedScene::valuesOf(TrialTimeline::SceneRow()).live);
	}

	// the object the panels read: the row nearest to the playback's time, at most ten changes a second; -1 ends it
	void recordedSceneFollowsThePlayback()
	{
		TrialTimeline timeline;
		RecordedScene scene(&timeline);
		QSignalSpy changed(&scene, &RecordedScene::changed);
		scene.setTime(67.515);
		QTest::qWait(250);
		QVERIFY(!scene.live()); // no trial yet
		timeline.load(TRIAL);
		QTRY_VERIFY_WITH_TIMEOUT(timeline.ready(), 10000);
		QTRY_VERIFY_WITH_TIMEOUT(scene.live(), 1000);
		QCOMPARE(scene.rowTime(), 67.52);
		QVERIFY(std::abs(scene.ahead() - 8.0) < 1e-9);
		QCOMPARE(scene.section(), QString("duz"));
		const int before = changed.count();
		QTest::qWait(500); // the same time: no change
		QCOMPARE(changed.count(), before);
		for (int i = 0; i < 20; i++) { // a time every 10 ms: still at most one change per 100 ms
			scene.setTime(66.0 + 0.02 * i);
			QTest::qWait(10);
		}
		QTest::qWait(150);
		QVERIFY(changed.count() - before <= 4);
		QCOMPARE(scene.rowTime(), 66.38);
		scene.setTime(-1);
		QTRY_VERIFY_WITH_TIMEOUT(!scene.live(), 1000);
		QCOMPARE(scene.rowTime(), -1.0);
	}

	// r7 B1: the box of a frame's own moment (kamera_kareler.csv), at once; the sample's box is at u 2250 from 67.2 to
	// 67.48 s (frames 11-19) and at 1500 before and after
	void recordedSceneBoxOfAFrame()
	{
		TrialTimeline timeline;
		RecordedScene scene(&timeline);
		QVERIFY(scene.boxAt(67.248).isEmpty()); // no trial yet
		timeline.load(TRIAL);
		QTRY_VERIFY_WITH_TIMEOUT(timeline.ready(), 10000);
		QCOMPARE(scene.boxAt(timeline.timeOf(12)).value(0).toDouble(), 2250.0);
		QCOMPARE(scene.boxAt(timeline.timeOf(12)).size(), 5);
		QCOMPARE(scene.boxAt(timeline.timeOf(20)).value(0).toDouble(), 1500.0);
		QCOMPARE(scene.boxAt(timeline.timeOf(9)).value(0).toDouble(), 1500.0);
		QVERIFY(scene.boxAt(timeline.timeOf(-1)).isEmpty()); // no frame shown yet
		QVERIFY(scene.boxAt(10.0).isEmpty());                // not in the recording
		QVERIFY(!scene.live());                              // the panels' moment is not changed by it
	}

	void readsAComparison()
	{
		QFile f(COMPARE + "/metrikler.json");
		QVERIFY(f.open(QIODevice::ReadOnly));
		const QVariantMap c = TrialTimeline::compareFrom(f.readAll());
		QCOMPARE(c.value("slot").toString(), QString("algilayici"));
		QCOMPARE(c.value("a").toString(), QString("coco_onnx"));
		QCOMPARE(c.value("b").toString(), QString("v02_onnx"));
		QCOMPARE(c.value("missedByB").toInt(), 125);
		QCOMPARE(c.value("missedByA").toInt(), 15);
		QVERIFY(c.value("why").toString().startsWith("uygulanmaz"));
		const QVariantList rows = c.value("rows").toList();
		QCOMPARE(rows[0].toMap().value("key").toString(), QString("recall"));
		QCOMPARE(rows[0].toMap().value("a").toDouble(), 0.993);
		QCOMPARE(rows[0].toMap().value("b").toDouble(), 0.9501);
		QVERIFY(qAbs(rows[0].toMap().value("diff").toDouble() + 0.0429) < 1e-9);
		const QVariantMap direction = rows[3].toMap();
		QCOMPARE(direction.value("key").toString(), QString("err_median_deg"));
		QVERIFY(direction.value("a").isNull());
		QVERIFY(direction.value("diff").isNull());
		const QVariantList s = c.value("sections").toList();
		QStringList names;

		for (const QVariant &x : s) { names << x.toMap().value("name").toString(); }

		QCOMPARE(names, (QStringList{"yerinde", "duz", "dur_kalk", "donus", "slalom", "daire"}));
		QCOMPARE(s[5].toMap().value("a").toDouble(), 1.0);
		TrialTimeline t;
		t.load(TRIAL);                             // the marks are the trial's (r5 A): shown while it is loaded
		QTRY_VERIFY_WITH_TIMEOUT(t.ready(), 10000);
		QSignalSpy loaded(&t, &TrialTimeline::compareLoaded);
		t.loadCompare(COMPARE);
		QVERIFY(loaded.wait(10000));
		QCOMPARE(t.marks().size(), 4);
		QCOMPARE(t.marks()[0].toMap().value("frame").toInt(), 20);
		QCOMPARE(t.markNear(20, 1), 21);
		QCOMPARE(t.markNear(22, 1), 35);
		QCOMPARE(t.markNear(20, -1), -1);
		QCOMPARE(t.markNear(30, -1), 22);
	}

	// r5 A: a recorded comparison belongs to the trial it ran on (metrikler.json's "deneme"); another trial played
	// afterwards shows no marks of it and the card does not show its result as this trial's
	void comparisonBelongsToItsTrial()
	{
		TrialTimeline t;
		t.load(TRIAL);
		QTRY_VERIFY_WITH_TIMEOUT(t.ready(), 10000);
		QSignalSpy loaded(&t, &TrialTimeline::compareLoaded);
		t.loadCompare(COMPARE);
		QVERIFY(loaded.wait(10000));
		QCOMPARE(t.marks().size(), 4);
		const QString other = QStringLiteral(AF_TEST_DATA) + "/kayitlar/denemeler/2026-11-27_17-59-04_ft_hizli";
		t.load(other);
		QTRY_VERIFY_WITH_TIMEOUT(t.ready() && t.folder() == other, 10000);
		QCOMPARE(t.marks().size(), 0);            // old code: still tam_deneme's 4 marks
		QCOMPARE(t.markNear(0, 1), -1);
		bool forOther = true, forTrial = false;
		QVERIFY(QMetaObject::invokeMethod(&t, "compareIsFor", Q_RETURN_ARG(bool, forOther), Q_ARG(QString, other)));
		QVERIFY(QMetaObject::invokeMethod(&t, "compareIsFor", Q_RETURN_ARG(bool, forTrial), Q_ARG(QString, "/a/link/to/" + QFileInfo(TRIAL).fileName())));
		QVERIFY(!forOther);
		QVERIFY(forTrial);                         // the same trial through another path (the chain resolves links: r5 Y)
		t.load(TRIAL);
		QTRY_VERIFY_WITH_TIMEOUT(t.ready() && t.folder() == TRIAL, 10000);
		QCOMPARE(t.marks().size(), 4);             // back on its trial: shown again
	}

	// r5 R: gercek_degerler.csv ends at 68.0 s while the video goes on to 68.4: past its end there is no row of that
	// moment (old code: the last row, frozen)
	void noRowFarFromTheMoment()
	{
		TrialTimeline t;
		t.load(TRIAL);
		QTRY_VERIFY_WITH_TIMEOUT(t.ready(), 10000);
		QVERIFY(t.valuesAt(67.99).contains("visible"));
		QVERIFY(!t.valuesAt(68.3).contains("visible"));
		TrialTimeline::SceneRow row;
		QVERIFY(t.sceneAt(67.99, &row));
		QVERIFY(!t.sceneAt(68.3, &row));
	}

	// r5 E: sim_kayit restarts PX4's logger at the start and when the topics change; every "PX4 kaydedicisi yeniden
	// başlatıldı" line starts the next ULog (bi's trial: 66.212 -> px4.ulg, 76.256 -> px4_2.ulg)
	void ulogOfTheMoment()
	{
		const QVector<double> bi{66.212, 76.256};
		QCOMPARE(TrialTimeline::ulogIndexAt(bi, 70.0, 2), 0);
		QCOMPARE(TrialTimeline::ulogIndexAt(bi, 120.0, 2), 1);   // old code: always the first file
		QCOMPARE(TrialTimeline::ulogIndexAt(bi, 60.0, 2), 0);
		QCOMPARE(TrialTimeline::ulogIndexAt({76.256}, 120.0, 2), 1); // the first file needed no line
		QCOMPARE(TrialTimeline::ulogIndexAt({}, 120.0, 2), -1);      // the lines do not tell
		QCOMPARE(TrialTimeline::ulogIndexAt({}, 120.0, 1), 0);
	}

	// rg (Vision r3 D3): the chain's metrikler.json carries the decisions sent and their age: two rows of the table
	void decisionRows()
	{
		const QByteArray json = R"({"deneme": "/x/denemeler/2026-11-28_02-11-31_bi_deneme", "yuva": "bozucu",
			"a": {"secenek": "kapali", "rota": {"recall": 1.0, "gonderilen_karar": 3254,
			      "karar_yasi_ms": {"n": 3254, "ortanca": 0.0, "ort": 0.0, "p95": 0.0, "en_cok": 0.0}}},
			"b": {"secenek": "gecikme_100", "rota": {"recall": 1.0, "gonderilen_karar": 3253,
			      "karar_yasi_ms": {"n": 3253, "ortanca": 100.0, "ort": 101.2, "p95": 104.0, "en_cok": 120.0}}}})";
		const QVariantMap c = TrialTimeline::compareFrom(json);
		QCOMPARE(c.value("trial").toString(), QString("2026-11-28_02-11-31_bi_deneme"));
		QVariantMap sent, age;

		for (const QVariant &r : c.value("rows").toList()) {
			if (r.toMap().value("key") == "sent") { sent = r.toMap(); }

			if (r.toMap().value("key") == "decision_age_ms") { age = r.toMap(); }
		}

		QCOMPARE(sent.value("label").toString(), QString("Gönderilen karar"));
		QCOMPARE(sent.value("a").toInt(), 3254);
		QCOMPARE(sent.value("diff").toDouble(), -1.0);
		QCOMPARE(age.value("label").toString(), QString("Karar yaşı (ortanca)"));
		QCOMPARE(age.value("b").toDouble(), 100.0);
		QCOMPARE(age.value("unit").toString(), QString("ms"));
	}
};

QTEST_MAIN(TestReplay)
#include "test_replay.moc"
