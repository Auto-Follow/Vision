#include "replay_video.h"

#include "camera_source.h"

#include <QDebug>

#include <gst/app/gstappsink.h>
#include <gst/gst.h>
#include <gst/video/video.h>

#include <chrono>
#include <condition_variable>
#include <cstring>
#include <functional>
#include <mutex>

namespace
{
// a worker's waits (a state change, the next frame) are made of these: a cut worker stops waiting within one
constexpr GstClockTime SLICE = 50 * GST_MSECOND;

// the element's state change, waited for at most limit; ASYNC (not settled) once stop() says so
GstStateChangeReturn settle(GstElement *element, GstClockTime limit, const std::function<bool()> &stop)
{
	GstStateChangeReturn r = GST_STATE_CHANGE_ASYNC;

	for (GstClockTime waited = 0; r == GST_STATE_CHANGE_ASYNC && waited < limit && !stop(); waited += SLICE) {
		r = gst_element_get_state(element, nullptr, nullptr, SLICE);
	}

	return r;
}
}

// One opened video. The worker reaches the object (owner) and the camera only under mutex and only while not cut;
// the object cuts it under the same mutex (close, open, the destructor), so after that nothing of it arrives.
struct ReplayVideo::Job {
	Job(ReplayVideo *o, CameraSource *c, const QString &f, int g) : owner(o), camera(c), file(f), generation(g) {}

	bool cancelled()
	{
		std::lock_guard<std::mutex> lock(mutex);
		return cut;
	}

	ReplayVideo *const owner;
	CameraSource *const camera;
	const QString file;
	const int generation;
	std::mutex mutex;
	std::condition_variable wake;      // a frame asked, or cut
	std::condition_variable ended;     // done
	int target{-1};                    // under mutex
	bool cut{false};                   // under mutex
	bool done{false};                  // under mutex: nothing left to do, its thread is returning
	// the worker's own
	GstElement *pipeline{nullptr};
	GstElement *sink{nullptr};
	double fps{30};
	int width{0}, height{0};           // [px] the video's own size
	int current{-1};
	int seeks{0};
};

ReplayVideo::ReplayVideo(CameraSource *camera, QObject *parent) : QObject(parent), _camera(camera)
{
	gst_init(nullptr, nullptr);
}

ReplayVideo::~ReplayVideo()
{
	cut();
	const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(DRAIN_MS);

	for (auto &worker : _workers) {
		const std::shared_ptr<Job> job = worker.first;
		std::unique_lock<std::mutex> lock(job->mutex);
		const bool done = job->ended.wait_until(lock, until, [&job] { return job->done; });
		lock.unlock();

		if (done) {
			worker.second.join();
		} else {
			qWarning().noquote() << QStringLiteral("Kayıttan oynatma: kapanırken %1 ms beklendi, %2 hâlâ cevap vermiyor; "
							       "okuyan iş parçacığı programın sonuna bırakıldı").arg(DRAIN_MS).arg(job->file);
			worker.second.detach();
		}
	}
}

void ReplayVideo::open(const QString &file)
{
	if (file == _file && _job) { return; }

	close();
	_file = file;
	_error.clear();
	_shown = -1;
	_seeks = 0;
	_width = 0;
	_height = 0;
	_job = std::make_shared<Job>(this, _camera, file, _generation);
	_workers.emplace_back(_job, std::thread(&ReplayVideo::work, _job));
	emit changed();
}

void ReplayVideo::close()
{
	cut();

	if (!_file.isEmpty()) {
		_file.clear();
		_shown = -1;
		emit changed();
	}
}

void ReplayVideo::cut()
{
	if (_job) {
		{
			std::lock_guard<std::mutex> lock(_job->mutex);
			_job->cut = true;
		}
		_job->wake.notify_all();
		_job.reset();
	}

	_generation++; // what the cut worker sent before is dropped
	reap();
}

void ReplayVideo::reap()
{
	for (auto it = _workers.begin(); it != _workers.end();) {
		bool done;
		{
			std::lock_guard<std::mutex> lock(it->first->mutex);
			done = it->first->done;
		}

		if (done) {
			it->second.join(); // it has only to return
			it = _workers.erase(it);
		} else {
			++it;
		}
	}
}

void ReplayVideo::show(int frame)
{
	if (frame < 0 || !_job) { return; }

	{
		std::lock_guard<std::mutex> lock(_job->mutex);

		if (_job->target == frame) { return; }

		_job->target = frame;
	}
	_job->wake.notify_all();
}

