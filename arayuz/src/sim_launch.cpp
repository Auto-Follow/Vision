#include "sim_launch.h"

#include "app_settings.h"
#include "camera_source.h" // nowMs
#include "setup_check.h"
#include "sim_control.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

#include <climits>
#include <cmath>
#include <csignal>

namespace
{
QList<QByteArray> argvOf(int pid)
{
	QFile f(QStringLiteral("/proc/%1/cmdline").arg(pid));
	QList<QByteArray> argv = f.open(QIODevice::ReadOnly) ? f.readAll().split('\0') : QList<QByteArray>();

	if (!argv.isEmpty() && argv.last().isEmpty()) { argv.removeLast(); }

	return argv;
}

// the terminal's shell ("bash -i -c '<the line>; echo $? > <exit file>'"), known by its program's name. Not the
// terminal's own client, which has the same words behind "--": Ubuntu's gnome-terminal is a Python wrapper that runs
// "/usr/bin/gnome-terminal.real [--app-id <id>] --title ... -- bash -i -c <line>" and waits for it, and that client
// leaves by itself a moment later while the window stays (xterm's "-e bash -i -c <line>" alike)
bool isShellOf(const QList<QByteArray> &argv, const QByteArray &exitFile)
{
	if (argv.size() < 3 || argv.contains("--")) { return false; }

	const QByteArray program = argv.first().mid(argv.first().lastIndexOf('/') + 1);
	return (program == "bash" || program == "sh" || program == "dash") && argv.at(1).startsWith('-')
	       && argv.at(argv.size() - 2) == "-c" && argv.last().contains(exitFile);
}

// script writing that log
bool isScriptOf(const QList<QByteArray> &argv, const QByteArray &log)
{
	return argv.size() >= 3 && argv.first().endsWith("script") && argv.last() == log;
}

int findProcess(const std::function<bool(const QList<QByteArray> &)> &is)
{
	const QStringList dirs = QDir(QStringLiteral("/proc")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);

	for (const QString &name : dirs) {
		const int pid = name.toInt();

		if (pid > 0 && is(argvOf(pid))) { return pid; }
	}

	return 0;
}

// Does kur.sh mend this line of the check? An error: unless its own fix says something else to do (a .post file next
// to PX4's own airframes: "rm ..."); kur.sh puts links back (also broken ones or ones showing another clone), builds
// and links the plugins. A warning: only the two kur.sh mends (no make target: its last step; a plugin older than its
// source); "PX4'te bu adla gerçek bir dosya var" (ATLANDI) it never touches, so it would run at every opening.
bool kurMends(const QString &group, const QVariantMap &entry)
{
	const QString status = entry.value("status").toString();
	const QVariantMap details = entry.value("details").toMap();

	if (status == "warning") {
		return (group == "px4" && details.contains("missing")) || (group == "eklentiler" && details.contains("newest_source"));
	}

	if (status != "error") { return false; }

	const QStringList fix = entry.value("fix").toStringList();

	if (fix.isEmpty()) { return true; }

	for (const QString &line : fix) {
		if (line.contains("kur.sh") || line.contains("sim_kur")) { return true; }
	}

	return false;
}

// 2.3 s -> "2,3 sn", 75 s -> "1 dk 15 sn"
QString durationText(qint64 ms)
{
	ms = std::max<qint64>(ms, 0);

	if (ms < 10000) { return QString::number(ms / 1000.0, 'f', 1).replace('.', ',') + " sn"; }

	const qint64 s = (ms + 500) / 1000;

	if (s < 60) { return QStringLiteral("%1 sn").arg(s); }

	if (s < 3600) { return QStringLiteral("%1 dk %2 sn").arg(s / 60).arg(s % 60); }

	return QStringLiteral("%1 sa %2 dk").arg(s / 3600).arg((s % 3600) / 60);
}

// "hemen" (under 0.1 s: a stand-in terminal) or "2,3 sn sonra"
QString afterText(qint64 ms)
{
	return ms < 100 ? QStringLiteral("hemen") : durationText(ms) + " sonra";
}
}

