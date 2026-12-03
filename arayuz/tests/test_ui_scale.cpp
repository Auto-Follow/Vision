// Task group 12 (kon, 04.12; r11's O2): the interface's scale and its smallest window with one and with several screens.
#include "ui_scale.h"

#include <QtTest/QtTest>

class TestUiScale : public QObject
{
	Q_OBJECT

private slots:
	void oneScreenIsAsBefore();
	void ofSeveralTheSmallestDecides();
	void thePanelsAreLeftOutOnce();
	void theSmallestWindowFollowsItsScreen();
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
	// olc's measured ones: with the dock, without, 1366 × 768 with the dock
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

QTEST_GUILESS_MAIN(TestUiScale)
#include "test_ui_scale.moc"
