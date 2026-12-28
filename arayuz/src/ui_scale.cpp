#include "ui_scale.h"

#include "layout_store.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include <unistd.h>

namespace
{
constexpr char kVariable[] = "QT_SCALE_FACTOR";
constexpr char kReopened[] = "AUTO_FOLLOW_YENIDEN_ACILDI"; // "Uygula" opened this one
constexpr char kRoom[] = "AUTO_FOLLOW_EKRAN"; // "<width>x<height>": the screen's room, from the start before this one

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

int UiScale::largestFor(const QSize &room)
{
	const int wide = room.width() * 100 / kMinWidth, high = (room.height() - kFrameHeight) * 100 / kMinHeight;
	return std::max(50, std::min(wide, high) / 5 * 5);
}

QSize UiScale::roomFor(const QList<QSize> &screens, const QList<QSize> &available)
{
	if (screens.size() < 2) { return available.value(0); }

	QSize room;

	for (int i = 0; i < screens.size(); i++) {
		const QSize one = available.value(i).boundedTo(screens[i] - QSize(kDock, kTopBar));

		if (one.isEmpty()) { continue; } // no window fits it: it decides nothing

		if (room.isEmpty() || largestFor(one) < largestFor(room)) { room = one; }
	}

	return room;
}

QSize UiScale::windowRoom(int screens, const QSizeF &own, const QSizeF &desktop) const
{
	const double points = 100.0 / _choice.percent;
	const QSizeF room = screens > 1 ? own - QSizeF(kDock, kTopBar) * points : desktop;
	return QSize(int(room.width()) - edge(), int(room.height()) - frameHeight());
}

void UiScale::reopenToFit(const Choice &choice, const QSize &room, const QList<QByteArray> &arguments)
{
	// largest: this start came from a reopening and was told its room (never an empty one): it does not reopen again
	if (choice.largest > 0 || room.isEmpty() || choice.source == "ortam" || choice.percent <= largestFor(room)) { return; }

	// the environment as the user had it: prepare() reads it again
	if (choice.setHere && choice.hadVariable) { qputenv(kVariable, choice.variable); }
	else if (choice.setHere) { qunsetenv(kVariable); }

	qputenv(kRoom, QByteArray::number(room.width()) + 'x' + QByteArray::number(room.height()));

	if (choice.reopened) { qputenv(kReopened, "1"); }

	QList<QByteArray> copies = arguments;
	std::vector<char *> list;

	for (QByteArray &a : copies) { list.push_back(a.data()); }

	list.push_back(nullptr);
	execv(QFile::encodeName(QCoreApplication::applicationFilePath()).constData(), list.data());
	qunsetenv(kRoom);
	qunsetenv(kReopened);
	fprintf(stderr, "Arayüz ekrana sığan ölçekle yeniden açılamadı\n");
}

UiScale::Choice UiScale::prepare(int argc, char **argv)
{
	Choice c;
	c.hadVariable = qEnvironmentVariableIsSet(kVariable);
	c.variable = qgetenv(kVariable);
	const QString given = argumentValue(argc, argv, "olcek");
	const double factor = c.variable.toDouble();
	const QList<QByteArray> room = qgetenv(kRoom).split('x');
	qunsetenv(kRoom);
	c.reopened = qEnvironmentVariableIsSet(kReopened);
	qunsetenv(kReopened); // not for the programs the interface starts

	if (!given.isEmpty() && choiceOf(given) == 0) {
		fprintf(stderr, "--olcek şunlardan biri olmalı: 80 90 100 110 125 150 175 200 (verilen: %s); yok sayıldı\n",
			qPrintable(given));
	}

	if (choiceOf(given) > 0) {
		c.percent = choiceOf(given);
		c.source = QStringLiteral("komut");
	} else if (c.hadVariable && factor > 0) {
		c.percent = int(std::lround(factor * 100)); // Qt uses the variable itself; the percent is only shown
		c.selected = c.percent;
		c.source = QStringLiteral("ortam");
		return c;
	} else {
		const QString file = argumentValue(argc, argv, "duzen");
		const int saved = choiceOf(QSettings(file.isEmpty() ? LayoutStore::defaultFile() : file, QSettings::IniFormat)
					   .value("settings/uiScale"));
		c.percent = saved > 0 ? saved : 100;
	}

	c.selected = c.percent;

	if (room.size() == 2 && room[0].toInt() > 0 && room[1].toInt() > 0) {
		c.largest = largestFor(QSize(room[0].toInt(), room[1].toInt()));
		c.percent = std::min(c.percent, c.largest);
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

	qputenv(kReopened, "1");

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
