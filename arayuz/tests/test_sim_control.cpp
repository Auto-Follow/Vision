// Task group 4: the sim controls' rules. "Simi aç"'s command (1.72 m: no prefix; 1.85 m: INSAN_BOYU=1.85 with a dot
// also in a Turkish locale; out of range and a wrong folder refused; HEADLESS=1 without Gazebo's window; run in an
// interactive bash), the orphan Gazebo watch (ours: SIGINT after 5 s, SIGTERM 5 s later; someone else's: a warning
// after 10 s; another partition's Gazebo is never seen), the keyboard (W + D diagonal, W + S nothing, Shift runs), the
// mode words and the route request. the camera's size (1920x1080 by default, no prefix; 2304x1296:
// KAMERA_BOYUTU=2304x1296 after INSAN_BOYU; any other refused). gz-transport's queues at 50
// messages where the user has not set them: in the interface's own process (and so in what it starts), and in the
// terminal's and Gazebo window's bash after ~/.bashrc.
#include "process_finder.h"
#include "scene_source.h"
#include "sim_control.h"
#include "sim_status.h"

#include <QDir>
#include <QFile>
#include <QLocale>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest/QtTest>

#include <gz/transport/Node.hh>

#include <cmath>

class TestSimControl : public QObject
{
	Q_OBJECT

private slots:
	void gzQueuesOfThisProcess(); // first: gz-transport reads the variables at the process's first node
	void gzQueuesOfTheSimsBash();
	void openCommand();
	void openCommandCameraSize();
	void orphanOfOurSim();
	void orphanOfSomeoneElsesSim();
	void keyboardDirections();
	void modesAndRoutes();
	void ownRoutes();
	void routeSpeed();
	void speedOfANewSim();
	void anOpeningThatNeverCame();
	void closingASimOpenedElsewhere();
};

void TestSimControl::openCommand()
{
	QTemporaryDir dir;
	QDir(dir.path()).mkpath("tez/sim");
	QFile make(dir.filePath("Makefile"));
	QVERIFY(make.open(QIODevice::WriteOnly));
	make.close();

	QCOMPARE(SimOpen::commandLine(dir.path(), 1.72, true), QString("make px4_sitl gz_x500_kamera_35_duz_alan"));
	QLocale::setDefault(QLocale(QLocale::Turkish, QLocale::Turkey));          // a Turkish desktop: still a dot
	QCOMPARE(SimOpen::commandLine(dir.path(), 1.85, true), QString("INSAN_BOYU=1.85 make px4_sitl gz_x500_kamera_35_duz_alan"));
	QCOMPARE(SimOpen::commandLine(dir.path(), SimOpen::parseHeight("1,6"), true),
		 QString("INSAN_BOYU=1.60 make px4_sitl gz_x500_kamera_35_duz_alan"));
	QLocale::setDefault(QLocale::c());
	QCOMPARE(SimOpen::commandLine(dir.path(), 1.5, true), QString("INSAN_BOYU=1.50 make px4_sitl gz_x500_kamera_35_duz_alan"));
	// without Gazebo's own window, PX4's own switch in front (px4-rc.gzsim starts "gz sim -g" only without it)
	QCOMPARE(SimOpen::commandLine(dir.path(), 1.72, false), QString("HEADLESS=1 make px4_sitl gz_x500_kamera_35_duz_alan"));
	QCOMPARE(SimOpen::commandLine(dir.path(), 1.85, false),
		 QString("HEADLESS=1 INSAN_BOYU=1.85 make px4_sitl gz_x500_kamera_35_duz_alan"));

	QString why;
	QVERIFY(SimOpen::commandLine(dir.path(), 1.49, false, &why).isEmpty());
	QVERIFY(why.contains("1,50 ile 2,00"));
	QVERIFY(SimOpen::commandLine(dir.path(), 2.01, true, &why).isEmpty());
	QVERIFY(SimOpen::commandLine(dir.path(), SimOpen::parseHeight("uzun"), false, &why).isEmpty());
	QVERIFY(SimOpen::commandLine(dir.filePath("tez"), 1.72, false, &why).isEmpty()); // no Makefile there
	QVERIFY(why.contains("Makefile"));

	// an interactive bash (-i) reads ~/.bashrc, so its exports (the NVIDIA PRIME lines) reach the sim
	const QStringList args = SimOpen::terminalArguments("/a/Autopilot", "HEADLESS=1 make px4_sitl gz_x500_kamera_35_duz_alan");
	// gz-transport's queues in front, after ~/.bashrc (gzQueuesOfTheSimsBash); the line shown stays as it was
	const QString queues = "GZ_TRANSPORT_SNDHWM=${GZ_TRANSPORT_SNDHWM:-50} GZ_TRANSPORT_RCVHWM=${GZ_TRANSPORT_RCVHWM:-50} ";
	QCOMPARE(args, QStringList({"--title", "PX4 SITL", "--working-directory", "/a/Autopilot", "--", "bash", "-i", "-c",
				    queues + "HEADLESS=1 make px4_sitl gz_x500_kamera_35_duz_alan"}));
	// and so is Gazebo's window opened later (Paneller), in a session of its own
	QCOMPARE(SimOpen::gazeboWindowArguments(), QStringList({"bash", "-i", "-c", queues + "exec gz sim -g"}));
}

