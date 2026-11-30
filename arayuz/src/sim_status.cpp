#include "sim_status.h"

#include "camera_source.h" // nowMs

#include <gz/msgs/boolean.pb.h>
#include <gz/msgs/world_control.pb.h>

SimStatus::SimStatus(const QString &world, bool listen, QObject *parent) : QObject(parent), _world(world)
{
	if (listen) {
		_node = std::make_unique<gz::transport::Node>();
		_node->Subscribe(("/world/" + world + "/stats").toStdString(), GzGuard::wrap(_guard, this, &SimStatus::statsArrived));
	}

	connect(&_timer, &QTimer::timeout, this, &SimStatus::refresh);
	_timer.setObjectName(QStringLiteral("sim_status")); // named in the speed measurement
	_timer.start(500);
}

SimStatus::~SimStatus()
{
	// gz callbacks first: they run on gz-transport's threads, even after the node unsubscribed (gz_guard.h), and use the
	// other members: the "double free or corruption" on closing in the sim, 29.11
	_guard->close();
	_node.reset();
}

void SimStatus::statsArrived(const gz::msgs::WorldStatistics &msg)
{
	std::lock_guard<std::mutex> lock(_lock);
	_lastWall = nowMs();
	_lastSim = msg.sim_time().sec() + msg.sim_time().nsec() * 1e-9;
	_lastReal = msg.real_time().sec() + msg.real_time().nsec() * 1e-9;
	_lastPaused = msg.paused();

	// a pause is not slowness: the window starts again after it
	if (_lastPaused) { _window.clear(); }
	else { _window.add(_lastReal, _lastSim); }
}

void SimStatus::refresh()
{
	std::lock_guard<std::mutex> lock(_lock);
	_running = _lastWall > 0 && nowMs() - _lastWall < 2000;
	_paused = _running && _lastPaused;
	_simTime = std::max(0.0, _lastSim);

	// r4 D6: a new sim starts its real time at 0 again: start the speed's window anew (else "RTF 0,00" until the new
	// sim is older than the old one was)
	if (_lastReal < _prevReal) { _prevReal = _prevSim = -1; }

	if (_prevReal >= 0 && _lastReal - _prevReal >= 0.9) {
		_speed = (_lastSim - _prevSim) / (_lastReal - _prevReal);
		_prevSim = _lastSim;
		_prevReal = _lastReal;
	} else if (_prevReal < 0 && _lastReal >= 0) {
		_prevSim = _lastSim;
		_prevReal = _lastReal;
	}

	if (!_running) {
		_speed = 0;
		_window.clear();
	}

	_speedAverage = _window.average();

	emit changed();
}

void SimStatus::control(bool pause, int stepCount)
{
	if (!_node) { return; }

	gz::msgs::WorldControl request;
	request.set_pause(pause);

	if (stepCount > 0) { request.set_multi_step(uint32_t(stepCount)); }

	std::function<void(const gz::msgs::Boolean &, const bool)> reply = [](const gz::msgs::Boolean &, const bool) {};
	_node->Request(("/world/" + _world + "/control").toStdString(), request, reply);
}
