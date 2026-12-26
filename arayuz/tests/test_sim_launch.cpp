// "Simi aç"'s opening made robust for the team (sim_launch.h). The setup check's answer read for
// what the sim needs, kur.sh run by the interface when PX4 was built again, and the reason of a sim terminal whose
// command ends before PX4 ever ran. Stand-in kur.sh scripts and a stand-in terminal command in temporary folders.
#include "sim_control.h"
#include "sim_launch.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

namespace
{
void writeFile(const QString &path, const QByteArray &data, bool executable = false)
{
	QDir().mkpath(QFileInfo(path).path());
	QFile f(path);
	QVERIFY(f.open(QIODevice::WriteOnly));
	f.write(data);
	f.close();

	if (executable) { f.setPermissions(f.permissions() | QFileDevice::ExeOwner); }
}

QVariantMap entry(const QString &group, const QString &name, const QString &status, const QString &text,
		  const QVariantMap &details = {})
{
	return {{"group", group}, {"name", name}, {"status", status}, {"text", text}, {"fix", QVariantList()},
		{"details", details}};
}

QVariantMap checkOf(const QVariantList &checks)
{
	return {{"surum", 1}, {"checks", checks}};
}

const QString BUILD = "/a/Autopilot/build/px4_sitl_default";

QVariantList allOk()
{
	return {entry("px4", "px4_derlemesi", "ok", "PX4 derlenmiş", {{"build", BUILD}}),
		entry("px4", "make_hedefleri", "ok", "make hedefleri: gz_x500_kamera_35_duz_alan"),
		entry("baglar", "dünya duz_alan.sdf", "ok", "dünya duz_alan.sdf: bu depoyu gösteriyor",
		      {{"at", "/a/Autopilot/Tools/simulation/gz/worlds/duz_alan.sdf"}}),
		entry("baglar", "airframe 22001_gz_x500_kamera_35", "ok", "bu depoyu gösteriyor",
		      {{"at", BUILD + "/etc/init.d-posix/airframes/22001_gz_x500_kamera_35"}}),
		entry("eklentiler", "eklenti insan_hareket", "ok", "eklenti insan_hareket derli ve kaynaktan yeni")};
}

// a stand-in kur.sh in <dir>/tez/sim: "--denetle --json" answers <check> until kur.sh ran (then all ok); kur.sh
// writes "ran" into <dir>/ran, says <lines> (in printf's single quotes: an apostrophe as "PX4'e" quoted) and leaves
// with <code> 0.5 s later (as the real one, it takes a while: the stage it is shown under can be seen; ended at once,
// the check, kur.sh and the check again could all be over within one 50 ms step of QTRY)
QString fakeKur(const QString &dir, const QVariantMap &check, const QString &lines, int code)
{
	const QByteArray before = QJsonDocument::fromVariant(check).toJson(QJsonDocument::Compact);
	const QByteArray after = QJsonDocument::fromVariant(checkOf(allOk())).toJson(QJsonDocument::Compact);
	writeFile(dir + "/before.json", before);
	writeFile(dir + "/after.json", after);
	writeFile(dir + "/Makefile", "# stand-in\n");
	writeFile(dir + "/tez/sim/kur.sh", QStringLiteral(
			  "#!/usr/bin/env bash\nroot=\"$(cd \"$(dirname \"$0\")/../..\" && pwd)\"\n"
			  "if [ \"$1\" = --denetle ]; then\n"
			  "  if [ -e \"$root/ran\" ] && [ %2 -eq 0 ]; then cat \"$root/after.json\"; exit 0; fi\n"
			  "  cat \"$root/before.json\"; exit 1\nfi\n"
			  "echo ran >> \"$root/ran\"\nsleep 0.5\nprintf '%1\\n'\nexit %2\n").arg(QString(lines).replace("'", "'\\''"))
			  .arg(code).toUtf8(), true);
	return dir;
}

QStringList texts(const QSignalSpy &spy)
{
	QStringList list;

	for (const QList<QVariant> &call : spy) { list << call.at(0).toString(); }

	return list;
}

bool anyContains(const QStringList &list, const QString &part)
{
	for (const QString &s : list) {
		if (s.contains(part)) { return true; }
	}

	return false;
}
}

