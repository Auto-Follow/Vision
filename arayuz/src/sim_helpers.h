// The sim's helper scripts the interface starts itself: sim_px4_kopru (the Takip
// modu and Dron cards, Follow Target in Mod ▾), sim_kutu_paylas (Ground truth) and sim_konum_paylas (Konum kaynağı).
// Before, the team opened each in a terminal of its own; one forgotten and the trial stopped half way.
//  - "Simi aç" starts the three (they wait for PX4 and Gazebo themselves: started at once, they work as soon as the sim
//    does); the cards start and stop each one. Only in the sim mode: in real flight none is started.
//  - One that runs (the process finder sees it: started from a terminal, or an earlier start) is never started again:
//    sim_konum_paylas holds UDP 14030 and the bridge PX4's one extra MAVLink link. sim_yon_paylas is not one of them:
//    it sends to 14540, as the Vision chain does.
//  - Started as every program of the interface (Launcher: a session of its own, the log in
//    ~/auto-follow-kayitlar/arayuz/gunluk/): closing or killing the interface stops none (spec 1); opened again, the
//    process finder finds them.
//  - When the sim the interface opened (or closed from the interface) closes, the three get Ctrl+C (SIGINT), as the
//    records' sim_kayit does from its button.
//  - "Simi aç" while the closed sim's helpers still run (they stop within seconds, by that Ctrl+C or by themselves): they
//    are stopped and new ones started once they are gone, else the new sim would have none.
//  - Konum kaynağı's "Konum hatası": Gerçekçi (~3 m) starts
//    sim_konum_paylas with --seed 1 (its default error, the same error sequence at every start of the script and on
//    every computer; it starts with the script, not with the route: two A trials meet the same errors only if the route
//    starts as long after the script in both), Hatasız with --hata 0 (Follow Target's own behaviour, without
//    the phone's error).
//    A change stops the running one with Ctrl+C and starts it again with the new choice; one that does not run only
//    starts with it next time ("Simi aç" too). The buttons show the running one's error, as it tells it in
//    /auto_follow/sim_durum (ayarlar.hata): one started from a terminal or before the interface was opened again may
//    have another than the choice. Neither button when it tells none, or another error. The choice is not saved: every
//    opening of the interface starts with Gerçekçi, as "Simi aç"'s own choices start with their defaults (a forgotten
//    Hatasız never flies the next day's A).
// The rules are here, out of QML, so that they are tested without a window.
#pragma once

#include "sim_control.h" // OrphanWatch::OWN_WAIT_MS

#include <QMap>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

class Launcher;
class ProcessFinder;

// When the sim the interface opened has closed: its PX4 was there and is gone, closed from the interface or by itself.
// Called once a second with OrphanWatch's "ours" as it is before that second's OrphanWatch update (which forgets "ours"
// when PX4 and Gazebo are both gone). As OrphanWatch waits before it closes a Gazebo left without PX4, PX4 must have
// been missing OrphanWatch::OWN_WAIT_MS: one finder scan without it (a flicker) stops nothing (sr 01.12).
class HelperWatch
{
public:
	// true once, when the sim's PX4 has been missing OWN_WAIT_MS; "ours" is the one seen while PX4 last ran
	bool update(bool ownSim, bool px4Running, double nowMs)
	{
		if (px4Running) {
			_ownUp = ownSim;
			_goneMs = -1;
			return false;
		}

		if (!_ownUp) { return false; }

		if (_goneMs < 0) { _goneMs = nowMs; }

		if (nowMs - _goneMs < OrphanWatch::OWN_WAIT_MS) { return false; }

		_ownUp = false;
		_goneMs = -1;
		return true;
	}

	bool ownUp() const { return _ownUp; } // the interface's sim ran when last looked at; its end was not told yet
	// a new sim is being opened: the end of the one before is not told any more
	void opened()
	{
		_ownUp = false;
		_goneMs = -1;
	}

private:
	bool _ownUp{false};
	double _goneMs{-1}; // [ms] when PX4 was first missed, -1 = it runs (or the sim is not ours)
};

