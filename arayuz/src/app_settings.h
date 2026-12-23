// The "Ayarlar" window's values (spec 1): where the Autopilot folder, QGroundControl and PlotJuggler are, the ports
// and addresses the interface listens on, and the video source of the real flight mode. They live in the same ini file
// as the layout (group "settings/"). A value given on the command line (tests) wins and is not saved. Ports are bound
// when the interface opens: a changed port is used from the next opening ("yeniden açınca geçerli").
//
// Assumption (update when m05/m24 is written): real flight video is H.264/RTP on a UDP port of this computer, and the
// Vision chain's status comes from the Pi to the same status port as in the sim.
#pragma once

#include <QObject>
#include <QSettings>
#include <QVariantMap>

class AppSettings : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QString autopilotDir READ autopilotDir NOTIFY changed)
	Q_PROPERTY(QString qgcPath READ qgcPath NOTIFY changed)
	Q_PROPERTY(QString plotJugglerPath READ plotJugglerPath NOTIFY changed)
	Q_PROPERTY(int mavlinkPort READ mavlinkPort NOTIFY changed)          // QGC's MAVLink forwarding (localhost)
	Q_PROPERTY(int visionStatusPort READ visionStatusPort NOTIFY changed) // the Vision chain's status JSON
	Q_PROPERTY(QString visionCommandAddress READ visionCommandAddress NOTIFY changed) // the chain's settings channel
	Q_PROPERTY(int realVideoPort READ realVideoPort NOTIFY changed)      // real flight: H.264/RTP from the Pi
	Q_PROPERTY(int bridgePort READ bridgePort NOTIFY changed)            // the PX4 bridge's message (sim)
	Q_PROPERTY(QString bridgeRequestAddress READ bridgeRequestAddress NOTIFY changed) // the bridge's request channel
	Q_PROPERTY(QString world READ world NOTIFY changed)                  // Gazebo world of the sim
	Q_PROPERTY(QString droneModel READ droneModel NOTIFY changed)        // the drone's model name in Gazebo
	Q_PROPERTY(QString terminal READ terminal NOTIFY changed)            // the terminal "Simi aç" opens (gnome-terminal)
	Q_PROPERTY(QString visionDir READ visionDir NOTIFY changed)          // the Vision folder: its block catalogue, presets
	Q_PROPERTY(QString chainCommand READ chainCommand NOTIFY changed)    // starts the chain with a preset (vision_zinciri)
	Q_PROPERTY(QString recordCommand READ recordCommand NOTIFY changed)  // sim_kayit
	Q_PROPERTY(QString summaryCommand READ summaryCommand NOTIFY changed) // sim_ozet
	Q_PROPERTY(QString compareCommand READ compareCommand NOTIFY changed) // sim_karsilastir
	Q_PROPERTY(QString recordsDir READ recordsDir NOTIFY changed)        // ~/auto-follow-kayitlar

public:
	// file: the ini file (empty = the default one); overrides: values from the command line, never saved
	AppSettings(const QString &file, const QVariantMap &overrides, QObject *parent = nullptr);

	QString autopilotDir() const { return value("autopilotDir").toString(); }
	QString qgcPath() const { return value("qgcPath").toString(); }
	QString plotJugglerPath() const { return value("plotJugglerPath").toString(); }
	int mavlinkPort() const { return value("mavlinkPort").toInt(); }
	int visionStatusPort() const { return value("visionStatusPort").toInt(); }
	QString visionCommandAddress() const { return value("visionCommandAddress").toString(); }
	int realVideoPort() const { return value("realVideoPort").toInt(); }
	int bridgePort() const { return value("bridgePort").toInt(); }
	QString bridgeRequestAddress() const { return value("bridgeRequestAddress").toString(); }
	QString world() const { return value("world").toString(); }
	QString droneModel() const { return value("droneModel").toString(); }
	QString terminal() const { return value("terminal").toString(); }
	QString visionDir() const { return value("visionDir").toString(); }
	QString chainCommand() const { return value("chainCommand").toString(); }
	QString recordCommand() const { return value("recordCommand").toString(); }
	QString summaryCommand() const { return value("summaryCommand").toString(); }
	QString compareCommand() const { return value("compareCommand").toString(); }
	QString recordsDir() const { return value("recordsDir").toString(); }
	QString oldRecordsDir() const; // the default's name before 23.12.2026, only read; "" = another folder was chosen

	Q_INVOKABLE QVariant value(const QString &name) const;
	Q_INVOKABLE QVariant defaultValue(const QString &name) const;
	// saves one value; returns a Turkish reason when it is refused (empty when saved)
	Q_INVOKABLE QString set(const QString &name, const QVariant &value);
	Q_INVOKABLE bool isOverridden(const QString &name) const { return _overrides.contains(name); }
	// true when the value is used only from the next opening (ports, world)
	Q_INVOKABLE bool needsRestart(const QString &name) const;

	// The newest <prefix>*.AppImage in ~/Applications, then ~/Desktop (the places Ahmet keeps them); empty if none.
	Q_INVOKABLE static QString findAppImage(const QString &prefix);
	// An Autopilot folder has PX4's Makefile and the thesis sim folder (tez/sim).
	Q_INVOKABLE static bool isAutopilotDir(const QString &path);
	Q_INVOKABLE static bool isExecutableFile(const QString &path);
	Q_INVOKABLE static QString shortPath(const QString &path); // /home/<user>/... -> ~/...
	Q_INVOKABLE static QString expandPath(const QString &path); // ~/... -> /home/<user>/...

signals:
	void changed();

private:
	mutable QSettings _store;
	QVariantMap _overrides;
};
