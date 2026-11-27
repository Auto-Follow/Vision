// Starts a program the interface does not own (spec 1): in a new session (setsid), detached, its output written to
// ~/auto_follow_kayitlar/arayuz/gunluk/<name>_<date>.log. Closing or killing the interface stops none of them.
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
	// logDir empty: ~/auto_follow_kayitlar/arayuz/gunluk
	explicit Launcher(const QString &logDir = QString(), QObject *parent = nullptr);

	QString lastLog() const { return _lastLog; }
	QString logDir() const { return _logDir; }

	// The pid of the started program (the same process after setsid's exec), -1 when it could not start.
	Q_INVOKABLE qint64 start(const QString &name, const QString &program, const QStringList &arguments = {},
				 const QString &workDir = QString());

signals:
	void started(const QString &name, qint64 pid, const QString &log);

private:
	QString _logDir, _lastLog;
};
