// One interface at a time on a status port; a killed one leaves nothing that keeps the next from opening.
#include "single_instance.h"

#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QtTest>

#include <csignal>
#include <sys/wait.h>
#include <unistd.h>

class TestSingleInstance : public QObject
{
	Q_OBJECT

private slots:
	void oneOnAPort();
	void anotherPortIsFree();
	void aKilledOneIsForgotten();
	void aClosingOneIsWaitedFor();
	void theWindowClosesWithItsButton();
};

static const int PORT = 100000 + int(getpid()); // no real port: no interface, no other test has it

void TestSingleInstance::oneOnAPort()
{
	SingleInstance first(PORT, 0);
	QVERIFY(!first.alreadyOpen());
	QVERIFY(SingleInstance(PORT, 0).alreadyOpen());
}

void TestSingleInstance::anotherPortIsFree()
{
	SingleInstance first(PORT, 0);
	QVERIFY(!SingleInstance(PORT + 1, 0).alreadyOpen());
}

void TestSingleInstance::aKilledOneIsForgotten()
{
	int ready[2];
	QVERIFY(pipe(ready) == 0);
	const pid_t child = fork();

	if (child == 0) {
		SingleInstance held(PORT, 0);
		const char c = held.alreadyOpen() ? 'x' : 'a';
		(void)!write(ready[1], &c, 1);
		pause();
		_exit(0);
	}

	char c = 0;
	QCOMPARE(read(ready[0], &c, 1), ssize_t(1));
	QCOMPARE(c, 'a');
	QVERIFY(SingleInstance(PORT, 0).alreadyOpen());
	kill(child, SIGKILL);
	waitpid(child, nullptr, 0);
	QVERIFY(!SingleInstance(PORT, 0).alreadyOpen());
}

void TestSingleInstance::aClosingOneIsWaitedFor()
{
	const pid_t child = fork();

	if (child == 0) {
		SingleInstance held(PORT, 0);
		usleep(800000);
		_exit(0);
	}

	QTest::qWait(300);
	QVERIFY(!SingleInstance(PORT, 3000).alreadyOpen());
	waitpid(child, nullptr, 0);
}

void TestSingleInstance::theWindowClosesWithItsButton()
{
	QQmlApplicationEngine engine;
	engine.load(QUrl::fromLocalFile(AF_TEST_DATA "/../../qml/AlreadyOpen.qml"));
	QCOMPARE(engine.rootObjects().size(), 1);
	auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
	QVERIFY(window && QTest::qWaitForWindowExposed(window));
	window->grabWindow().save("arayuz_zaten_acik.png");
	auto *button = window->findChild<QQuickItem *>("already_open_ok");
	QVERIFY(button);
	QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, button->mapToScene({10, 10}).toPoint());
	QTRY_VERIFY(!window->isVisible());
}

QTEST_MAIN(TestSingleInstance)
#include "test_single_instance.moc"
