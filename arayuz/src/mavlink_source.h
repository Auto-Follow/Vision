// PX4's state from MAVLink, read only. The interface listens on a UDP port where QGroundControl forwards every MAVLink
// message ("MAVLink forwarding", default localhost:14445); it never sends anything back, so it cannot command the
// drone through this path. The few messages needed are decoded by hand (HEARTBEAT, SYS_STATUS, GLOBAL_POSITION_INT,
// RADIO_STATUS), with their checksum checked, on a thread of their own: PX4 sends hundreds of messages a second and
// none of them may cost the window thread anything. The window thread copies a summary five times a second.
#pragma once

#include <QMutex>
#include <QObject>
#include <QThread>
#include <QTimer>

class QUdpSocket;

class MavlinkSource : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool connected READ connected NOTIFY changed)             // a HEARTBEAT of the autopilot in the last 3 s
	Q_PROPERTY(bool portOpen READ portOpen NOTIFY changed)       // the UDP port could be bound
	Q_PROPERTY(int port READ port CONSTANT)
	Q_PROPERTY(QString flightMode READ flightMode NOTIFY changed)              // PX4's flight mode, as QGC names it
	Q_PROPERTY(bool armed READ armed NOTIFY changed)       // armed
	Q_PROPERTY(double altitude READ altitude NOTIFY changed)   // [m] above home (relative_alt)
	Q_PROPERTY(int battery READ battery NOTIFY changed)          // [%], -1 = not known
	Q_PROPERTY(int radio READ radio NOTIFY changed)            // [%] RSSI of the telemetry radio, -1 = none
	Q_PROPERTY(double msgRate READ msgRate NOTIFY changed)   // [messages/s] decoded
	Q_PROPERTY(int sysId READ sysId NOTIFY changed)            // system id of the autopilot

public:
	explicit MavlinkSource(int port, QObject *parent = nullptr);
	~MavlinkSource() override;

	bool connected() const { return _g.connected; }
	bool portOpen() const { return _g.portOpen; }
	int port() const { return _port; }
	QString flightMode() const { return _g.flightMode; }
	bool armed() const { return _g.armed; }
	double altitude() const { return _g.altitude; }
	int battery() const { return _g.battery; }
	int radio() const { return _g.radio; }
	double msgRate() const { return _g.msgRate; }
	int sysId() const { return _g.sysId; }

	static QString px4ModeName(quint32 customMode); // PX4 custom_mode -> name

signals:
	void changed();

private:
	struct State {
		bool connected{false}, portOpen{false}, armed{false};
		QString flightMode;
		double altitude{0}, msgRate{0};
		int battery{-1}, radio{-1}, sysId{0};
		double lastHeartbeatMs{0};
		quint64 msgCount{0};
	};

	void startReading();   // reader thread
	void read();          // reader thread
	void parse(const QByteArray &buf); // reader thread
	void msg(quint32 msgId, int sysId, int compId, const uchar *payload, int len); // reader thread
	void refresh();     // window thread

	int _port;
	QThread _reader;
	QUdpSocket *_socket{nullptr}; // lives in _reader
	QMutex _lock;
	State _o;  // written by the reader thread
	State _g;  // copy for the window thread
	QTimer _timer;
	quint64 _prevCount{0};
	double _prevMs{0};
};
