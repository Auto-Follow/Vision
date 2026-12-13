// PX4's state from MAVLink, read only. The interface listens on a UDP port where QGroundControl forwards every MAVLink
// message ("MAVLink forwarding", default localhost:14445; assumption H17, update when m05/m24 is written); it never
// sends anything back, so it cannot command the drone through this path. The frames are decoded (MavlinkDecoder) on a
// thread of their own: PX4 sends hundreds of messages a second and none of them may cost the window thread anything.
// The window thread copies a summary five times a second and makes the health summary five times a second, the two
// in turn 100 ms apart (spec 14a: one event of the window thread never re-evaluates the bindings of both); PX4's text
// messages (STATUSTEXT) come out as a signal. The attitude of the 3D attitude view does not wait for the summary: each
// new ATTITUDE of the shown PX4 is handed to the window thread as it comes (attitude, attitudeChanged: 15 a second on
// PX4's ground station link; the newest only, never queued up), only the view reads it.
#pragma once

#include "mavlink_decoder.h"

#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QThread>
#include <QTimer>
#include <QVariantList>

class QUdpSocket;

class MavlinkSource : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool connected READ connected NOTIFY changed)       // a HEARTBEAT of the autopilot in the last 3 s
	Q_PROPERTY(bool everConnected READ everConnected NOTIFY changed) // a heartbeat was seen since the window opened
	Q_PROPERTY(bool portOpen READ portOpen NOTIFY changed)         // the UDP port could be bound
	Q_PROPERTY(int port READ port CONSTANT)
	Q_PROPERTY(QString flightMode READ flightMode NOTIFY changed)  // PX4's flight mode, as QGC names it
	Q_PROPERTY(bool armed READ armed NOTIFY changed)
	Q_PROPERTY(double altitude READ altitude NOTIFY changed)       // [m] above home (relative_alt)
	Q_PROPERTY(double groundSpeed READ groundSpeed NOTIFY changed) // [m/s]
	Q_PROPERTY(double roll READ roll NOTIFY changed)               // [rad]
	Q_PROPERTY(double pitch READ pitch NOTIFY changed)             // [rad]
	Q_PROPERTY(bool attitudeSeen READ attitudeSeen NOTIFY changed)
	// the 3D attitude view: {has, roll, pitch, yaw} [deg] of the newest ATTITUDE, as it comes (not with the summary)
	Q_PROPERTY(QVariantMap attitude READ attitude NOTIFY attitudeChanged)
	Q_PROPERTY(double attitudeRate READ attitudeRate NOTIFY changed) // [1/s] ATTITUDE coming, 0 = none for 2 s
	Q_PROPERTY(int battery READ battery NOTIFY changed)            // [%], -1 = not known
	Q_PROPERTY(int radioErrors READ radioErrors NOTIFY changed)    // packets received with errors
	Q_PROPERTY(int batteryState READ batteryState NOTIFY changed)  // PX4's warning level (MavlinkDecoder::batteryState)
	Q_PROPERTY(double batteryAge READ batteryAge NOTIFY changed)   // [s] since the battery was last heard of, -1 = never
	// r6 N7: older than 3 of its measured intervals (at least 5 s); its interval [s]
	Q_PROPERTY(bool batteryStale READ batteryStale NOTIFY changed)
	Q_PROPERTY(double batteryInterval READ batteryInterval NOTIFY changed)
	Q_PROPERTY(double radioAge READ radioAge NOTIFY changed)       // [s] since the last RADIO_STATUS, -1 = never
	Q_PROPERTY(double msgRate READ msgRate NOTIFY changed)         // [messages/s] decoded
	Q_PROPERTY(int sysId READ sysId NOTIFY changed)                // system id of the PX4 shown (the first heard: r6 K3)
	Q_PROPERTY(int otherSysId READ otherSysId NOTIFY changed)      // another autopilot QGC forwards (r4 D3), 0 = none
	// r6 K2: two PX4 send with the shown system id (their clocks in turn): the values shown are a mix of the two
	Q_PROPERTY(bool duplicateSysId READ duplicateSysId NOTIFY changed)
	// ak: the decoder's mode, the window's (sim: a PX4 first heard after the shown one fell silent takes its place)
	Q_PROPERTY(bool simMode READ simMode NOTIFY changed)
	Q_PROPERTY(QVariantList modes READ modes NOTIFY changed)       // [{name, customMode, selectable}] from AVAILABLE_MODES
	// whose list modes is: "qgc" (forwarded by QGC), "kopru" (the PX4 bridge's, only in the sim: mk 01.12), "" none
	Q_PROPERTY(QString modesSource READ modesSource NOTIFY changed)
	Q_PROPERTY(QVariantMap health READ health NOTIFY healthChanged) // spec 11: link, vibration, ekf, radio (MavlinkDecoder::health)
	// tlm (07.12): the values of QGC's telemetry bar, as QGC v5.1.4 computes them (MavlinkDecoder::qgcValues)
	Q_PROPERTY(QVariantMap qgc READ qgc NOTIFY changed)

