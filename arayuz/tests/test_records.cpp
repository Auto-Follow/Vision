// Task group 6: the Kayıtlar panel's data. The trial folders are small stand-ins in samples/kayitlar (the card and the
// summary in m06 Adım 45's form, cut from a real trial); nothing of the user's own records is read.
#include "launcher.h"
#include "records.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

#include <atomic>
#include <signal.h>
#include <thread>
#include <unistd.h>

namespace
{
// samples/kayitlar copied with its sample trial's kamera.mkv made at test time (make_sample_records; rule 9)
const QString SAMPLES = QStringLiteral(AF_MADE_DATA) + "/kayitlar";

// copies samples/kayitlar into a fresh folder (the test may add a link or a big file)
bool copyTree(const QString &from, const QString &to)
{
	QDir().mkpath(to);

	for (const QFileInfo &f : QDir(from).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden)) {
		const QString target = to + "/" + f.fileName();

		if (f.isDir() ? !copyTree(f.absoluteFilePath(), target) : !QFile::copy(f.absoluteFilePath(), target)) { return false; }
	}

	return true;
}

bool waitLoaded(Records &r, int ms = 15000)
{
	QElapsedTimer t;
	t.start();

	while ((r.loading() || !r.loadedOnce()) && t.elapsed() < ms) { QTest::qWait(20); }

	return !r.loading() && r.loadedOnce();
}

// copies of this test program in another session: what a start stuck between Qt's fork and exec leaves behind
int killStuckCopies()
{
	const QString self = QFileInfo("/proc/self/exe").symLinkTarget();
	int killed = 0;

	for (const QString &pid : QDir("/proc").entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
		const pid_t p = pid_t(pid.toInt());

		if (p <= 0 || p == getpid() || QFileInfo("/proc/" + pid + "/exe").symLinkTarget() != self) { continue; }

		if (getsid(p) != getsid(0) && ::kill(p, SIGKILL) == 0) { killed++; }
	}

	return killed;
}
}

class TestRecords : public QObject
{
	Q_OBJECT

private slots:
	// the list: newest first, a full folder's columns, a missing summary and a broken card give "—" and a reason
	void listsTheTrials()
	{
		Records r(SAMPLES, SAMPLES + "/gz_log");
		QVERIFY(waitLoaded(r));
		const QVariantList t = r.trials();
		QCOMPARE(t.size(), 4);
		QCOMPARE(t[0].toMap().value("name").toString(), QString("tam_deneme"));
		// the camera stream as the card says it (spec 14c): an old card's copies stay as written, no delay key
		const QVariantMap stream = t[0].toMap().value("stream").toMap();
		QCOMPARE(stream.value("size").toString(), QString("yayin"));
		QCOMPARE(stream.value("frames").toInt(), 48);
		QVERIFY(!stream.contains("delayMs") && !stream.contains("codec"));
		QCOMPARE(t[1].toMap().value("name").toString(), QString("ft_hizli"));
		QCOMPARE(t[2].toMap().value("name").toString(), QString("ozetsiz"));
		QCOMPARE(t[3].toMap().value("dir").toString(), QString("2026-11-26_10-00-00_bozuk"));
		const QVariantMap full = t[0].toMap();
		QCOMPARE(full.value("when").toString(), QString("28.11.2026 02:11"));
		QCOMPARE(full.value("durationS").toDouble(), 2.0);
		QCOMPARE(full.value("source").toString(), QString("sim_yon_paylas"));
		QCOMPARE(full.value("preset").toString(), QString("coco_onnx"));
		QCOMPARE(full.value("model").toString(), QString("yolov8s_384x640.onnx"));
		QCOMPARE(full.value("follower").toString(), QString("Follow Target"));
		QVERIFY(qAbs(full.value("halfInView").toDouble() - 74.63) < 0.01);
		QCOMPARE(full.value("distance").toDouble(), 10.725);
		QCOMPARE(full.value("drops").toInt(), 1);
		QCOMPARE(full.value("dropsManual").toInt(), 1);
		QVERIFY(full.value("hasVideo").toBool());
		QVERIFY(full.value("hasSummaryText").toBool());
		QVERIFY(full.value("hasFollowAnalysis").toBool()); // af_log_analiz.txt
		QCOMPARE(full.value("problem").toString(), QString());
		// the duration from the card's sim clock
		QVERIFY(qAbs(t[1].toMap().value("durationS").toDouble() - 189.6) < 1e-6);
		QCOMPARE(t[1].toMap().value("drops").toInt(), 0);
		QVERIFY(!t[1].toMap().value("hasVideo").toBool()); // the card names a video the folder does not have
		QVERIFY(!t[1].toMap().value("hasFollowAnalysis").toBool());
		const QVariantMap noSummary = t[2].toMap();
		QCOMPARE(noSummary.value("halfInView").toDouble(), -1.0);
		QCOMPARE(noSummary.value("drops").toInt(), -1);
		QCOMPARE(noSummary.value("durationS").toDouble(), -1.0);
		QCOMPARE(noSummary.value("model").toString(), QString("v0.2_384x640.onnx"));
		const QVariantMap broken = t[3].toMap();
		QCOMPARE(broken.value("name").toString(), QString("bozuk"));      // from the folder name
		QCOMPARE(broken.value("when").toString(), QString("26.11.2026 10:00"));
		QVERIFY(broken.value("problem").toString().startsWith("deneme.yaml bozuk"));
		QCOMPARE(r.problem(), QString());
	}

