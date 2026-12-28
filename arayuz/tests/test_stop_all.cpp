// The easy shutdown's rules (spec 1's 05.12 item), with a made-up clock: what each purpose stops and in
// which order (the recording before the chain, the chain before PX4, PX4 before Gazebo and the sim's helpers), a step
// that does not stop in its time gets SIGTERM and is given up later while the next steps go on, Simi kapat and the
// opening's question leave a chain that plays a recorded trial, the opening asks only without PX4. SignalWatch: the
// three signals reach the window thread one by one, SIGPIPE no longer ends the program, the default actions come back.
// The whole interface with real stand-in processes: the scenario_stop_* tests (samples/bin/kapatma).
#include "signal_watch.h"
#include "stop_all.h"

#include <QSignalSpy>
#include <QtTest/QtTest>

#include <csignal>

#include <unistd.h>

using Facts = StopPlan::Facts;
using Action = StopPlan::Action;

class TestStopAll : public QObject
{
	Q_OBJECT

private slots:
	void whatEachPurposeStops();
	void theOpeningsQuestion();
	void aPlaybackBesideALiveChainStays();
	void inOrderOneAfterTheOther();
	void sigtermAfterItsTime();
	void theRecordingNeverGetsSigterm();
	void aSecondSignal();
	void gazeboByTheOrphanRule();
	void goneMeanwhile();
	void signalsReachTheWindowThread();
	void aClosedPipeDoesNotEndTheProgram();
};

namespace
{
Facts everything()
{
	Facts f;
	f.recording = true;
	f.chain = true;
	f.px4 = true;
	f.gazebo = true;
	f.helpers = 3;
	return f;
}

QStringList states(const StopPlan &plan)
{
	QStringList list;

	for (const auto &s : plan.steps()) { list << s.id + "=" + QString::number(int(s.state)); }

	return list;
}
}

void TestStopAll::whatEachPurposeStops()
{
	const QStringList all{"kayit", "zincir", "px4", "gazebo", "yardimcilar"};
	QCOMPARE(StopPlan::stepsFor(StopPlan::SimClose, everything()), all);
	QCOMPARE(StopPlan::stepsFor(StopPlan::AppClose, everything()), all);
	QCOMPARE(StopPlan::stepsFor(StopPlan::AppClose, Facts{}), QStringList());

	// a chain that plays a recorded trial: Simi kapat leaves it, closing the interface stops it
	Facts replay = everything();
	replay.chainReplay = true;
	QVERIFY(!StopPlan::stepsFor(StopPlan::SimClose, replay).contains("zincir"));
	QVERIFY(StopPlan::stepsFor(StopPlan::AppClose, replay).contains("zincir"));

	// PX4 alone: its Gazebo is waited for too (it may come into sight a scan later)
	Facts px4;
	px4.px4 = true;
	QCOMPARE(StopPlan::stepsFor(StopPlan::SimClose, px4), QStringList({"px4", "gazebo"}));

	// the opening's Durdur stops nothing once a PX4 came after the question: what it listed belongs to a live sim
	Facts later = everything();
	QCOMPARE(StopPlan::stepsFor(StopPlan::Leftovers, later), QStringList());
	later.px4 = false;
	QCOMPARE(StopPlan::stepsFor(StopPlan::Leftovers, later), QStringList({"kayit", "zincir", "gazebo", "yardimcilar"}));
}

void TestStopAll::theOpeningsQuestion()
{
	Facts f;
	QVERIFY(!StopPlan::leftovers(f));                 // nothing runs
	f.chain = true;
	QVERIFY(StopPlan::leftovers(f));                  // a chain fed by a sim that is gone
	f.chainReplay = true;
	QVERIFY(!StopPlan::leftovers(f));                 // a playback needs no sim
	f.helpers = 1;
	QVERIFY(StopPlan::leftovers(f));
	f.helpers = 0;
	f.recording = true;
	QVERIFY(StopPlan::leftovers(f));
	f.px4 = true;
	QVERIFY(!StopPlan::leftovers(f));                 // PX4 runs: as before, not asked
	Facts gazebo;
	gazebo.gazebo = true;
	QVERIFY(!StopPlan::leftovers(gazebo));            // a Gazebo alone: OrphanWatch's warning, as before
}

// a chain fed by the sim and one that plays a trial: Simi kapat's step is over when only the playback is left; closing the
// interface waits for both
void TestStopAll::aPlaybackBesideALiveChainStays()
{
	Facts f;
	f.chain = f.px4 = true;
	StopPlan sim, app;
	QCOMPARE(sim.begin(StopPlan::SimClose, f, 0).last(), (Action{"interrupt", "zincir"}));
	QCOMPARE(app.begin(StopPlan::AppClose, f, 0).last(), (Action{"interrupt", "zincir"}));
	f.chainReplay = true;                             // the live one is gone
	QCOMPARE(sim.tick(f, 250), QList<Action>({{"interrupt", "px4"}}));
	QCOMPARE(app.tick(f, 250), QList<Action>());
	f.chain = false;
	QCOMPARE(app.tick(f, 500), QList<Action>({{"interrupt", "px4"}}));
}

