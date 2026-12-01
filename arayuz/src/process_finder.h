// Finds the programs of a sim or a flight in /proc, once a second on a thread of its own, so that the interface knows
// what runs without owning it (spec 1: after a crash or a new start the state comes from /proc and the topics, not
// from the interface's memory): PX4 (instance number and its Autopilot folder), Gazebo's server and window, our sim
// commands (sim_yon_paylas, sim_konum_paylas, sim_kutu_paylas, sim_kayit), the Vision chain (vision_zinciri <tarif>),
// Kurt's test sender (af_los_gonder.py) and QGroundControl. Only the processes of the interface's own GZ_PARTITION
// count (QGC has none and always counts). Changes (started / stopped) come out as events.
#pragma once

#include <QList>
#include <QObject>
#include <QStringList>
#include <QThread>
#include <QVariantList>

struct FoundProcess {
	int pid{0};
	QString kind;      // "px4", "gz_server", "gz_gui", "sim_yon_paylas", ..., "vision_zinciri", "kurt_sender", "qgc"
	QString detail;    // px4: Autopilot folder; vision_zinciri: recipe; sim_kayit: the run's name
	int instance{-1};  // px4: -i <n> (0 when not given)
	QString partition; // GZ_PARTITION of the process ("" = none)

	QString label() const; // Turkish name for the screen and the events
};

class ProcessFinder : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QVariantList processes READ processes NOTIFY changed) // [{pid, kind, detail, instance, label}]
	Q_PROPERTY(bool px4Running READ px4Running NOTIFY changed)
	Q_PROPERTY(int px4Instance READ px4Instance NOTIFY changed)        // -1 = no PX4
	Q_PROPERTY(QString px4Folder READ px4Folder NOTIFY changed)        // the Autopilot folder the running PX4 is from
	Q_PROPERTY(bool gzServer READ gzServer NOTIFY changed)
	Q_PROPERTY(bool qgcRunning READ qgcRunning NOTIFY changed)
	Q_PROPERTY(QString directionSender READ directionSender NOTIFY changed) // who sends AF_LOS to 14540, "" = nobody
	Q_PROPERTY(int directionSenders READ directionSenders NOTIFY changed)   // sim_yon_paylas + Kurt's sender running
	Q_PROPERTY(QString partition READ partition CONSTANT)
	// the kinds that run now ("vision_zinciri", "sim_kayit", ...): what a QML binding reads to follow the finder;
	// isRunning() is a call, and a binding that only calls it is computed once and never again (zb, se's H1)
	Q_PROPERTY(QStringList kinds READ kinds NOTIFY changed)

public:
	// procRoot "/proc" normally; a test gives a fake tree. intervalMs 0: no thread, scan only when asked (tests).
	ProcessFinder(const QString &procRoot, const QString &partition, int intervalMs = 1000, QObject *parent = nullptr);
	~ProcessFinder() override;

	static QList<FoundProcess> scan(const QString &procRoot, const QString &partition, int ownPid);
	// What one process is, from its arguments (NUL-split cmdline), its short name and its working folder.
	static bool classify(const QStringList &givenArgv, const QString &comm, const QString &cwd, FoundProcess &out);
	// Events for the change between two scans: "<label> başladı" / "<label> durdu"
	static QStringList changes(const QList<FoundProcess> &before, const QList<FoundProcess> &after);

	QVariantList processes() const;
	bool px4Running() const { return px4Instance() >= 0; }
	int px4Instance() const;
	QString px4Folder() const;
	bool gzServer() const { return isRunning("gz_server"); }
	bool qgcRunning() const { return isRunning("qgc"); }
	QString directionSender() const;
	int directionSenders() const;
	QString partition() const { return _partition; }
	QStringList kinds() const;

	// for functions and handlers; a binding reads kinds instead (kinds.indexOf(kind) >= 0)
	Q_INVOKABLE bool isRunning(const QString &kind) const;
	Q_INVOKABLE QString detailOf(const QString &kind) const;
	Q_INVOKABLE int pidOf(const QString &kind) const;   // -1 = none
	Q_INVOKABLE void scanNow();                         // window thread; used by the tests
	// SIGINT (Ctrl+C) / SIGTERM to the found processes of a kind (only this partition's, only what was found);
	// how many were signalled
	Q_INVOKABLE int interrupt(const QString &kind) { return signalKind(kind, 2); }
	Q_INVOKABLE int terminate(const QString &kind) { return signalKind(kind, 15); }

signals:
	void changed();
	void event(const QString &text, int kind);          // kind as Olaylar: 0 good, 1 information, 2 warning

private:
	void apply(const QList<FoundProcess> &found);       // window thread
	int signalKind(const QString &kind, int signal);

	QString _procRoot, _partition;
	QThread _thread;
	QList<FoundProcess> _found;
	bool _first{true};
};
