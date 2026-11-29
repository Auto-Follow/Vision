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
	Entry &e = _files[file];

	if (e.process) { // the same file again: the newer reading wins
		e.process->disconnect(this);
		e.process->kill();
		e.process->waitForFinished(1000);
		e.process->deleteLater();
		e.process = nullptr;
	}

	_file = file;
	e.card.clear();
	e.error.clear();

	if (!QFileInfo(file).isFile() || !file.endsWith(".py")) {
		e.error = QStringLiteral("bir .py dosyası değil: %1").arg(file);
		bump();
		return;
	}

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