	// the reading is never on the window thread: refresh() returns at once, the list comes later
	void readsOnAWorkerThread()
	{
		Records r(SAMPLES, SAMPLES + "/gz_log");
		QVERIFY(waitLoaded(r));
		QElapsedTimer t;
		t.start();
		r.refresh();
		const qint64 call = t.elapsed();
		QVERIFY(r.loading());
		QVERIFY2(call < 20, qPrintable(QString("refresh() took %1 ms").arg(call)));
		QVERIFY(waitLoaded(r));
	}

	// over 2 % of Gazebo's frames not in the video: its picture may lag; no counts (an old card): nothing is said
	void aVideoThatLacksFramesWarns()
	{
		QTemporaryDir tmp;
		QVERIFY(copyTree(SAMPLES, tmp.path()));
		QFile card(tmp.path() + "/denemeler/2026-11-28_02-11-31_tam_deneme/deneme.yaml");
		QVERIFY(card.open(QIODevice::ReadOnly));
		const QByteArray old = card.readAll();
		card.close();
		const auto warning = [&](const QByteArray &counts) {
			QByteArray now = old;
			now.replace("    kopya_kare: 0\n", "    kopya_kare: 0\n" + counts);

			if (!card.open(QIODevice::WriteOnly) || card.write(now) != now.size()) { return QString("yazılamadı"); }

			card.close();
			Records r(tmp.path(), tmp.path() + "/gz_log");
			return waitLoaded(r) ? r.trials()[0].toMap().value("videoWarning").toString() : QString("okunamadı");
		};
		QCOMPARE(warning("    gazebo_karesi: 16599\n    eksik_kare: 907\n"), QString("videoda karelerin %5,5'i eksik"));
		QCOMPARE(warning("    gazebo_karesi: 2755\n    eksik_kare: 11\n"), QString());
		QCOMPARE(warning(""), QString());
	}

	// denemeler/aktif is not a row of its own: its row says "kayıt sürüyor"; a new folder appears without asking
	void activeLinkAndNewFolders()
	{
		QTemporaryDir tmp;
		QVERIFY(copyTree(SAMPLES, tmp.path()));
		const QString root = tmp.path() + "/denemeler";
		QVERIFY(QFile::link(root + "/2026-11-27_17-59-04_ft_hizli", root + "/aktif"));
		Records r(tmp.path(), tmp.path() + "/gz_log");
		QVERIFY(waitLoaded(r));
		QCOMPARE(r.trials().size(), 4);
		QCOMPARE(r.activeFolder(), root + "/2026-11-27_17-59-04_ft_hizli");
		QVERIFY(r.trials()[1].toMap().value("active").toBool());
		QVERIFY(!r.trials()[0].toMap().value("active").toBool());
		QSignalSpy changed(&r, &Records::changed);
		QVERIFY(QDir().mkpath(root + "/2026-11-29_09-00-00_yeni"));
		QTRY_VERIFY_WITH_TIMEOUT(r.trials().size() == 5, 10000);
		QCOMPARE(r.trials()[0].toMap().value("problem").toString(), QString("deneme.yaml yok"));
		QVERIFY(QFile::remove(root + "/aktif"));
		QTRY_COMPARE_WITH_TIMEOUT(r.activeFolder(), QString(), 10000);
	}