void TestStopAll::inOrderOneAfterTheOther()
{
	StopPlan plan;
	Facts f = everything();
	double now = 1000;
	// the sim becomes ours (OrphanWatch closes its Gazebo), the recording alone gets Ctrl+C
	QCOMPARE(plan.begin(StopPlan::AppClose, f, now), QList<Action>({{"own_sim", "gazebo"}, {"interrupt", "kayit"}}));
	QVERIFY(plan.active());

	// the recording writes its summary for 30 s: nothing else is touched meanwhile
	for (now = 1250; now < 31000; now += 250) { QCOMPARE(plan.tick(f, now), QList<Action>()); }

	f.recording = false;
	QCOMPARE(plan.tick(f, now), QList<Action>({{"interrupt", "zincir"}}));
	f.chain = false;
	QCOMPARE(plan.tick(f, now += 250), QList<Action>({{"interrupt", "px4"}}));
	QCOMPARE(plan.tick(f, now += 250), QList<Action>());
	// PX4 gone: Gazebo by OrphanWatch's rule, the helpers' Ctrl+C at the same moment
	f.px4 = false;
	QCOMPARE(plan.tick(f, now += 250), QList<Action>({{"own_sim", "gazebo"}, {"interrupt", "yardimcilar"}}));
	f.helpers = 0;
	QVERIFY(plan.tick(f, now += 250).isEmpty());
	QVERIFY(plan.active());                           // Gazebo still runs
	f.gazebo = false;
	QVERIFY(plan.tick(f, now += 250).isEmpty());
	QVERIFY(!plan.active());
	QVERIFY(!plan.failed());
	QCOMPARE(states(plan), QStringList({"kayit=3", "zincir=3", "px4=3", "gazebo=3", "yardimcilar=3"}));
}

void TestStopAll::sigtermAfterItsTime()
{
	StopPlan plan;
	Facts f;
	f.chain = true;
	f.px4 = true;
	double now = 0;
	plan.begin(StopPlan::AppClose, f, now);

	// the chain does not stop on Ctrl+C: SIGTERM after 5 s, and PX4 still waits
	while ((now += 250) < StopPlan::CHAIN_WAIT_MS) { QVERIFY(plan.tick(f, now).isEmpty()); }

	QCOMPARE(plan.tick(f, now), QList<Action>({{"terminate", "zincir"}}));
	QCOMPARE(plan.steps()[0].state, StopPlan::Terminating);

	// nor on SIGTERM: given up 5 s later, and PX4 gets its Ctrl+C at that moment
	while ((now += 250) < StopPlan::CHAIN_WAIT_MS + StopPlan::TERM_WAIT_MS) { QVERIFY(plan.tick(f, now).isEmpty()); }

	QCOMPARE(plan.tick(f, now), QList<Action>({{"interrupt", "px4"}}));
	QCOMPARE(plan.steps()[0].state, StopPlan::Failed);
	QVERIFY(plan.failed());
	f.px4 = false;
	plan.tick(f, now += 250);
	f.gazebo = false;
	plan.tick(f, now += 250);
	QVERIFY(!plan.active());                          // over, with a step that did not stop
	QVERIFY(plan.failed());

	QVERIFY(StopPlan::waitOf("px4") > StopPlan::waitOf("zincir"));
}

void TestStopAll::theRecordingNeverGetsSigterm()
{
	// sim_kayit ignores SIGTERM while it ends and a killed one leaves half a summary: only Ctrl+C, then it is waited
	// for RECORD_WAIT_MS (five px4-* commands of up to 20 s, and the summary); after that the next steps go on
	StopPlan plan;
	Facts f;
	f.recording = true;
	f.px4 = true;
	double now = 0;
	QCOMPARE(plan.begin(StopPlan::AppClose, f, now), QList<Action>({{"own_sim", "gazebo"}, {"interrupt", "kayit"}}));
	QCOMPARE(StopPlan::RECORD_WAIT_MS, 120000.0);

	while ((now += 250) < StopPlan::RECORD_WAIT_MS) { QVERIFY(plan.tick(f, now).isEmpty()); }

	QCOMPARE(plan.tick(f, now), QList<Action>({{"interrupt", "px4"}}));
	QCOMPARE(plan.steps()[0].state, StopPlan::Failed);
	QCOMPARE(plan.steps()[0].termMs, -1.0);
}

