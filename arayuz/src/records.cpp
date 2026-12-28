#include "records.h"
#include "pipeline.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <mutex>
#include <sys/stat.h>

namespace
{
// [ms] the waits for python3 are made of these: a reading cut off stops waiting within one
constexpr int SLICE_MS = 50;

// prints {"<file>": <card> | {"__error__": "<why>"}}; -I: nothing of the current folder is loaded (block_catalog.cpp)
const char *CARD_READER = R"(import json, sys
import yaml
out = {}
for path in sys.argv[1:]:
    try:
        with open(path, encoding="utf-8") as f:
            data = yaml.safe_load(f)
        out[path] = data if isinstance(data, dict) else {"__error__": "deneme kartı bir eşleme değil"}
    except Exception as e:
        out[path] = {"__error__": str(e).splitlines()[0] if str(e) else type(e).__name__}
print(json.dumps(out, ensure_ascii=False, default=str))
)";

QVariant at(const QVariantMap &map, const QString &path)
{
	QVariant v = map;

	for (const QString &key : path.split('.')) {
		if (v.type() != QVariant::Map) { return QVariant(); }

		v = v.toMap().value(key);
	}

	return v;
}

double number(const QVariant &v, double otherwise = -1)
{
	bool ok = false;
	const double x = v.toDouble(&ok);
	return ok && v.isValid() && !v.isNull() && v.type() != QVariant::String ? x : otherwise;
}

QString text(const QVariant &v)
{
	return v.isNull() || !v.isValid() ? QString() : v.toString();
}

// "2026-11-28_02-11-31_bi_deneme" -> date "2026-11-28", time "02:11:31", name "bi_deneme"
const QRegularExpression DIR_NAME(QStringLiteral("^(\\d{4}-\\d{2}-\\d{2})_(\\d{2})-(\\d{2})-(\\d{2})_(.+)$"));
}

// One reading. Its worker reaches the object only under mutex and only while not cut; the destructor cuts it under the
// same mutex, so after that nothing of it arrives.
struct Records::Reading {
	Reading(const QStringList &b, const QString &g, bool d) : bases(b), gazeboLogs(g), disk(d) {}

	bool cancelled()
	{
		std::lock_guard<std::mutex> lock(mutex);
		return cut;
	}

	const QStringList bases;           // today's records' folder first
	const QString gazeboLogs;
	const bool disk;
	std::mutex mutex;
	std::condition_variable ended;     // done
	bool cut{false};                   // under mutex
	bool done{false};                  // under mutex: nothing left to do, its thread is returning
};

Records::Records(const QString &base, const QString &gazeboLogs, double limitBytes, QObject *parent, const QString &oldBase)
	: QObject(parent), _base(base), _root(base + "/denemeler"), _comparisonsRoot(base + "/karsilastirmalar"),
	  _gazeboLogs(gazeboLogs), _oldBase(oldBase), _limit(limitBytes)
{
	// the folder may not exist yet: watch the records' folder too, and add the trials' folder when it appears
	_settle.setSingleShot(true);
	_settle.setInterval(500);
	connect(&_settle, &QTimer::timeout, this, &Records::refresh);
	connect(&_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { _settle.start(); });
	_diskTimer.setInterval(DISK_EVERY_MS);
	connect(&_diskTimer, &QTimer::timeout, this, &Records::measureDisk);
	_diskTimer.start();
	_jobTimer.setInterval(500);
	connect(&_jobTimer, &QTimer::timeout, this, &Records::checkJobs);
	refresh();
	measureDisk();
}

Records::~Records()
{
	std::unique_lock<std::mutex> lock(_reading->mutex); // there is one: the constructor starts the first
	_reading->cut = true;
	const bool done = _reading->ended.wait_for(lock, std::chrono::milliseconds(DRAIN_MS), [this] { return _reading->done; });
	lock.unlock();

	if (done) {
		_worker.join(); // it has only to return
	} else {
		qWarning().noquote() << QStringLiteral("Kayıtlar: kapanırken %1 ms beklendi, %2 hâlâ cevap vermiyor; "
						       "okuyan iş parçacığı programın sonuna bırakıldı").arg(DRAIN_MS).arg(_base);
		_worker.detach();
	}
}

