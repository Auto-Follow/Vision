// Task group 12: the sim's helpers the interface starts itself (sim_helpers.h). Stand-in helpers written into a
// temporary folder (bash: they wait for Ctrl+C as the real ones), a fake /proc tree for what the finder sees.
#include "launcher.h"
#include "process_finder.h"
#include "sim_helpers.h"

#include <QDir>
#include <QFile>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest/QtTest>

#include <signal.h>

namespace
{
void writeFile(const QString &path, const QByteArray &data, bool executable = false)
{
	QFile f(path);
	QVERIFY(f.open(QIODevice::WriteOnly));
	f.write(data);
	f.close();

	if (executable) { f.setPermissions(f.permissions() | QFileDevice::ExeOwner); }
}

// a stand-in helper: says it waits, on Ctrl+C writes "durdu" into <file>.stopped and leaves; leaves by itself after 30 s
QString waitingHelper(const QString &dir, const QString &name)
{
	const QString path = dir + "/" + name;
	writeFile(path, QStringLiteral("#!/usr/bin/env bash\ntrap 'echo durdu > \"%2.stopped\"; exit 0' INT\necho \"%1 bekliyor\"\n"
				       "for _ in $(seq 150); do sleep 0.2; done\n").arg(name, path).toUtf8(), true);
	return path;
}

// a stand-in that writes the options it was given as a line of <file>.args, then waits as waitingHelper; deaf: it does
// not leave on Ctrl+C (only after 30 s)
QString recordingHelper(const QString &dir, const QString &name, bool deaf = false)
{
	const QString path = dir + "/" + name;
	writeFile(path, QStringLiteral("#!/usr/bin/env bash\necho \"$*\" >> \"%1.args\"\n%2echo \"%3 bekliyor\"\n"
				       "for _ in $(seq 150); do sleep 0.2; done\n")
		  .arg(path, deaf ? QStringLiteral("trap '' INT\n") : QStringLiteral("trap 'exit 0' INT\n"), name).toUtf8(), true);
	return path;
}

// a stand-in that writes the AUTO_FOLLOW_PX4_YOKSA_DUR (and its old name) it was started with ("yok": none) into <file>.env, then waits
QString environmentHelper(const QString &dir, const QString &name)
{
	const QString path = dir + "/" + name;
	writeFile(path, QStringLiteral("#!/usr/bin/env bash\ntrap 'exit 0' INT\necho \"${AUTO_FOLLOW_PX4_YOKSA_DUR-yok} ${SIM_PX4_GIDINCE_DUR-yok}\" > \"%1.env\"\n"
				       "for _ in $(seq 150); do sleep 0.2; done\n").arg(path).toUtf8(), true);
	return path;
}

QStringList lines(const QString &path)
{
	QFile f(path);

	if (!f.open(QIODevice::ReadOnly)) { return {}; }

	return QString::fromUtf8(f.readAll()).split('\n', Qt::SkipEmptyParts);
}

QStringList texts(const QSignalSpy &spy)
{
	QStringList list;

	for (const auto &args : spy) { list << args.at(0).toString(); }

	return list;
}

bool anyContains(const QStringList &list, const QString &part)
{
	return std::any_of(list.begin(), list.end(), [&](const QString & s) { return s.contains(part); });
}
}

class TestSimHelpers : public QObject
{
	Q_OBJECT

private slots:
	void cardsShowTheirHelper();
	void theInterfacesSimClosing();
	void nothingInRealFlight();
	void offScreenNeverStartsTheRealCommands();
	void startsOnceAndStopsWithCtrlC();
	void oneStartedFromATerminalIsNotStartedAgain();
	void aMissingCommandSaysWhatToDo();
	void aHelperThatLeavesAtOnceSaysWhy();
	void theSimClosingStopsTheStartedOnes();
	void aMissedScanStopsNothing();
	void theSimOpenedAgainAtOnceGetsItsOwnHelpers_data();
	void theSimOpenedAgainAtOnceGetsItsOwnHelpers();
	void thePositionErrorsOptions();
	void aNewChoiceRestartsTheRunningOne();
	void aChoiceWhileItDoesNotRunWaitsForTheNextStart();
	void oneThatDoesNotStopIsNotStartedTwice();
	void theRunningOnesErrorIsShown();
	void theShownErrorOfAnotherOneRestartsIt();
	void theHelpersAreToldToStopWhenTheirPx4IsGone();
};

