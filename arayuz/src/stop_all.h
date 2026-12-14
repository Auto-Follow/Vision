// The easy shutdown (05.12; "Bu kapatma işlemini daha kolay bir şekilde yapabilir miyiz, sürekli arka
// planda bir şeyler kalıyor"), spec 1, its 05.12 item: the interface owns nothing when it crashes, but a normal close
// leaves nothing behind. Only in the sim mode; real flight is as before.
//  - StopPlan: the rules, out of QML and threads so that they are tested with a made-up clock: what each purpose
//    stops, in which order, and how long each step may take before SIGTERM.
//      1 the recording (sim_kayit): Ctrl+C, then it is waited for while it writes its summary. It must end before
//        PX4 and Gazebo: it starts PX4's logger again to close the trial's ULog, and finds Gazebo's state.tlog through
//        the running Gazebo (Autopilot tez/sim/kayit.py, close_recording); it ignores another Ctrl+C or SIGTERM while
//        it ends (and a killed one leaves half a summary), so it never gets SIGTERM and its time is long: after it
//        the next steps go on and the recording is left alone.
//      2 the Vision chain fed by the sim. A chain that plays a recorded trial needs no sim: "Simi kapat" and the
//        opening's question leave it; closing the interface stops it too (its playback is driven from the window).
//      3 PX4: Ctrl+C, as in pxh>.
//      4 once PX4 is gone: Gazebo and the sim's three helpers. Gazebo by OrphanWatch's rule (5 s after PX4 Ctrl+C,
//        5 s later SIGTERM): the plan makes the sim "ours" (closingByUs) and waits for it; the helpers get Ctrl+C here.
//    Any other step that is not over in its time gets SIGTERM and is given up some seconds later (shown as not stopped); the
//    next steps go on either way. Never touched: QGC, sim_yon_paylas and the other AF_LOS sender (by hand, not ours),
//    ozet and karsilastir started from Kayıtlar (listed, not stopped: they end by themselves, and a stopped one
//    leaves half its files).
//  - StopAll: the window's handle: what runs now (the questions' lists), the steps while they run, their signals.
#pragma once

#include "sim_control.h" // OrphanWatch's times

#include <QList>
#include <QMap>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

class ProcessFinder;
class Records;
class SimHelpers;

class StopPlan
{
public:
	// Simi kapat; closing the interface (its window, Ctrl+Q, SIGHUP / SIGINT / SIGTERM); the opening's "Durdur"
	enum Purpose { SimClose = 0, AppClose = 1, Leftovers = 2 };
	enum State { Waiting = 0, Stopping = 1, Terminating = 2, Done = 3, Failed = 4 };
	// [ms] sim_kayit: five px4-* commands for the logger's restart (up to 20 s each) and the summary
	static constexpr double RECORD_WAIT_MS = 120000;
	static constexpr double CHAIN_WAIT_MS = 5000;   // [ms] the chain stops in ~1.5 s
	static constexpr double PX4_WAIT_MS = 10000;    // [ms] as "Simi kapat" waited before its warning
	static constexpr double HELPER_WAIT_MS = 5000;
	static constexpr double TERM_WAIT_MS = 5000;    // [ms] after SIGTERM, before a step is given up
	// [ms] Gazebo: OrphanWatch's Ctrl+C after 5 s, its SIGTERM 5 s later, as long again for that, and its 1 s timer
	static constexpr double GAZEBO_WAIT_MS = OrphanWatch::OWN_WAIT_MS + 2 * OrphanWatch::TERM_WAIT_MS + 2000;

	struct Facts {           // what runs now
		bool recording{false};   // sim_kayit (found, or started by the window)
		bool chain{false};       // a vision_zinciri
		bool chainReplay{false}; // ... that plays a recorded trial
		bool px4{false};
		bool gazebo{false};      // its server or its window
		int helpers{0};          // the sim's helpers that run
	};
	struct Step {
		QString id;           // "kayit", "zincir", "px4", "gazebo", "yardimcilar" (in this order)
		State state{Waiting};
		double startMs{-1};   // [ms] its Ctrl+C (Gazebo: its wait) began
		double termMs{-1};    // [ms] its SIGTERM went
	};
	struct Action {
		QString verb;         // "interrupt" (SIGINT), "terminate" (SIGTERM), "own_sim" (SimControl::closingByUs)
		QString step;
		bool operator==(const Action &other) const { return verb == other.verb && step == other.step; }
	};