void Records::refresh()
{
	startWorker(false);
}

void Records::measureDisk()
{
	startWorker(true);
}

QStringList Records::bases() const
{
	const QString old = _oldBase.isEmpty() ? QString() : QFileInfo(_oldBase).canonicalFilePath(); // "" = not there
	return old.isEmpty() || old == QFileInfo(_base).canonicalFilePath() ? QStringList{_base} : QStringList{_base, _oldBase};
}

void Records::startWorker(bool disk)
{
	if (_loading) { // one reading at a time; the next one starts when it ends
		_again = true;
		_againDisk = _againDisk || disk;
		return;
	}

	if (_worker.joinable()) { _worker.join(); } // it has ended (_loading is false)

	_loading = true;
	emit loadingChanged();
	_reading = std::make_shared<Reading>(bases(), _gazeboLogs, disk);
	_worker = std::thread([this, reading = _reading] {
		const Result r = work(*reading);
		{
			std::lock_guard<std::mutex> lock(reading->mutex);

			// not cut: the object is alive (its destructor cuts first)
			if (!reading->cut) { QMetaObject::invokeMethod(this, [this, r] { apply(r); }, Qt::QueuedConnection); }

			reading->done = true;
		}
		reading->ended.notify_all();
	});
}

Records::Result Records::work(Reading &reading)
{
	const auto stop = [&reading] { return reading.cancelled(); };
	Result r;
	QFileInfoList dirs;

	for (const QString &base : reading.bases) {
		const QFileInfo active(base + "/denemeler/aktif");

		if (r.active.isEmpty() && active.isSymLink() && active.exists()) { r.active = QFileInfo(active.symLinkTarget()).absoluteFilePath(); }

		dirs << QDir(base + "/denemeler").entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name | QDir::Reversed);
	}

	// the newest first, wherever it is (the names start with the date)
	std::stable_sort(dirs.begin(), dirs.end(), [](const QFileInfo & a, const QFileInfo & b) { return a.fileName() > b.fileName(); });
	QStringList cardPaths;

	for (const QFileInfo &d : dirs) {
		if (QFile::exists(d.absoluteFilePath() + "/deneme.yaml")) { cardPaths << d.absoluteFilePath() + "/deneme.yaml"; }
	}

	const QVariantMap cards = cardPaths.isEmpty() ? QVariantMap() : readCards(cardPaths, &r.problem, stop);

	for (const QFileInfo &d : dirs) {
		if (stop()) { return r; }

		const QString folder = d.absoluteFilePath();
		const QString cardPath = folder + "/deneme.yaml";
		QVariantMap card;
		QString cardError;

		if (!QFile::exists(cardPath)) {
			cardError = QStringLiteral("deneme.yaml yok");
		} else if (!cards.contains(cardPath)) {
			cardError = r.problem.isEmpty() ? QStringLiteral("deneme.yaml okunamadı") : r.problem;
		} else {
			card = cards.value(cardPath).toMap();

			if (card.contains("__error__")) {
				cardError = QStringLiteral("deneme.yaml bozuk: ") + card.value("__error__").toString();
				card.clear();
			}
		}

		QFile summary(folder + "/ozet.json");
		QByteArray summaryJson;

		if (summary.size() < 8 * 1024 * 1024 && summary.open(QIODevice::ReadOnly)) { summaryJson = summary.readAll(); }

		const QStringList files = QDir(folder).entryList(QDir::Files);
		double size = 0;

		for (const QString &f : files) { size += QFileInfo(folder + "/" + f).size(); }

		// a file may have answered only now, as the program ends: trialRow's DIR_NAME is destroyed then
		if (stop()) { return r; }

		QVariantMap row = trialRow(folder, card, cardError, summaryJson, files, size);
		row["active"] = folder == r.active;
		r.trials << row;
	}

	QFileInfoList outs;

	for (const QString &base : reading.bases) {
		outs << QDir(base + "/karsilastirmalar").entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
	}

	for (const QFileInfo &d : outs) {
		const QString p = d.absoluteFilePath();
		r.comparisons << QVariantMap{{"dir", d.fileName()}, {"path", p}, {"pdf", QFile::exists(p + "/rapor.pdf")},
			{"html", QFile::exists(p + "/rapor.html")}, {"video", QFile::exists(p + "/yan_yana.mp4")},
			{"plot", QFile::exists(p + "/plotjuggler_karsilastir.xml")}};
	}

	if (reading.disk) {
		QSet<QString> seen;
		r.disk = true;
		r.trialBytes = 0;

		for (const QString &base : reading.bases) { r.trialBytes += folderBytes(base + "/denemeler", &seen); }

		r.gazeboBytes = folderBytes(reading.gazeboLogs, &seen);
	}

	return r;
}

