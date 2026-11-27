// A slot that holds only the newest item for a worker thread: putting a new item over one the worker has not taken
// yet drops the older one (and says so, to be counted). The camera's frames go through it: when frames come faster
// than the worker shrinks them, the old ones are skipped, never queued (spec 4).
#pragma once

#include <condition_variable>
#include <mutex>
#include <utility>

template<typename T> class NewestSlot
{
public:
	// true when an item that was not taken yet was replaced (dropped)
	bool put(T item)
	{
		bool dropped;
		{
			std::lock_guard<std::mutex> lock(_lock);
			dropped = _has;
			_item = std::move(item);
			_has = true;
		}
		_cv.notify_one();
		return dropped;
	}

	// waits for an item; false once stop() was called
	bool take(T &out)
	{
		std::unique_lock<std::mutex> lock(_lock);
		_cv.wait(lock, [this] { return _has || _stop; });

		if (_stop) { return false; }

		out = std::move(_item);
		_has = false;
		return true;
	}

	bool tryTake(T &out)
	{
		std::lock_guard<std::mutex> lock(_lock);

		if (!_has) { return false; }

		out = std::move(_item);
		_has = false;
		return true;
	}

	void stop()
	{
		{
			std::lock_guard<std::mutex> lock(_lock);
			_stop = true;
		}
		_cv.notify_all();
	}

private:
	std::mutex _lock;
	std::condition_variable _cv;
	T _item{};
	bool _has{false}, _stop{false};
};
