#include "scene_source.h"

#include "camera_source.h" // nowMs

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextStream>

#include <algorithm>
#include <cmath>

#include <gz/msgs/cmd_vel2d.pb.h>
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
		_node->Subscribe(("/world/" + world + "/pose/info").toStdString(), GzGuard::wrap(_guard, this, &SceneSource::posesArrived));
		_node->Subscribe(("/model/" + personName + "/bolum").toStdString(), GzGuard::wrap(_guard, this, &SceneSource::sectionArrived));
		_node->Subscribe(("/model/" + personName + "/kutu").toStdString(), GzGuard::wrap(_guard, this, &SceneSource::boxArrived));
		_node->Subscribe(("/model/" + personName + "/boy").toStdString(), GzGuard::wrap(_guard, this, &SceneSource::heightArrived));
		_directionPub = _node->Advertise<gz::msgs::CmdVel2D>(("/model/" + personName + "/cmd_yon").toStdString());
		_routePub = _node->Advertise<gz::msgs::StringMsg>(("/model/" + personName + "/rota").toStdString());
		_velocityPub = _node->Advertise<gz::msgs::Twist>(("/model/" + personName + "/cmd_vel").toStdString());
		_speedPub = _node->Advertise<gz::msgs::Double>(("/model/" + personName + "/hiz").toStdString());
	}

	connect(&_timer, &QTimer::timeout, this, &SceneSource::refresh);
	_timer.setObjectName(QStringLiteral("scene_refresh")); // named in the speed measurement
	_timer.start(100); // 10 times a second is enough for numbers and a top view; poses come at ~60/s
}

SceneSource::~SceneSource()
{
	// gz callbacks first: they run on gz-transport's threads, even after the node unsubscribed (gz_guard.h), and use the
	// other members: the "double free or corruption" on closing in the sim, 29.11
	_guard->close();
	_routePub = {};
	_velocityPub = {};
	_directionPub = {};
	_speedPub = {};
	_node.reset();
}

QStringList SceneSource::sections(const QString &route) const
{
	// as the plugin and sim-rota read it: the word after "bolum", notes (#...) left out
	QStringList result;
	QFile file(routeFile(route));

	if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) { return result; }

	QTextStream stream(&file);

	while (!stream.atEnd()) {
		const QString textLine = stream.readLine().section('#', 0, 0);
		const QStringList words = textLine.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);

		if (words.size() >= 2 && words[0] == "bolum") { result << words[1]; }
	}

	return result;
}

QString SceneSource::routeFile(const QString &route) const
{
	if (route.startsWith('/')) { return QFileInfo(route).isFile() ? route : QString(); }

	if (route.isEmpty()) { return {}; }

	for (const QString &folder : {_routeFolder, QDir::homePath() + "/auto-follow-rotalar", QDir::homePath() + "/auto_follow_rotalar"}) {
		const QString file = folder + "/" + route + ".txt";

		if (QFileInfo(file).isFile()) { return file; }
	}

	return {};
}

void SceneSource::readOwnRoutes()
{
	QStringList found;

	for (const char *folder : {"/auto-follow-rotalar", "/auto_follow_rotalar"}) {
		for (const QString &file : QDir(QDir::homePath() + folder).entryList({"*.txt"}, QDir::Files, QDir::Name)) {
			const QString name = file.chopped(4);

			if (!name.startsWith("kalip_") && !_routes.contains(name) && !found.contains(name)) { found << name; }
		}
	}

	if (found == _ownRoutes) { return; }

	_ownRoutes = found;
	emit ownRoutesChanged();
}

QVariantList SceneSource::routePoints(const QString &route) const
{
	QVariantList result;
	QFile file(routeFile(route));

	if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) { return result; }

	QTextStream stream(&file);

	for (int line = 1; !stream.atEnd(); line++) {
		const QStringList words = stream.readLine().section('#', 0, 0).split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);

		if (words.size() >= 3 && words[0] == "git") {
			bool x = false, y = false;
			const QVariantMap point{{"x", words[1].toDouble(&x)}, {"y", words[2].toDouble(&y)}, {"line", line}};

			if (x && y) { result << point; }
		}
	}

	return result;
}

bool SceneSource::startRoute(const QString &route, const QString &section, int percent)
{
	const QString file = route.contains('/') || _routes.contains(route) ? QString() : routeFile(route);
	_routeSent = routeRequest(file.isEmpty() ? route : file, section, percent);
	emit changed();

	if (!_routePub) { return false; }

	gz::msgs::StringMsg msg;
	msg.set_data(_routeSent.toStdString());
	return _routePub.Publish(msg);
}

