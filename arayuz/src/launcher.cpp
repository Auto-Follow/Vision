#include "launcher.h"

#include <QDateTime>
#include <QDir>
#include <QProcess>
#include <QStandardPaths>

Launcher::Launcher(const QString &logDir, QObject *parent)
	: QObject(parent), _logDir(logDir.isEmpty() ? QDir::homePath() + "/auto_follow_kayitlar/arayuz/gunluk" : logDir)
{
}

qint64 Launcher::start(const QString &name, const QString &program, const QStringList &arguments, const QString &workDir)
{
	const QString setsid = programPath("setsid");

	if (program.isEmpty() || setsid.isEmpty() || !QDir().mkpath(_logDir)) { return -1; }

	const QString log = QStringLiteral("%1/%2_%3.log").arg(_logDir, name,
			    QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss"));
	QProcess process;
	process.setProgram(setsid); // a new session: no signal of the interface's terminal or group reaches it
	process.setArguments(QStringList{program} + arguments);
	process.setStandardInputFile(QProcess::nullDevice());
	process.setStandardOutputFile(log, QIODevice::Append);
	process.setStandardErrorFile(log, QIODevice::Append);

	if (!workDir.isEmpty()) { process.setWorkingDirectory(workDir); }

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
