// Task group 12: nothing runs on a destroyed object when the window closes. main destroys its objects in reverse
// order; a QProcess member is destroyed after the members declared below it, and ~QProcess kills a program still
// running and says finished() (Qt 5.15): a slot of the owner then ran on members already destroyed (seen in
// Px4Command). Each case makes that moment on purpose; AddressSanitizer (derle_sina.sh asan_*) shows the old fault,
// the ordinary build checks that nothing comes out of the destroyed object. The camera's frames come on other threads:
// a worker reached a camera item the window thread was destroying (a race, made frequent here); the frames must
// still be drawn, and must not pile up while the window thread is busy.
// The readers' programs are stand-ins in a temporary folder: python3 first on PATH runs the real one, or only sleeps
// while "yavas" is in its folder (a reading that takes long); kur.sh and sim_rota likewise.
// Each case runs in a process of its own (tests/CMakeLists.txt): AddressSanitizer ends a process at its first fault.
#include "block_catalog.h"
#include "block_file.h"
#include "camera_item.h"
#include "camera_source.h"
#include "delayed_file.h"
#include "flight_log.h"
#include "presets.h"
#include "records.h"
#include "setup_check.h"
#include "trial_timeline.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest/QtTest>

#include <atomic>
#include <cstdio>
#include <deque>
#include <memory>
#include <thread>

namespace
{
// [ms] what a close may take when only a program has to be killed (a loaded test machine stops the thread for a while)
constexpr double CLOSE_MS = 1000;
constexpr int LATE_CLOSE_MS = 5000; // the file that does not answer while Records closes, longer than its DRAIN_MS

// Destroyed at the program's end after the statics of the code under test (this file is linked before its library, so
// this one is made first). Holds what a case leaves there: the late file answers now, and the threads left end.
struct ProgramsEnd {
	~ProgramsEnd()
	{
		if (!late) { return; }

		late.reset();                             // joined once the file has answered

		for (int k = 0; k < 500 && ownThreads() > threads; k++) { std::this_thread::sleep_for(std::chrono::milliseconds(10)); }

		std::fprintf(stderr, "the program's end: %d thread(s) left behind\n", ownThreads() - threads);
	}

	std::unique_ptr<QTemporaryDir> base;
	std::unique_ptr<DelayedFile> late;
	int threads{0};
} programsEnd;
}

#ifdef __SANITIZE_ADDRESS__
// Qt is not built with AddressSanitizer: what it reads from freed memory is only seen when that is overwritten
extern "C" const char *__asan_default_options() { return "max_free_fill_size=65536"; }
#endif

class TestClosing : public QObject
{
	Q_OBJECT

private slots:
	void catalogueDestroyedWhileReading();
	void presetsDestroyedWhileReading();
	void setupCheckDestroyedWhileRunning();
	void blockFileDestroyedWhileReading();
	void recordsClosedWhileTheCardsAreRead();
	void recordsClosedWhileAFileDoesNotAnswer();
	void recordsWorkerLeftToTheProgramsEnd();
	void trialWorkerLeftToTheProgramsEnd();
	void flightLogReadToTheProgramsEnd();
	void cameraFrameFromAnotherThreadIsDrawn();
	void cameraFramesDoNotPileUp();
	void cameraItemsDestroyedWhileFramesArrive();

private:
	static bool writeFile(const QString &path, const QString &text)
	{
		QFile f(path);
		const QByteArray bytes = text.toUtf8();
		return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size();
	}
	// counts the queued calls (QMetaCallEvent) delivered to the objects it filters
	class QueuedCalls : public QObject
	{
	public:
		int count{0};
		bool eventFilter(QObject *, QEvent *event) override
		{
			if (event->type() == QEvent::MetaCall) { count++; }

			return false;
		}
	};
	static bool copyTree(const QString &from, const QString &to)
	{
		QDir().mkpath(to);

		for (const QFileInfo &f : QDir(from).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden)) {
			const QString target = to + "/" + f.fileName();

			if (f.isDir() ? !copyTree(f.absoluteFilePath(), target) : !QFile::copy(f.absoluteFilePath(), target)) { return false; }
		}

