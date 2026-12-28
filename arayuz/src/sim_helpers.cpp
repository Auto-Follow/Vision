#include "sim_helpers.h"

#include "app_settings.h"
#include "camera_source.h" // nowMs
#include "launcher.h"
#include "process_finder.h"
#include "sim_blocks.h" // STALE_MS

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>

#include <cerrno>
#include <signal.h>

const QStringList SimHelpers::KINDS = {"sim_px4_kopru", "sim_kutu_paylas", "sim_konum_paylas"};
const QStringList SimHelpers::POSITION_ERRORS = {"gercekci", "hatasiz"};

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

QStringList SimHelpers::argumentsOf(const QString &kind, const QString &positionError)
{
	if (kind != "sim_konum_paylas") { return {}; }

	return positionError == "hatasiz" ? QStringList{"--hata", "0"} : QStringList{"--seed", "1"};
}

QStringList SimHelpers::environmentOf(const QString &kind)
{
	if (!KINDS.contains(kind)) { return {}; }

	// the second name: a helper of an Autopilot from before 23.12.2026
	const QString seconds = QString::number(SELF_STOP_MS / 1000);
	return {"AUTO_FOLLOW_PX4_YOKSA_DUR=" + seconds, "SIM_PX4_GIDINCE_DUR=" + seconds};
}

QString SimHelpers::positionErrorName(const QString &choice)
{
	return choice == "hatasiz" ? QStringLiteral("Hatasız") : QStringLiteral("Gerçekçi (~3 m)");
}

void SimHelpers::setPositionError(const QString &choice)
{
	const QString kind = "sim_konum_paylas";
	const bool restarts = positionErrorRestarts(choice);

	if (!POSITION_ERRORS.contains(choice) || (choice == _positionError && !restarts)) { return; }

	_positionError = choice;
	refreshPositionError();
	emit changed();
	const QString what = "Konum hatası: " + positionErrorName(choice) + " (" + kind + " " + argumentsOf(kind, choice).join(' ') + ")";

	if (!_simMode || !isRunning(kind)) {
		emit event(what + "; " + kind + " çalışmıyor: bir sonraki başlatmada geçerli", 1);
		return;
	}

	if (!restarts) {
		emit event(what + ": çalışan " + kind + " zaten bu ayarla", 1);
		return;
	}

	emit event(what + ": çalışan " + kind + " durdurulup yeni ayarla başlatılıyor", 1);

	if (stop(kind) > 0) {
		_restart[kind] = nowMs();
		_timer.start();
		refreshPositionError();
	}
}

bool SimHelpers::positionErrorRestarts(const QString &choice) const
{
	const QString kind = "sim_konum_paylas";

	if (!_simMode || !isRunning(kind)) { return false; }

	return _restart.contains(kind) ? choice != _positionError : choice != _shown || !_exact;
}

void SimHelpers::setPositionPublished(const QVariantMap &message)
{
	_published = message;
	refreshPositionError();
}

void SimHelpers::refreshPositionError()
{
	const QString kind = "sim_konum_paylas";
	const QString shownBefore = _shown, noteBefore = _note;
	_shown = _positionError;
	_note.clear();
	_exact = true;
	const bool running = isRunning(kind);
	const double now = nowMs();

	if (!running) { _seenMs = -1; }
	else if (_seenMs < 0) { _seenMs = now; }

	if (running && !_restart.contains(kind)) {
		const QVariantMap told = _published.value("ayarlar").toMap();
		const QVariant seed = told.value("tohum");
		bool known = false;
		const double error = told.value("hata").toDouble(&known);
		known = known && !told.value("hata").isNull() && _published.value("status").toString() != "off";
		const auto own = _own.constFind(kind);
		const bool ours = own != _own.constEnd() && alive(own->pid);

		// one of its own: what it was started with until it tells, and while a message may still be an earlier one's
		if (ours && (!known || now - own->startedMs < SimBlocks::STALE_MS)) {
			_shown = own->positionError;
		} else if (!known) {
			_shown.clear();
			_note = now - _seenMs < TELL_MS ? QStringLiteral("Çalışan betiğin konum hatası bekleniyor")
				: QStringLiteral("Çalışan betiğin konum hatası bilinmiyor (ayarını yayınlamıyor)");
		} else if (error == 0) {
			_shown = QStringLiteral("hatasiz");
		} else if (qAbs(error - REAL_ERROR_M) < 1e-6) {
			_shown = QStringLiteral("gercekci");
			_exact = !seed.isNull() && seed.toInt() == 1;

			if (!_exact) {
				_note = seed.isNull() ? QStringLiteral("Çalışan betikte tekrar numarası yok: her denemede başka hata dizisi")
					: QStringLiteral("Çalışan betik: tekrar numarası %1").arg(seed.toString());
			}
		} else {
			_shown.clear();
			_note = QStringLiteral("Çalışan betiğin konum hatası ~%1 m").arg(QLocale(QLocale::Turkish).toString(error, 'g', 4));
		}
	}

	if (_shown != shownBefore || _note != noteBefore) { emit changed(); }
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

	if (runnable(local)) { return local.absoluteFilePath(); }

	// kur.sh not run since the commands were renamed: their old links are still there
	static const QHash<QString, QString> before{{"sim_ozet", "ozet"}, {"sim_karsilastir", "karsilastir"}};
	return before.contains(command) ? resolve(before.value(command)) : QString();
}

