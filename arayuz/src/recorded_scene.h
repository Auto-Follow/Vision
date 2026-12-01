// The scene of a recorded trial at the playback's moment (spec 14b): the properties of SceneSource that the "Üstten
// görünüm" and "Sayılar" panels draw, from the trial's ground truth (gercek_degerler.csv, read once by TrialTimeline on
// its worker thread) instead of Gazebo, which is not listened to. Like the live scene, at most ten changes a second.
// The panels read it while a trial plays and go back to the live scene when the playback ends.
#pragma once

#include "trial_timeline.h"

#include <QObject>
#include <QTimer>
#include <QVariantList>

class RecordedScene : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool live READ live NOTIFY changed)            // a row of the trial is drawn
	Q_PROPERTY(bool droneSeen READ droneSeen NOTIFY changed)
	Q_PROPERTY(bool personSeen READ personSeen NOTIFY changed)
	Q_PROPERTY(double ahead READ ahead NOTIFY changed)          // [m] person ahead of the drone (drone's heading)
	Q_PROPERTY(double rightM READ rightM NOTIFY changed)        // [m] person to the right of the drone
	Q_PROPERTY(double groundDistance READ groundDistance NOTIFY changed) // [m] on the ground
	Q_PROPERTY(double bearing READ bearing NOTIFY changed)       // [deg] + = right of the heading
	Q_PROPERTY(double droneHeight READ droneHeight NOTIFY changed) // [m] above the ground (z)
	Q_PROPERTY(double droneTilt READ droneTilt NOTIFY changed)     // [deg] from level (roll and pitch together)
	Q_PROPERTY(double droneSpeed READ droneSpeed NOTIFY changed)   // [m/s] the file's own
	Q_PROPERTY(double personSpeed READ personSpeed NOTIFY changed) // [m/s]
	Q_PROPERTY(double droneYaw READ droneYaw NOTIFY changed)       // [rad] Gazebo ENU, from x to the left
	Q_PROPERTY(double droneX READ droneX NOTIFY changed)           // [m] Gazebo's world, east
	Q_PROPERTY(double droneY READ droneY NOTIFY changed)           // [m] Gazebo's world, north
	Q_PROPERTY(double personHeight READ personHeight NOTIFY changed) // [m], -1 = not in the file
	Q_PROPERTY(bool boxLive READ boxLive NOTIFY changed)           // the row has a box (the person is not behind the camera)
	Q_PROPERTY(QVariantList box READ box NOTIFY changed)           // [u_min, v_min, u_max, v_max, visible] as sim_kutu_paylas
	Q_PROPERTY(QString routeText READ routeText NOTIFY changed)    // as the plugin says it: "<route> <section> %<n>"
	Q_PROPERTY(QString route READ route NOTIFY changed)
	Q_PROPERTY(QString section READ section NOTIFY changed)
	Q_PROPERTY(int percent READ percent NOTIFY changed)            // [%] of the route, -1 = no route
	Q_PROPERTY(double rowTime READ rowTime NOTIFY changed)         // [s, sim] the drawn row's time, -1 = none

public:
	struct Values {
		bool live{false}, droneSeen{false}, personSeen{false}, boxLive{false};
		double ahead{0}, rightM{0}, distance{0}, angle{0}, altitude{0}, tilt{0}, droneSpeed{0}, personSpeed{0}, yaw{0};
		double droneX{0}, droneY{0}, personHeight{-1}, rowTime{-1};
		QVariantList box;
		QString routeText, route, section;
		int percent{-1};
	};

	explicit RecordedScene(const TrialTimeline *timeline, QObject *parent = nullptr);

	// the playback's sim time; a negative one draws nothing (the playback ended). Cheap: the next tick draws it.
	Q_INVOKABLE void setTime(double t);
	// the box of the trial's moment t (sim time) as box gives it, [] when that row has none or there is no row; at once,
	// not at the next tick: a playback's picture asks for the moment of its own frame (r7 B1)
	Q_INVOKABLE QVariantList boxAt(double t) const;
	// a row of the file as the live scene would have said it (the same arithmetic as SceneSource)
	static Values valuesOf(const TrialTimeline::SceneRow &row);

	bool live() const { return _v.live; }
	bool droneSeen() const { return _v.droneSeen; }
	bool personSeen() const { return _v.personSeen; }
	double ahead() const { return _v.ahead; }
	double rightM() const { return _v.rightM; }
	double groundDistance() const { return _v.distance; }
	double bearing() const { return _v.angle; }
	double droneHeight() const { return _v.altitude; }
	double droneTilt() const { return _v.tilt; }
	double droneSpeed() const { return _v.droneSpeed; }
	double personSpeed() const { return _v.personSpeed; }
	double droneYaw() const { return _v.yaw; }
	double droneX() const { return _v.droneX; }
	double droneY() const { return _v.droneY; }
	double personHeight() const { return _v.personHeight; }
	bool boxLive() const { return _v.boxLive; }
	QVariantList box() const { return _v.box; }
	QString routeText() const { return _v.routeText; }
	QString route() const { return _v.route; }
	QString section() const { return _v.section; }
	int percent() const { return _v.percent; }
	double rowTime() const { return _v.rowTime; }

signals:
	void changed();

private:
	void tick();

	const TrialTimeline *_timeline;
	double _t{-1}, _drawnT{-2};
	bool _drawnReady{false};
	Values _v;
	QTimer _timer;
};