class TestSimLaunch : public QObject
{
	Q_OBJECT

private slots:
	void needFromTheSetupCheck();
	void lastLinesOfTheTerminal();
	void theCompilersErrorIsFound();
	void terminalRecordsItsOutputAndExit();
	void readyWithoutKur();
	void kurRunWhenPx4WasBuiltAgain();
	void kurThatFailsStopsTheOpening();
	void px4NeverBuilt();
	void checkThatCannotBeReadDoesNotStopTheOpening();
	void earlyExitIsReported();
	void aBrokenBuildSaysWhereTheErrorIs();
	void px4ThatStopsAtOnceIsAFailedOpening();
	void endAfterPx4RanIsOnlyInformation();
	void openingLastsUntilPx4Comes();
	void openingEndsWhenNoTerminalCame();
	void aClosedWindowLeavesNothingBehind();
	void theTerminalsClientIsNotItsShell();
};

void TestSimLaunch::needFromTheSetupCheck()
{
	QString why;
	bool rebuilt = true;
	QCOMPARE(SetupNeed::of(checkOf(allOk()), &why, &rebuilt), SetupNeed::Ready);
	QVERIFY(why.isEmpty());
	QVERIFY(!rebuilt);

	// make px4_sitl set the build's etc/ up again: the airframe's link in the build folder is gone
	QVariantList list = allOk();
	list[3] = entry("baglar", "airframe 22001_gz_x500_kamera_35", "error", "airframe 22001_gz_x500_kamera_35: PX4'e tanıtılmamış",
			{{"at", BUILD + "/etc/init.d-posix/airframes/22001_gz_x500_kamera_35"}});
	QCOMPARE(SetupNeed::of(checkOf(list), &why, &rebuilt), SetupNeed::RunKur);
	QCOMPARE(why, QString("airframe 22001_gz_x500_kamera_35: PX4'e tanıtılmamış"));
	QVERIFY(rebuilt);

	// a world that came with git pull: not linked yet, but PX4 was not built again
	list = allOk();
	list[2] = entry("baglar", "dünya yeni.sdf", "error", "dünya yeni.sdf: PX4'e tanıtılmamış",
			{{"at", "/a/Autopilot/Tools/simulation/gz/worlds/yeni.sdf"}});
	QCOMPARE(SetupNeed::of(checkOf(list), &why, &rebuilt), SetupNeed::RunKur);
	QVERIFY(!rebuilt);

	// a fresh clone built once, kur.sh never run: the links outside the build folder are missing too: not "built again"
	list = allOk();
	list[2] = entry("baglar", "dünya duz_alan.sdf", "error", "dünya duz_alan.sdf: PX4'e tanıtılmamış",
			{{"at", "/a/Autopilot/Tools/simulation/gz/worlds/duz_alan.sdf"}});
	list[3] = entry("baglar", "airframe 22001_gz_x500_kamera_35", "error", "airframe 22001_gz_x500_kamera_35: PX4'e tanıtılmamış",
			{{"at", BUILD + "/etc/init.d-posix/airframes/22001_gz_x500_kamera_35"}});
	QCOMPARE(SetupNeed::of(checkOf(list), &why, &rebuilt), SetupNeed::RunKur);
	QCOMPARE(why, QString("dünya duz_alan.sdf: PX4'e tanıtılmamış ve 1 eksik daha"));
	QVERIFY(!rebuilt);

	// the warnings kur.sh mends: no make target, a plugin older than its source
	list = allOk();
	list[1] = entry("px4", "make_hedefleri", "warning", "make hedefi yok: gz_x500_kamera_35_duz_alan", {{"missing", QStringList{"x"}}});
	QCOMPARE(SetupNeed::of(checkOf(list)), SetupNeed::RunKur);
	list = allOk();
	list[4] = entry("eklentiler", "eklenti insan_hareket", "warning", "eklenti insan_hareket kaynaktan eski",
			{{"newest_source", "/a/x.cpp"}});
	QCOMPARE(SetupNeed::of(checkOf(list)), SetupNeed::RunKur);

	// a warning kur.sh does not mend (a real file of PX4 with our name: ATLANDI) would run it at every opening: not
	list = allOk();
	list[2] = entry("baglar", "dünya duz_alan.sdf", "warning", "PX4'te bu adla gerçek bir dosya var",
			{{"at", "/a/Autopilot/Tools/simulation/gz/worlds/duz_alan.sdf"}});
	QCOMPARE(SetupNeed::of(checkOf(list)), SetupNeed::Ready);

	// what the sim does not need to open: the short commands, Python, Gazebo's session log
	list = allOk();
	list << entry("kisa_komutlar", "kisa_komutlar", "error", "yok: sim_kur") << entry("python", "venv_tez", "warning", "yok");
	QCOMPARE(SetupNeed::of(checkOf(list)), SetupNeed::Ready);

	// PX4 never built: kur.sh cannot help (it stops at once), nor can the sim's make target
	list = allOk();
	list[0] = entry("px4", "px4_derlemesi", "error", "PX4 derlenmemiş (~/a/build/px4_sitl_default yok ya da eksik)");
	QCOMPARE(SetupNeed::of(checkOf(list), &why), SetupNeed::NotBuilt);
	QVERIFY(why.startsWith("PX4 derlenmemiş"));

	// the check recorded from a real run: only short commands and Python missing
	QFile f(AF_TEST_DATA "/autopilot/tez/sim/denetim/kurulum_denetimi.json");
	QVERIFY(f.open(QIODevice::ReadOnly));
	QCOMPARE(SetupNeed::of(QJsonDocument::fromJson(f.readAll()).toVariant().toMap()), SetupNeed::Ready);
}