SetupNeed::Need SetupNeed::of(const QVariantMap &check, QString *why, bool *rebuilt)
{
	const QVariantList checks = check.value("checks").toList();
	QString build;
	QStringList missing;
	int inBuild = 0;

	for (const QVariant &v : checks) { // PX4's build first: without it nothing else can be mended
		const QVariantMap entry = v.toMap();

		if (entry.value("group") == "px4" && entry.value("name") == "px4_derlemesi") {
			build = entry.value("details").toMap().value("build").toString();

			if (entry.value("status") == "error") {
				if (why) { *why = shortText(entry.value("text").toString()); }

				if (rebuilt) { *rebuilt = false; }

				return NotBuilt;
			}
		}
	}

	for (const QVariant &v : checks) {
		const QVariantMap entry = v.toMap();
		const QString group = entry.value("group").toString();

		if (!groups().contains(group) || entry.value("name") == "px4_derlemesi" || !kurMends(group, entry)) { continue; }

		missing << shortText(entry.value("text").toString());
		const QString at = entry.value("details").toMap().value("at").toString();

		if ((!build.isEmpty() && at.startsWith(build + "/")) || at.contains("/build/px4_sitl_default/")) { inBuild++; }
	}

	if (why) {
		*why = missing.value(0);

		if (missing.size() > 1) { *why += QStringLiteral(" ve %1 eksik daha").arg(missing.size() - 1); }
	}

	// built again: only what lives in the build folder is gone (make px4_sitl set its etc/ up again); a fresh clone
	// misses the links outside it too
	if (rebuilt) { *rebuilt = !missing.isEmpty() && inBuild == missing.size(); }

	return missing.isEmpty() ? Ready : RunKur;
}

QString SetupNeed::shortText(const QString &text)
{
	static const QRegularExpression withPath(QStringLiteral("\\s*\\([^()]*/[^()]*\\)"));
	QString out = QString(text).remove(withPath).trimmed();

	// the check's texts go on after the first full stop ("...; kur.sh'ın son adımı ...") only in their long form
	if (out.endsWith('.')) { out.chop(1); }

	return out;
}

QString SimLog::clean(const QByteArray &bytes)
{
	// CSI (colours, cursor), OSC (the window's title), the other two-character escapes; then what a \r wrote over
	static const QRegularExpression escapes(QStringLiteral(
			"\\x1b\\[[0-?]*[ -/]*[@-~]|\\x1b\\][^\\x07\\x1b]*(?:\\x07|\\x1b\\\\)?|\\x1b[()][0-9A-Za-z]|\\x1b[@-Z\\\\-_=>]"));
	static const QRegularExpression controls(QStringLiteral("[\\x00-\\x08\\x0b-\\x1f\\x7f]"));
	QString line = QString::fromUtf8(bytes).remove(escapes);

	while (line.endsWith('\r')) { line.chop(1); }

	const int cr = line.lastIndexOf('\r');

	if (cr >= 0) { line = line.mid(cr + 1); }

	return line.remove(controls).trimmed();
}

QStringList SimLog::lastLines(const QString &path, int n)
{
	QFile f(path);

	if (n <= 0 || !f.open(QIODevice::ReadOnly)) { return {}; }

	const qint64 size = f.size();
	const bool whole = size <= TAIL;

	if (!whole) { f.seek(size - TAIL); }

	QList<QByteArray> raw = f.read(TAIL).split('\n');

	if (!whole && !raw.isEmpty()) { raw.removeFirst(); } // a part of a line (maybe of a character)

	QStringList out;

	for (int i = raw.size() - 1; i >= 0 && out.size() < n; i--) {
		const QString line = clean(raw.at(i));

		if (line.isEmpty() || line.startsWith("Script started on ") || line.startsWith("Script done on ")) { continue; }

		out.prepend(line);
	}

	return out;
}

