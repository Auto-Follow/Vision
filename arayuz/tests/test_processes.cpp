// Task group 2: the process finder on a fake /proc tree (PX4's instance and folder, Gazebo, our sim commands, the
// Vision chain and its recipe, Kurt's sender, QGC; only the interface's own GZ_PARTITION counts) and the launcher
// (a new session, output into its log file).
#include "launcher.h"
#include "process_finder.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

namespace
{
void writeFile(const QString &path, const QByteArray &data)
{
	QFile f(path);
	QVERIFY(f.open(QIODevice::WriteOnly));
	f.write(data);
}

// one process of the fake tree: argv joined with NUL as in /proc/<pid>/cmdline
void addProcess(const QString &root, int pid, const QStringList &argv, const QString &partition, const QString &comm = QString(),
		const QString &cwd = QString())
{
	const QString dir = QStringLiteral("%1/%2").arg(root).arg(pid);
	QDir().mkpath(dir);
	QByteArray cmdline;

	for (const QString &a : argv) { cmdline += a.toUtf8() + '\0'; }

	writeFile(dir + "/cmdline", cmdline);
	writeFile(dir + "/comm", (comm.isEmpty() ? argv.value(0).section('/', -1).left(15) : comm).toUtf8() + "\n");
	writeFile(dir + "/environ", QByteArray("HOME=/home/u\0", 13) + (partition.isEmpty() ? QByteArray()
		  : "GZ_PARTITION=" + partition.toUtf8() + '\0'));

	if (!cwd.isEmpty()) { QFile::link(cwd, dir + "/cwd"); }
}
}

class TestProcesses : public QObject
{
	Q_OBJECT

private slots:
	void findsOnlyOurPartition();
	void startedAndStoppedEvents();
	void launcherStartsInANewSession();
};

void TestProcesses::findsOnlyOurPartition()
{
	QTemporaryDir root;
	const QString r = root.path();
	addProcess(r, 100, {"/home/u/Autopilot/build/px4_sitl_default/bin/px4", "-i", "3"}, "claude_ar", "px4",
		   "/home/u/Autopilot/build/px4_sitl_default/rootfs");
	addProcess(r, 101, {"bin/px4"}, "baska", "px4", "/home/u/Autopilot-m15-deneme/build/px4_sitl_default/rootfs");
	addProcess(r, 102, {"ruby", "/usr/bin/gz", "sim", "--verbose=1", "-r", "-s", "/x/duz_alan.sdf"}, "claude_ar");
	addProcess(r, 103, {"ruby", "/usr/bin/gz", "sim", "-g"}, "claude_ar");
	addProcess(r, 104, {"python3", "/home/u/Autopilot/tez/sim/yon_paylas.py"}, "claude_ar");
	addProcess(r, 105, {"/usr/bin/python3", "-m", "vision.zincir", "coco_onnx", "--kayit", "/k/d"}, "claude_ar");
	addProcess(r, 106, {"/tmp/.mount_QGrounAb12/QGroundControl"}, "", "QGroundControl");
	addProcess(r, 107, {"python3", "/home/u/Autopilot-m15-deneme/af_los_gonder.py"}, "");  // the default partition
	addProcess(r, 108, {}, "claude_ar");                                                   // a kernel thread
	addProcess(r, 109, {"/home/u/Autopilot/build/px4_sitl_default/bin/px4-commander", "--instance", "3", "takeoff"},
		   "claude_ar");
	addProcess(r, 110, {"/bin/bash", "/home/u/.local/bin/sim_kayit", "deneme_a"}, "claude_ar");
	QDir().mkpath(r + "/self");

	const QList<FoundProcess> found = ProcessFinder::scan(r, "claude_ar", 1);
	QStringList kinds;

	for (const auto &p : found) { kinds << p.kind; }

	QCOMPARE(kinds, QStringList({"px4", "gz_server", "gz_gui", "sim_yon_paylas", "vision_zinciri", "qgc", "sim_kayit"}));
	QCOMPARE(found[0].instance, 3);
	QCOMPARE(found[0].detail, QString("/home/u/Autopilot"));
	QCOMPARE(found[4].detail, QString("coco_onnx"));
	QCOMPARE(found[4].label(), QString("vision_zinciri coco_onnx"));
	QCOMPARE(found[6].detail, QString("deneme_a"));

	// the default partition sees the other PX4 (its folder from the working folder) and Kurt's sender, and QGC
	ProcessFinder other(r, "", 0);
	other.scanNow();
	QVERIFY(!other.px4Running()); // 101 is in "baska"
	QVERIFY(other.isRunning("kurt_sender"));
	QVERIFY(other.qgcRunning());
	QCOMPARE(other.directionSenders(), 1);

	ProcessFinder ours(r, "claude_ar", 0);
	ours.scanNow();
	QVERIFY(ours.px4Running());
	QCOMPARE(ours.px4Instance(), 3);
	QCOMPARE(ours.px4Folder(), QString("/home/u/Autopilot"));
	QVERIFY(ours.gzServer());
	QCOMPARE(ours.directionSenders(), 1);              // sim_yon_paylas; the chain only counts when it is active
	QCOMPARE(ours.directionSender(), QString("sim_yon_paylas + vision_zinciri coco_onnx"));

	// Gazebo as /proc really shows it: ruby rewrote its title, so cmdline is one string with spaces (no NULs)
	FoundProcess retitled;
	QVERIFY(ProcessFinder::classify({"gz sim -s -r --headless-rendering -v 3 /x/duz_alan.sdf"}, "ruby", "", retitled));
	QCOMPARE(retitled.kind, QString("gz_server"));
	QVERIFY(ProcessFinder::classify({"gz sim -g"}, "ruby", "", retitled));
	QCOMPARE(retitled.kind, QString("gz_gui"));

	FoundProcess relative;
	QVERIFY(ProcessFinder::classify({"bin/px4"}, "px4", "/home/u/Autopilot-m15-deneme/build/px4_sitl_default/rootfs", relative));
	QCOMPARE(relative.detail, QString("/home/u/Autopilot-m15-deneme"));
}

