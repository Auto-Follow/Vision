// The picture on the screen and which source may write it: the live camera or the video of a playback. The sources work in
// threads of their own, so a frame may be ready only after the switch to the other one (the worker was shrinking it):
// which source is shown and the frame itself change under one lock, and such a late frame is refused. A look at the mode
// before writing would leave a gap between the two, and a live frame would stay on the screen of a paused playback.
#pragma once

#include <QImage>
#include <QMutex>

#include <atomic>

class ShownFrame
{
public:
	struct Frame {
		QImage image;           // ready for the graphics card (RGBX8888)
		double arrivalMs{0};    // [ms, steady clock] when the message arrived
		quint64 order{0};       // increases with every published frame
	};

	bool replay() const { return _replay.load(); }

	// a frame of the playback (ofReplay) or of the live camera; false: the other one is shown, nothing is written
	bool put(const QImage &image, double arrivalMs, bool ofReplay)
	{
		QMutexLocker lock(&_lock);

		if (_replay.load() != ofReplay) { return false; }

		write(image, arrivalMs);
		return true;
	}

	// from now on only that source's frames; image: shown until its first one (nothing of the other one stays)
	void switchTo(bool replay, const QImage &image)
	{
		QMutexLocker lock(&_lock);
		_replay = replay;
		write(image, 0);
	}

	// whichever source is shown: the stream stopped
	void clear(const QImage &image)
	{
		QMutexLocker lock(&_lock);
		write(image, 0);
	}

	// the same frame counts as a new one: the item draws again
	void again()
	{
		QMutexLocker lock(&_lock);
		_frame.order++;
	}

	Frame newest()
	{
		QMutexLocker lock(&_lock);
		return _frame;
	}

private:
	void write(const QImage &image, double arrivalMs)
	{
		_frame.image = image;
		_frame.arrivalMs = arrivalMs;
		_frame.order++;
	}

	QMutex _lock;
	Frame _frame;
	std::atomic<bool> _replay{false}; // written under the lock; read alone where a frame is only skipped early
};