		return true;
	}
	// everything below a folder: its path, size and time of the last change
	static QStringList listing(const QString &dir)
	{
		QStringList out;
		QDirIterator it(dir, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System, QDirIterator::Subdirectories);

		while (it.hasNext()) {
			const QFileInfo f(it.next());
			out << QString("%1 %2 %3").arg(f.filePath()).arg(f.size()).arg(f.lastModified().toMSecsSinceEpoch());
		}

		out.sort();
		return out;
	}
	// how many of this program's children run the program of that name (a zombie counts too)
	static int children(const QByteArray &name)
	{
		int n = 0;

		for (const QString &pid : QDir("/proc").entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
			const QByteArray stat = pid[0].isDigit() ? contentOf("/proc/" + pid + "/stat") : QByteArray();
			// "<pid> (<name>) <state> <parent> …"
			const int end = stat.lastIndexOf(')');

			if (end > 0 && stat.mid(end + 2).split(' ').value(1).toInt() == getpid()
			    && stat.left(end).endsWith('(' + name)) { n++; }
		}

		return n;
	}
	// python3 first on PATH while it lives: the real one, or "exec sleep" once slow() was called
	class SlowPython
	{
	public:
		SlowPython() : _path(qgetenv("PATH")), _real(QStandardPaths::findExecutable("python3"))
		{
			QFile f(_dir.filePath("python3"));

			if (_real.isEmpty() || !f.open(QIODevice::WriteOnly)) { return; }

			f.write(QStringLiteral("#!/bin/sh\n[ -e '%1' ] && exec sleep 30\nexec '%2' \"$@\"\n")
				.arg(_dir.filePath("yavas"), _real).toUtf8());
			f.close();
			_ok = f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
			qputenv("PATH", QFile::encodeName(_dir.path()) + ':' + _path);
		}
		~SlowPython() { qputenv("PATH", _path); }
		bool ok() const { return _ok && QStandardPaths::findExecutable("python3") == _dir.filePath("python3"); }
		void slow() { QFile(_dir.filePath("yavas")).open(QIODevice::WriteOnly); }

	private:
		QTemporaryDir _dir;
		QByteArray _path;
		QString _real;
		bool _ok{false};
	};
};

// The catalogue is read again (python3 + PyYAML still runs) when the window closes. The old code wrote into the cards
// already destroyed (AddressSanitizer: heap-use-after-free) and said loaded() from a destroyed object.
void TestClosing::catalogueDestroyedWhileReading()
{
	SlowPython python;
	QVERIFY(python.ok());
	auto *catalog = new BlockCatalog;
	QSignalSpy loaded(catalog, &BlockCatalog::loaded);
	catalog->load({QStringLiteral(AF_TEST_DATA "/catalog/vision")});
	QVERIFY(loaded.wait(10000));
	QVERIFY(!catalog->cards().isEmpty());

	python.slow();
	catalog->load({QStringLiteral(AF_TEST_DATA "/catalog/vision")});
	QTest::qWait(200);
	QCOMPARE(loaded.count(), 1);              // still reading
	delete catalog;
	QCOMPARE(loaded.count(), 1);
}

// A preset is saved (Kaydet: read again) and saved once more while it is read (read again when that ends) when
// the window closes. The old code wrote into the list already destroyed (AddressSanitizer: heap-use-after-free), said
// loaded() from a destroyed object and would have started python3 again with the folder watcher already destroyed.
void TestClosing::presetsDestroyedWhileReading()
{
	SlowPython python;
	QVERIFY(python.ok());
	QTemporaryDir git;
	QVERIFY(QFile::copy(QStringLiteral(AF_TEST_DATA) + "/presets/coco_onnx.yaml", git.filePath("coco_onnx.yaml")));
	auto *presets = new PresetList;
	QSignalSpy loaded(presets, &PresetList::loaded);
	presets->load({git.path()});
	QVERIFY(loaded.wait(10000));
	QCOMPARE(presets->presets().size(), 1);

	python.slow();
	presets->reload();
	presets->reload();
	QTest::qWait(200);
	QCOMPARE(loaded.count(), 1);              // still reading
	delete presets;
	QCOMPARE(loaded.count(), 1);
}

