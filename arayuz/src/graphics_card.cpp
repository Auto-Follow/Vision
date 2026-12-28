#include "graphics_card.h"

#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

GraphicsCard::GraphicsCard(QObject *parent, int againMs) : QObject(parent)
{
	_again.setSingleShot(true);
	_again.setInterval(againMs);
	connect(&_again, &QTimer::timeout, this, &GraphicsCard::run);
	connect(&_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
		[this](int, QProcess::ExitStatus) { take(_process.readAllStandardOutput()); });
}

GraphicsCard::~GraphicsCard()
{
	disconnect(&_process, nullptr, this, nullptr); // ~QProcess says finished when it kills one still running
}

void GraphicsCard::ask(const QString &autopilotDir)
{
	clear();
	_script = autopilotDir + "/tez/sim/ekran_karti.py";

	if (!QFileInfo(_script).isFile()) { return; }

	_tries = TRIES;
	run();
}

void GraphicsCard::clear()
{
	_again.stop();
	_tries = 0;
	tell(QString(), QString(), QString());
}

void GraphicsCard::run()
{
	// one still running is a question from before clear(): its answer would be the old sim's
	if (_process.state() != QProcess::NotRunning) { _again.start(); return; }

	_process.start("python3", {_script, "--json"});
}

void GraphicsCard::take(const QByteArray &out)
{
	if (_tries == 0) { return; }

	const QJsonObject said = QJsonDocument::fromJson(out).object();
	const QString state = said.value("durum").toString();

	if ((state.isEmpty() || state == "bilinmiyor") && --_tries > 0) { _again.start(); return; }

	_tries = 0;

	if (!state.isEmpty()) { tell(state, said.value("kart").toString(), said.value("neden").toString()); }
}

void GraphicsCard::tell(const QString &state, const QString &name, const QString &reason)
{
	if (state == _state && name == _name && reason == _reason) { return; }

	_state = state;
	_name = name;
	_reason = reason;
	emit changed();
}
