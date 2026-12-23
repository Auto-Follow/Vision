// The rules of the sim controls (spec 5), kept out of QML and threads so they can be tested:
//  - SimOpen: the standard command "Simi aç" types into Ubuntu's terminal ("PX4 SITL"): make px4_sitl
//    gz_x500_kamera_35_duz_alan, with INSAN_BOYU=<m> in front when the person is not 1.72 m tall (a dot, whatever the
//    language of the computer), KAMERA_BOYUTU=2304x1296 when the camera is not the default 1920x1080 (k1080, 05.12:
//    the real camera's size; Autopilot tez/sim/plugins/kamera_boyutu) and HEADLESS=1 when Gazebo's own window is not
//    wanted (PX4's own switch: px4-rc.gzsim starts "gz sim -g" only without it); the folder must be an Autopilot
//    folder. The terminal runs it in an
//    interactive bash, as a line typed by hand: ~/.bashrc is read, so its exports (the team's NVIDIA PRIME lines,
//    Autopilot tez/env/VERSIONS.md) reach PX4 and Gazebo.
//  - OrphanWatch: Gazebo left behind without PX4. In a sim the interface opened: 5 s later SIGINT, 5 s after that
//    SIGTERM. In a sim opened elsewhere: after 10 s only a warning (and the "Gazebo'yu kapat" button).
//  - KeyDrive: W A S D (+ Shift) to the person's walking command (/model/insan/cmd_yon: speed and a world heading),
//    from the drone's heading at that moment (panel.md "Klavyeyle yönetme").
//  - FlightModes: what each mode of the Mod menu is: a px4-commander word. Follow Target has none in PX4 v1.17 and the
//    interface opens no MAVLink link (kararlar K12): it waits for the PX4 bridge (H27); until then "QGC'den seçin".
#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantMap>

// gz-transport's queues (hwm, 06.12): ZeroMQ keeps up to 1000 messages a connection by default, at the sender (the gz
// server: GZ_TRANSPORT_SNDHWM) and at the receiver (GZ_TRANSPORT_RCVHWM). A 1920x1080 frame of the camera is 6.2 MB, so
// one subscriber that fell behind took 13 GiB in about a minute (Follow/3_m06_Simulasyon/Deneme/ram_0612). LIMIT
// messages are 1.7 s of the 30 Hz camera, at most ~310 MB a connection; a subscriber further behind loses its oldest
// messages, the others go on. Only where the user has not set them (Autopilot sim_ortak.GZ_QUEUE_LIMIT is the same).
class GzQueues
{
public:
	static constexpr int LIMIT = 50; // [messages]
	static QStringList names() { return {"GZ_TRANSPORT_SNDHWM", "GZ_TRANSPORT_RCVHWM"}; }
	// This process (and so what it starts): LIMIT for each one not set or empty. Before the first gz-transport node:
	// gz-transport reads them when the process's first node is made.
	static void setDefaults();
	// In front of a bash line: "GZ_TRANSPORT_SNDHWM=${GZ_TRANSPORT_SNDHWM:-50} GZ_TRANSPORT_RCVHWM=${...:-50} ", expanded
	// after ~/.bashrc, so a value of the user's (environment or ~/.bashrc) stays
	static QString shellPrefix();
};

class SimOpen
{
public:
	static constexpr double DEFAULT_HEIGHT = 1.72, MIN_HEIGHT = 1.50, MAX_HEIGHT = 2.00; // [m]
	static constexpr const char *TARGET = "gz_x500_kamera_35_duz_alan";
	static constexpr const char *DEFAULT_CAMERA = "1920x1080"; // model.sdf's camera: the real one

	// The camera sizes KAMERA_BOYUTU may ask for (Autopilot KameraBoyutu.hpp), the default first
	static QStringList cameraSizes() { return {DEFAULT_CAMERA, "2304x1296"}; }
	// The line typed in the terminal, e.g. "HEADLESS=1 INSAN_BOYU=1.85 KAMERA_BOYUTU=2304x1296 make px4_sitl
	// gz_x500_kamera_35_duz_alan" (gazeboWindow false); empty and a Turkish reason in *why when the height, the camera
	// size or the folder is wrong.
	static QString commandLine(const QString &folder, double height, bool gazeboWindow, QString *why = nullptr,
				   const QString &camera = DEFAULT_CAMERA);
	// The terminal program's arguments: a window titled "PX4 SITL" running the line in the folder (gnome-terminal),
	// in an interactive bash (bash -i -c: ~/.bashrc is read, as in a terminal opened by hand); GzQueues::shellPrefix()
	// in front of the line (not shown in the dialog), so make, PX4 and gz sim get them whatever the terminal passes on
	static QStringList terminalArguments(const QString &folder, const QString &line);
	// sim_acilis (06.12): the same, with the line run by script (util-linux, in every Ubuntu: PX4 still has a terminal,
	// so pxh> and Ctrl+C are as before) that writes everything the terminal shows into log, and the line's exit code
	// written into exitFile when it ends. The terminal window closes when the line ends, as before: the interface reads
	// the reason from these two files (SimLaunch).
	static QStringList terminalArguments(const QString &folder, const QString &line, const QString &log,
					     const QString &exitFile);
	// a word for bash in single quotes
	static QString shellQuote(const QString &word);
	// Gazebo's own window opened later on the running sim (Paneller → "Gazebo penceresini aç"): setsid's arguments, an
	// interactive bash in a session of its own (no terminal) running gz sim -g, so ~/.bashrc's exports reach the window
	// too, even when the interface was opened from the menu; GzQueues::shellPrefix() in front
	static QStringList gazeboWindowArguments();
	// "1,85" or "1.85" -> 1.85; NaN when it is not a number
	static double parseHeight(const QString &text);
};