void TestSimLaunch::lastLinesOfTheTerminal()
{
	QTemporaryDir dir;
	const QString log = dir.path() + "/sim.log";
	// as script writes it: its header and footer, the terminal's \r\n, PX4's colours
	writeFile(log, "Script started on 2026-12-06 23:16:53+03:00 [COMMAND=\"make px4_sitl\" <not executed on terminal>]\n"
		  "[0/1] cd /a && make\r\n\x1b[31mERROR [init] Unknown model gz_x500_kamera_35\x1b[0m\r\n\r\n"
		  "ninja: build stopped: subcommand failed.\r\nmake: *** [Makefile:232: px4_sitl] Error 1\r\n\r\n"
		  "Script done on 2026-12-06 23:16:55+03:00 [COMMAND_EXIT_CODE=\"2\"]\n");
	QCOMPARE(SimLog::lastLines(log, 3), QStringList({"ERROR [init] Unknown model gz_x500_kamera_35",
		 "ninja: build stopped: subcommand failed.", "make: *** [Makefile:232: px4_sitl] Error 1"}));
	QCOMPARE(SimLog::lastLines(log, 10).size(), 4);
	QVERIFY(SimLog::lastLines(dir.path() + "/yok.log", 3).isEmpty());

	// a long log: only its end is read
	QByteArray big;

	for (int i = 0; i < 5000; i++) { big += "INFO  [px4] satır " + QByteArray::number(i) + "\n"; }

	writeFile(log, big + "son satır\n");
	QCOMPARE(SimLog::lastLines(log, 2), QStringList({"INFO  [px4] satır 4999", "son satır"}));
}

