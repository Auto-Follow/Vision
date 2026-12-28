// Finds the programs of a sim or a flight in /proc, once a second on a thread of its own, so that the interface knows
// what runs without owning it (spec 1: after a crash or a new start the state comes from /proc and the topics, not
// from the interface's memory): PX4 (instance number and its Autopilot folder), Gazebo's server and window, our sim
// commands (sim_yon_paylas, sim_konum_paylas, sim_kutu_paylas, sim_kayit, sim_px4_kopru), the Vision chain (vision_zinciri <tarif>),
// The follow mode's test sender (af_los_gonder.py) and QGroundControl. Only the processes of the interface's own
// GZ_PARTITION count (QGC has none and always counts). Changes (started / stopped) come out as events. A child of a
// found process of the same kind is that process (O3: sim_kayit's kayit.py runs gercek_degerler.py, itself a sim_kayit
// when alone).
#pragma once

#include <QList>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QThread>
#include <QVariantList>

#include <functional>

struct FoundProcess {
	int pid{0};
	QString kind;      // "px4", "gz_server", "gz_gui", "sim_yon_paylas", ..., "vision_zinciri", "af_los_sender", "qgc"
	QString detail;    // px4: Autopilot folder; vision_zinciri: recipe; sim_kayit: the run's name
	int instance{-1};  // px4: -i <n> (0 when not given)
	int systemId{-1};  // px4: its MAVLink system id when its parameter file confirms instance + 1, -1 = not sure
	QString partition; // GZ_PARTITION of the process ("" = none)
	bool replay{false}; // vision_zinciri: plays a recorded trial (its argument is a folder), fed by no sim
	int parent{0};     // its parent's number (/proc/<pid>/stat), 0 = not known

	QString label() const; // Turkish name for the screen and the events
};

class ProcessFinder : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QVariantList processes READ processes NOTIFY changed) // [{pid, kind, detail, instance, label}]
	Q_PROPERTY(bool px4Running READ px4Running NOTIFY changed)
	Q_PROPERTY(int px4Instance READ px4Instance NOTIFY changed)        // -1 = no PX4
	Q_PROPERTY(QString px4Folder READ px4Folder NOTIFY changed)        // the Autopilot folder the running PX4 is from
	Q_PROPERTY(int px4SystemId READ px4SystemId NOTIFY changed)        // its MAVLink system id, -1 = not sure
	Q_PROPERTY(bool gzServer READ gzServer NOTIFY changed)
	Q_PROPERTY(bool qgcRunning READ qgcRunning NOTIFY changed)
	Q_PROPERTY(QString directionSender READ directionSender NOTIFY changed) // who sends AF_LOS to 14540, "" = nobody
	Q_PROPERTY(int directionSenders READ directionSenders NOTIFY changed)   // sim_yon_paylas + the follow mode's sender running
	Q_PROPERTY(QString partition READ partition CONSTANT)
	// the kinds that run now ("vision_zinciri", "sim_kayit", ...): what a QML binding reads to follow the finder;
	// isRunning is a call, and a binding that only calls it is computed once and never again
	Q_PROPERTY(QStringList kinds READ kinds NOTIFY changed)
	Q_PROPERTY(QVariantMap counts READ counts NOTIFY changed)        // {kind: how many run now}
	// the first scan has come (the easy shutdown: the opening's question about what an earlier session left waits for it)
	Q_PROPERTY(bool scanned READ scanned NOTIFY changed)
	// interrupt() and terminate() can reach the found processes: the real /proc (a test's fake tree has no real numbers)
	Q_PROPERTY(bool canSignal READ canSignal CONSTANT)

