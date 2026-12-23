// One interface at a time on a status port; a killed one leaves nothing that keeps the next from opening.
#include "single_instance.h"

#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QtTest>

#include <QElapsedTimer>

#include <csignal>
#include <poll.h>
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
	// the child holds the name and says so; told to close, it lets the name go 0.5 s later, while the next one waits
	int ready[2], go[2];
	QVERIFY(pipe(ready) == 0 && pipe(go) == 0);
	const pid_t child = fork();

	if (child == 0) {
		SingleInstance held(PORT, 0);
		const char c = held.alreadyOpen() ? 'x' : 'a';
		(void)!write(ready[1], &c, 1);
		char g = 0;
		(void)!read(go[0], &g, 1);
		usleep(500000);
		_exit(0);
	}

	pollfd wait{ready[0], POLLIN, 0};
	char c = 0;
	const bool told = poll(&wait, 1, 10000) == 1 && read(ready[0], &c, 1) == 1;
	const auto end = [&] { kill(child, SIGKILL); waitpid(child, nullptr, 0); };

	if (!told || c != 'a') { end(); QFAIL(told ? "the child found the name taken" : "the child did not take the name in 10 s"); }

	QVERIFY2(SingleInstance(PORT, 0).alreadyOpen(), "the child holds the name");
	QElapsedTimer waited;
	waited.start();
	(void)!write(go[1], "g", 1);
	const bool open = SingleInstance(PORT, 3000).alreadyOpen();
	const qint64 ms = waited.elapsed();
	waitpid(child, nullptr, 0);
	QVERIFY2(!open, "the closing one was not waited for");
	QVERIFY2(ms >= 400, qPrintable(QStringLiteral("it took the name after %1 ms, before the child let it go").arg(ms)));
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
