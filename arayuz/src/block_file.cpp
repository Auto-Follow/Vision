#include "block_file.h"

#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

namespace
{
// the chain's reader, as Vision m12 §29 says the interface uses it; the file is read, never run
const char *READER = R"(import json, sys
try:
    from vision.zincir.blok_dosyasi import baslik_oku
    print(json.dumps(baslik_oku(sys.argv[1]), ensure_ascii=False))
except Exception as e:
    print(json.dumps({"__error__": str(e) or type(e).__name__}, ensure_ascii=False))
)";
}

BlockFileReader::BlockFileReader(QObject *parent) : QObject(parent)
{
	_settle.setSingleShot(true);
	_settle.setInterval(250);
	connect(&_settle, &QTimer::timeout, this, &BlockFileReader::readChanged);
	connect(&_watcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &file) {
		_touched.insert(file);
		_settle.start();
	});
	connect(&_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { _settle.start(); });
}

QString BlockFileReader::stampOf(const QString &file)
{
	const QFileInfo f(file);

	if (!f.isFile()) { return QString(); }

	return QStringLiteral("%1 %2 %3").arg(f.size()).arg(f.lastModified().toMSecsSinceEpoch()).arg(f.metadataChangeTime().toMSecsSinceEpoch());
}

void BlockFileReader::readChanged()
{
	const QSet<QString> touched = _touched;
	_touched.clear();
	QStringList again;

	for (auto it = _files.cbegin(); it != _files.cend(); ++it) {
		const QString stamp = stampOf(it.key());

		// not read here yet, or gone for now (an editor between deleting and writing): the last card stays
		if (it->stamp.isEmpty() || stamp.isEmpty()) { continue; }

		if (stamp != it->stamp || touched.contains(it.key())) { again << it.key(); }
	}

	// apart from the loop: a reading's changed() may make QML ask for another file (a new entry)
	for (const QString &file : again) { start(file, _files.value(file).visionDir, true); }
}

QString BlockFileReader::python(const QString &visionDir)
{
	const QString venv = visionDir + "/.venv/bin/python";
	return QFileInfo(venv).isExecutable() ? venv : QStringLiteral("python3");
}

void BlockFileReader::bump()
{
	_revision++;
	emit changed();
}

void BlockFileReader::read(const QString &file, const QString &visionDir)
{
	_file = file;
	start(file, visionDir, false);
}

void BlockFileReader::start(const QString &file, const QString &visionDir, bool keepCard)
{
	Entry &e = _files[file];

	if (e.process) { // the same file again: the newer reading wins
		e.process->disconnect(this);
		e.process->kill();
		e.process->waitForFinished(1000);
		e.process->deleteLater();
		e.process = nullptr;
	}

	if (!keepCard) {
		e.card.clear();
		e.error.clear();
	}

	e.visionDir = visionDir;
	e.stamp.clear();

	if (!QFileInfo(file).isFile() || !file.endsWith(".py")) {
		e.card.clear();
		e.error = QStringLiteral("bir .py dosyası değil: %1").arg(file);
		bump();
		return;
	}

	// watched from now on; a file renamed over the old one is a new file to the watcher: added again
	e.stamp = stampOf(file);

	if (!_watcher.files().contains(file)) { _watcher.addPath(file); }

	const QString folder = QFileInfo(file).absolutePath();

	if (!_watcher.directories().contains(folder)) { _watcher.addPath(folder); }

	auto *process = new QProcess(this);
	e.process = process;
	QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
	env.insert("PYTHONPATH", visionDir + "/src");
	env.insert("PYTHONDONTWRITEBYTECODE", "1");
	process->setProcessEnvironment(env);
	process->setWorkingDirectory(visionDir);
	connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
		[this, file, process](int, QProcess::ExitStatus) { finished(file, process); });
	connect(process, &QProcess::errorOccurred, this, [this, file, process](QProcess::ProcessError error) {
		if (error != QProcess::FailedToStart || !_files.contains(file) || _files[file].process != process) { return; }

		Entry &failed = _files[file];
		failed.error = QStringLiteral("Python çalıştırılamadı: %1").arg(process->program());
		failed.process = nullptr;
		process->deleteLater();
		bump();
	});
	process->start(python(visionDir), {"-c", QString::fromUtf8(READER), file});
	bump();
}

void BlockFileReader::finished(const QString &file, QProcess *process)
{
	if (!_files.contains(file) || _files[file].process != process) { return; }

	Entry &e = _files[file];
	e.card = parse(process->readAllStandardOutput(), &e.error);

	if (e.card.isEmpty() && e.error.isEmpty()) {
		e.error = QStringLiteral("dosyanın başı okunamadı: %1").arg(QString::fromUtf8(process->readAllStandardError()).trimmed().right(300));
	}

	e.process = nullptr;
	process->deleteLater();
	bump();
}

void BlockFileReader::clear()
{
	for (Entry &e : _files) {
		if (e.process) {
			e.process->disconnect(this);
			e.process->kill();
			e.process->waitForFinished(1000);
			e.process->deleteLater();
		}
	}

	_files.clear();
	_file.clear();
	_touched.clear();
	_settle.stop();

	if (!_watcher.files().isEmpty()) { _watcher.removePaths(_watcher.files()); }

	if (!_watcher.directories().isEmpty()) { _watcher.removePaths(_watcher.directories()); }

	bump();
}

QVariantMap BlockFileReader::cardOf(const QString &file) const
{
	return _files.value(file).card;
}

QString BlockFileReader::errorOf(const QString &file) const
{
	return _files.value(file).error;
}

bool BlockFileReader::readingOf(const QString &file) const
{
	return _files.contains(file) && _files[file].process != nullptr;
}

QVariantMap BlockFileReader::parse(const QByteArray &output, QString *error)
{
	const QByteArray line = output.trimmed().split('\n').last();
	const QJsonObject o = QJsonDocument::fromJson(line).object();

	if (o.contains("__error__")) {
		*error = o.value("__error__").toString();
		return {};
	}

	error->clear();
	return o.toVariantMap();
}