void TestSimControl::gzQueuesOfThisProcess()
{
	// 1000 messages a connection by default, a 1920x1080 frame 6.2 MB: 13 GiB in a minute
	QCOMPARE(GzQueues::LIMIT, 50);
	QCOMPARE(GzQueues::names(), QStringList({"GZ_TRANSPORT_SNDHWM", "GZ_TRANSPORT_RCVHWM"}));
	qputenv("GZ_TRANSPORT_SNDHWM", "7"); // the user's value stays
	qunsetenv("GZ_TRANSPORT_RCVHWM");
	GzQueues::setDefaults();
	QCOMPARE(qgetenv("GZ_TRANSPORT_SNDHWM"), QByteArray("7"));
	QCOMPARE(qgetenv("GZ_TRANSPORT_RCVHWM"), QByteArray("50"));
	qputenv("GZ_TRANSPORT_SNDHWM", ""); // empty: gz-transport would take its own 1000
	GzQueues::setDefaults();
	QCOMPARE(qgetenv("GZ_TRANSPORT_SNDHWM"), QByteArray("50"));
	// gz-transport itself takes them (the names are its own): the first node of this process
	QCOMPARE(gz::transport::sndHwm(), 50);
	QCOMPARE(gz::transport::rcvHwm(), 50);
}

namespace
{
// What a program started by the sim's bash (as make, and through it PX4 and gz sim) has, in a home of its own
// (its ~/.bashrc only when given) and without the two variables in the interface's environment unless given
QString queuesSeenThroughBash(const QStringList &bashArguments, const QByteArray &bashrc = {},
			      const QString &sndHwm = {})
{
	QTemporaryDir home;

	if (!bashrc.isEmpty()) {
		QFile f(home.filePath(".bashrc"));

		if (!f.open(QIODevice::WriteOnly)) { return "no .bashrc"; }

		f.write(bashrc);
	}

	QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
	env.remove("GZ_TRANSPORT_SNDHWM");
	env.remove("GZ_TRANSPORT_RCVHWM");
	env.insert("HOME", home.path());

	if (!sndHwm.isEmpty()) { env.insert("GZ_TRANSPORT_SNDHWM", sndHwm); }

	QProcess bash;
	bash.setProcessEnvironment(env);
	bash.setStandardInputFile(QProcess::nullDevice());
	bash.start(bashArguments.first(), bashArguments.mid(1));

	if (!bash.waitForFinished(10000)) { return "timeout"; }

	QStringList seen;

	for (const QString &line : QString::fromLocal8Bit(bash.readAllStandardOutput()).split('\n')) {
		if (line.startsWith("GZ_TRANSPORT_") || line.startsWith("HEADLESS=")) { seen << line; }
	}

	seen.sort();
	return seen.join(' ');
}
}

