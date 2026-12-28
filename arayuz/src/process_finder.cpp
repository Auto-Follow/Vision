#include "process_finder.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTimer>
#include <QtEndian>
#include <QVariantMap>

#include <algorithm>

#include <signal.h>

namespace
{
QByteArray readSmall(const QString &file)
{
	QFile f(file);
	return f.open(QIODevice::ReadOnly) ? f.read(64 * 1024) : QByteArray();
}

// a BSON document read whole: as long as its first int32 says (a file PX4 is writing is empty or shorter)
bool wholeDocument(const QByteArray &file)
{
	return file.size() >= 5 && qFromLittleEndian<qint32>(file.constData()) == file.size();
}

QStringList splitNul(const QByteArray &data)
{
	QStringList parts;

	for (const QByteArray &p : data.split('\0')) {
		if (!p.isEmpty()) { parts << QString::fromLocal8Bit(p); }
	}

	return parts;
}

// the parent's number from /proc/<pid>/stat: "pid (comm) state ppid ..."; comm may hold spaces and ')'
int parentOf(const QByteArray &stat)
{
	const int close = stat.lastIndexOf(')');
	const QList<QByteArray> fields = close < 0 ? QList<QByteArray>() : stat.mid(close + 2).split(' ');
	return fields.size() > 1 ? fields[1].toInt() : 0;
}

QString baseName(const QString &path)
{
	return path.section('/', -1);
}

// what a chain runs, without its folders: a preset's name, a preset file's name, a trial's folder name (a playback; also
// when its tarif.yaml is given)
QString shortName(const QString &detail)
{
	if (!detail.contains('/')) { return detail; }

	QString path = QDir::cleanPath(detail);

	if (path.endsWith("/tarif.yaml")) { path.chop(11); }

	QString name = path.section('/', -1);

	if (name.endsWith(".yaml")) { name.chop(5); }

	return name.isEmpty() ? detail : name;
}

// the first argument after index start that is not an option, nor the value of one of withValue ("--profil sim"; also
// shortened, as argparse takes it: "--prof sim"; "--profil=sim" holds its own)
QString firstWord(const QStringList &argv, int start, const QStringList &withValue = {})
{
	for (int i = start; i < argv.size(); i++) {
		if (argv[i].startsWith('-')) {
			const QString &word = argv[i];

			if (word.size() > 2 && std::any_of(withValue.begin(), withValue.end(), [&word](const QString & o) { return o.startsWith(word); })) { i++; }

			continue;
		}

		return argv[i];
	}

	return QString();
}

// What a process runs: the program itself (argv[0]) or, for an interpreter, its script or module ("python3 -u kayit.py",
// "bash sim_kayit", "python -m vision.zincir"). Everything after it is only its arguments: "nano kayit.py" runs nano.
struct Program {
	QString name;       // its file name or its module's name; empty: nothing of ours (an interactive shell, python -c ...)
	int at{0};          // where it stands in argv
	bool module{false}; // python -m <name>
};

Program programOf(const QStringList &argv)
{
	static const QRegularExpression interpreter("^(python|bash|dash|sh)[0-9.]*$");
	const QRegularExpressionMatch match = interpreter.match(baseName(argv[0]));

	if (!match.hasMatch()) { return {baseName(argv[0]), 0, false}; }

	const bool python = match.captured(1) == "python";
	// the one-letter options whose value follows, in the same word or in the next one
	const QString withValue = python ? "WX" : "oO";

	for (int i = 1; i < argv.size(); i++) {
		const QString &word = argv[i];

		if (!word.startsWith('-')) { return {baseName(word), i, false}; }

		if (word.startsWith("--")) {
			if (word == "--check-hash-based-pycs" || word == "--rcfile" || word == "--init-file") { i++; }

			continue;
		}

		for (int k = 1; k < word.size(); k++) { // "-um" is -u -m
			const QString rest = word.mid(k + 1);

			if (word[k] == 'c') { return {}; } // the code is on the command line

			if (python && word[k] == 'm') {
				return rest.isEmpty() ? Program{argv.value(i + 1), i + 1, true} : Program{rest, i, true};
			}

			if (withValue.contains(word[k])) {
				if (rest.isEmpty()) { i++; }

				break;
			}
		}
	}

	return {};
}

// our sim commands: the script each short command runs (tez/sim/komutlar), and the command names themselves for the
// moment before the short command's bash wrapper execs python
const QList<QPair<QString, QString>> SIM_SCRIPTS = {
	{"yon_paylas.py", "sim_yon_paylas"}, {"konum_paylas.py", "sim_konum_paylas"}, {"kutu_paylas.py", "sim_kutu_paylas"},
	{"kayit.py", "sim_kayit"}, {"gercek_degerler.py", "sim_kayit"}, {"px4_kopru.py", "sim_px4_kopru"},
	{"sim_yon_paylas", "sim_yon_paylas"}, {"sim_konum_paylas", "sim_konum_paylas"}, {"sim_kutu_paylas", "sim_kutu_paylas"},
	{"sim_kayit", "sim_kayit"}, {"sim_px4_kopru", "sim_px4_kopru"}};
}

