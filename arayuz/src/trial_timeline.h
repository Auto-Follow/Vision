// What a recorded trial says along its time (spec 8b), for the playback's time line and for the Takip modu and Dron
// boxes "o uçuşun kaydı": read once per trial on a worker thread from the trial's files (m06 Adım 45; sim clock):
//   olaylar.txt          the route's sections ("rota: <route>, bölüm <name>"), the flight modes ("mod: <name>")
//   gercek_degerler.csv  ground truth at 50 Hz: visible share (losses: below 0.5 for >= 0.3 s, ozet's rule), the
//                        drone's speed, tilt (from roll and pitch), the distance; its section column when olaylar.txt
//                        has no section lines
//   kamera_kareler.csv   the sim time of every video frame (kare_no -> t_sim)
// A comparison's folder (Vision m12 §24, ko) adds the result: metrikler.json (both options, the route, section by
// section) and b_kacirdi_a_buldu.csv (the frames B missed and A found: red marks on the time line).
#pragma once

#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include <atomic>
#include <cmath>
#include <thread>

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
	Q_PROPERTY(QString compareFolder READ compareFolder NOTIFY compareLoaded)
	Q_PROPERTY(QVariantMap compare READ compare NOTIFY compareLoaded)   // see compareFrom()
	Q_PROPERTY(QVariantList marks READ marks NOTIFY compareLoaded)      // [{frame, t, section}] B missed, A found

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
	QVariantMap compare() const { return _compare; }
	QVariantList marks() const { return _marks; }

	Q_INVOKABLE void load(const QString &folder);        // worker thread; "" clears
	Q_INVOKABLE void loadCompare(const QString &folder); // worker thread; "" clears
	// that moment of the flight: {mode, section, speed [m/s], tiltDeg, range [m], visible [0-1]}; {} before loaded
	Q_INVOKABLE QVariantMap valuesAt(double t) const;
	Q_INVOKABLE int frameAt(double t) const;             // the video frame nearest to t, -1 = none
	Q_INVOKABLE double timeOf(int frame) const;          // its sim time, -1 = none
	Q_INVOKABLE int markNear(int frame, int direction) const; // the next (+1) / previous (-1) mark's frame, -1 = none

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

signals:
	void loaded();
	void compareLoaded();

private:
	void apply(const Data &d);
	int rowAt(double t) const;

	QString _folder, _problem, _compareFolder;
	bool _ready{false};
	double _tStart{0}, _tEnd{0};
	QVariantList _sections, _losses, _modes, _marks;
	QVariantMap _compare;
	QVector<double> _frameTimes, _t, _visible, _speed, _tilt, _range;
	QStringList _rowSection;
	QVector<SceneRow> _scene;
	std::thread _worker, _compareWorker;
	std::atomic<int> _generation{0}, _compareGeneration{0};
};