void TestSimControl::gzQueuesOfTheSimsBash()
{
	// the terminal's arguments after "--": bash -i -c <queues> HEADLESS=1 make ..., with env in make's place
	const QStringList terminal = SimOpen::terminalArguments("/a/Autopilot", "HEADLESS=1 env");
	const QStringList bash = terminal.mid(terminal.indexOf("--") + 1);
	QCOMPARE(queuesSeenThroughBash(bash), QString("GZ_TRANSPORT_RCVHWM=50 GZ_TRANSPORT_SNDHWM=50 HEADLESS=1"));
	// the user's own value stays: in the environment, or exported by ~/.bashrc (read before the line, as by hand)
	QCOMPARE(queuesSeenThroughBash(bash, {}, "7"), QString("GZ_TRANSPORT_RCVHWM=50 GZ_TRANSPORT_SNDHWM=7 HEADLESS=1"));
	QCOMPARE(queuesSeenThroughBash(bash, "export GZ_TRANSPORT_RCVHWM=9\n"),
		 QString("GZ_TRANSPORT_RCVHWM=9 GZ_TRANSPORT_SNDHWM=50 HEADLESS=1"));
	// Gazebo's window: exec gz sim -g, with env in its place
	QStringList window = SimOpen::gazeboWindowArguments();
	window.last().replace("exec gz sim -g", "exec env");
	QCOMPARE(queuesSeenThroughBash(window), QString("GZ_TRANSPORT_RCVHWM=50 GZ_TRANSPORT_SNDHWM=50"));
}

void TestSimControl::openCommandCameraSize()
{
	QTemporaryDir dir;
	QDir(dir.path()).mkpath("tez/sim");
	QFile make(dir.filePath("Makefile"));
	QVERIFY(make.open(QIODevice::WriteOnly));
	make.close();

	// the two sizes of Autopilot's KameraBoyutu plugin, the default (the real camera) first
	QCOMPARE(SimOpen::cameraSizes(), QStringList({"1920x1080", "2304x1296"}));
	QCOMPARE(QString(SimOpen::DEFAULT_CAMERA), QString("1920x1080"));
	// the default: no prefix, as without the argument (model.sdf's 1920x1080)
	QCOMPARE(SimOpen::commandLine(dir.path(), 1.72, true, nullptr, "1920x1080"), QString("make px4_sitl gz_x500_kamera_35_duz_alan"));
	QCOMPARE(SimOpen::commandLine(dir.path(), 1.72, true, nullptr, "2304x1296"),
		 QString("KAMERA_BOYUTU=2304x1296 make px4_sitl gz_x500_kamera_35_duz_alan"));
	QCOMPARE(SimOpen::commandLine(dir.path(), 1.85, false, nullptr, "2304x1296"),
		 QString("HEADLESS=1 INSAN_BOYU=1.85 KAMERA_BOYUTU=2304x1296 make px4_sitl gz_x500_kamera_35_duz_alan"));

	QString why;
	QVERIFY(SimOpen::commandLine(dir.path(), 1.72, false, &why, "1280x720").isEmpty());
	QVERIFY(why.contains("1920×1080") && why.contains("2304×1296"));
	QVERIFY(SimOpen::commandLine(dir.path(), 1.72, false, &why, "").isEmpty());
}

void TestSimControl::orphanOfOurSim()
{
	OrphanWatch w;
	w.openedByUs();
	QCOMPARE(w.update(-3000, false, false), OrphanWatch::None);  // the terminal is opening: nothing runs yet
	QVERIFY(w.own());                                            // still ours
	QCOMPARE(w.update(0, true, true), OrphanWatch::None);        // PX4 and Gazebo run
	QCOMPARE(w.update(1000, false, true), OrphanWatch::None);    // PX4 ended (the terminal was closed)
	QCOMPARE(w.update(5999, false, true), OrphanWatch::None);
	QCOMPARE(w.update(6000, false, true), OrphanWatch::Interrupt); // 5 s alone: Ctrl+C to Gazebo
	QCOMPARE(w.update(7000, false, true), OrphanWatch::None);
	QCOMPARE(w.update(11000, false, true), OrphanWatch::Terminate); // still there 5 s later: SIGTERM
	QCOMPARE(w.update(12000, false, true), OrphanWatch::None);   // once
	QCOMPARE(w.update(13000, false, false), OrphanWatch::None);  // gone: the next sim is not ours unless opened
	QVERIFY(!w.own());
}