QString SimLog::compilerError(const QString &path, const QString &folder)
{
	// gcc: <file>:<line>:<column>: error: <words> (Turkish gcc: "hata"); PX4's own "ERROR [init] ..." has no file and line
	static const QRegularExpression said(QStringLiteral("^(\\S+?):(\\d+):(?:\\d+:)? *(?:fatal error|error|ölümcül hata|hata): *(.+)$"));

	for (const QString &line : lastLines(path, INT_MAX)) {
		const auto m = said.match(line);

		if (m.hasMatch()) {
			QString file = m.captured(1);

			for (const QString &base : {folder, QFileInfo(folder).canonicalFilePath()}) { // the folder may be a link
				if (!base.isEmpty() && file.startsWith(base + '/')) { file.remove(0, base.size() + 1); }
			}

			return QStringLiteral("%1, satır %2: %3").arg(file, m.captured(2), m.captured(3));
		}
	}

	return {};
}

SimLaunch::SimLaunch(const QString &logFolder, std::function<bool()> px4Running, QObject *parent)
	: QObject(parent), _logFolder(logFolder), _px4Running(std::move(px4Running))
{
	_checkTimeout.setSingleShot(true);
	_checkTimeout.setInterval(CHECK_TIMEOUT_MS);
	_kurTimeout.setSingleShot(true);
	_kurTimeout.setInterval(KUR_TIMEOUT_MS);
	_poll.setInterval(POLL_MS);
	_kur.setProcessChannelMode(QProcess::MergedChannels);

	connect(&_check, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this] { checked(); });
	connect(&_check, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
		if (e != QProcess::FailedToStart) { return; }

		_checkTimeout.stop();
		emit event(QStringLiteral("Kurulum denetimi yapılamadı (bash çalıştırılamadı): sim yine de açılıyor"), 2);
		finish(true);
	});
	connect(&_checkTimeout, &QTimer::timeout, this, [this] {
		_checkTimedOut = true;
		_check.kill();
	});
	connect(&_kur, &QProcess::readyRead, this, [this] {
		const QByteArray data = _kur.readAll();

		if (_kurFile.isOpen()) {
			_kurFile.write(data);
			_kurFile.flush();
		}

		_kurPartial += data;
		const int end = _kurPartial.lastIndexOf('\n');

		if (end < 0) { return; }

		const QList<QByteArray> lines = _kurPartial.left(end).split('\n');
		_kurPartial.remove(0, end + 1);

		for (int i = lines.size() - 1; i >= 0; i--) {
			const QString line = SimLog::clean(lines.at(i));

			if (!line.isEmpty()) {
				_kurLine = line;
				emit changed();
				break;
			}
		}
	});
	connect(&_kur, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, &SimLaunch::kurEnded);
	connect(&_kur, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
		if (e != QProcess::FailedToStart) { return; }

		_kurTimeout.stop();
		_kurFile.close();
		emit event(QStringLiteral("kur.sh başlatılamadı (bash yok)"), 3);
		finish(false, QStringLiteral("Sim açılmadı: kur.sh başlatılamadı (bash yok)."));
	});
	connect(&_kurTimeout, &QTimer::timeout, this, [this] {
		_kurTimedOut = true;
		_kur.kill();
	});
	connect(&_poll, &QTimer::timeout, this, &SimLaunch::poll);
}

SimLaunch::~SimLaunch()
{
	// ~QProcess (a check or kur.sh still running when the window closes) kills it and says finished(): no slot may run
	// then on the members already destroyed (as SetupCheck). kur.sh is re-runnable: the next opening's check sees what
	// it did not finish.
	disconnect(&_check, nullptr, this, nullptr);
	disconnect(&_kur, nullptr, this, nullptr);
}

void SimLaunch::prepare(const QString &autopilotDir)
{
	if (busy() || _opening) { return; }

	_autopilot = autopilotDir;
	_cancelled = false;
	_rechecked = false;
	_problem.clear();
	_kurLine.clear();
	const QString script = autopilotDir + "/tez/sim/kur.sh";

	if (!QFileInfo(script).isFile()) {
		emit event(QStringLiteral("Kurulum denetimi yapılamadı (%1 yok): sim yine de açılıyor").arg(AppSettings::shortPath(script)), 2);
		finish(true);
		return;
	}

	_stage = QStringLiteral("Kurulum denetleniyor…");
	_check.setWorkingDirectory(autopilotDir);
	startCheck();
	emit changed();
}

