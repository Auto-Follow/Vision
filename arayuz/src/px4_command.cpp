#include "px4_command.h"

#include "launcher.h"

#include <QFileInfo>

Px4Command::Px4Command(const QString &clientDir, int sample, QObject *parent) : QObject(parent), _instance(sample)
{
	const QString path = clientDir + "/px4-commander";

	if (QFileInfo(path).isExecutable()) { _client = path; }

	connect(&_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
	[this](int code, QProcess::ExitStatus) {
		const QString output = QString::fromUtf8(_process.readAll()).trimmed();
		_result = (code == 0 ? QStringLiteral("Tamam") : QStringLiteral("Hata (%1)").arg(code))
			 + (output.isEmpty() ? QString() : ": " + output.section('\n', -1));
		emit resultChanged();
	});
	connect(&_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
		_result = "Çalıştırılamadı: " + _process.errorString();
		emit resultChanged();
	});
	_process.setProcessChannelMode(QProcess::MergedChannels);
}

void Px4Command::setTarget(const QString &autopilotDir, int instance)
{
	const QString path = autopilotDir + "/build/px4_sitl_default/bin/px4-commander";
	const QString client = QFileInfo(path).isExecutable() ? path : QString();

	if (client == _client && instance == _instance) { return; }

	_client = client;
	_instance = instance;
	emit targetChanged();
}

QString Px4Command::commandLine(const QString &what) const
{
	return QStringLiteral("px4-commander --instance %1 %2").arg(_instance).arg(what);
}

void Px4Command::run(const QString &what)
{
	// only what the buttons send: no free command line from QML
	static const QStringList allowed = {"takeoff", "land", "mode ext1", "mode auto:loiter"};

	if (!allowed.contains(what)) { return; }

	if (_client.isEmpty()) {
		_result = "px4-commander bulunamadı (PX4 derlenmiş mi?)";
		emit resultChanged();
		return;
	}

	if (running()) { return; }

	_result = commandLine(what) + " …";
	emit resultChanged();
	_process.start(_client, QStringList{"--instance", QString::number(_instance)} + what.split(' '));
}

bool Px4Command::openGazebo()
{
	// joins the running sim of this GZ_PARTITION; closing it does not stop the sim
	const QString gz = programPath("gz");
	return !gz.isEmpty() && QProcess::startDetached(gz, {"sim", "-g"});
}