void TestSimControl::orphanOfSomeoneElsesSim()
{
	OrphanWatch w;
	QCOMPARE(w.update(0, false, true), OrphanWatch::None);
	QCOMPARE(w.update(9999, false, true), OrphanWatch::None);
	QCOMPARE(w.update(10000, false, true), OrphanWatch::Warn);   // only a warning, never closed
	QCOMPARE(w.update(30000, false, true), OrphanWatch::None);   // once
	QCOMPARE(w.update(31000, true, true), OrphanWatch::None);    // PX4 came back

	// a Gazebo of another partition is not even seen: the process finder leaves it out
	QTemporaryDir root;
	QDir(root.path()).mkpath("300");
	QFile cmd(root.filePath("300/cmdline"));
	QVERIFY(cmd.open(QIODevice::WriteOnly));
	cmd.write(QByteArray("gz sim -s -r /x/duz_alan.sdf"));        // retitled, as /proc shows Gazebo
	cmd.close();
	QFile env(root.filePath("300/environ"));
	QVERIFY(env.open(QIODevice::WriteOnly));
	env.write(QByteArray("GZ_PARTITION=deneme_g1\0", 23));
	env.close();
	ProcessFinder ours(root.path(), "deneme_ar", 0);
	ours.scanNow();
	QVERIFY(!ours.gzServer());
	OrphanWatch mine;
	mine.openedByUs();
	QCOMPARE(mine.update(0, ours.px4Running(), ours.gzServer()), OrphanWatch::None);
	QCOMPARE(mine.update(20000, ours.px4Running(), ours.gzServer()), OrphanWatch::None);
	QCOMPARE(ours.interrupt("gz_server"), 0);                     // and a fake tree's numbers are never signalled
}

void TestSimControl::keyboardDirections()
{
	const double yaw = 0.3; // [rad] the drone's heading in the world
	auto theta = [](const QVariantMap & m) { return m.value("theta").toDouble(); };
	auto speed = [](const QVariantMap & m) { return m.value("speed").toDouble(); };

	QVariantMap c = KeyDrive::command(true, false, false, false, false, yaw);  // W: away from the drone
	QCOMPARE(speed(c), 1.4);
	QVERIFY(qAbs(theta(c) - yaw) < 1e-9);
	c = KeyDrive::command(true, false, false, true, false, yaw);                // W + D: forward right, 45°
	QVERIFY(qAbs(theta(c) - (yaw - M_PI / 4)) < 1e-9);
	c = KeyDrive::command(false, true, false, false, true, yaw);                // A + Shift: running to the left
	QCOMPARE(speed(c), 3.5);
	QVERIFY(qAbs(theta(c) - (yaw + M_PI / 2)) < 1e-9);
	c = KeyDrive::command(false, false, true, false, false, yaw);               // S: towards the drone
	QVERIFY(qAbs(std::remainder(theta(c) - (yaw + M_PI), 2 * M_PI)) < 1e-9);
	QCOMPARE(speed(KeyDrive::command(true, false, true, false, false, yaw)), 0.0); // W + S: nothing
	QCOMPARE(speed(KeyDrive::command(false, true, false, true, true, yaw)), 0.0);  // A + D: nothing
	QCOMPARE(speed(KeyDrive::command(false, false, false, false, false, yaw)), 0.0); // let go
}

void TestSimControl::modesAndRoutes()
{
	QCOMPARE(FlightModes::commanderWords("AUTO FOLLOW"), QString("mode ext1"));
	QCOMPARE(FlightModes::commanderWords("Hold"), QString("mode auto:loiter"));
	QCOMPARE(FlightModes::commanderWords("Follow Target"), QString()); // not px4-commander (PX4 bridge)
	QCOMPARE(SceneSource::routeRequest("takip_testi", "duz"), QString("takip_testi duz"));
	QCOMPARE(SceneSource::routeRequest("takip_testi", ""), QString("takip_testi"));
	// inside a section; nothing the plugin would refuse, and no percent without a section
	QCOMPARE(SceneSource::routeRequest("takip_testi", "donus", 50), QString("takip_testi donus 50"));
	QCOMPARE(SceneSource::routeRequest("takip_testi", "donus", 0), QString("takip_testi donus"));
	QCOMPARE(SceneSource::routeRequest("takip_testi", "donus", 100), QString("takip_testi donus"));
	QCOMPARE(SceneSource::routeRequest("takip_testi", "", 50), QString("takip_testi"));
}

