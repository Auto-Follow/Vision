// The simulation's scene, as Gazebo tells it (sim only): where the drone and the person are (/world/<w>/pose/info),
// where in the route the person is (/model/insan/bolum), and the routes that can be walked (route files of tez/sim,
// read only). From the poses it gives the person in the drone's frame, which the "Sayılar" and "Üstten görünüm"
// panels draw, and from sim_kutu_paylas (/model/insan/kutu: [u_min, v_min, u_max, v_max, visible] of the frame, or []
// when the person is behind the camera) the share of the person inside the picture. Starting and stopping a route, and
// the speed of the routes (05.12: /model/insan/hiz, gz.msgs.Double, m/s; 0 = the route's own), are the only things it
// sends, and only to the person, never to the drone.
#pragma once

#include "gz_guard.h"

#include <QMutex>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

#include <deque>
#include <memory>
#include <utility>

#include <gz/msgs/double.pb.h>
#include <gz/msgs/float_v.pb.h>
#include <gz/msgs/pose_v.pb.h>
#include <gz/msgs/stringmsg.pb.h>
#include <gz/transport/Node.hh>

// sim_kutu_paylas's boxes of the last ~1 s, each with the sim stamp of its camera frame: while the camera panel
// shows the frame the chain's boxes belong to (~60 ms old), the ground truth box is that frame's too, not the newest.
class BoxHistory
{
public:
	static constexpr double KEEP_S = 1.0;   // [s] of sim time kept before the newest box
	static constexpr double WITHIN_S = 0.05; // [s] the nearest box farther than this is no box (as the camera's 50 ms)

	void add(double stamp, const QVariantList &box); // a stamp going back (a new sim) starts again
	QVariantList nearest(double stamp) const;        // empty: no box near that frame
	int size() const { return int(_boxes.size()); }

private:
	std::deque<std::pair<double, QVariantList>> _boxes;
};

class SceneSource : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool live READ live NOTIFY changed)            // poses arrived in the last 2 s
	Q_PROPERTY(bool droneSeen READ droneSeen NOTIFY changed)
	Q_PROPERTY(bool personSeen READ personSeen NOTIFY changed)
	Q_PROPERTY(double ahead READ ahead NOTIFY changed)          // [m] person ahead of the drone (drone's heading)
	Q_PROPERTY(double rightM READ rightM NOTIFY changed)              // [m] person to the right of the drone
	Q_PROPERTY(double groundDistance READ groundDistance NOTIFY changed) // [m] on the ground
	Q_PROPERTY(double bearing READ bearing NOTIFY changed)       // [deg] + = right of the heading
	Q_PROPERTY(double droneHeight READ droneHeight NOTIFY changed) // [m] above the ground (z)
	Q_PROPERTY(double droneTilt READ droneTilt NOTIFY changed)     // [deg] from level (roll and pitch together)
	Q_PROPERTY(double droneSpeed READ droneSpeed NOTIFY changed)   // [m/s] over the ground, from the poses' sim time
	Q_PROPERTY(double personSpeed READ personSpeed NOTIFY changed) // [m/s]
	Q_PROPERTY(double droneYaw READ droneYaw NOTIFY changed)       // [rad] Gazebo ENU, from x to the left
	Q_PROPERTY(double droneX READ droneX NOTIFY changed)           // [m] Gazebo's world, east
	Q_PROPERTY(double droneY READ droneY NOTIFY changed)           // [m] Gazebo's world, north
	Q_PROPERTY(double personHeight READ personHeight NOTIFY changed) // [m] /model/insan/boy, -1 = not told
	Q_PROPERTY(int directionCommands READ directionCommands NOTIFY changed) // cmd_yon messages sent (tests, Ctrl+D)
	Q_PROPERTY(double speedSent READ speedSent NOTIFY changed)     // [m/s] the last speed of the routes asked (-1: none)
	Q_PROPERTY(int speedRequests READ speedRequests NOTIFY changed) // how many times it was asked (tests)
	Q_PROPERTY(bool boxLive READ boxLive NOTIFY changed)           // sim_kutu_paylas sent a box in the last 1 s
	Q_PROPERTY(QVariantList box READ box NOTIFY changed)           // the newest box (empty: behind the camera)
	Q_PROPERTY(QString routeText READ routeText NOTIFY changed)  // the plugin's words: "<route> <section> %<n>"
	Q_PROPERTY(QString route READ route NOTIFY changed)
	Q_PROPERTY(QString section READ section NOTIFY changed)
	Q_PROPERTY(int percent READ percent NOTIFY changed)              // [%] of the route, -1 = no route
	Q_PROPERTY(QStringList routes READ routes CONSTANT)
	Q_PROPERTY(QString routeSent READ routeSent NOTIFY changed)    // the last route request ("" = none)
	Q_PROPERTY(QStringList ownRoutes READ ownRoutes NOTIFY ownRoutesChanged)
	Q_PROPERTY(QString routeFolder READ routeFolder CONSTANT)

