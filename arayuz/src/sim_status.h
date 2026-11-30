// Simulation status from Gazebo's own statistics topic (/world/<world>/stats): running, paused, speed compared
// with real time. The speed is computed from the message's own sim and real times, not from the computer clock.
// Pause / play / step go to Gazebo's world control service; the interface owns nothing and can be killed anytime.
#pragma once

#include "gz_guard.h"
#include "status_summary.h"

#include <QObject>
#include <QTimer>

#include <atomic>
#include <memory>
#include <mutex>

#include <gz/msgs/world_stats.pb.h>
#include <gz/transport/Node.hh>

class SimStatus : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool running READ running NOTIFY changed)       // stats arrived in the last 2 s
	Q_PROPERTY(bool paused READ paused NOTIFY changed)
	Q_PROPERTY(double speed READ speed NOTIFY changed)                 // sim time / real time over ~1 s
	Q_PROPERTY(double speedAverage READ speedAverage NOTIFY changed)   // the same over the last 10 s, -1 = not known
	Q_PROPERTY(double simTime READ simTime NOTIFY changed)       // [s]
	Q_PROPERTY(QString world READ world CONSTANT)

public:
	SimStatus(const QString &world, bool listen, QObject *parent = nullptr);
	~SimStatus() override;
	bool running() const { return _running; }
	bool paused() const { return _paused; }
	double speed() const { return _speed; }
	double speedAverage() const { return _speedAverage; }
	double simTime() const { return _simTime; }
	QString world() const { return _world; }

	Q_INVOKABLE void pause() { control(true, 0); }
	Q_INVOKABLE void resume() { control(false, 0); }
	Q_INVOKABLE void step() { control(true, 1); }

	// public for the tests: one stats message (gz-transport's thread) and the window thread's copy (500 ms timer)
	void statsArrived(const gz::msgs::WorldStatistics &msg);
	void refresh();

signals:
	void changed();

private:
	void control(bool pause, int stepCount);

	QString _world;
	std::unique_ptr<gz::transport::Node> _node;
	std::shared_ptr<GzGuard> _guard{std::make_shared<GzGuard>()}; // its callbacks go through it (gz_guard.h)
	std::mutex _lock;
	double _lastWall{0};               // [ms] steady clock of the newest stats (only for "is it alive")
	double _lastSim{-1}, _lastReal{-1}; // [s] from the newest message
	double _prevSim{-1}, _prevReal{-1};
	bool _lastPaused{false};
	SpeedWindow _window; // under _lock
	QTimer _timer;
	bool _running{false}, _paused{false};
	double _speed{0}, _simTime{0}, _speedAverage{-1};
};