// a route by its name: the repository's file first, then the own folders; an own one is sent by its full path
void TestSimControl::ownRoutes()
{
	QTemporaryDir dir;
	const QByteArray home = qgetenv("HOME");
	qputenv("HOME", dir.path().toUtf8());
	const QString repo = dir.path() + "/depo", own = dir.path() + "/auto-follow-rotalar", old = dir.path() + "/auto_follow_rotalar";
	const auto write = [](const QString &folder, const QString &name, const QByteArray &text) {
		QDir().mkpath(folder);
		QFile f(folder + "/" + name + ".txt");
		QVERIFY(f.open(QIODevice::WriteOnly));
		f.write(text);
	};
	write(repo, "takip_testi", "bolum duz\ngit 13 0 1.6\n");
	write(own, "benim", "# git 1 1 1\nbolum ilk\ngit 13 0 1.6 # not\n  git\t-5.5 2 1\nbekle 2\nbolum son\ngit x 1 1\ngit 3 4 1\n");
	write(own, "takip_testi", "bolum baska\n");
	write(own, "kalip_kare_15", "bolum kenar_1\n");
	write(old, "eski", "");
	write(old, "benim", "bolum eskisi\n");

	SceneSource scene("duz_alan", "x500", "insan_izle", "insan", repo, false);
	QCOMPARE(scene.ownRoutes(), QStringList());
	scene.readOwnRoutes();
	QCOMPARE(scene.ownRoutes(), QStringList({"benim", "eski"})); // the repository's name and the shapes are not in it
	QCOMPARE(scene.sections("takip_testi"), QStringList({"duz"}));
	QCOMPARE(scene.sections("benim"), QStringList({"ilk", "son"}));
	QCOMPARE(scene.sections("kalip_kare_15"), QStringList({"kenar_1"}));
	QCOMPARE(scene.routeFile("yok"), QString());
	QCOMPARE(scene.routeFile(""), QString());

	const QVariantList points = scene.routePoints("benim");
	QCOMPARE(points.size(), 3);
	QCOMPARE(points[1].toMap().value("x").toDouble(), -5.5);
	QCOMPARE(points[0].toMap().value("line").toInt(), 3);
	QCOMPARE(points[2].toMap().value("line").toInt(), 8); // "git x 1 1" is no point
	QCOMPARE(scene.routePoints(own + "/benim.txt"), points);
	QCOMPARE(scene.routePoints("/yok.txt"), QVariantList());

	scene.startRoute("takip_testi", "duz");
	QCOMPARE(scene.routeSent(), QString("takip_testi duz"));
	scene.startRoute("benim", "son", 25);
	QCOMPARE(scene.routeSent(), own + "/benim.txt son 25");
	scene.startRoute("/a/b.txt");
	QCOMPARE(scene.routeSent(), QString("/a/b.txt"));
	qputenv("HOME", home);
}

// the speed of the routes (Rota: Hız). The Özel box takes 0,3 to 6 m/s, a comma or a point; anything else
// is not sent. Without Gazebo nothing is sent, but the request is counted (the scenarios check the click).
void TestSimControl::routeSpeed()
{
	QCOMPARE(SceneSource::parseSpeed("3,5"), 3.5);
	QCOMPARE(SceneSource::parseSpeed(" 1.4 "), 1.4);
	QCOMPARE(SceneSource::parseSpeed("0,3"), 0.3);
	QCOMPARE(SceneSource::parseSpeed("6"), 6.0);
	for (const char *bad : {"0,29", "6,1", "0", "-1", "", "hızlı", "nan", "inf", "1,2,3"}) {
		QCOMPARE(SceneSource::parseSpeed(bad), -1.0);
	}

	SceneSource scene("duz_alan", "x500", "insan_izle", "insan", QString(), false);
	QCOMPARE(scene.speedSent(), -1.0);
	QVERIFY(!scene.setRouteSpeed(3.5)); // no Gazebo: not sent ...
	QCOMPARE(scene.speedSent(), 3.5);   // ... but asked
	QVERIFY(!scene.setRouteSpeed(0));
	QCOMPARE(scene.speedSent(), 0.0);   // the route's own speeds
	QVERIFY(!scene.setRouteSpeed(7));
	QVERIFY(!scene.setRouteSpeed(0.2));
	QVERIFY(!scene.setRouteSpeed(std::nan("")));
	QCOMPARE(scene.speedSent(), 0.0);
	QCOMPARE(scene.speedRequests(), 2);
}

