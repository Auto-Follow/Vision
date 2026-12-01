// Task group 11 (r4 O1, O2): the take-off / landing / mode buttons' client (px4-commander) never drops a request
// silently. A stand-in px4-commander (a shell script in a temporary folder) writes every call to a file; it can fail
// like PX4's client without a server ("ERROR [px4] PX4 server not running", 255) and it can take long like
// "commander takeoff" in a paused sim (lockstep: PX4's clock stands, the client waits until the sim runs again).
// The test reads only what the old class also had (run(), result) and the report signal by name, so that it builds
// against the old code too and fails there instead of not building.
#include "px4_command.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

class TestPx4Command : public QObject
{
	Q_OBJECT

private slots:
	void errorOfTheClientIsReported();
	void requestsWhileTheClientRunsGoInOrder();
	void aWordOutsideTheListIsRefusedAloud();
	void aFullQueueIsRefusedAloud();
	void aClientThatCannotStartLeavesNothingWaiting();
	void destroyedWhileTheClientRunsAndOneWaits();
	void noClient();

private:
	// a stand-in client in dir: px4-commander --instance <n> <words...>
	static bool makeClient(const QString &dir)
	{
		QFile f(dir + "/px4-commander");

		if (!f.open(QIODevice::WriteOnly)) { return false; }

		f.write("#!/bin/sh\n"
			"here=$(dirname \"$0\")\n"
			"echo \"$*\" >> \"$here/calls.log\"\n"
			"[ -f \"$here/sleep_$3\" ] && sleep \"$(cat \"$here/sleep_$3\")\"\n"
			"if [ -f \"$here/fail\" ]; then echo 'INFO  [px4] instance 0'; echo 'ERROR [px4] PX4 server not running'; exit 255; fi\n"
			"exit 0\n");
		f.close();
		return f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
	}
	static void touch(const QString &path, const QByteArray &content = QByteArray())
	{
		QFile f(path);
		QVERIFY(f.open(QIODevice::WriteOnly));
		f.write(content);
	}
	static QStringList calls(const QString &dir)
	{
		QFile f(dir + "/calls.log");
		return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).split('\n', Qt::SkipEmptyParts) : QStringList();
	}
	// the lines the interface would write to Olaylar: (text, kind)
	static QStringList texts(const QSignalSpy &spy)
	{
		QStringList out;

		for (const QList<QVariant> &a : spy) { out << a.value(0).toString(); }

		return out;
	}
	static int kindOf(const QSignalSpy &spy, const QString &part)
	{
		for (const QList<QVariant> &a : spy) {
			if (a.value(0).toString().contains(part)) { return a.value(1).toInt(); }
		}

		return -1;
	}
};

void TestPx4Command::errorOfTheClientIsReported()
{
	QTemporaryDir dir;
	QVERIFY(makeClient(dir.path()));
	touch(dir.filePath("fail"));
	Px4Command cmd(dir.path(), 0);
	QSignalSpy spy(&cmd, SIGNAL(report(QString, int)));

	cmd.run("takeoff");
	QTRY_VERIFY_WITH_TIMEOUT(!cmd.running(), 5000);
	QCOMPARE(calls(dir.path()), QStringList({"--instance 0 takeoff"}));
	QVERIFY2(spy.isValid(), "no report signal: nothing reaches Olaylar");
	// the request, then the client's own error (its last line), as a warning
	QTRY_VERIFY_WITH_TIMEOUT(texts(spy).join('|').contains("Hata (255): ERROR [px4] PX4 server not running"), 2000);
	QVERIFY(texts(spy).first().contains("commander takeoff"));
	QCOMPARE(kindOf(spy, "Hata (255)"), 2);
	QVERIFY(cmd.result().contains("PX4 server not running"));
}

void TestPx4Command::requestsWhileTheClientRunsGoInOrder()
{
	// r4 O2: in a paused sim "commander takeoff" waits for the sim; İniş and Hold pressed meanwhile were dropped
	QTemporaryDir dir;
	QVERIFY(makeClient(dir.path()));
	touch(dir.filePath("sleep_takeoff"), "0.6");
	Px4Command cmd(dir.path(), 3);
	QSignalSpy spy(&cmd, SIGNAL(report(QString, int)));

	cmd.run("takeoff");
	QVERIFY(cmd.running());
	cmd.run("land");
	cmd.run("mode auto:loiter");

	// all three reach PX4, in the order pressed (as typed one after another in pxh>)
	QTRY_COMPARE_WITH_TIMEOUT(calls(dir.path()).size(), 3, 8000);
	QCOMPARE(calls(dir.path()), QStringList({"--instance 3 takeoff", "--instance 3 land", "--instance 3 mode auto:loiter"}));
	QTRY_VERIFY_WITH_TIMEOUT(!cmd.running(), 3000);
	// the two waiting ones were said to wait, not said to be sent
	QVERIFY2(spy.isValid(), "no report signal: nothing reaches Olaylar");
	QVERIFY2(texts(spy).join('|').count("sırada") >= 2, qPrintable(texts(spy).join('|')));
	QVERIFY(!texts(spy).join('|').contains("gönderildi"));
	QTRY_COMPARE_WITH_TIMEOUT(texts(spy).join('|').count("bitti: Tamam"), 3, 2000);
}