public:
	explicit MavlinkSource(int port, QObject *parent = nullptr);
	~MavlinkSource() override;

	bool connected() const { return _connected; }
	bool everConnected() const { return _summary.heartbeatSeen(); }
	bool portOpen() const { return _portOpen; }
	int port() const { return _port; }
	QString flightMode() const { return _summary.flightMode(); }
	bool armed() const { return _summary.armed(); }
	double altitude() const { return _summary.altitude(); }
	double groundSpeed() const { return _summary.groundSpeed(); }
	double roll() const { return _summary.roll(); }
	double pitch() const { return _summary.pitch(); }
	bool attitudeSeen() const { return _summary.attitudeSeen(); }
	QVariantMap attitude() const { return _attitude; }
	double attitudeRate() const { return _attitudeRate; }
	int battery() const { return _summary.battery(); }
	int radioErrors() const { return _summary.radioErrors(); }
	int batteryState() const { return _summary.batteryState(); }
	double batteryAge() const { return _batteryAge; }
	bool batteryStale() const { return _batteryStale; }
	double batteryInterval() const { return _summary.batteryInterval(); }
	double radioAge() const { return _radioAge; }
	double msgRate() const { return _msgRate; }
	int sysId() const { return _summary.sysId(); }
	int otherSysId() const { return _otherSysId; }
	bool duplicateSysId() const { return _duplicateSysId; }
	bool simMode() const { return _simMode; }
	void setSimMode(bool sim);          // to the reader's decoder (MavlinkDecoder::setSimMode)
	// ak: follows the window's "mode" property ("sim" / "real": --kip, the remembered one, the top bar's switch)
	void followMode(QObject *window);
	QVariantList modes() const;
	QString modesSource() const { return _summary.modesSource(); }
	QVariantMap health() const { return _health; }
	QVariantMap qgc() const { return _qgc; }
	// mk (01.12): the PX4 bridge's mode list (Px4Bridge::availableModes; empty: none), to the reader's decoder
	// (MavlinkDecoder::setBridgeModes); not used while two PX4 send with the shown system id (duplicateSysId)
	void setBridgeModes(const QVariantMap &available);
	Q_INVOKABLE QString modeNameOf(double customMode) const { return _summary.modeName(quint32(customMode)); }

	Q_INVOKABLE bool hasMode(const QString &name) const; // PX4's mode list has it and it can be selected
	// the mode of this name is PX4's first external mode (EXTERNAL1): the only one "commander mode ext1" selects (r4 D1)
	Q_INVOKABLE bool isFirstExternalMode(const QString &name) const;

signals:
	void changed();
	void healthChanged();
	void attitudeChanged();
	void textArrived(int severity, const QString &text); // PX4's STATUSTEXT, on the window thread

private slots:
	void readWindowMode();              // window thread: the followed window's mode changed

private:
	void startReading();                // reader thread
	void read();                        // reader thread
	void tick();                        // window thread, every 100 ms: refresh and refreshHealth in turn
	void refresh();                     // window thread
	void refreshHealth();               // window thread
	void takeAttitude();                // window thread: the newest ATTITUDE, asked for by the reader

	int _port;
	QThread _reader;
	QUdpSocket *_socket{nullptr};       // lives in _reader
	QMutex _lock;
	MavlinkDecoder _decoder;            // written by the reader thread, under _lock
	bool _readerPortOpen{false};        // under _lock
	MavlinkDecoder _summary;            // copy for the window thread
	bool _portOpen{false}, _connected{false};
	double _batteryAge{-1}, _radioAge{-1};
	bool _batteryStale{false};
	int _otherSysId{0};
	bool _duplicateSysId{false};
	bool _simMode{false};
	QPointer<QObject> _modeWindow;
	QTimer _timer;
	bool _healthTurn{false};
	quint64 _prevFrames{0};
	double _prevMs{0}, _msgRate{0};
	QVariantMap _health;
	QVariantMap _qgc;
	QVariantMap _bridgeModes;           // the last one given (setBridgeModes)
	bool _attitudePending{false};       // under _lock: a takeAttitude() is on its way to the window thread
	quint64 _attitudeCount{0};          // the window's: the last ATTITUDE taken
	QVariantMap _attitude{{"has", false}, {"roll", 0.0}, {"pitch", 0.0}, {"yaw", 0.0}};
	double _attitudeRate{0};
};
