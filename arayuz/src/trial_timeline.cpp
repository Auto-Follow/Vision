#include "trial_timeline.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <mutex>

namespace
{
constexpr double LOSS_SHARE = 0.5;   // ground truth's "hedef var" rule (sim_yon_paylas, m06)
constexpr double LOSS_MIN_S = 0.3;   // ozet's shortest loss (esikler.kayip_en_kisa_s)
constexpr double ROW_GAP_S = 0.1;    // [s] the nearest ground truth row farther than this is no row of that moment

QStringList lines(const QString &path, bool *ok)
{
	QFile f(path);
	*ok = f.open(QIODevice::ReadOnly);
	return *ok ? QString::fromUtf8(f.readAll()).split('\n', Qt::SkipEmptyParts) : QStringList();
}

// "rota: <route>, bölüm <name> ..." -> the section's name; empty: another event. By hand: a worker left behind may read at
// the program's end, where a static pattern and Qt's own memory for matching are destroyed.
QString sectionOf(const QString &event)
{
	const QString head = QStringLiteral("rota: "), section = QStringLiteral(", bölüm ");
	const int comma = event.indexOf(',');

	if (!event.startsWith(head) || comma <= head.size() || event.mid(comma, section.size()) != section) { return QString(); }

	const int start = comma + section.size();
	int end = start;

	while (end < event.size() && !event[end].isSpace()) { end++; }

	return event.mid(start, end - start);
}

double cell(const QStringList &row, int i, double otherwise = NAN)
{
	if (i < 0 || i >= row.size() || row[i].isEmpty()) { return otherwise; }

	bool ok = false;
	const double x = row[i].toDouble(&ok);
	return ok ? x : otherwise;
}

// the route's sections in the order the route walks them (m06 takip_testi); others after them, alphabetically
const QStringList SECTION_ORDER = {"yerinde", "duz", "dur_kalk", "donus", "slalom", "daire", "geri"};
}

// One reading. Its reader reaches the object only under mutex and only while not cut; the object cuts it under the
// same mutex (a newer reading, the destructor), so after that nothing of it arrives.
struct TrialTimeline::Job {
	explicit Job(const QString &f) : folder(f) {}

	const QString folder;
	std::mutex mutex;
	std::condition_variable ended;     // done
	bool cut{false};                   // under mutex
	bool done{false};                  // under mutex: nothing left to do, its thread is returning
};

TrialTimeline::TrialTimeline(QObject *parent) : QObject(parent)
{
}

TrialTimeline::~TrialTimeline()
{
	cut(&_job);
	cut(&_compareJob);
	cut(&_logJob);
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
							       "okuyan iş parçacığı programın sonuna bırakıldı").arg(DRAIN_MS).arg(job->folder);
			worker.second.detach();
		}
	}
}

void TrialTimeline::start(std::shared_ptr<Job> *slot, const QString &folder, std::function<std::function<void()>()> read)
{
	const std::shared_ptr<Job> job = std::make_shared<Job>(folder);
	*slot = job;
	_workers.emplace_back(job, std::thread([this, job, read] {
		const std::function<void()> result = read();
		{
			std::lock_guard<std::mutex> lock(job->mutex);

			// not cut: the object is alive (its destructor cuts first)
			if (!job->cut) { QMetaObject::invokeMethod(this, result, Qt::QueuedConnection); }

			job->done = true;
		}
		job->ended.notify_all();
	}));
}

void TrialTimeline::cut(std::shared_ptr<Job> *slot)
{
	if (*slot) {
		std::lock_guard<std::mutex> lock((*slot)->mutex);
		(*slot)->cut = true;
	}

	slot->reset();
	reap();
}

void TrialTimeline::reap()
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

void TrialTimeline::load(const QString &folder)
{
	if (folder == _folder && (_ready || _job)) { return; }

	cut(&_job);
	cut(&_logJob);
	const int generation = ++_generation;
	_folder = folder;
	_ready = false;
	_logReady = false;
	_log = FlightLog();
	emit telemetryLoaded();

	if (folder.isEmpty()) {
		apply(Data());
		return;
	}

	start(&_job, folder, [this, folder, generation] {
		const Data d = read(folder);
		return std::function<void()>([this, d, generation] { // the window thread
			if (generation == _generation) { apply(d); }
		});
	});
	start(&_logJob, folder, [this, folder, generation] {
		const FlightLog log = FlightLog::read(FlightLog::filesIn(folder));
		return std::function<void()>([this, log, generation] {
			if (generation != _generation) { return; }

			_log = log;
			_logReady = true;
			emit telemetryLoaded();
		});
	});
}

