// Camera source of the interface, keeping only the newest frame. Two ways in:
//  - gz: listens to the Gazebo camera topic (gz-transport). The transport callback only copies the raw bytes; a worker
//    thread shrinks the newest frame to half size, so neither the transport thread nor the window thread waits.
//  - H.264 (h264Kapi > 0): the RTP/H.264 stream the sim already sends for QGroundControl (GstCameraSystem, UDP 5600),
//    or in real flight the Pi's stream (m24). GStreamer's own threads receive, decode (VA-API hardware decoder when
//    there is one) and shrink; the appsink callback only copies the small frame.
// The sim clock (for the delay) is listened to only while the world publishes its statistics (setClockListening, from
// SimStatus): PX4 starts Gazebo only when no /world/*/clock is in "gz topic -l", and a subscriber alone puts it there
// (m06 Adım 33). Subscribing before the world is up would stop "make px4_sitl" from opening Gazebo.
// When no frame arrives the item stays dark and the panel says "Görüntü gelmiyor"; only an off-screen test may give a
// sample picture, which the panel labels "ÖRNEK KARE · canlı değil".
#pragma once

#include "gz_guard.h"
#include "frame_history.h"
#include "newest_slot.h"

#include <QImage>
#include <QMutex>
#include <QThreadPool>
#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QTimer>

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

#include <gz/msgs/clock.pb.h>
#include <gz/msgs/image.pb.h>
#include <gz/transport/Node.hh>

typedef struct _GstElement GstElement;
typedef struct _GstAppSink GstAppSink;

class CameraSource : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool live READ live NOTIFY statusChanged)               // frames arrived in the last 1.5 s
	Q_PROPERTY(QString topic READ topic CONSTANT)
	Q_PROPERTY(int frameWidth READ frameWidth NOTIFY statusChanged)          // [px] of the original frame
	Q_PROPERTY(int frameHeight READ frameHeight NOTIFY statusChanged)      // [px]
	Q_PROPERTY(double frameRate READ frameRate NOTIFY statusChanged)       // [frames/s] received
	Q_PROPERTY(double simDelayMs READ simDelayMs NOTIFY statusChanged) // [ms] sim clock at arrival - stamp
	Q_PROPERTY(int skipped READ skipped NOTIFY statusChanged)            // frames replaced before they were shrunk
	Q_PROPERTY(QString path READ path NOTIFY statusChanged)
	Q_PROPERTY(bool matching READ matching NOTIFY statusChanged)         // drawing the frame the chain's boxes belong to
	Q_PROPERTY(double matchGapMs READ matchGapMs NOTIFY statusChanged)   // [ms] asked time - shown frame, -1 = none
	Q_PROPERTY(int matchMissed READ matchMissed NOTIFY statusChanged)    // asked times without a frame within 50 ms
	Q_PROPERTY(double shownRate READ shownRate NOTIFY statusChanged)     // [frames/s] different frames drawn while matching
	Q_PROPERTY(bool shownSlow READ shownSlow NOTIFY statusChanged)       // matching, and those visibly slower than received
	Q_PROPERTY(double slowBelow READ slowBelow CONSTANT)                 // SLOW_BELOW, for the title's cause
	Q_PROPERTY(bool replay READ replay NOTIFY statusChanged)              // a recorded video's frames are shown (spec 8b)
	Q_PROPERTY(bool hasSample READ hasSample CONSTANT)                     // a labelled sample frame (tests only)                // "gz" or "H.264 UDP <port> (<decoder>)"

