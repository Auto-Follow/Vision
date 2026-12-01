// "Arayüz ölçeği" on the Ayarlar page (as QGroundControl's UI Scaling): the whole interface (text, controls, panels,
// pictures) drawn larger or smaller with Qt's own global scale factor, QT_SCALE_FACTOR. Qt reads it once, when the
// application is made, so a new choice is used from the next opening: "Uygula" saves it and opens the interface again
// with the same command line. The sim, PX4, the Vision chain and the recorder are not the interface's: they go on, and
// the new window finds them as every opening does (the process finder).
//
// Which wins: --olcek on the command line, then QT_SCALE_FACTOR in the environment, then the saved setting (default 100).
// The variable the interface sets for itself is removed once the application is made, so the programs it starts (QGC,
// the terminal of "Simi aç") keep their own size; a QT_SCALE_FACTOR the user gave is left to them as it was.
#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>

class UiScale : public QObject
{
	Q_OBJECT
	Q_PROPERTY(int applied READ applied CONSTANT)          // the percent this opening is drawn with
	Q_PROPERTY(QString source READ source CONSTANT)        // "ayar", "komut" (--olcek) or "ortam" (QT_SCALE_FACTOR)
	Q_PROPERTY(QVariantList percents READ percents CONSTANT) // the choices of the Ayarlar row

public:
	struct Choice {
		int percent{100};
		QString source{QStringLiteral("ayar")};
		bool setHere{false};     // QT_SCALE_FACTOR was set by prepare() (removed again after the application is made)
		bool hadVariable{false}; // the user's own QT_SCALE_FACTOR before prepare() (given back to the children)
		QByteArray variable;
	};

	static const QList<int> &choices();
	// a percent of the list, else 0 ("125", 125)
	static int choiceOf(const QVariant &value);

	// Before QGuiApplication: reads --olcek, QT_SCALE_FACTOR and the saved setting (the --duzen file or the default
	// layout file) and sets QT_SCALE_FACTOR for Qt when the scale does not come from the user's own variable.
	static Choice prepare(int argc, char **argv);

	// After QGuiApplication: gives the environment back as the user had it. restarter: the program "Uygula" starts
	// instead of the interface itself (tests); offscreen: without a restarter nothing is started again.
	UiScale(const Choice &choice, const QString &restarter, bool offscreen, QObject *parent = nullptr);
	~UiScale() override; // the interface is opened again here, when "Uygula" asked for it: after every port is closed

	int applied() const { return _choice.percent; }
	QString source() const { return _choice.source; }
	QVariantList percents() const;

	// Asks for the interface to be opened again when it closes; the caller then closes the window. Returns a Turkish
	// reason when it cannot be done (nothing is asked then).
	Q_INVOKABLE QString restart();
	// QT_SCALE_FACTOR as the programs the interface starts get it (empty when not set)
	Q_INVOKABLE QString childEnvironment() const;

private:
	Choice _choice;
	QString _program;
	QStringList _arguments;
	QString _workDir;
	bool _offscreen;
	bool _restart{false};
};
