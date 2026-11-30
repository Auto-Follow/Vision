// Task group 1: the layout is kept for every mode on its own and "Varsayılan düzene dön" forgets only the mode it is
// pressed in; the settings of the "Ayarlar" window are checked before they are saved and the command line wins.
#include "app_settings.h"
#include "layout_store.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

class TestLayout : public QObject
{
	Q_OBJECT

private slots:
	void perModeLayoutSurvivesReopen();
	void resetForgetsOnlyThatMode();
	void settingsDefaultsAndOverride();
	void settingsRefuseWrongValues();
	void appImagesAreFoundInApplicationsFirst();
	void fileWrittenOffTheWindowThread();
};

void TestLayout::perModeLayoutSurvivesReopen()
{
	QTemporaryDir dir;
	const QString file = dir.filePath("arayuz.ini");
	{
		LayoutStore store(file);
		store.write("mode", "real");
		store.write("layout/sim/panel_numbers", false);
		store.write("layout/real/panel_numbers", true);
		store.write("layout/sim/bottomTab", "events");
	}
	LayoutStore again(file); // a new opening reads the same file
	QCOMPARE(again.read("mode").toString(), QString("real"));
	QCOMPARE(again.read("layout/sim/panel_numbers").toBool(), false);
	QCOMPARE(again.read("layout/real/panel_numbers").toBool(), true);
	QCOMPARE(again.read("layout/sim/bottomTab").toString(), QString("events"));
	QVERIFY(!again.has("layout/real/bottomTab"));
}

void TestLayout::resetForgetsOnlyThatMode()
{
	QTemporaryDir dir;
	LayoutStore store(dir.filePath("arayuz.ini"));
	AppSettings settings(dir.filePath("arayuz.ini"), {});
	store.write("mode", "sim");
	store.write("layout/sim/panel_numbers", false);
	store.write("layout/sim/main", QByteArray("state"));
	store.write("layout/real/panel_events", true);
	QCOMPARE(settings.set("mavlinkPort", "14446"), QString());
	store.resetLayout("sim");
	QVERIFY(!store.has("layout/sim/panel_numbers"));
	QVERIFY(!store.has("layout/sim/main"));
	QVERIFY(store.has("layout/real/panel_events"));       // the other mode stays
	QCOMPARE(store.read("mode").toString(), QString("sim")); // and the mode
	QCOMPARE(AppSettings(dir.filePath("arayuz.ini"), {}).mavlinkPort(), 14446); // and the settings
}

void TestLayout::settingsDefaultsAndOverride()
{
	QTemporaryDir dir;
	const QString file = dir.filePath("arayuz.ini");
	AppSettings settings(file, {});
	QCOMPARE(settings.mavlinkPort(), 14445);
	QCOMPARE(settings.visionStatusPort(), 5610);
	QCOMPARE(settings.visionCommandAddress(), QString("127.0.0.1:5611"));
	QCOMPARE(settings.world(), QString("duz_alan"));
	QCOMPARE(settings.autopilotDir(), QDir::homePath() + "/Desktop/Projects/Auto-Follow/Autopilot");

	AppSettings test(file, {{"mavlinkPort", 34445}});
	QCOMPARE(test.mavlinkPort(), 34445);
	QVERIFY(test.isOverridden("mavlinkPort"));
	QCOMPARE(AppSettings(file, {}).mavlinkPort(), 14445); // the override was never saved
	QVERIFY(test.needsRestart("mavlinkPort"));
	QVERIFY(!test.needsRestart("qgcPath"));
}