bool SceneSource::setRouteSpeed(double speed)
{
	if (!(speed == 0.0 || (speed >= SPEED_MIN && speed <= SPEED_MAX))) { return false; } // NaN too

	_speedSent = speed;
	_speedRequests++;
	emit changed();

	if (!_speedPub) { return false; }

	gz::msgs::Double msg;
	msg.set_data(speed);
	return _speedPub.Publish(msg);
}

double SceneSource::parseSpeed(const QString &text)
{
	bool ok = false;
	const double speed = QString(text).replace(',', '.').trimmed().toDouble(&ok);
	return ok && speed >= SPEED_MIN && speed <= SPEED_MAX ? speed : -1;
}

QString SceneSource::routeRequest(const QString &route, const QString &section, int percent)
{
	if (section.isEmpty()) { return route; }

	return route + " " + section + (percent > 0 && percent < 100 ? " " + QString::number(percent) : QString());
}

bool SceneSource::sendDirection(double speed, double theta)
{
	_directionCommands++;
	emit changed();

	if (!_directionPub) { return false; }

	gz::msgs::CmdVel2D msg;
	msg.set_velocity(speed);
	msg.set_theta(theta);
	return _directionPub.Publish(msg);
}

// gz-transport thread: the person's height (InsanHareket, INSAN_BOYU)
void SceneSource::heightArrived(const gz::msgs::Double &msg)
{
	QMutexLocker lock(&_lock);
	_o.personHeight = msg.data();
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
	_o.droneX = drone->position().x();
	_o.droneY = drone->position().y();
	_o.yaw = yaw;
	// tilt: the angle between the drone's up axis and the world's up axis
	_o.tilt = std::acos(std::clamp(1 - 2 * (q.x() * q.x() + q.y() * q.y()), -1.0, 1.0)) * 180 / M_PI;

	// speeds from the change of place over the poses' own sim time (smoothed a little: poses come ~50/s)
	const double stamp = msg.header().stamp().sec() + msg.header().stamp().nsec() * 1e-9;
	const double dt = stamp - _prevStamp;

	if (_prevStamp >= 0 && dt >= 0.05 && dt < 1.0) {
		const double vd = std::hypot(drone->position().x() - _prevDrone[0], drone->position().y() - _prevDrone[1]) / dt;
		_o.droneSpeed += 0.5 * (vd - _o.droneSpeed);

		if (person) {
			const double vp = std::hypot(person->position().x() - _prevPerson[0], person->position().y() - _prevPerson[1]) / dt;
			_o.personSpeed += 0.5 * (vp - _o.personSpeed);
		}
	}

	if (_prevStamp < 0 || dt >= 0.05 || dt < 0) { // keep a step of at least 50 ms; a sim that started again starts anew
		_prevStamp = stamp;
		_prevDrone[0] = drone->position().x();
		_prevDrone[1] = drone->position().y();

		if (person) {
			_prevPerson[0] = person->position().x();
			_prevPerson[1] = person->position().y();
		}
	}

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

// gz-transport thread: sim_kutu_paylas's box of the newest frame
void SceneSource::boxArrived(const gz::msgs::Float_V &msg)
{
	QVariantList box;

	for (const float v : msg.data()) { box << double(v); }

	QMutexLocker lock(&_lock);
	_o.lastBoxMs = nowMs();
	_o.box = box.size() >= 5 ? box : QVariantList();

	if (msg.has_header() && msg.header().has_stamp()) {
		_boxes.add(msg.header().stamp().sec() + msg.header().stamp().nsec() * 1e-9, _o.box);
	}
}

QVariantList SceneSource::boxAt(double stamp)
{
	QMutexLocker lock(&_lock);
	return _boxes.nearest(stamp);
}

void BoxHistory::add(double stamp, const QVariantList &box)
{
	if (!_boxes.empty() && stamp < _boxes.back().first) { _boxes.clear(); }

	_boxes.emplace_back(stamp, box);

	while (!_boxes.empty() && _boxes.front().first < stamp - KEEP_S) { _boxes.pop_front(); }
}

QVariantList BoxHistory::nearest(double stamp) const
{
	const std::pair<double, QVariantList> *best = nullptr;

	for (const auto &b : _boxes) {
		if (!best || std::abs(b.first - stamp) < std::abs(best->first - stamp)) { best = &b; }
	}

	return best && std::abs(best->first - stamp) <= WITHIN_S ? best->second : QVariantList();
}

void SceneSource::refresh()
{
	{
		QMutexLocker lock(&_lock);
		_g = _o;
	}
	_g.live = _g.lastPoseMs > 0 && nowMs() - _g.lastPoseMs < 2000;
	_g.boxLive = _g.lastBoxMs > 0 && nowMs() - _g.lastBoxMs < 1000;

	if (!_g.live) {
		_g.droneSeen = false;
		_g.personSeen = false;
	}

	emit changed();
}