class SimHelpers : public QObject
{
	Q_OBJECT
	// the helpers that run now (the finder sees them, or the interface started them and they live), in KINDS' order
	Q_PROPERTY(QStringList running READ running NOTIFY changed)
	// the window's mode is the sim (bound from QML): only then is anything started
	Q_PROPERTY(bool simMode READ simMode WRITE setSimMode NOTIFY changed)
	// Konum kaynağı's position error: "gercekci" (--seed 1) or "hatasiz" (--hata 0); a change restarts a running one
	Q_PROPERTY(QString positionError READ positionError WRITE setPositionError NOTIFY changed)
	// sim_konum_paylas's newest message (empty: none in the last 2 s; bound from QML)
	Q_PROPERTY(QVariantMap positionPublished READ positionPublished WRITE setPositionPublished NOTIFY changed)
	// the error that is in use: the running one's ("" = not known, or neither choice), the choice when none runs
	Q_PROPERTY(QString positionErrorShown READ positionErrorShown NOTIFY changed)
	// what the buttons do not say of the running one ("çalışan betiğin ayarı bilinmiyor"); "" = nothing
	Q_PROPERTY(QString positionErrorNote READ positionErrorNote NOTIFY changed)

public:
	static const QStringList KINDS;            // sim_px4_kopru, sim_kutu_paylas, sim_konum_paylas
	static constexpr double EARLY_MS = 5000;   // [ms] gone this soon after the start: "başlatılamadı" with its reason
	static constexpr int CHECK_MS = 500;       // [ms] how often a started helper is looked at while it lives
	static constexpr double RESTART_MS = 5000; // [ms] a helper stopped to start again and still there: not started again
	static const QStringList POSITION_ERRORS;  // gercekci, hatasiz
	static constexpr double TELL_MS = 5000;    // [ms] one just seen running has this long to tell its error
	static constexpr double REAL_ERROR_M = 3;  // [m] sim_konum_paylas's own default error (POSITION_ERROR): Gerçekçi
	// [ms] a helper the interface started stops by itself once its PX4 has not run this long (Autopilot's
	// --px4-yoksa-dur, told by AUTO_FOLLOW_PX4_YOKSA_DUR): for when the interface closed before it could stop it
	// Twice the interface's own wait: while the interface is open, its Ctrl+C comes first.
	static constexpr double SELF_STOP_MS = 2 * OrphanWatch::OWN_WAIT_MS;

	// commands: kind -> its command (a bare name on PATH or in ~/.local/bin, or a path); a kind missing: its own name.
	// offscreen: an off-screen run (tests) never starts the real commands, only stand-ins given by path or another name.
	SimHelpers(Launcher *launcher, ProcessFinder *finder, const QMap<QString, QString> &commands, bool offscreen,
		   QObject *parent = nullptr);

	QStringList running() const { return _running; }
	bool simMode() const { return _simMode; }
	void setSimMode(bool sim);
	QString positionError() const { return _positionError; }
	void setPositionError(const QString &choice);
	QVariantMap positionPublished() const { return _published; }
	void setPositionPublished(const QVariantMap &message);
	QString positionErrorShown() const { return _shown; }
	QString positionErrorNote() const { return _note; }
	// choosing it would stop the running one and start it again
	Q_INVOKABLE bool positionErrorRestarts(const QString &choice) const;

	// what a helper is started with: sim_konum_paylas by the position error, the others nothing
	Q_INVOKABLE static QStringList argumentsOf(const QString &kind, const QString &positionError);
	Q_INVOKABLE static QString positionErrorName(const QString &choice); // "Gerçekçi (~3 m)", "Hatasız"
	// the variables a helper is started with: AUTO_FOLLOW_PX4_YOKSA_DUR and its old name (SELF_STOP_MS) for each of KINDS. A variable, not
	// the option: a helper of an older Autopilot ignores it, where argparse would stop it at an option it does not know
	static QStringList environmentOf(const QString &kind);