void TestProcesses::startedAndStoppedEvents()
{
	QTemporaryDir root;
	const QString r = root.path();
	addProcess(r, 200, {"python3", "/a/tez/sim/yon_paylas.py"}, "");
	ProcessFinder finder(r, "", 0);
	QSignalSpy events(&finder, &ProcessFinder::event);
	finder.scanNow();
	QCOMPARE(events.count(), 1);                       // what already ran when the window opened
	QCOMPARE(events[0][0].toString(), QString("sim_yon_paylas çalışıyor"));
	QSignalSpy changed(&finder, &ProcessFinder::changed);
	QCOMPARE(finder.kinds(), QStringList{"sim_yon_paylas"});   // what QML bindings read (zb: H1)

	QDir(r + "/200").removeRecursively();
	addProcess(r, 201, {"python3", "/a/tez/sim/konum_paylas.py"}, "");
	finder.scanNow();
	QCOMPARE(events.count(), 3);
	QCOMPARE(events[1][0].toString(), QString("sim_yon_paylas durdu"));
	QCOMPARE(events[1][1].toInt(), 2);
	QCOMPARE(events[2][0].toString(), QString("sim_konum_paylas başladı"));
	QCOMPARE(changed.count(), 1);                      // kinds' NOTIFY: the bindings on it are computed again
	QCOMPARE(finder.kinds(), QStringList{"sim_konum_paylas"});

	finder.scanNow();                                  // nothing changed: no event
	QCOMPARE(events.count(), 3);
	QCOMPARE(changed.count(), 1);
}

void TestProcesses::launcherStartsInANewSession()
{
	QTemporaryDir logs;
	Launcher launcher(logs.path());
	const qint64 pid = launcher.start("deneme", "sh", {"-c", "echo merhaba; sleep 2"});
	QVERIFY(pid > 0);
	QVERIFY(launcher.lastLog().startsWith(logs.path() + "/deneme_"));

	// /proc/<pid>/stat: "pid (comm) state ppid pgrp session ..." — the session is its own
	auto session = [pid] {
		QFile stat(QStringLiteral("/proc/%1/stat").arg(pid));
		return stat.open(QIODevice::ReadOnly)
		       ? QString::fromLatin1(stat.readAll()).section(')', -1).split(' ', Qt::SkipEmptyParts).value(3).toLongLong() : -1;
	};
	QTRY_COMPARE_WITH_TIMEOUT(session(), pid, 2000);  // session id = its own pid: setsid (once it has run)

	QTRY_VERIFY_WITH_TIMEOUT([&] {
		QFile log(launcher.lastLog());
		return log.open(QIODevice::ReadOnly) && log.readAll().contains("merhaba");
	}(), 3000);
	QCOMPARE(launcher.start("yok", ""), qint64(-1));
}

QTEST_GUILESS_MAIN(TestProcesses)
#include "test_processes.moc"
