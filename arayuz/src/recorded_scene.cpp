#include "recorded_scene.h"

#include <algorithm>
#include <cmath>

RecordedScene::RecordedScene(const TrialTimeline *timeline, QObject *parent) : QObject(parent), _timeline(timeline)
{
	_timer.setObjectName(QStringLiteral("recorded_scene")); // named in the speed measurement
	connect(&_timer, &QTimer::timeout, this, &RecordedScene::tick);
	_timer.start(100); // ten a second, as the live scene
}

void RecordedScene::setTime(double t)
{
	_t = t;
}

void RecordedScene::tick()
{
	const bool ready = _timeline->ready();

	if (_t == _drawnT && ready == _drawnReady) { return; }

	_drawnT = _t;
	_drawnReady = ready;
	TrialTimeline::SceneRow row;
	_v = _t >= 0 && _timeline->sceneAt(_t, &row) ? valuesOf(row) : Values();
	emit changed();
}

QVariantList RecordedScene::boxAt(double t) const
{
	TrialTimeline::SceneRow row;

	if (t < 0 || !_timeline->sceneAt(t, &row)) { return QVariantList(); }

	return valuesOf(row).box;
}

RecordedScene::Values RecordedScene::valuesOf(const TrialTimeline::SceneRow &r)
{
	Values v;
	v.rowTime = r.t;
	v.droneSeen = !std::isnan(r.droneX) && !std::isnan(r.droneY) && !std::isnan(r.droneYaw);
	v.personSeen = v.droneSeen && !std::isnan(r.personX) && !std::isnan(r.personY);
	v.live = v.droneSeen;
	auto num = [](double x, double otherwise) { return std::isnan(x) ? otherwise : x; };
	v.droneX = num(r.droneX, 0);
	v.droneY = num(r.droneY, 0);
	v.yaw = num(r.droneYaw, 0);
	v.altitude = num(r.droneZ, 0);
	// tilt: the angle between the drone's up axis and the world's (cos roll · cos pitch, as SceneSource's quaternion)
	v.tilt = std::isnan(r.droneRoll) || std::isnan(r.dronePitch)
		 ? 0 : std::acos(std::clamp(std::cos(r.droneRoll) * std::cos(r.dronePitch), -1.0, 1.0)) * 180 / M_PI;
	v.droneSpeed = num(r.droneSpeed, 0);
	v.personSpeed = num(r.personSpeed, 0);
	v.personHeight = num(r.personHeight, -1);

	if (v.personSeen) { // ahead / right in the drone's heading, the same as the live scene
		const double dx = r.personX - r.droneX, dy = r.personY - r.droneY;
		v.ahead = dx * std::cos(v.yaw) + dy * std::sin(v.yaw);
		v.rightM = dx * std::sin(v.yaw) - dy * std::cos(v.yaw);
		v.distance = std::hypot(dx, dy);
		v.angle = std::atan2(v.rightM, v.ahead) * 180 / M_PI;
	}

	// the box as sim_kutu_paylas sends it; empty in the file while part of the person is behind the camera
	v.boxLive = !std::isnan(r.boxUMin) && !std::isnan(r.boxVMin) && !std::isnan(r.boxUMax) && !std::isnan(r.boxVMax);

	if (v.boxLive) { v.box = {r.boxUMin, r.boxVMin, r.boxUMax, r.boxVMax, num(r.visible, 0)}; }

	v.route = r.route;
	v.section = r.section;
	bool ok = false;
	const double progress = r.progress.toDouble(&ok);
	v.percent = r.route.isEmpty() ? -1 : ok ? int(std::lround(progress)) : 0;
	v.routeText = r.route.isEmpty() ? QStringLiteral("rota yok")
		      : QStringLiteral("%1 %2 %%3").arg(r.route, r.section.isEmpty() ? QStringLiteral("-") : r.section).arg(v.percent);
	return v;
}
