// The Kayıtlar panel's data (spec requirement 8, 29.11): the trial folders sim_kayit writes (m06 Adım 45,
// ~/auto-follow-kayitlar/denemeler/<date>_<time>_<name>/) and the comparisons karsilastir writes
// (~/auto-follow-kayitlar/karsilastirmalar/), the disk they use, and the programs the panel starts (ozet, karsilastir)
// watched until they end. Everything is read on a worker thread: the window thread never opens a trial's file. The
// interface deletes, moves and writes nothing in these folders.
//
// The window's close does not wait for a reading (as the playback's, see ReplayVideo's header): it cuts the reading
// off, a program still running for it is killed, and the worker, which holds only its own Reading and reaches this
// object only under that reading's lock while not cut, is waited for at most DRAIN_MS.
//
// Assumption (m06 requirement 8 and Adım 53; moves with H23): the card deneme.yaml (read with the system's python3 +
// PyYAML in a process of its own, as the block catalogue), the summary ozet.json, the link denemeler/aktif while a
// recording runs, and karsilastir's "Yazıldı: <folder>/" line.
#pragma once

#include <QFileSystemWatcher>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <functional>
#include <memory>
#include <thread>

class Records : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QVariantList trials READ trials NOTIFY changed)            // newest first, see trialRow()
	Q_PROPERTY(QVariantList comparisons READ comparisons NOTIFY changed)  // [{dir, path, pdf, html, video, plot}]
	Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
	Q_PROPERTY(bool loadedOnce READ loadedOnce NOTIFY changed)
	Q_PROPERTY(QString root READ root CONSTANT)                           // the trial folders' folder
	Q_PROPERTY(QString comparisonsRoot READ comparisonsRoot CONSTANT)
	Q_PROPERTY(QString activeFolder READ activeFolder NOTIFY changed)     // where denemeler/aktif points, "" = none
	Q_PROPERTY(QString problem READ problem NOTIFY changed)               // python3 / PyYAML missing (Turkish)
	Q_PROPERTY(double trialBytes READ trialBytes NOTIFY diskChanged)      // [bytes] denemeler/ (-1 = not measured)
	Q_PROPERTY(double gazeboBytes READ gazeboBytes NOTIFY diskChanged)    // [bytes] Gazebo's own logs
	Q_PROPERTY(double diskLimit READ diskLimit CONSTANT)                  // [bytes] 20 GB
	Q_PROPERTY(bool diskWarning READ diskWarning NOTIFY diskChanged)
	Q_PROPERTY(QStringList jobs READ jobs NOTIFY jobsChanged)             // programs started here and still running