void TestLayout::settingsRefuseWrongValues()
{
	QTemporaryDir dir;
	AppSettings settings(dir.filePath("arayuz.ini"), {});
	QVERIFY(!settings.set("mavlinkPort", "80").isEmpty());
	QVERIFY(!settings.set("mavlinkPort", "on dört").isEmpty());
	QCOMPARE(settings.mavlinkPort(), 14445);          // the old value stays
	QVERIFY(!settings.set("visionCommandAddress", "5611").isEmpty());
	QVERIFY(!settings.set("autopilotDir", dir.path()).isEmpty()); // no Makefile, no tez/sim
	QVERIFY(!settings.set("qgcPath", dir.filePath("yok.AppImage")).isEmpty());
	QVERIFY(!settings.set("bilinmeyen", "1").isEmpty());
	QVERIFY(!settings.set("visionDir", dir.path()).isEmpty());   // no config/: not a Vision folder
	QDir(dir.path()).mkpath("vision/config");
	QCOMPARE(settings.set("visionDir", dir.filePath("vision")), QString());
	QVERIFY(settings.needsRestart("visionDir"));
	QVERIFY(settings.needsRestart("autopilotDir"));   // r5 AY: routes and SİM blocks are read at opening
	QVERIFY(!settings.set("chainCommand", " ").isEmpty());

	// a folder with PX4's Makefile and tez/sim is an Autopilot folder ("~/" is written out)
	QDir(dir.path()).mkpath("ap/tez/sim");
	QFile make(dir.filePath("ap/Makefile"));
	QVERIFY(make.open(QIODevice::WriteOnly));
	make.close();
	QCOMPARE(settings.set("autopilotDir", dir.filePath("ap")), QString());
	QCOMPARE(settings.autopilotDir(), dir.filePath("ap"));
	QCOMPARE(AppSettings::shortPath(QDir::homePath() + "/a/b"), QString("~/a/b"));
	QCOMPARE(AppSettings::expandPath("~/a/b"), QDir::homePath() + "/a/b");
}

void TestLayout::appImagesAreFoundInApplicationsFirst()
{
	QTemporaryDir home;
	const QByteArray oldHome = qgetenv("HOME");
	qputenv("HOME", home.path().toUtf8());
	QDir(home.path()).mkpath("Applications");
	QDir(home.path()).mkpath("Desktop");

	auto make = [&](const QString &name) {
		QFile f(home.filePath(name));
		QVERIFY(f.open(QIODevice::WriteOnly));
		f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
	};
	make("Desktop/QGroundControl-x86_64.AppImage");
	make("Desktop/PlotJuggler-3.17.2-x86_64.AppImage");
	make("Applications/QGroundControl-v5.1.4-x86_64.AppImage");

	QCOMPARE(AppSettings::findAppImage("QGroundControl"), home.filePath("Applications/QGroundControl-v5.1.4-x86_64.AppImage"));
	QCOMPARE(AppSettings::findAppImage("PlotJuggler"), home.filePath("Desktop/PlotJuggler-3.17.2-x86_64.AppImage"));
	QCOMPARE(AppSettings::findAppImage("Yok"), QString());
	qputenv("HOME", oldHome);
}

// spec 14a: a view change wrote the whole file three times on the window thread (10-24 ms under load). Writes are seen
// at once in memory; the file follows from the writer thread, one write for a burst of changes, and on closing.
void TestLayout::fileWrittenOffTheWindowThread()
{
	QTemporaryDir dir;
	const QString file = dir.filePath("arayuz.ini");
	auto onDisk = [&file] {
		QFile f(file);
		return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
	};
	{
		LayoutStore store(file);
		store.write("layout/sim/ucus/main", "a");
		store.write("layout/sim/ucus/middle", "b");
		store.write("layout/sim/ucus/right", "c");
		QCOMPARE(store.read("layout/sim/ucus/right").toString(), QString("c")); // in memory at once
		QTRY_VERIFY_WITH_TIMEOUT(onDisk().contains("right=c"), 3000);
		QTest::qWait(300);
		QCOMPARE(store.fileWrites(), 1); // three writes, one file write
		QVERIFY(onDisk().contains("main=a") && onDisk().contains("middle=b"));
		store.write("layout/sim/ucus/right", "d"); // closed before the writer's turn: written on closing
	}
	QVERIFY(onDisk().contains("right=d"));
}

QTEST_GUILESS_MAIN(TestLayout)
#include "test_layout.moc"
