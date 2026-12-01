#include "ui_scale.h"

#include "layout_store.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>

#include <cmath>
#include <cstdio>
#include <cstring>

namespace
{
constexpr char kVariable[] = "QT_SCALE_FACTOR";

// The value of "--name value" or "--name=value" (QCommandLineParser's forms); empty when not given
QString argumentValue(int argc, char **argv, const char *name)
{
	const QByteArray flag = QByteArray("--") + name, joined = flag + "=";

	for (int i = 1; i < argc; i++) {
		if (flag == argv[i] && i + 1 < argc) { return QString::fromLocal8Bit(argv[i + 1]); }

		if (std::strncmp(argv[i], joined.constData(), joined.size()) == 0) {
			return QString::fromLocal8Bit(argv[i] + joined.size());
		}
	}

	return QString();
}
}

const QList<int> &UiScale::choices()
{
	static const QList<int> list{80, 90, 100, 110, 125, 150, 175, 200};
	return list;
}

int UiScale::choiceOf(const QVariant &value)
{
	bool ok = false;
	const int percent = value.toString().trimmed().toInt(&ok);
	return ok && choices().contains(percent) ? percent : 0;
}

UiScale::Choice UiScale::prepare(int argc, char **argv)
{
	Choice c;
	c.hadVariable = qEnvironmentVariableIsSet(kVariable);
	c.variable = qgetenv(kVariable);
	const QString given = argumentValue(argc, argv, "olcek");
	const double factor = c.variable.toDouble();

	if (!given.isEmpty() && choiceOf(given) == 0) {
		fprintf(stderr, "--olcek şunlardan biri olmalı: 80 90 100 110 125 150 175 200 (verilen: %s); yok sayıldı\n",
			qPrintable(given));
	}

	if (choiceOf(given) > 0) {
		c.percent = choiceOf(given);
		c.source = QStringLiteral("komut");
	} else if (c.hadVariable && factor > 0) {
		c.percent = int(std::lround(factor * 100)); // Qt uses the variable itself; the percent is only shown
		c.source = QStringLiteral("ortam");
		return c;
	} else {
		const QString file = argumentValue(argc, argv, "duzen");
		const int saved = choiceOf(QSettings(file.isEmpty() ? LayoutStore::defaultFile() : file, QSettings::IniFormat)
					   .value("settings/uiScale"));
		c.percent = saved > 0 ? saved : 100;
	}

	if (c.percent != 100 || c.hadVariable) { // a variable of the user's that is not a number is not left to Qt either
		qputenv(kVariable, QByteArray::number(c.percent / 100.0));
		c.setHere = true;
	}

	return c;
}

UiScale::UiScale(const Choice &choice, const QString &restarter, bool offscreen, QObject *parent)
	: QObject(parent), _choice(choice),
	  _program(restarter.isEmpty() ? QCoreApplication::applicationFilePath() : restarter),
	  _arguments(QCoreApplication::arguments().mid(1)), _workDir(QDir::currentPath()),
	  _offscreen(offscreen && restarter.isEmpty())
{
	if (!_choice.setHere) { return; }

	if (_choice.hadVariable) { qputenv(kVariable, _choice.variable); }
	else { qunsetenv(kVariable); }
}

UiScale::~UiScale()
{
	if (!_restart) { return; }

	if (!QProcess::startDetached(_program, _arguments, _workDir)) {
		fprintf(stderr, "Arayüz yeniden açılamadı: %s\n", qPrintable(_program));
	}
}

QVariantList UiScale::percents() const
{
	QVariantList list;

	for (int p : choices()) { list << p; }

	return list;
}

QString UiScale::restart()
{
	if (_offscreen) { return QStringLiteral("Ekran dışında çalışan arayüz yeniden açılmaz."); }

	const QFileInfo program(_program);

	if (!program.isFile() || !program.isExecutable()) {
		return QStringLiteral("Arayüzün programı bulunamadı, yeniden açılamaz: %1").arg(_program);
	}

	_restart = true;
	return QString();
}

QString UiScale::childEnvironment() const
{
	return qEnvironmentVariable(kVariable);
}
