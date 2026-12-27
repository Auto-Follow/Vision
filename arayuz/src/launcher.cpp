#include "launcher.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QMap>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

namespace
{
// The full path of what start() runs; empty when there is nothing to run
QString commandPath(const QString &program, const QString &workDir)
{
	const auto runnable = [](const QFileInfo & f) { return f.isFile() && f.isExecutable(); };

	if (program.contains('/')) {
		const QFileInfo f(QDir(workDir), program); // an absolute path stays as it is
		return runnable(f) ? f.absoluteFilePath() : QString();
	}

	const QFileInfo own(workDir + "/.venv/bin/" + program);
	return !workDir.isEmpty() && runnable(own) ? own.absoluteFilePath() : programPath(program);
}
}

Launcher::Launcher(const QString &logDir, QObject *parent)
	: QObject(parent), _logDir(logDir.isEmpty() ? QDir::homePath() + "/auto-follow-kayitlar/arayuz/gunluk" : logDir)
{
}

qint64 Launcher::start(const QString &name, const QString &program, const QStringList &arguments, const QString &workDir,
		       const QStringList &environment)
{
	const QString setsid = programPath("setsid");
	// checked here: setsid itself always starts, its pid would say "started" while nothing runs
	const QString command = program.isEmpty() ? QString() : commandPath(program, workDir);

	if (command.isEmpty() || setsid.isEmpty() || !QDir().mkpath(_logDir)) { return -1; }

	// a log of its own: a second job of the name started within the same second gets "_2" (the log is opened for
	// appending; shared, the second job would be read by the first one's lines)
	const QString stem = QStringLiteral("%1/%2_%3").arg(_logDir, name,
			     QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss"));
	QString log = stem + ".log";

	for (int i = 2; QFileInfo::exists(log); i++) { log = QStringLiteral("%1_%2.log").arg(stem).arg(i); }

	QProcess process;
	process.setProgram(setsid); // a new session: no signal of the interface's terminal or group reaches it
	process.setArguments(QStringList{command} + arguments);
	process.setStandardInputFile(QProcess::nullDevice());
	process.setStandardOutputFile(log, QIODevice::Append);
	process.setStandardErrorFile(log, QIODevice::Append);

	if (!workDir.isEmpty()) { process.setWorkingDirectory(workDir); }

	if (!environment.isEmpty()) { process.setEnvironment(QProcess::systemEnvironment() + environment); }

	qint64 pid = -1;

	if (!process.startDetached(&pid)) { return -1; }

	_lastLog = log;
	emit started(name, pid, log);
	return pid;
}

QString programPath(const QString &program)
{
	return program.contains('/') ? program : QStandardPaths::findExecutable(program);
}

int Launcher::pruneLogs(const QString &folder, int keep)
{
	static const QRegularExpression OURS(QStringLiteral("^(.+)_(\\d{4}-\\d{2}-\\d{2}_\\d{2}-\\d{2}-\\d{2}(?:_\\d+)?)\\.(?:log|exit)$"));
	QMap<QString, QMap<QString, QStringList>> logs; // name -> date and time (in order) -> its files

	for (const QString &file : QDir(folder).entryList(QDir::Files)) {
		const QRegularExpressionMatch m = OURS.match(file);

		if (m.hasMatch()) { logs[m.captured(1)][m.captured(2)] << file; }
	}

	int deleted = 0;

	for (const auto &ofName : logs) {
		int over = ofName.size() - keep;

		for (auto it = ofName.constBegin(); it != ofName.constEnd() && over > 0; ++it, over--) {
			for (const QString &file : *it) { deleted += QFile::remove(folder + "/" + file) ? 1 : 0; }
		}
	}

	return deleted;
}
