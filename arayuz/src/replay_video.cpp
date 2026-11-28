#include "replay_video.h"

#include "camera_source.h"

#include <gst/app/gstappsink.h>
#include <gst/gst.h>
#include <gst/video/video.h>

#include <cstring>

ReplayVideo::ReplayVideo(CameraSource *camera, QObject *parent) : QObject(parent), _camera(camera)
{
	gst_init(nullptr, nullptr);
}

ReplayVideo::~ReplayVideo()
{
	close();
}

void ReplayVideo::open(const QString &file)
{
	if (file == _file && _worker.joinable()) { return; }

	close();
	_file = file;
	_error.clear();
	_shown = -1;
	_seeks = 0;
	_seekCount = 0;
	{
		std::lock_guard<std::mutex> lock(_lock);
		_closing = false;
		_target = -1;
	}
	_worker = std::thread([this, file] { work(file); });
	emit changed();
}

void ReplayVideo::close()
{
	{
		std::lock_guard<std::mutex> lock(_lock);
		_closing = true;
	}
	_wake.notify_all();

	if (_worker.joinable()) { _worker.join(); }

	if (!_file.isEmpty()) {
		_file.clear();
		_shown = -1;
		emit changed();
	}
}

void ReplayVideo::show(int frame)
{
	if (frame < 0) { return; }

	{
		std::lock_guard<std::mutex> lock(_lock);

		if (_target == frame) { return; }

		_target = frame;
	}
	_wake.notify_all();
}

// the pipeline: the parser's caps give the video's size first (no decoding), then the decoding pipeline is built with
// the shrinking size; frames come out RGBA, one at a time (max-buffers 2, nothing dropped: the decoder waits for us)
bool ReplayVideo::build(const QString &file, QString *why)
{
	GError *error = nullptr;
	GstElement *probe = gst_parse_launch("filesrc name=dosya ! matroskademux ! h264parse name=ayristir ! fakesink", &error);

	if (!probe) {
		*why = QStringLiteral("GStreamer: %1").arg(error ? error->message : "?");
		g_clear_error(&error);
		return false;
	}

	GstElement *src = gst_bin_get_by_name(GST_BIN(probe), "dosya");
	g_object_set(src, "location", file.toUtf8().constData(), nullptr);
	gst_object_unref(src);
	gst_element_set_state(probe, GST_STATE_PAUSED);
	int w = 0, h = 0, fn = 30, fd = 1;

	if (gst_element_get_state(probe, nullptr, nullptr, 10 * GST_SECOND) == GST_STATE_CHANGE_SUCCESS) {
		GstElement *parser = gst_bin_get_by_name(GST_BIN(probe), "ayristir");
		GstPad *pad = gst_element_get_static_pad(parser, "src");
		GstCaps *caps = gst_pad_get_current_caps(pad);

		if (caps) {
			const GstStructure *s = gst_caps_get_structure(caps, 0);
			gst_structure_get_int(s, "width", &w);
			gst_structure_get_int(s, "height", &h);
			gst_structure_get_fraction(s, "framerate", &fn, &fd);
			gst_caps_unref(caps);
		}

		gst_object_unref(pad);
		gst_object_unref(parser);
	}

	gst_element_set_state(probe, GST_STATE_NULL);
	gst_object_unref(probe);

	if (w <= 0 || h <= 0) {
		*why = QStringLiteral("video açılamadı (H.264 MKV değil ya da bozuk): %1").arg(file);
		return false;
	}

	_width = w;
	_height = h;
	_fps = fn > 0 && fd > 0 ? double(fn) / fd : 30.0;
	const int sw = w > 1280 ? w / 2 : w, sh = w > 1280 ? h / 2 : h; // the live camera's half size
	const QString line = QStringLiteral("filesrc name=dosya ! matroskademux ! h264parse ! decodebin ! videoscale ! "
					    "video/x-raw,width=%1,height=%2 ! videoconvert ! video/x-raw,format=RGBA ! "
					    "appsink name=cikis sync=false max-buffers=2 drop=false").arg(sw).arg(sh);
	_pipeline = gst_parse_launch(line.toUtf8().constData(), &error);

	if (!_pipeline) {
		*why = QStringLiteral("GStreamer: %1").arg(error ? error->message : "?");
		g_clear_error(&error);
		return false;
	}

	src = gst_bin_get_by_name(GST_BIN(_pipeline), "dosya");
	g_object_set(src, "location", file.toUtf8().constData(), nullptr);
	gst_object_unref(src);
	_sink = gst_bin_get_by_name(GST_BIN(_pipeline), "cikis");
	gst_element_set_state(_pipeline, GST_STATE_PLAYING);

	if (gst_element_get_state(_pipeline, nullptr, nullptr, 10 * GST_SECOND) == GST_STATE_CHANGE_FAILURE) {
		*why = QStringLiteral("video çözülemedi (çözücü yok?): %1").arg(file);
		teardown();
		return false;
	}

	_current = -1;
	return true;
}