void TestSimHelpers::cardsShowTheirHelper()
{
	QCOMPARE(SimHelpers::kindOfSlot("ground_truth"), QString("sim_kutu_paylas"));
	QCOMPARE(SimHelpers::kindOfSlot("konum_kaynagi"), QString("sim_konum_paylas"));
	QCOMPARE(SimHelpers::kindOfSlot("takip_modu"), QString("sim_px4_kopru"));
	QCOMPARE(SimHelpers::kindOfSlot("dron"), QString("sim_px4_kopru"));
	QCOMPARE(SimHelpers::kindOfSlot("kayit"), QString());
	QCOMPARE(SimHelpers::kindOfSlot("pikselden_yon"), QString());
	QVERIFY(!SimHelpers::KINDS.contains("sim_yon_paylas")); // it sends to 14540 as the Vision chain does
}

void TestSimHelpers::theInterfacesSimClosing()
{
	const double wait = OrphanWatch::OWN_WAIT_MS;
	HelperWatch ours; // opened here: PX4 comes after a while, then goes
	QVERIFY(!ours.update(true, false, 0));
	QVERIFY(!ours.update(true, true, 1000));
	QVERIFY(!ours.update(true, true, 2000));
	QVERIFY(!ours.update(true, false, 3000)); // its PX4 missed: not yet
	QVERIFY(!ours.update(true, false, 3000 + wait - 1));
	QVERIFY(ours.update(true, false, 3000 + wait)); // gone OrphanWatch's wait: once
	QVERIFY(!ours.update(true, false, 4000 + wait));
	QVERIFY(!ours.update(false, false, 5000 + wait));

	HelperWatch other; // opened elsewhere and closed elsewhere: the helpers are not the interface's business
	QVERIFY(!other.update(false, true, 0));
	QVERIFY(!other.update(false, false, 1000));
	QVERIFY(!other.update(false, false, 1000 + wait));

	HelperWatch both; // PX4 and Gazebo gone in the same second: "ours" is remembered after OrphanWatch forgets it
	QVERIFY(!both.update(true, true, 0));
	QVERIFY(!both.update(true, false, 1000));
	QVERIFY(both.update(false, false, 1000 + wait));

	HelperWatch flicker; // one scan without PX4 stops nothing, and the wait starts again
	QVERIFY(!flicker.update(true, true, 0));
	QVERIFY(!flicker.update(true, false, 1000));
	QVERIFY(!flicker.update(true, true, 2000));
	QVERIFY(!flicker.update(true, false, 1000 + wait));
	QVERIFY(flicker.update(true, false, 1000 + 2 * wait));
}

void TestSimHelpers::nothingInRealFlight()
{
	QTemporaryDir dir, logs, proc;
	Launcher launcher(logs.path());
	ProcessFinder finder(proc.path(), "deneme_yb_t", 0);
	SimHelpers helpers(&launcher, &finder, {{"sim_px4_kopru", waitingHelper(dir.path(), "kopru")}}, false);
	QSignalSpy events(&helpers, &SimHelpers::event);

	QVERIFY(!helpers.simMode());
	QVERIFY(!helpers.start("sim_px4_kopru"));
	helpers.startAll();
	QVERIFY(helpers.running().isEmpty());
	QVERIFY(QDir(logs.path()).entryList(QDir::Files).isEmpty()); // nothing was started
	QVERIFY(anyContains(texts(events), "gerçek uçuş ortamında"));
}

void TestSimHelpers::offScreenNeverStartsTheRealCommands()
{
	QTemporaryDir logs, proc;
	Launcher launcher(logs.path());
	ProcessFinder finder(proc.path(), "deneme_yb_t", 0);
	SimHelpers helpers(&launcher, &finder, {}, true); // the default commands: sim_px4_kopru ...
	QSignalSpy events(&helpers, &SimHelpers::event);
	helpers.setSimMode(true);

	helpers.startAll();
	QVERIFY(helpers.running().isEmpty());
	QVERIFY(QDir(logs.path()).entryList(QDir::Files).isEmpty());
	QCOMPARE(events.count(), 3);
	QVERIFY(texts(events).first().contains("ekran dışı çalıştırma (terminalde: sim_px4_kopru)"));
}