// "Simi aç" opened a terminal but make failed: no sim for an hour, then the person opens one in a terminal.
// Its PX4 ends: only a warning after 10 s, never a Ctrl+C to his Gazebo after 5 s
void TestSimControl::anOpeningThatNeverCame()
{
	OrphanWatch w;
	w.openedByUs(0);
	QCOMPARE(w.update(60000, false, false), OrphanWatch::None);
	QVERIFY(w.own());                                         // a minute: PX4 may still be building
	QCOMPARE(w.update(OrphanWatch::OPEN_WAIT_MS + 1000, false, false), OrphanWatch::None);
	QVERIFY(!w.own());                                        // old code: ours for ever
	OrphanWatch jump;                                         // the same with no look in between
	jump.openedByUs(0);
	QCOMPARE(jump.update(60000, false, false), OrphanWatch::None);
	QCOMPARE(jump.update(3600000, true, true), OrphanWatch::None);
	QVERIFY(!jump.own());
	OrphanWatch slow;                                         // a long build: PX4 after 8 min is still ours
	slow.openedByUs(0);
	QCOMPARE(slow.update(480000, true, true), OrphanWatch::None);
	QVERIFY(slow.own());
	QCOMPARE(w.update(3600000, true, true), OrphanWatch::None);
	QCOMPARE(w.update(3601000, false, true), OrphanWatch::None);
	QCOMPARE(w.update(3606500, false, true), OrphanWatch::None); // old code: Interrupt here
	QCOMPARE(w.update(3611500, false, true), OrphanWatch::Warn);
}

// "Simi kapat" on a sim opened elsewhere: the confirmation says Gazebo closes too, so it does
void TestSimControl::closingASimOpenedElsewhere()
{
	OrphanWatch w;
	QCOMPARE(w.update(0, true, true), OrphanWatch::None);
	QVERIFY(!w.own());
	w.closingByUs();
	QCOMPARE(w.update(1000, false, true), OrphanWatch::None);  // PX4 gone
	QCOMPARE(w.update(6500, false, true), OrphanWatch::Interrupt);
	QCOMPARE(w.update(12000, false, true), OrphanWatch::Terminate);
	QCOMPARE(w.update(13000, false, false), OrphanWatch::None);
	QVERIFY(!w.own());                                       // gone: the next sim is not ours
}

// a sim closed and opened again starts its real time at 0: the speed is the new sim's at once, not 0 until the
// new sim is older than the old one was
void TestSimControl::speedOfANewSim()
{
	SimStatus s("af_sinama_yok", false);
	auto feed = [&](double sim, double real) {
		gz::msgs::WorldStatistics m;
		m.mutable_sim_time()->set_sec(int(sim));
		m.mutable_sim_time()->set_nsec(int((sim - int(sim)) * 1e9));
		m.mutable_real_time()->set_sec(int(real));
		m.mutable_real_time()->set_nsec(int((real - int(real)) * 1e9));
		s.statsArrived(m);
		s.refresh();
	};
	feed(299, 299);
	feed(300, 300);
	QCOMPARE(s.speed(), 1.0);
	QTest::qWait(2100);                       // no stats for 2 s: the sim is gone
	s.refresh();
	QVERIFY(!s.running());
	QCOMPARE(s.speed(), 0.0);
	feed(1, 1);                               // a new sim
	feed(2, 2);
	feed(3, 3);
	QVERIFY(s.running());
	QCOMPARE(s.speed(), 1.0);                 // old code: 0 for the next 300 s
}

QTEST_GUILESS_MAIN(TestSimControl)
#include "test_sim_control.moc"