void TrialTimeline::apply(const Data &d)
{
	_problem = d.problem;
	_tStart = d.tStart;
	_tEnd = d.tEnd;
	_sections = d.sections;
	_losses = d.losses;
	_modes = d.modes;
	_ulogStarts = d.ulogStarts;
	_frameTimes = d.frameTimes;
	_t = d.t;
	_visible = d.visible;
	_speed = d.speed;
	_tilt = d.tilt;
	_range = d.range;
	_rowSection = d.rowSection;
	_scene = d.scene;
	_ready = !d.folder.isEmpty();
	emit loaded();
	emit compareLoaded();   // the marks belong to one trial: shown or not again
}

int TrialTimeline::ulogIndexAt(double t, int files) const
{
	return ulogIndexAt(_ulogStarts, t, files);
}

int TrialTimeline::ulogIndexAt(const QVector<double> &starts, double t, int files)
{
	if (files <= 1) { return files == 1 ? 0 : -1; }

	// file k starts at starts[k - offset]; with one line fewer than files the first file needs no line
	const int offset = starts.size() == files ? 0 : starts.size() == files - 1 ? 1 : -1;

	if (offset < 0) { return -1; }

	int index = 0;

	for (int k = offset; k < files; k++) {
		if (t >= starts[k - offset]) { index = k; }
	}

	return index;
}

bool TrialTimeline::compareIsFor(const QString &folder) const
{
	const QString trial = _compare.value("trial").toString();
	return !trial.isEmpty() && !folder.isEmpty() && QFileInfo(QDir::cleanPath(folder)).fileName() == trial;
}