public:
	// procRoot "/proc" normally; a test gives a fake tree. intervalMs 0: no thread, scan only when asked (tests).
	ProcessFinder(const QString &procRoot, const QString &partition, int intervalMs = 1000, QObject *parent = nullptr);
	~ProcessFinder() override;

	static QList<FoundProcess> scan(const QString &procRoot, const QString &partition, int ownPid);
	// What one process is, from its arguments (NUL-split cmdline), its short name and its working folder. Only what the
	// process runs counts (interrupt() stops what is found): a script open in an editor is not a sim program
	static bool classify(const QStringList &givenArgv, const QString &comm, const QString &cwd, FoundProcess &out);
	// Events for the change between two scans, with their Olaylar kind: "<label> başladı" (information), "<label> durdu"
	// (a warning; a recording's stop is information: sim_kayit ends by Ctrl+C, the Kayıt button's or a terminal's, and
	// when the window started it its own verdict follows as "sim_kayit bitti (…)": O3)
	// the MAVLink system id of a SITL PX4 of this instance from its parameter file (parameters.bson in its working
	// folder), only when it is certain. PX4 v1.17.0's rcS sets MAV_SYS_ID to instance + 1 at every start
	// (ROMFS/px4fmu_common/init.d-posix/rcS:140) and mavlink takes it when it starts (mavlink_main.cpp:106-113); the
	// parameter file keeps it (a value equal to the default 1 is not written). A file that is missing, cut short or says
	// another number (set by hand, by an airframe or in pxh> after the start, which needs a restart) gives -1: no guess.
	static int systemIdOf(const QByteArray &parameterFile, int instance);
	// scan's system id when the parameter file is not a whole document (missing, empty or cut short: PX4 writes
	// it in place). apply() keeps the same process's last certain id for it, or -1; it never leaves the finder
	static constexpr int SYSTEM_ID_UNREAD = -2;
	static QList<QPair<QString, int>> changes(const QList<FoundProcess> &before, const QList<FoundProcess> &after);

	QVariantList processes() const;
	bool px4Running() const { return px4Instance() >= 0; }
	int px4Instance() const;
	QString px4Folder() const;
	int px4SystemId() const;
	bool gzServer() const { return isRunning("gz_server"); }
	bool qgcRunning() const { return isRunning("qgc"); }
	QString directionSender() const;
	int directionSenders() const;
	QString partition() const { return _partition; }
	QStringList kinds() const;
	QVariantMap counts() const;
	bool scanned() const { return !_first; }
	bool canSignal() const { return _procRoot == "/proc"; }

	// for functions and handlers; a binding reads kinds instead (kinds.indexOf(kind) >= 0)
	Q_INVOKABLE bool isRunning(const QString &kind) const;
	Q_INVOKABLE QString detailOf(const QString &kind) const;
	Q_INVOKABLE int pidOf(const QString &kind) const;   // -1 = none
	Q_INVOKABLE void scanNow();                         // window thread; used by the tests
	// SIGINT (Ctrl+C) / SIGTERM to the found processes of a kind (only this partition's, only what was found);
	// how many were signalled
	Q_INVOKABLE int interrupt(const QString &kind) { return signalKind(kind, 2); }
	Q_INVOKABLE int terminate(const QString &kind) { return signalKind(kind, 15); }
	// the chains, each by what it runs itself: the names of the ones that play a trial (replay) or are fed live
	QStringList chains(bool replay) const;
	int signalLiveChains(int signal); // the ones fed live only
	// vision_zinciri's options that take a value (Vision src/vision/zincir/ana.py): the value is not what it runs
	static const QStringList &chainValueOptions();
	// the interface itself stopped this process (Durdur, Simi kapat, Hepsini durdur ...): its end is no failure
	Q_INVOKABLE bool wasSignalled(int pid) const { return _signalled.contains(pid); }

signals:
	void changed();
	void event(const QString &text, int kind);          // kind as Olaylar: 0 good, 1 information, 2 warning

private:
	void apply(const QList<FoundProcess> &scanned);     // window thread
	int signalKind(const QString &kind, int signal);
	int signalTo(int signal, const std::function<bool(const FoundProcess &)> &chosen);

	QString _procRoot, _partition;
	QThread _thread;
	QList<FoundProcess> _found;
	QSet<int> _signalled;
	bool _first{true};
};