public:
	struct RawFrame {          // a frame as gz-transport gave it, before the worker shrinks it
		std::string data;
		int width{0}, height{0}, stride{0};
		double arrivalMs{0};
		double stamp{-1};      // [s] sim time the camera took it (the message's header), -1 = not known
	};
	struct Frame {
		QImage image;          // ready for the graphics card (RGBX8888)
		double arrivalMs{0};      // [ms, steady clock] when the message arrived
		quint64 order{0};       // increases with every published frame
	};

	CameraSource(const QString &topic, const QString &clockTopic, const QString &fallbackImage, bool listen,
		      int h264Port = 0, QObject *parent = nullptr);
	~CameraSource() override;

	bool live() const { return _live; }
	QString topic() const { return _topic; }
	int frameWidth() const { return _frameWidth; }
	int frameHeight() const { return _frameHeight; }
	double frameRate() const { return _frameRate; }
	double simDelayMs() const { return _simDelayMs; }
	int skipped() const { return _skipped.load(); }
	QString path() const { return _path; }
	bool hasSample() const { return !_fallback.isNull(); }
	bool replay() const { return _replay.load(); }
	// A playback (spec 8b, ReplayVideo): while on, the live camera's frames are not shown and the panel shows the
	// recorded video's frames ("kayıttan: <label>"). Window thread.
	Q_INVOKABLE void setReplay(bool on, const QString &label = QString());
	// any thread: one decoded frame of the recorded video (already shrunk); width and height of the video itself
	void showReplayFrame(const QImage &image, int width, int height);
	bool matching() const { return _matchingWanted.load() && !_replay.load() && _history.size() > 0; }
	double matchGapMs() const { return _matchGapMs.load(); }
	int matchMissed() const { return _matchMissed.load(); }
	double shownRate() const { return _shownRate; }
	bool shownSlow() const { return _shownSlow; }
	double slowBelow() const { return SLOW_BELOW; }
	int shownFrames() const { return _shownFrames.load(); } // different matched frames handed out so far

	// In frame matching the picture changes only with the chain's status packets: a chain slower than the camera (the
	// COCO model on the CPU: 5-9 a second) makes the picture stutter while the camera's rate is 30 (the
	// title says the shown rate too). Slow below SLOW_BELOW of the received rate, back at BACK_AT: the rates are counted
	// over half a second (15 frames at 30 a second), so a chain that keeps up wavers by a frame or two (0.87-1.0)
	// without the title changing back and forth.
	static constexpr double SLOW_BELOW = 0.8;
	static constexpr double BACK_AT = 0.9;
	static bool slowAfter(bool wasSlow, double receivedRate, double shownRate);

	// Frame matching (open blocks, design §5.2): while on, the last ~1 s of frames is kept at the live size and the item
	// draws the one nearest to the asked sim time (the status packet's t_kare) instead of the newest. A playback never
	// draws a kept live frame: its own video is shown frame by frame (ReplayVideo).
	Q_INVOKABLE void setMatching(bool on);
	void setMatchTime(double simTime);   // window thread, on every status packet
	Frame newest();                       // thread safe, called from the render thread
	void setClockListening(bool on);      // window thread: on while the world publishes, off when it stops
	Q_INVOKABLE void setImageListening(bool on); // window thread: the camera panel is shown (spec 4: closed = no topic)
	bool imageListening() const { return _imageListening; }
	Q_INVOKABLE bool imageWanted() const { return _imageWanted; } // what the window asked last (also without Gazebo)
	bool clockListening() const { return _clockListening; }
	void addItem(QQuickItem *item);       // window thread: items that are asked to redraw when a new frame is ready

	// "Kareyi kaydet": the picture as a new PNG in the folder (kare_<date>_<time>.png), without anything drawn over it.
	// Gazebo: the newest frame as the camera gave it (full size); a playback or H.264: the frame shown (shrunk). Written
	// in another thread (a full frame takes ~0.2 s), then frameSaved.
	Q_INVOKABLE void saveFrame(const QString &folder);
	QImage fullFrame();                   // that picture (null: none)

signals:
	void statusChanged();
	void frameSaved(const QString &file, int width, int height, const QString &error); // error in Turkish, "" = saved

private:
	void imageArrived(const gz::msgs::Image &msg);
	void clockArrived(const gz::msgs::Clock &msg);
	void work();                         // worker thread
	void publishFrame(const QImage &image, double arrivalMs);
	void requestRedraw();                // any thread: the items draw again (called on the window thread)
	void updateStatus();               // window thread, twice a second
	bool startH264(int port);           // builds and starts the GStreamer pipeline
	static int h264Frame(GstAppSink *sink, void *src); // GStreamer thread: one decoded, shrunk frame

	std::atomic<bool> _replay{false};
	std::atomic<bool> _replayShown{false};
	QString _livePath;
	GstElement *_pipeline{nullptr};
	bool _decoderFound{false};
	QString _path{"gz"};
	QString _topic, _clockTopic;
	bool _clockListening{false}, _imageListening{false}, _imageWanted{true};
	std::unique_ptr<gz::transport::Node> _node;
	std::shared_ptr<GzGuard> _guard{std::make_shared<GzGuard>()}; // its callbacks go through it (gz_guard.h)

	// newest raw frame waiting for the worker (only one: an older one is dropped and counted)
	NewestSlot<RawFrame> _pending;
	QMutex _lastLock;
	RawFrame _last;                       // the newest frame the worker is done with, for saveFrame
	std::thread _worker;

	QMutex _frameLock;
	Frame _frame;
	QImage _fallback;

	QList<QPointer<QQuickItem>> _items;      // window thread only (task group 12)
	std::atomic<bool> _redrawAsked{false};  // a redraw is on its way to the window thread

	FrameHistory _history;
	std::atomic<bool> _matchingWanted{false};
	std::atomic<double> _matchTime{-1};      // [s] the sim time asked for
	std::atomic<double> _matchGapMs{-1};
	std::atomic<int> _matchMissed{0};
	std::atomic<double> _lastMissedTime{-1};
	std::atomic<int> _shownFrames{0};
	std::atomic<double> _lastShownStamp{-1};  // [s] sim time of the matched frame handed out last
	std::atomic<double> _lastSimClock{-1};   // [s] newest sim clock seen
	std::atomic<double> _lastArrival{0};       // [ms] steady clock of the newest frame
	std::atomic<int> _received{0};
	std::atomic<int> _skipped{0};
	std::atomic<int> _lastW{0}, _lastH{0};

	QTimer _timer;
	bool _live{false};
	int _frameWidth{0}, _frameHeight{0};
	double _frameRate{0};
	double _shownRate{0};
	bool _shownSlow{false};
	int _prevShown{0};
	double _simDelayMs{-1};
	int _prevReceived{0};
	double _prevTime{0};
	QThreadPool _savePool;                // last: its writer ends before the rest is destroyed
};

double nowMs(); // [ms] steady clock
