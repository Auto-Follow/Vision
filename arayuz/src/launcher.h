// Starts a program the interface does not own (spec 1): in a new session (setsid), detached, its output written to
// ~/auto-follow-kayitlar/arayuz/gunluk/<name>_<date>.log. Closing or killing the interface stops none of them.
// Used by "QGC'yi aç" now; the sim's terminal, the recorder and the chain later.
#pragma once

#include <QObject>
#include <QStringList>

class Launcher : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QString lastLog READ lastLog NOTIFY started)
	Q_PROPERTY(QString logDir READ logDir CONSTANT)

public:
	// The logs are kept, but not without end: of every program's ("<name>_<date>_<time>[_n].log", a terminal's .exit beside
	// it) the newest KEPT_LOGS stay, the older ones are deleted. Other files of the folder are not touched. The number deleted.
	static constexpr int KEPT_LOGS = 30;
	static int pruneLogs(const QString &folder, int keep = KEPT_LOGS);

	// logDir empty: ~/auto-follow-kayitlar/arayuz/gunluk
	explicit Launcher(const QString &logDir = QString(), QObject *parent = nullptr);

	QString lastLog() const { return _lastLog; }
	QString logDir() const { return _logDir; }

	// The pid of the started program (the same process after setsid's exec), -1 when it could not start or does not
	// exist. A bare name is looked up in workDir's own Python environment (<workDir>/.venv/bin: Vision's README installs
	// vision_zinciri there, not on PATH), then on PATH. environment: "NAME=value" set for this program only, on top of
	// the interface's own.
	Q_INVOKABLE qint64 start(const QString &name, const QString &program, const QStringList &arguments = {},
				 const QString &workDir = QString(), const QStringList &environment = {});

signals:
	void started(const QString &name, qint64 pid, const QString &log);

private:
	QString _logDir, _lastLog;
};

// The full path of a program for QProcess::startDetached, found before the fork (empty when it is not on PATH). Qt
// 5.15's startDetached looks a bare name up in the forked child (QStandardPaths::findExecutable takes qgetenv's lock):
// when another thread holds that lock at the fork (Records' reader starting python3 does the same lookup), the child
// waits for ever and so does the caller, which reads the child's start pipe: the window thread freezes.
QString programPath(const QString &program);