void SimLaunch::startCheck()
{
	_checkTimedOut = false;
	_check.start("bash", {_autopilot + "/tez/sim/kur.sh", "--denetle", "--json"});
	_checkTimeout.start();
}

void SimLaunch::checked()
{
	_checkTimeout.stop();
	QString error;
	const QVariantMap result = _checkTimedOut ? QVariantMap() : SetupCheck::parse(_check.readAllStandardOutput(),
				   _check.readAllStandardError(), &error, QStringLiteral("cevabı"));

	if (_checkTimedOut || !result.contains("checks")) {
		QString reason = _checkTimedOut ? QStringLiteral("%1 sn'de bitmedi").arg(CHECK_TIMEOUT_MS / 1000)
				 : error.isEmpty() ? QStringLiteral("cevabında denetim yok") : error;
		reason = reason.section('\n', 0, 0).left(160);
		emit event(QStringLiteral("Kurulum denetimi yapılamadı (%1): sim yine de açılıyor").arg(reason), 2);
		finish(true);
		return;
	}

	QString why;
	bool rebuilt = false;
	const SetupNeed::Need need = SetupNeed::of(result, &why, &rebuilt);

	if (_rechecked) { // after kur.sh: what is still missing it does not mend; the sim may open all the same
		if (need != SetupNeed::Ready) {
			emit event(QStringLiteral("kur.sh'tan sonra da eksik: %1 (Yardım → Kurulum denetimi); sim yine de açılıyor").arg(why), 2);
		}

		finish(true);
		return;
	}

	if (need == SetupNeed::Ready) {
		finish(true);
		return;
	}

	if (need == SetupNeed::NotBuilt) {
		const QString folder = AppSettings::shortPath(_autopilot);
		emit event(QStringLiteral("Sim açılmadı: PX4 derlenmemiş; önce %1 klasöründe make px4_sitl").arg(folder), 3);
		finish(false, QStringLiteral("Sim açılmadı: PX4 derlenmemiş.\n"
					     "%1/build/px4_sitl_default yok ya da eksik. PX4'ü bir kez derle; bir terminalde:\n"
					     "cd %1\nmake px4_sitl\n"
					     "Bitince Simi aç'a yeniden bas: kur.sh'ı arayüz kendisi çalıştırır.").arg(folder));
		return;
	}

	runKur(why, rebuilt);
}

void SimLaunch::runKur(const QString &why, bool rebuilt)
{
	_stage = QStringLiteral("%1 (%2): kur.sh çalıştırılıyor…")
		 .arg(rebuilt ? QStringLiteral("PX4 yeniden derlenmiş") : QStringLiteral("Sim kurulumu eksik"), why);
	emit event(_stage, 1);
	QDir().mkpath(_logFolder);
	_kurLog = newLog("kur", ".log");
	_kurFile.setFileName(_kurLog);

	if (!_kurFile.open(QIODevice::WriteOnly)) { _kurLog.clear(); }

	_kurPartial.clear();
	_kurLine.clear();
	_kurTimedOut = false;
	_kurStart = QDateTime::currentDateTime();
	_kur.setWorkingDirectory(_autopilot);
	_kur.start("bash", {_autopilot + "/tez/sim/kur.sh"});
	_kurTimeout.start();
	emit changed();
}