void TestSimHelpers::startsOnceAndStopsWithCtrlC()
{
	QTemporaryDir dir, logs, proc;
	Launcher launcher(logs.path());
	ProcessFinder finder(proc.path(), "deneme_yb_t", 0);
	const QString truth = waitingHelper(dir.path(), "kutu");
	SimHelpers helpers(&launcher, &finder, {{"sim_kutu_paylas", truth}}, true); // a stand-in by path: off screen too
	QSignalSpy events(&helpers, &SimHelpers::event);
	QSignalSpy changed(&helpers, &SimHelpers::changed);
	helpers.setSimMode(true);

	QVERIFY(helpers.start("sim_kutu_paylas"));
	const qint64 pid = helpers.ownPid("sim_kutu_paylas");
	auto cleanup = qScopeGuard([pid] { if (pid > 0) { ::kill(pid_t(pid), SIGKILL); } });
	QVERIFY(pid > 0);
	QCOMPARE(helpers.running(), QStringList{"sim_kutu_paylas"});
	QVERIFY(changed.count() >= 2);
	QVERIFY(texts(events).last().startsWith("sim_kutu_paylas başlatılıyor (günlük "));
	QVERIFY(launcher.lastLog().contains("/sim_kutu_paylas_"));

	QVERIFY(!helpers.start("sim_kutu_paylas")); // a second one never
	QVERIFY(texts(events).last().contains("zaten çalışıyor"));
	QCOMPARE(helpers.ownPid("sim_kutu_paylas"), pid);

	QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(launcher.lastLog()) && QFile(launcher.lastLog()).size() > 0, 3000); // its trap is set
	QCOMPARE(helpers.stop("sim_kutu_paylas"), 1);
	QVERIFY(texts(events).last().startsWith("Durdur: sim_kutu_paylas (Ctrl+C"));
	QTRY_VERIFY_WITH_TIMEOUT(helpers.running().isEmpty(), 5000);
	QTRY_VERIFY_WITH_TIMEOUT(texts(events).last() == "sim_kutu_paylas durdu", 3000); // the finder never saw it (fake tree)
	QVERIFY(QFile::exists(truth + ".stopped"));
	QCOMPARE(helpers.stop("sim_kutu_paylas"), 0);
	QVERIFY(texts(events).last().startsWith("Durdurulacak sim_kutu_paylas bulunamadı"));
}

void TestSimHelpers::oneStartedFromATerminalIsNotStartedAgain()
{
	QTemporaryDir dir, logs, proc;
	const QString p = proc.path() + "/300";
	QDir().mkpath(p);
	writeFile(p + "/cmdline", QByteArray("python3\0/home/u/Autopilot/tez/sim/konum_paylas.py\0", 51));
	writeFile(p + "/comm", "python3\n");
	writeFile(p + "/environ", QByteArray("GZ_PARTITION=deneme_yb_t\0", 25));
	Launcher launcher(logs.path());
	ProcessFinder finder(proc.path(), "deneme_yb_t", 0);
	finder.scanNow();
	SimHelpers helpers(&launcher, &finder, {{"sim_konum_paylas", waitingHelper(dir.path(), "konum")}}, false);
	QSignalSpy events(&helpers, &SimHelpers::event);
	helpers.setSimMode(true);

	QCOMPARE(helpers.running(), QStringList{"sim_konum_paylas"});
	QVERIFY(!helpers.start("sim_konum_paylas"));
	QVERIFY(texts(events).last().contains("sim_konum_paylas zaten çalışıyor"));
	QVERIFY(QDir(logs.path()).entryList(QDir::Files).isEmpty());

	QFile::remove(p + "/cmdline"); // it stopped (in its terminal)
	finder.scanNow();
	QVERIFY(helpers.running().isEmpty());
}

void TestSimHelpers::aMissingCommandSaysWhatToDo()
{
	QTemporaryDir logs, proc, home;
	Launcher launcher(logs.path());
	ProcessFinder finder(proc.path(), "deneme_yb_t", 0);
	SimHelpers helpers(&launcher, &finder, {{"sim_px4_kopru", "af_yok_boyle_bir_komut_yb"}}, false);
	QSignalSpy events(&helpers, &SimHelpers::event);
	helpers.setSimMode(true);

	QVERIFY(!helpers.start("sim_px4_kopru"));
	QVERIFY(texts(events).last().startsWith("sim_px4_kopru başlatılamadı: komut bulunamadı (af_yok_boyle_bir_komut_yb)"));
	QVERIFY(texts(events).last().contains("tez/sim/kur.sh"));
	QCOMPARE(events.last().at(1).toInt(), 3);

	// kur.sh's ~/.local/bin, also when it is not on PATH (an interface opened from the menu)
	const QByteArray oldHome = qgetenv("HOME");
	auto restore = qScopeGuard([oldHome] { qputenv("HOME", oldHome); });
	qputenv("HOME", home.path().toUtf8());
	QDir().mkpath(home.path() + "/.local/bin");
	writeFile(home.path() + "/.local/bin/af_yok_boyle_bir_komut_yb", "#!/bin/sh\n", true);
	QCOMPARE(SimHelpers::resolve("af_yok_boyle_bir_komut_yb"), home.path() + "/.local/bin/af_yok_boyle_bir_komut_yb");
	QCOMPARE(SimHelpers::resolve("sh"), QStandardPaths::findExecutable("sh")); // PATH first
	QCOMPARE(SimHelpers::resolve(""), QString());
	// kur.sh not run since sim_ozet was named: the old link does its work; once it is there, the new one
	const QByteArray oldPath = qgetenv("PATH");
	auto restorePath = qScopeGuard([oldPath] { qputenv("PATH", oldPath); });
	qputenv("PATH", "/usr/bin:/bin"); // not this computer's own short commands
	QCOMPARE(SimHelpers::resolve("sim_ozet"), QString());
	writeFile(home.path() + "/.local/bin/ozet", "#!/bin/sh\n", true);
	QCOMPARE(SimHelpers::resolve("sim_ozet"), home.path() + "/.local/bin/ozet");
	writeFile(home.path() + "/.local/bin/sim_ozet", "#!/bin/sh\n", true);
	QCOMPARE(SimHelpers::resolve("sim_ozet"), home.path() + "/.local/bin/sim_ozet");
}