void TestSimLaunch::theCompilersErrorIsFound()
{
	// 26.12: a semicolon missing in the follow module; the last lines of make do not hold the error itself
	QTemporaryDir dir;
	const QString log = dir.path() + "/sim.log";
	const QByteArray broken("[1/13] Building CXX object src/modules/auto_follow/AutoFollow.cpp.o\r\n"
				"\x1b[31mFAILED: \x1b[0msrc/modules/auto_follow/AutoFollow.cpp.o \r\n/usr/bin/c++ -Werror -c AutoFollow.cpp\r\n"
				"\x1b[01m\x1b[K/a/Autopilot/src/modules/auto_follow/AutoFollow.cpp:434:82:\x1b[m\x1b[K \x1b[01;31m\x1b[Kerror: "
				"\x1b[m\x1b[Kexpected \xe2\x80\x98\x1b[01m\x1b[K;\x1b[m\x1b[K\xe2\x80\x99 before \xe2\x80\x98\x1b[01m\x1b[K_status\x1b[m\x1b[K\xe2\x80\x99\r\n"
				"  434 |    _status.range_error = 1\r\n  435 |    _status.yaw_frozen = 2;\r\n"
				"compilation terminated due to -Wfatal-errors.\r\nninja: build stopped: subcommand failed.\r\n"
				"make: *** [Makefile:227: px4_sitl] Error 1\r\n");
	writeFile(log, broken);
	QCOMPARE(SimLog::compilerError(log, "/a/Autopilot"),
		 QString::fromUtf8("src/modules/auto_follow/AutoFollow.cpp, satır 434: expected ‘;’ before ‘_status’"));
	QVERIFY(SimLog::compilerError(log, "/b").startsWith("/a/Autopilot/src/modules/")); // another folder's file: its whole path

	// the folder is a link: the compiler writes the path the link leads to
	QVERIFY(QDir(dir.path()).mkpath("asil/src"));
	QVERIFY(QFile::link(dir.path() + "/asil", dir.path() + "/bag"));
	writeFile(log, QFileInfo(dir.path() + "/asil").canonicalFilePath().toUtf8() + "/src/a.cpp:3:1: error: x\r\n");
	QCOMPARE(SimLog::compilerError(log, dir.path() + "/bag"), QString("src/a.cpp, satır 3: x"));

	// PX4's own "ERROR [..]" lines and a build without an error are none
	writeFile(log, "ERROR [init] Unknown model gz_x500_kamera_35\r\nmake: *** [Makefile:232: px4_sitl] Error 1\r\n");
	QVERIFY(SimLog::compilerError(log, "/a/Autopilot").isEmpty());
	QVERIFY(SimLog::compilerError(dir.path() + "/yok.log", "/a").isEmpty());
}

void TestSimLaunch::terminalRecordsItsOutputAndExit()
{
	QTemporaryDir dir;
	const QString log = dir.path() + "/sim terminal.log", exitFile = dir.path() + "/sim terminal.exit";
	const QString queues = GzQueues::shellPrefix();
	const QStringList args = SimOpen::terminalArguments("/a/Autopilot", "HEADLESS=1 make px4_sitl gz_x500_kamera_35_duz_alan",
				 log, exitFile);
	// the same window and interactive bash as before; script runs the line (PX4 still has a terminal) and writes it all
	// into the log, the exit code into its own file
	QCOMPARE(args.mid(0, 8), QStringList({"--title", "PX4 SITL", "--working-directory", "/a/Autopilot", "--", "bash", "-i", "-c"}));
	QCOMPARE(args.size(), 9);
	QCOMPARE(args.last(), queues + "script -qefc 'HEADLESS=1 make px4_sitl gz_x500_kamera_35_duz_alan' '" + log
		 + "'; echo $? > '" + exitFile + "'");

	// run as the terminal runs it (without -i: no ~/.bashrc in a test), with a line that fails at once
	QStringList bash = SimOpen::terminalArguments(dir.path(), "echo \"ninja: error: unknown target gz_yok\" >&2; exit 3", log, exitFile);
	bash = bash.mid(bash.indexOf("--") + 1);
	bash.removeAll("-i");
	QProcess p;
	p.setWorkingDirectory(dir.path());
	p.start(bash.takeFirst(), bash);
	QVERIFY(p.waitForFinished(10000));
	QFile f(exitFile);
	QVERIFY(f.open(QIODevice::ReadOnly));
	QCOMPARE(f.readAll().trimmed(), QByteArray("3"));
	QCOMPARE(SimLog::lastLines(log, 1), QStringList({"ninja: error: unknown target gz_yok"}));
}

void TestSimLaunch::readyWithoutKur()
{
	QTemporaryDir dir;
	fakeKur(dir.path(), checkOf(allOk()), "kur", 0);
	SimLaunch launch(dir.path() + "/gunluk", [] { return false; });
	QSignalSpy ready(&launch, &SimLaunch::ready), failed(&launch, &SimLaunch::failed), events(&launch, &SimLaunch::event);
	launch.prepare(dir.path());
	QVERIFY(launch.busy());
	QVERIFY(ready.wait(10000));
	QCOMPARE(failed.count(), 0);
	QVERIFY(!launch.busy());
	QVERIFY(!QFile::exists(dir.path() + "/ran")); // kur.sh was not run
	QVERIFY(!anyContains(texts(events), "kur.sh"));
}