TrialTimeline::Data TrialTimeline::read(const QString &folder)
{
	Data d;
	d.folder = folder;
	QStringList problems;
	bool ok = false;

	// the video frames' sim times
	const QStringList frames = lines(folder + "/kamera_kareler.csv", &ok);

	if (!ok) { problems << QStringLiteral("kamera_kareler.csv yok"); }

	if (!frames.isEmpty()) {
		const QStringList head = frames[0].split(',');
		const int iFrame = head.indexOf("kare_no"), iT = head.indexOf("t_sim");

		for (int k = 1; k < frames.size(); k++) {
			const QStringList row = frames[k].split(',');
			const int n = int(cell(row, iFrame, -1));
			const double t = cell(row, iT);

			if (n < 0 || std::isnan(t)) { continue; }

			if (n >= d.frameTimes.size()) { d.frameTimes.resize(n + 1); }

			d.frameTimes[n] = t;
		}
	}

	// ground truth
	const QStringList truth = lines(folder + "/gercek_degerler.csv", &ok);

	if (!ok) { problems << QStringLiteral("gercek_degerler.csv yok"); }

	if (!truth.isEmpty()) {
		const QStringList head = truth[0].split(',');
		const int iT = head.indexOf("t"), iVis = head.indexOf("visible"), iSec = head.indexOf("section");
		const int iSpeed = head.indexOf("drone_speed"), iRoll = head.indexOf("drone_roll"), iPitch = head.indexOf("drone_pitch");
		const int iRange = head.indexOf("range");
		const int iPx = head.indexOf("person_x"), iPy = head.indexOf("person_y"), iPs = head.indexOf("person_speed");
		const int iPh = head.indexOf("person_height"), iDx = head.indexOf("drone_x"), iDy = head.indexOf("drone_y");
		const int iDz = head.indexOf("drone_z"), iYaw = head.indexOf("drone_yaw");
		const int iU0 = head.indexOf("box_u_min"), iV0 = head.indexOf("box_v_min"), iU1 = head.indexOf("box_u_max");
		const int iV1 = head.indexOf("box_v_max"), iRoute = head.indexOf("route"), iProgress = head.indexOf("progress");
		auto text = [](const QStringList &row, int i) { return i >= 0 && i < row.size() ? row[i].trimmed() : QString(); };

		for (int k = 1; k < truth.size(); k++) {
			const QStringList row = truth[k].split(',');
			const double t = cell(row, iT);

			if (std::isnan(t)) { continue; }

			d.t << t;
			d.visible << cell(row, iVis);
			d.speed << cell(row, iSpeed);
			const double roll = cell(row, iRoll), pitch = cell(row, iPitch);
			d.tilt << (std::isnan(roll) || std::isnan(pitch) ? NAN : std::acos(std::cos(roll) * std::cos(pitch)) * 180.0 / M_PI);
			d.range << cell(row, iRange);
			d.rowSection << text(row, iSec);
			SceneRow r;
			r.t = t;
			r.personX = cell(row, iPx);
			r.personY = cell(row, iPy);
			r.personSpeed = cell(row, iPs);
			r.personHeight = cell(row, iPh);
			r.droneX = cell(row, iDx);
			r.droneY = cell(row, iDy);
			r.droneZ = cell(row, iDz);
			r.droneRoll = roll;
			r.dronePitch = pitch;
			r.droneYaw = cell(row, iYaw);
			r.droneSpeed = d.speed.last();
			r.boxUMin = cell(row, iU0);
			r.boxVMin = cell(row, iV0);
			r.boxUMax = cell(row, iU1);
			r.boxVMax = cell(row, iV1);
			r.visible = d.visible.last();
			r.route = text(row, iRoute);
			r.section = d.rowSection.last();
			r.progress = text(row, iProgress);
			d.scene << r;
		}
	}

	d.tStart = !d.frameTimes.isEmpty() ? d.frameTimes.first() : !d.t.isEmpty() ? d.t.first() : 0;
	d.tEnd = !d.frameTimes.isEmpty() ? d.frameTimes.last() : !d.t.isEmpty() ? d.t.last() : 0;

	// losses: below half in view for at least 0.3 s
	double lossStart = -1;

	for (int k = 0; k <= d.t.size(); k++) {
		const bool lost = k < d.t.size() && !std::isnan(d.visible[k]) && d.visible[k] < LOSS_SHARE;

		if (lost && lossStart < 0) { lossStart = d.t[k]; }

		if (!lost && lossStart >= 0) {
			const double end = k < d.t.size() ? d.t[k] : d.t.last();

			if (end - lossStart >= LOSS_MIN_S - 1e-6) { d.losses << QVariantMap{{"t0", lossStart}, {"t1", end}}; }

			lossStart = -1;
		}
	}

	// sections and modes from olaylar.txt (tab separated: t_sim, kaynak, olay, not)
	const QStringList events = lines(folder + "/olaylar.txt", &ok);

	if (!ok) { problems << QStringLiteral("olaylar.txt yok"); }

	QVariantMap open;

	auto closeSection = [&](double t) {
		if (!open.isEmpty()) {
			open["t1"] = t;
			d.sections << open;
			open.clear();
		}
	};

	for (const QString &line : events) {
		if (line.startsWith('#')) { continue; }

		const QStringList f = line.split('\t');
		bool numeric = false;
		const double t = f.value(0).toDouble(&numeric);

		if (!numeric || f.size() < 3) { continue; }

		const QString what = f[2].trimmed();
		const QString section = sectionOf(what);

		if (!section.isEmpty()) {
			closeSection(t);
			open = QVariantMap{{"name", section}, {"t0", t}};
		} else if (what.startsWith("rota: bitti")) {
			closeSection(t);
		} else if (what.startsWith("mod: ")) {
			d.modes << QVariantMap{{"t", t}, {"name", what.mid(5).trimmed()}};
		} else if (what.startsWith(QStringLiteral("PX4 kaydedicisi yeniden başlatıldı"))) {
			d.ulogStarts << t;
		}
	}

	closeSection(d.tEnd);

	// no section lines: the ground truth's section column
	if (d.sections.isEmpty()) {
		for (int k = 0; k < d.rowSection.size(); k++) {
			const QString s = d.rowSection[k];

			if (!open.isEmpty() && open.value("name").toString() != s) { closeSection(d.t[k]); }

			if (open.isEmpty() && !s.isEmpty()) { open = QVariantMap{{"name", s}, {"t0", d.t[k]}}; }
		}

		closeSection(d.t.isEmpty() ? 0 : d.t.last());
	}

	d.problem = problems.join(" · ");
	return d;
}

int TrialTimeline::rowAt(double t) const
{
	if (_t.isEmpty()) { return -1; }

	const auto it = std::lower_bound(_t.begin(), _t.end(), t);
	int k = int(it - _t.begin());

	if (k >= _t.size()) {
		k = _t.size() - 1;
	} else if (k > 0 && t - _t[k - 1] < _t[k] - t) {
		k--;
	}

	// a row farther than this is another moment (a file cut short, a gap): "not in the recording", not that row
	// frozen. gercek_degerler.csv has a row every 20 ms
	if (std::abs(_t[k] - t) > ROW_GAP_S) { return -1; }

	return k;
}

