// The Kamera box "kayıttan" (spec 8b): the interface decodes the trial's own kamera.mkv and shows the frame the Vision
// chain works on (the status's oynatma.kare_no), so the chain's boxes and the picture are the same frame. GStreamer
// decodes on its own threads; a worker thread of this class seeks, pulls the asked frame and hands it to the camera
// (CameraSource::showReplayFrame). The window thread only stores the asked frame number.
//   filesrc ! matroskademux ! h264parse ! decodebin ! videoscale ! (half size above 1280 px) ! videoconvert ! RGBA
// Frame n of the video is the n-th row of kamera_kareler.csv (m06 Adım 45; its time stamp is n / 30 s, 53b).
//
// The window thread never waits for a worker (r5 V): closing a pipeline took 20-130 ms, and a file that answers late
// (a disk that spins up, a network folder) held the window for as long as the file. close() and open() only cut the
// open video's worker off; it ends by itself after its current step. A worker may outlive this object: it holds only
// its own Job, reaches this object and the camera only under the job's lock and not at all once cut, and every result
// it sent before carries its video's generation, which is dropped once another video is open. The destructor (the
// program's end) waits at most DRAIN_MS for the workers.
#pragma once

#include <QImage>
#include <QObject>
#include <QString>

#include <memory>
#include <thread>
#include <utility>
#include <vector>

class CameraSource;
typedef struct _GstElement GstElement;

class ReplayVideo : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QString file READ file NOTIFY changed)
	Q_PROPERTY(int shownFrame READ shownFrame NOTIFY changed)    // -1 = none yet
	Q_PROPERTY(int width READ width NOTIFY changed)              // [px] the video's own size
	Q_PROPERTY(int height READ height NOTIFY changed)
	Q_PROPERTY(QString error READ error NOTIFY changed)          // Turkish, "" = none
	Q_PROPERTY(int seeks READ seeks NOTIFY changed)              // jumps (not the next frames) since opened

public:
	explicit ReplayVideo(CameraSource *camera, QObject *parent = nullptr); // the camera outlives this object
	~ReplayVideo() override;

	QString file() const { return _file; }
	int shownFrame() const { return _shown; }
	int width() const { return _width; }
	int height() const { return _height; }
	QString error() const { return _error; }
	int seeks() const { return _seeks; }

	Q_INVOKABLE void open(const QString &file);   // a new video (the old one is closed); nothing shown until show()
	Q_INVOKABLE void close();
	Q_INVOKABLE void show(int frame);              // the frame to show; only the newest asked one is decoded

	// The frame of a time stamp [s] at fps; public for the tests.
	static int frameOf(double seconds, double fps) { return int(seconds * fps + 0.5); }

	// [ms] the longest the destructor waits for the workers; a worker still waiting for its file then (the system does
	// not answer) is left to the process's end, cut off from everything
	static constexpr int DRAIN_MS = 2000;

signals:
	void changed();
	void frameShown(int frame);

private:
	struct Job;                               // one opened video, shared with its worker (replay_video.cpp)
	static void work(std::shared_ptr<Job> job); // worker thread: touches only its job
	static bool build(Job &job, QString *why);
	static void teardown(Job &job);
	void cut();                               // the open video's worker reaches nothing from now on
	void reap();                              // joins the workers that have ended

	CameraSource *_camera;
	QString _file, _error;
	int _shown{-1}, _width{0}, _height{0}, _seeks{0};
	int _generation{0};                       // the open video's; a result of another generation is dropped
	std::shared_ptr<Job> _job;                // the open video's, null = none
	std::vector<std::pair<std::shared_ptr<Job>, std::thread>> _workers; // not joined yet (cut ones may still run)
};