void TestSimLaunch::kurRunWhenPx4WasBuiltAgain()
{
	QTemporaryDir dir;
	QVariantList list = allOk();
	list[3] = entry("baglar", "airframe 22001_gz_x500_kamera_35", "error", "airframe 22001_gz_x500_kamera_35: PX4'e tanıtılmamış",
			{{"at", dir.path() + "/build/px4_sitl_default/etc/init.d-posix/airframes/22001_gz_x500_kamera_35"}});
	fakeKur(dir.path(), checkOf(list), "PX4'e tanıtıldı: 22001_gz_x500_kamera_35\\nbitti", 0);
	SimLaunch launch(dir.path() + "/gunluk", [] { return false; });
	QSignalSpy ready(&launch, &SimLaunch::ready), failed(&launch, &SimLaunch::failed), events(&launch, &SimLaunch::event);
	launch.prepare(dir.path());
	QTRY_VERIFY_WITH_TIMEOUT(launch.stage().contains("kur.sh"), 10000);
	QVERIFY(launch.stage().startsWith("PX4 yeniden derlenmiş"));
	QVERIFY(ready.wait(20000));
	QCOMPARE(failed.count(), 0);
	QCOMPARE(QFile::exists(dir.path() + "/ran"), true);
	const QStringList said = texts(events);
	QVERIFY2(anyContains(said, "PX4 yeniden derlenmiş (airframe 22001_gz_x500_kamera_35: PX4'e tanıtılmamış): kur.sh çalıştırılıyor…"),
		 qPrintable(said.join(" | ")));
	QVERIFY2(anyContains(said, "kur.sh bitti"), qPrintable(said.join(" | ")));
	// its output is kept in the interface's log folder
	const QStringList logs = QDir(dir.path() + "/gunluk").entryList({"kur_*.log"});
	QCOMPARE(logs.size(), 1);
	QCOMPARE(SimLog::lastLines(dir.path() + "/gunluk/" + logs.first(), 1), QStringList({"bitti"}));
}

void TestSimLaunch::kurThatFailsStopsTheOpening()
{
	QTemporaryDir dir;
	QVariantList list = allOk();
	list[4] = entry("eklentiler", "eklenti insan_hareket", "error", "eklenti insan_hareket derlenmemiş: sim insansız ya da hatayla açılır.");
	fakeKur(dir.path(), checkOf(list), "Could not find gz-sim8\\nHATA: insan_hareket eklentisi derlenemedi", 1);
	SimLaunch launch(dir.path() + "/gunluk", [] { return false; });
	QSignalSpy ready(&launch, &SimLaunch::ready), failed(&launch, &SimLaunch::failed), events(&launch, &SimLaunch::event);
	launch.prepare(dir.path());
	QVERIFY(failed.wait(20000));
	QCOMPARE(ready.count(), 0);
	const QStringList said = texts(events);
	QVERIFY2(anyContains(said, "Sim kurulumu eksik (eklenti insan_hareket derlenmemiş"), qPrintable(said.join(" | ")));
	QVERIFY2(anyContains(said, "kur.sh başarısız (çıkış 1): HATA: insan_hareket eklentisi derlenemedi"), qPrintable(said.join(" | ")));
	QVERIFY(launch.problem().contains("Sim açılmadı"));
	QVERIFY(launch.problem().contains("Could not find gz-sim8\nHATA: insan_hareket eklentisi derlenemedi"));
	QVERIFY(!launch.busy());
}

