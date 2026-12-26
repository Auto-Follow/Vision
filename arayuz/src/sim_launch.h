// "Simi aç"'s opening made robust for the team (spec 5). Two things went wrong at the team's trials:
// a PX4 built again without kur.sh after it (make px4_sitl sets the build's etc/ up again: kur.sh's airframe link is
// gone, the sim stops with "Unknown model"), and a sim terminal that closed at once, so nobody saw why.
//  - SetupNeed: what m06's own setup check (bash tez/sim/kur.sh --denetle --json, ~0.2 s, changes nothing) says about
//    the sim's opening. Only its groups px4, baglar and eklentiler: what the sim needs to open; the short commands,
//    Python and Gazebo's session log do not stop it. The check itself is the sign, not a time stamp: it looks at the
//    links, so a world that came with git pull or a build folder deleted and made again are caught too.
//  - SimLog: the last lines of a log as the terminal showed them (script's header and footer, colours and \r out).
//  - SimLaunch: before the terminal, the check and kur.sh run by the interface when it mends what is missing (its
//    output in the interface's log folder); after it, the terminal's command run by script (SimOpen::terminalArguments
//    with a log and an exit code file) and watched: a command that ends before PX4 was ever seen is a failed opening
//    (how many seconds after, its exit code, the log's last lines).
#pragma once

#include <QDateTime>
#include <QFile>
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

#include <functional>

class SetupNeed
{
	Q_GADGET

public:
	enum Need {
		Ready,    // nothing the sim needs is missing (or only what kur.sh cannot mend)
		RunKur,   // kur.sh mends what is missing: a link, a make target, a plugin not built or older than its source
		NotBuilt, // PX4 was never built: kur.sh stops at once, the sim's make target does not exist
	};
	Q_ENUM(Need)

	static QStringList groups() { return {"px4", "baglar", "eklentiler"}; }
	// The setup check's JSON -> what to do before the sim opens. why: the first thing missing, short (no paths), and
	// "ve N eksik daha" when there are more; rebuilt: all that is missing is inside PX4's build folder
	// (build/px4_sitl_default: make px4_sitl made it again without kur.sh's links)
	static Need of(const QVariantMap &check, QString *why = nullptr, bool *rebuilt = nullptr);
	// "airframe x: PX4'e tanıtılmamış (~/a/b yok)." -> "airframe x: PX4'e tanıtılmamış": parentheses with a path and the
	// last full stop out
	static QString shortText(const QString &text);
};

class SimLog
{
public:
	static constexpr qint64 TAIL = 64 * 1024; // [bytes] only the end of a long log is read
	// The last n lines with text: script's "Script started/done on" lines, ANSI escapes (PX4's colours), what a \r
	// wrote over (ninja's progress) and empty lines left out. Empty when the file cannot be read.
	static QStringList lastLines(const QString &path, int n);
	// The first error of the compiler in it: "src/modules/x/X.cpp, satır 12: <the compiler's words>" ("" without one). make's
	// last lines do not hold it; a file of folder is written from there on.
	static QString compilerError(const QString &path, const QString &folder);
	static QString clean(const QByteArray &line);
};

class SimLaunch : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool busy READ busy NOTIFY changed)              // the check or kur.sh runs
	Q_PROPERTY(QString stage READ stage NOTIFY changed)         // what is being done ("" when nothing)
	Q_PROPERTY(QString kurLine READ kurLine NOTIFY changed)     // kur.sh's last line while it runs
	Q_PROPERTY(QString problem READ problem NOTIFY changed)     // why the last opening failed: "Sim açılmadı: ..." lines
	Q_PROPERTY(QString terminalLog READ terminalLog NOTIFY changed)
	// The terminal opened and PX4 has not come yet (it may compile for minutes): no second one meanwhile. It ends when
	// PX4 is seen, the command ends, the terminal's window is closed, or no terminal came.
	Q_PROPERTY(bool opening READ opening NOTIFY changed)