QString FoundProcess::label() const
{
	if (kind == "px4") { return QStringLiteral("PX4 (instance %1)").arg(instance); }

	if (kind == "gz_server") { return "Gazebo sunucusu"; }

	if (kind == "gz_gui") { return "Gazebo penceresi"; }

	if (kind == "qgc") { return "QGroundControl"; }

	if (kind == "af_los_sender") { return "AF_LOS test göndericisi (af_los_gonder.py)"; }

	if (kind == "vision_zinciri") { return detail.isEmpty() ? QStringLiteral("vision_zinciri") : "vision_zinciri " + shortName(detail); }

	return kind; // the sim commands are shown by their own names
}

ProcessFinder::ProcessFinder(const QString &procRoot, const QString &partition, int intervalMs, QObject *parent)
	: QObject(parent), _procRoot(procRoot), _partition(partition)
{
	if (intervalMs <= 0) { return; }

	_thread.setObjectName("processes");
	connect(&_thread, &QThread::started, this, [this, intervalMs] {
		auto *timer = new QTimer();
		const int own = int(QCoreApplication::applicationPid());
		auto work = [this, own] {
			const QList<FoundProcess> found = scan(_procRoot, _partition, own);
			QMetaObject::invokeMethod(this, [this, found] { apply(found); }, Qt::QueuedConnection);
		};
		QObject::connect(timer, &QTimer::timeout, timer, work);
		QObject::connect(&_thread, &QThread::finished, timer, &QObject::deleteLater, Qt::DirectConnection);
		timer->start(intervalMs);
		work();
	}, Qt::DirectConnection);
	_thread.start();
}

ProcessFinder::~ProcessFinder()
{
	_thread.quit();
	_thread.wait();
}

bool ProcessFinder::classify(const QStringList &givenArgv, const QString &comm, const QString &cwd, FoundProcess &out)
{
	if (givenArgv.isEmpty()) { return false; }

	// a program that rewrote its own title (ruby's $0: Gazebo's "gz sim ...") leaves one string with spaces
	const QStringList argv = givenArgv.size() == 1 && givenArgv[0].contains(' ')
				 ? givenArgv[0].split(' ', Qt::SkipEmptyParts) : givenArgv;

	const QString exe = baseName(argv[0]);

	// PX4 SITL: build/px4_sitl_default/bin/px4 [-i <n>] ..., run in build/px4_sitl_default/rootfs (not px4-commander)
	if (exe == "px4") {
		out.kind = "px4";
		out.instance = 0;

		for (int i = 1; i + 1 < argv.size(); i++) {
			if (argv[i] == "-i") { out.instance = argv[i + 1].toInt(); }
		}

		const QString path = argv[0].contains("/build/") ? argv[0] : cwd;
		// the last "/build/": the Autopilot folder may itself lie under a folder named build (a test's work folder)
		out.detail = path.contains("/build/") ? path.section("/build/", 0, -2) : QString();
		return true;
	}

	// Gazebo is a ruby script: ruby /usr/bin/gz sim ... (-s server, -g window)
	for (int i = 0; i + 1 < argv.size(); i++) {
		if (baseName(argv[i]) == "gz" && argv[i + 1] == "sim") {
			out.kind = argv.contains("-g") ? "gz_gui" : "gz_server";
			return true;
		}
	}

	if (comm.startsWith("QGroundControl") || exe.contains("QGroundControl")) {
		out.kind = "qgc";
		return true;
	}

	const Program program = programOf(argv);

	// the Vision chain: python -m vision.zincir <tarif> ... or .venv/bin/vision_zinciri <tarif> ...
	if (program.name == (program.module ? "vision.zincir" : "vision_zinciri")) {
		out.kind = "vision_zinciri";
		out.detail = firstWord(argv, program.at + 1, chainValueOptions());
		// <trial folder> plays it (Vision m12 §20); a preset is a name or a .yaml file. A relative one is under the folder
		// the chain was started in, not the interface's
		out.replay = !out.detail.isEmpty() && (QDir::isAbsolutePath(out.detail) || !cwd.isEmpty())
			     && QFileInfo(QDir(cwd), out.detail).isDir();
		return true;
	}

	if (program.module) { return false; }

	if (program.name == "af_los_gonder.py") {
		out.kind = "af_los_sender";
		return true;
	}

	for (const auto &s : SIM_SCRIPTS) {
		if (program.name == s.first) {
			out.kind = s.second;

			if (out.kind == "sim_kayit") { out.detail = firstWord(argv, program.at + 1); }

			return true;
		}
	}

	return false;
}