void TestSimLaunch::px4NeverBuilt()
{
	QTemporaryDir dir;
	QVariantList list = allOk();
	list[0] = entry("px4", "px4_derlemesi", "error", "PX4 derlenmemiş (~/a/build/px4_sitl_default yok ya da eksik): sim açılmaz, kur.sh çalışmaz.");
	fakeKur(dir.path(), checkOf(list), "kur", 1);
	SimLaunch launch(dir.path() + "/gunluk", [] { return false; });
	QSignalSpy ready(&launch, &SimLaunch::ready), failed(&launch, &SimLaunch::failed), events(&launch, &SimLaunch::event);
	launch.prepare(dir.path());
	QVERIFY(failed.wait(10000));
	QCOMPARE(ready.count(), 0);
	QVERIFY(!QFile::exists(dir.path() + "/ran"));
	QVERIFY(launch.problem().contains("PX4 derlenmemiş"));
	QVERIFY(launch.problem().contains("make px4_sitl"));
	QVERIFY(anyContains(texts(events), "Sim açılmadı: PX4 derlenmemiş"));
}

void TestSimLaunch::checkThatCannotBeReadDoesNotStopTheOpening()
{
	QTemporaryDir dir;
	writeFile(dir.path() + "/Makefile", "#\n");
	writeFile(dir.path() + "/tez/sim/kur.sh", "#!/usr/bin/env bash\necho 'python3: not found' >&2\nexit 127\n", true);
	SimLaunch launch(dir.path() + "/gunluk", [] { return false; });
	QSignalSpy ready(&launch, &SimLaunch::ready), events(&launch, &SimLaunch::event);
	launch.prepare(dir.path());
	QVERIFY(ready.wait(10000));
	QVERIFY2(anyContains(texts(events), "Kurulum denetimi yapılamadı"), qPrintable(texts(events).join(" | ")));
}

void TestSimLaunch::earlyExitIsReported()
{
	QTemporaryDir dir;
	SimLaunch launch(dir.path() + "/gunluk", [] { return false; });
	QSignalSpy failed(&launch, &SimLaunch::failed), events(&launch, &SimLaunch::event);
	QStringList bash = launch.terminalArguments(dir.path(), "echo 'ERROR [init] Unknown model gz_x500_kamera_35'; exit 2");
	QVERIFY(launch.terminalLog().startsWith(dir.path() + "/gunluk/sim_terminal_"));
	bash = bash.mid(bash.indexOf("--") + 1);
	bash.removeAll("-i");
	launch.watch();
	QProcess p;
	p.start(bash.takeFirst(), bash);
	QVERIFY(p.waitForFinished(10000));
	QVERIFY(failed.wait(5000));
	const QStringList said = texts(events);
	QVERIFY2(anyContains(said, "Sim açılamadı: terminaldeki komut"), qPrintable(said.join(" | ")));
	QVERIFY2(anyContains(said, "(çıkış 2): ERROR [init] Unknown model gz_x500_kamera_35"), qPrintable(said.join(" | ")));
	QVERIFY(launch.problem().contains("PX4 hiç görünmedi"));
	QVERIFY(launch.problem().contains("ERROR [init] Unknown model gz_x500_kamera_35"));
	QVERIFY(launch.problem().contains("Simi aç'a yeniden bas")); // Unknown model: kur.sh's links gone during that make
	QVERIFY(launch.problem().contains(launch.terminalLog().section('/', -1)));
}

void TestSimLaunch::aBrokenBuildSaysWhereTheErrorIs()
{
	QTemporaryDir dir;
	SimLaunch launch(dir.path() + "/gunluk", [] { return false; });
	QSignalSpy failed(&launch, &SimLaunch::failed), events(&launch, &SimLaunch::event);
	const QString line = dir.path() + "/src/modules/auto_follow/AutoFollow.cpp:434:82: error: expected ;";
	QStringList bash = launch.terminalArguments(dir.path(), "echo '" + line + "'; seq 1 20; echo 'make: *** [Makefile:227: px4_sitl] Error 1'; exit 2");
	bash = bash.mid(bash.indexOf("--") + 1);
	bash.removeAll("-i");
	launch.watch();
	QProcess p;
	p.start(bash.takeFirst(), bash);
	QVERIFY(p.waitForFinished(10000));
	QVERIFY(failed.wait(5000));
	const QString said = "PX4 derlenmedi: src/modules/auto_follow/AutoFollow.cpp, satır 434: expected ;";
	QVERIFY2(launch.problem().contains(said), qPrintable(launch.problem()));
	QVERIFY(launch.problem().contains("Error 1")); // the last lines stay below it
	QVERIFY2(anyContains(texts(events), "(çıkış 2): " + said), qPrintable(texts(events).join(" | ")));
}