	// the disk: trials + Gazebo's logs against the limit, a hard link counted once
	void diskWarning()
	{
		QTemporaryDir tmp;
		QVERIFY(copyTree(SAMPLES, tmp.path()));
		const QString big = tmp.path() + "/gz_log/state.tlog";
		QFile f(big);
		QVERIFY(f.open(QIODevice::WriteOnly));
		QVERIFY(f.write(QByteArray(200000, 'x')) == 200000);
		f.close();
		// the session's Gazebo log linked into a trial (sim_kayit does this): one file, counted once
		QVERIFY(::link(QFile::encodeName(big).constData(),
			       QFile::encodeName(tmp.path() + "/denemeler/2026-11-28_02-11-31_tam_deneme/state.tlog").constData()) == 0);
		Records under(tmp.path(), tmp.path() + "/gz_log", 1e6);
		QVERIFY(waitLoaded(under));
		QTRY_VERIFY_WITH_TIMEOUT(under.trialBytes() >= 0, 10000);
		QCOMPARE(under.gazeboBytes(), 0.0);  // the trial's link came first
		QVERIFY(under.trialBytes() > 200000 && under.trialBytes() < 300000);
		QVERIFY(!under.diskWarning());
		Records over(tmp.path(), tmp.path() + "/gz_log", 150000);
		QSignalSpy warned(&over, &Records::diskWarningStarted);
		QTRY_VERIFY_WITH_TIMEOUT(over.trialBytes() >= 0, 10000);
		QVERIFY(over.diskWarning());
		QCOMPARE(warned.count(), 1);
	}

	// a comparison karsilastir wrote before: by the trial folders (53g) or the trials' names (before), either order
	void earlierComparison()
	{
		Records r(SAMPLES, SAMPLES + "/gz_log");
		QVERIFY(waitLoaded(r));
		const QString root = SAMPLES + "/denemeler/";
		const QVariantMap c = r.comparisonOf({root + "2026-11-28_02-11-31_tam_deneme", root + "2026-11-27_17-59-04_ft_hizli"});
		QVERIFY(c.value("html").toBool());
		QVERIFY(c.value("plot").toBool());
		QVERIFY(!c.value("pdf").toBool());
		QVERIFY(!r.comparisonOf({root + "2026-11-27_17-59-04_ft_hizli", root + "2026-11-28_02-11-31_tam_deneme"}).isEmpty());
		QVERIFY(r.comparisonOf({root + "2026-11-27_17-56-02_ozetsiz", root + "2026-11-28_02-11-31_tam_deneme"}).isEmpty());
	}

	// an earlier comparison only by the trial FOLDERS. Two new trials named "deneme" (sim_kayit's default)
	// and an old "deneme__deneme" of two other trials: not theirs. Three long folder names: karsilastir shortens the
	// comparison's folder with a hash (m06 output_name): found.
	void earlierComparisonOnlyByFolders()
	{
		QTemporaryDir tmp;
		QVERIFY(copyTree(SAMPLES, tmp.path()));
		const QString root = tmp.path() + "/denemeler/";
		auto trial = [&](const QString &dir, const QString &name) {
			QVERIFY(QDir().mkpath(root + dir));
			QFile card(root + dir + "/deneme.yaml");
			QVERIFY(card.open(QIODevice::WriteOnly));
			card.write(QStringLiteral("deneme:\n  ad: %1\n  durum: bitti\n").arg(name).toUtf8());
		};
		trial("2026-11-30_10-00-00_deneme", "deneme");
		trial("2026-11-30_11-00-00_deneme", "deneme");
		const QString old = tmp.path() + "/karsilastirmalar/deneme__deneme";
		QVERIFY(QDir().mkpath(old));
		QFile pdf(old + "/rapor.pdf");
		QVERIFY(pdf.open(QIODevice::WriteOnly));
		pdf.close();
		QStringList longs;

		for (int i = 1; i <= 3; i++) {
			longs << QStringLiteral("2026-11-29_0%1-00-00_cok_uzun_bir_deneme_adi_takip_testi_slalom_hizli_gece_%1").arg(i);
			trial(longs.last(), longs.last().mid(20));
		}

		// karsilastir.py's output_name for these three (Python's hashlib, computed once by hand)
		QVERIFY(QDir().mkpath(tmp.path() + "/karsilastirmalar/2026-11-29_01-00-00__2026-11-29_02-00-00__2026-11-29_03-00-00_e49e27a47c"));
		Records r(tmp.path(), tmp.path() + "/gz_log");
		QVERIFY(waitLoaded(r));
		QTRY_COMPARE_WITH_TIMEOUT(r.trial(root + "2026-11-30_10-00-00_deneme").value("name").toString(), QString("deneme"), 10000);
		QVERIFY2(r.comparisonOf({root + "2026-11-30_10-00-00_deneme", root + "2026-11-30_11-00-00_deneme"}).isEmpty(),
			 "two new trials named 'deneme' got the old deneme__deneme of two other trials");
		const QVariantMap c = r.comparisonOf({root + longs[0], root + longs[1], root + longs[2]});
		QVERIFY2(c.value("dir").toString().endsWith("_e49e27a47c"), "karsilastir's shortened folder name not found");
		QVERIFY(!c.value("pdf").toBool() && !c.value("html").toBool()); // an empty folder: no button for a missing file
	}