// the pipeline: the parser's caps give the video's size first (no decoding), then the decoding pipeline is built with
// the shrinking size; frames come out RGBA, one at a time (max-buffers 2, nothing dropped: the decoder waits for us).
// Opening the file (filesrc, in the state change) may wait in the kernel: only this thread waits.
bool ReplayVideo::build(Job &job, QString *why)
{
	const auto stop = [&job] { return job.cancelled(); };
	GError *error = nullptr;

	// gst_parse_launch builds a pipeline without the parts that are not installed: named here, or the video would be blamed
	const QList<QPair<const char *, const char *>> parts = {{"matroskademux", "gstreamer1.0-plugins-good"},
		{"h264parse", "gstreamer1.0-plugins-bad"}, {"videoscale", "gstreamer1.0-plugins-base"}, {"appsink", "gstreamer1.0-plugins-base"}};

	for (const auto &part : parts) {
		GstElementFactory *factory = gst_element_factory_find(part.first);

		if (!factory) {
			*why = QStringLiteral("GStreamer eklentisi eksik: %1. Terminalde kur: sudo apt install %2").arg(part.first, part.second);
			return false;
		}

		gst_object_unref(factory);
	}

	// decodebin picks any H.264 decoder of rank marginal or more (avdec_h264, OpenH264, VA-API ...); without one the
	// decoding pipeline only fails later. Ubuntu's most often missing one is libav's
	GstCaps *h264 = gst_caps_from_string("video/x-h264");
	GList *decoders = gst_element_factory_list_get_elements(GST_ELEMENT_FACTORY_TYPE_DECODER
			  | GST_ELEMENT_FACTORY_TYPE_MEDIA_VIDEO, GST_RANK_MARGINAL);
	GList *h264Decoders = gst_element_factory_list_filter(decoders, h264, GST_PAD_SINK, FALSE);
	const bool noDecoder = h264Decoders == nullptr;
	gst_plugin_feature_list_free(h264Decoders);
	gst_plugin_feature_list_free(decoders);
	gst_caps_unref(h264);

	if (noDecoder) {
		*why = QStringLiteral("GStreamer eklentisi eksik: H.264 çözücüsü (avdec_h264). Terminalde kur: sudo apt install "
				      "gstreamer1.0-libav");
		return false;
	}

	GstElement *probe = gst_parse_launch("filesrc name=dosya ! matroskademux ! h264parse name=ayristir ! fakesink", &error);

	if (!probe) {
		*why = QStringLiteral("GStreamer: %1").arg(error ? error->message : "?");
		g_clear_error(&error);
		return false;
	}

	GstElement *src = gst_bin_get_by_name(GST_BIN(probe), "dosya");
	g_object_set(src, "location", job.file.toUtf8().constData(), nullptr);
	gst_object_unref(src);
	gst_element_set_state(probe, GST_STATE_PAUSED);
	int w = 0, h = 0, fn = 30, fd = 1;

	if (settle(probe, 10 * GST_SECOND, stop) == GST_STATE_CHANGE_SUCCESS) {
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

	if (stop()) { return false; } // closed meanwhile: nobody reads the reason

	if (w <= 0 || h <= 0) {
		*why = QStringLiteral("video açılamadı (H.264 MKV değil ya da bozuk): %1").arg(job.file);
		return false;
	}

	job.width = w;
	job.height = h;
	job.fps = fn > 0 && fd > 0 ? double(fn) / fd : 30.0;
	const int sw = w > 1280 ? w / 2 : w, sh = w > 1280 ? h / 2 : h; // the live camera's half size
	const QString line = QStringLiteral("filesrc name=dosya ! matroskademux ! h264parse ! decodebin ! videoscale ! "
					    "video/x-raw,width=%1,height=%2 ! videoconvert ! video/x-raw,format=RGBA ! "
					    "appsink name=cikis sync=false max-buffers=2 drop=false").arg(sw).arg(sh);
	job.pipeline = gst_parse_launch(line.toUtf8().constData(), &error);

	if (!job.pipeline) {
		*why = QStringLiteral("GStreamer: %1").arg(error ? error->message : "?");
		g_clear_error(&error);
		return false;
	}

	src = gst_bin_get_by_name(GST_BIN(job.pipeline), "dosya");
	g_object_set(src, "location", job.file.toUtf8().constData(), nullptr);
	gst_object_unref(src);
	job.sink = gst_bin_get_by_name(GST_BIN(job.pipeline), "cikis");
	gst_element_set_state(job.pipeline, GST_STATE_PLAYING);

	if (settle(job.pipeline, 10 * GST_SECOND, stop) == GST_STATE_CHANGE_FAILURE) {
		*why = QStringLiteral("video çözülemedi (çözücü yok?): %1").arg(job.file);
		teardown(job);
		return false;
	}

	job.current = -1;
	return true;
}

void ReplayVideo::teardown(Job &job)
{
	if (job.pipeline) {
		gst_element_set_state(job.pipeline, GST_STATE_NULL);

		if (job.sink) { gst_object_unref(job.sink); }

		gst_object_unref(job.pipeline);
	}

	job.pipeline = nullptr;
	job.sink = nullptr;
}

void ReplayVideo::work(std::shared_ptr<Job> job)
{
	// with job->mutex held and the job not cut (so the object is alive: its destructor cuts first): use() runs on the
	// window thread, only while no other video was opened since
	const auto post = [&job](std::function<void(ReplayVideo *)> use) {
		ReplayVideo *owner = job->owner;
		const int generation = job->generation;
		QMetaObject::invokeMethod(owner, [owner, generation, use] {
			if (generation == owner->_generation) { use(owner); }
		}, Qt::QueuedConnection);
	};
	QString why;
	const bool ok = build(*job, &why);
	{
		std::lock_guard<std::mutex> lock(job->mutex);

		if (!job->cut) {
			post([why, w = job->width, h = job->height](ReplayVideo * v) {
				v->_error = why;
				v->_width = w;
				v->_height = h;
				emit v->changed();
			});
		}
	}

	while (true) {
		int n = -1;
		{
			std::unique_lock<std::mutex> lock(job->mutex);
			job->wake.wait(lock, [&job] { return job->cut || (job->target >= 0 && job->target != job->current); });

			if (job->cut) { break; }

			n = job->target;
		}

		if (!ok) {
			job->current = n; // nothing to decode; wait for the next ask
			continue;
		}

		// the next frames are pulled in order; anything else is an accurate jump (decodes from the key frame before)
		if (job->current < 0 || n <= job->current || n > job->current + 45) {
			const gint64 position = gint64((n / job->fps) * GST_SECOND) + 2 * GST_MSECOND; // inside frame n's span
			gst_element_seek_simple(job->pipeline, GST_FORMAT_TIME, GstSeekFlags(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_ACCURATE), position);
			job->seeks++;
			job->current = -1;
		}

		GstSample *sample = nullptr;
		int index = -1;
		QString error;

		while (true) {
			// the next frame: at most 5 s, null at the video's end or once cut
			GstSample *next = nullptr;

			for (GstClockTime waited = 0; !next && waited < 5 * GST_SECOND && !job->cancelled(); waited += SLICE) {
				next = gst_app_sink_try_pull_sample(GST_APP_SINK(job->sink), SLICE);

				if (!next && gst_app_sink_is_eos(GST_APP_SINK(job->sink))) { break; }
			}

			if (!next) {
				error = gst_app_sink_is_eos(GST_APP_SINK(job->sink)) ? QStringLiteral("videoda kare %1 yok (video bitti)").arg(n)
					: QStringLiteral("kare %1 çözülemedi (5 sn)").arg(n);
				break;
			}

			GstBuffer *buffer = gst_sample_get_buffer(next);
			index = GST_BUFFER_PTS_IS_VALID(buffer) ? frameOf(double(GST_BUFFER_PTS(buffer)) / GST_SECOND, job->fps) : job->current + 1;

			if (sample) { gst_sample_unref(sample); }

			sample = next;

			if (index >= n) { break; }

			{
				std::lock_guard<std::mutex> lock(job->mutex);

				if (job->cut || job->target != n) { break; } // asked for another frame meanwhile
			}
		}

		QImage image;

		if (sample) {
			GstVideoInfo info;
			GstVideoFrame frame;

			if (gst_video_info_from_caps(&info, gst_sample_get_caps(sample))
			    && gst_video_frame_map(&frame, &info, gst_sample_get_buffer(sample), GST_MAP_READ)) {
				const int w = GST_VIDEO_FRAME_WIDTH(&frame), h = GST_VIDEO_FRAME_HEIGHT(&frame);
				const int step = GST_VIDEO_FRAME_PLANE_STRIDE(&frame, 0);
				const auto *buf = static_cast<const uchar *>(GST_VIDEO_FRAME_PLANE_DATA(&frame, 0));
				image = QImage(w, h, QImage::Format_RGBX8888);

				for (int y = 0; y < h; y++) { std::memcpy(image.scanLine(y), buf + y * step, size_t(w) * 4); }

				gst_video_frame_unmap(&frame);
			}

			gst_sample_unref(sample);
			job->current = index;
		} else {
			job->current = n;
		}

		{
			std::lock_guard<std::mutex> lock(job->mutex);

			if (job->cut) { break; } // closed meanwhile: neither the camera nor the object gets this frame

			if (!image.isNull()) { job->camera->showReplayFrame(image, job->width, job->height); }

			post([index, error, seeks = job->seeks](ReplayVideo * v) {
				v->_shown = index;
				v->_error = error;
				v->_seeks = seeks;
				emit v->changed();
				emit v->frameShown(index);
			});
		}
	}

	teardown(*job);
	{
		std::lock_guard<std::mutex> lock(job->mutex);
		job->done = true;
	}
	job->ended.notify_all();
}