public:
	SceneSource(const QString &world, const QString &dronePrefix, const QString &personModel, const QString &personName,
		     const QString &routeFolder, bool listen, QObject *parent = nullptr);
	~SceneSource() override;

	bool live() const { return _g.live; }
	bool droneSeen() const { return _g.droneSeen; }
	bool personSeen() const { return _g.personSeen; }
	double ahead() const { return _g.ahead; }
	double rightM() const { return _g.rightM; }
	double groundDistance() const { return _g.distance; }
	double bearing() const { return _g.angle; }
	double droneHeight() const { return _g.altitude; }
	double droneTilt() const { return _g.tilt; }
	double droneSpeed() const { return _g.droneSpeed; }
	double personSpeed() const { return _g.personSpeed; }
	bool boxLive() const { return _g.boxLive; }
	double droneYaw() const { return _g.yaw; }
	double droneX() const { return _g.droneX; }
	double droneY() const { return _g.droneY; }
	double personHeight() const { return _g.personHeight; }
	int directionCommands() const { return _directionCommands; }
	double speedSent() const { return _speedSent; }
	int speedRequests() const { return _speedRequests; }
	QVariantList box() const { return _g.box; }
	QString routeText() const { return _g.routeText; }
	QString route() const { return _g.route; }
	QString section() const { return _g.section; }
	int percent() const { return _g.percent; }
	QStringList routes() const { return _routes; }
	QStringList ownRoutes() const { return _ownRoutes; }
	QString routeSent() const { return _routeSent; }
	// the user's own routes (~/auto-follow-rotalar, then its old name), read again: at the start and before the list opens.
	// A name the repository has is not used (sim_rota and the plugin refuse it); the shapes (kalip_...) are chosen apart.
	Q_INVOKABLE void readOwnRoutes();
	// the file of a route by its name, found as the plugin finds it: the repository first, then the own folders ("" = none); a full path: itself
	Q_INVOKABLE QString routeFile(const QString &route) const;
	// the points of its "git" lines in order, {x, y, line} [m, Gazebo's world; the line in the file]: the way the person
	// walks. Also of a file by its full path (what the plugin tells of a route being walked)
	Q_INVOKABLE QVariantList routePoints(const QString &route) const;
	QString routeFolder() const { return _routeFolder; }

	Q_INVOKABLE QStringList sections(const QString &route) const; // sections of a route file, in order
	// the box of the frame with this sim stamp [s] (frame matching); empty: none within 50 ms
	Q_INVOKABLE QVariantList boxAt(double stamp);
	// percent: how far into the section (0 = its beginning). An own route goes by its full path, as sim_rota sends it.
	Q_INVOKABLE bool startRoute(const QString &route, const QString &section = QString(), int percent = 0);
	Q_INVOKABLE bool stopPerson();
	// the keyboard: speed [m/s] and world heading [rad] to /model/<person>/cmd_yon (gz.msgs.CmdVel2D)
	Q_INVOKABLE bool sendDirection(double speed, double theta);
	// the speed of every "git" line of the routes, at once (InsanHareket): [m/s] 0.3 to 6, or 0 for the route's
	// own speeds, to /model/<person>/hiz (gz.msgs.Double). False (nothing sent) for any other value, or without Gazebo.
	Q_INVOKABLE bool setRouteSpeed(double speed);
	// what the Özel box of Rota's Hız reads: a speed in m/s (a comma or a point), -1 if it is not one from
	// SPEED_MIN to SPEED_MAX (the plugin's limits: RotaDosyasi.hpp, kChosenSpeedMin / kChosenSpeedMax)
	Q_INVOKABLE static double parseSpeed(const QString &text);
	static constexpr double SPEED_MIN = 0.3, SPEED_MAX = 6.0;
	// what /model/<person>/rota is sent: "<route>", "<route> <section>" or "<route> <section> <percent>"
	static QString routeRequest(const QString &route, const QString &section, int percent = 0);

signals:
	void changed();
	void ownRoutesChanged();

private:
	struct State {
		bool live{false}, droneSeen{false}, personSeen{false}, boxLive{false};
		double ahead{0}, rightM{0}, distance{0}, angle{0}, altitude{0}, tilt{0}, droneSpeed{0}, personSpeed{0}, yaw{0};
		double droneX{0}, droneY{0};
		double personHeight{-1};
		QVariantList box;
		double lastBoxMs{0};
		QString routeText, route, section;
		int percent{-1};
		double lastPoseMs{0};
	};

	void posesArrived(const gz::msgs::Pose_V &msg);
	void sectionArrived(const gz::msgs::StringMsg &msg);
	void boxArrived(const gz::msgs::Float_V &msg);
	void heightArrived(const gz::msgs::Double &msg);
	void refresh();

	QString _world, _dronePrefix, _personModel, _personName, _routeFolder;
	QStringList _routes, _ownRoutes;
	QString _routeSent;
	std::unique_ptr<gz::transport::Node> _node;
	std::shared_ptr<GzGuard> _guard{std::make_shared<GzGuard>()}; // its callbacks go through it (gz_guard.h)
	gz::transport::Node::Publisher _routePub, _velocityPub, _directionPub, _speedPub;
	int _directionCommands{0};
	double _speedSent{-1};
	int _speedRequests{0};
	QMutex _lock;
	State _o, _g;
	BoxHistory _boxes;                     // under _lock
	double _prevStamp{-1};                 // [s] sim time of the previous poses (for the speeds)
	double _prevDrone[2]{}, _prevPerson[2]{};
	QTimer _timer;
};