void TestSimHelpers::aHelperThatLeavesAtOnceSaysWhy()
{
	QTemporaryDir dir, logs, proc;
	writeFile(dir.path() + "/hata", "#!/usr/bin/env bash\necho basliyor\necho 'HATA: UDP 14030 kullanımda'\necho\nexit 1\n", true);
	Launcher launcher(logs.path());
	ProcessFinder finder(proc.path(), "deneme_yb_t", 0);
	SimHelpers helpers(&launcher, &finder, {{"sim_konum_paylas", dir.path() + "/hata"}}, false);
	QSignalSpy events(&helpers, &SimHelpers::event);
	helpers.setSimMode(true);

	QVERIFY(helpers.start("sim_konum_paylas"));
	QTRY_VERIFY_WITH_TIMEOUT(texts(events).last().startsWith("sim_konum_paylas başlatılamadı: HATA: UDP 14030 kullanımda (günlük "), 4000);
	QCOMPARE(events.last().at(1).toInt(), 3);
	QVERIFY(helpers.running().isEmpty());
	QCOMPARE(SimHelpers::lastLine(launcher.lastLog()), QString("HATA: UDP 14030 kullanımda"));
	QCOMPARE(SimHelpers::lastLine(dir.path() + "/yok"), QString());
}

void TestSimHelpers::theSimClosingStopsTheStartedOnes()
{
	QTemporaryDir dir, logs, proc;
	Launcher launcher(logs.path());
	ProcessFinder finder(proc.path(), "deneme_yb_t", 0);
	const QString bridge = waitingHelper(dir.path(), "kopru"), position = waitingHelper(dir.path(), "konum");
	SimHelpers helpers(&launcher, &finder, {{"sim_px4_kopru", bridge}, {"sim_kutu_paylas", "af_yok_boyle_bir_komut_yb"},
		{"sim_konum_paylas", position}}, false);
	QSignalSpy events(&helpers, &SimHelpers::event);
	helpers.setSimMode(true);

	helpers.startAll();
	const qint64 a = helpers.ownPid("sim_px4_kopru"), b = helpers.ownPid("sim_konum_paylas");
	auto cleanup = qScopeGuard([a, b] { for (qint64 pid : {a, b}) { if (pid > 0) { ::kill(pid_t(pid), SIGKILL); } } });
	QCOMPARE(helpers.running(), QStringList({"sim_px4_kopru", "sim_konum_paylas"}));
	QTest::qWait(500); // their traps are set

	QVERIFY(!helpers.watchSim(true, true));
	QVERIFY(!helpers.watchSim(true, false)); // PX4 missed: OrphanWatch's wait first
	QTest::qWait(int(OrphanWatch::OWN_WAIT_MS) + 100);
	QVERIFY(helpers.watchSim(true, false));
	QVERIFY(texts(events).last().startsWith("Sim kapandı: sim yardımcılarına Ctrl+C (SIGINT): sim_px4_kopru, sim_konum_paylas"));
	QTRY_VERIFY_WITH_TIMEOUT(helpers.running().isEmpty(), 5000);
	QVERIFY(QFile::exists(bridge + ".stopped") && QFile::exists(position + ".stopped"));
}