QList<FoundProcess> ProcessFinder::scan(const QString &procRoot, const QString &partition, int ownPid)
{
	QList<FoundProcess> found;
	const QStringList pids = QDir(procRoot).entryList(QDir::Dirs | QDir::NoDotAndDotDot);

	for (const QString &name : pids) {
		bool isNumber = false;
		const int pid = name.toInt(&isNumber);

		if (!isNumber || pid == ownPid) { continue; }

		const QString dir = procRoot + "/" + name;
		const QStringList argv = splitNul(readSmall(dir + "/cmdline"));

		if (argv.isEmpty()) { continue; } // kernel threads, zombies, processes of other users that hide it

		FoundProcess p;
		p.pid = pid;
		const QString comm = QString::fromLocal8Bit(readSmall(dir + "/comm")).trimmed();
		const QString cwd = QFileInfo(dir + "/cwd").symLinkTarget();

		if (!classify(argv, comm, cwd, p)) { continue; }

		for (const QString &e : splitNul(readSmall(dir + "/environ"))) {
			if (e.startsWith("GZ_PARTITION=")) { p.partition = e.mid(13); }
		}

		if (p.kind != "qgc" && p.partition != partition) { continue; } // another sim's process

		p.parent = parentOf(readSmall(dir + "/stat"));

		if (p.kind == "px4") {
			const QByteArray parameters = readSmall(dir + "/cwd/parameters.bson");
			p.systemId = wholeDocument(parameters) ? systemIdOf(parameters, p.instance) : SYSTEM_ID_UNREAD;
		}

		found << p;
	}

	// O3: a child of a found process of the same kind is that process (kayit.py's gercek_degerler.py; a wrapper that
	// runs its program without exec); an exec keeps the number and is no new process either
	const QList<FoundProcess> all = found;
	found.erase(std::remove_if(found.begin(), found.end(), [&all](const FoundProcess & p) {
		return std::any_of(all.begin(), all.end(), [&p](const FoundProcess & q) { return q.pid == p.parent && q.kind == p.kind; });
	}), found.end());
	std::sort(found.begin(), found.end(), [](const FoundProcess & a, const FoundProcess & b) { return a.pid < b.pid; });
	return found;
}

int ProcessFinder::systemIdOf(const QByteArray &file, int instance)
{
	// a BSON document: int32 length, then elements; an int32 element is 0x10, its name, NUL, the value (little endian)
	auto int32At = [&file](int at) {
		return qint32(quint32(uchar(file[at])) | quint32(uchar(file[at + 1])) << 8 | quint32(uchar(file[at + 2])) << 16
			      | quint32(uchar(file[at + 3])) << 24);
	};

	if (file.size() < 5 || int32At(0) != file.size() || instance < 0 || instance + 1 >= 255) { return -1; } // none, cut short

	const QByteArray name("\x10MAV_SYS_ID\0", 12);
	const int at = file.indexOf(name);

	if (at < 0) { return instance == 0 ? 1 : -1; } // not written: the default 1, which only instance 0 is given

	if (at + name.size() + 4 > file.size()) { return -1; }

	return int32At(at + name.size()) == instance + 1 ? instance + 1 : -1;
}

QList<QPair<QString, int>> ProcessFinder::changes(const QList<FoundProcess> &before, const QList<FoundProcess> &after)
{
	auto contains = [](const QList<FoundProcess> &list, const FoundProcess & p) {
		return std::any_of(list.begin(), list.end(), [&](const FoundProcess & q) { return q.pid == p.pid && q.kind == p.kind; });
	};
	QList<QPair<QString, int>> events;

	for (const auto &p : before) {
		if (!contains(after, p)) { events << qMakePair(p.label() + " durdu", p.kind == "sim_kayit" ? 1 : 2); }
	}

	for (const auto &p : after) {
		if (!contains(before, p)) { events << qMakePair(p.label() + " başladı", 1); }
	}

	return events;
}

const QStringList &ProcessFinder::chainValueOptions()
{
	static const QStringList options{"--profil", "--kayit", "--oynatma", "--hiz", "--slot", "--yuva", "--taban"};
	return options;
}

QStringList ProcessFinder::chains(bool replay) const
{
	QStringList names;

	for (const auto &p : _found) {
		if (p.kind == "vision_zinciri" && p.replay == replay) { names << shortName(p.detail); }
	}

	return names;
}