// "Yeniden denetle" (kur.sh still runs) and a route check when the window closes. The old code wrote the check's result
// and time into members already destroyed (AddressSanitizer: heap-use-after-free) and said changed() and
// routeChanged() from a destroyed object.
void TestClosing::setupCheckDestroyedWhileRunning()
{
	QTemporaryDir autopilot;
	QVERIFY(QDir().mkpath(autopilot.filePath("tez/sim/komutlar")));
	const QString slow = QStringLiteral("[ -e '%1' ] && exec sleep 30\n").arg(autopilot.filePath("yavas"));
	QVERIFY(writeFile(autopilot.filePath("tez/sim/kur.sh"), slow + "echo '{\"checks\": [], \"counts\": {\"ok\": 1}}'\n"));
	QVERIFY(writeFile(autopilot.filePath("tez/sim/komutlar/sim_rota"), slow + "echo '{\"ok\": true, \"route\": \"'\"$2\"'\"}'\n"));
	auto *check = new SetupCheck;
	QSignalSpy changed(check, &SetupCheck::changed);
	QSignalSpy routeChanged(check, &SetupCheck::routeChanged);
	check->run(autopilot.path());
	QTRY_VERIFY_WITH_TIMEOUT(!check->running() && !check->finishedAt().isEmpty(), 5000);
	QCOMPARE(check->result().value("counts").toMap().value("ok").toInt(), 1);
	check->checkRoute(autopilot.path(), QStringLiteral("takip_testi"));
	QTRY_VERIFY_WITH_TIMEOUT(!check->routeRunning() && check->routeResult().value("ok").toBool(), 5000);

	QVERIFY(writeFile(autopilot.filePath("yavas"), QString()));
	check->run(autopilot.path());
	check->checkRoute(autopilot.path(), QStringLiteral("k6_deneme"));
	QTest::qWait(200);
	QVERIFY(check->running() && check->routeRunning());
	const int changes = changed.count(), routeChanges = routeChanged.count();
	delete check;
	QCOMPARE(changed.count(), changes);
	QCOMPARE(routeChanged.count(), routeChanges);
}

// "Kendi .py dosyam…": a block file is read again (its reader runs) when the window closes. Its readers are children of
// the object and ~QObject breaks the connections before it deletes them: nothing reaches the destroyed object, on the
// old code too (a check, not a fault; zb changed the class on its own branch, the readers are made the same way there).
void TestClosing::blockFileDestroyedWhileReading()
{
	SlowPython python;
	QVERIFY(python.ok());
	QTemporaryDir vision;                     // no .venv in it: python3 from PATH
	QVERIFY(writeFile(vision.filePath("blok.py"), QStringLiteral("YAZAN = 'sınama'\n")));
	auto *reader = new BlockFileReader;
	QSignalSpy changed(reader, &BlockFileReader::changed);
	reader->read(vision.filePath("blok.py"), vision.path());
	QTRY_VERIFY_WITH_TIMEOUT(!reader->running(), 10000);

	python.slow();
	reader->read(vision.filePath("blok.py"), vision.path());
	QTest::qWait(200);
	QVERIFY(reader->running());
	const int changes = changed.count();
	delete reader;
	QCOMPARE(changed.count(), changes);
}

