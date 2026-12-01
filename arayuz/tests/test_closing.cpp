// Task group 12 (yk): nothing runs on a destroyed object when the window closes. main() destroys its objects in reverse
// order; a QProcess member is destroyed after the members declared below it, and ~QProcess kills a program still
// running and says finished() (Qt 5.15): a slot of the owner then ran on members already destroyed (r6 K5 in
// Px4Command). Each case makes that moment on purpose; AddressSanitizer (derle_sina.sh asan_*) shows the old fault,
// the ordinary build checks that nothing comes out of the destroyed object.
// The readers' programs are stand-ins in a temporary folder: python3 first on PATH runs the real one, or only sleeps
// while "yavas" is in its folder (a reading that takes long); kur.sh and sim_rota likewise.
// Each case runs in a process of its own (tests/CMakeLists.txt): AddressSanitizer ends a process at its first fault.
#include "block_catalog.h"
#include "block_file.h"
#include "presets.h"
#include "setup_check.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest/QtTest>

class TestClosing : public QObject
{
	Q_OBJECT

private slots:
	void catalogueDestroyedWhileReading();
	void presetsDestroyedWhileReading();
	void setupCheckDestroyedWhileRunning();
	void blockFileDestroyedWhileReading();

private:
	static bool writeFile(const QString &path, const QString &text)
	{
		QFile f(path);
		const QByteArray bytes = text.toUtf8();
		return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size();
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

// A preset is saved (Kaydet: read again) and saved once more while it is read (read again when that ends, r5 P) when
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

QTEST_MAIN(TestClosing)
#include "test_closing.moc"