void ReplayVideo::teardown()
{
	if (_pipeline) {
		gst_element_set_state(_pipeline, GST_STATE_NULL);

		if (_sink) { gst_object_unref(_sink); }

		gst_object_unref(_pipeline);
	}

	_pipeline = nullptr;
	_sink = nullptr;
}

void ReplayVideo::work(QString file)
{
	QString why;
	const bool ok = build(file, &why);
	QMetaObject::invokeMethod(this, [this, why] {
		_error = why;
		emit changed();
	}, Qt::QueuedConnection);

	while (true) {
		int n = -1;
		{
			std::unique_lock<std::mutex> lock(_lock);
			_wake.wait(lock, [&] { return _closing || (_target >= 0 && _target != _current); });

			if (_closing) { break; }

			n = _target;
		}

		if (!ok) {
			_current = n; // nothing to decode; wait for the next ask
			continue;
		}

		// the next frames are pulled in order; anything else is an accurate jump (decodes from the key frame before)
		if (_current < 0 || n <= _current || n > _current + 45) {
			const gint64 position = gint64((n / _fps) * GST_SECOND) + 2 * GST_MSECOND; // inside frame n's span
			gst_element_seek_simple(_pipeline, GST_FORMAT_TIME, GstSeekFlags(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_ACCURATE), position);
			_seekCount++;
			_current = -1;
		}

		GstSample *sample = nullptr;
		int index = -1;
		QString error;

		while (true) {
			GstSample *next = gst_app_sink_try_pull_sample(GST_APP_SINK(_sink), 5 * GST_SECOND);

			if (!next) {
				error = gst_app_sink_is_eos(GST_APP_SINK(_sink)) ? QStringLiteral("videoda kare %1 yok (video bitti)").arg(n)
					: QStringLiteral("kare %1 çözülemedi (5 sn)").arg(n);
				break;
			}

			GstBuffer *buffer = gst_sample_get_buffer(next);
			index = GST_BUFFER_PTS_IS_VALID(buffer) ? frameOf(double(GST_BUFFER_PTS(buffer)) / GST_SECOND, _fps) : _current + 1;

			if (sample) { gst_sample_unref(sample); }

			sample = next;

			if (index >= n) { break; }

			{
				std::lock_guard<std::mutex> lock(_lock);

				if (_closing || _target != n) { break; } // asked for another frame meanwhile
			}
		}

		if (sample) {
			GstVideoInfo info;
			GstVideoFrame frame;

			if (gst_video_info_from_caps(&info, gst_sample_get_caps(sample))
			    && gst_video_frame_map(&frame, &info, gst_sample_get_buffer(sample), GST_MAP_READ)) {
				const int w = GST_VIDEO_FRAME_WIDTH(&frame), h = GST_VIDEO_FRAME_HEIGHT(&frame);
				const int step = GST_VIDEO_FRAME_PLANE_STRIDE(&frame, 0);
				const auto *buf = static_cast<const uchar *>(GST_VIDEO_FRAME_PLANE_DATA(&frame, 0));
				QImage image(w, h, QImage::Format_RGBX8888);

				for (int y = 0; y < h; y++) { std::memcpy(image.scanLine(y), buf + y * step, size_t(w) * 4); }

				gst_video_frame_unmap(&frame);
				_camera->showReplayFrame(image, _width, _height);
			}

			gst_sample_unref(sample);
			_current = index;
		} else {
			_current = n;
		}

		finish(index, error);
	}

	teardown();
}

void ReplayVideo::finish(int frame, const QString &error)
{
	const int seeks = _seekCount.load();
	QMetaObject::invokeMethod(this, [this, frame, error, seeks] {
		_shown = frame;
		_error = error;
		_seeks = seeks;
		emit changed();
		emit frameShown(frame);
	}, Qt::QueuedConnection);
}
