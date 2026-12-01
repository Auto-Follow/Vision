#include "setup_check.h"

#include <QDateTime>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

SetupCheck::SetupCheck(QObject *parent) : QObject(parent)
{
	connect(&_setup, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this](int, QProcess::ExitStatus) {
		_result = parse(_setup.readAllStandardOutput(), _setup.readAllStandardError(), &_error, QStringLiteral("Kurulum denetimi"));
		_finishedAt = QDateTime::currentDateTime().toString("HH:mm:ss");
		emit changed();
	});
	connect(&_setup, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
		if (e == QProcess::FailedToStart) {
			_error = QStringLiteral("bash çalıştırılamadı");
			emit changed();
		}
	});
	connect(&_routeProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this](int, QProcess::ExitStatus) {
		_routeResult = parse(_routeProcess.readAllStandardOutput(), _routeProcess.readAllStandardError(), &_routeError,
				     QStringLiteral("Rota denetimi"));
		emit routeChanged();
		emit routeChecked(_route, _routeResult.value("ok").toBool());
	});
}

SetupCheck::~SetupCheck()
{
	// task group 12 (yk): ~QProcess (the first members, so destroyed last) kills a check still running and says
	// finished(); the slots must not run then on the results and texts already destroyed (as Px4Command, r6 K5)
	disconnect(&_setup, nullptr, this, nullptr);
	disconnect(&_routeProcess, nullptr, this, nullptr);
}

void SetupCheck::run(const QString &autopilotDir)
{
	if (running()) { return; }

	const QString script = autopilotDir + "/tez/sim/kur.sh";
	_error.clear();

	if (!QFileInfo(script).isFile()) {
		_result.clear();
		_error = QStringLiteral("kur.sh yok: %1 (Kurulum → Ayarlar'daki Autopilot klasörü doğru mu?)").arg(script);
		emit changed();
		return;
	}

	_setup.setWorkingDirectory(autopilotDir);
	_setup.start("bash", {script, "--denetle", "--json"});
	emit changed();
}

void SetupCheck::checkRoute(const QString &autopilotDir, const QString &route)
{
	if (routeRunning()) {
		_routeProcess.kill();
		_routeProcess.waitForFinished(1000);
	}

	_route = route;
	_routeResult.clear();
	_routeError.clear();
	const QString command = autopilotDir + "/tez/sim/komutlar/sim_rota";

	if (!QFileInfo(command).isFile()) {
		_routeError = QStringLiteral("sim_rota yok: %1").arg(command);
		emit routeChanged();
		return;
	}

	_routeProcess.setWorkingDirectory(autopilotDir);
	_routeProcess.start("bash", {command, "--denetle", route, "--json"});
	emit routeChanged();
}

QVariantMap SetupCheck::parse(const QByteArray &out, const QByteArray &err, QString *error, const QString &what)
{
	const QJsonDocument doc = QJsonDocument::fromJson(out.trimmed());

	if (!doc.isObject()) {
		const QString reason = QString::fromUtf8(err).trimmed().right(400);
		*error = QStringLiteral("%1 okunamadı%2").arg(what, reason.isEmpty() ? QString() : ": " + reason);
		return {};
	}

	error->clear();
	return doc.object().toVariantMap();
}
