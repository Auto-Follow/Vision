// The interface's own speed measurement ("Hız ölçümü", Ctrl+D) and the measurement written by a test scenario.
// For every frame it notes, on the render thread: the time between two finished frames (interval), the work of the
// frame (from the start of the scene graph sync until the frame is finished), and how long a new camera frame waited
// from its arrival until it was in a finished frame. On the window thread a 5 ms timer notes how late it runs: when
// the window thread is busy, the timer is late, and a click or a key would be late by the same amount.
#pragma once

#include <QElapsedTimer>
#include <QJsonObject>
#include <QMutex>
#include <QObject>
#include <QQuickWindow>
#include <QTimer>

#include <atomic>
#include <vector>

class Metrics : public QObject
{
	Q_OBJECT
	// live values of the last second, for the "Hız ölçümü" overlay
	Q_PROPERTY(double frameRate READ frameRate NOTIFY liveChanged)          // [frames/s] finished frames
	Q_PROPERTY(double frameGapMedian READ frameGapMedian NOTIFY liveChanged) // [ms]
	Q_PROPERTY(double frameGapWorst READ frameGapWorst NOTIFY liveChanged)   // [ms]
	Q_PROPERTY(double frameWorkMedian READ frameWorkMedian NOTIFY liveChanged)         // [ms] sync + render
	Q_PROPERTY(double windowLatencyWorst READ windowLatencyWorst NOTIFY liveChanged) // [ms]
	Q_PROPERTY(double cameraWaitMedian READ cameraWaitMedian NOTIFY liveChanged)     // [ms]
	Q_PROPERTY(double cpuPercent READ cpuPercent NOTIFY liveChanged) // [%] of one core, this program
	Q_PROPERTY(QString section READ section NOTIFY sectionChanged)              // name of the running measured part

public:
	explicit Metrics(QObject *parent = nullptr);
	void attach(QQuickWindow *window);
	void frameUploaded(double arrivalMs); // render thread: a camera frame that arrived at arrivalMs is in this frame

	double frameRate() const { return _live.frameRate; }
	double frameGapMedian() const { return _live.gapMedian; }
	double frameGapWorst() const { return _live.gapWorst; }
	double frameWorkMedian() const { return _live.workMedian; }
	double windowLatencyWorst() const { return _live.latencyWorst; }
	double cameraWaitMedian() const { return _live.cameraMedian; }
	double cpuPercent() const { return _live.cpu; }
	QString section() const { return _partName; }

	// A measured part of a scenario: everything between begin(name) and finish() goes into one result.
	Q_INVOKABLE void begin(const QString &name);
	Q_INVOKABLE void finish();
	Q_INVOKABLE bool save(const QString &file, const QVariantMap &extra = QVariantMap());

	// Asks for a new frame on every screen refresh while a part is measured (as an animation would), so that the
	// numbers do not depend on whether something moved on the screen.
	Q_INVOKABLE void drawContinuously(bool isOpen) { _continuous = isOpen; if (isOpen && _window) { _window->update(); } }

signals:
	void liveChanged();
	void sectionChanged();

private:
	struct Series {
		std::vector<double> frameGaps, work, camera, latency;
	};
	struct Live {
		double frameRate{0}, gapMedian{0}, gapWorst{0}, workMedian{0}, latencyWorst{0}, cameraMedian{0},
		       cpu{0};
	};

	void syncStarted(); // render thread
	void frameDone();      // render thread
	void tick();            // window thread, every 5 ms
	void updateLive();  // window thread, every 500 ms
	static QJsonObject summary(std::vector<double> v);

	QQuickWindow *_window{nullptr};
	QMutex _lock;
	Series _recent;        // since the last live update
	Series _partData;  // since begin()
	bool _partOpen{false};
	bool _partFirstFrame{false}; // the first interval of a part may begin before it: not counted
	double _partStartMs{0}, _partStartCpu{0};
	QString _partName;
	QJsonObject _results;

	double _lastFrame{0}, _syncStart{0}, _pendingCamera{0};
	double _lastTick{0};
	double _liveStartCpu{0}, _liveStartMs{0};
	std::atomic<bool> _continuous{false};
	QTimer _tickTimer, _liveTimer;
	Live _live;
};

double cpuSeconds(); // [s] processor time used by this program so far