void SimLaunch::kurEnded(int code, QProcess::ExitStatus status)
{
	const bool timedOut = _kurTimedOut;
	_kurTimeout.stop();

	if (_kurFile.isOpen()) {
		const QByteArray rest = _kur.readAll();
		_kurFile.write(rest);
		_kurFile.close();
	}

	const QString took = durationText(_kurStart.msecsTo(QDateTime::currentDateTime()));

	if (!timedOut && status == QProcess::NormalExit && code == 0) {
		emit event(QStringLiteral("kur.sh bitti (%1)").arg(took), 0);
		// once more: kur.sh did its part, and what it could not mend is said (it never runs twice for one opening)
		_rechecked = true;
		_kurLine.clear();
		_stage = QStringLiteral("kur.sh bitti: kurulum yeniden denetleniyor…");
		startCheck();
		emit changed();
		return;
	}

	const QStringList lines = SimLog::lastLines(_kurLog, LINES);
	const QString how = timedOut ? QStringLiteral("%1 dk'da bitmedi, durduruldu").arg(KUR_TIMEOUT_MS / 60000)
			    : status != QProcess::NormalExit ? QStringLiteral("durdu") : QStringLiteral("çıkış %1").arg(code);
	emit event(QStringLiteral("kur.sh başarısız (%1)%2").arg(how, lines.isEmpty() ? QString() : ": " + lines.last()), 3);
	QString problem = QStringLiteral("Sim açılmadı: kur.sh başarısız (%1).\n").arg(how);

	if (!lines.isEmpty()) { problem += QStringLiteral("Son satırları:\n%1\n").arg(lines.join('\n')); }

	if (!_kurLog.isEmpty()) { problem += QStringLiteral("Tümü: %1").arg(AppSettings::shortPath(_kurLog)); }

	finish(false, problem.trimmed());
}

void SimLaunch::finish(bool ok, const QString &problem)
{
	_stage.clear();
	_kurLine.clear();
	_problem = problem;
	emit changed();

	if (_cancelled) { return; } // Vazgeç: the result was said in Olaylar; nothing opens, no window comes back

	if (ok) {
		emit ready();
	} else {
		emit failed();
	}
}

void SimLaunch::forget()
{
	if (_problem.isEmpty()) { return; }

	_problem.clear();
	emit changed();
}