public:
	static constexpr double DEFAULT_LIMIT = 20e9; // m06 deneme_klasoru.STORAGE_WARNING
	static constexpr int DISK_EVERY_MS = 5 * 60 * 1000;
	// [ms] the longest the destructor waits for the worker (the program's end); one still waiting for a file then (the
	// system does not answer) is left to the process's end, cut off from everything
	static constexpr int DRAIN_MS = 2000;

	// base: the records' folder (~/auto-follow-kayitlar); gazeboLogs: ~/.gz/sim/log; oldBase: the folder of before
	// 23.12.2026 (~/auto_follow_kayitlar), only read: its trials and comparisons are in the same lists ("" = none)
	Records(const QString &base, const QString &gazeboLogs, double limitBytes = DEFAULT_LIMIT, QObject *parent = nullptr,
		const QString &oldBase = QString());
	~Records() override;

	QVariantList trials() const { return _trials; }
	QVariantList comparisons() const { return _comparisons; }
	bool loading() const { return _loading; }
	bool loadedOnce() const { return _loadedOnce; }
	QString root() const { return _root; }
	QString comparisonsRoot() const { return _comparisonsRoot; }
	QString activeFolder() const { return _activeFolder; }
	QString problem() const { return _problem; }
	double trialBytes() const { return _trialBytes; }
	double gazeboBytes() const { return _gazeboBytes; }
	double diskLimit() const { return _limit; }
	bool diskWarning() const { return _trialBytes >= 0 && _trialBytes + qMax(0.0, _gazeboBytes) >= _limit; }
	QStringList jobs() const { return _jobs.keys(); }

	Q_INVOKABLE void refresh();            // the list (and the disk when it is due), on the worker thread
	Q_INVOKABLE void measureDisk();
	Q_INVOKABLE QVariantMap trial(const QString &folder) const; // a row of the list, {} = not in it
	// The earlier comparison of these trial folders: karsilastir names its folder after the trial folders (m06 53g,
	// shortened with a hash when long); {} when there is none. Never by the trials' names (r5 C1).
	Q_INVOKABLE QVariantMap comparisonOf(const QStringList &folders) const;
	Q_INVOKABLE QVariantMap comparisonAt(const QString &path) const;  // the listed comparison in that folder, {} = none
	static QString comparisonDirName(const QStringList &dirs);        // karsilastir.py's output_name
	// A program started by the panel (Launcher's pid and log): jobFinished comes when the process is gone (extra: what was
	// given here, its "log", its "pid", "interrupted" when interruptJob() stopped it). "vision_zinciri" is the chain: its
	// message is why it ended (endReason), the window knows whether it had opened.
	Q_INVOKABLE void watchJob(const QString &kind, qint64 pid, const QString &log, const QVariantMap &extra = {});
	Q_INVOKABLE bool jobRunning(const QString &kind) const { return _jobs.contains(kind); }
	Q_INVOKABLE double jobSeconds(const QString &kind) const;   // how long it runs [s], -1 = not running
	Q_INVOKABLE bool interruptJob(const QString &kind);         // SIGINT (Ctrl+C) to a watched program
	// A trial name as sim_kayit makes it into a folder name: letters, digits, "_" and "-"; others become "_".
	Q_INVOKABLE static QString cleanName(const QString &name);

	// --- the worker's pieces (public for the tests) ---
	// one row: folder, dir, name, when, durationS, source, preset, model, follower, halfInView, distance, drops,
	// dropsManual, hasVideo, hasSummary, hasSummaryText, hasKurtAnalysis, state, problem, sizeBytes, personSpeed (the
	// person's chosen speed in words, "değişti", "—"), personSpeedTip, personSpeedChanged
	static QVariantMap trialRow(const QString &folder, const QVariantMap &card, const QString &cardError,
				    const QByteArray &summaryJson, const QStringList &files, double sizeBytes);
	// deneme.yaml files -> {path: card | {"__error__": why}}; problem: why python3 could not read them at all. Once
	// stop() says so python3 is killed and nothing is returned
	static QVariantMap readCards(const QStringList &paths, QString *problem, const std::function<bool()> &stop = {});
	// the size of a folder, every inode once (hard links: the session's Gazebo log in a trial is counted once)
	static double folderBytes(const QString &dir, QSet<QString> *seen);
	// karsilastir's "Yazıldı: <folder>/" line in a log; "" = not written
	static QString writtenFolder(const QByteArray &log);
	// why a program ended, from its log: its last error line ("HATA: ...", argparse's "...: error: ...") without that
	// word, after an uncaught Python exception the exception's line, else the last line; "" = the log is empty
	static QString recordedFolder(const QString &log); // the trial folder sim_kayit said it opened, "" = none
	static QString endReason(const QByteArray &log);
	// did the chain end by an error (vision.zincir.ana)? Its fatal errors (a source or a record folder it cannot open)
	// come while it opens, before "Durdurmak için Ctrl+C."; once that is written, a "HATA" line is one it went on after
	// (the record, the blocks, the settings channel) and only a traceback is a crash. log: its start and its end
	static bool chainEndedByError(const QByteArray &log);

signals:
	void changed();
	void loadingChanged();
	void diskChanged();
	void jobsChanged();
	void diskWarningStarted();
	void jobFinished(const QString &kind, bool ok, const QString &message, const QVariantMap &extra);

private:
	struct Result {
		QVariantList trials, comparisons;
		QString active, problem;
		bool disk{false};
		double trialBytes{-1}, gazeboBytes{-1};
	};
	struct Job {
		qint64 pid{-1};
		QString log;
		QVariantMap extra;
		qint64 startMs{0};
		bool interrupted{false};
	};
	struct Reading;                    // one reading, shared with its worker (records.cpp)
	void startWorker(bool disk);
	static Result work(Reading &reading); // worker thread: touches only its reading
	void apply(const Result &r);       // window thread
	void checkJobs();

	QString _base, _root, _comparisonsRoot, _gazeboLogs, _oldBase;
	QStringList bases() const; // the folders to read: _base, then _oldBase when it is there and is another folder
	double _limit;
	QVariantList _trials, _comparisons;
	QString _activeFolder, _problem;
	bool _loading{false}, _loadedOnce{false}, _again{false}, _againDisk{false}, _warned{false};
	double _trialBytes{-1}, _gazeboBytes{-1};
	std::shared_ptr<Reading> _reading;    // the newest one, the worker's
	std::thread _worker;
	QFileSystemWatcher _watcher;
	QTimer _settle;       // a burst of folder changes is read once
	QTimer _diskTimer;
	QTimer _jobTimer;
	QMap<QString, Job> _jobs;
};