QString SimHelpers::notFound(const QString &kind, const QString &command)
{
	return kind + " başlatılamadı: komut bulunamadı (" + command + "). Autopilot klasöründe bir kez tez/sim/kur.sh çalıştır: "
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

	_restart.remove(kind); // a start (from the card, or the restart itself) ends a restart that waits

	if (!_simMode) {
		emit event(kind + " başlatılmadı: gerçek uçuş ortamında sim yardımcıları çalışmaz", 2);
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

	const QStringList arguments = argumentsOf(kind, _positionError);
	const QStringList environment = environmentOf(kind);
	const qint64 pid = _launcher->start(kind, program, arguments, QString(), environment);

	if (pid <= 0) {
		emit event(kind + " başlatılamadı: " + program + " çalıştırılamadı (günlük klasörü " + AppSettings::shortPath(_launcher->logDir())
			   + ")", 3);
		return false;
	}

	_interrupted.remove(kind);
	Own own;
	own.pid = pid;
	own.startedMs = nowMs();
	own.log = _launcher->lastLog();
	own.positionError = _positionError;
	_own[kind] = own;
	emit event(kind + " başlatılıyor" + (arguments.isEmpty() ? QString() : ": " + arguments.join(' ')) + " (günlük "
		   + AppSettings::shortPath(own.log) + "; PX4 gidince " + QString::number(SELF_STOP_MS / 1000) + " sn sonra kendisi durur ("
		   + environment.value(0) + "))", 1);
	_timer.start();
	refresh();
	return true;
}

void SimHelpers::startAll()
{
	// PX4 of the interface's last sim is gone: its helpers stop soon, before the new PX4 may come
	const bool closed = _watch.ownUp() && !_finder->px4Running();
	QStringList again;
	_watch.opened();

	for (const QString &kind : KINDS) {
		if (_simMode && isRunning(kind) && (leaving(kind) || (closed && interrupt(kind) > 0))) {
			_restart[kind] = nowMs();
			again << kind;
		} else {
			start(kind);
		}
	}

	if (again.isEmpty()) { return; }

	emit event("Kapanan simin yardımcıları durunca yenileri başlar: " + again.join(", "), 1);
	_timer.start();
	refreshPositionError();
}

bool SimHelpers::leaving(const QString &kind) const
{
	const auto it = _interrupted.constFind(kind);
	return it != _interrupted.constEnd() && nowMs() - *it < RESTART_MS && isRunning(kind);
}

int SimHelpers::interrupt(const QString &kind)
{
	int n = _finder->interrupt(kind);
	const auto it = _own.find(kind);

	if (it != _own.end() && alive(it->pid)) {
		it->stopping = true;

		if (!found(kind, it->pid) && ::kill(pid_t(it->pid), SIGINT) == 0) { n++; }
	}

	if (n > 0) { _interrupted[kind] = nowMs(); }

	return n;
}

int SimHelpers::stop(const QString &kind)
{
	if (!KINDS.contains(kind)) { return 0; }

	_restart.remove(kind); // a Durdur wins over a restart that waits
	const int n = interrupt(kind);
	emit event(n > 0 ? "Durdur: " + kind + " (Ctrl+C, SIGINT)" : "Durdurulacak " + kind + " bulunamadı", n > 0 ? 1 : 2);
	return n;
}

int SimHelpers::terminate(const QString &kind)
{
	if (!KINDS.contains(kind)) { return 0; }

	_restart.remove(kind);
	int n = _finder->terminate(kind);
	const auto it = _own.find(kind);

	if (it != _own.end() && alive(it->pid)) {
		it->stopping = true;

		if (!found(kind, it->pid) && ::kill(pid_t(it->pid), SIGTERM) == 0) { n++; }
	}

	return n;
}

int SimHelpers::signalAll(const QString &why)
{
	QStringList names;
	_restart.clear(); // the sim closed: nothing starts again

	for (const QString &kind : KINDS) {
		if (interrupt(kind) > 0) { names << kind; }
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

	refresh();
	restartDue();

	if (_own.isEmpty() && _restart.isEmpty()) { _timer.stop(); }
}

void SimHelpers::restartDue()
{
	const double now = nowMs();

	for (const QString &kind : _restart.keys()) {
		if (!isRunning(kind)) {
			start(kind); // says itself why when it does not start (real flight mode, no command)
		} else if (now - _restart.value(kind) >= RESTART_MS) {
			_restart.remove(kind);
			emit event(kind + QStringLiteral(" %1 sn'de durmadı: yeniden başlatılmadı (kartında Durdur, sonra Başlat)")
				   .arg(RESTART_MS / 1000, 0, 'f', 0), 2);
		}
	}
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

	refreshPositionError();
}