class OrphanWatch
{
public:
	enum Action { None = 0, Warn = 1, Interrupt = 2, Terminate = 3 };
	static constexpr double OWN_WAIT_MS = 5000, TERM_WAIT_MS = 5000, OTHER_WAIT_MS = 10000;
	// r4 D4: a "Simi aç" whose sim never came (make failed, no terminal) is not ours for ever: a sim first seen more than
	// 15 min later (a PX4 built from nothing takes ~5-10 min) is someone else's
	static constexpr double OPEN_WAIT_MS = 900000;

	void openedByUs(double nowMs = 0)
	{
		_own = true;
		_seenSinceOpened = false; // it takes PX4 some seconds to appear: until then the sim is still ours
		_openedMs = nowMs;
	}
	// r4 D5: "Simi kapat" on a sim opened elsewhere: the user asked for the whole sim, so its Gazebo is closed after PX4
	// as in a sim opened here (PX4 leaves the Gazebo it started running)
	void closingByUs()
	{
		_own = true;
		_seenSinceOpened = true;
	}
	bool own() const { return _own; }
	// once a second: is PX4 there, is a Gazebo (server or window) of this partition there
	Action update(double nowMs, bool px4Running, bool gazeboRunning);

private:
	bool _own{false}, _seenSinceOpened{false}, _warned{false}, _termSent{false};
	double _px4GoneMs{-1}, _interruptMs{-1}, _openedMs{0};
};

class KeyDrive
{
public:
	static constexpr double WALK = 1.4, RUN = 3.5; // [m/s] the keyboard and the route panel's choices

	// pressed keys -> {speed [m/s], theta [rad, world heading, Gazebo ENU from x to the left]}; speed 0: let go
	static QVariantMap command(bool w, bool a, bool s, bool d, bool shift, double droneYaw, double walk = WALK,
				   double run = RUN);
};

class FlightModes
{
public:
	// "AUTO FOLLOW" -> "mode ext1", "Hold" -> "mode auto:loiter"; Follow Target and others: "" (not px4-commander)
	static QString commanderWords(const QString &mode);
};

// The window's handle on these rules (QML)
class SimControl : public QObject
{
	Q_OBJECT
	// the sim's camera when none is asked for: the boxes' frame size while no frame came (sim_acilis)
	Q_PROPERTY(QString defaultCamera READ defaultCamera CONSTANT)
	Q_PROPERTY(double walkSpeed READ walkSpeed CONSTANT) // [m/s] KeyDrive's, for the texts and the route panel
	Q_PROPERTY(double runSpeed READ runSpeed CONSTANT)

public:
	using QObject::QObject;

	Q_INVOKABLE QString commandLine(const QString &folder, const QString &heightText, bool gazeboWindow,
					const QString &camera = SimOpen::DEFAULT_CAMERA) const;
	Q_INVOKABLE QString commandError(const QString &folder, const QString &heightText,
					 const QString &camera = SimOpen::DEFAULT_CAMERA) const;
	Q_INVOKABLE QStringList cameraSizes() const { return SimOpen::cameraSizes(); }
	QString defaultCamera() const { return SimOpen::DEFAULT_CAMERA; }
	double walkSpeed() const { return KeyDrive::WALK; }
	double runSpeed() const { return KeyDrive::RUN; }
	Q_INVOKABLE QStringList terminalArguments(const QString &folder, const QString &line) const
	{
		return SimOpen::terminalArguments(folder, line);
	}
	Q_INVOKABLE void openedByUs();
	Q_INVOKABLE void closingByUs() { _watch.closingByUs(); }
	Q_INVOKABLE bool ownSim() const { return _watch.own(); }
	Q_INVOKABLE int watchOrphan(bool px4Running, bool gazeboRunning); // OrphanWatch::Action, at the steady clock
	Q_INVOKABLE QVariantMap keyCommand(bool w, bool a, bool s, bool d, bool shift, double droneYaw) const
	{
		return KeyDrive::command(w, a, s, d, shift, droneYaw);
	}
	Q_INVOKABLE QString commanderWords(const QString &mode) const { return FlightModes::commanderWords(mode); }

private:
	OrphanWatch _watch;
};