	// m20 "Adlandırma düzeni": the records of the folder of before are in the same lists; new ones appear in either
	void trialsOfTheFolderOfBefore()
	{
		QTemporaryDir tmp;
		const QString now = tmp.path() + "/auto-follow-kayitlar", before = tmp.path() + "/auto_follow_kayitlar";
		QVERIFY(QDir().mkpath(now + "/denemeler/2026-12-24_10-00-00_yeni"));
		QVERIFY(QDir().mkpath(before + "/denemeler/2026-12-23_10-00-00_eski"));
		QVERIFY(QDir().mkpath(before + "/denemeler/2026-12-25_10-00-00_eski_arac")); // an Autopilot not updated yet
		QVERIFY(QDir().mkpath(before + "/karsilastirmalar/a__b"));
		QVERIFY(QFile::link(before + "/denemeler/2026-12-25_10-00-00_eski_arac", before + "/denemeler/aktif"));
		const auto dirs = [](const Records & r) {
			QStringList names;

			for (const QVariant &t : r.trials()) { names << t.toMap().value("dir").toString().mid(20); }

			return names;
		};
		Records r(now, tmp.path() + "/gz_log", Records::DEFAULT_LIMIT, nullptr, before);
		QVERIFY(waitLoaded(r));
		QCOMPARE(dirs(r), QStringList({"eski_arac", "yeni", "eski"}));
		QVERIFY(r.trials()[0].toMap().value("active").toBool());
		QCOMPARE(r.trials()[2].toMap().value("folder").toString(), before + "/denemeler/2026-12-23_10-00-00_eski");
		QCOMPARE(r.comparisons().size(), 1);
		QVERIFY(QDir().mkpath(before + "/denemeler/2026-12-26_10-00-00_eklenen"));
		QTRY_COMPARE_WITH_TIMEOUT(dirs(r).value(0), QString("eklenen"), 10000);

		Records only(now, tmp.path() + "/gz_log");
		QVERIFY(waitLoaded(only));
		QCOMPARE(dirs(only), QStringList({"yeni"}));
		// moved, with a link left at the old name: the same folder is not listed twice
		QVERIFY(QDir(before).removeRecursively() && QFile::link(now, before));
		Records linked(now, tmp.path() + "/gz_log", Records::DEFAULT_LIMIT, nullptr, before);
		QVERIFY(waitLoaded(linked));
		QCOMPARE(dirs(linked), QStringList({"yeni"}));
	}

	// the chain gives a trial's folder resolved (~/auto_follow_kayitlar a link to another disk): still that trial
	void trialByAnotherPath()
	{
		Records r(SAMPLES, SAMPLES + "/gz_log");
		QVERIFY(waitLoaded(r));
		QCOMPARE(r.trial("/mnt/disk2/auto_follow_kayitlar/denemeler/2026-11-28_02-11-31_tam_deneme").value("name").toString(),
			 QString("tam_deneme"));   // old code: {}
		QVERIFY(r.trial("/mnt/disk2/denemeler/2026-11-30_00-00-00_yok").isEmpty());
	}

