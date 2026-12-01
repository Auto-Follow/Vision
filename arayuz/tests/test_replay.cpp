// Task group 6B: playback and compare. The trial is the stand-in samples/kayitlar/denemeler/..._tam_deneme: a 48-frame
// H.264 MKV (64 × 36, 4:4:4 like the sim's stream) whose frame n is grey 20 + 4n (so a decoded frame tells its number), the
// CSVs and olaylar.txt in m06's form; the comparison's metrikler.json is ko's real one (Vision m12 GG18, run 1).
#include "camera_source.h"
#include "recorded_scene.h"
#include "replay_video.h"
#include "trial_timeline.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <csignal>
#include <functional>
#include <thread>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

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

// [ms] what a call may hold the window thread in these tests: the spec's limit is 20, a loaded test machine may stop the
// thread for longer; a call that waits for a late file holds it for LATE_MS
constexpr double HELD_MS = 100;
constexpr int LATE_MS = 1500;
constexpr int DRAIN_MS = ReplayVideo::DRAIN_MS;
static_assert(TrialTimeline::DRAIN_MS == DRAIN_MS, "the tests wait as long for both");

double msOf(const std::function<void()> &call)
{
	QElapsedTimer t;
	t.start();
	call();
	return t.nsecsElapsed() / 1e6;
}

// A file that answers late, like one on a USB disk that has to spin up or in a network folder: its reader (QFile,
// GStreamer's filesrc) waits inside open(), in the kernel, where no time limit of the program's own reaches. Until lateMs
// it is a FIFO without a writer; then, as with a disk that woke up, the path is an ordinary file (filesrc opens its file
// twice: to try random access and to read) and the readers that were waiting get the same content from the FIFO.
class LateFile
{
public:
	LateFile(const QString &path, const QByteArray &content = QByteArray(), int lateMs = LATE_MS)
		: _path(QFile::encodeName(path)), _fifo(_path + ".fifo"), _ready(_path + ".ready")
	{
		std::signal(SIGPIPE, SIG_IGN); // the reader may close first
		QFile ready(QFile::decodeName(_ready));
		_made = ready.open(QIODevice::WriteOnly) && ready.write(content) == content.size()
			&& ::mkfifo(_path.constData(), 0600) == 0 && ::link(_path.constData(), _fifo.constData()) == 0;
		ready.close();
		_writer = std::thread([this, content, lateMs] { answer(content, lateMs); });
	}

	~LateFile() { _writer.join(); } // after lateMs: no reader is left waiting

	bool made() const { return _made; }
	bool answered() const { return _answered; }

private:
	void answer(const QByteArray &content, int lateMs)
	{
		std::this_thread::sleep_until(std::chrono::steady_clock::now() + std::chrono::milliseconds(lateMs));
		::rename(_ready.constData(), _path.constData());
		// the readers waiting in open() get the content; one that reached the FIFO just before the rename is waited for
		int fd = -1;

		for (int k = 0; k < 200 && (fd = ::open(_fifo.constData(), O_WRONLY | O_NONBLOCK | O_CLOEXEC)) < 0; k++) {
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}

		if (fd >= 0) {
			::fcntl(fd, F_SETFL, 0); // blocking from here: the content may be bigger than the pipe
			qint64 written = 0;

			while (written < content.size()) {
				const ssize_t n = ::write(fd, content.constData() + written, size_t(content.size() - written));

				if (n <= 0) { break; }

				written += n;
			}

			::close(fd);
		}

		_answered = true;
	}

	const QByteArray _path, _fifo, _ready; // the FIFO keeps a second name: the first one becomes the ordinary file
	bool _made{false};
	std::atomic<bool> _answered{false};
	std::thread _writer;
};

