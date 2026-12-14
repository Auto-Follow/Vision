// SIGHUP (the terminal the interface was started from closed), SIGINT (Ctrl+C in that terminal) and SIGTERM (kill),
// 05.12, the easy shutdown: in the sim mode the window stops what runs in order without asking, then closes (StopAll); a second
// signal closes it at once. Qt's known way ("Calling Qt Functions From Unix Signal Handlers" in Qt's documents): the
// handler only write()s the signal's number into a socket pair; a QSocketNotifier reads it on the window thread, where
// anything may be done.
// SIGPIPE gets a handler that does nothing: after SIGHUP, stdout may be a pipe nobody reads, and SIGPIPE would end the
// interface in the middle of its steps (a closed terminal answers EIO instead, which the writes ignore). A handler and
// not SIG_IGN: an ignored signal stays ignored in the programs the interface starts, a handled one does not.
#pragma once

#include <QObject>

class QSocketNotifier;

class SignalWatch : public QObject
{
	Q_OBJECT
	Q_PROPERTY(int count READ count NOTIFY arrived) // how many of the three have come

public:
	explicit SignalWatch(QObject *parent = nullptr); // one in a program: the handlers are the process's
	~SignalWatch() override;                        // the default actions again

	int count() const { return _count; }
	Q_INVOKABLE static QString name(int signal);    // "SIGHUP", "SIGINT", "SIGTERM"

signals:
	void arrived(int signal, int count);

private:
	static void handler(int signal);
	void read();

	QSocketNotifier *_notifier{nullptr};
	int _count{0};
};
