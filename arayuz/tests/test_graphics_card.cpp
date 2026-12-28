// Which graphics card draws the sim (graphics_card.h): stand-in ekran_karti.py programs in a temporary folder.
#include "graphics_card.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

class TestGraphicsCard : public QObject
{
	Q_OBJECT

	QTemporaryDir _dir;

	// an ekran_karti.py that adds a line to "asked" at every question, then does `body`
	void program(const QByteArray &body)
	{
		QDir().mkpath(_dir.path() + "/tez/sim");
		QFile::remove(_dir.path() + "/asked");
		QFile f(_dir.path() + "/tez/sim/ekran_karti.py");
		QVERIFY(f.open(QIODevice::WriteOnly));
		f.write("import json, sys, time\nasked = '" + _dir.path().toUtf8() + "/asked'\nopen(asked, 'a').write('x')\n"
			"n = len(open(asked).read())\n"
			"def say(durum, kart, neden): print(json.dumps(dict(durum=durum, kart=kart, neden=neden)))\n"
			"assert sys.argv[1:] == ['--json']\n" + body);
	}
	int asked() const
	{
		QFile f(_dir.path() + "/asked");
		return f.open(QIODevice::ReadOnly) ? f.readAll().size() : 0;
	}

private slots:
	void theCardIsToldOnce()
	{
		program("say('zayif', 'AMD Radeon Graphics', 'güçlü kart istendi')\n");
		GraphicsCard card(nullptr, 20);
		card.ask(_dir.path());
		QTRY_COMPARE(card.state(), QString("zayif"));
		QCOMPARE(card.name(), QString("AMD Radeon Graphics"));
		QCOMPARE(card.reason(), QString("güçlü kart istendi"));
		QTest::qWait(150);
		QCOMPARE(asked(), 1);
	}

	void aCardNotKnownYetIsAskedAgain()
	{
		program("say('iyi', 'AMD Radeon RX 6600M', 'ayrı ekran kartı') if n >= 3 else say('bilinmiyor', None, 'henüz yok')\n");
		GraphicsCard card(nullptr, 20);
		QSignalSpy told(&card, &GraphicsCard::changed);
		card.ask(_dir.path());
		QTRY_COMPARE(card.state(), QString("iyi"));
		QCOMPARE(asked(), 3);
		QCOMPARE(told.count(), 1); // "bilinmiyor" was not told on the way
	}

	void neverKnownIsToldInTheEnd()
	{
		program("say('bilinmiyor', None, 'henüz yok')\n");
		GraphicsCard card(nullptr, 5);
		card.ask(_dir.path());
		QTRY_COMPARE_WITH_TIMEOUT(card.state(), QString("bilinmiyor"), 10000);
		QCOMPARE(asked(), 10);
		QVERIFY(card.name().isEmpty());
	}

	void anOldAutopilotAndABrokenProgramTellNothing()
	{
		GraphicsCard card(nullptr, 5);
		card.ask("/yok");
		QTest::qWait(50);
		QVERIFY(card.state().isEmpty());
		program("raise SystemExit('bozuk')\n");
		card.ask(_dir.path());
		QTRY_COMPARE_WITH_TIMEOUT(asked(), 10, 10000);
		QTest::qWait(100);
		QVERIFY(card.state().isEmpty());
	}

	void theAnswerOfASimThatClosedIsDropped()
	{
		program("time.sleep(0.3)\nsay('zayif', 'eski simin kartı', '')\n");
		GraphicsCard card(nullptr, 20);
		card.ask(_dir.path());
		QTRY_COMPARE(asked(), 1);
		card.clear();
		QTest::qWait(600);
		QVERIFY(card.state().isEmpty());
	}
};

QTEST_GUILESS_MAIN(TestGraphicsCard)
#include "test_graphics_card.moc"