void TestSimHelpers::aMissedScanStopsNothing()
{
	// one scan of the process finder without PX4 (a flicker) while the sim runs stops no helper; as
	// OrphanWatch does with Gazebo, PX4 must have been missing OrphanWatch::OWN_WAIT_MS (5 s) before the sim is "closed"
	QTemporaryDir dir, logs, proc;
	Launcher launcher(logs.path());
	ProcessFinder finder(proc.path(), "deneme_sr_t", 0);
	const QString bridge = waitingHelper(dir.path(), "kopru");
	SimHelpers helpers(&launcher, &finder, {{"sim_px4_kopru", bridge}}, false);
	helpers.setSimMode(true);

	QVERIFY(helpers.start("sim_px4_kopru"));
	const qint64 pid = helpers.ownPid("sim_px4_kopru");
	auto cleanup = qScopeGuard([pid] { if (pid > 0) { ::kill(pid_t(pid), SIGKILL); } });
	QTest::qWait(500); // its trap is set

	QVERIFY(!helpers.watchSim(true, true));
	QVERIFY(!helpers.watchSim(true, false)); // one scan without PX4
	QVERIFY(!helpers.watchSim(true, true));  // there again
	QTest::qWait(300);
	QCOMPARE(helpers.running(), QStringList({"sim_px4_kopru"}));
	QVERIFY(!QFile::exists(bridge + ".stopped"));

	// gone for good: stopped once PX4 has been missing 5 s, also when OrphanWatch has forgotten "ours" meanwhile (its
	// Gazebo went too)
	QVERIFY(!helpers.watchSim(true, false));
	QTest::qWait(2500);
	QVERIFY(!helpers.watchSim(true, false));
	QTest::qWait(2800);
	QVERIFY(helpers.watchSim(false, false));
	QVERIFY(!helpers.watchSim(false, false)); // once
	QTRY_VERIFY_WITH_TIMEOUT(helpers.running().isEmpty(), 5000);
	QVERIFY(QFile::exists(bridge + ".stopped"));
}

void TestSimHelpers::theSimOpenedAgainAtOnceGetsItsOwnHelpers_data()
{
	QTest::addColumn<bool>("signalled");
	QTest::newRow("before the closed sim's Ctrl+C") << false;
	QTest::newRow("just after it, while they stop") << true;
}

void TestSimHelpers::theSimOpenedAgainAtOnceGetsItsOwnHelpers()
{
	// "Simi aç" seconds after the sim closed: the old sim's helpers still run, but stop on their own or by the
	// interface's Ctrl+C before the new PX4 comes. They are stopped and new ones started, which the old sim's end leaves alone
	QFETCH(bool, signalled);
	QTemporaryDir dir, logs, proc;
	Launcher launcher(logs.path());
	ProcessFinder finder(proc.path(), "deneme_yb_t", 0);
	const QString bridge = recordingHelper(dir.path(), "kopru"), position = recordingHelper(dir.path(), "konum");
	SimHelpers helpers(&launcher, &finder, {{"sim_px4_kopru", bridge}, {"sim_kutu_paylas", "af_yok_boyle_bir_komut_yb"},
		{"sim_konum_paylas", position}}, false);
	QSignalSpy events(&helpers, &SimHelpers::event);
	helpers.setSimMode(true);

	helpers.startAll();
	const qint64 first = helpers.ownPid("sim_px4_kopru"), firstPosition = helpers.ownPid("sim_konum_paylas");
	auto cleanup = qScopeGuard([&] {
		for (qint64 pid : {first, firstPosition, helpers.ownPid("sim_px4_kopru"), helpers.ownPid("sim_konum_paylas")}) {
			if (pid > 0) { ::kill(pid_t(pid), SIGKILL); }
		}
	});
	QTest::qWait(500); // their traps are set
	QVERIFY(!helpers.watchSim(true, true));
	QVERIFY(!helpers.watchSim(true, false)); // the sim closed

	if (signalled) {
		QTest::qWait(int(OrphanWatch::OWN_WAIT_MS) + 100);
		QVERIFY(helpers.watchSim(true, false));
	}

	helpers.startAll(); // opened again: the old ones still run
	QVERIFY(!anyContains(texts(events), "zaten çalışıyor"));
	QTRY_COMPARE_WITH_TIMEOUT(lines(position + ".args"), QStringList({"--seed 1", "--seed 1"}), 5000);
	QTRY_VERIFY_WITH_TIMEOUT(helpers.ownPid("sim_px4_kopru") > 0 && helpers.ownPid("sim_px4_kopru") != first, 5000);
	const qint64 second = helpers.ownPid("sim_px4_kopru");
	QCOMPARE(helpers.running(), QStringList({"sim_px4_kopru", "sim_konum_paylas"}));

	QVERIFY(!helpers.watchSim(true, false)); // the new PX4 is not there yet, longer than the old one's wait
	QTest::qWait(int(OrphanWatch::OWN_WAIT_MS) + 100);
	QVERIFY(!helpers.watchSim(true, false));
	QCOMPARE(helpers.ownPid("sim_px4_kopru"), second);
	QVERIFY(!helpers.watchSim(true, true)); // it came
	QCOMPARE(helpers.ownPid("sim_px4_kopru"), second);
}