int ProcessFinder::signalKind(const QString &kind, int signal)
{
	return signalTo(signal, [&kind](const FoundProcess & p) { return p.kind == kind; });
}

int ProcessFinder::signalLiveChains(int signal)
{
	return signalTo(signal, [](const FoundProcess & p) { return p.kind == "vision_zinciri" && !p.replay; });
}

int ProcessFinder::signalTo(int signal, const std::function<bool(const FoundProcess &)> &chosen)
{
	if (!canSignal()) { return 0; } // a fake tree (tests): its numbers are not real processes

	int n = 0;

	for (const auto &p : _found) {
		if (chosen(p) && ::kill(p.pid, signal) == 0) {
			_signalled.insert(p.pid);
			n++;
		}
	}

	return n;
}

void ProcessFinder::scanNow()
{
	apply(scan(_procRoot, _partition, int(QCoreApplication::applicationPid())));
}

void ProcessFinder::apply(const QList<FoundProcess> &scanned)
{
	// PX4 v1.17.0 writes parameters.bson in place (parameters.cpp:814: O_TRUNC, then the document), so a scan may
	// read it empty or cut short. That is "not known", not "another number": the same process (pid, instance) keeps its
	// last certain system id; a new process starts with none
	QList<FoundProcess> found = scanned;

	for (auto &p : found) {
		if (p.systemId != SYSTEM_ID_UNREAD) { continue; }

		p.systemId = -1;

		for (const auto &q : _found) {
			if (q.pid == p.pid && q.kind == p.kind && q.instance == p.instance) { p.systemId = q.systemId; }
		}
	}

	const QList<QPair<QString, int>> events = _first ? QList<QPair<QString, int>>() : changes(_found, found);
	auto systemIds = [](const QList<FoundProcess> &list) {
		QList<int> ids;

		for (const auto &p : list) { ids << p.systemId; }

		return ids;
	};
	// the parameter file is written a moment after PX4 starts: its system id may come in a later scan
	const bool same = !_first && events.isEmpty() && systemIds(_found) == systemIds(found);

	if (_first) {
		for (const auto &p : found) { emit event(p.label() + " çalışıyor", 1); } // what already ran when the window opened
	}

	_first = false;
	_found = found;

	for (const auto &e : events) { emit event(e.first, e.second); }

	if (!same) { emit changed(); }
}

QVariantList ProcessFinder::processes() const
{
	QVariantList list;

	for (const auto &p : _found) {
		list << QVariantMap{{"pid", p.pid}, {"kind", p.kind}, {"detail", p.detail}, {"instance", p.instance}, {"systemId", p.systemId},
			{"label", p.label()}};
	}

	return list;
}

QStringList ProcessFinder::kinds() const
{
	QStringList list;

	for (const auto &p : _found) {
		if (!list.contains(p.kind)) { list << p.kind; }
	}

	return list;
}

QVariantMap ProcessFinder::counts() const
{
	QVariantMap map;

	for (const auto &p : _found) { map[p.kind] = map.value(p.kind).toInt() + 1; }

	return map;
}

bool ProcessFinder::isRunning(const QString &kind) const
{
	return pidOf(kind) >= 0;
}

int ProcessFinder::pidOf(const QString &kind) const
{
	for (const auto &p : _found) {
		if (p.kind == kind) { return p.pid; }
	}

	return -1;
}

QString ProcessFinder::detailOf(const QString &kind) const
{
	for (const auto &p : _found) {
		if (p.kind == kind) { return p.detail; }
	}

	return QString();
}

int ProcessFinder::px4Instance() const
{
	for (const auto &p : _found) {
		if (p.kind == "px4") { return p.instance; }
	}

	return -1;
}

int ProcessFinder::px4SystemId() const
{
	for (const auto &p : _found) {
		if (p.kind == "px4") { return p.systemId; }
	}

	return -1;
}

QString ProcessFinder::px4Folder() const
{
	return detailOf("px4");
}

int ProcessFinder::directionSenders() const
{
	// sim_yon_paylas and the follow mode's sender always write to PX4's 14540; the Vision chain only in its active
	// mode, which its own status says (counted by the window). Assumption (update when m05 is written): one sender
	// at a time.
	int n = 0;

	for (const auto &p : _found) {
		if (p.kind == "sim_yon_paylas" || p.kind == "af_los_sender") { n++; }
	}

	return n;
}

QString ProcessFinder::directionSender() const
{
	QStringList names;

	for (const auto &p : _found) {
		if (p.kind == "sim_yon_paylas" || p.kind == "vision_zinciri" || p.kind == "af_los_sender") { names << p.label(); }
	}

	return names.join(" + ");
}