void TestStopAll::aSecondSignal()
{
	// a closed terminal sends two SIGHUPs 0.3 ms apart: neither the second SIGHUP nor a signal within SECOND_MIN_MS
	// ends the interface at once; a later SIGINT (Ctrl+C again) or SIGTERM does
	QVERIFY(!SignalWatch::endsAtOnce(SIGHUP, 0));
	QVERIFY(!SignalWatch::endsAtOnce(SIGHUP, 5000));
	QVERIFY(!SignalWatch::endsAtOnce(SIGINT, 0));
	QVERIFY(!SignalWatch::endsAtOnce(SIGTERM, SignalWatch::SECOND_MIN_MS - 1));
	QVERIFY(SignalWatch::endsAtOnce(SIGINT, SignalWatch::SECOND_MIN_MS));
	QVERIFY(SignalWatch::endsAtOnce(SIGTERM, 1000));

	SignalWatch watch;
	QSignalSpy spy(&watch, &SignalWatch::arrived);
	QCOMPARE(watch.sinceFirstMs(), qint64(-1));
	QCOMPARE(::raise(SIGHUP), 0);
	QCOMPARE(::raise(SIGHUP), 0);
	QTRY_COMPARE(spy.count(), 2);
	QVERIFY(watch.sinceFirstMs() >= 0 && watch.sinceFirstMs() < SignalWatch::SECOND_MIN_MS);
}

void TestStopAll::gazeboByTheOrphanRule()
{
	// OrphanWatch: Ctrl+C 5 s after PX4, SIGTERM 5 s later; the plan never signals Gazebo itself, it gives up only after
	// that rule had its time
	StopPlan plan;
	Facts f;
	f.gazebo = true;
	double now = 0;
	QCOMPARE(plan.begin(StopPlan::SimClose, f, now), QList<Action>({{"own_sim", "gazebo"}}));

	while ((now += 250) < StopPlan::GAZEBO_WAIT_MS) {
		QVERIFY(plan.tick(f, now).isEmpty());
		QVERIFY(plan.active());
	}

	QVERIFY(StopPlan::GAZEBO_WAIT_MS > OrphanWatch::OWN_WAIT_MS + OrphanWatch::TERM_WAIT_MS);
	plan.tick(f, now);
	QVERIFY(!plan.active());
	QVERIFY(plan.failed());
}

void TestStopAll::goneMeanwhile()
{
	// what stopped by itself before its turn (the helpers with the sim, a chain stopped by hand) is just over
	StopPlan plan;
	Facts f = everything();
	plan.begin(StopPlan::SimClose, f, 0);
	f = Facts{};
	QVERIFY(plan.tick(f, 250).isEmpty());
	QVERIFY(!plan.active());
	QVERIFY(!plan.failed());
}

void TestStopAll::signalsReachTheWindowThread()
{
	{
		SignalWatch watch;
		QSignalSpy spy(&watch, &SignalWatch::arrived);
		QCOMPARE(::raise(SIGHUP), 0);                 // without the watch: the end of this test
		QTRY_COMPARE(spy.count(), 1);
		QCOMPARE(spy[0][0].toInt(), int(SIGHUP));
		QCOMPARE(spy[0][1].toInt(), 1);
		QCOMPARE(::raise(SIGTERM), 0);
		QCOMPARE(::raise(SIGINT), 0);
		QTRY_COMPARE(spy.count(), 3);
		QCOMPARE(spy[1][0].toInt(), int(SIGTERM));
		QCOMPARE(spy[2][0].toInt(), int(SIGINT));
		QCOMPARE(spy[2][1].toInt(), 3);
		QCOMPARE(watch.count(), 3);
		QCOMPARE(SignalWatch::name(SIGHUP), QString("SIGHUP"));
	}

	// gone: the default actions again
	for (int s : {SIGHUP, SIGINT, SIGTERM, SIGPIPE}) {
		struct sigaction now {};
		QCOMPARE(::sigaction(s, nullptr, &now), 0);
		QVERIFY2(now.sa_handler == SIG_DFL, qPrintable(QString::number(s)));
	}
}

void TestStopAll::aClosedPipeDoesNotEndTheProgram()
{
	// after SIGHUP the interface's stdout may be a pipe nobody reads: the write fails, the program goes on
	SignalWatch watch;
	int fds[2];
	QCOMPARE(::pipe(fds), 0);
	::close(fds[0]);
	errno = 0;
	QCOMPARE(::write(fds[1], "x", 1), ssize_t(-1));
	QCOMPARE(errno, EPIPE);
	::close(fds[1]);

	// a program the interface starts does not inherit an ignored SIGPIPE: a handler is reset by exec, SIG_IGN is not
	struct sigaction now {};
	QCOMPARE(::sigaction(SIGPIPE, nullptr, &now), 0);
	QVERIFY(now.sa_handler != SIG_IGN && now.sa_handler != SIG_DFL);
}

QTEST_GUILESS_MAIN(TestStopAll)
#include "test_stop_all.moc"