void TestSimHelpers::thePositionErrorsOptions()
{
	// Gerçekçi = sim_konum_paylas's own error with a fixed seed, Hatasız = no error; the others get nothing
	QCOMPARE(SimHelpers::argumentsOf("sim_konum_paylas", "gercekci"), QStringList({"--seed", "1"}));
	QCOMPARE(SimHelpers::argumentsOf("sim_konum_paylas", "hatasiz"), QStringList({"--hata", "0"}));
	QCOMPARE(SimHelpers::argumentsOf("sim_kutu_paylas", "hatasiz"), QStringList());
	QCOMPARE(SimHelpers::argumentsOf("sim_px4_kopru", "gercekci"), QStringList());
	QCOMPARE(SimHelpers::positionErrorName("gercekci"), QString("Gerçekçi (~3 m)"));
	QCOMPARE(SimHelpers::positionErrorName("hatasiz"), QString("Hatasız"));

	QTemporaryDir logs, proc;
	Launcher launcher(logs.path());
	ProcessFinder finder(proc.path(), "deneme_ar1_t", 0);
	SimHelpers helpers(&launcher, &finder, {}, true);
	QCOMPARE(helpers.positionError(), QString("gercekci")); // every opening: not saved
	helpers.setPositionError("baska");
	QCOMPARE(helpers.positionError(), QString("gercekci"));
}

void TestSimHelpers::aNewChoiceRestartsTheRunningOne()
{
	QTemporaryDir dir, logs, proc;
	Launcher launcher(logs.path());
	ProcessFinder finder(proc.path(), "deneme_ar1_t", 0);
	const QString position = recordingHelper(dir.path(), "konum");
	SimHelpers helpers(&launcher, &finder, {{"sim_konum_paylas", position}}, true); // off screen: stand-ins only
	QSignalSpy events(&helpers, &SimHelpers::event);
	helpers.setSimMode(true);

	QVERIFY(helpers.start("sim_konum_paylas")); // as "Simi aç" starts it: Gerçekçi
	const qint64 first = helpers.ownPid("sim_konum_paylas");
	QVERIFY(first > 0);
	QTRY_COMPARE_WITH_TIMEOUT(lines(position + ".args"), QStringList({"--seed 1"}), 3000);
	QVERIFY(anyContains(texts(events), "sim_konum_paylas başlatılıyor: --seed 1 (günlük "));

	helpers.setPositionError("hatasiz");
	QCOMPARE(helpers.positionError(), QString("hatasiz"));
	QVERIFY(anyContains(texts(events), "Konum hatası: Hatasız (sim_konum_paylas --hata 0): çalışan sim_konum_paylas durdurulup"));
	QVERIFY(anyContains(texts(events), "Durdur: sim_konum_paylas (Ctrl+C"));
	QTRY_COMPARE_WITH_TIMEOUT(lines(position + ".args"), QStringList({"--seed 1", "--hata 0"}), 5000);
	const qint64 second = helpers.ownPid("sim_konum_paylas");
	auto cleanup = qScopeGuard([&helpers] {
		const qint64 pid = helpers.ownPid("sim_konum_paylas");

		if (pid > 0) { ::kill(pid_t(pid), SIGKILL); }
	});
	QVERIFY(second > 0 && second != first);
	QVERIFY(anyContains(texts(events), "sim_konum_paylas başlatılıyor: --hata 0 (günlük "));
	QCOMPARE(helpers.running(), QStringList({"sim_konum_paylas"}));

	helpers.setPositionError("hatasiz"); // the same: nothing
	QTest::qWait(700);
	QCOMPARE(helpers.ownPid("sim_konum_paylas"), second);
	QCOMPARE(lines(position + ".args").size(), 2);
}

void TestSimHelpers::aChoiceWhileItDoesNotRunWaitsForTheNextStart()
{
	QTemporaryDir dir, logs, proc;
	Launcher launcher(logs.path());
	ProcessFinder finder(proc.path(), "deneme_ar1_t", 0);
	const QString position = recordingHelper(dir.path(), "konum");
	SimHelpers helpers(&launcher, &finder, {{"sim_konum_paylas", position}}, true); // off screen: stand-ins only
	QSignalSpy events(&helpers, &SimHelpers::event);
	helpers.setSimMode(true);

	helpers.setPositionError("hatasiz");
	QVERIFY(texts(events).last().endsWith("sim_konum_paylas çalışmıyor: bir sonraki başlatmada geçerli"));
	QTest::qWait(700);
	QVERIFY(helpers.running().isEmpty());
	QVERIFY(!QFile::exists(position + ".args"));

	QVERIFY(helpers.start("sim_konum_paylas")); // the card's Başlat
	const qint64 pid = helpers.ownPid("sim_konum_paylas");
	auto cleanup = qScopeGuard([pid] { if (pid > 0) { ::kill(pid_t(pid), SIGKILL); } });
	QTRY_COMPARE_WITH_TIMEOUT(lines(position + ".args"), QStringList({"--hata 0"}), 3000);

	// stopped by Durdur, then the sim closing: a choice made between them starts nothing
	QVERIFY(helpers.stop("sim_konum_paylas") > 0);
	QTRY_VERIFY_WITH_TIMEOUT(helpers.running().isEmpty(), 5000);
	helpers.setPositionError("gercekci");
	QTest::qWait(700);
	QVERIFY(helpers.running().isEmpty());
	QCOMPARE(lines(position + ".args").size(), 1);

	helpers.setSimMode(false); // real flight: a choice never starts it
	helpers.setPositionError("hatasiz");
	QTest::qWait(700);
	QVERIFY(helpers.running().isEmpty());
}

