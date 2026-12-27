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
	connect(&_shapeProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this](int, QProcess::ExitStatus) {
		const QVariantMap said = parse(_shapeProcess.readAllStandardOutput(), _shapeProcess.readAllStandardError(), &_shapeError,
					       QStringLiteral("Kalıp"));
		const bool list = said.contains("kaliplar");

		if (list) { _shapes = said.value("kaliplar").toList(); }

		const QVariantList errors = said.value("errors").toList();

		if (!errors.isEmpty()) { _shapeError = errors.first().toMap().value("text").toString(); }

		if (!_nextShape.isEmpty()) {
			const QStringList next = _nextShape;
			_nextShape.clear();
			emit shapesChanged();
			runShape(next.first(), next.mid(1));
			return;
		}

		emit shapesChanged();

		if (!list) { emit shapeMade(QFileInfo(said.value("file").toString()).completeBaseName(), said.value("ok").toBool()); }
	});
}

SetupCheck::~SetupCheck()
{
	// task group 12: ~QProcess (the first members, so destroyed last) kills a check still running and says
	// finished; the slots must not run then on the results and texts already destroyed (as Px4Command)
	disconnect(&_setup, nullptr, this, nullptr);
	disconnect(&_routeProcess, nullptr, this, nullptr);
	disconnect(&_shapeProcess, nullptr, this, nullptr);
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

void SetupCheck::readShapes(const QString &autopilotDir)
{
	if (_shapes.isEmpty() && _shapeProcess.state() == QProcess::NotRunning) { runShape(autopilotDir, {"--json"}); }
}

void SetupCheck::makeShape(const QString &autopilotDir, const QString &name, int size)
{
	const QStringList arguments{name, QString::number(size), "--json"};

	if (_shapeProcess.state() != QProcess::NotRunning) {
		_nextShape = QStringList{autopilotDir} + arguments;
		return;
	}

	runShape(autopilotDir, arguments);
}

void SetupCheck::runShape(const QString &autopilotDir, const QStringList &arguments)
{
	const QString command = autopilotDir + "/tez/sim/komutlar/sim_kalip";

	if (!QFileInfo(command).isFile()) { // an Autopilot from before sim_kalip
		_shapeError = QStringLiteral("sim_kalip yok: %1").arg(command);
		emit shapesChanged();
		return;
	}

	_shapeProcess.setWorkingDirectory(autopilotDir);
	_shapeProcess.start("bash", QStringList{command} + arguments);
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