	// starts one helper; false (and an event that says why) when it is not started
	Q_INVOKABLE bool start(const QString &kind);
	// Ctrl+C (SIGINT) to every found process of the kind and to the one the interface started; how many were signalled
	Q_INVOKABLE int stop(const QString &kind);
	// SIGTERM to the same (the easy shutdown: one that did not stop on Ctrl+C in its time while everything is stopped); no event
	Q_INVOKABLE int terminate(const QString &kind);
	Q_INVOKABLE void startAll();               // "Simi aç": a new sim is being opened
	// once a second from the window (HelperWatch); true when the interface's sim closed and the helpers were stopped
	Q_INVOKABLE bool watchSim(bool ownSim, bool px4Running);
	Q_INVOKABLE qint64 ownPid(const QString &kind) const; // the live process the interface started, -1 = none
	Q_INVOKABLE QString commandOf(const QString &kind) const { return _commands.value(kind, kind); }
	// the helper a card shows: ground_truth -> sim_kutu_paylas, konum_kaynagi -> sim_konum_paylas, takip_modu and dron
	// -> sim_px4_kopru; "" for the other cards
	Q_INVOKABLE static QString kindOfSlot(const QString &slot);

	// the program to start: a path as it is (when it can run), a bare name on PATH, else in ~/.local/bin (where kur.sh
	// puts the short commands; an interface opened from the menu may have a PATH without it); empty when there is none.
	// m06's other short commands the window starts (sim_kayit, ozet, karsilastir) are found the same way.
	Q_INVOKABLE static QString resolve(const QString &command);
	// Olaylar's text when resolve() finds nothing: what to do (kur.sh)
	Q_INVOKABLE static QString notFound(const QString &kind, const QString &command);
	// the last line of a log that says something (a helper's reason for leaving: its error, a Python exception)
	static QString lastLine(const QString &logFile);

signals:
	void changed();
	void event(const QString &text, int kind); // as Olaylar: 0 good, 1 information, 2 warning, 3 error

private:
	struct Own {
		qint64 pid{-1};
		double startedMs{0};
		QString log;
		QString positionError; // the choice it was started with (sim_konum_paylas)
		bool seen{false};     // the process finder has seen it (it says "başladı" / "durdu" itself)
		bool stopping{false}; // the interface sent it Ctrl+C
	};

	bool isRunning(const QString &kind) const;
	void restartDue(); // the ones stopped for a new choice or a new sim: started again once gone
	bool found(const QString &kind, qint64 pid) const; // the finder sees this process of the kind
	int interrupt(const QString &kind); // Ctrl+C to the found ones and to the interface's own; how many
	bool leaving(const QString &kind) const; // it runs, but was told to stop less than RESTART_MS ago
	int signalAll(const QString &why);
	void check();   // the started ones still live?
	void refresh(); // running, and which started ones the finder sees
	void refreshPositionError(); // _shown, _note and _exact
	static bool alive(qint64 pid);

	Launcher *_launcher;
	ProcessFinder *_finder;
	QMap<QString, QString> _commands;
	bool _offscreen;
	bool _simMode{false};
	QString _positionError{"gercekci"};
	QVariantMap _published;
	QString _shown{"gercekci"}, _note;
	double _seenMs{-1}; // [ms] when sim_konum_paylas was first seen running, -1 = it does not run
	bool _exact{true}; // the running one has just what the shown choice starts it with (Gerçekçi: its seed too)
	QMap<QString, double> _restart; // kind -> when it was stopped to start again (a new choice, a new sim) [ms]
	QMap<QString, double> _interrupted; // kind -> when it was last sent Ctrl+C [ms]
	QMap<QString, Own> _own;
	QStringList _running;
	HelperWatch _watch;
	QTimer _timer;
};
