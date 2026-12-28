// The two repositories' versions on the Kurulum page, read from made-up git repositories (make_tag_repos.sh).
#include "repo_versions.h"

#include <QDir>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class TestRepoVersions : public QObject
{
	Q_OBJECT

private slots:
	void tags_data();
	void tags();
	void folderWithoutARepositoryOfItsOwn();
	void askedTwiceAndDestroyedWhileRunning();

private:
	static void make(const QString &folder, const QString &kind)
	{
		QCOMPARE(QProcess::execute("bash", {AF_TESTS "/make_tag_repos.sh", AF_TESTS "/samples/autopilot", folder, kind}), 0);
	}
	static void read(RepoVersions &versions, const QString &autopilot, const QString &vision)
	{
		versions.read(autopilot, vision);
		QTRY_VERIFY_WITH_TIMEOUT(!versions.running() && !versions.finishedAt().isEmpty(), 10000);
	}
};

void TestRepoVersions::tags_data()
{
	QTest::addColumn<int>("level");
	QTest::addColumn<QString>("text");
	QTest::newRow("ayni") << 0 << "iki repo da tez-deneme-2 etiketinde ✓";
	QTest::newRow("ilerde") << 1 << "iki repoda da son etiket tez-deneme-2; ondan sonra Autopilot'ta 1, Vision'da 1 commit var";
	QTest::newRow("farkli") << 2 << "iki repo farklı etikette: Autopilot tez-deneme-1 + 2 commit, Vision tez-deneme-2. Bir deneme için ikisini aynı etikete al";
	QTest::newRow("etiketsiz") << 1 << "iki repoda da tez-* etiketi yok";
	QTest::newRow("eksik") << 2 << "Autopilot'ta tez-* etiketi yok, Vision'da tez-deneme-2 var; Autopilot'ta: git fetch --tags";
}

void TestRepoVersions::tags()
{
	QFETCH(int, level);
	QFETCH(QString, text);
	QTemporaryDir folder;
	make(folder.path() + "/r", QTest::currentDataTag());
	RepoVersions versions;
	read(versions, folder.path() + "/r/autopilot", folder.path() + "/r/vision");
	QCOMPARE(versions.tagLine().value("text").toString(), text);
	QCOMPARE(versions.tagLine().value("level").toInt(), level);
	QCOMPARE(versions.vision().value("branch").toString(), QString("deney/ekip-denemesi"));
	QCOMPARE(versions.vision().value("commit").toString().size(), 7);
	QCOMPARE(versions.vision().value("path").toString(), folder.path() + "/r/vision");
	QVERIFY(versions.vision().value("error").toString().isEmpty());
}

// Vision lies inside the umbrella repository: without its own .git the umbrella's commit is not Vision's
void TestRepoVersions::folderWithoutARepositoryOfItsOwn()
{
	QTemporaryDir folder;
	make(folder.path() + "/r", "ayni");
	QVERIFY(QDir(folder.path() + "/r/autopilot").mkpath("Vision"));
	RepoVersions versions;
	read(versions, folder.path() + "/r/autopilot", folder.path() + "/r/autopilot/Vision");
	QCOMPARE(versions.vision().value("error").toString(), QString("git deposu değil"));
	QCOMPARE(versions.tagLine().value("text").toString(), QString("etiketler karşılaştırılamadı (Vision: git deposu değil)"));
	read(versions, folder.path() + "/r/yok", folder.path() + "/r/vision");
	QCOMPARE(versions.autopilot().value("error").toString(), QString("klasör yok"));
	QVERIFY(versions.vision().value("error").toString().isEmpty());
}

void TestRepoVersions::askedTwiceAndDestroyedWhileRunning()
{
	QTemporaryDir folder;
	make(folder.path() + "/r", "ayni");
	auto *versions = new RepoVersions;
	QSignalSpy changed(versions, &RepoVersions::changed);
	versions->read(folder.path() + "/r/autopilot", folder.path() + "/r/vision");
	versions->read("/yok", "/yok"); // one is running: ignored
	QCOMPARE(changed.count(), 1);
	QCOMPARE(versions->vision().value("path").toString(), folder.path() + "/r/vision");
	delete versions;
}

QTEST_GUILESS_MAIN(TestRepoVersions)
#include "test_repo_versions.moc"
