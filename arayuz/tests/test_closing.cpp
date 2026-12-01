// Task group 12 (yk): nothing runs on a destroyed object when the window closes. main() destroys its objects in reverse
// order; a QProcess member is destroyed after the members declared below it, and ~QProcess kills a program still
// running and says finished() (Qt 5.15): a slot of the owner then ran on members already destroyed (r6 K5 in
// Px4Command). Each case makes that moment on purpose; AddressSanitizer (derle_sina.sh asan_*) shows the old fault,
// the ordinary build checks that nothing comes out of the destroyed object.
// The readers' programs are stand-ins in a temporary folder: python3 first on PATH runs the real one, or only sleeps
// while "yavas" is in its folder (a reading that takes long); kur.sh likewise.
#include "block_catalog.h"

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

private:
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

QTEST_MAIN(TestClosing)
#include "test_closing.moc"
