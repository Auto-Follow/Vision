#include "scene_source.h"

#include "camera_source.h" // nowMs

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QTextStream>

#include <cmath>

#include <gz/msgs/twist.pb.h>

SceneSource::SceneSource(const QString &world, const QString &dronePrefix, const QString &personModel,
			   const QString &personName, const QString &routeFolder, bool listen, QObject *parent)
	: QObject(parent), _world(world), _dronePrefix(dronePrefix), _personModel(personModel), _personName(personName),
	  _routeFolder(routeFolder)
{
	for (const QString &file : QDir(routeFolder).entryList({"*.txt"}, QDir::Files, QDir::Name)) {
		_routes << file.chopped(4);
	}

	if (listen) {
		_node = std::make_unique<gz::transport::Node>();
		_node->Subscribe(("/world/" + world + "/pose/info").toStdString(), &SceneSource::posesArrived, this);
		_node->Subscribe(("/model/" + personName + "/bolum").toStdString(), &SceneSource::sectionArrived, this);
		_routePub = _node->Advertise<gz::msgs::StringMsg>(("/model/" + personName + "/rota").toStdString());
		_velocityPub = _node->Advertise<gz::msgs::Twist>(("/model/" + personName + "/cmd_vel").toStdString());
	}

	connect(&_timer, &QTimer::timeout, this, &SceneSource::refresh);
	_timer.start(100); // 10 times a second is enough for numbers and a top view; poses come at ~60/s
}

QStringList SceneSource::sections(const QString &route) const
{
	// as the plugin and sim-rota read it: the word after "bolum", notes (#...) left out
	QStringList result;
	QFile file(_routeFolder + "/" + route + ".txt");

	if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) { return result; }

	QTextStream stream(&file);

	while (!stream.atEnd()) {
		const QString textLine = stream.readLine().section('#', 0, 0);
		const QStringList words = textLine.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);

		if (words.size() >= 2 && words[0] == "bolum") { result << words[1]; }
	}

	return result;
}

bool SceneSource::startRoute(const QString &route, const QString &section)
{
	if (!_routePub) { return false; }

	gz::msgs::StringMsg msg;
	msg.set_data((section.isEmpty() ? route : route + " " + section).toStdString());
	return _routePub.Publish(msg);
}

bool SceneSource::stopPerson()
{
	if (!_velocityPub) { return false; }

	gz::msgs::Twist msg; // the same as sim-dur: speed 0
	msg.mutable_linear()->set_x(0);
	msg.mutable_angular()->set_z(0);
	return _velocityPub.Publish(msg);
}

// gz-transport thread: find the two poses and keep the numbers; nothing else.
void SceneSource::posesArrived(const gz::msgs::Pose_V &msg)
{
	const gz::msgs::Pose *drone = nullptr, *person = nullptr;
	const std::string prefix = _dronePrefix.toStdString(), personModel = _personModel.toStdString();

	for (const auto &pose : msg.pose()) {
		if (!drone && pose.name().rfind(prefix, 0) == 0) { drone = &pose; }
		else if (!person && pose.name() == personModel) { person = &pose; }
	}

	QMutexLocker lock(&_lock);
	_o.lastPoseMs = nowMs();
	_o.droneSeen = drone;
	_o.personSeen = person;

	if (!drone) { return; }

	const auto &q = drone->orientation();
	const double yaw = std::atan2(2 * (q.w() * q.z() + q.x() * q.y()), 1 - 2 * (q.y() * q.y() + q.z() * q.z()));
	_o.altitude = drone->position().z();

	if (!person) { return; }

	// Gazebo's world is ENU (x east, y north, yaw from x to the left); ahead / right in the drone's heading
	const double dx = person->position().x() - drone->position().x(), dy = person->position().y() - drone->position().y();
	_o.ahead = dx * std::cos(yaw) + dy * std::sin(yaw);
	_o.rightM = dx * std::sin(yaw) - dy * std::cos(yaw);
	_o.distance = std::hypot(dx, dy);
	_o.angle = std::atan2(_o.rightM, _o.ahead) * 180 / M_PI;
}

void SceneSource::sectionArrived(const gz::msgs::StringMsg &msg)
{
	// "<route> <section> %<n>", "<route> <section> başına gidiyor" or "rota yok"
	const QString message = QString::fromStdString(msg.data());
	const QStringList s = message.split(' ', Qt::SkipEmptyParts);
	QMutexLocker lock(&_lock);
	_o.routeText = message;

	if (message == "rota yok" || s.size() < 3) {
		_o.route.clear();
		_o.section.clear();
		_o.percent = -1;
		return;
	}

	_o.route = s[0];
	_o.section = s[1] == "-" ? QString() : s[1];
	_o.percent = s[2].startsWith('%') ? s[2].mid(1).toInt() : 0;
}

void SceneSource::refresh()
{
	{
		QMutexLocker lock(&_lock);
		_g = _o;
	}
	_g.live = _g.lastPoseMs > 0 && nowMs() - _g.lastPoseMs < 2000;

	if (!_g.live) {
		_g.droneSeen = false;
		_g.personSeen = false;
	}

	emit changed();
}
