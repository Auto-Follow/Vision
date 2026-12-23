#include "metrics.h"

#include "camera_source.h" // nowMs

#include <QDateTime>
#include <QEvent>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMetaEnum>
#include <QPointer>
#include <QThread>
#include <QTimer>

#include <sys/resource.h>

#include <algorithm>

double cpuSeconds()
{
	rusage usage;
	getrusage(RUSAGE_SELF, &usage);
	return usage.ru_utime.tv_sec + usage.ru_stime.tv_sec
	       + (usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1e6;
}

QString cpuName()
{
	QFile info("/proc/cpuinfo");
	const QList<QByteArray> lines = info.open(QIODevice::ReadOnly) ? info.readAll().split('\n') : QList<QByteArray>();

	for (const QByteArray &key : {QByteArray("model name"), QByteArray("Model")}) { // x86, the Raspberry Pi
		for (const QByteArray &line : lines) {
			if (line.startsWith(key)) { return QString::fromUtf8(line.mid(line.indexOf(':') + 1)).trimmed(); }
		}
	}

	return QStringLiteral("bilinmiyor");
}

namespace
{
double median(std::vector<double> v)
{
	if (v.empty()) { return 0; }

	std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
	return v[v.size() / 2];
}

double maxOf(const std::vector<double> &v)
{
	return v.empty() ? 0 : *std::max_element(v.begin(), v.end());
}
}

Metrics::Metrics(QObject *parent) : QObject(parent)
{
	_tickTimer.setTimerType(Qt::PreciseTimer);
	_tickTimer.setObjectName(QStringLiteral("metrics_tick"));
	_liveTimer.setObjectName(QStringLiteral("metrics_live"));
	connect(&_tickTimer, &QTimer::timeout, this, &Metrics::tick);
	connect(&_liveTimer, &QTimer::timeout, this, &Metrics::updateLive);
}

void Metrics::attach(QQuickWindow *window)
{
	_window = window;
	connect(window, &QQuickWindow::beforeSynchronizing, this, &Metrics::syncStarted, Qt::DirectConnection);
	connect(window, &QQuickWindow::frameSwapped, this, &Metrics::frameDone, Qt::DirectConnection);
	_lastTick = _liveStartMs = nowMs();
	_liveStartCpu = cpuSeconds();
	_tickTimer.start(5);
	_liveTimer.start(500);
}

void Metrics::syncStarted()
{
	_syncStart = nowMs();
}

void Metrics::frameUploaded(double arrivalMs)
{
	_pendingCamera = arrivalMs; // render thread only, like kareBitti()
}

void Metrics::frameDone()
{
	const double t = nowMs();
	{
		QMutexLocker lock(&_lock);

		for (Series *d : {&_recent, &_partData}) {
			if (d == &_partData && !_partOpen) { continue; }

			if (_lastFrame > 0 && !(d == &_partData && _partFirstFrame)) { d->frameGaps.push_back(t - _lastFrame); }

			if (_syncStart > 0) { d->work.push_back(t - _syncStart); }

			if (_pendingCamera > 0) { d->camera.push_back(t - _pendingCamera); }
		}

		_partFirstFrame = false;
	}
	_lastFrame = t;
	_syncStart = 0;
	_pendingCamera = 0;

	if (_continuous && _window) { QMetaObject::invokeMethod(_window, "update", Qt::QueuedConnection); }
}

void Metrics::tick()
{
	const double t = nowMs();
	const double late = std::max(0.0, t - _lastTick - 5.0);
	_lastTick = t;

	// what ran since the previous tick (window thread only, like begin() and finish())
	if (_partOpen && late >= LATE_MS && _lateTicks.size() < 5000) {
		_lateTicks.push_back({t - _partStartMs, late, _sinceEventsMs, _sinceLongestMs, _sinceEvents, _sinceLongest});
	}

	_sinceEventsMs = 0;
	_sinceLongestMs = 0;
	_sinceEvents = 0;
	_sinceLongest.clear();
	QMutexLocker lock(&_lock);
	_recent.latency.push_back(late);

	if (_partOpen) { _partData.latency.push_back(late); }
}

QString Metrics::describe(QObject *receiver, int eventType)
{
	const char *kind = QMetaEnum::fromType<QEvent::Type>().valueToKey(eventType);
	QString what = QString::fromLatin1(receiver->metaObject()->className());

	if (!receiver->objectName().isEmpty()) { what += ' ' + receiver->objectName(); }

	// a timer: its interval; a QML Timer also the QML object it is declared in
	if (const auto *timer = qobject_cast<const QTimer *>(receiver)) {
		what += QStringLiteral(" (%1 ms)").arg(timer->interval());
	} else if (what.startsWith(QLatin1String("QQmlTimer"))) {
		what += QStringLiteral(" (%1 ms)").arg(receiver->property("interval").toInt());
	}

	if (receiver->parent() && receiver->objectName().isEmpty()) {
		what += QStringLiteral(" in ") + QString::fromLatin1(receiver->parent()->metaObject()->className());
	}

	return what + QStringLiteral(" · ") + (kind ? QString::fromLatin1(kind) : QString::number(eventType));
}

void Metrics::eventDelivered(QObject *receiver, bool alive, int eventType, double startMs, double ms)
{
	_sinceEventsMs += ms;
	_sinceEvents++;
	const bool longest = ms > _sinceLongestMs;
	const bool slow = _partOpen && ms >= SLOW_MS && _slowEvents.size() < 20000;

	if (!longest && !slow) { return; }

	// named only when it is worth it: the short ones are "kısa işler"
	QString what;

	if (ms >= 1.0) {
		what = alive ? describe(receiver, eventType)
		       : QStringLiteral("(kendini silen nesne) · ") + QString::number(eventType);
	}

	if (longest) {
		_sinceLongestMs = ms;
		_sinceLongest = what;
	}

	if (slow) { _slowEvents.push_back({startMs - _partStartMs, ms, what}); }
}

void Metrics::updateLive()
{
	Series d;
	{
		QMutexLocker lock(&_lock);
		std::swap(d, _recent);
	}
	const double t = nowMs(), cpu = cpuSeconds();
	const double duration = (t - _liveStartMs) / 1000.0;
	_live.frameRate = duration > 0 ? d.frameGaps.size() / duration : 0;
	_live.gapMedian = median(d.frameGaps);
	_live.gapWorst = maxOf(d.frameGaps);
	_live.workMedian = median(d.work);
	_live.latencyWorst = maxOf(d.latency);
	_live.cameraMedian = median(d.camera);
	_live.cpu = duration > 0 ? 100 * (cpu - _liveStartCpu) / duration : 0;
	_liveStartMs = t;
	_liveStartCpu = cpu;
	emit liveChanged();
}

QJsonObject Metrics::summary(std::vector<double> v)
{
	QJsonObject o;
	o["n"] = int(v.size());

	if (v.empty()) { return o; }

	std::sort(v.begin(), v.end());
	auto percentile = [&v](double p) { return v[std::min(v.size() - 1, size_t(p * (v.size() - 1) + 0.5))]; };
	o["ortanca"] = percentile(0.5);
	o["yuzde95"] = percentile(0.95);
	o["yuzde99"] = percentile(0.99);
	o["en_kotu"] = v.back();
	return o;
}

void Metrics::begin(const QString &name)
{
	QMutexLocker lock(&_lock);
	_partData = Series();
	_partOpen = true;
	_partFirstFrame = true;
	_partStartMs = nowMs();
	_partStartCpu = cpuSeconds();
	_partName = name;
	_lateTicks.clear();
	_slowEvents.clear();
	lock.unlock();
	emit sectionChanged();
}

void Metrics::finish()
{
	Series d;
	{
		QMutexLocker lock(&_lock);

		if (!_partOpen) { return; }

		_partOpen = false;
		std::swap(d, _partData);
	}
	const double duration = (nowMs() - _partStartMs) / 1000.0;
	QJsonObject o;
	o["sure_sn"] = duration;
	o["kare_sayisi"] = int(d.frameGaps.size());
	o["kare_hizi_sn"] = duration > 0 ? d.frameGaps.size() / duration : 0;
	o["kare_araligi_ms"] = summary(d.frameGaps);
	o["kare_isi_ms"] = summary(d.work);
	o["pencere_gecikmesi_ms"] = summary(d.latency);
	o["kamera_bekleme_ms"] = summary(d.camera);
	o["kamera_karesi_sn"] = duration > 0 ? d.camera.size() / duration : 0;
	o["islemci_yuzde"] = duration > 0 ? 100 * (cpuSeconds() - _partStartCpu) / duration : 0;
	int over16 = 0, over33 = 0;

	for (double a : d.frameGaps) {
		over16 += a > 16.7 ? 1 : 0;
		over33 += a > 33.4 ? 1 : 0;
	}

	o["aralik_16ms_ustu"] = over16; // frames later than one 60 Hz refresh
	o["aralik_33ms_ustu"] = over33; // later than two refreshes: a visible hitch

	// the ticks 8 ms late or more, the latest first, with what ran before them (spec 14a)
	std::vector<Late> lates;
	std::swap(lates, _lateTicks);
	std::sort(lates.begin(), lates.end(), [](const Late &a, const Late &b) { return a.lateMs > b.lateMs; });
	QJsonArray lateList;

	for (size_t i = 0; i < lates.size() && i < 25; i++) {
		const Late &l = lates[i];
		lateList.append(QJsonObject{{"t_sn", l.atMs / 1000}, {"gecikme_ms", l.lateMs}, {"olaylar_ms", l.eventsMs},
					    {"olay_sayisi", l.events}, {"en_uzun_ms", l.longestMs},
					    {"en_uzun", l.longest.isEmpty() ? QStringLiteral("kısa işler (< 1 ms)") : l.longest}});
	}

	o["gec_kalan_adim_sayisi"] = int(lates.size());
	o["gec_kalan_adimlar"] = lateList;
	// the events of 4 ms or more, by what they were: how many, their total and the worst
	std::vector<Slow> slows;
	std::swap(slows, _slowEvents);
	QHash<QString, QJsonObject> byName;

	for (const Slow &s : slows) {
		QJsonObject &x = byName[s.what];
		x["is"] = s.what;
		x["sayi"] = x.value("sayi").toInt() + 1;
		x["toplam_ms"] = x.value("toplam_ms").toDouble() + s.ms;

		if (s.ms > x.value("en_kotu_ms").toDouble()) {
			x["en_kotu_ms"] = s.ms;
			x["en_kotu_t_sn"] = s.atMs / 1000;
		}
	}

	QList<QJsonObject> slowList = byName.values();
	std::sort(slowList.begin(), slowList.end(),
		  [](const QJsonObject &a, const QJsonObject &b) { return a.value("en_kotu_ms").toDouble() > b.value("en_kotu_ms").toDouble(); });
	QJsonArray slowArray;

	for (int i = 0; i < slowList.size() && i < 20; i++) { slowArray.append(slowList[i]); }

	o["uzun_isler_4ms"] = slowArray;
	_results[_partName] = o;
	_partName.clear();
	emit sectionChanged();
}

bool Metrics::save(const QString &file, const QVariantMap &extra)
{
	QJsonObject all;
	all["bolumler"] = _results;
	all["zaman"] = QDateTime::currentDateTime().toString(Qt::ISODate);
	all["islemci"] = cpuName(); // which computer was measured; never its name
	QFile status("/proc/self/statm");

	if (status.open(QIODevice::ReadOnly)) { all["bellek_mb"] = status.readAll().split(' ').value(1).toDouble() * 4096 / 1e6; }

	for (auto i = extra.begin(); i != extra.end(); ++i) { all[i.key()] = QJsonValue::fromVariant(i.value()); }

	QFile f(file);

	if (!f.open(QIODevice::WriteOnly)) { return false; }

	f.write(QJsonDocument(all).toJson());
	return true;
}

TimedApplication::TimedApplication(int &argc, char **argv) : QGuiApplication(argc, argv), _windowThread(QThread::currentThread())
{
}

bool TimedApplication::notify(QObject *receiver, QEvent *event)
{
	// the thread first: _depth and metrics are the window thread's own (r4 D7: other threads must not read them)
	if (QThread::currentThread() != _windowThread || !metrics || _depth > 0) { return QGuiApplication::notify(receiver, event); }

	const int type = event->type();
	const QPointer<QObject> alive(receiver); // a single-shot timer deletes itself in its own event
	_depth++;
	const double start = nowMs();
	const bool done = QGuiApplication::notify(receiver, event);
	const double ms = nowMs() - start;
	_depth--;
	metrics->eventDelivered(alive.data(), !alive.isNull(), type, start, ms);
	return done;
}
