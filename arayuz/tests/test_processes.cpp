// Task group 2: the process finder on a fake /proc tree (PX4's instance and folder, Gazebo, our sim commands, the
// Vision chain and its recipe, the follow mode's sender, QGC; only the interface's own GZ_PARTITION counts) and the
// launcher (a new session, output into its log file).
#include "launcher.h"
#include "process_finder.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSet>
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
		const QString &cwd = QString(), int parent = 1)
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

	// /proc/<pid>/stat: "pid (comm) state ppid ..."; a comm may hold spaces and parentheses
	writeFile(dir + "/stat", QStringLiteral("%1 (%2) S %3 %1 %1 0 -1 4194560").arg(pid).arg(argv.value(0).section('/', -1).left(15))
		  .arg(parent).toUtf8() + "\n");
}
}

class TestProcesses : public QObject
{
	Q_OBJECT

private slots:
	void findsOnlyOurPartition();
	void oldLogsAreDeletedOnlyTheInterfacesOwn();
	void startedAndStoppedEvents();
	void findsThePx4Bridge();
	void aPlaybackIsToldFromALiveChain();
	void theChainsOptionsAreTheOnesItHas();
	void aRecorderAndItsChildAreOneProcess();
	void aFileOpenInAnotherProgramIsNotItsScript();
	void everyWayToStartAScriptIsFound();
	void onlyTheScriptThatRunsGetsTheSignal();
	void systemIdFromTheParameterFile();
	void aParameterFileBeingWrittenKeepsTheSystemId();
	void launcherStartsInANewSession();
	void launcherSaysWhenTheProgramIsMissing();
	void launcherFindsTheCommandOfTheFoldersOwnVenv();
};

