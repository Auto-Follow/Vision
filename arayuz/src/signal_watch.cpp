#include "signal_watch.h"

#include <QSocketNotifier>

#include <cerrno>
#include <csignal>

#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

namespace
{
int fds[2] = {-1, -1};          // [0] the handler writes, [1] the window thread reads
const int WATCHED[] = {SIGHUP, SIGINT, SIGTERM};

void nothing(int) {}            // SIGPIPE: the write fails with EPIPE instead of ending the program

void install(int signal, void (*handler)(int))
{
	struct sigaction action {};
	action.sa_handler = handler;
	sigemptyset(&action.sa_mask);
	action.sa_flags = SA_RESTART;
	sigaction(signal, &action, nullptr);
}
}

SignalWatch::SignalWatch(QObject *parent)
	: QObject(parent)
{
	if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds) != 0) { return; } // no watch: the default actions

	::fcntl(fds[0], F_SETFL, ::fcntl(fds[0], F_GETFL) | O_NONBLOCK); // the handler never waits
	_notifier = new QSocketNotifier(fds[1], QSocketNotifier::Read, this);
	connect(_notifier, &QSocketNotifier::activated, this, &SignalWatch::read);

	for (int s : WATCHED) { install(s, &SignalWatch::handler); }

	install(SIGPIPE, &nothing);
}

SignalWatch::~SignalWatch()
{
	if (!_notifier) { return; }

	for (int s : WATCHED) { install(s, SIG_DFL); }

	install(SIGPIPE, SIG_DFL);
	delete _notifier;
	_notifier = nullptr;
	::close(fds[0]);
	::close(fds[1]);
	fds[0] = fds[1] = -1;
}

void SignalWatch::handler(int signal)
{
	// only async-signal-safe calls here: write(), and errno kept for the code the signal interrupted
	const int saved = errno;
	const char number = char(signal);

	if (::write(fds[0], &number, 1) < 0) {} // full or closed: the signal is lost, nothing else can be done here

	errno = saved;
}

void SignalWatch::read()
{
	char numbers[16];
	const ssize_t n = ::read(fds[1], numbers, sizeof numbers);

	for (ssize_t i = 0; i < n; i++) {
		if (_count == 0) { _first.start(); }

		_count++;
		emit arrived(int(numbers[i]), _count);
	}
}

bool SignalWatch::endsAtOnce(int signal, qint64 sinceFirstMs)
{
	return signal != SIGHUP && sinceFirstMs >= SECOND_MIN_MS;
}

QString SignalWatch::name(int signal)
{
	return signal == SIGHUP ? QStringLiteral("SIGHUP") : signal == SIGINT ? QStringLiteral("SIGINT")
	       : signal == SIGTERM ? QStringLiteral("SIGTERM") : QStringLiteral("sinyal %1").arg(signal);
}