	// the steps a purpose has with what runs now, in order; empty: nothing to stop
	static QStringList stepsFor(Purpose purpose, const Facts &facts);
	// the opening's question: PX4 does not run, but a recording, a chain fed by the sim or a helper does
	static bool leftovers(const Facts &facts);
	// 0 recording, 1 chain, 2 PX4, 3 Gazebo and the helpers: a step starts when every earlier one is over
	static int phaseOf(const QString &id);
	static double waitOf(const QString &id); // [ms] from Ctrl+C to SIGTERM (Gazebo: OrphanWatch's own)

	QList<Action> begin(Purpose purpose, const Facts &facts, double nowMs);
	QList<Action> tick(const Facts &facts, double nowMs);  // a few times a second while active
	bool active() const { return _active; }
	bool failed() const;  // some step was given up
	Purpose purpose() const { return _purpose; }
	const QList<Step> &steps() const { return _steps; }

private:
	static bool runs(const QString &id, const Facts &facts);

	QList<Step> _steps;
	Purpose _purpose{AppClose};
	bool _active{false};
};

class StopAll : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool active READ active NOTIFY changed)
	Q_PROPERTY(bool failed READ failed NOTIFY changed)
	Q_PROPERTY(int purpose READ purpose NOTIFY changed)
	// the steps while they run (and once they are over): [{id, text, state (StopPlan::State), note}]
	Q_PROPERTY(QVariantList steps READ steps NOTIFY changed)
	// what runs now, for the questions: [{id, text, stops, note}]: closing the interface, and the opening's leftovers
	Q_PROPERTY(QVariantList appList READ appList NOTIFY changed)
	Q_PROPERTY(QVariantList leftoverList READ leftoverList NOTIFY changed)
	// from the window: the chain says it plays a trial; the recording's and the chain's names for the lists
	Q_PROPERTY(bool replaying READ replaying WRITE setReplaying NOTIFY changed)
	Q_PROPERTY(QString recordText READ recordText WRITE setRecordText NOTIFY changed)
	Q_PROPERTY(QString chainText READ chainText WRITE setChainText NOTIFY changed)

public:
	static constexpr int TICK_MS = 250;

	StopAll(ProcessFinder *finder, SimHelpers *helpers, Records *records, SimControl *simControl,
		QObject *parent = nullptr);

	bool active() const { return _plan.active(); }
	bool failed() const { return _plan.failed(); }
	int purpose() const { return _plan.purpose(); }
	QVariantList steps() const;
	QVariantList appList() const { return listFor(StopPlan::AppClose); }
	QVariantList leftoverList() const { return listFor(StopPlan::Leftovers); }
	bool replaying() const { return _replaying; }
	void setReplaying(bool replaying);
	QString recordText() const { return _recordText; }
	void setRecordText(const QString &text);
	QString chainText() const { return _chainText; }
	void setChainText(const QString &text);

	// something to stop for this purpose (the opening's: StopPlan::leftovers)
	Q_INVOKABLE bool anything(int purpose) const;
	Q_INVOKABLE QVariantList listFor(int purpose) const;
	// "Simi kapat"'s confirmation: what stops, in order, one line each
	Q_INVOKABLE QString summary(int purpose) const;
	// the running chain plays a recorded trial: its status says so, or its argument is a folder
	Q_INVOKABLE bool chainReplay() const;
	Q_INVOKABLE void begin(int purpose);
	// a line on the terminal the interface was started from (it may be closed: the error is dropped)
	Q_INVOKABLE static void say(const QString &text);

	StopPlan::Facts facts() const;

signals:
	void changed();
	void event(const QString &text, int kind); // as Olaylar: 0 good, 1 information, 2 warning, 3 error
	void finished(int purpose, bool ok);

private:
	void tick();
	void apply(const StopPlan::Action &action);
	QString textOf(const QString &id) const;
	QString prefix() const;

	ProcessFinder *_finder;
	SimHelpers *_helpers;
	Records *_records;
	SimControl *_simControl;
	StopPlan _plan;
	QTimer _timer;
	bool _replaying{false};
	QString _recordText, _chainText;
	QMap<QString, QString> _texts; // the steps' names as they were at the start (a stopped chain has no name later)
	int _helperCount{0};           // the helpers at the start
};