// Kayıtlar reads the trials' cards (python3 runs on its worker thread and takes long) when the window closes. The old
// code waited for the program (up to 5 s to start, 30 s to end, 1 s once killed). Now the program is killed, nothing
// comes from the destroyed object, no program is left, and the reading cut short wrote nothing into the records.
void TestClosing::recordsClosedWhileTheCardsAreRead()
{
	SlowPython python;
	QVERIFY(python.ok());
	QTemporaryDir base;
	QVERIFY(copyTree(QStringLiteral(AF_MADE_DATA "/kayitlar"), base.path()));
	const QStringList before = listing(base.path());
	auto *records = new Records(base.path(), base.filePath("gz_log"));
	QTRY_VERIFY_WITH_TIMEOUT(records->loadedOnce() && !records->loading() && records->trialBytes() >= 0, 10000);
	QCOMPARE(records->trials().size(), 4);

	python.slow();
	QSignalSpy changed(records, &Records::changed);
	records->refresh();
	records->measureDisk();                   // asked while it reads: would be the next reading
	QTRY_COMPARE_WITH_TIMEOUT(children("sleep"), 1, 5000);
	QVERIFY(records->loading());
	const double ms = msOf([records] { delete records; });
	qInfo().noquote() << QString("Records closed while the cards are read (python3 takes 30 s): %1 ms").arg(ms, 0, 'f', 1);
	QTest::qWait(200);
	QCOMPARE(changed.count(), 0);
	QCOMPARE(children("sleep"), 0);
	QCOMPARE(listing(base.path()), before);
	QVERIFY2(ms < CLOSE_MS, qPrintable(QString("the close waited %1 ms").arg(ms)));
}

// The same when a trial's file does not answer (a disk that spins up, a network folder): no limit of the program
// reaches a reader waiting in open(). The old code closed only when the file answered, however late. Now the close
// waits at most DRAIN_MS; the worker left behind outlives the object, reaches nothing of it and ends by itself.
void TestClosing::recordsClosedWhileAFileDoesNotAnswer()
{
	QTemporaryDir base;
	QVERIFY(copyTree(QStringLiteral(AF_MADE_DATA "/kayitlar"), base.path()));
	const QString trial = base.filePath("denemeler/2026-11-30_12-00-00_gec");
	QVERIFY(QDir().mkpath(trial));
	auto *records = new Records(base.path(), base.filePath("gz_log"));
	QTRY_VERIFY_WITH_TIMEOUT(records->loadedOnce() && !records->loading() && records->trialBytes() >= 0, 10000);
	QCOMPARE(records->trials().size(), 5);
	const int threads = ownThreads();
	DelayedFile late(trial + "/ozet.json", "{}", LATE_CLOSE_MS);
	QVERIFY(late.made());

	records->refresh();
	QTest::qWait(1000);                       // the cards are read (python3), the first trial's summary is waited for
	QVERIFY(records->loading() && !late.answered());
	const double ms = msOf([records] { delete records; });
	qInfo().noquote() << QString("Records closed while a file does not answer (for %1 ms more): %2 ms")
			  .arg(LATE_CLOSE_MS - 1000).arg(ms, 0, 'f', 1);
	QVERIFY2(!late.answered() && ms < LATE_CLOSE_MS - 1000, qPrintable(QString("the close waited %1 ms").arg(ms)));
	QTRY_VERIFY_WITH_TIMEOUT(late.answered(), LATE_CLOSE_MS);
	QTRY_COMPARE_WITH_TIMEOUT(ownThreads(), threads, 5000); // the worker's, gone
}

// The worker left behind when the file answers while the program ends, its statics already destroyed: it must use none
// of them (the pattern of a trial's folder name is one). ProgramsEnd makes that moment, after this case; a fault is the
// process's exit code (77).
void TestClosing::recordsWorkerLeftToTheProgramsEnd()
{
#ifndef __SANITIZE_ADDRESS__
	QSKIP("needs AddressSanitizer (a build with -fsanitize=address)");
#endif
	programsEnd.base.reset(new QTemporaryDir);
	const QString base = programsEnd.base->path();
	QVERIFY(copyTree(QStringLiteral(AF_MADE_DATA "/kayitlar"), base));
	const QString trial = base + "/denemeler/2026-11-30_12-00-00_gec";
	QVERIFY(QDir().mkpath(trial));
	auto *records = new Records(base, base + "/gz_log");
	QTRY_VERIFY_WITH_TIMEOUT(records->loadedOnce() && !records->loading() && records->trialBytes() >= 0, 10000);
	programsEnd.threads = ownThreads();
	programsEnd.late.reset(new DelayedFile(trial + "/ozet.json", "{}", LATE_CLOSE_MS));
	QVERIFY(programsEnd.late->made());

	records->refresh();
	QTest::qWait(1000);
	QVERIFY(records->loading());
	delete records;
	QVERIFY(!programsEnd.late->answered());
	QCOMPARE(ownThreads(), programsEnd.threads + 2); // the late file's and the worker left behind
}