void Records::apply(const Result &r)
{
	_trials = r.trials;
	_comparisons = r.comparisons;
	_activeFolder = r.active;
	_problem = r.problem;
	_loadedOnce = true;

	// watch what exists now (the folders appear with the first recording)
	for (const QString &base : bases()) {
		for (const QString &d : {base, base + "/denemeler", base + "/karsilastirmalar"}) {
			if (QFileInfo(d).isDir() && !_watcher.directories().contains(d)) { _watcher.addPath(d); }
		}
	}

	if (r.disk) {
		const bool before = diskWarning();
		_trialBytes = r.trialBytes;
		_gazeboBytes = r.gazeboBytes;
		emit diskChanged();

		if (diskWarning() && !before && !_warned) {
			_warned = true;
			emit diskWarningStarted();
		}
	}

	emit changed();
	_loading = false;
	emit loadingChanged();

	if (_again) {
		const bool disk = _againDisk;
		_again = _againDisk = false;
		startWorker(disk);
	}
}

QVariantMap Records::trial(const QString &folder) const
{
	for (const QVariant &t : _trials) {
		if (t.toMap().value("folder").toString() == folder) { return t.toMap(); }
	}

	// the chain gives the trial's folder resolved (through a link to another disk): the same trial by its folder
	// name (<date>_<time>_<name>, unique in denemeler/)
	const QString dir = QFileInfo(QDir::cleanPath(folder)).fileName();

	for (const QVariant &t : _trials) {
		if (!dir.isEmpty() && t.toMap().value("dir").toString() == dir) { return t.toMap(); }
	}

	return {};
}

// m06's karsilastir.py output_name (Adım 53g): the trial folders' names joined with "__"; over 200 bytes the first
// 19 characters of each and the first 10 hex digits of the whole name's sha1
QString Records::comparisonDirName(const QStringList &dirs)
{
	const QString name = dirs.join("__");

	if (name.toUtf8().size() <= 200) { return name; }

	QStringList cut;

	for (const QString &d : dirs) { cut << d.left(19); }

	return cut.join("__") + "_" + QString::fromLatin1(QCryptographicHash::hash(name.toUtf8(), QCryptographicHash::Sha1).toHex().left(10));
}

QVariantMap Records::comparisonOf(const QStringList &folders) const
{
	// only by the trial folders: trial NAMES are not unique (sim_kayit's default "deneme"), and the old
	// <name1>__<name2> folders would open another pair's report
	QStringList dirs;

	for (const QString &f : folders) { dirs << QFileInfo(QDir::cleanPath(f)).fileName(); }

	QStringList back = dirs;
	std::reverse(back.begin(), back.end());

	for (const QString &wanted : {comparisonDirName(dirs), comparisonDirName(back)}) {
		for (const QVariant &c : _comparisons) {
			if (c.toMap().value("dir").toString() == wanted) { return c.toMap(); }
		}
	}

	return {};
}

QVariantMap Records::comparisonAt(const QString &path) const
{
	const QString wanted = QDir::cleanPath(path);

	for (const QVariant &c : _comparisons) {
		if (QDir::cleanPath(c.toMap().value("path").toString()) == wanted) { return c.toMap(); }
	}

	return {};
}

