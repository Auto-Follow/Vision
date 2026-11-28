// The Kamera box "kayıttan" (spec 8b): the interface decodes the trial's own kamera.mkv and shows the frame the Vision
// chain works on (the status's oynatma.kare_no), so the chain's boxes and the picture are the same frame. GStreamer
// decodes on its own threads; a worker thread of this class seeks, pulls the asked frame and hands it to the camera
// (CameraSource::showReplayFrame). The window thread only stores the asked frame number.
//   filesrc ! matroskademux ! h264parse ! decodebin ! videoscale ! (half size above 1280 px) ! videoconvert ! RGBA
// Frame n of the video is the n-th row of kamera_kareler.csv (m06 Adım 45; its time stamp is n / 30 s, 53b).
#pragma once

#include <QImage>
#include <QObject>
#include <QString>

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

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
	explicit ReplayVideo(CameraSource *camera, QObject *parent = nullptr);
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

signals:
	void changed();
	void frameShown(int frame);

private:
	void work(QString file);              // worker thread
	bool build(const QString &file, QString *why);
	void finish(int frame, const QString &error);
	void teardown();

	CameraSource *_camera;
	QString _file, _error;
	int _shown{-1}, _width{0}, _height{0}, _seeks{0};
	std::thread _worker;
	std::mutex _lock;
	std::condition_variable _wake;
	int _target{-1};                     // under _lock
	bool _closing{false};                // under _lock
	GstElement *_pipeline{nullptr};      // worker thread only
	GstElement *_sink{nullptr};
	double _fps{30};
	int _current{-1};
	std::atomic<int> _seekCount{0};
};