public:
	static constexpr int CHECK_TIMEOUT_MS = 60000, KUR_TIMEOUT_MS = 900000, POLL_MS = 400, LINES = 6;
	// a terminal whose command never ended and whose PX4 never came is not watched after this (as OrphanWatch); one whose
	// PX4 came and went without an exit code (the window closed by hand: bash gets SIGHUP, writes none) after GONE_MS
	static constexpr double OPEN_WAIT_MS = 900000, GONE_MS = 30000;
	static constexpr qint64 WINDOW_WAIT_MS = 30000; // the terminal's shell is seen within this, or no terminal came
	// PX4 came but the command ended with an error within this of its first sight (the process finder looks once a
	// second, so a PX4 that stops at "Unknown model" is sometimes seen): an opening that failed too
	static constexpr qint64 SHORT_RUN_MS = 20000;

	// logFolder: the interface's log folder (Launcher::logDir); px4Running: is a PX4 of this partition running now
	SimLaunch(const QString &logFolder, std::function<bool()> px4Running, QObject *parent = nullptr);
	~SimLaunch() override;

	bool busy() const { return _check.state() != QProcess::NotRunning || _kur.state() != QProcess::NotRunning; }
	QString stage() const { return _stage; }
	QString kurLine() const { return _kurLine; }
	QString problem() const { return _problem; }
	QString terminalLog() const { return _terminalLog; }
	bool opening() const { return _opening; }
	void setWindowWait(qint64 ms) { _windowWaitMs = ms; } // for the tests

	// Before the terminal: the setup check, kur.sh when it mends what is missing; then ready(), or failed() with problem
	// (nothing opened). A check that cannot be read does not stop the opening (it says so).
	Q_INVOKABLE void prepare(const QString &autopilotDir);
	// "Vazgeç" while busy: what runs is left to its end (kur.sh half done is worse), its result is still said, but
	// neither ready() nor failed() comes
	Q_INVOKABLE void cancel() { _cancelled = true; }
	Q_INVOKABLE void forget();
	// SimOpen::terminalArguments with a new log and exit code file in the log folder (sim_terminal_<time>.log, .exit)
	Q_INVOKABLE QStringList terminalArguments(const QString &folder, const QString &line);
	// after the terminal started: watch the exit code file and PX4. The command ended before PX4 was seen, or with an
	// error within SHORT_RUN_MS of it: event and failed() with problem; else only an event. A window closed by hand
	// before PX4 came: script and the make in it would go on compiling without a window, so they are stopped.
	Q_INVOKABLE void watch();

signals:
	void changed();
	void event(const QString &text, int kind); // for Olaylar: kind 0 good, 1 information, 2 warning, 3 error
	void ready();
	void failed();

private:
	void startCheck();
	void checked();
	void kurEnded(int code, QProcess::ExitStatus status);
	void runKur(const QString &why, bool rebuilt);
	void finish(bool ok, const QString &problem = QString());
	void poll();
	void setOpening(bool on);
	void watchWindow(qint64 sinceMs); // the terminal's shell while PX4 has not come
	QString newLog(const QString &name, const QString &suffix) const;

	QString _logFolder, _autopilot, _stage, _kurLine, _problem, _terminalLog, _exitFile, _kurLog, _buildFolder;
	std::function<bool()> _px4Running;
	QProcess _check, _kur;
	QFile _kurFile;
	QByteArray _kurPartial;
	QTimer _checkTimeout, _kurTimeout, _poll;
	QDateTime _kurStart, _launchStart, _watchStart, _px4FirstSeen;
	double _px4GoneMs{-1};
	bool _cancelled{false}, _rechecked{false}, _checkTimedOut{false}, _kurTimedOut{false}, _px4Seen{false},
	     _opening{false};
	int _shellPid{0}, _shellGone{0}; // the terminal's shell (0: not seen yet) and how many looks in a row it was gone
	qint64 _windowWaitMs{WINDOW_WAIT_MS};
};