// The same for a played trial: the first reading makes the reader's statics, the second waits for its file until they are
// destroyed and then reads the sections, too.
void TestClosing::trialWorkerLeftToTheProgramsEnd()
{
#ifndef __SANITIZE_ADDRESS__
	QSKIP("needs AddressSanitizer (a build with -fsanitize=address)");
#endif
	programsEnd.base.reset(new QTemporaryDir);
	const QString trial = programsEnd.base->filePath("deneme"), truth = trial + "/gercek_degerler.csv";
	QVERIFY(copyTree(QStringLiteral(AF_MADE_DATA "/kayitlar/denemeler/2026-11-28_02-11-31_tam_deneme"), trial));
	programsEnd.threads = ownThreads();
	auto *timeline = new TrialTimeline;
	timeline->load(trial);
	QTRY_VERIFY_WITH_TIMEOUT(!timeline->sections().isEmpty(), 5000);
	QTRY_VERIFY_WITH_TIMEOUT((timeline->load(QString()), ownThreads() == programsEnd.threads), 5000); // joined
	QFile content(truth);
	QVERIFY(content.open(QIODevice::ReadOnly));
	const QByteArray bytes = content.readAll();
	QVERIFY(QFile::remove(truth));
	programsEnd.late.reset(new DelayedFile(truth, bytes, LATE_CLOSE_MS));
	QVERIFY(programsEnd.late->made());

	timeline->load(trial);
	QTest::qWait(500);
	delete timeline;
	QVERIFY(!programsEnd.late->answered());
	QCOMPARE(ownThreads(), programsEnd.threads + 2); // the late file's and the worker left behind
}

// PX4's log of that trial, read by a worker of its own: the first file does not answer, the second is read at the end.
void TestClosing::flightLogReadToTheProgramsEnd()
{
#ifndef __SANITIZE_ADDRESS__
	QSKIP("needs AddressSanitizer (a build with -fsanitize=address)");
#endif
	const QString log = QStringLiteral(AF_MADE_DATA "/kayitlar/telemetri/denemeler/2026-11-28_02-11-31_tam_deneme/px4.ulg");
	QVERIFY(FlightLog::read({log}).problem.isEmpty());
	programsEnd.threads = ownThreads();
	programsEnd.base.reset(new QTemporaryDir);
	const QString first = programsEnd.base->filePath("px4.ulg");
	programsEnd.late.reset(new DelayedFile(first, QByteArray(), LATE_CLOSE_MS));
	QVERIFY(programsEnd.late->made());
	std::thread([first, log] { FlightLog::read({first, log}); }).detach();
	QTest::qWait(500);
	QVERIFY(!programsEnd.late->answered());
	QCOMPARE(ownThreads(), programsEnd.threads + 2);
}

// A frame published on another thread (the worker that shrinks gz frames, GStreamer's, a playback's) is drawn by a
// camera item in a window: the picture's area takes the frame's aspect. Off screen only.
void TestClosing::cameraFrameFromAnotherThreadIsDrawn()
{
	if (QGuiApplication::platformName() != QLatin1String("offscreen")) { QSKIP("only off screen (QT_QPA_PLATFORM=offscreen)"); }

	CameraSource camera(QStringLiteral("/sinama/yok"), QString(), QString(), false);
	CameraItem::setup(&camera, nullptr);
	{
		QQuickWindow window;
		window.resize(320, 240);
		CameraItem item;
		item.setSize(QSizeF(320, 240));
		item.setParentItem(window.contentItem());
		window.show();
		QTRY_COMPARE_WITH_TIMEOUT(item.imageArea(), QRectF(0, 0, 320, 240), 5000); // drawn: no picture yet
		camera.setReplay(true, QStringLiteral("sınama"));
		QImage frame(64, 36, QImage::Format_RGBX8888);
		frame.fill(Qt::gray);
		std::thread([&] { camera.showReplayFrame(frame, 64, 36); }).join();
		QTRY_COMPARE_WITH_TIMEOUT(item.imageArea(), QRectF(0, 30, 320, 180), 5000);
	}
	CameraItem::setup(nullptr, nullptr);
}

