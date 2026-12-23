// A file that answers late, for the tests of what must not wait for a file (test_replay: a playback; test_closing: the
// window's close), and what they measure with: a call's duration and this program's own threads.
#pragma once

#include <QByteArray>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QString>

#include <atomic>
#include <chrono>
#include <csignal>
#include <functional>
#include <thread>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

constexpr int LATE_MS = 1500;

inline double msOf(const std::function<void()> &call)
{
	QElapsedTimer t;
	t.start();
	call();
	return t.nsecsElapsed() / 1e6;
}

// A file that answers late, like one on a USB disk that has to spin up or in a network folder: its reader (QFile,
// GStreamer's filesrc) waits inside open(), in the kernel, where no time limit of the program's own reaches. Until lateMs
// it is a FIFO without a writer; then, as with a disk that woke up, the path is an ordinary file (filesrc opens its file
// twice: to try random access and to read) and the readers that were waiting get the same content from the FIFO.
class DelayedFile
{
public:
	DelayedFile(const QString &path, const QByteArray &content = QByteArray(), int lateMs = LATE_MS)
		: _path(QFile::encodeName(path)), _fifo(_path + ".fifo"), _ready(_path + ".ready")
	{
		std::signal(SIGPIPE, SIG_IGN); // the reader may close first
		QFile ready(QFile::decodeName(_ready));
		_made = ready.open(QIODevice::WriteOnly) && ready.write(content) == content.size()
			&& ::mkfifo(_path.constData(), 0600) == 0 && ::link(_path.constData(), _fifo.constData()) == 0;
		ready.close();
		_writer = std::thread([this, content, lateMs] { answer(content, lateMs); });
	}

	~DelayedFile() { _writer.join(); } // after lateMs: no reader is left waiting

	bool made() const { return _made; }
	bool answered() const { return _answered; }

private:
	void answer(const QByteArray &content, int lateMs)
	{
		std::this_thread::sleep_until(std::chrono::steady_clock::now() + std::chrono::milliseconds(lateMs));
		::rename(_ready.constData(), _path.constData());
		// the readers waiting in open() get the content; one that reached the FIFO just before the rename is waited for
		int fd = -1;

		for (int k = 0; k < 200 && (fd = ::open(_fifo.constData(), O_WRONLY | O_NONBLOCK | O_CLOEXEC)) < 0; k++) {
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}

		if (fd >= 0) {
			::fcntl(fd, F_SETFL, 0); // blocking from here: the content may be bigger than the pipe
			qint64 written = 0;

			while (written < content.size()) {
				const ssize_t n = ::write(fd, content.constData() + written, size_t(content.size() - written));

				if (n <= 0) { break; }

				written += n;
			}

			::close(fd);
		}

		_answered = true;
	}

	const QByteArray _path, _fifo, _ready; // the FIFO keeps a second name: the first one becomes the ordinary file
	bool _made{false};
	std::atomic<bool> _answered{false};
	std::thread _writer;
};

inline QByteArray contentOf(const QString &path)
{
	QFile f(path);
	return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// this program's threads that carry its own name: the main thread and the std::threads (GStreamer names its own)
inline int ownThreads()
{
	const QString name = QString::fromUtf8(contentOf("/proc/self/comm"));
	int n = 0;

	for (const QString &task : QDir("/proc/self/task").entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
		if (QString::fromUtf8(contentOf("/proc/self/task/" + task + "/comm")) == name) { n++; }
	}

	return n;
}