QVariantMap TrialTimeline::valuesAt(double t) const
{
	if (!_ready) { return {}; }

	QVariantMap v;
	QString mode;

	for (const QVariant &m : _modes) {
		if (m.toMap().value("t").toDouble() <= t) { mode = m.toMap().value("name").toString(); }
	}

	v["mode"] = mode;
	QString section;

	for (const QVariant &s : _sections) {
		const QVariantMap x = s.toMap();

		if (x.value("t0").toDouble() <= t && t < x.value("t1").toDouble()) { section = x.value("name").toString(); }
	}

	v["section"] = section;
	const int k = rowAt(t);

	if (k >= 0) {
		auto put = [&](const char *key, double x) { v[key] = std::isnan(x) ? QVariant() : QVariant(x); };
		put("speed", _speed[k]);
		put("tiltDeg", _tilt[k]);
		put("range", _range[k]);
		put("visible", _visible[k]);
		v["rowT"] = _t[k];
	}

	return v;
}

bool TrialTimeline::sceneAt(double t, SceneRow *row) const
{
	const int k = _ready ? rowAt(t) : -1;

	if (k < 0 || k >= _scene.size()) { return false; }

	*row = _scene[k];
	return true;
}

int TrialTimeline::frameAt(double t) const
{
	if (_frameTimes.isEmpty()) { return -1; }

	const auto it = std::lower_bound(_frameTimes.begin(), _frameTimes.end(), t);
	int k = int(it - _frameTimes.begin());

	if (k >= _frameTimes.size()) { return _frameTimes.size() - 1; }

	if (k > 0 && t - _frameTimes[k - 1] < _frameTimes[k] - t) { k--; }

	return k;
}

double TrialTimeline::timeOf(int frame) const
{
	return frame >= 0 && frame < _frameTimes.size() ? _frameTimes[frame] : -1;
}

int TrialTimeline::markNear(int frame, int direction) const
{
	int best = -1;

	for (const QVariant &m : marks()) {
		const int f = m.toMap().value("frame").toInt();

		if (direction > 0 && f > frame && (best < 0 || f < best)) { best = f; }

		if (direction < 0 && f < frame && (best < 0 || f > best)) { best = f; }
	}

	return best;
}

void TrialTimeline::loadCompare(const QString &folder)
{
	if (folder == _compareFolder && !_compare.isEmpty()) { return; }

	cut(&_compareJob);
	const int generation = ++_compareGeneration;
	_compareFolder = folder;

	if (folder.isEmpty()) {
		_compare.clear();
		_marks.clear();
		emit compareLoaded();
		return;
	}

	start(&_compareJob, folder, [this, folder, generation] {
		QFile j(folder + "/metrikler.json"), c(folder + "/b_kacirdi_a_buldu.csv");
		const QVariantMap compare = j.open(QIODevice::ReadOnly) ? compareFrom(j.readAll())
					    : QVariantMap{{"problem", QStringLiteral("metrikler.json yok: %1").arg(folder)}};
		const QVariantList marks = c.open(QIODevice::ReadOnly) ? marksFrom(c.readAll()) : QVariantList();
		return std::function<void()>([this, compare, marks, generation] { // the window thread
			if (generation != _compareGeneration) { return; }

			_compare = compare;
			_marks = marks;
			emit compareLoaded();
		});
	});
}