QString Records::cleanName(const QString &name)
{
	// the rule of Autopilot's clean_name (tez/sim/deneme_klasoru.py): the name shown here is the folder sim_kayit makes
	static const QString turkish = QString::fromUtf8("çğıöşüÇĞİÖŞÜ"), latin = QStringLiteral("cgiosuCGIOSU");
	static const QRegularExpression other(QStringLiteral("[^A-Za-z0-9_-]+"));
	// a leading "-" is an option to sim_kayit's argument reader ("-hizli" = -h: help, no recording)
	static const QRegularExpression ends(QStringLiteral("^[-_]+|_+$"));
	QString out = name.normalized(QString::NormalizationForm_C).trimmed();

	for (int i = 0; i < turkish.size(); i++) { out.replace(turkish[i], latin[i]); }

	return out.replace(other, "_").remove(ends);
}

QVariantMap Records::trialRow(const QString &folder, const QVariantMap &card, const QString &cardError,
			      const QByteArray &summaryJson, const QStringList &files, double sizeBytes)
{
	QVariantMap row;
	const QString dir = QFileInfo(folder).fileName();
	const auto m = DIR_NAME.match(dir);
	row["folder"] = folder;
	row["dir"] = dir;
	QString name = text(at(card, "deneme.ad"));

	if (name.isEmpty()) { name = m.hasMatch() ? m.captured(5) : dir; }

	row["name"] = name;
	// when: the card's local date and time, else the folder name's
	QString date = text(at(card, "deneme.tarih")), time = text(at(card, "deneme.baslangic_yerel"));

	if (date.isEmpty() && m.hasMatch()) { date = m.captured(1); }

	if (time.isEmpty() && m.hasMatch()) { time = m.captured(2) + ":" + m.captured(3) + ":" + m.captured(4); }

	const QDate d = QDate::fromString(date, "yyyy-MM-dd");
	row["when"] = (d.isValid() ? d.toString("dd.MM.yyyy") : date) + (time.isEmpty() ? QString() : " " + time.left(5));
	row["state"] = text(at(card, "deneme.durum"));
	row["purpose"] = text(at(card, "deneme.amac"));
	row["source"] = text(at(card, "bloklar.yon_kaynagi.ad"));
	// m06's sim_kayit (merge_recipe) may write the chain's whole recipe there (a map, as the chain's tarif.yaml has it)
	// instead of its name: the name is then the recipe's "ad" (the end-to-end trial)
	const QVariant recipe = at(card, "bloklar.vision_zinciri.tarif");
	row["preset"] = recipe.type() == QVariant::Map ? text(at(recipe.toMap(), "ad")) : text(recipe);
	row["model"] = QFileInfo(text(at(card, "bloklar.vision_zinciri.model.dosya"))).fileName();
	row["follower"] = text(at(card, "bloklar.takipci.ad"));
	row["route"] = text(at(card, "sim.rota"));
	row["personHeight"] = number(at(card, "sim.insan_boyu_m"));
	const QString video = text(at(card, "kayitlar.video.dosya"));
	row["video"] = video;
	row["hasVideo"] = !video.isEmpty() && files.contains(video);
	row["hasSummary"] = files.contains("ozet.json");
	row["hasSummaryText"] = files.contains("ozet.txt");
	bool analysis = files.contains("af_log_analiz.txt"); // m15's af_log_analiz.py on px4.ulg, which ozet runs
	row["sizeBytes"] = sizeBytes;
	// the camera stream as the card says it (m06 Adım 53q; spec 14c): null stays null ("not measured", never 0)
	QVariantMap stream;
	auto keep = [&](const char *key, const QString &path) {
		const QVariant v = at(card, path);

		if (v.isValid()) { stream[key] = v; }
	};
	keep("delayMs", "saat.yayin_gecikmesi_ms");
	keep("delaySource", "saat.yayin_gecikmesi_kaynagi");
	keep("size", "kayitlar.video.boyut");
	keep("codec", "kayitlar.video.kodlama");
	keep("frames", "kayitlar.video.kare");
	keep("copies", "kayitlar.video.kopya_kare");
	keep("copiesNote", "kayitlar.video.kopya_notu");
	keep("gazeboFrames", "kayitlar.video.gazebo_karesi");
	keep("missing", "kayitlar.video.eksik_kare");
	row["stream"] = stream;
	// the computer did not keep up: the picture then lags its own time list (real trials: 0,4 % missing no lag, 5,5 and
	// 14 % missing 2.2 s), so the true box does not sit on the person in a playback. m06 ozet.py says the same in the summary
	static constexpr double MISSING_MAX = 2.0; // [%]
	const double made = number(stream.value("gazeboFrames")), missing = number(stream.value("missing"));
	const double missingShare = made > 0 && missing >= 0 ? 100.0 * missing / made : -1;
	row["videoWarning"] = missingShare > MISSING_MAX ? QStringLiteral("videoda karelerin %%1'i eksik").arg(trNumber(missingShare, 1)) : QString();
	const double t0 = number(at(card, "saat.kayit_basi_sim_s")), t1 = number(at(card, "saat.kayit_sonu_sim_s"));
	double duration = t0 >= 0 && t1 > t0 ? t1 - t0 : -1;
	QStringList problems;

	if (!cardError.isEmpty()) { problems << cardError; }

	// the summary's three numbers (ozet.json, m06 ozet.py)
	double half = -1, distance = -1;
	int drops = -1, manual = 0;
	QVariantMap summaryMap;

	if (!summaryJson.isEmpty()) {
		QJsonParseError error;
		const QJsonDocument doc = QJsonDocument::fromJson(summaryJson, &error);

		if (!doc.isObject()) {
			problems << QStringLiteral("ozet.json bozuk");
		} else {
			const QVariantMap s = doc.object().toVariantMap();
			summaryMap = s;

			// ozet.py writes the file even when the analysis failed, with the error text in it; the field, the file's
			// name or null, tells them apart (older summaries do not have it)
			// (kurt_analizi: its name before 23.12.2026)
			for (const char *field : {"takip_analizi", "kurt_analizi"}) {
				if (s.contains(field)) { analysis = analysis && !text(s.value(field)).isEmpty(); }
			}

			half = number(at(s, "genel.en_az_yarisi_goruntude_yuzde"));
			distance = number(at(s, "genel.uzaklik_ortanca_m"));

			if (duration < 0) { duration = number(at(s, "genel.sure_s")); }

			const QVariant dropList = at(s, "modlar.takipten_dusus");

			if (dropList.type() == QVariant::List) {
				drops = dropList.toList().size();

				for (const QVariant &x : dropList.toList()) {
					if (x.toMap().value("not").toString().startsWith("elle")) { manual++; }
				}
			}
		}
	}

	// the person's chosen speed: the summary's for the route (m06 ozet.py person_speed), else the
	// card's for the whole recording (kayit.py speed_card). A finished card of before 05.12 has neither: the route's
	// own speeds, as its plugin could walk no other; a recording still running (the card gets it at its end) or no
	// card: "—"
	QString speed = QStringLiteral("—"), speedTip;
	bool speedChanged = false;
	const QVariant onRoute = at(summaryMap, "rota.insan_hizi");
	const QVariant whole = at(card, "sim.insan_hizi");

	if (!text(at(onRoute.toMap(), "etiket")).isEmpty()) {
		const QVariantMap r = onRoute.toMap();
		speedChanged = r.value("degisti").toBool();
		speed = speedChanged ? QStringLiteral("değişti") : text(r.value("etiket"));
		speedTip = QStringLiteral("rotada: ") + text(r.value("etiket"));
	} else if (!text(at(whole.toMap(), "secim")).isEmpty()) {
		const QVariantMap w = whole.toMap();
		speed = text(w.value("secim"));
		speedChanged = speed == QStringLiteral("değişti");
		QStringList steps, times;

		for (const QVariant &c : w.value("degisimler").toList()) {
			const double v = number(c.toMap().value("hiz_m_s"));
			steps << (v > 0 ? QString::number(v, 'g', 4).replace('.', ',') + " m/s" : QStringLiteral("rotadaki gibi"));
			times << QString::number(number(c.toMap().value("t_sim")), 'f', 1).replace('.', ',');
		}

		speedTip = QStringLiteral("bütün kayıtta (özet yok): ")
			   + (steps.isEmpty() ? speed : steps.join(" → ") + " (sim " + times.join(", ") + " sn)");
	} else if (text(at(card, "deneme.durum")) == QStringLiteral("bitti")) {
		speed = QStringLiteral("rotadaki gibi");
		speedTip = QStringLiteral("eski biçimde kayıt (hız seçimi yok): insan rotanın kendi hızlarıyla yürüdü");
	}

	row["personSpeed"] = speed;
	row["personSpeedTip"] = speedTip;
	row["personSpeedChanged"] = speedChanged;
	row["durationS"] = duration;
	row["halfInView"] = half;
	row["distance"] = distance;
	row["drops"] = drops;
	row["dropsManual"] = manual;
	row["hasFollowAnalysis"] = analysis;
	row["problem"] = problems.join(" · ");
	return row;
}