// Frames keep arriving from another thread while the window thread is busy: they do not pile up in its queue. One queued
// call waits for all of them (the old code queued one per frame and item), the newest frame is drawn when the thread is
// free again, and the next frame is drawn too (the redraw was asked for again). Off screen only.
void TestClosing::cameraFramesDoNotPileUp()
{
	if (QGuiApplication::platformName() != QLatin1String("offscreen")) { QSKIP("only off screen (QT_QPA_PLATFORM=offscreen)"); }

	CameraSource camera(QStringLiteral("/sinama/yok"), QString(), QString(), false);
	CameraItem::setup(&camera, nullptr);
	{
		QQuickWindow window;
		window.resize(320, 240);
		CameraItem item;
		item.setSize(QSizeF(320, 240));
		item.setParentItem(window.contentItem());
		window.show();
		QTRY_COMPARE_WITH_TIMEOUT(item.imageArea(), QRectF(0, 0, 320, 240), 5000); // drawn: no picture yet
		camera.setReplay(true, QStringLiteral("sınama"));
		QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
		QueuedCalls calls;
		camera.installEventFilter(&calls);
		item.installEventFilter(&calls);
		QImage wide(64, 36, QImage::Format_RGBX8888), square(64, 64, QImage::Format_RGBX8888);
		wide.fill(Qt::gray);
		square.fill(Qt::gray);
		std::thread([&] { // the window thread waits here: busy
			for (int i = 0; i < 100; i++) { camera.showReplayFrame(square, 64, 64); }

			camera.showReplayFrame(wide, 64, 36);
		}).join();
		QCOMPARE(calls.count, 0);
		QCoreApplication::sendPostedEvents(&camera, QEvent::MetaCall);
		QCoreApplication::sendPostedEvents(&item, QEvent::MetaCall);
		QCOMPARE(calls.count, 1); // for 101 frames
		QTRY_COMPARE_WITH_TIMEOUT(item.imageArea(), QRectF(0, 30, 320, 180), 5000); // the newest
		std::thread([&] { camera.showReplayFrame(square, 64, 64); }).join();
		QTRY_COMPARE_WITH_TIMEOUT(item.imageArea(), QRectF(40, 0, 240, 240), 5000);
	}
	CameraItem::setup(nullptr, nullptr);
}

// Camera items are destroyed on the window thread (a panel closes, the window closes) while frames are published on
// another thread. The old code checked an item's QPointer on that thread and then called the item: one destroyed in
// between was reached. AddressSanitizer stopped all 20 runs of the old code with a SEGV (Qt's own code is not
// instrumented): 5 in QMetaObject::invokeMethod on the frames' thread, 15 on the window thread without a stack. A
// race: eight items live at a time, one replaced every turn, frames without a pause, so that it happens in the test.
void TestClosing::cameraItemsDestroyedWhileFramesArrive()
{
	CameraSource camera(QStringLiteral("/sinama/yok"), QString(), QString(), false);
	camera.setReplay(true, QStringLiteral("sınama"));
	QImage frame(8, 8, QImage::Format_RGBX8888);
	frame.fill(Qt::gray);
	std::atomic<bool> stop{false};
	std::atomic<int> published{0};
	std::thread frames([&] {
		while (!stop.load()) {
			camera.showReplayFrame(frame, 8, 8);
			published++;
		}
	});
	std::deque<QQuickItem *> items;

	for (int i = 0; i < 3000; i++) {
		if (items.size() == 8) {
			delete items.front();
			items.pop_front();
		}

		items.push_back(new QQuickItem);
		camera.addItem(items.back());
		QCoreApplication::processEvents();
	}

	stop = true;
	frames.join();
	qDeleteAll(items);
	QCoreApplication::processEvents();
	QVERIFY(published.load() > 0);
}

QTEST_MAIN(TestClosing)
#include "test_closing.moc"
