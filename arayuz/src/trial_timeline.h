// What a recorded trial says along its time (spec 8b), for the playback's time line and for the Takip modu and Dron
// boxes "o uçuşun kaydı": read once per trial on a worker thread from the trial's files (m06 Adım 45; sim clock):
//   olaylar.txt          the route's sections ("rota: <route>, bölüm <name>"), the flight modes ("mod: <name>")
//   gercek_degerler.csv  ground truth at 50 Hz: visible share (losses: below 0.5 for >= 0.3 s, ozet's rule), the
//                        drone's speed, tilt (from roll and pitch), the distance; its section column when olaylar.txt
//                        has no section lines
//   kamera_kareler.csv   the sim time of every video frame (kare_no -> t_sim)
//   px4.ulg              PX4's telemetry as QGC shows it (FlightLog), read by a second worker: a long flight's log
//                        (~250 KB a second) does not hold up the time line
// A comparison's folder (Vision m12 §24) adds the result: metrikler.json (both options, the route, section by
// section) and b_kacirdi_a_buldu.csv (the frames B missed and A found: red marks on the time line).
// The window thread never waits for a reader (see ReplayVideo's header): a newer load or loadCompare cuts
// the running one off and its result, if it still comes, is dropped. A reader touches nothing of this object while it
// reads, reaches it only under its job's lock while not cut, and may outlive it; the destructor waits at most DRAIN_MS.
#pragma once

#include "flight_log.h"

#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include <cmath>
#include <functional>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

class TrialTimeline : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QString folder READ folder NOTIFY loaded)
	Q_PROPERTY(bool ready READ ready NOTIFY loaded)
	Q_PROPERTY(double tStart READ tStart NOTIFY loaded)        // [s, sim] first video frame (else first row)
	Q_PROPERTY(double tEnd READ tEnd NOTIFY loaded)
	Q_PROPERTY(int frameCount READ frameCount NOTIFY loaded)
	Q_PROPERTY(QVariantList sections READ sections NOTIFY loaded) // [{name, t0, t1}]
	Q_PROPERTY(QVariantList losses READ losses NOTIFY loaded)     // [{t0, t1}]
	Q_PROPERTY(QVariantList modes READ modes NOTIFY loaded)       // [{t, name}]
	Q_PROPERTY(QString problem READ problem NOTIFY loaded)        // Turkish: a file missing or unreadable
	Q_PROPERTY(bool telemetryReady READ telemetryReady NOTIFY telemetryLoaded)       // px4.ulg was read (or there is none)
	Q_PROPERTY(QString telemetryProblem READ telemetryProblem NOTIFY telemetryLoaded) // Turkish, "" = its values are there
	Q_PROPERTY(QString compareFolder READ compareFolder NOTIFY compareLoaded)
	Q_PROPERTY(QVariantMap compare READ compare NOTIFY compareLoaded)   // see compareFrom()
	// [{frame, t, section}] B missed, A found: only while the comparison's own trial is the loaded one
	Q_PROPERTY(QVariantList marks READ marks NOTIFY compareLoaded)

