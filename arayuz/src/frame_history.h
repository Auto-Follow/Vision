// The last ~1 s of camera frames, each with its sim time stamp, so that the boxes of the Vision chain can be drawn on
// the frame they were found in (open blocks, design §5.2: the chain sends numbers and the frame's sim time t_kare,
// never pictures). The picture is then ~60 ms behind the newest frame; the panel says so. The frames are the live ones
// (half of the camera's size, 1152 × 648, ~3 MB each), shared with them, not copied: as sharp as live (01.12, nk).
// Thread safe: the camera's worker pushes, the render thread looks up.
#pragma once

#include <QImage>
#include <QMutex>

#include <deque>

class FrameHistory
{
public:
	static constexpr double KEEP_S = 1.0;     // [s] of sim time kept
	static constexpr double MATCH_S = 0.05;   // [s] a frame further than this from the asked time does not match

	struct Match {
		QImage image;
		double stamp{-1};   // [s] the shown frame's sim time
		double gap{-1};     // [s] |asked - shown|
		bool matched{false};
	};

	void push(double stamp, const QImage &image);
	Match nearest(double stamp) const;
	int size() const;
	void clear();

private:
	mutable QMutex _lock;
	std::deque<std::pair<double, QImage>> _frames;
};