QVariantMap Records::readCards(const QStringList &paths, QString *problem, const std::function<bool()> &stop)
{
	QProcess p;
	const auto stopped = [&stop] { return stop && stop(); };
	// one of QProcess's waits in slices, at most limit in all; false also when the program is not running, or stopped()
	const auto waited = [&p, &stopped](bool (QProcess::*wait)(int), int limit) {
		QElapsedTimer t;
		t.start();

		while (!stopped()) {
			if ((p.*wait)(SLICE_MS)) { return true; }

			if (p.state() == QProcess::NotRunning || t.elapsed() >= limit) { return false; }
		}

		return false;
	};
	p.start("python3", QStringList{"-I", "-c", CARD_READER} + paths);
	const bool started = waited(&QProcess::waitForStarted, 5000);
	const bool finished = started && waited(&QProcess::waitForFinished, 30000);

	if (stopped()) { // nobody reads the result
		p.kill();
		p.waitForFinished(1000);
		return {};
	}

	if (!started) {
		*problem = QStringLiteral("deneme kartları okunamadı: python3 çalıştırılamadı");
		return {};
	}

	if (!finished || p.exitCode() != 0) {
		p.kill();
		p.waitForFinished(1000);
		*problem = QStringLiteral("deneme kartları okunamadı (python3 / PyYAML): %1")
			   .arg(QString::fromUtf8(p.readAllStandardError()).trimmed().section('\n', -1));
		return {};
	}

	return QJsonDocument::fromJson(p.readAllStandardOutput()).object().toVariantMap();
}