void TestSimHelpers::oneThatDoesNotStopIsNotStartedTwice()
{
	// a helper that does not leave on Ctrl+C within RESTART_MS: no second one (it holds UDP 14030), the reason in Olaylar
	QTemporaryDir dir, logs, proc;
	Launcher launcher(logs.path());
	ProcessFinder finder(proc.path(), "deneme_ar1_t", 0);
	const QString position = recordingHelper(dir.path(), "konum", true);
	SimHelpers helpers(&launcher, &finder, {{"sim_konum_paylas", position}}, true); // off screen: stand-ins only
	QSignalSpy events(&helpers, &SimHelpers::event);
	helpers.setSimMode(true);

	QVERIFY(helpers.start("sim_konum_paylas"));
	const qint64 pid = helpers.ownPid("sim_konum_paylas");
	auto cleanup = qScopeGuard([pid] { if (pid > 0) { ::kill(pid_t(pid), SIGKILL); } });
	QTRY_COMPARE_WITH_TIMEOUT(lines(position + ".args"), QStringList({"--seed 1"}), 3000);

	helpers.setPositionError("hatasiz");
	QTRY_VERIFY_WITH_TIMEOUT(texts(events).last().startsWith("sim_konum_paylas 5 sn'de durmadı: yeniden başlatılmadı"),
				 int(SimHelpers::RESTART_MS) + 2000);
	QCOMPARE(events.last().at(1).toInt(), 2);
	QCOMPARE(helpers.ownPid("sim_konum_paylas"), pid);
	QCOMPARE(lines(position + ".args").size(), 1);
}

namespace
{
// what sim_konum_paylas tells twice a second (its settings only)
QVariantMap told(const QVariant &error, const QVariant &seed, const QString &status = QStringLiteral("running"))
{
	return {{"slot", "konum_kaynagi"}, {"status", status}, {"ayarlar", QVariantMap{{"hata", error}, {"tohum", seed}}}};
}
}

void TestSimHelpers::theRunningOnesErrorIsShown()
{
	// kon, 04.12: one that runs from elsewhere; the properties by name, so that the test also builds on the
	// code before them
	QTemporaryDir logs, proc;
	Launcher launcher(logs.path());
	ProcessFinder finder(AF_TEST_DATA "/proc_konum", "af_sinama", 0);
	SimHelpers helpers(&launcher, &finder, {}, true);
	helpers.setSimMode(true);
	const auto shown = [&] { return helpers.property("positionErrorShown").toString(); };
	const auto note = [&] { return helpers.property("positionErrorNote").toString(); };

	QCOMPARE(shown(), QString("gercekci")); // none runs: the choice
	finder.scanNow();
	QCOMPARE(helpers.running(), QStringList({"sim_konum_paylas"}));
	QVERIFY(helpers.property("positionErrorShown").isValid());
	const auto tell = [&](const QVariantMap & message) { helpers.setProperty("positionPublished", message); };
	QCOMPARE(shown(), QString()); // it has told nothing: not made up
	QVERIFY2(note().contains("bekleniyor"), qPrintable(note())); // just seen: its first message may be on its way
	QTest::qWait(3000);
	tell(QVariantMap());
	QVERIFY(note().contains("bekleniyor"));
	QTest::qWait(2300); // 5 s: it tells nothing
	tell(QVariantMap());
	QCOMPARE(shown(), QString());
	QVERIFY(note().contains("bilinmiyor"));
	tell(told(0.0, QVariant()));
	QCOMPARE(shown(), QString("hatasiz"));
	QCOMPARE(note(), QString());
	tell(told(0.0, QVariant(), "no_data")); // it waits for PX4: its settings are the same
	QCOMPARE(shown(), QString("hatasiz"));
	tell(told(3.0, 1));
	QCOMPARE(shown(), QString("gercekci"));
	QCOMPARE(note(), QString());
	tell(told(3.0, QVariant())); // a terminal's default
	QCOMPARE(shown(), QString("gercekci"));
	QVERIFY(note().contains("tekrar numarası yok"));
	tell(told(3.0, 7));
	QVERIFY(note().contains("tekrar numarası 7"));
	tell(told(1.5, 1));
	QCOMPARE(shown(), QString());
	QVERIFY(note().contains("~1,5 m"));

	for (const QVariantMap &nothing : {QVariantMap(), told(0.0, QVariant(), "off"), told(QVariant(), 1), told("x", 1)}) {
		tell(nothing);
		QCOMPARE(shown(), QString());
		QVERIFY(note().contains("bilinmiyor"));
	}
}

