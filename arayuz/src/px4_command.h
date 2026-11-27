// Take-off and landing buttons of the sim (kararlar K6): the same as typing "commander takeoff" / "commander land"
// in pxh>, done with PX4's own client program (px4-commander --instance <n> ...), so no MAVLink port is needed and
// QGroundControl stays the only ground station that commands the drone. Shown only in the sim mode; real flight
// stays with QGC and the RC. The command line is shown to the user, so the same can be typed in a terminal.
#pragma once

#include <QObject>
#include <QProcess>

class Px4Command : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QString result READ result NOTIFY resultChanged)     // what the last command answered
	Q_PROPERTY(bool running READ running NOTIFY resultChanged)
	Q_PROPERTY(bool available READ available NOTIFY targetChanged) // the client program was found
	Q_PROPERTY(int instance READ instance NOTIFY targetChanged)

public:
	Px4Command(const QString &clientDir, int sample, QObject *parent = nullptr);
	QString result() const { return _result; }
	bool running() const { return _process.state() != QProcess::NotRunning; }
	bool available() const { return !_client.isEmpty(); }
	int instance() const { return _instance; }

	// the PX4 that runs: its Autopilot folder and instance (from the process finder), so the command reaches it
	Q_INVOKABLE void setTarget(const QString &autopilotDir, int instance);
	Q_INVOKABLE QString commandLine(const QString &what) const; // e.g. "px4-commander --instance 0 takeoff"
	Q_INVOKABLE void run(const QString &what);              // "takeoff", "land", "mode ext1", "mode auto:loiter" only
	Q_INVOKABLE bool openGazebo();                               // Gazebo's own window: gz sim -g (detached)

signals:
	void resultChanged();
	void targetChanged();

private:
	QString _client;
	int _instance;
	QProcess _process;
	QString _result;
};
