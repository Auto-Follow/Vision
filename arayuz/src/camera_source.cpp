#include "camera_source.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QImageWriter>
#include <QMetaObject>

#include <gst/app/gstappsink.h>
#include <gst/gst.h>
#include <gst/video/video.h>

#include <chrono>
#include <cstring>

double nowMs()
{
	using namespace std::chrono;
	return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

namespace
{
std::mutex delayLock;
double delaySum = 0; // [ms] sum of (sim clock at arrival - frame stamp) since the last status update
int delayCount = 0;
}

CameraSource::CameraSource(const QString &topic, const QString &clockTopic, const QString &fallbackImage, bool listen,
			     int h264Port, QObject *parent)
	: QObject(parent), _topic(h264Port > 0 ? QStringLiteral("udp://127.0.0.1:%1 (H.264/RTP)").arg(h264Port) : topic),
	  _clockTopic(clockTopic)
{
	_fallback = fallbackImage.isEmpty() ? QImage() : QImage(fallbackImage).convertToFormat(QImage::Format_RGBX8888);
	{
		QMutexLocker lock(&_frameLock);
		_frame.image = _fallback;
		_frame.order = 1;
	}

	_worker = std::thread([this] { work(); });

	if (h264Port > 0) {
		startH264(h264Port);
	} else if (listen) {
		_node = std::make_unique<gz::transport::Node>();
		setImageListening(true); // until the window says whether the camera panel is shown
		// the clock only once the world publishes (setClockListening): see the header
	}

	_prevTime = nowMs();
	connect(&_timer, &QTimer::timeout, this, &CameraSource::updateStatus);
	_timer.setObjectName(QStringLiteral("camera_status")); // named in the speed measurement
	_timer.start(500);
}

CameraSource::~CameraSource()
{
	if (_pipeline) {
		gst_element_set_state(_pipeline, GST_STATE_NULL); // no more appsink callbacks after this
		gst_object_unref(_pipeline);
	}

	_guard->close(); // no more gz callbacks after this (a running one has finished)
	_node.reset();
	_pending.stop();
	_worker.join();
}

void CameraSource::setImageListening(bool on)
{
	_imageWanted = on;

	if (!_node || on == _imageListening) { return; }

	if (on) {
		_imageListening = _node->Subscribe(_topic.toStdString(), GzGuard::wrap(_guard, this, &CameraSource::imageArrived));
	} else {
		_node->Unsubscribe(_topic.toStdString()); // the full-size frames cost Gazebo time even when nobody draws them
		_imageListening = false;
	}
}

void CameraSource::setClockListening(bool on)
{
	if (!_node || _clockTopic.isEmpty() || on == _clockListening) { return; }

	if (on) {
		_clockListening = _node->Subscribe(_clockTopic.toStdString(), GzGuard::wrap(_guard, this, &CameraSource::clockArrived));
	} else {
		_node->Unsubscribe(_clockTopic.toStdString());
		_clockListening = false;
		_lastSimClock.store(-1); // the next sim starts its clock again
	}
}

void CameraSource::clockArrived(const gz::msgs::Clock &msg)
{
	_lastSimClock.store(msg.sim().sec() + msg.sim().nsec() * 1e-9);
}

// gz-transport thread: copy the bytes and hand them to the worker; never do image work here.
void CameraSource::imageArrived(const gz::msgs::Image &msg)
{
	if (_replay.load()) { return; } // a playback shows the recorded video instead

	const double arrival = nowMs();
	_received++;
	_lastArrival.store(arrival);
	_lastW.store(int(msg.width()));
	_lastH.store(int(msg.height()));

	const double clockText = _lastSimClock.load();

	if (clockText >= 0 && msg.has_header()) {
		const double stamp = msg.header().stamp().sec() + msg.header().stamp().nsec() * 1e-9;
		std::lock_guard<std::mutex> lock(delayLock);
		delaySum += (clockText - stamp) * 1000.0;
		delayCount++;
	}

	if (msg.pixel_format_type() != gz::msgs::PixelFormatType::RGB_INT8) { return; } // the sim camera sends RGB

	RawFrame raw;
	raw.data = msg.data();
	raw.width = int(msg.width());
	raw.height = int(msg.height());
	raw.stride = msg.step() > 0 ? int(msg.step()) : 3 * raw.width;
	raw.arrivalMs = arrival;
	raw.stamp = msg.has_header() ? msg.header().stamp().sec() + msg.header().stamp().nsec() * 1e-9 : -1;

	if (_pending.put(std::move(raw))) { _skipped++; } // the worker had not taken the previous one: dropped
}

// Worker thread: shrink only the newest frame to half size (2 x 2 average) and publish it.
void CameraSource::work()
{
	RawFrame raw;

	while (_pending.take(raw)) {
		const std::string &buf = raw.data;
		const int w = raw.width, h = raw.height, step = raw.stride;
		const double arrival = raw.arrivalMs, stamp = raw.stamp;

		if (int(buf.size()) < step * h || w < 2 || h < 2) { continue; }

		const int yw = w / 2, yh = h / 2;
		QImage half(yw, yh, QImage::Format_RGBX8888);
		const auto *src = reinterpret_cast<const uchar *>(buf.data());

		for (int y = 0; y < yh; y++) {
			const uchar *a = src + (2 * y) * step, *b = a + step;
			uchar *output = half.scanLine(y);

			for (int x = 0; x < yw; x++, a += 6, b += 6, output += 4) {
				output[0] = uchar((a[0] + a[3] + b[0] + b[3]) >> 2);
				output[1] = uchar((a[1] + a[4] + b[1] + b[4]) >> 2);
				output[2] = uchar((a[2] + a[5] + b[2] + b[5]) >> 2);
				output[3] = 255;
			}
		}

		// frame matching: keep the very frame shown live, with its sim time (only while asked). The image is shared with
		// the live one, not copied: as sharp as live, at the cost of memory
		if (_matchingWanted.load() && !_replay.load() && stamp >= 0) { _history.push(stamp, half); }

		publishFrame(half, arrival);

		QMutexLocker lock(&_lastLock);
		std::swap(_last, raw); // kept, not copied: the buffer of the frame before is filled next
	}
}

QImage CameraSource::fullFrame()
{
	if (!_replay.load() && live()) {
		QMutexLocker lock(&_lastLock);

		if (_last.width > 0 && int(_last.data.size()) >= _last.stride * _last.height) {
			return QImage(reinterpret_cast<const uchar *>(_last.data.data()), _last.width, _last.height, _last.stride,
				      QImage::Format_RGB888).copy();
		}
	}

	return newest().image;
}

void CameraSource::saveFrame(const QString &folder)
{
	const QImage image = live() || replay() || hasSample() ? fullFrame() : QImage();

	if (image.isNull()) {
		emit frameSaved(QString(), 0, 0, QStringLiteral("görüntü yok"));
		return;
	}

	_savePool.setMaxThreadCount(1); // one after another: two of the same second see each other's name
	const QString stem = folder + "/kare_" + QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss");
	_savePool.start([this, image, folder, stem] {
		QString file = stem + ".png";
		QString error;

		for (int n = 2; QFileInfo::exists(file); n++) { file = stem + "_" + QString::number(n) + ".png"; }

		if (!QDir().mkpath(folder)) {
			error = QStringLiteral("klasör açılamadı: %1").arg(folder);

		} else {
			QImageWriter writer(file, "png");

			if (!writer.write(image.convertToFormat(QImage::Format_RGB888))) {
				error = QStringLiteral("yazılamadı: %1 (%2)").arg(file, writer.errorString());
				QFile::remove(file); // a half picture (a full disk) is not left behind
			}
		}

		emit frameSaved(file, image.width(), image.height(), error); // queued to the window thread
	});
}

void CameraSource::setReplay(bool on, const QString &label)
{
	if (on == _replay.load() && (!on || _path == "kayıttan: " + label)) { return; }

	if (on && !_replay.load()) { _livePath = _path; }

	_replay = on;
	_replayShown = false;
	_history.clear(); // live frames of before
	_matchGapMs.store(-1);
	_path = on ? "kayıttan: " + label : _livePath;
	_lastArrival.store(0);
	_lastW.store(0);
	_lastH.store(0);
	publishFrame(_fallback, 0); // nothing of the other source stays on the screen
	updateStatus();
}

void CameraSource::showReplayFrame(const QImage &image, int width, int height)
{
	if (!_replay.load()) { return; }

	const double arrival = nowMs();
	_received++;
	_lastArrival.store(arrival);
	_lastW.store(width);
	_lastH.store(height);
	_replayShown = true;
	publishFrame(image, arrival);
}

void CameraSource::publishFrame(const QImage &image, double arrivalMs)
{
	{
		QMutexLocker lock(&_frameLock);
		_frame.image = image;
		_frame.arrivalMs = arrivalMs;
		_frame.order++;
	}

	requestRedraw();
}

CameraSource::Frame CameraSource::newest()
{
	const double asked = _matchTime.load();

	if (_matchingWanted.load() && !_replay.load() && asked >= 0) {
		const FrameHistory::Match m = _history.nearest(asked);

		if (!m.image.isNull()) {
			_matchGapMs.store(m.gap * 1000);

			if (_lastShownStamp.exchange(m.stamp) != m.stamp) { _shownFrames++; } // a redraw of the same frame is not counted

			Frame f;
			f.image = m.image;
			f.arrivalMs = 0;                                     // not a new arrival: not counted by Metrics
			f.order = (quint64(1) << 63) | quint64(m.stamp * 1e6); // changes with the shown frame
			return f;
		}
	}

	QMutexLocker lock(&_frameLock);
	return _frame;
}

void CameraSource::setMatching(bool on)
{
	if (on == _matchingWanted.load()) { return; }

	_matchingWanted.store(on);

	if (!on) {
		_history.clear();
		_matchGapMs.store(-1);
		_lastShownStamp.store(-1);
	}

	{
		QMutexLocker lock(&_frameLock);
		_frame.order++; // the item draws again: the newest frame (or the matched one)
	}
	requestRedraw();
}

// The items live and die on the window thread, so only that thread calls them (task group 12): a worker that
// checked an item's QPointer and then called the item reached one the window thread destroyed in between (a panel or
// the window closing while frames arrive). This object outlives every thread that publishes (its destructor stops its
// own; main() destroys ReplayVideo, which stops a playback's, before it) and a call still queued for it goes with it.
// One call at a time, however long the window thread is busy: the item draws the newest frame anyway.
void CameraSource::requestRedraw()
{
	if (_redrawAsked.exchange(true)) { return; }

	QMetaObject::invokeMethod(this, [this] {
		_redrawAsked = false;

		for (const auto &item : std::as_const(_items)) {
			if (item) { item->update(); }
		}
	}, Qt::QueuedConnection);
}

void CameraSource::setMatchTime(double simTime)
{
	_matchTime.store(simTime);

	if (!_matchingWanted.load() || _replay.load() || simTime < 0) { return; }

	const FrameHistory::Match m = _history.nearest(simTime);

	if (!m.image.isNull() && !m.matched && simTime != _lastMissedTime.load()) {
		_lastMissedTime.store(simTime);
		_matchMissed++;
	}

	requestRedraw();
}

bool CameraSource::slowAfter(bool wasSlow, double receivedRate, double shownRate)
{
	if (!(receivedRate >= 1)) { return false; } // no stream: nothing to be slower than

	return shownRate < (wasSlow ? BACK_AT : SLOW_BELOW) * receivedRate;
}

void CameraSource::addItem(QQuickItem *item)
{
	_items.append(item);
}

void CameraSource::updateStatus()
{
	const double now = nowMs();
	const int received = _received.load();
	const double duration = (now - _prevTime) / 1000.0;
	_frameRate = duration > 0 ? (received - _prevReceived) / duration : 0;
	_prevReceived = received;
	const int shown = _shownFrames.load();
	_shownRate = matching() && duration > 0 ? (shown - _prevShown) / duration : 0;
	_prevShown = shown;
	_shownSlow = matching() && slowAfter(_shownSlow, _frameRate, _shownRate);
	_prevTime = now;

	// a playback is "live" from its first frame on, also while paused (the same frame stays)
	const bool isLive = _replay.load() ? _replayShown.load() : _lastArrival.load() > 0 && now - _lastArrival.load() < 1500;

	if (_live && !isLive) { // the stream stopped: dark (or the test sample), also with frame matching
		if (!_replay.load()) { _history.clear(); }

		publishFrame(_fallback, 0);
	}

	_live = isLive;

	if (_pipeline && isLive && !_decoderFound && !_replay.load()) { // which decoder decodebin chose (window thread, once)
		GstIterator *it = gst_bin_iterate_recurse(GST_BIN(_pipeline));
		GValue value = G_VALUE_INIT;

		while (gst_iterator_next(it, &value) == GST_ITERATOR_OK) {
			auto *item = GST_ELEMENT(g_value_get_object(&value));
			GstElementFactory *factory = gst_element_get_factory(item);
			const gchar *kind = factory ? gst_element_factory_get_metadata(factory, GST_ELEMENT_METADATA_KLASS) : nullptr;

			if (kind && strstr(kind, "Decoder") && strstr(kind, "Video")) {
				_path = _path.section(" (", 0, 0) + " (" + QString::fromUtf8(GST_OBJECT_NAME(factory)) + ")";
				_decoderFound = true;
			}

			g_value_reset(&value);
		}

		g_value_unset(&value);
		gst_iterator_free(it);
	}
	_frameWidth = isLive ? _lastW.load() : _fallback.width();
	_frameHeight = isLive ? _lastH.load() : _fallback.height();
	{
		std::lock_guard<std::mutex> lock(delayLock);

		if (delayCount > 0) { _simDelayMs = delaySum / delayCount; }

		delaySum = 0;
		delayCount = 0;
	}
	emit statusChanged();
}

// The stream is decoded and shrunk to half size (1152 x 648) by GStreamer. decodebin picks the decoder from the
// stream's profile: VA-API (the graphics card) for 4:2:0 streams, the software decoder otherwise (the sim's
// GstCameraSystem encodes RGB as High 4:4:4, which VA-API cannot decode; measured). AUTO_FOLLOW_H264_HATTI replaces the part
// between the parser and the appsink.
bool CameraSource::startH264(int port)
{
	gst_init(nullptr, nullptr);
	const QString input = QStringLiteral("udpsrc port=%1 buffer-size=4000000 caps=\"application/x-rtp,media=video,"
					     "clock-rate=90000,encoding-name=H264\" ! rtph264depay ! h264parse name=parser ! ").arg(port);
	const QString sink = QStringLiteral(" ! appsink name=sink drop=true max-buffers=1 sync=false");
	QStringList options;

	if (qEnvironmentVariableIsSet("AUTO_FOLLOW_H264_HATTI")) { options << QString::fromLocal8Bit(qgetenv("AUTO_FOLLOW_H264_HATTI")); }

	options << "decodebin ! videoconvert ! videoscale ! video/x-raw,format=RGBA,width=1152,height=648";

	for (const QString &middle : options) {
		GError *error = nullptr;
		GstElement *pipe = gst_parse_launch((input + middle + sink).toUtf8().constData(), &error);

		if (!pipe || error) {
			if (error) { g_error_free(error); }

			if (pipe) { gst_object_unref(pipe); }

			continue;
		}

		GstElement *last = gst_bin_get_by_name(GST_BIN(pipe), "sink");
		GstAppSinkCallbacks callbacks{};
		callbacks.new_sample = [](GstAppSink * s, gpointer k) { return GstFlowReturn(CameraSource::h264Frame(s, k)); };
		gst_app_sink_set_callbacks(GST_APP_SINK(last), &callbacks, this, nullptr);
		gst_object_unref(last);

		_pipeline = pipe; // before PLAYING: the first frame's callback reads it

		if (gst_element_set_state(pipe, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
			_pipeline = nullptr;
			gst_object_unref(pipe);
			continue;
		}

		_path = QStringLiteral("H.264 UDP %1 (%2)").arg(port).arg(middle.section(' ', 0, 0));
		return true;
	}

	_path = QStringLiteral("H.264 UDP %1: GStreamer hattı kurulamadı").arg(port);
	return false;
}

int CameraSource::h264Frame(GstAppSink *sink, void *k)
{
	auto *src = static_cast<CameraSource *>(k);
	GstSample *sample = gst_app_sink_pull_sample(sink);

	if (!sample) { return GST_FLOW_OK; }

	if (src->_replay.load()) { // a playback shows the recorded video instead
		gst_sample_unref(sample);
		return GST_FLOW_OK;
	}

	const double arrival = nowMs();
	GstVideoInfo appInfo;
	GstVideoFrame frame;

	if (gst_video_info_from_caps(&appInfo, gst_sample_get_caps(sample))
	    && gst_video_frame_map(&frame, &appInfo, gst_sample_get_buffer(sample), GST_MAP_READ)) {
		const int w = GST_VIDEO_FRAME_WIDTH(&frame), h = GST_VIDEO_FRAME_HEIGHT(&frame);
		const int step = GST_VIDEO_FRAME_PLANE_STRIDE(&frame, 0);
		const auto *buf = static_cast<const uchar *>(GST_VIDEO_FRAME_PLANE_DATA(&frame, 0));
		QImage image(w, h, QImage::Format_RGBX8888);

		for (int y = 0; y < h; y++) { std::memcpy(image.scanLine(y), buf + y * step, size_t(w) * 4); }

		gst_video_frame_unmap(&frame);
		src->_received++;
		src->_lastArrival.store(arrival);

		if (src->_lastW.load() == 0) { // the stream's own size, read once from the parser (before shrinking)
			GstElement *h264Parser = gst_bin_get_by_name(GST_BIN(src->_pipeline), "parser");
			GstPad *pad = h264Parser ? gst_element_get_static_pad(h264Parser, "src") : nullptr;
			GstCaps *caps = pad ? gst_pad_get_current_caps(pad) : nullptr;
			int ow = 2 * w, oh = 2 * h;

			if (caps) {
				const GstStructure *structure = gst_caps_get_structure(caps, 0);
				gst_structure_get_int(structure, "width", &ow);
				gst_structure_get_int(structure, "height", &oh);
				gst_caps_unref(caps);
			}

			if (pad) { gst_object_unref(pad); }

			if (h264Parser) { gst_object_unref(h264Parser); }

			src->_lastW.store(ow);
			src->_lastH.store(oh);
		}

		src->publishFrame(image, arrival);
	}

	gst_sample_unref(sample);
	return GST_FLOW_OK;
}
