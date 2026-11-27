#include "metrics.h"

#include "camera_source.h" // nowMs

#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QSysInfo>

#include <sys/resource.h>

#include <algorithm>

double cpuSeconds()
{
	rusage usage;
	getrusage(RUSAGE_SELF, &usage);
	return usage.ru_utime.tv_sec + usage.ru_stime.tv_sec
	       + (usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1e6;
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
	QMutexLocker lock(&_lock);
	_recent.latency.push_back(late);

	if (_partOpen) { _partData.latency.push_back(late); }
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
	_results[_partName] = o;
	_partName.clear();
	emit sectionChanged();
}

bool Metrics::save(const QString &file, const QVariantMap &extra)
{
	QJsonObject all;
	all["bolumler"] = _results;
	all["zaman"] = QDateTime::currentDateTime().toString(Qt::ISODate);
	all["makine"] = QSysInfo::machineHostName();
	QFile status("/proc/self/statm");

	if (status.open(QIODevice::ReadOnly)) { all["bellek_mb"] = status.readAll().split(' ').value(1).toDouble() * 4096 / 1e6; }

	for (auto i = extra.begin(); i != extra.end(); ++i) { all[i.key()] = QJsonValue::fromVariant(i.value()); }

	QFile f(file);

	if (!f.open(QIODevice::WriteOnly)) { return false; }

	f.write(QJsonDocument(all).toJson());
	return true;
}
