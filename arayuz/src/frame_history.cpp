#include "frame_history.h"

#include <cmath>

void FrameHistory::push(double stamp, const QImage &image)
{
	QMutexLocker lock(&_lock);

	// a sim that started again (its clock went back) starts a new history
	if (!_frames.empty() && stamp < _frames.back().first) { _frames.clear(); }

	_frames.emplace_back(stamp, image);

	while (!_frames.empty() && _frames.front().first < stamp - KEEP_S) { _frames.pop_front(); }
}

FrameHistory::Match FrameHistory::nearest(double stamp) const
{
	QMutexLocker lock(&_lock);
	Match best;

	for (const auto &f : _frames) {
		const double gap = std::abs(f.first - stamp);

		if (best.gap < 0 || gap < best.gap) {
			best.gap = gap;
			best.stamp = f.first;
			best.image = f.second;
		}
	}

	best.matched = best.gap >= 0 && best.gap <= MATCH_S;
	return best;
}

int FrameHistory::size() const
{
	QMutexLocker lock(&_lock);
	return int(_frames.size());
}

void FrameHistory::clear()
{
	QMutexLocker lock(&_lock);
	_frames.clear();
}
