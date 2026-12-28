// Task group 12: the interface's scale and its smallest window with one and with several screens.
#include "ui_scale.h"

#include <QScopeGuard>
#include <QtTest/QtTest>

class TestUiScale : public QObject
{
	Q_OBJECT

private slots:
	void oneScreenIsAsBefore();
	void ofSeveralTheSmallestDecides();
	void thePanelsAreLeftOutOnce();
	void theSmallestWindowFollowsItsScreen();
	void aScreenTooSmallForAWindowIsLeftOut();
	void itReopensAtMostOnce();
	void aReopenedOneKnowsIt();
};

namespace
{
int largest(const QList<QSize> &screens, const QList<QSize> &available)
{
	return UiScale::largestFor(UiScale::roomFor(screens, available));
}

QSize smallest(int percent, int screens, const QSize &own, const QSize &desktop)
{
	UiScale::Choice c;
	c.percent = percent;
	const UiScale scale(c, QString(), true);
	const QSize room = scale.windowRoom(screens, QSizeF(own) * 100 / percent, QSizeF(desktop) * 100 / percent);
	return room.boundedTo(QSize(UiScale::kMinWidth, UiScale::kMinHeight)) * percent / 100; // as main.qml's minimumWidth, Height
}
}

void TestUiScale::oneScreenIsAsBefore()
{
	// the measured ones: with the dock, without, 1366 × 768 with the dock
	QCOMPARE(largest({{1920, 1080}}, {{1854, 1048}}), 130);
	QCOMPARE(largest({{1920, 1080}}, {{1920, 1048}}), 135);
	QCOMPARE(largest({{1366, 768}}, {{1300, 736}}), 90);
	QCOMPARE(smallest(100, 1, {1920, 1080}, {1854, 1048}), QSize(1380, 724));
	QCOMPARE(smallest(100, 1, {1366, 768}, {1300, 736}), QSize(1296, 696));
}

void TestUiScale::ofSeveralTheSmallestDecides()
{
	// several screens: Qt gives each whole; the order (which one is the primary) does not matter
	const QSize big(1920, 1080), small(1366, 768);
	QCOMPARE(largest({big, small}, {big, small}), 90);
	QCOMPARE(largest({small, big}, {small, big}), 90);
	QCOMPARE(largest({big, big}, {big, big}), 130);
	QCOMPARE(largest({{1280, 720}, big}, {{1280, 720}, big}), 85);
	QCOMPARE(largest({big, {3840, 2160}}, {big, {3840, 2160}}), 130);
}

void TestUiScale::thePanelsAreLeftOutOnce()
{
	// a platform that does know the panels of each screen: not left out a second time
	QCOMPARE(UiScale::roomFor({{1920, 1080}, {1920, 1080}}, {{1800, 1000}, {1920, 1080}}), QSize(1800, 1000));
}

void TestUiScale::theSmallestWindowFollowsItsScreen()
{
	const QSize both(3286, 1080); // 1920 × 1080 and 1366 × 768 side by side, as Screen.desktopAvailable… gives them

	for (const int percent : {50, 90, 100, 135, 200}) {
		const QSize s = smallest(percent, 2, {1366, 768}, both);
		QVERIFY2(s.width() <= 1300 && s.height() + 37 <= 736, qPrintable(QString("%1: %2x%3").arg(percent).arg(s.width()).arg(s.height())));
	}

	QCOMPARE(smallest(90, 2, {1366, 768}, both), QSize(1242, 652)); // the whole layout fits at the scale chosen for it
	QCOMPARE(smallest(100, 2, {1920, 1080}, both), QSize(1380, 724));
}

void TestUiScale::aScreenTooSmallForAWindowIsLeftOut()
{
	// an output that reports almost nothing decides nothing, and no room is negative
	QCOMPARE(UiScale::roomFor({{1920, 1080}, {64, 768}}, {{1920, 1080}, {64, 768}}), QSize(1848, 1048));
	QCOMPARE(UiScale::roomFor({{1366, 20}, {1920, 1080}}, {{1366, 20}, {1920, 1080}}), QSize(1848, 1048));
	QVERIFY(UiScale::roomFor({{64, 20}, {0, 0}}, {{64, 20}, {0, 0}}).isEmpty());
}

void TestUiScale::itReopensAtMostOnce()
{
	// a start that came from a reopening never reopens again; a room it could not be told is no reason to reopen. Were it
	// to reopen, this test program would start again with a test function it does not have, and fail
	const QList<QByteArray> arguments{"test_ui_scale", "yeniden_acildi"};
	char name[] = "x", option[] = "--olcek", percent[] = "200";
	char *argv[] = {name, option, percent};
	qunsetenv("QT_SCALE_FACTOR");
	const auto given = qScopeGuard([] { qunsetenv("QT_SCALE_FACTOR"); qunsetenv("AUTO_FOLLOW_EKRAN"); });

	for (const QSize &room : {QSize(1300, 736), QSize(60, 40), QSize(1, 1)}) {
		qputenv("AUTO_FOLLOW_EKRAN", QByteArray::number(room.width()) + 'x' + QByteArray::number(room.height()));
		const UiScale::Choice second = UiScale::prepare(3, argv);
		qunsetenv("QT_SCALE_FACTOR");
		QVERIFY(second.largest > 0 && second.percent == UiScale::largestFor(room));
		UiScale::reopenToFit(second, room, arguments);
	}

	const UiScale::Choice first = UiScale::prepare(3, argv);
	qunsetenv("QT_SCALE_FACTOR");
	QCOMPARE(first.percent, 200);

	for (const QSize &room : {QSize(-8, 736), QSize(1300, -12), QSize(0, 0), QSize()}) {
		UiScale::reopenToFit(first, room, arguments);
		QVERIFY(!qEnvironmentVariableIsSet("AUTO_FOLLOW_EKRAN"));
	}
}

// opened by "Uygula": the interface knows that the same session goes on, and does not pass that on to its programs
void TestUiScale::aReopenedOneKnowsIt()
{
	char name[] = "x", option[] = "--olcek", percent[] = "100";
	char *argv[] = {name, option, percent};
	const auto given = qScopeGuard([] { qunsetenv("QT_SCALE_FACTOR"); qunsetenv("AUTO_FOLLOW_YENIDEN_ACILDI"); });
	qunsetenv("AUTO_FOLLOW_YENIDEN_ACILDI");
	QVERIFY(!UiScale::prepare(3, argv).reopened);
	qputenv("AUTO_FOLLOW_YENIDEN_ACILDI", "1");
	const UiScale::Choice choice = UiScale::prepare(3, argv);
	QVERIFY(choice.reopened);
	QVERIFY(!qEnvironmentVariableIsSet("AUTO_FOLLOW_YENIDEN_ACILDI"));
	QVERIFY(UiScale(choice, "/bin/true", true).reopened());

	// a scale of the user's own variable is read another way: the same answer
	qputenv("AUTO_FOLLOW_YENIDEN_ACILDI", "1");
	qputenv("QT_SCALE_FACTOR", "1.25");
	QVERIFY(UiScale::prepare(1, argv).reopened);
}

QTEST_GUILESS_MAIN(TestUiScale)
#include "test_ui_scale.moc"