double Records::folderBytes(const QString &dir, QSet<QString> *seen)
{
	double total = 0;
	QDirIterator it(dir, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories);

	while (it.hasNext()) {
		const QByteArray path = QFile::encodeName(it.next());
		struct stat st;

		if (lstat(path.constData(), &st) != 0) { continue; }

		const QString inode = QString::number(st.st_dev) + ":" + QString::number(st.st_ino);

		if (seen->contains(inode)) { continue; }

		seen->insert(inode);
		total += double(st.st_size);
	}

	return total;
}

QString Records::writtenFolder(const QByteArray &log)
{
	static const QRegularExpression written(QStringLiteral("^Yazıldı: (.+?)/?\\s*$"), QRegularExpression::MultilineOption);
	QString found;
	auto it = written.globalMatch(QString::fromUtf8(log));

	while (it.hasNext()) { found = it.next().captured(1); }

	return found;
}

QString Records::recordedFolder(const QString &log)
{
	QFile f(log); // sim_kayit's first line; a long recording's log is megabytes
	const QByteArray head = f.open(QIODevice::ReadOnly) ? f.read(8 * 1024) : QByteArray();
	static const QRegularExpression line(QStringLiteral("^Kayıt: (.+?)\\s*$"), QRegularExpression::MultilineOption);
	return line.match(QString::fromUtf8(head)).captured(1);
}

QString Records::endReason(const QByteArray &log)
{
	static const QRegularExpression error(QStringLiteral("^(?:HATA:?|\\S+: error:)\\s*(.+)$"));
	const QStringList lines = QString::fromUtf8(log).split('\n');
	QString last;

	for (int i = lines.size() - 1; i >= 0; i--) {
		const QString line = lines[i].trimmed();

		if (last.isEmpty()) { last = line; }

		const QRegularExpressionMatch match = error.match(line);

		if (match.hasMatch()) { return match.captured(1); }

		if (line.startsWith("Traceback (most recent call last)")) { break; } // its last line names the exception
	}

	return last;
}

