#include "sim_helpers.h"

#include "app_settings.h"
#include "camera_source.h" // nowMs
#include "launcher.h"
#include "process_finder.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QVariantMap>

#include <cerrno>
#include <signal.h>

const QStringList SimHelpers::KINDS = {"sim_px4_kopru", "sim_kutu_paylas", "sim_konum_paylas"};

SimHelpers::SimHelpers(Launcher *launcher, ProcessFinder *finder, const QMap<QString, QString> &commands, bool offscreen,
		       QObject *parent)
	: QObject(parent), _launcher(launcher), _finder(finder), _commands(commands), _offscreen(offscreen)
{
	_timer.setInterval(CHECK_MS);
	connect(&_timer, &QTimer::timeout, this, &SimHelpers::check);
	connect(_finder, &ProcessFinder::changed, this, &SimHelpers::refresh);
	refresh();
}

void SimHelpers::setSimMode(bool sim)
{
	if (_simMode == sim) { return; }

	_simMode = sim;
	emit changed();
}

QString SimHelpers::kindOfSlot(const QString &slot)
{
	if (slot == "ground_truth") { return "sim_kutu_paylas"; }

	if (slot == "konum_kaynagi") { return "sim_konum_paylas"; }

	if (slot == "takip_modu" || slot == "dron") { return "sim_px4_kopru"; }

	return QString();
}

QString SimHelpers::resolve(const QString &command)
{
	const auto runnable = [](const QFileInfo & f) { return f.isFile() && f.isExecutable(); };

	if (command.trimmed().isEmpty()) { return QString(); }

	if (command.contains('/')) {
		const QFileInfo f(AppSettings::expandPath(command));
		return runnable(f) ? f.absoluteFilePath() : QString();
	}

	const QString onPath = programPath(command);

	if (!onPath.isEmpty()) { return onPath; }

	const QFileInfo local(QDir::homePath() + "/.local/bin/" + command);
	return runnable(local) ? local.absoluteFilePath() : QString();
}

QString SimHelpers::notFound(const QString &kind, const QString &command)
{
	return kind + " başlatılamadı: komut bulunamadı (" + command + "). Autopilot klasöründe bir kez tez/sim/kur.sh çalıştırın: "
	       "kısa komutları ~/.local/bin'e koyar";
}

QString SimHelpers::lastLine(const QString &logFile)
{
	QFile f(logFile);

	if (!f.open(QIODevice::ReadOnly)) { return QString(); }

	if (f.size() > 4096) { f.seek(f.size() - 4096); }

	const QStringList lines = QString::fromUtf8(f.readAll()).split('\n');

	for (int i = lines.size() - 1; i >= 0; i--) {
		const QString line = lines[i].trimmed();

		if (!line.isEmpty()) { return line.size() > 200 ? line.left(199) + "…" : line; }
	}

	return QString();
}

bool SimHelpers::alive(qint64 pid)
{
	if (pid <= 0 || (::kill(pid_t(pid), 0) != 0 && errno != EPERM)) { return false; }

	// a process that has left but not been reaped yet still answers kill(0): its state in /proc/<pid>/stat is Z
	QFile stat(QStringLiteral("/proc/%1/stat").arg(pid));

	if (!stat.open(QIODevice::ReadOnly)) { return true; }

	const QByteArray text = stat.read(512);
	const int close = text.lastIndexOf(')'); // the name in brackets may hold spaces
	return close < 0 || close + 2 >= text.size() || text[close + 2] != 'Z';
}

bool SimHelpers::found(const QString &kind, qint64 pid) const
{
	for (const QVariant &v : _finder->processes()) {
		const QVariantMap p = v.toMap();

		if (p.value("kind").toString() == kind && p.value("pid").toLongLong() == pid) { return true; }
	}

	return false;
}

qint64 SimHelpers::ownPid(const QString &kind) const
{
	const auto it = _own.constFind(kind);
	return it != _own.constEnd() && alive(it->pid) ? it->pid : -1;
}

bool SimHelpers::isRunning(const QString &kind) const
{
	return _finder->isRunning(kind) || ownPid(kind) > 0;
}

