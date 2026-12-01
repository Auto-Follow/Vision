// Take-off and landing buttons of the sim (kararlar K6): the same as typing "commander takeoff" / "commander land"
// in pxh>, done with PX4's own client program (px4-commander --instance <n> ...), so no MAVLink port is needed and
// QGroundControl stays the only ground station that commands the drone. Shown only in the sim mode; real flight
// stays with QGC and the RC. The command line is shown to the user, so the same can be typed in a terminal.
#pragma once

#include <QObject>
#include <QProcess>

// No request is ever dropped silently (r4 O1, O2): while the client runs (in a paused sim "commander takeoff" waits for
// PX4's stopped clock: lockstep), a new request waits in a queue and goes when the one before it is done, as when typed
// one after another in pxh>. Every request, its waiting and the client's answer are reported for Olaylar. The client's
// "Tamam" is not PX4's acceptance: commander returns 0 for a refused command too (Commander.cpp, v1.17); PX4's answer
// is the mode / armed state and its STATUSTEXT.
class Px4Command : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QString result READ result NOTIFY resultChanged)     // what the last command answered
	Q_PROPERTY(bool running READ running NOTIFY resultChanged)
	Q_PROPERTY(QString current READ current NOTIFY resultChanged)   // the command the client runs now ("commander land")
	Q_PROPERTY(int waiting READ waiting NOTIFY resultChanged)       // requests in the queue
	Q_PROPERTY(bool available READ available NOTIFY targetChanged) // the client program was found
	Q_PROPERTY(int instance READ instance NOTIFY targetChanged)

public:
	static constexpr int QUEUE_MAX = 4;

	Px4Command(const QString &clientDir, int sample, QObject *parent = nullptr);
	~Px4Command() override;
	QString result() const { return _result; }
	bool running() const { return _process.state() != QProcess::NotRunning; }
	QString current() const { return running() ? "commander " + _current : QString(); }
	int waiting() const { return int(_queue.size()); }
	bool available() const { return !_client.isEmpty(); }
	int instance() const { return _instance; }

	// the PX4 that runs: its Autopilot folder and instance (from the process finder), so the command reaches it
	Q_INVOKABLE void setTarget(const QString &autopilotDir, int instance);
	Q_INVOKABLE QString commandLine(const QString &what) const; // e.g. "px4-commander --instance 0 takeoff"
	// "takeoff", "land", "mode ext1", "mode auto:loiter" only; 1 = started, 2 = waits in the queue, 0 = refused (said why)
	Q_INVOKABLE int run(const QString &what);
	Q_INVOKABLE bool openGazebo();                               // Gazebo's own window: gz sim -g (setsid bash -i)

signals:
	void resultChanged();
	void targetChanged();
	void report(const QString &text, int kind);    // a line for Olaylar; kind: 1 information, 2 warning, 3 fault
	void finished(const QString &what, bool ok);   // the client is done with a request (ok: it returned 0)

private:
	void start(const QString &what);
	void done(const QString &answer, int kind, bool ok, bool started); // started: the client ran (not a failed start)

	QString _client;
	int _instance;
	QProcess _process;
	QString _result, _current;
	QStringList _queue;
};
