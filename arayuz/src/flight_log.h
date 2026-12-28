// A trial's PX4 log (px4.ulg) for the playback: the values of QGC's telemetry bar, its battery and the attitude, at any
// moment of the flight. Read once on a worker thread (TrialTimeline) straight from the ULog file (docs.px4.io, "ULog
// File Format"): only the eight topics needed, thinned out; no Python, no other program.
// The numbers are the ones QGC would have shown: from the topics PX4's own MAVLink streams send them from (ALTITUDE,
// VFR_HUD, GLOBAL_POSITION_INT, HOME_POSITION, ATTITUDE, BATTERY_STATUS) with QGC's arithmetic (MavlinkDecoder).
// The log's clock is the trial's: PX4 SITL runs on the sim's time.
#pragma once

#include "health.h"

#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QVector>

#include <cmath>

class FlightLog
{
public:
	struct Attitude { double t{0}; float roll{0}, pitch{0}, yaw{0}; };              // [s], [deg]; yaw 0-360
	struct Local { double t{0}; float speed{NAN}, climb{NAN}, down{NAN}; };         // [m/s], [m] vehicle_local_position.z
	struct Global { double t{0}, lat{NAN}, lon{NAN}, flown{0}; };                   // [deg]; flown: QGC's flight distance [m]
	struct Home { double t{0}, lat{NAN}, lon{NAN}; float down{NAN}; };              // NAN: not valid
	struct Battery { double t{0}; float percent{NAN}, volt{NAN}, ampere{NAN}; int state{0}; }; // state: MAV_BATTERY_CHARGE_STATE
	// [s] since: vehicle_status.armed_time; cut: that arm is before the log, the distance counts from the log's start
	struct Armed { double t{0}; bool armed{false}; double since{0}; bool cut{false}; };

	struct Gps { double t{0}; health::GpsFix fix; };                                // sensor_gps 0, what GPS_RAW_INT sends
	struct Follow { double t{0}; int state{-1}; };                                  // auto_follow_status.state

	QVector<Attitude> attitude;
	QVector<Local> local;
	QVector<Global> global;
	QVector<Home> home;
	QVector<Battery> battery;
	QVector<Armed> armed;        // only the changes
	QVector<Gps> gps;
	QVector<Follow> follow;      // only the changes
	QString problem;             // Turkish: why there is nothing, or a file that ends before its time

	bool empty() const { return attitude.isEmpty() && local.isEmpty() && battery.isEmpty(); }

	// the files of one trial in order (px4.ulg, px4_2.ulg ...: PX4's logger was started again); worker thread
	static FlightLog read(const QStringList &files);
	// a trial folder's own: px4.ulg, px4_2.ulg, ...
	static QStringList filesIn(const QString &folder);

	// the moment t [s, sim] in the form of MavlinkDecoder::qgcValues, and "attitude" {has, roll, pitch, yaw}; {} when the
	// log has nothing near t. "followState": the follow mode's own state (-1: the log has none)
	QVariantMap valuesAt(double t) const;

	static constexpr double NEAR_S = 1.0;           // a value older than this at t is not that moment's
	static constexpr double GPS_NEAR_S = 2.5;       // PX4 logs sensor_gps once a second
	static constexpr double ATTITUDE_EVERY_S = 0.018; // thinned out: at most ~50 a second
	static constexpr double OTHER_EVERY_S = 0.09;     // the others ~10 a second, as QGC gets them

private:
	bool readFile(const QString &file);
};