bool SimHelpers::start(const QString &kind)
{
	if (!KINDS.contains(kind)) { return false; }

	if (!_simMode) {
		emit event(kind + " başlatılmadı: gerçek uçuş kipinde sim yardımcıları çalışmaz", 2);
		return false;
	}

	if (isRunning(kind)) {
		emit event(kind + " zaten çalışıyor: ikincisi başlatılmadı", 1);
		return false;
	}

	const QString command = commandOf(kind);

	if (_offscreen && command == kind) {
		emit event(kind + " başlatılmadı: ekran dışı çalıştırma (terminalde: " + command + ")", 1);
		return false;
	}

	const QString program = resolve(command);

	if (program.isEmpty()) {
		emit event(notFound(kind, command), 3);
		return false;
	}

	const qint64 pid = _launcher->start(kind, program);

	if (pid <= 0) {
		emit event(kind + " başlatılamadı: " + program + " çalıştırılamadı (günlük klasörü " + AppSettings::shortPath(_launcher->logDir())
			   + ")", 3);
		return false;
	}

	Own own;
	own.pid = pid;
	own.startedMs = nowMs();
	own.log = _launcher->lastLog();
	_own[kind] = own;
	emit event(kind + " başlatılıyor (günlük " + AppSettings::shortPath(own.log) + ")", 1);
	_timer.start();
	refresh();
	return true;
}

void SimHelpers::startAll()
{
	for (const QString &kind : KINDS) { start(kind); }
}

int SimHelpers::stop(const QString &kind)
{
	if (!KINDS.contains(kind)) { return 0; }

	int n = _finder->interrupt(kind);
	const auto it = _own.find(kind);

	if (it != _own.end() && alive(it->pid)) {
		it->stopping = true;

		if (!found(kind, it->pid) && ::kill(pid_t(it->pid), SIGINT) == 0) { n++; }
	}

	emit event(n > 0 ? "Durdur: " + kind + " (Ctrl+C, SIGINT)" : "Durdurulacak " + kind + " bulunamadı", n > 0 ? 1 : 2);
	return n;
}

int SimHelpers::signalAll(const QString &why)
{
	QStringList names;

	for (const QString &kind : KINDS) {
		int n = _finder->interrupt(kind);
		const auto it = _own.find(kind);

		if (it != _own.end() && alive(it->pid)) {
			it->stopping = true;

			if (!found(kind, it->pid) && ::kill(pid_t(it->pid), SIGINT) == 0) { n++; }
		}

		if (n > 0) { names << kind; }
	}

	if (!names.isEmpty()) { emit event(why + ": sim yardımcılarına Ctrl+C (SIGINT): " + names.join(", "), 1); }

	return names.size();
}

bool SimHelpers::watchSim(bool ownSim, bool px4Running)
{
	if (!_watch.update(ownSim, px4Running, nowMs())) { return false; }

	signalAll("Sim kapandı");
	return true;
}

void SimHelpers::check()
{
	const double now = nowMs();

	for (auto it = _own.begin(); it != _own.end();) {
		if (alive(it->pid)) {
			++it;
			continue;
		}

		const QString kind = it.key();

		if (!it->stopping && now - it->startedMs < EARLY_MS) {
			const QString why = lastLine(it->log);
			emit event(kind + " başlatılamadı: " + (why.isEmpty() ? QStringLiteral("hemen kapandı") : why) + " (günlük "
				   + AppSettings::shortPath(it->log) + ")", 3);
		} else if (!it->seen) {
			// the finder never saw it (another partition, a fake /proc tree): it says nothing, so this does
			emit event(kind + " durdu", 2);
		}

		it = _own.erase(it);
	}

	if (_own.isEmpty()) { _timer.stop(); }

	refresh();
}

void SimHelpers::refresh()
{
	QStringList now;

	for (auto it = _own.begin(); it != _own.end(); ++it) {
		if (found(it.key(), it->pid)) { it->seen = true; }
	}

	for (const QString &kind : KINDS) {
		if (isRunning(kind)) { now << kind; }
	}

	if (now != _running) {
		_running = now;
		emit changed();
	}
}