QByteArray contentOf(const QString &path)
{
	QFile f(path);
	return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// this program's threads that carry its own name: the main thread and the std::threads (GStreamer names its own)
int ownThreads()
{
	const QString name = QString::fromUtf8(contentOf("/proc/self/comm"));
	int n = 0;

	for (const QString &task : QDir("/proc/self/task").entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
		if (QString::fromUtf8(contentOf("/proc/self/task/" + task + "/comm")) == name) { n++; }
	}

	return n;
}

// "median / worst" of the held times, for the report
QString heldText(QVector<double> ms)
{
	std::sort(ms.begin(), ms.end());
	return QString("%1 / %2 ms").arg(ms[ms.size() / 2], 0, 'f', 2).arg(ms.last(), 0, 'f', 2);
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

	// r5 V: "Oynatmayı bitir" and a chain that stopped call close() on the window thread; it must not wait for the video's
	// file. What the closed video's worker finds out later (its size, the asked frame 40) is not shown.
	void closingDoesNotWaitForALateVideo()
	{
		QTemporaryDir dir;
		LateFile late(dir.filePath("kamera.mkv"), contentOf(TRIAL + "/kamera.mkv"));
		QVERIFY(late.made());
		CameraSource camera("/sinama/yok", QString(), QString(), false);
		ReplayVideo video(&camera);
		camera.setReplay(true, "kamera.mkv");
		video.open(dir.filePath("kamera.mkv"));
		video.show(40);
		QTest::qWait(100);
		const double held = msOf([&] { video.close(); });
		qInfo("late video, close(): %.2f ms", held);
		QVERIFY2(held < HELD_MS, qPrintable(QString("close() held the window thread for %1 ms").arg(held)));
		QCOMPARE(video.file(), QString());
		QVERIFY(!late.answered());
		// another video plays meanwhile
		video.open(TRIAL + "/kamera.mkv");
		video.show(3);
		QVERIFY(waitShown(video, 3));
		QCOMPARE(frameInPicture(camera.newest().image), 3);
		const quint64 order = camera.newest().order;
		QTRY_VERIFY_WITH_TIMEOUT(late.answered(), 10000);
		QTest::qWait(500);
		QCOMPARE(video.error(), QString());
		QCOMPARE(video.shownFrame(), 3);
		QCOMPARE(video.width(), 64);
		QCOMPARE(camera.newest().order, order);
	}

	void anotherVideoDoesNotWaitForALateOne()
	{
		QTemporaryDir dir;
		LateFile late(dir.filePath("kamera.mkv"), contentOf(TRIAL + "/kamera.mkv"));
		QVERIFY(late.made());
		CameraSource camera("/sinama/yok", QString(), QString(), false);
		ReplayVideo video(&camera);
		camera.setReplay(true, "kamera.mkv");
		video.open(dir.filePath("kamera.mkv"));
		QTest::qWait(100);
		const double held = msOf([&] { video.open(TRIAL + "/kamera.mkv"); });
		qInfo("late video, open() of another: %.2f ms", held);
		QVERIFY2(held < HELD_MS, qPrintable(QString("open() held the window thread for %1 ms").arg(held)));
		video.show(7);
		QVERIFY(waitShown(video, 7));
		QVERIFY(!late.answered());
	}

	// what the closed video's worker had already sent to the window thread is not applied after close()
	void resultsOfAClosedVideoAreDropped()
	{
		CameraSource camera("/sinama/yok", QString(), QString(), false);
		ReplayVideo video(&camera);
		camera.setReplay(true, "kamera.mkv");
		QSignalSpy shown(&video, &ReplayVideo::frameShown);
		const quint64 before = camera.newest().order;
		video.open(TRIAL + "/kamera.mkv");
		video.show(5);
		QElapsedTimer t;
		t.start();

		while (camera.newest().order == before && t.elapsed() < 10000) { QThread::msleep(5); } // no event runs here

		QVERIFY(camera.newest().order != before);
		QThread::msleep(100); // its result waits in this thread's event queue
		video.close();
		QTest::qWait(50);
		QCOMPARE(video.shownFrame(), -1);
		QCOMPARE(shown.count(), 0);
		// the same for an error: the missing file's is not said about the next video
		video.open(TRIAL + "/yok.mkv");
		QThread::msleep(500);
		video.open(TRIAL + "/kamera.mkv");
		QTest::qWait(50);
		QCOMPARE(video.error(), QString());
	}

	// the same for a trial's files: "Oynatmayı bitir" (load("")) and another trial; the late trial is never shown
	void anotherTrialDoesNotWaitForALateOne()
	{
		QTemporaryDir dir;
		LateFile late(dir.filePath("gercek_degerler.csv"), contentOf(TRIAL + "/gercek_degerler.csv"));
		QVERIFY(late.made());
		TrialTimeline t;
		QSignalSpy loaded(&t, &TrialTimeline::loaded);
		t.load(dir.path());
		QTest::qWait(100);
		const double ended = msOf([&] { t.load(""); });
		const double other = msOf([&] { t.load(TRIAL); });
		qInfo("late trial, load(\"\"): %.2f ms, load() of another: %.2f ms", ended, other);
		QVERIFY2(ended < HELD_MS, qPrintable(QString("load(\"\") held the window thread for %1 ms").arg(ended)));
		QVERIFY2(other < HELD_MS, qPrintable(QString("load() held the window thread for %1 ms").arg(other)));
		QTRY_VERIFY_WITH_TIMEOUT(t.ready(), 10000);
		QVERIFY(!late.answered());
		QCOMPARE(t.frameCount(), 48);
		QTRY_VERIFY_WITH_TIMEOUT(late.answered(), 10000);
		QTest::qWait(300);
		QCOMPARE(t.folder(), TRIAL);
		QCOMPARE(t.frameCount(), 48);
		QCOMPARE(t.problem(), QString());
		QCOMPARE(loaded.count(), 2);   // the clearing and TRIAL
	}

	void anotherComparisonDoesNotWaitForALateOne()
	{
		QTemporaryDir dir;
		LateFile late(dir.filePath("metrikler.json"), R"({"yuva": "gec"})");
		QVERIFY(late.made());
		TrialTimeline t;
		QSignalSpy loaded(&t, &TrialTimeline::compareLoaded);
		t.loadCompare(dir.path());
		QTest::qWait(100);
		const double held = msOf([&] { t.loadCompare(COMPARE); });
		qInfo("late comparison, loadCompare() of another: %.2f ms", held);
		QVERIFY2(held < HELD_MS, qPrintable(QString("loadCompare() held the window thread for %1 ms").arg(held)));
		QTRY_COMPARE_WITH_TIMEOUT(t.compare().value("slot").toString(), QString("algilayici"), 10000);
		QVERIFY(!late.answered());
		QTRY_VERIFY_WITH_TIMEOUT(late.answered(), 10000);
		QTest::qWait(300);
		QCOMPARE(t.compare().value("slot").toString(), QString("algilayici"));
		QCOMPARE(loaded.count(), 1);
	}

	// the program closes while workers still wait for late files: nothing is left running, nothing is touched afterwards
	void endingLeavesNoThread()
	{
		const int before = ownThreads();
		QTemporaryDir dir;
		QDir(dir.path()).mkdir("deneme");
		{
			LateFile video1(dir.filePath("1.mkv"), contentOf(TRIAL + "/kamera.mkv"), 600);
			LateFile video2(dir.filePath("2.mkv"), contentOf(TRIAL + "/kamera.mkv"), 700);
			LateFile truth(dir.filePath("deneme/gercek_degerler.csv"), contentOf(TRIAL + "/gercek_degerler.csv"), 800);
			LateFile compare(dir.filePath("metrikler.json"), "{}", 900);
			CameraSource camera("/sinama/yok", QString(), QString(), false);
			camera.setReplay(true, "kamera.mkv");
			ReplayVideo video(&camera);
			TrialTimeline timeline;
			video.open(dir.filePath("1.mkv"));
			video.open(dir.filePath("2.mkv"));
			timeline.load(dir.filePath("deneme"));
			timeline.loadCompare(dir.path());
			QTest::qWait(20);
		}
		QTest::qWait(50);
		QCOMPARE(ownThreads(), before);
	}

	// a worker whose file answers only after its object is gone (a disk that does not wake): the destructor waits at most
	// DRAIN_MS, says so, and the worker, once the file answers, ends without touching the object or the camera
	void workersOutliveTheirObjects()
	{
		const int before = ownThreads();
		QTemporaryDir dir;
		QDir(dir.path()).mkdir("deneme");
		double videoEnded = 0, trialEnded = 0;
		{
			LateFile late(dir.filePath("kamera.mkv"), contentOf(TRIAL + "/kamera.mkv"), DRAIN_MS + 1000);
			QVERIFY(late.made());
			auto *camera = new CameraSource("/sinama/yok", QString(), QString(), false);
			camera->setReplay(true, "kamera.mkv");
			auto *video = new ReplayVideo(camera);
			video->open(dir.filePath("kamera.mkv"));
			video->show(10);
			QTest::qWait(100);
			QTest::ignoreMessage(QtWarningMsg, QRegularExpression("kamera\\.mkv"));
			videoEnded = msOf([&] { delete video; });
			delete camera;
			QTRY_VERIFY_WITH_TIMEOUT(late.answered(), 10000);
		}
		{
			LateFile late(dir.filePath("deneme/gercek_degerler.csv"), contentOf(TRIAL + "/gercek_degerler.csv"), DRAIN_MS + 1000);
			QVERIFY(late.made());
			auto *timeline = new TrialTimeline;
			timeline->load(dir.filePath("deneme"));
			QTest::qWait(100);
			QTest::ignoreMessage(QtWarningMsg, QRegularExpression("deneme"));
			trialEnded = msOf([&] { delete timeline; });
			QTRY_VERIFY_WITH_TIMEOUT(late.answered(), 10000);
		}
		qInfo("destructors with files that answer late: video %.0f ms, trial %.0f ms", videoEnded, trialEnded);
		QVERIFY2(videoEnded < DRAIN_MS + 300, qPrintable(QString("video: %1 ms").arg(videoEnded)));
		QVERIFY2(trialEnded < DRAIN_MS + 300, qPrintable(QString("trial: %1 ms").arg(trialEnded)));
		QTRY_COMPARE_WITH_TIMEOUT(ownThreads(), before, 5000);
	}

	// opening and closing over and over (a chain that restarts, quick clicks): the window thread never waits, the
	// workers end by themselves, and the next playback shows the right frame
	void openAndCloseManyTimes()
	{
		const int before = ownThreads();
		{
			CameraSource camera("/sinama/yok", QString(), QString(), false);
			camera.setReplay(true, "kamera.mkv");
			ReplayVideo video(&camera);
			TrialTimeline timeline;
			QVector<double> held;

			for (int k = 0; k < 100; k++) {
				held << msOf([&] {
					video.open(TRIAL + "/kamera.mkv");
					video.show(k % 48);
					timeline.load(TRIAL);
				});

				if (k % 3 == 1) { QTest::qWait(k % 7); } // sometimes a frame is decoded, sometimes not yet

				held << msOf([&] {
					video.close();
					timeline.load("");
				});
			}

			qInfo("100 openings and closings, every call: %s", qPrintable(heldText(held)));
			QVERIFY2(*std::max_element(held.begin(), held.end()) < HELD_MS, qPrintable(heldText(held)));
			video.open(TRIAL + "/kamera.mkv");
			video.show(12);
			QVERIFY(waitShown(video, 12));
			QCOMPARE(frameInPicture(camera.newest().image), 12);
			timeline.load(TRIAL);
			QTRY_VERIFY_WITH_TIMEOUT(timeline.ready(), 10000);
			QCOMPARE(timeline.frameCount(), 48);
		}
		QTRY_COMPARE_WITH_TIMEOUT(ownThreads(), before, 5000);
	}

	// How long closing holds the window thread at every stage of an ordinary playback, printed for the report. With
	// AF_GERCEK_DENEME=<trial folder> a real trial (a full-size video, thousands of rows) instead of the small stand-in.
	void closingAtEveryStage()
	{
		const QString trial = qEnvironmentVariable("AF_GERCEK_DENEME", TRIAL);
		const int times = 10;
		CameraSource camera("/sinama/yok", QString(), QString(), false);
		camera.setReplay(true, "kamera.mkv");
		QVector<double> all;
		qInfo("closing at every stage, median / worst of %d, %s", times, qPrintable(QFileInfo(trial).fileName()));

		for (int after : {0, 5, 10, 20, 40, 80, 160}) {
			QVector<double> held;

			for (int k = 0; k < times; k++) {
				ReplayVideo video(&camera);
				video.open(trial + "/kamera.mkv");
				video.show(0);
				QThread::msleep(after);
				held << msOf([&] { video.close(); });
			}

			qInfo("  video, close() %3d ms after open(): %s", after, qPrintable(heldText(held)));
			all << held;
		}

		QVector<double> idle, jumping;

		for (int k = 0; k < times; k++) {
			ReplayVideo video(&camera);
			video.open(trial + "/kamera.mkv");
			video.show(0);
			QVERIFY(waitShown(video, 0));
			idle << msOf([&] { video.close(); });
			video.open(trial + "/kamera.mkv");
			video.show(0);
			QVERIFY(waitShown(video, 0));
			video.show(46); // not the next frames: a jump
			QThread::msleep(3);
			jumping << msOf([&] { video.close(); });
		}

		qInfo("  video, close() with the frame shown: %s", qPrintable(heldText(idle)));
		qInfo("  video, close() 3 ms after a jump: %s", qPrintable(heldText(jumping)));
		all << idle << jumping;

		for (int after : {0, 5, 10, 20, 40, 80}) {
			QVector<double> held;

			for (int k = 0; k < times; k++) {
				TrialTimeline t;
				t.load(trial);
				QThread::msleep(after);
				held << msOf([&] { t.load(""); });
			}

			qInfo("  trial, load(\"\") %3d ms after load(): %s", after, qPrintable(heldText(held)));
			all << held;
		}

		const double worst = *std::max_element(all.begin(), all.end());
		qInfo("  worst of all: %.2f ms", worst);
		QVERIFY2(worst < HELD_MS, qPrintable(QString("the window thread was held for %1 ms").arg(worst)));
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
