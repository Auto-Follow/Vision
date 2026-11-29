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
	connect(&_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this](int, QProcess::ExitStatus) {
		_card = parse(_process.readAllStandardOutput(), &_error);

		if (_card.isEmpty() && _error.isEmpty()) {
			_error = QStringLiteral("dosyanın başı okunamadı: %1").arg(QString::fromUtf8(_process.readAllStandardError()).trimmed().right(300));
		}

		emit changed();
	});
	connect(&_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
		if (e == QProcess::FailedToStart) {
			_error = QStringLiteral("Python çalıştırılamadı: %1").arg(_process.program());
			emit changed();
		}
	});
}

QString BlockFileReader::python(const QString &visionDir)
{
	const QString venv = visionDir + "/.venv/bin/python";
	return QFileInfo(venv).isExecutable() ? venv : QStringLiteral("python3");
}

void BlockFileReader::read(const QString &file, const QString &visionDir)
{
	if (running()) {
		_process.kill();
		_process.waitForFinished(1000);
	}

	_file = file;
	_card.clear();
	_error.clear();

	if (!QFileInfo(file).isFile() || !file.endsWith(".py")) {
		_error = QStringLiteral("bir .py dosyası değil: %1").arg(file);
		emit changed();
		return;
	}

	QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
	env.insert("PYTHONPATH", visionDir + "/src");
	env.insert("PYTHONDONTWRITEBYTECODE", "1");
	_process.setProcessEnvironment(env);
	_process.setWorkingDirectory(visionDir);
	_process.start(python(visionDir), {"-c", QString::fromUtf8(READER), file});
	emit changed();
}

void BlockFileReader::clear()
{
	_file.clear();
	_card.clear();
	_error.clear();
	emit changed();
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