	// karsilastir's log names its folder; a program started here is watched until it ends
	void watchesAStartedProgram()
	{
		QCOMPARE(Records::writtenFolder("a\nYazıldı: /x/karsilastirmalar/a__b/\n  zaman.png\n"), QString("/x/karsilastirmalar/a__b"));
		QCOMPARE(Records::writtenFolder("HATA: iki ya da üç deneme verin\n"), QString());
		// why a program ended: its error line, also when it wrote its summary after it
		QCOMPARE(Records::endReason("UYARI: a\nHATA: model yok\n\n100 kare\nKayıt klasörü: /k\n"), QString("model yok"));
		QCOMPARE(Records::endReason("usage: vision_zinciri [-h]\nvision_zinciri: error: unrecognized arguments: --x\n"),
			 QString("unrecognized arguments: --x"));
		QCOMPARE(Records::endReason("HATA: eski\nTraceback (most recent call last):\n  File \"a.py\", line 1\nOSError: disk dolu\n"),
			 QString("OSError: disk dolu"));
		QCOMPARE(Records::endReason("Zincir açılıyor\nKilled\n"), QString("Killed"));
		QCOMPARE(Records::endReason(""), QString());
		QTemporaryDir tmp;
		Records r(SAMPLES, SAMPLES + "/gz_log");
		Launcher launcher(tmp.path());
		const QString root = SAMPLES + "/denemeler/";
		const qint64 pid = launcher.start("sim_karsilastir", QStringLiteral(AF_TEST_DATA) + "/bin/sahte_karsilastir",
						  {root + "2026-11-28_02-11-31_tam_deneme", root + "2026-11-27_17-59-04_ft_hizli"});
		QVERIFY(pid > 0);
		QSignalSpy done(&r, &Records::jobFinished);
		r.watchJob("sim_karsilastir", pid, launcher.lastLog(), {{"pair", "a"}});
		QVERIFY(r.jobRunning("sim_karsilastir"));
		QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 10000);
		QCOMPARE(done[0][0].toString(), QString("sim_karsilastir"));
		QVERIFY(done[0][1].toBool());
		QCOMPARE(done[0][3].toMap().value("folder").toString(),
			 SAMPLES + "/karsilastirmalar/2026-11-28_02-11-31_tam_deneme__2026-11-27_17-59-04_ft_hizli");
		QCOMPARE(done[0][3].toMap().value("pair").toString(), QString("a"));
		QVERIFY(!r.jobRunning("sim_karsilastir"));
		// the recorder stand-in waits for Ctrl+C like sim_kayit
		const qint64 rec = launcher.start("sim_kayit", QStringLiteral(AF_TEST_DATA) + "/bin/sahte_sim_kayit", {"deneme_a"});
		r.watchJob("sim_kayit", rec, launcher.lastLog());
		QTest::qWait(600);
		QVERIFY(r.jobRunning("sim_kayit"));
		QVERIFY(r.interruptJob("sim_kayit"));
		QTRY_COMPARE_WITH_TIMEOUT(done.count(), 2, 10000);
		QFile log(done[1][3].toMap().value("log").toString());
		QVERIFY(log.open(QIODevice::ReadOnly));
		const QString text = QString::fromUtf8(log.readAll());
		QVERIFY2(text.contains("sahte sim_kayit: deneme_a") && text.contains("kayıt durdu"), qPrintable(text));
	}

	// jobs of one name started within one second write each to a log of its own: a log shared by two (opened for
	// appending) gave the second recording the first one's "Kayıt:" line and so its summary
	void jobsStartedInOneSecondHaveTheirOwnLogs()
	{
		QTemporaryDir tmp;
		Launcher launcher(tmp.path());
		QStringList logs;

		for (int i = 0; i < 3; i++) {
			QVERIFY(launcher.start("sim_kayit", "bash", {"-c", QStringLiteral("echo is_%1").arg(i)}) > 0);
			logs << launcher.lastLog();
		}

		QCOMPARE(QSet<QString>(logs.begin(), logs.end()).size(), 3);

		for (int i = 0; i < 3; i++) {
			QVERIFY2(QFileInfo(logs[i]).fileName().startsWith("sim_kayit_") && logs[i].endsWith(".log"), qPrintable(logs[i]));
			const auto text = [&logs, i] {
				QFile f(logs[i]);
				return f.open(QIODevice::ReadOnly) ? f.readAll().trimmed() : QByteArray();
			};
			QTRY_COMPARE_WITH_TIMEOUT(text(), "is_" + QByteArray::number(i), 5000);
		}
	}

	// a recorder that was killed wrote no summary: its end is not "özeti yazdı"
	void aRecordingWithoutItsSummaryIsCutShort()
	{
		QTemporaryDir tmp;
		Records r(SAMPLES, SAMPLES + "/gz_log");
		Launcher launcher(tmp.path());
		QSignalSpy done(&r, &Records::jobFinished);
		QVERIFY(QDir(tmp.path()).mkpath("tam") && QDir(tmp.path()).mkpath("yarim"));

		for (const QString &name : {QString("tam"), QString("yarim")}) {
			const QString folder = tmp.path() + "/" + name;
			const QString end = name == "tam" ? "echo {} > '" + folder + "/ozet.json'" : QString("kill -9 $$");
			const qint64 pid = launcher.start("sim_kayit", "bash", {"-c", "echo 'Kayıt: " + folder + "'; sleep 0.3; " + end});
			r.watchJob("sim_kayit", pid, launcher.lastLog());
			const int before = done.count();
			QTRY_COMPARE_WITH_TIMEOUT(done.count(), before + 1, 10000);
		}

		QVERIFY(done[0][1].toBool());
		QVERIFY(!done[1][1].toBool());
		QVERIFY2(done[1][2].toString().contains("özet yok"), qPrintable(done[1][2].toString()));
	}

	// sim_kayit said why there is no summary: that is told, not "cut short" (its lines as kayit.py writes them)
	void aRecordingWithoutItsSummarySaysWhy()
	{
		QTemporaryDir tmp;
		Records r(SAMPLES, SAMPLES + "/gz_log");
		Launcher launcher(tmp.path());
		QSignalSpy done(&r, &Records::jobFinished);
		const QString folder = tmp.path() + "/ozetsiz";
		QVERIFY(QDir(tmp.path()).mkpath("ozetsiz"));
		const QStringList lines = {
			"echo 'Kayıt: " + folder + "'; echo 'UYARI: özet yazılamadı:'; echo 'KeyError: t_sim'; "
			"echo 'Kayıtlar yerinde; özeti sonra yeniden yazmak için: sim_ozet ozetsiz'",
			"echo 'Kayıt başlamadan durduruldu; klasör silindi.'",
		};

		for (const QString &line : lines) {
			const qint64 pid = launcher.start("sim_kayit", "bash", {"-c", line});
			r.watchJob("sim_kayit", pid, launcher.lastLog());
			const int before = done.count();
			QTRY_COMPARE_WITH_TIMEOUT(done.count(), before + 1, 10000);
		}

		QVERIFY(!done[0][1].toBool());
		QVERIFY2(done[0][2].toString().contains("özet yazılamadı") && !done[0][2].toString().contains("yarıda"),
			 qPrintable(done[0][2].toString()));
		QVERIFY(!done[1][1].toBool());
		QVERIFY2(done[1][2].toString().contains("başlamadan durduruldu") && !done[1][2].toString().contains("yarıda"),
			 qPrintable(done[1][2].toString()));
	}

	// the chain's end is an error only when it ended by one (vision.zincir.ana): its fatal errors come while it opens,
	// before "Durdurmak için Ctrl+C."; a "HATA" line written while it ran (the record, the blocks: it went on) is not
	// why it ended, even as its last line before the closing summary: a chain stopped from a terminal with one in its
	// log ended well. A traceback after it ran is a crash. A long log's start is read too: that line is there.
	void aChainEndsWithAnErrorOnlyWhenOneEndedIt()
	{
		QTemporaryDir tmp;
		Records r(SAMPLES, SAMPLES + "/gz_log");
		Launcher launcher(tmp.path());
		QSignalSpy done(&r, &Records::jobFinished);
		const QString summary = "Zincir durdu: 120 kare işlendi, 0 kare atlandı, 118 AF_LOS gönderildi, 2 hatalı kare, 0 eski.";
		const QString ran = "Bloklar: algılayıcı v01_onnx\nKayıt: /k\nDurdurmak için Ctrl+C.\n";
		const QString lived = "HATA: kayıt yazılamıyor: disk dolu; kayıt durdu, zincir sürüyor\n"
				      "HATA: bloklar 1 s boyunca hata verdi: gönderim durdu (algilayici: x).\n";
		struct Log { QString start; int lines; QString end; bool ok; };
		const QList<Log> logs = {
			{ran + lived, 0, "\n" + summary + "\nKayıt klasörü: /k\n", true},
			{ran, 20000, lived + "\n" + summary + "\n", true}, // 20000 lines: the start is out of the last 64 KB
			{"UYARI: a\nHATA: Gazebo kamerasına abone olunamadı: /kamera\n\nZincir durdu: 0 kare işlendi\n", 0, "", false},
			{"HATA: tarif yok: deneme\n", 0, "", false},
			{ran + lived, 0, "\n" + summary + "\nTraceback (most recent call last):\n  File \"a.py\", line 1\nRuntimeError: x\n", false},
		};

		for (const Log &log : logs) {
			const qint64 pid = launcher.start("vision_zinciri", "bash", {"-c", "printf '%s' \"$1\"; for ((i = 0; i < $2; i++)); do "
							  "echo \"kare $i işlendi\"; done; printf '%s' \"$3\"", "x", log.start,
							  QString::number(log.lines), log.end});
			r.watchJob("vision_zinciri", pid, launcher.lastLog());
			const int before = done.count();
			QTRY_COMPARE_WITH_TIMEOUT(done.count(), before + 1, 10000);
			QVERIFY2(done.last()[1].toBool() == log.ok, qPrintable(log.start + "... -> " + done.last()[2].toString()));
		}

		QCOMPARE(done[2][2].toString(), QString("Gazebo kamerasına abone olunamadı: /kamera"));
		QCOMPARE(done[3][2].toString(), QString("tarif yok: deneme"));
	}

	// Qt 5.15 looked a bare program name up after the fork, under qgetenv's lock: with another thread inside qgetenv at
	// that moment the start never returned (a run of this test hung 21 min on 29.11, the window thread would freeze the
	// same way). Starts while a thread reads the environment all end; before the fix the first one hung.
	void startsWhileAnotherThreadReadsTheEnvironment()
	{
		QTemporaryDir tmp;
		std::atomic<bool> stop{false};
		std::atomic<int> started{0};
		std::thread reader([&stop] {
			while (!stop && !qgetenv("PATH").isEmpty()) {}
		});
		std::thread starter([&started, &tmp] {
			Launcher launcher(tmp.path());

			for (int i = 0; i < 200; ++i) {
				if (launcher.start("bos", "true") > 0) { started++; }
			}
		});
		QElapsedTimer t;
		t.start();

		while (started < 200 && t.elapsed() < 20000) { QTest::qWait(20); }

		const int done = started;
		stop = true;
		reader.join();
		const int stuck = done < 200 ? killStuckCopies() : 0;
		starter.join();
		QVERIFY2(done == 200, qPrintable(QString("%1 / 200 starts in 20 s, %2 stuck").arg(done).arg(stuck)));
	}

	// m06's sim_kayit writes the chain's whole recipe (its tarif.yaml's "tarif" part,
	// a map) into bloklar.vision_zinciri.tarif, not the recipe's name; the row still names the preset, not "—"
	void chainRecipeAsMap()
	{
		QTemporaryDir tmp;
		const QString dir = tmp.path() + "/denemeler/2026-12-01_21-15-25_af_deneme";
		QVERIFY(QDir().mkpath(dir));
		QFile card(dir + "/deneme.yaml");
		QVERIFY(card.open(QIODevice::WriteOnly | QIODevice::Text));
		card.write("deneme:\n  ad: af_deneme\n  durum: bitti\nbloklar:\n  yon_kaynagi: null\n  vision_zinciri:\n"
			   "    tarif:\n      ad: kusursuz\n      kip: golge\n      algilayici:\n        tur: kusursuz_kutu\n"
			   "    model:\n      dosya: null\n");
		card.close();
		Records r(tmp.path(), tmp.path() + "/gz_log");
		QVERIFY(waitLoaded(r));
		QCOMPARE(r.trials().size(), 1);
		QCOMPARE(r.trials()[0].toMap().value("preset").toString(), QString("kusursuz"));
	}

	// ozet.py writes af_log_analiz.txt even when the follow mode's analysis fails (the error text is in it); its
	// ozet.json then says "kurt_analizi": null. The file counts as an analysis only when the field names it; a record
	// from before the field (or a summary that cannot be read) is as before: the file's being there decides
	void followAnalysisOnlyWhenItSucceeded()
	{
		const auto shown = [](const QByteArray &summary, const QStringList &files) {
			return Records::trialRow("/x/2026-12-04_02-00-00_kuc", QVariantMap(), QString(), summary, files, 0)
			       .value("hasFollowAnalysis").toBool();
		};
		const QStringList with{"deneme.yaml", "ozet.json", "af_log_analiz.txt"}, without{"deneme.yaml", "ozet.json"};
		QVERIFY(shown("{\"deneme\": \"kuc\", \"kurt_analizi\": \"af_log_analiz.txt\"}", with));
		QVERIFY(!shown("{\"deneme\": \"kuc\", \"kurt_analizi\": \"af_log_analiz.txt\"}", without)); // the file is gone
		QVERIFY(shown("{\"deneme\": \"kuc\"}", with)); // an old record: no field
		QVERIFY(!shown("{\"deneme\": \"kuc\"}", without));
		QVERIFY(shown(QByteArray(), with));
		QVERIFY(shown("{bozuk", with));
		QVERIFY2(!shown("{\"deneme\": \"kuc\", \"kurt_analizi\": null}", with), "a failed analysis is offered");
		// the field's name since 23.12.2026
		QVERIFY(shown("{\"deneme\": \"kuc\", \"takip_analizi\": \"af_log_analiz.txt\"}", with));
		QVERIFY(!shown("{\"deneme\": \"kuc\", \"takip_analizi\": null}", with));
	}

	// the person's chosen speed in the list: the summary's for the route (m06 ozet.py person_speed),
	// else the card's for the whole recording (kayit.py speed_card); changed on the route: "değişti", the details in
	// its tip. A finished card of before 05.12 has neither: the route's own (the plugin knew no other); a recording
	// still running, or a card that cannot be read: "—"
	void personSpeed()
	{
		const auto row = [](const QVariantMap &card, const QByteArray &summary) {
			return Records::trialRow("/x/2026-12-06_12-00-00_hiz", card, QString(), summary, {"deneme.yaml", "ozet.json"}, 0);
		};
		const QVariantMap done{{"deneme", QVariantMap{{"durum", "bitti"}}}};
		QVariantMap changes = QVariantMap{{"secim", "değişti"}, {"degisimler", QVariantList{
			QVariantMap{{"t_sim", 12.0}, {"hiz_m_s", QVariant()}}, QVariantMap{{"t_sim", 30.5}, {"hiz_m_s", 3.5}}}}};
		QVariantMap card = done;
		card["sim"] = QVariantMap{{"insan_hizi", changes}};
		QVariantMap r = row(card, R"({"rota": {"insan_hizi": {"etiket": "3,5 m/s", "hiz_m_s": 3.5, "degisti": false}}})");
		QCOMPARE(r.value("personSpeed").toString(), QString("3,5 m/s")); // the route's, not the whole recording's
		QVERIFY(!r.value("personSpeedChanged").toBool());
		const QString label = QString::fromUtf8("değişti: rotadaki gibi → 3,5 m/s (rota başından 3,0 s sonra)");
		r = row(card, QString(R"({"rota": {"insan_hizi": {"etiket": "%1", "hiz_m_s": null, "degisti": true}}})").arg(label).toUtf8());
		QCOMPARE(r.value("personSpeed").toString(), QString::fromUtf8("değişti"));
		QVERIFY(r.value("personSpeedChanged").toBool());
		QVERIFY(r.value("personSpeedTip").toString().contains(label));
		// no summary: the card's, of the whole recording
		r = row(card, QByteArray());
		QCOMPARE(r.value("personSpeed").toString(), QString::fromUtf8("değişti"));
		QVERIFY(r.value("personSpeedChanged").toBool());
		QVERIFY2(r.value("personSpeedTip").toString().contains(QString::fromUtf8("rotadaki gibi → 3,5 m/s")),
			 qPrintable(r.value("personSpeedTip").toString()));
		card["sim"] = QVariantMap{{"insan_hizi", QVariantMap{{"secim", "1,4 m/s"}}}};
		QCOMPARE(row(card, QByteArray()).value("personSpeed").toString(), QString("1,4 m/s"));
		// a summary of before 05.12 (no rota.insan_hizi): the card's
		QCOMPARE(row(card, R"({"genel": {}})").value("personSpeed").toString(), QString("1,4 m/s"));
		// a finished card of before 05.12, a recording still running, no card
		QCOMPARE(row(done, QByteArray()).value("personSpeed").toString(), QString("rotadaki gibi"));
		const QVariantMap running{{"deneme", QVariantMap{{"durum", QString::fromUtf8("kayıt sürüyor")}}}};
		QCOMPARE(row(running, QByteArray()).value("personSpeed").toString(), QString::fromUtf8("—"));
		QCOMPARE(row(QVariantMap(), QByteArray()).value("personSpeed").toString(), QString::fromUtf8("—"));
	}

	void cleanName()
	{
		// the same rule as sim_kayit's (Autopilot tez/sim/deneme_klasoru.py, clean_name): the name shown is the folder's
		QCOMPARE(Records::cleanName(" coco onnx/ş "), QString("coco_onnx_s"));
		QCOMPARE(Records::cleanName(QString::fromUtf8("yürüyüş")), QString("yuruyus"));
		QCOMPARE(Records::cleanName(QString::fromUtf8("ÇĞİÖŞÜ çğıöşü")), QString("CGIOSU_cgiosu"));
		QCOMPARE(Records::cleanName(QString::fromUtf8("yu\u0308ru\u0308yu\u0308s\u0327")), QString("yuruyus")); // letters in two parts
		QCOMPARE(Records::cleanName("a  / .b"), QString("a_b"));
		QCOMPARE(Records::cleanName("_deneme_"), QString("deneme"));
		QCOMPARE(Records::cleanName(" ?! "), QString());
		QCOMPARE(Records::cleanName("ft-hizli_2"), QString("ft-hizli_2"));
		// a leading "-" would make sim_kayit read the name as its own option (-h: help, no recording)
		QCOMPARE(Records::cleanName("-hizli"), QString("hizli"));
		QCOMPARE(Records::cleanName("--x"), QString("x"));
	}
};

QTEST_GUILESS_MAIN(TestRecords)
#include "test_records.moc"