void TestSimLaunch::px4ThatStopsAtOnceIsAFailedOpening()
{
	// the process finder looks once a second: a PX4 that stops at "Unknown model" is sometimes seen before it ends
	QTemporaryDir dir;
	bool px4 = false;
	SimLaunch launch(dir.path() + "/gunluk", [&px4] { return px4; });
	QSignalSpy failed(&launch, &SimLaunch::failed), events(&launch, &SimLaunch::event);
	QStringList bash = launch.terminalArguments(dir.path(), "echo 'ERROR [init] Unknown model gz_x500_kamera_35'; exit 255");
	bash = bash.mid(bash.indexOf("--") + 1);
	bash.removeAll("-i");
	launch.watch();
	px4 = true;
	QProcess p;
	p.start(bash.takeFirst(), bash);
	QVERIFY(p.waitForFinished(10000));
	QVERIFY(failed.wait(5000));
	const QStringList said = texts(events);
	QVERIFY2(anyContains(said, "Sim açılamadı: terminaldeki komut"), qPrintable(said.join(" | ")));
	QVERIFY2(anyContains(said, "(çıkış 255): ERROR [init] Unknown model gz_x500_kamera_35"), qPrintable(said.join(" | ")));
	QVERIFY(launch.problem().contains("PX4 açıldı ama"));
	QVERIFY(launch.problem().contains("Simi aç'a yeniden bas"));
}

void TestSimLaunch::endAfterPx4RanIsOnlyInformation()
{
	QTemporaryDir dir;
	bool px4 = false;
	SimLaunch launch(dir.path() + "/gunluk", [&px4] { return px4; });
	QSignalSpy failed(&launch, &SimLaunch::failed), events(&launch, &SimLaunch::event);
	QStringList bash = launch.terminalArguments(dir.path(), "sleep 1.5; exit 0");
	bash = bash.mid(bash.indexOf("--") + 1);
	bash.removeAll("-i");
	launch.watch();
	px4 = true; // PX4 ran (pxh>), then the sim was closed
	QProcess p;
	p.start(bash.takeFirst(), bash);
	QVERIFY(p.waitForFinished(10000));
	QTRY_VERIFY_WITH_TIMEOUT(anyContains(texts(events), "Sim terminali kapandı (çıkış 0"), 5000);
	QCOMPARE(failed.count(), 0);
	QVERIFY(launch.problem().isEmpty());
}

void TestSimLaunch::openingLastsUntilPx4Comes()
{
	QTemporaryDir dir;
	bool px4 = false;
	SimLaunch launch(dir.path() + "/gunluk", [&px4] { return px4; });
	QSignalSpy events(&launch, &SimLaunch::event);
	QVERIFY(!launch.opening());
	QStringList bash = launch.terminalArguments(dir.path(), "sleep 5");
	bash = bash.mid(bash.indexOf("--") + 1);
	bash.removeAll("-i");
	launch.watch();
	QProcess p;
	p.start(bash.takeFirst(), bash);
	QTest::qWait(1500); // the terminal compiles
	QVERIFY(launch.opening());
	px4 = true;
	QTRY_VERIFY_WITH_TIMEOUT(!launch.opening(), 1500);
	QVERIFY2(texts(events).isEmpty(), qPrintable(texts(events).join(" | ")));
	p.terminate();
	p.waitForFinished(5000);
}

void TestSimLaunch::openingEndsWhenNoTerminalCame()
{
	QTemporaryDir dir;
	SimLaunch launch(dir.path() + "/gunluk", [] { return false; });
	QSignalSpy events(&launch, &SimLaunch::event);
	launch.setWindowWait(1000);
	launch.terminalArguments(dir.path(), "true");
	launch.watch();
	QVERIFY(launch.opening());
	QTRY_VERIFY_WITH_TIMEOUT(!launch.opening(), 4000);
	QVERIFY(anyContains(texts(events), "Sim açılmadı: terminal penceresi görünmedi"));
}