bool Records::chainEndedByError(const QByteArray &log)
{
	static const QRegularExpression error(QStringLiteral("^(?:HATA|Traceback \\(most recent call last\\)|usage: )|^\\S+: error: "));
	const QStringList lines = QString::fromUtf8(log).split('\n');
	int ran = -1;

	for (int i = lines.size() - 1; i >= 0 && ran < 0; i--) {
		if (lines[i].trimmed() == QStringLiteral("Durdurmak için Ctrl+C.")) { ran = i; }
	}

	for (int i = ran + 1; i < lines.size(); i++) {
		const QString line = lines[i].trimmed();

		if (ran < 0 ? error.match(line).hasMatch() : line.startsWith("Traceback (most recent call last)")) { return true; }
	}

	return false;
}

void Records::watchJob(const QString &kind, qint64 pid, const QString &log, const QVariantMap &extra)
{
	if (pid <= 0) { return; }

	_jobs[kind] = Job{pid, log, extra, QDateTime::currentMSecsSinceEpoch(), false};
	emit jobsChanged();
	_jobTimer.start();
}

double Records::jobSeconds(const QString &kind) const
{
	return _jobs.contains(kind) ? (QDateTime::currentMSecsSinceEpoch() - _jobs[kind].startMs) / 1000.0 : -1;
}

bool Records::interruptJob(const QString &kind)
{
	if (!_jobs.contains(kind) || ::kill(pid_t(_jobs[kind].pid), SIGINT) != 0) { return false; }

	_jobs[kind].interrupted = true;
	return true;
}

void Records::checkJobs()
{
	for (const QString &kind : _jobs.keys()) {
		const Job job = _jobs.value(kind);

		// started with setsid and detached (Launcher): not our child, so no zombie; gone = ended
		if (::kill(pid_t(job.pid), 0) == 0 || errno == EPERM) { continue; }

		_jobs.remove(kind);
		QFile f(job.log);
		QByteArray head, tail; // head: the start of a long log (the chain's "Durdurmak için Ctrl+C." is there)

		if (f.open(QIODevice::ReadOnly)) {
			if (f.size() > 64 * 1024) {
				head = f.read(8 * 1024) + "\n";
				f.seek(f.size() - 64 * 1024);
			}

			tail = f.readAll();
		}

		QVariantMap extra = job.extra;
		const QString lastLine = QString::fromUtf8(tail).trimmed().section('\n', -1).trimmed();
		const QStringList errors = QString::fromUtf8(tail).split('\n').filter(QRegularExpression("^(HATA|Traceback|usage: )|^\\S+: error: "));  // argparse's refusal too
		bool ok = errors.isEmpty();
		QString message;

		if (kind == "sim_karsilastir") {
			const QString out = writtenFolder(tail);
			extra["folder"] = out;
			ok = ok && !out.isEmpty();
			message = ok ? QStringLiteral("karşılaştırma yazıldı: %1").arg(out)
				  : QStringLiteral("karşılaştırma bitmedi: %1").arg(errors.isEmpty() ? lastLine : errors.first());
		} else if (kind == "vision_zinciri") {
			ok = !chainEndedByError(head + tail);
			message = endReason(tail);
		} else {
			message = ok ? QStringLiteral("%1 bitti").arg(kind) : QStringLiteral("%1: %2").arg(kind, errors.first());
		}

		// no summary: what sim_kayit said about it (kayit.py), else it was killed before it wrote one
		if (kind == "sim_kayit" && ok && !QFile::exists(recordedFolder(job.log) + "/ozet.json")) {
			ok = false;
			message = tail.contains("Kayıt başlamadan durduruldu")
				  ? QStringLiteral("kayıt başlamadan durduruldu, klasörü silindi")
				  : tail.contains("UYARI: özet yazılamadı")
				  ? QStringLiteral("kayıt yerinde ama özet yazılamadı (nedeni günlükte); Kayıtlar'da Özeti aç yeniden dener")
				  : QStringLiteral("yarıda kesildi, özet yok");
		}

		extra["log"] = job.log;
		extra["pid"] = job.pid;
		extra["interrupted"] = job.interrupted;
		emit jobsChanged();
		emit jobFinished(kind, ok, message, extra);
		refresh();
	}

	if (_jobs.isEmpty()) { _jobTimer.stop(); }
}