void TestPx4Command::aWordOutsideTheListIsRefusedAloud()
{
	QTemporaryDir dir;
	QVERIFY(makeClient(dir.path()));
	Px4Command cmd(dir.path(), 0);
	QSignalSpy spy(&cmd, SIGNAL(report(QString, int)));
	QVERIFY(spy.isValid());

	cmd.run("reboot");
	QTest::qWait(300);
	QVERIFY(calls(dir.path()).isEmpty());
	QCOMPARE(spy.size(), 1);
	QCOMPARE(kindOf(spy, "reboot"), 3);
}

void TestPx4Command::aFullQueueIsRefusedAloud()
{
	QTemporaryDir dir;
	QVERIFY(makeClient(dir.path()));
	touch(dir.filePath("sleep_takeoff"), "1.5");
	Px4Command cmd(dir.path(), 0);
	QSignalSpy spy(&cmd, SIGNAL(report(QString, int)));

	cmd.run("takeoff");                       // runs
	for (int i = 0; i < 4; i++) { cmd.run("land"); } // wait
	cmd.run("mode auto:loiter");              // one too many: refused, and said so

	QTRY_COMPARE_WITH_TIMEOUT(calls(dir.path()).size(), 5, 8000);
	QVERIFY(!calls(dir.path()).join('|').contains("auto:loiter"));
	QVERIFY2(spy.isValid(), "no report signal: nothing reaches Olaylar");
	QVERIFY2(kindOf(spy, "commander mode auto:loiter") == 3, qPrintable(texts(spy).join('|')));
}

void TestPx4Command::aClientThatCannotStartLeavesNothingWaiting()
{
	// task group 12 (r6 K4): PX4's build folder goes away while requests wait (a rebuild). The old code lost one of them
	// and kept the other: the next press of İniş sent it too, so AUTO FOLLOW went out after the landing
	QTemporaryDir dir;
	QVERIFY(makeClient(dir.path()));
	touch(dir.filePath("sleep_takeoff"), "0.6");
	Px4Command cmd(dir.path(), 0);
	QSignalSpy spy(&cmd, SIGNAL(report(QString, int)));

	cmd.run("takeoff");
	cmd.run("land");
	cmd.run("mode auto:loiter");
	cmd.run("mode ext1");
	QTRY_COMPARE_WITH_TIMEOUT(calls(dir.path()).size(), 1, 3000);
	QVERIFY(QFile::remove(dir.filePath("px4-commander")));
	QTRY_VERIFY_WITH_TIMEOUT(texts(spy).join('|').contains("çalıştırılamadı"), 5000);
	QTest::qWait(300);

	QVERIFY(makeClient(dir.path()));           // the client is there again, and only İniş is pressed
	cmd.run("land");
	QTest::qWait(1000);
	QCOMPARE(calls(dir.path()), QStringList({"--instance 0 takeoff", "--instance 0 land"}));
	QCOMPARE(cmd.waiting(), 0);
	// what was not sent was said, each one as a fault
	QCOMPARE(kindOf(spy, "Gönderilmedi: commander mode auto:loiter"), 3);
	QCOMPARE(kindOf(spy, "Gönderilmedi: commander mode ext1"), 3);
}

void TestPx4Command::destroyedWhileTheClientRunsAndOneWaits()
{
	// task group 12 (r6 K5): the window closed while "commander takeoff" waits in a paused sim and İniş waits behind it.
	// ~QProcess kills the client and says finished(); the old code then ran on members already destroyed
	// (AddressSanitizer: heap-use-after-free; without it anything may happen). Nothing more may be sent.
	QTemporaryDir dir;
	QVERIFY(makeClient(dir.path()));
	touch(dir.filePath("sleep_takeoff"), "1.5");
	auto *cmd = new Px4Command(dir.path(), 0);
	cmd->run("takeoff");
	cmd->run("land");
	QTRY_COMPARE_WITH_TIMEOUT(calls(dir.path()).size(), 1, 3000);
	delete cmd;
	QTest::qWait(2500);
	QCOMPARE(calls(dir.path()), QStringList({"--instance 0 takeoff"}));
}

void TestPx4Command::noClient()
{
	QTemporaryDir dir;                         // no px4-commander in it
	Px4Command cmd(dir.path(), 0);
	QSignalSpy spy(&cmd, SIGNAL(report(QString, int)));
	QVERIFY(spy.isValid());
	QVERIFY(!cmd.available());

	cmd.run("land");
	QCOMPARE(spy.size(), 1);
	QVERIFY(texts(spy).first().contains("bulunamadı"));
	QCOMPARE(kindOf(spy, "bulunamadı"), 3);
}

QTEST_GUILESS_MAIN(TestPx4Command)
#include "test_px4_command.moc"
