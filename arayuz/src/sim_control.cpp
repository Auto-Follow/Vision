#include "sim_control.h"

#include "app_settings.h"
#include "camera_source.h" // nowMs

#include <cmath>

void GzQueues::setDefaults()
{
	for (const QString &name : names()) {
		const QByteArray key = name.toLatin1();

		if (qEnvironmentVariableIsEmpty(key.constData())) { qputenv(key.constData(), QByteArray::number(LIMIT)); }
	}
}

QString GzQueues::shellPrefix()
{
	QString prefix;

	for (const QString &name : names()) { prefix += QStringLiteral("%1=${%1:-%2} ").arg(name).arg(LIMIT); }

	return prefix;
}

QString SimOpen::commandLine(const QString &folder, double height, bool gazeboWindow, QString *why, const QString &camera)
{
	auto refuse = [why](const QString & reason) {
		if (why) { *why = reason; }

		return QString();
	};

	if (!std::isfinite(height) || height < MIN_HEIGHT - 1e-9 || height > MAX_HEIGHT + 1e-9) {
		return refuse(QStringLiteral("İnsanın boyu 1,50 ile 2,00 m arasında olmalı."));
	}

	if (!cameraSizes().contains(camera)) {
		return refuse(QStringLiteral("Kameranın çözünürlüğü 1920×1080 ya da 2304×1296 olmalı."));
	}

	if (!AppSettings::isAutopilotDir(folder)) {
		return refuse(QStringLiteral("Bu klasörde PX4'ün Makefile'ı ya da tez/sim yok: %1").arg(AppSettings::shortPath(folder)));
	}

	const double rounded = std::round(height * 100) / 100; // a step of 1 cm
	QString line = QStringLiteral("make px4_sitl %1").arg(TARGET);

	// the camera's size after the height: "INSAN_BOYU=1.85 KAMERA_BOYUTU=2304x1296 make ..."
	if (camera != DEFAULT_CAMERA) { line.prepend(QStringLiteral("KAMERA_BOYUTU=%1 ").arg(camera)); }

	if (std::abs(rounded - DEFAULT_HEIGHT) >= 1e-9) {
		line.prepend(QStringLiteral("INSAN_BOYU=%1 ").arg(QString::number(rounded, 'f', 2))); // always a dot
	}

	if (!gazeboWindow) { line.prepend(QStringLiteral("HEADLESS=1 ")); } // as PX4's documents write it: first

	return line;
}

QStringList SimOpen::terminalArguments(const QString &folder, const QString &line)
{
	// the window's title is "PX4 SITL"; pxh> stays in it; closing it ends PX4 (and the orphan watch ends Gazebo).
	// -i: ~/.bashrc is read (Ubuntu's returns at once in a shell that is not interactive), so the NVIDIA PRIME exports
	// reach the sim as when the line is typed by hand; bash still execs the line's single command, so make holds the
	// terminal and its Ctrl+C as before
	// GzQueues: still one simple command (assignments in front), which bash execs as before
	return {"--title", "PX4 SITL", "--working-directory", folder, "--", "bash", "-i", "-c", GzQueues::shellPrefix() + line};
}

QStringList SimOpen::terminalArguments(const QString &folder, const QString &line, const QString &log,
				       const QString &exitFile)
{
	// -q: no "Script started" in the window; -e: script's exit code is the line's; -f: the log is written at once (read
	// while the line runs); -c: the line, run by the user's shell (the assignments in front, then one command, as typed).
	// bash -i still reads ~/.bashrc first; the queues' assignments reach script and so the line. The exit code is written
	// after script ends: a window closed by hand (bash gets SIGHUP) writes none.
	QStringList args = terminalArguments(folder, line);
	args.last() = GzQueues::shellPrefix() + "script -qefc " + shellQuote(line) + " " + shellQuote(log) + "; echo $? > "
		      + shellQuote(exitFile);
	return args;
}

QString SimOpen::shellQuote(const QString &word)
{
	return "'" + QString(word).replace("'", "'\\''") + "'";
}

QStringList SimOpen::gazeboWindowArguments()
{
	// without a terminal bash -i says "no job control in this shell" once (to the dropped output); exec: gz sim -g
	// takes its place
	return {"bash", "-i", "-c", GzQueues::shellPrefix() + "exec gz sim -g"};
}

double SimOpen::parseHeight(const QString &text)
{
	bool ok = false;
	const double v = QString(text).trimmed().replace(',', '.').toDouble(&ok);
	return ok ? v : std::nan("");
}

OrphanWatch::Action OrphanWatch::update(double nowMs, bool px4Running, bool gazeboRunning)
{
	// checked before "seen": the first sight of a sim long after the opening is not the opening's sim
	if (_own && !_seenSinceOpened && nowMs - _openedMs >= OPEN_WAIT_MS) { _own = false; }

	if (px4Running || gazeboRunning) { _seenSinceOpened = true; }

	if (px4Running || !gazeboRunning) {
		// the sim we opened came and is gone: the next one is not ours unless opened here again
		if (!gazeboRunning && !px4Running && _seenSinceOpened) { _own = false; }

		_px4GoneMs = -1;
		_interruptMs = -1;
		_warned = false;
		_termSent = false;
		return None;
	}

	if (_px4GoneMs < 0) { _px4GoneMs = nowMs; }

	const double alone = nowMs - _px4GoneMs;

	if (_own) {
		if (_interruptMs < 0 && alone >= OWN_WAIT_MS) {
			_interruptMs = nowMs;
			return Interrupt;
		}

		if (_interruptMs >= 0 && !_termSent && nowMs - _interruptMs >= TERM_WAIT_MS) {
			_termSent = true;
			return Terminate;
		}

		return None;
	}

	if (!_warned && alone >= OTHER_WAIT_MS) {
		_warned = true;
		return Warn;
	}

	return None;
}

QVariantMap KeyDrive::command(bool w, bool a, bool s, bool d, bool shift, double droneYaw, double walk, double run)
{
	// W away from the drone (its heading), S towards it, A to its left, D to its right; opposite keys cancel
	const int forward = int(w) - int(s), left = int(a) - int(d);

	if (forward == 0 && left == 0) { return {{"speed", 0.0}, {"theta", droneYaw}}; }

	const double theta = std::remainder(droneYaw + std::atan2(double(left), double(forward)), 2 * M_PI);
	return {{"speed", shift ? run : walk}, {"theta", theta}};
}

QString FlightModes::commanderWords(const QString &mode)
{
	if (mode == "AUTO FOLLOW") { return "mode ext1"; } // assumption: the follow mode is the first external mode

	if (mode == "Hold") { return "mode auto:loiter"; }

	return QString();
}

QString SimControl::commandLine(const QString &folder, const QString &heightText, bool gazeboWindow,
				const QString &camera) const
{
	return SimOpen::commandLine(AppSettings::expandPath(folder), SimOpen::parseHeight(heightText), gazeboWindow,
				    nullptr, camera);
}

QString SimControl::commandError(const QString &folder, const QString &heightText, const QString &camera) const
{
	QString why;
	SimOpen::commandLine(AppSettings::expandPath(folder), SimOpen::parseHeight(heightText), true, &why, camera);
	return why;
}

void SimControl::openedByUs()
{
	_watch.openedByUs(nowMs());
}

int SimControl::watchOrphan(bool px4Running, bool gazeboRunning)
{
	return _watch.update(nowMs(), px4Running, gazeboRunning);
}
