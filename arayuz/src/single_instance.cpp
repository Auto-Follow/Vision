#include "single_instance.h"

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QThread>
#include <QUrl>

#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <cstring>

#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

SingleInstance::SingleInstance(int statusPort, int waitMs)
{
	// an abstract socket name; CLOEXEC: the programs the interface starts live longer and must not hold it
	sockaddr_un address{};
	address.sun_family = AF_UNIX;
	const int length = std::snprintf(address.sun_path + 1, sizeof(address.sun_path) - 1, "auto-follow-arayuz/%u/%d",
					 unsigned(getuid()), statusPort);
	_fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);

	if (_fd < 0) { return; } // cannot be known: better a second window than none

	QElapsedTimer clock;
	clock.start();

	while (::bind(_fd, reinterpret_cast<sockaddr *>(&address), socklen_t(offsetof(sockaddr_un, sun_path) + 1 + length)) != 0) {
		if (errno != EADDRINUSE) { return; }

		if (clock.elapsed() >= waitMs) { _alreadyOpen = true; return; }

		QThread::msleep(100);
	}
}

SingleInstance::~SingleInstance()
{
	if (_fd >= 0) { ::close(_fd); }
}

int SingleInstance::tell(bool withWindow)
{
	std::fprintf(stderr, "Arayüz zaten açık: ikinci pencere açılmadı. Açık olan pencereye geç; göremiyorsan onu kapatıp yeniden aç.\n");

	if (withWindow) {
		QQmlApplicationEngine engine;
		engine.load(QUrl("qrc:/qml/AlreadyOpen.qml"));

		if (!engine.rootObjects().isEmpty()) { QGuiApplication::exec(); }
	}

	return 3;
}