void TestSimHelpers::theShownErrorOfAnotherOneRestartsIt()
{
	// kon, 04.12: the choice is Gerçekçi and the running one tells --hata 0: Gerçekçi's button starts it again
	QTemporaryDir dir, logs, proc;
	Launcher launcher(logs.path());
	ProcessFinder finder(proc.path(), "deneme_kon_t", 0);
	const QString position = recordingHelper(dir.path(), "konum");
	SimHelpers helpers(&launcher, &finder, {{"sim_konum_paylas", position}}, true); // off screen: stand-ins only
	helpers.setSimMode(true);
	auto cleanup = qScopeGuard([&helpers] {
		const qint64 pid = helpers.ownPid("sim_konum_paylas");

		if (pid > 0) { ::kill(pid_t(pid), SIGKILL); }
	});
	const auto tell = [&](const QVariantMap & message) { helpers.setProperty("positionPublished", message); };

	tell(told(0.0, QVariant())); // an earlier one's last message, still new
	QVERIFY(helpers.start("sim_konum_paylas"));
	QTRY_COMPARE_WITH_TIMEOUT(lines(position + ".args"), QStringList({"--seed 1"}), 3000);
	tell(told(0.0, QVariant()));
	QCOMPARE(helpers.property("positionErrorShown").toString(), QString("gercekci")); // what it was started with
	QTest::qWait(2300); // its own messages come now
	tell(told(0.0, QVariant()));
	QCOMPARE(helpers.property("positionErrorShown").toString(), QString("hatasiz"));

	helpers.setPositionError("gercekci");
	QCOMPARE(helpers.property("positionErrorShown").toString(), QString("gercekci")); // on its way
	helpers.setPositionError("gercekci"); // pressed again meanwhile: nothing more
	QTRY_COMPARE_WITH_TIMEOUT(lines(position + ".args"), QStringList({"--seed 1", "--seed 1"}), 5000);
	QTest::qWait(700);
	QCOMPARE(lines(position + ".args").size(), 2);
}

void TestSimHelpers::theHelpersAreToldToStopWhenTheirPx4IsGone()
{
	// closed before its sim, or within OWN_WAIT_MS after it, the interface left its helpers running
	// (and a bridge left behind joined later PX4s). Each helper it starts now stops by itself once its PX4 is gone
	// SELF_STOP_MS: told by the variable, not the option, as a helper of an older Autopilot ignores a variable it does
	// not know but stops at its start on an option it does not know (argparse). Longer than the interface's own wait,
	// so while the interface is open its Ctrl+C comes first, as before.
	for (const QString &kind : SimHelpers::KINDS) {
		QCOMPARE(SimHelpers::environmentOf(kind), (QStringList{"AUTO_FOLLOW_PX4_YOKSA_DUR=10", "SIM_PX4_GIDINCE_DUR=10"}));
	}
	QVERIFY(SimHelpers::environmentOf("sim_kayit").isEmpty());
	QVERIFY(SimHelpers::SELF_STOP_MS >= 2 * OrphanWatch::OWN_WAIT_MS);

	QTemporaryDir dir, logs, proc;
	Launcher launcher(logs.path());
	ProcessFinder finder(proc.path(), "deneme_dur_t", 0);
	const QString bridge = environmentHelper(dir.path(), "kopru");
	SimHelpers helpers(&launcher, &finder, {{"sim_px4_kopru", bridge}}, true); // off screen: stand-ins only
	QSignalSpy events(&helpers, &SimHelpers::event);
	helpers.setSimMode(true);

	QVERIFY(helpers.start("sim_px4_kopru"));
	const qint64 pid = helpers.ownPid("sim_px4_kopru");
	auto cleanup = qScopeGuard([pid] { if (pid > 0) { ::kill(pid_t(pid), SIGKILL); } });
	QVERIFY(pid > 0);
	QTRY_COMPARE_WITH_TIMEOUT(lines(bridge + ".env"), QStringList{"10 10"}, 3000);
	QVERIFY(texts(events).last().startsWith("sim_px4_kopru başlatılıyor (günlük "));
	QVERIFY(texts(events).last().contains("PX4 gidince 10 sn sonra kendisi durur (AUTO_FOLLOW_PX4_YOKSA_DUR=10)"));
	QVERIFY(!qEnvironmentVariableIsSet("AUTO_FOLLOW_PX4_YOKSA_DUR")); // only the helper's: not the sim's terminal, nor QGC
}

QTEST_GUILESS_MAIN(TestSimHelpers)
#include "test_sim_helpers.moc"