void TestSimLaunch::aClosedWindowLeavesNothingBehind()
{
	// the window closed while PX4 compiles: the shell ends at once, script and what it runs would go on without it
	QTemporaryDir dir;
	SimLaunch launch(dir.path() + "/gunluk", [] { return false; });
	QSignalSpy events(&launch, &SimLaunch::event), failed(&launch, &SimLaunch::failed);
	const QString pidFile = dir.path() + "/derleme.pid";
	QStringList bash = launch.terminalArguments(dir.path(), "echo $$ > " + pidFile + "; sleep 30; true");
	bash = bash.mid(bash.indexOf("--") + 1);
	bash.removeAll("-i");
	launch.watch();
	QProcess p;
	p.start(bash.takeFirst(), bash);
	QVERIFY2(p.waitForStarted(5000), "the shell did not start");
	const auto pidOf = [&pidFile] {
		QFile f(pidFile);
		return f.open(QIODevice::ReadOnly) ? f.readAll().trimmed() : QByteArray();
	};
	QTRY_VERIFY2_WITH_TIMEOUT(!pidOf().isEmpty(), "the command did not start in 10 s", 10000);
	QTest::qWait(2 * SimLaunch::POLL_MS); // the shell is up: the interface has looked at it before it goes
	QVERIFY(launch.opening());
	const QString compiling = "/proc/" + pidOf() + "/cmdline";
	QVERIFY(QFileInfo::exists(compiling));
	p.kill();
	p.waitForFinished(5000);
	QTRY_VERIFY_WITH_TIMEOUT(!launch.opening(), 3000);
	QVERIFY(anyContains(texts(events), "terminal penceresi PX4 başlamadan kapandı"));
	QCOMPARE(failed.count(), 0);
	QTRY_VERIFY_WITH_TIMEOUT(!QFileInfo::exists(compiling), 5000);
}

void TestSimLaunch::theTerminalsClientIsNotItsShell()
{
	// Ubuntu's gnome-terminal is a Python wrapper that runs "gnome-terminal.real --title ... -- bash -i -c <line>" and
	// waits for it; that client lives a while and leaves by itself, the terminal's server starts the shell meanwhile.
	// The client is not the shell: its end is not a closed window, the compiling goes on.
	QTemporaryDir dir;
	SimLaunch launch(dir.path() + "/gunluk", [] { return false; });
	QSignalSpy events(&launch, &SimLaunch::event);
	const QString pidFile = dir.path() + "/derleme.pid";
	const QStringList terminal = launch.terminalArguments(dir.path(), "echo $$ > " + pidFile + "; sleep 30; true");
	launch.watch();
	QProcess client; // the same words as the real client, under the real client's name
	client.start("bash", QStringList{"-c", "exec -a /usr/bin/gnome-terminal.real bash -c 'sleep 1.5; exit 0' \"$@\"", "x"}
		     + terminal);
	QVERIFY(client.waitForStarted(5000));
	QTest::qWait(800); // the server starts the shell after the first look found only the client
	QStringList bash = terminal.mid(terminal.indexOf("--") + 1);
	bash.removeAll("-i");
	QProcess shell;
	shell.start(bash.takeFirst(), bash);
	QVERIFY(shell.waitForStarted(5000));
	QVERIFY(client.waitForFinished(5000));
	QTest::qWait(1500); // three looks after the client left
	QVERIFY2(texts(events).isEmpty(), qPrintable(texts(events).join(" | ")));
	QVERIFY(launch.opening());
	QFile f(pidFile);
	QVERIFY(f.open(QIODevice::ReadOnly));
	const QString compiling = "/proc/" + f.readAll().trimmed() + "/cmdline";
	QVERIFY2(QFileInfo::exists(compiling), "the compiling was stopped");
	shell.kill(); // the window closed by hand now: that is seen, and what it ran is ended
	shell.waitForFinished(5000);
	QTRY_VERIFY_WITH_TIMEOUT(!launch.opening(), 3000);
	QVERIFY(anyContains(texts(events), "terminal penceresi PX4 başlamadan kapandı"));
	QTRY_VERIFY_WITH_TIMEOUT(!QFileInfo::exists(compiling), 5000);
}

QTEST_GUILESS_MAIN(TestSimLaunch)
#include "test_sim_launch.moc"
