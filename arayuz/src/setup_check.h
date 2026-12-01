// Kurulum denetimi and the route check (spec 13; m06 requirement 15, Adım 54, k6): the interface only RUNS m06's own
// checks and shows their JSON; it never repairs anything.
//   bash <Autopilot>/tez/sim/kur.sh --denetle --json                → {repo, checks[{group, name, status, text, fix, details}], counts}
//   bash <Autopilot>/tez/sim/komutlar/sim_rota --denetle <r> --json → {ok, route, file, own, errors, warnings, sections, jobs, ...}
// Each runs in a process of its own (QProcess, asynchronous): the window thread never waits; exit 1 (an error found)
// is a normal answer.
#pragma once

#include <QObject>
#include <QProcess>
#include <QVariantMap>

class SetupCheck : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool running READ running NOTIFY changed)
	Q_PROPERTY(QVariantMap result READ result NOTIFY changed)   // the setup check's JSON
	Q_PROPERTY(QString error READ error NOTIFY changed)         // Turkish: why there is no result
	Q_PROPERTY(QString finishedAt READ finishedAt NOTIFY changed)
	Q_PROPERTY(bool routeRunning READ routeRunning NOTIFY routeChanged)
	Q_PROPERTY(QString route READ route NOTIFY routeChanged)    // the route (name or file) the last check was for
	Q_PROPERTY(QVariantMap routeResult READ routeResult NOTIFY routeChanged)
	Q_PROPERTY(QString routeError READ routeError NOTIFY routeChanged)

public:
	explicit SetupCheck(QObject *parent = nullptr);
	~SetupCheck() override;

	bool running() const { return _setup.state() != QProcess::NotRunning; }
	QVariantMap result() const { return _result; }
	QString error() const { return _error; }
	QString finishedAt() const { return _finishedAt; }
	bool routeRunning() const { return _routeProcess.state() != QProcess::NotRunning; }
	QString route() const { return _route; }
	QVariantMap routeResult() const { return _routeResult; }
	QString routeError() const { return _routeError; }

	Q_INVOKABLE void run(const QString &autopilotDir);
	Q_INVOKABLE void checkRoute(const QString &autopilotDir, const QString &route);
	// a check's stdout -> its JSON, or a Turkish reason (public for the tests)
	static QVariantMap parse(const QByteArray &out, const QByteArray &err, QString *error, const QString &what);

signals:
	void changed();
	void routeChanged();
	void routeChecked(const QString &route, bool ok);

private:
	QProcess _setup, _routeProcess;
	QVariantMap _result, _routeResult;
	QString _error, _finishedAt, _route, _routeError;
};