public:
	explicit TrialTimeline(QObject *parent = nullptr);
	~TrialTimeline() override;

	QString folder() const { return _folder; }
	bool ready() const { return _ready; }
	double tStart() const { return _tStart; }
	double tEnd() const { return _tEnd; }
	int frameCount() const { return _frameTimes.size(); }
	QVariantList sections() const { return _sections; }
	QVariantList losses() const { return _losses; }
	QVariantList modes() const { return _modes; }
	QString problem() const { return _problem; }
	QString compareFolder() const { return _compareFolder; }
	bool telemetryReady() const { return _logReady; }
	QString telemetryProblem() const { return _log.problem; }
	// PX4's values at that moment, FlightLog::valuesAt; {} before it was read or when the log has nothing there
	Q_INVOKABLE QVariantMap telemetryAt(double t) const { return _logReady ? _log.valuesAt(t) : QVariantMap(); }
	QVariantMap compare() const { return _compare; }
	QVariantList marks() const { return _ready && compareIsFor(_folder) ? _marks : QVariantList(); }
	// the comparison was made on this trial folder: the same folder name (<date>_<time>_<name>) as metrikler.json's
	// "deneme" (the chain may give the folder resolved, through a link, or another path to it; no file is read here)
	Q_INVOKABLE bool compareIsFor(const QString &folder) const;

	Q_INVOKABLE void load(const QString &folder);        // worker thread; "" clears
	Q_INVOKABLE void loadCompare(const QString &folder); // worker thread; "" clears
	// that moment of the flight: {mode, section, speed [m/s], tiltDeg, range [m], visible [0-1]}; {} before loaded
	Q_INVOKABLE QVariantMap valuesAt(double t) const;
	Q_INVOKABLE int frameAt(double t) const;             // the video frame nearest to t, -1 = none
	Q_INVOKABLE double timeOf(int frame) const;          // its sim time, -1 = none
	Q_INVOKABLE int markNear(int frame, int direction) const; // the next (+1) / previous (-1) mark's frame, -1 = none
	// which of the trial's ULogs (px4_kaydi, in order) holds the moment t. sim_kayit restarts PX4's logger at the
	// start and when the topics change (olaylar.txt: "PX4 kaydedicisi yeniden başlatıldı"): every such line starts the
	// next file. -1: the lines do not tell (as many lines as files, or one fewer when the first file was already
	// running, is what can be read)
	Q_INVOKABLE int ulogIndexAt(double t, int files) const;
	static int ulogIndexAt(const QVector<double> &starts, double t, int files);

	// one row of gercek_degerler.csv as the playback's top view and numbers need it (spec 14b; m06's columns: Gazebo's
	// world, x east, y north, z up [m], yaw from x to the left [rad]); NAN = empty in the file
	struct SceneRow {
		double t{NAN};
		double personX{NAN}, personY{NAN}, personSpeed{NAN}, personHeight{NAN};
		double droneX{NAN}, droneY{NAN}, droneZ{NAN}, droneRoll{NAN}, dronePitch{NAN}, droneYaw{NAN}, droneSpeed{NAN};
		double boxUMin{NAN}, boxVMin{NAN}, boxUMax{NAN}, boxVMax{NAN}, visible{NAN};
		QString route, section, progress;
	};
	// the row nearest to t (sim time); false before a trial is loaded or when it has no ground truth
	bool sceneAt(double t, SceneRow *row) const;

	// --- the worker's pieces (public for the tests) ---
	struct Data {
		QString folder, problem;
		double tStart{0}, tEnd{0};
		QVariantList sections, losses, modes;
		QVector<double> ulogStarts;                       // [s] olaylar.txt's "PX4 kaydedicisi yeniden başlatıldı" lines
		QVector<double> frameTimes;                       // [s] by kare_no
		QVector<double> t, visible, speed, tilt, range;   // gercek_degerler.csv's rows
		QStringList rowSection;
		QVector<SceneRow> scene;                          // the same rows, for the playback's scene
	};
	static Data read(const QString &folder);
	// metrikler.json -> {a, b, slot, rows: [{key, label, a, b, diff, unit}], sections: [{name, a, b, frames}],
	// missedByB, missedByA, why}; the direction's numbers null: "uygulanmaz" and the reason
	static QVariantMap compareFrom(const QByteArray &json);
	static QVariantList marksFrom(const QByteArray &csv);

	// [ms] the longest the destructor waits for the readers (the program's end); one still waiting for its file then
	// is left to the process's end, cut off from everything
	static constexpr int DRAIN_MS = 2000;

signals:
	void loaded();
	void compareLoaded();
	void telemetryLoaded();

private:
	struct Job;                               // one reading, shared with its reader (trial_timeline.cpp)
	// read() runs on a new worker thread and touches nothing of this object; the function it returns runs on the
	// window thread, and only while the job in *slot was not cut
	void start(std::shared_ptr<Job> *slot, const QString &folder, std::function<std::function<void()>()> read);
	void cut(std::shared_ptr<Job> *slot);     // that reading reaches nothing from now on
	void reap();                              // joins the readers that have ended
	void apply(const Data &d);
	int rowAt(double t) const;

	QString _folder, _problem, _compareFolder;
	bool _ready{false};
	double _tStart{0}, _tEnd{0};
	QVariantList _sections, _losses, _modes, _marks;
	QVector<double> _ulogStarts;
	QVariantMap _compare;
	QVector<double> _frameTimes, _t, _visible, _speed, _tilt, _range;
	QStringList _rowSection;
	QVector<SceneRow> _scene;
	FlightLog _log;
	bool _logReady{false};
	std::shared_ptr<Job> _job, _compareJob, _logJob; // the asked trial's, comparison's and PX4 log's reading, null = none
	std::vector<std::pair<std::shared_ptr<Job>, std::thread>> _workers; // not joined yet (cut ones may still read)
	int _generation{0}, _compareGeneration{0}; // the asked ones; a result of another generation is dropped
};