void TestProcesses::findsOnlyOurPartition()
{
	QTemporaryDir root;
	const QString r = root.path();
	addProcess(r, 100, {"/home/u/Autopilot/build/px4_sitl_default/bin/px4", "-i", "3"}, "deneme_ar", "px4",
		   "/home/u/Autopilot/build/px4_sitl_default/rootfs");
	addProcess(r, 101, {"bin/px4"}, "baska", "px4", "/home/u/Autopilot-m15-deneme/build/px4_sitl_default/rootfs");
	addProcess(r, 102, {"ruby", "/usr/bin/gz", "sim", "--verbose=1", "-r", "-s", "/x/duz_alan.sdf"}, "deneme_ar");
	addProcess(r, 103, {"ruby", "/usr/bin/gz", "sim", "-g"}, "deneme_ar");
	addProcess(r, 104, {"python3", "/home/u/Autopilot/tez/sim/yon_paylas.py"}, "deneme_ar");
	addProcess(r, 105, {"/usr/bin/python3", "-m", "vision.zincir", "coco_onnx", "--kayit", "/k/d"}, "deneme_ar");
	addProcess(r, 106, {"/tmp/.mount_QGrounAb12/QGroundControl"}, "", "QGroundControl");
	addProcess(r, 107, {"python3", "/home/u/Autopilot-m15-deneme/af_los_gonder.py"}, "");  // the default partition
	addProcess(r, 108, {}, "deneme_ar");                                                   // a kernel thread
	addProcess(r, 109, {"/home/u/Autopilot/build/px4_sitl_default/bin/px4-commander", "--instance", "3", "takeoff"},
		   "deneme_ar");
	addProcess(r, 110, {"/bin/bash", "/home/u/.local/bin/sim_kayit", "deneme_a"}, "deneme_ar");
	QDir().mkpath(r + "/self");

	const QList<FoundProcess> found = ProcessFinder::scan(r, "deneme_ar", 1);
	QStringList kinds;

	for (const auto &p : found) { kinds << p.kind; }

	QCOMPARE(kinds, QStringList({"px4", "gz_server", "gz_gui", "sim_yon_paylas", "vision_zinciri", "qgc", "sim_kayit"}));
	QCOMPARE(found[0].instance, 3);
	QCOMPARE(found[0].detail, QString("/home/u/Autopilot"));
	QCOMPARE(found[4].detail, QString("coco_onnx"));
	QCOMPARE(found[4].label(), QString("vision_zinciri coco_onnx"));

	for (const auto &shown : QVector<QPair<QString, QString>> { // without the folders: a playback's trial, a preset's file
			{"/home/u/auto-follow-kayitlar/denemeler/2026-12-01_03-30-00_bir", "2026-12-01_03-30-00_bir"},
			{"/home/u/denemeler/2026-12-01_03-30-00_bir/", "2026-12-01_03-30-00_bir"},
			{"/home/u/denemeler/2026-12-01_03-30-00_bir/tarif.yaml", "2026-12-01_03-30-00_bir"},
			{"/home/u/auto-follow-kayitlar/tarifler/benim.yaml", "benim"}, {"", ""}}) {
		FoundProcess chain;
		chain.kind = "vision_zinciri";
		chain.detail = shown.first;
		QCOMPARE(chain.label(), QString("vision_zinciri " + shown.second).trimmed());
	}
	QCOMPARE(found[6].detail, QString("deneme_a"));

	// the default partition sees the other PX4 (its folder from the working folder) and the follow mode's sender,
	// and QGC
	ProcessFinder other(r, "", 0);
	other.scanNow();
	QVERIFY(!other.px4Running()); // 101 is in "baska"
	QVERIFY(other.isRunning("af_los_sender"));
	QVERIFY(other.qgcRunning());
	QCOMPARE(other.directionSenders(), 1);

	ProcessFinder ours(r, "deneme_ar", 0);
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

// the interface starts the PX4 bridge itself (and does not start a second one): the finder knows it, by its script
// (python3 .../px4_kopru.py) and by its short command (the bash wrapper before it execs python)
// vision_zinciri <trial folder> plays it, <preset> is fed live; each chain by its own folder and arguments
void TestProcesses::aPlaybackIsToldFromALiveChain()
{
	QTemporaryDir root, work;
	const QString r = root.path(), w = work.path(), command = "/v/.venv/bin/vision_zinciri";
	QVERIFY(QDir(w).mkpath("denemeler/2026-12-14_deneme") && QDir(w).mkpath("kayit_yeri"));
	addProcess(r, 100, {"python3", command, "denemeler/2026-12-14_deneme"}, "p", "python3", w); // relative to its folder
	addProcess(r, 101, {"python3", command, "denemeler/2026-12-14_deneme"}, "p", "python3", w + "/kayit_yeri"); // not there
	addProcess(r, 102, {"python3", command, "--kayit", w + "/kayit_yeri", "v01_onnx"}, "p", "python3", w);
	addProcess(r, 103, {"python3", command, "--taban", "v01_onnx", w + "/denemeler/2026-12-14_deneme", "--duraklat"}, "p", "python3", "/");
	addProcess(r, 104, {"python3", command, "--etkin", "--profil=sim", "--kay", "x", "coco_onnx"}, "p", "python3", w);
	addProcess(r, 105, {"python3", command, "denemeler/2026-12-14_deneme"}, "p", "python3");    // its folder is not known
	addProcess(r, 106, {"python3", command}, "p", "python3", w);
	QStringList found;

	for (const auto &p : ProcessFinder::scan(r, "p", 1)) { found << p.label().section(' ', 1) + (p.replay ? " kayıttan" : " canlı"); }

	QCOMPARE(found, QStringList({"2026-12-14_deneme kayıttan", "2026-12-14_deneme canlı", "v01_onnx canlı", "2026-12-14_deneme kayıttan",
				     "coco_onnx canlı", "2026-12-14_deneme canlı", " canlı"}));

	ProcessFinder finder(r, "p");
	finder.scanNow();
	QCOMPARE(finder.chains(true), QStringList({"2026-12-14_deneme", "2026-12-14_deneme"}));
	QCOMPARE(finder.chains(false).size(), 5);
}

// the options of the chain's command line that take a value, as src/vision/zincir/ana.py declares them: a new one there
// must come here too
void TestProcesses::theChainsOptionsAreTheOnesItHas()
{
	QFile file(QStringLiteral(AF_TEST_DATA) + "/../../../src/vision/zincir/ana.py");
	QVERIFY(file.open(QIODevice::ReadOnly));
	const QString text = QString::fromUtf8(file.readAll()).section("def _ayristirici()", 1, 1).section("return ayristirici", 0, 0);
	const QSet<QString> flags{"--etkin", "--duraklat"};
	QSet<QString> options;
	auto all = QRegularExpression("\"(--[a-z]+)\"").globalMatch(text);

	while (all.hasNext()) { options << all.next().captured(1); }

	QVERIFY(options.contains(flags));
	const QStringList &known = ProcessFinder::chainValueOptions();
	QCOMPARE(options - flags, QSet<QString>(known.begin(), known.end()));
}

void TestProcesses::findsThePx4Bridge()
{
	QTemporaryDir root;
	const QString r = root.path();
	addProcess(r, 100, {"python3", "/home/u/Autopilot/tez/sim/px4_kopru.py", "--px4", "0"}, "deneme_yb");
	addProcess(r, 101, {"/bin/bash", "/home/u/.local/bin/sim_px4_kopru"}, "deneme_yb");
	addProcess(r, 102, {"python3", "/home/u/Autopilot/tez/sim/px4_kopru.py"}, "baska");
	addProcess(r, 103, {"python3", "/home/u/Autopilot/tez/sim/kutu_paylas.py"}, "deneme_yb");
	addProcess(r, 104, {"python3", "/home/u/Autopilot/tez/sim/konum_paylas.py", "--hata", "0"}, "deneme_yb");

	const QList<FoundProcess> found = ProcessFinder::scan(r, "deneme_yb", 1);
	QStringList kinds;

	for (const auto &p : found) { kinds << p.kind + ":" + p.label(); }

	QCOMPARE(kinds, QStringList({"sim_px4_kopru:sim_px4_kopru", "sim_px4_kopru:sim_px4_kopru", "sim_kutu_paylas:sim_kutu_paylas",
				     "sim_konum_paylas:sim_konum_paylas"}));
}

// The program of a process counts, never the files it works on: a script open in an editor is not a running sim
void TestProcesses::aFileOpenInAnotherProgramIsNotItsScript()
{
	const QList<QStringList> others = {
		{"nano", "kayit.py"}, {"vim", "/a/tez/sim/px4_kopru.py"}, {"less", "af_los_gonder.py"}, {"nano", "/b/.venv/bin/vision_zinciri"},
		{"/usr/bin/gedit", "/home/u/.local/bin/sim_kayit"}, {"tail", "-f", "konum_paylas.py"}, {"grep", "-m", "vision.zincir", "x.txt"},
		{"python3", "-m", "py_compile", "kayit.py"}, {"python3", "analiz.py", "kayit.py"},
		{"python3", "-c", "import time", "kayit.py"}, {"bash", "-c", "nano kayit.py"}, {"bash", "-c", "x", "sim_kayit"},
		{"python3"}, {"bash", "-i"}, {"python3", "-m"}, {"python3", "-W"},
		{"timeout", "60", "python3", "-m", "vision.zincir"} // the wrapper; the python it runs is a process of its own
	};

	for (const QStringList &argv : others) {
		FoundProcess p;
		QVERIFY2(!ProcessFinder::classify(argv, argv[0].section('/', -1).left(15), "/a", p), qPrintable(argv.join(' ') + " -> " + p.kind));
	}
}

// the same programs as they are really started: Autopilot's short commands (a bash wrapper that execs python3 or the
// analysis environment's python), an environment's own command, python's and bash's options, a path as it was typed
void TestProcesses::everyWayToStartAScriptIsFound()
{
	const QList<QPair<QStringList, QString>> ours = {
		{{"python3", "/a/tez/sim/kayit.py", "deneme"}, "sim_kayit:deneme"},
		{{"/home/u/.venv-tez/bin/python", "-u", "/a/tez/sim/kayit.py", "deneme"}, "sim_kayit:deneme"},
		{{"python3.12", "-W", "ignore", "-Xdev", "-Bu", "kayit.py", "--sure", "20"}, "sim_kayit:20"},
		{{"bash", "/home/u/.local/bin/sim_kayit", "deneme"}, "sim_kayit:deneme"},
		{{"/bin/bash", "-x", "sim_kayit"}, "sim_kayit:"},
		{{"/home/u/.local/bin/sim_kayit", "deneme"}, "sim_kayit:deneme"},
		{{"/usr/bin/python3", "-B", "/a/tez/sim/px4_kopru.py", "--px4", "0"}, "sim_px4_kopru:"},
		{{"python3", "af_los_gonder.py"}, "af_los_sender:"},
		{{"/b/.venv/bin/python3", "/b/.venv/bin/vision_zinciri", "coco_onnx"}, "vision_zinciri:coco_onnx"},
		{{"/b/.venv/bin/python", "-m", "vision.zincir", "--kayit", "/k"}, "vision_zinciri:"},
		{{"python3", "-um", "vision.zincir", "kusursuz"}, "vision_zinciri:kusursuz"},
		{{"python3", "-mvision.zincir", "kusursuz"}, "vision_zinciri:kusursuz"},
		{{"vision_zinciri", "kusursuz"}, "vision_zinciri:kusursuz"}
	};

	for (const auto &o : ours) {
		FoundProcess p;
		QVERIFY2(ProcessFinder::classify(o.first, o.first[0].section('/', -1).left(15), "/a", p), qPrintable(o.first.join(' ')));
		QCOMPARE(p.kind + ":" + p.detail, o.second);
	}
}

// the real /proc: the recording gets Ctrl+C, the editor that has its file open does not
void TestProcesses::onlyTheScriptThatRunsGetsTheSignal()
{
	QTemporaryDir folder;
	const QString script = folder.filePath("kayit.py"), wrapper = folder.filePath("sim_kayit");
	writeFile(script, "import time\ntime.sleep(30)\n");
	writeFile(wrapper, "#!/usr/bin/env bash\nexec python3 \"" + script.toUtf8() + "\" \"$@\"\n");
	QVERIFY(QFile::setPermissions(wrapper, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
	const QString partition = QStringLiteral("af_surec_%1").arg(QCoreApplication::applicationPid());
	QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
	environment.insert("GZ_PARTITION", partition);
	QProcess editor, recording, timed;

	for (QProcess *p : {&editor, &recording, &timed}) { p->setProcessEnvironment(environment); }

	const auto stopAll = qScopeGuard([&] {
		for (QProcess *p : {&editor, &recording, &timed}) { p->kill(); p->waitForFinished(5000); }
	});
	editor.start("bash", {"-c", "exec -a nano python3 '" + script + "'"});   // "nano\0.../kayit.py" in /proc
	QVERIFY(editor.waitForStarted());
	ProcessFinder finder("/proc", partition, 0);
	const auto runs = [](qint64 pid, const QByteArray &name) { // what /proc says the process is by now
		QFile f(QStringLiteral("/proc/%1/cmdline").arg(pid));
		return f.open(QIODevice::ReadOnly) && f.readAll().startsWith(name + '\0');
	};
	QTRY_VERIFY_WITH_TIMEOUT(runs(editor.processId(), "nano"), 10000); // bash has become "nano"
	finder.scanNow();
	QCOMPARE(finder.kinds(), QStringList());

	recording.start(wrapper, {"deneme"});
	timed.start("timeout", {"30", "python3", "-u", script, "sureli"});
	QVERIFY(recording.waitForStarted() && timed.waitForStarted());
	QTRY_VERIFY_WITH_TIMEOUT((finder.scanNow(), finder.processes().size() == 2), 10000);
	QTRY_VERIFY_WITH_TIMEOUT(runs(recording.processId(), "python3"), 10000); // its bash has become python
	QTest::qWait(300);                                     // and timeout's child too
	finder.scanNow();
	QCOMPARE(finder.kinds(), QStringList{"sim_kayit"});
	QCOMPARE(finder.interrupt("sim_kayit"), 2);
	QVERIFY(recording.waitForFinished(5000) && timed.waitForFinished(5000));
	QCOMPARE(editor.state(), QProcess::Running);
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
	QCOMPARE(finder.kinds(), QStringList{"sim_yon_paylas"});   // what QML bindings read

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

	addProcess(r, 202, {"python3", "/a/tez/sim/konum_paylas.py"}, "");   // a second one of the same kind
	finder.scanNow();
	QCOMPARE(changed.count(), 2);
	QCOMPARE(finder.kinds(), QStringList{"sim_konum_paylas"});
	QCOMPARE(finder.counts(), (QVariantMap{{"sim_konum_paylas", 2}}));
}

// O3: sim_kayit (kayit.py) starts gercek_degerler.py as its child, which the finder also knows as sim_kayit
// (for the time it ran alone): one recording gave two "sim_kayit başladı" and two yellow "sim_kayit durdu" lines. A
// child of a found process of the same kind is that process; its wrapper's exec (the same number, another program) is
// no new process either; a recording's stop is its normal end (Ctrl+C; its own verdict is "sim_kayit bitti (…)"), not
// a warning. The other programs' events stay as they were
void TestProcesses::aRecorderAndItsChildAreOneProcess()
{
	QTemporaryDir root;
	const QString r = root.path();
	addProcess(r, 300, {"/bin/bash", "/home/u/.local/bin/sim_kayit", "ft_deneme"}, "deneme_dp");   // kur.sh's wrapper
	addProcess(r, 310, {"/home/u/Autopilot/build/px4_sitl_default/bin/px4", "-i", "34"}, "deneme_dp", "px4",
		   "/home/u/Autopilot/build/px4_sitl_default/rootfs");
	addProcess(r, 311, {"ruby", "/usr/bin/gz", "sim", "-s", "-r", "/x/duz_alan.sdf"}, "deneme_dp");
	addProcess(r, 312, {"/usr/bin/python3", "-m", "vision.zincir", "kusursuz"}, "deneme_dp");
	addProcess(r, 313, {"python3", "/a/tez/sim/kutu_paylas.py"}, "deneme_dp");
	ProcessFinder finder(r, "deneme_dp", 0);
	QSignalSpy events(&finder, &ProcessFinder::event);
	finder.scanNow();
	QCOMPARE(events.count(), 5);                       // what already ran when the window opened

	// the wrapper execs python (the same number): no event
	QDir(r + "/300").removeRecursively();
	addProcess(r, 300, {"/home/u/.venv-tez/bin/python3", "/home/u/Autopilot/tez/sim/kayit.py", "ft_deneme"}, "deneme_dp");
	finder.scanNow();
	QCOMPARE(events.count(), 5);

	// its recorders: gercek_degerler.py (known as sim_kayit when alone) and kamera_kaydi.py (not ours)
	addProcess(r, 301, {"/home/u/.venv-tez/bin/python3", "/home/u/Autopilot/tez/sim/gercek_degerler.py", "--cikti", "/k/g.csv"},
		   "deneme_dp", QString(), QString(), 300);
	addProcess(r, 302, {"/home/u/.venv-tez/bin/python3", "/home/u/Autopilot/tez/sim/kamera_kaydi.py"}, "deneme_dp", QString(),
		   QString(), 300);
	finder.scanNow();
	QCOMPARE(events.count(), 5);                       // the child is the same recording
	QCOMPARE(finder.kinds().count("sim_kayit"), 1);
	QCOMPARE(finder.pidOf("sim_kayit"), 300);
	QCOMPARE(finder.detailOf("sim_kayit"), QString("ft_deneme"));
	QCOMPARE(finder.processes().size(), 5);

	// the window opened now sees it once as well
	ProcessFinder later(r, "deneme_dp", 0);
	QSignalSpy laterEvents(&later, &ProcessFinder::event);
	later.scanNow();
	QCOMPARE(laterEvents.count(), 5);
	int recordings = 0;

	for (const auto &e : laterEvents) {
		if (e[0].toString() == "sim_kayit çalışıyor") { recordings++; }
	}

	QCOMPARE(recordings, 1);

	// stopped by Ctrl+C: kayit.py stops its recorders first, then itself: one information line
	QDir(r + "/301").removeRecursively();
	QDir(r + "/302").removeRecursively();
	finder.scanNow();
	QCOMPARE(events.count(), 5);
	QDir(r + "/300").removeRecursively();
	finder.scanNow();
	QCOMPARE(events.count(), 6);
	QCOMPARE(events[5][0].toString(), QString("sim_kayit durdu"));
	QCOMPARE(events[5][1].toInt(), 1);

	// a gercek_degerler.py run alone is still a sim_kayit; the others' events are as before (stop: a warning)
	addProcess(r, 320, {"python3", "/home/u/Autopilot/tez/sim/gercek_degerler.py", "--cikti", "/k/g.csv"}, "deneme_dp");
	finder.scanNow();
	QCOMPARE(events.count(), 7);
	QCOMPARE(events[6][0].toString(), QString("sim_kayit başladı"));
	QCOMPARE(events[6][1].toInt(), 1);

	for (const char *pid : {"310", "311", "312", "313"}) { QDir(r + "/" + pid).removeRecursively(); }

	finder.scanNow();
	QCOMPARE(events.count(), 11);
	QStringList stopped;

	for (int i = 7; i < 11; i++) {
		stopped << events[i][0].toString();
		QCOMPARE(events[i][1].toInt(), 2);
	}

	QCOMPARE(stopped, QStringList({"PX4 (instance 34) durdu", "Gazebo sunucusu durdu", "vision_zinciri kusursuz durdu",
				       "sim_kutu_paylas durdu"}));
}

// the MAVLink system id of the found PX4, only when its parameter file makes it certain. The sample is the file
// PX4 v1.17.0 wrote for -i 28 (rh's isolated SITL)
void TestProcesses::systemIdFromTheParameterFile()
{
	QFile f(QStringLiteral(AF_TEST_DATA) + "/proc_px4_28/px4_rootfs/parameters.bson");
	QVERIFY(f.open(QIODevice::ReadOnly));
	const QByteArray real = f.readAll();
	QCOMPARE(ProcessFinder::systemIdOf(real, 28), 29);
	QCOMPARE(ProcessFinder::systemIdOf(real, 3), -1);              // says 29, not 4: set by hand, no guess
	QFile h(QStringLiteral(AF_TEST_DATA) + "/proc_px4_28_hand_set/px4_rootfs/parameters.bson");
	QVERIFY(h.open(QIODevice::ReadOnly));
	QCOMPARE(ProcessFinder::systemIdOf(h.readAll(), 28), -1);      // MAV_SYS_ID 7
	QCOMPARE(ProcessFinder::systemIdOf(real.left(200), 28), -1);   // cut short (being written)
	QCOMPARE(ProcessFinder::systemIdOf(QByteArray(), 28), -1);     // no file yet
	QByteArray none = real;                                        // the name of another parameter: not written
	none.replace("MAV_SYS_ID", "MAV_XYZ_ID");
	QCOMPARE(ProcessFinder::systemIdOf(none, 0), 1);               // the default 1: instance 0
	QCOMPARE(ProcessFinder::systemIdOf(none, 28), -1);

	ProcessFinder finder(QStringLiteral(AF_TEST_DATA) + "/proc_px4_28", "af_sinama", 0);
	finder.scanNow();
	QCOMPARE(finder.px4Instance(), 28);
	QCOMPARE(finder.px4SystemId(), 29);
	QCOMPARE(finder.processes().value(0).toMap().value("systemId").toInt(), 29);
}

// PX4 v1.17.0 writes parameters.bson in place (parameters.cpp:814: O_TRUNC, then the document), so a scan in
// between reads it empty or cut short. That is "not known", not "another number": the same PX4's last certain system id
// stays (otherwise "Başka araç" goes out and comes back only 5 s later). A whole file with another number and another
// PX4 (another process) are not helped by it
void TestProcesses::aParameterFileBeingWrittenKeepsTheSystemId()
{
	QFile f(QStringLiteral(AF_TEST_DATA) + "/proc_px4_28/px4_rootfs/parameters.bson");
	QVERIFY(f.open(QIODevice::ReadOnly));
	const QByteArray real = f.readAll();
	QFile h(QStringLiteral(AF_TEST_DATA) + "/proc_px4_28_hand_set/px4_rootfs/parameters.bson");
	QVERIFY(h.open(QIODevice::ReadOnly));
	const QByteArray handSet = h.readAll();
	QTemporaryDir root;
	const QString r = root.path();
	const QString parameters = r + "/px4_rootfs/parameters.bson";
	QDir().mkpath(r + "/px4_rootfs");
	writeFile(parameters, real);
	const QStringList px4{"/home/u/Autopilot/build/px4_sitl_default/bin/px4", "-i", "28"};
	addProcess(r, 100, px4, "af_sinama", "px4", "../px4_rootfs");
	ProcessFinder finder(r, "af_sinama", 0);
	finder.scanNow();
	QCOMPARE(finder.px4SystemId(), 29);

	writeFile(parameters, QByteArray());                   // opened with O_TRUNC, nothing written yet
	finder.scanNow();
	QCOMPARE(finder.px4SystemId(), 29);
	writeFile(parameters, real.left(200));                 // half written
	finder.scanNow();
	QCOMPARE(finder.px4SystemId(), 29);
	QCOMPARE(finder.processes().value(0).toMap().value("systemId").toInt(), 29);
	QFile::remove(parameters);                             // no file
	finder.scanNow();
	QCOMPARE(finder.px4SystemId(), 29);
	writeFile(parameters, real);                           // whole again
	finder.scanNow();
	QCOMPARE(finder.px4SystemId(), 29);

	writeFile(parameters, handSet);                        // whole, another number (7): not sure any more
	finder.scanNow();
	QCOMPARE(finder.px4SystemId(), -1);
	writeFile(parameters, QByteArray());                   // and then being written: still not sure
	finder.scanNow();
	QCOMPARE(finder.px4SystemId(), -1);

	writeFile(parameters, real);
	finder.scanNow();
	QCOMPARE(finder.px4SystemId(), 29);
	QDir(r + "/100").removeRecursively();                  // PX4 restarted: another process, its file being written
	addProcess(r, 200, px4, "af_sinama", "px4", "../px4_rootfs");
	writeFile(parameters, QByteArray());
	finder.scanNow();
	QCOMPARE(finder.px4Instance(), 28);
	QCOMPARE(finder.px4SystemId(), -1);                    // not the old process's number
	writeFile(parameters, real);
	finder.scanNow();
	QCOMPARE(finder.px4SystemId(), 29);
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

// A program that is not there: setsid itself starts, so its pid alone would say "started" while nothing runs.
void TestProcesses::launcherSaysWhenTheProgramIsMissing()
{
	QTemporaryDir tmp;
	Launcher launcher(tmp.filePath("logs"));
	QSignalSpy started(&launcher, &Launcher::started);
	QCOMPARE(launcher.start("yok", "af_test_no_such_command"), qint64(-1));
	QCOMPARE(launcher.start("yok", "af_test_no_such_command", {}, tmp.path()), qint64(-1));
	QCOMPARE(launcher.start("yok", tmp.filePath("no_such_file")), qint64(-1));
	writeFile(tmp.filePath("not_executable"), "#!/bin/sh\n");
	QCOMPARE(launcher.start("yok", tmp.filePath("not_executable")), qint64(-1));
	QCOMPARE(started.count(), 0);
}

// Vision's README installs vision_zinciri into <Vision>/.venv/bin, which is not on PATH; the interface starts it in the
// Vision folder. The folder's own command comes before one of the same name on PATH: it is the code of the presets and
// the cards the interface shows.
void TestProcesses::launcherFindsTheCommandOfTheFoldersOwnVenv()
{
	QTemporaryDir tmp;
	const auto command = [](const QString &dir, const QString &name, const QByteArray &says) {
		QDir().mkpath(dir);
		writeFile(dir + "/" + name, "#!/bin/sh\necho " + says + " $1\n");
		QFile::setPermissions(dir + "/" + name, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
	};
	const QString vision = tmp.filePath("vision");
	command(vision + "/.venv/bin", "af_test_chain", "venv");
	command(vision + "/.venv/bin", "af_test_both", "venv");
	command(tmp.filePath("path"), "af_test_both", "path");
	const QByteArray oldPath = qgetenv("PATH");
	const auto restorePath = qScopeGuard([&oldPath] { qputenv("PATH", oldPath); });
	qputenv("PATH", tmp.filePath("path").toUtf8() + ":" + oldPath);
	Launcher launcher(tmp.filePath("logs"));
	const auto said = [&launcher] {
		QFile log(launcher.lastLog());
		return log.open(QIODevice::ReadOnly) ? log.readAll() : QByteArray();
	};
	const qint64 chain = launcher.start("chain", "af_test_chain", {"kusursuz"}, vision);
	QTRY_COMPARE_WITH_TIMEOUT(said(), QByteArray("venv kusursuz\n"), 3000);
	const qint64 both = launcher.start("both", "af_test_both", {"a"}, vision);
	QTRY_COMPARE_WITH_TIMEOUT(said(), QByteArray("venv a\n"), 3000);
	const qint64 outside = launcher.start("outside", "af_test_both", {"b"});   // no work folder: PATH
	QTRY_COMPARE_WITH_TIMEOUT(said(), QByteArray("path b\n"), 3000);
	QVERIFY(chain > 0 && both > 0 && outside > 0);
}

// of every program's logs the newest stay; a terminal's .exit goes with its .log; other files are not touched
void TestProcesses::oldLogsAreDeletedOnlyTheInterfacesOwn()
{
	QTemporaryDir dir;
	const auto make = [&dir](const QString &name) {
		QFile f(dir.path() + "/" + name);
		QVERIFY(f.open(QIODevice::WriteOnly));
	};

	for (int day = 1; day <= 5; day++) {
		const QString date = QStringLiteral("2026-12-0%1_10-00-00").arg(day);
		make("sim_terminal_" + date + ".log");
		make("sim_terminal_" + date + ".exit");
		make("kur_" + date + ".log");
	}

	make("kur_2026-12-05_10-00-00_2.log"); // two of one second
	make("sim_2026-12-01_10-00-00.log");   // another program: its only one
	make("notlarim_2025-01-01.log");
	make("kur_eski.txt");
	QCOMPARE(Launcher::pruneLogs(dir.path(), 3), 2 * 2 + 3);
	const QStringList left = QDir(dir.path()).entryList(QDir::Files, QDir::Name);
	QCOMPARE(left, QStringList({"kur_2026-12-04_10-00-00.log", "kur_2026-12-05_10-00-00.log", "kur_2026-12-05_10-00-00_2.log", "kur_eski.txt",
				    "notlarim_2025-01-01.log", "sim_2026-12-01_10-00-00.log", "sim_terminal_2026-12-03_10-00-00.exit",
				    "sim_terminal_2026-12-03_10-00-00.log", "sim_terminal_2026-12-04_10-00-00.exit", "sim_terminal_2026-12-04_10-00-00.log",
				    "sim_terminal_2026-12-05_10-00-00.exit", "sim_terminal_2026-12-05_10-00-00.log"}));
	QCOMPARE(Launcher::pruneLogs(dir.path(), 3), 0);
	QCOMPARE(Launcher::pruneLogs(dir.path() + "/yok"), 0);
}

QTEST_GUILESS_MAIN(TestProcesses)
#include "test_processes.moc"