QString SimLaunch::newLog(const QString &name, const QString &suffix) const
{
	const QString stem = QStringLiteral("%1/%2_%3").arg(_logFolder, name,
			     QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss"));
	QString path = stem;

	for (int i = 2; QFileInfo::exists(path + suffix) || QFileInfo::exists(path + ".log"); i++) {
		path = QStringLiteral("%1_%2").arg(stem).arg(i);
	}

	return path + suffix;
}

QStringList SimLaunch::terminalArguments(const QString &folder, const QString &line)
{
	QDir().mkpath(_logFolder); // script cannot make its log's folder
	_buildFolder = folder;
	_terminalLog = newLog("sim_terminal", ".log");
	_exitFile = _terminalLog.left(_terminalLog.size() - 4) + ".exit";
	_launchStart = QDateTime::currentDateTime(); // the terminal starts right after: its time counts from here
	emit changed();
	return SimOpen::terminalArguments(folder, line, _terminalLog, _exitFile);
}

void SimLaunch::watch()
{
	_watchStart = _launchStart.isValid() ? _launchStart : QDateTime::currentDateTime();
	_launchStart = QDateTime();
	_px4Seen = false;
	_px4GoneMs = -1;
	_shellPid = _shellGone = 0;
	_poll.start();
	setOpening(true);
}

void SimLaunch::setOpening(bool on)
{
	if (on == _opening) { return; }

	_opening = on;
	emit changed();
}

void SimLaunch::watchWindow(qint64 sinceMs)
{
	const QByteArray exitFile = _exitFile.toUtf8();

	if (_shellPid == 0) {
		_shellPid = findProcess([&exitFile](const QList<QByteArray> &argv) { return isShellOf(argv, exitFile); });

		if (_shellPid == 0 && sinceMs > _windowWaitMs) {
			_poll.stop();
			setOpening(false);
			emit event(QStringLiteral("Sim açılmadı: terminal penceresi görünmedi. ▶ ile yeniden dene"), 2);
		}

		return;
	}

	if (isShellOf(argvOf(_shellPid), exitFile)) { _shellGone = 0; return; }

	if (++_shellGone < 2) { return; } // the command's end: its exit code is read at the next look

	const QByteArray log = _terminalLog.toUtf8();
	const int script = findProcess([&log](const QList<QByteArray> &argv) { return isScriptOf(argv, log); });

	if (script > 0) { ::kill(script, SIGTERM); } // script ends what it runs

	_poll.stop();
	setOpening(false);
	emit event(QStringLiteral("Sim açılmadı: terminal penceresi PX4 başlamadan kapandı"), 1);
}

void SimLaunch::poll()
{
	// PX4 first: a command that ran PX4 and ended between two looks is not an opening that failed
	if (_px4Running && _px4Running()) {
		if (!_px4Seen) { _px4FirstSeen = QDateTime::currentDateTime(); }

		_px4Seen = true;
		_px4GoneMs = -1;
		setOpening(false);
	} else if (_px4Seen && _px4GoneMs < 0) {
		_px4GoneMs = nowMs();
	}

	QFile exitFile(_exitFile);
	const QByteArray exitText = exitFile.open(QIODevice::ReadOnly) ? exitFile.readAll().trimmed() : QByteArray();

	if (exitText.isEmpty()) { // still running (or the window was closed by hand: no exit code ever comes)
		const qint64 since = _watchStart.msecsTo(QDateTime::currentDateTime());

		if ((!_px4Seen && since > OPEN_WAIT_MS) || (_px4Seen && _px4GoneMs >= 0 && nowMs() - _px4GoneMs > GONE_MS)) {
			_poll.stop();
			setOpening(false);

		} else if (_opening) {
			watchWindow(since);
		}

		return;
	}

	_poll.stop();
	setOpening(false);
	const int code = exitText.toInt();
	const QDateTime ended = QFileInfo(_exitFile).lastModified();
	const QString after = afterText(_watchStart.msecsTo(ended));
	const QStringList lines = SimLog::lastLines(_terminalLog, LINES);
	QString last = lines.isEmpty() ? QString() : lines.last();
	const qint64 ran = _px4Seen ? _px4FirstSeen.msecsTo(ended) : -1;

	if (_px4Seen && (code == 0 || ran >= SHORT_RUN_MS)) { // the sim ran and was closed (pxh> shutdown, Ctrl+C)
		emit event(QStringLiteral("Sim terminali kapandı (çıkış %1, %2)%3").arg(code).arg(after)
			   .arg(code != 0 && !last.isEmpty() ? ": " + last : QString()), code == 0 ? 1 : 2);
		return;
	}

	// the code does not compile: the error itself, not only make's last lines (it stands above them)
	const QString compiler = _px4Seen ? QString() : SimLog::compilerError(_terminalLog, _buildFolder);

	if (!compiler.isEmpty()) { last = "PX4 derlenmedi: " + compiler; }

	emit event(QStringLiteral("Sim açılamadı: terminaldeki komut %1 bitti (çıkış %2)%3").arg(after).arg(code)
		   .arg(last.isEmpty() ? QString() : ": " + last), 3);
	QString problem = QStringLiteral("Sim açılmadı: terminaldeki komut %1 bitti (çıkış %2), %3.\n").arg(after).arg(code)
			  .arg(_px4Seen ? (ran < 100 ? QStringLiteral("PX4 açıldı ama hemen kapandı")
					   : QStringLiteral("PX4 açıldı ama %1 içinde kapandı").arg(durationText(ran)))
			       : QStringLiteral("PX4 hiç görünmedi"));

	if (!compiler.isEmpty()) { problem += QStringLiteral("%1\nDosyayı düzelt, kaydet, Yeniden dene.\n").arg(last); }

	problem += lines.isEmpty() ? QStringLiteral("Terminal hiçbir şey yazmadı.\n")
		   : QStringLiteral("Son satırları:\n%1\n").arg(lines.join('\n'));

	// PX4 was built again by this very make (its etc/ set up again: kur.sh's links gone), or a make target is missing:
	// the next opening's check sees it and runs kur.sh
	for (const QString &l : lines) {
		if (l.contains("Unknown model") || l.contains("unknown target")) {
			problem += QStringLiteral("PX4 bu açılışta yeniden derlenmiş olabilir (kur.sh'ın bağları gider): Simi aç'a yeniden "
						  "bas; arayüz önce kurulumu denetler, gerekirse kur.sh'ı çalıştırır.\n");
			break;
		}
	}

	problem += QStringLiteral("Tümü: %1").arg(AppSettings::shortPath(_terminalLog));
	_problem = problem;
	emit changed();
	emit failed();
}