QVariantMap TrialTimeline::compareFrom(const QByteArray &json)
{
	const QJsonDocument doc = QJsonDocument::fromJson(json);

	if (!doc.isObject()) { return {{"problem", QStringLiteral("metrikler.json okunamadı")}}; }

	const QVariantMap d = doc.object().toVariantMap();
	const QVariantMap a = d.value("a").toMap(), b = d.value("b").toMap();
	const QVariantMap ar = a.value("rota").toMap(), br = b.value("rota").toMap();
	QVariantMap out;
	// the trial the comparison ran on (karsilastir.py: str(d.klasor)): its folder name, and the path as written
	out["trialPath"] = d.value("deneme").toString();
	out["trial"] = QFileInfo(QDir::cleanPath(d.value("deneme").toString())).fileName();
	out["slot"] = d.value("yuva");
	out["a"] = a.value("secenek");
	out["b"] = b.value("secenek");
	out["frames"] = d.value("kareler");
	out["routeName"] = ar.value("ad");
	const QVariantMap summary = d.value("ozet").toMap();
	out["missedByB"] = summary.value("b_kacirdi_a_buldu", -1);
	out["missedByA"] = summary.value("a_kacirdi_b_buldu", -1);
	const QString why = a.value("yon_neden").toString().isEmpty() ? b.value("yon_neden").toString() : a.value("yon_neden").toString();
	out["why"] = why;
	// the table: value per option, its unit ("%" for a 0-1 share), the difference B - A; null stays null
	struct Row {
		const char *key, *label, *unit;
	};
	const QList<Row> rows = {{"recall", "Bulma oranı (recall)", "%"}, {"false_alarm", "Yanlış alarm (insan yokken kutu)", "%"},
		{"iou_median", "IoU (medyan)", ""}, {"err_median_deg", "Yön hatası (medyan)", "°"},
		{"err_p95_deg", "Yön hatası (%95 sınırı)", "°"}, {"visible_frames", "Görünen kare", ""}
	};
	QVariantList table;

	for (const Row &r : rows) {
		const QVariant va = ar.value(r.key), vb = br.value(r.key);
		QVariantMap row{{"key", r.key}, {"label", QString::fromUtf8(r.label)}, {"unit", r.unit}, {"a", va}, {"b", vb}};
		row["diff"] = va.isNull() || vb.isNull() || !va.isValid() || !vb.isValid() ? QVariant() : QVariant(vb.toDouble() - va.toDouble());
		table << row;
	}

	// the chain's own rows when it writes them: the model's time, and the decisions sent to PX4 and
	// how old they were when sent (karar_yasi_ms; the Gecikme / gürültü slot's comparison is about it)
	auto addRow = [&](const char *key, const QString &label, const char *unit, const QVariant &va, const QVariant &vb) {
		if (!va.isValid() && !vb.isValid()) { return; }

		table << QVariantMap{{"key", key}, {"label", label}, {"unit", unit}, {"a", va}, {"b", vb},
			{"diff", va.isNull() || vb.isNull() || !va.isValid() || !vb.isValid() ? QVariant() : QVariant(vb.toDouble() - va.toDouble())}};
	};
	addRow("model_ms", QStringLiteral("Süre (medyan)"), "ms", ar.value("model_ms").toMap().value("ortanca"),
	       br.value("model_ms").toMap().value("ortanca"));
	addRow("sent", QStringLiteral("Gönderilen karar"), "", ar.value("gonderilen_karar"), br.value("gonderilen_karar"));
	addRow("decision_age_ms", QStringLiteral("Karar gecikmesi (medyan)"), "ms", ar.value("karar_yasi_ms").toMap().value("ortanca"),
	       br.value("karar_yasi_ms").toMap().value("ortanca"));

	out["rows"] = table;
	// section by section: recall of each option (the route's scope)
	const QVariantMap sa = ar.value("kirilim").toMap().value("bolum").toMap(), sb = br.value("kirilim").toMap().value("bolum").toMap();
	QStringList names = sa.keys();

	for (const QString &n : sb.keys()) {
		if (!names.contains(n)) { names << n; }
	}

	std::sort(names.begin(), names.end(), [](const QString & x, const QString & y) {
		const int ix = SECTION_ORDER.indexOf(x), iy = SECTION_ORDER.indexOf(y);
		return ix >= 0 && iy >= 0 ? ix < iy : ix >= 0 ? true : iy >= 0 ? false : x < y;
	});
	QVariantList sections;

	for (const QString &n : names) {
		const QVariantMap x = sa.value(n).toMap(), y = sb.value(n).toMap();
		sections << QVariantMap{{"name", n}, {"a", x.value("algilama_orani")}, {"b", y.value("algilama_orani")},
			{"frames", x.value("gorunur_kare", y.value("gorunur_kare"))}};
	}

	out["sections"] = sections;
	return out;
}

QVariantList TrialTimeline::marksFrom(const QByteArray &csv)
{
	QVariantList out;
	const QStringList rows = QString::fromUtf8(csv).split('\n', Qt::SkipEmptyParts);

	if (rows.isEmpty()) { return out; }

	const QStringList head = rows[0].split(',');
	const int iFrame = head.indexOf("kare_no"), iT = head.indexOf("t"), iSec = head.indexOf("section");

	for (int k = 1; k < rows.size(); k++) {
		const QStringList row = rows[k].split(',');
		const double frame = cell(row, iFrame, -1);

		if (frame < 0) { continue; }

		out << QVariantMap{{"frame", int(frame)}, {"t", cell(row, iT, -1)}, {"section", row.value(iSec)}};
	}

	return out;
}
