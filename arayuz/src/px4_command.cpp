#include "px4_command.h"

#include "launcher.h"
#include "sim_control.h"

#include <QFileInfo>

Px4Command::Px4Command(const QString &clientDir, int sample, QObject *parent) : QObject(parent), _instance(sample)
{
	const QString path = clientDir + "/px4-commander";

	if (QFileInfo(path).isExecutable()) { _client = path; }

	connect(&_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
	[this](int code, QProcess::ExitStatus status) {
		const QString output = QString::fromUtf8(_process.readAll()).trimmed();
		const QString last = output.isEmpty() ? QString() : ": " + output.section('\n', -1);

		if (status == QProcess::CrashExit) { done("çöktü" + last, 3, false, true); }
		else if (code == 0) { done(QStringLiteral("Tamam"), 1, true, true); }
		else { done(QStringLiteral("Hata (%1)").arg(code) + last, 2, false, true); }
	});
	connect(&_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
		// a crash or a read error ends in finished() as well; only a failed start ends here
		if (error == QProcess::FailedToStart) { done("çalıştırılamadı: " + _process.errorString(), 3, false, false); }
	});
	_process.setProcessChannelMode(QProcess::MergedChannels);
}

Px4Command::~Px4Command()
{
	// task group 12 (r6 K5): ~QProcess (a member, destroyed after _queue) kills a running client and says finished();
	// done() must not run then on members already destroyed. The window is closing: nothing waiting is sent.
	disconnect(&_process, nullptr, this, nullptr);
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

int Px4Command::run(const QString &what)
{
	// only what the buttons send: no free command line from QML
	static const QStringList allowed = {"takeoff", "land", "mode ext1", "mode auto:loiter"};
	const QString name = "commander " + what;

	if (!allowed.contains(what)) {
		emit report("Gönderilmedi: " + name + " (izinli komutlardan değil)", 3);
		return 0;
	}

	if (_client.isEmpty()) {
		_result = "px4-commander bulunamadı, PX4 derlenmemiş olabilir";
		emit resultChanged();
		emit report("Gönderilmedi: " + name + ": " + _result, 3);
		return 0;
	}

	if (running()) {
		if (_queue.size() >= QUEUE_MAX) {
			emit report(QStringLiteral("Gönderilmedi: %1: sırada zaten %2 komut var (önceki komut, %3, bitmedi)")
				    .arg(name).arg(QUEUE_MAX).arg(current()), 3);
			return 0;
		}

		_queue << what;
		emit resultChanged();
		emit report(QStringLiteral("İstek sırada: %1: önceki komut (%2) daha bitmedi, o bitince gider").arg(name, current()), 2);
		return 2;
	}

	start(what);
	return 1;
}

void Px4Command::start(const QString &what)
{
	_current = what;
	_result = commandLine(what) + " …";
	emit resultChanged();
	emit report("İstek: commander " + what + " (" + commandLine(what) + ")", 1);
	_process.start(_client, QStringList{"--instance", QString::number(_instance)} + what.split(' '));
}

void Px4Command::done(const QString &answer, int kind, bool ok, bool started)
{
	const QString what = _current;
	_result = answer;
	emit report("commander " + what + ": px4-commander bitti: " + answer, kind);
	emit finished(what, ok);

	if (started && !_queue.isEmpty() && !_client.isEmpty()) {
		start(_queue.takeFirst());   // the next one, in the order pressed (finished() leaves the process ready to start)
		return;
	}

	// task group 12 (r6 K4): a client that could not be started (PX4's build folder gone while PX4 is rebuilt) will not
	// start for the next one either; starting it again inside errorOccurred() lost one request and kept the next, which
	// went out after a later, unrelated press (AUTO FOLLOW after İniş). What waited is not sent, and each one is said.
	const QString why = started ? QStringLiteral("px4-commander artık bulunamıyor (PX4 kapandı mı?)")
				    : QStringLiteral("px4-commander çalıştırılamadı, sıradaki istek gönderilmedi");

	for (const QString &w : std::as_const(_queue)) { emit report("Gönderilmedi: commander " + w + ": " + why, 3); }

	_queue.clear();
	emit resultChanged();
}

bool Px4Command::openGazebo()
{
	// joins the running sim of this GZ_PARTITION; closing it does not stop the sim. Through an interactive bash in a
	// session of its own (gp): ~/.bashrc's NVIDIA PRIME exports reach the window as they reach the sim; its output is
	// dropped, as PX4's px4-rc.gzsim drops it
	const QString gz = programPath("gz"), setsid = programPath("setsid");

	if (gz.isEmpty() || setsid.isEmpty()) { return false; }

	QProcess window;
	window.setProgram(setsid);
	window.setArguments(SimOpen::gazeboWindowArguments());
	window.setStandardInputFile(QProcess::nullDevice());
	window.setStandardOutputFile(QProcess::nullDevice());
	window.setStandardErrorFile(QProcess::nullDevice());
	return window.startDetached();
}
