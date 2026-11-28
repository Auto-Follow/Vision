// Task group 6B: playback and compare. The trial is the stand-in samples/kayitlar/denemeler/..._tam_deneme: a 48-frame
// H.264 MKV (64 × 36, 4:4:4 like the sim's stream) whose frame n is grey 20 + 4n (so a decoded frame tells its number), the
// CSVs and olaylar.txt in m06's form; the comparison's metrikler.json is ko's real one (Vision m12 GG18, run 1).
#include "camera_source.h"
#include "replay_video.h"
#include "trial_timeline.h"

#include <QFile>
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
};

QTEST_MAIN(TestReplay)
#include "test_replay.moc"
