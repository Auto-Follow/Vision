// "Arayüz ölçeği" on the Ayarlar page (as QGroundControl's UI Scaling): the whole interface (text, controls, panels,
// pictures) drawn larger or smaller with Qt's own global scale factor, QT_SCALE_FACTOR. Qt reads it once, when the
// application is made, so a new choice is used from the next opening: "Uygula" saves it and opens the interface again
// with the same command line. The sim, PX4, the Vision chain and the recorder are not the interface's: they go on, and
// the new window finds them as every opening does (the process finder).
//
// Which wins: --olcek on the command line, then QT_SCALE_FACTOR in the environment, then the saved setting (default 100).
// The window must fit the screen: a scale that leaves less than kMinWidth × kMinHeight is made smaller when
// the interface opens, to the largest multiple of 5 % that fits. The choice itself stays saved: a larger screen uses it.
// The screen is known only after QGuiApplication, the scale is read by it: when the scale must be smaller, main() starts
// the program again in the same process (execv) before any window is made, with the screen's room in AUTO_FOLLOW_EKRAN.
// With several screens the scale fits the one with the least room, as the window may be moved to it, and the
// smallest window is the same on all of them.
//
// The variable the interface sets for itself is removed once the application is made, so the programs it starts (QGC,
// the terminal of "Simi aç") keep their own size; a QT_SCALE_FACTOR the user gave is left to them as it was.
#pragma once

#include <QObject>
#include <QSize>
#include <QStringList>
#include <QVariantList>

class UiScale : public QObject
{
	Q_OBJECT
	Q_PROPERTY(int applied READ applied CONSTANT)          // the percent this opening is drawn with
	Q_PROPERTY(int selected READ selected CONSTANT)        // the chosen percent (applied is smaller when it does not fit)
	Q_PROPERTY(int largest READ largest CONSTANT)          // the largest percent that fits the screen(s); 0: not known
	Q_PROPERTY(int minWidth READ minWidth CONSTANT)
	Q_PROPERTY(int minHeight READ minHeight CONSTANT)
	Q_PROPERTY(int frameHeight READ frameHeight CONSTANT)  // the room left for the window's title bar, in points
	Q_PROPERTY(int edge READ edge CONSTANT)                // how much smaller than the screen the smallest window stays, in points
	Q_PROPERTY(QString source READ source CONSTANT)        // "ayar", "komut" (--olcek) or "ortam" (QT_SCALE_FACTOR)
	Q_PROPERTY(bool reopened READ reopened CONSTANT)       // "Uygula" opened this one: the same session goes on
	Q_PROPERTY(QVariantList percents READ percents CONSTANT) // the choices of the Ayarlar row

public:
	// the smallest window the interface's layout fits (the ui_fit scenarios), in points; the title bar's room, in pixels
	// (Ubuntu 24.04: 37)
	static constexpr int kMinWidth{1380}, kMinHeight{724}, kFrameHeight{40};
	// pixels: at a fractional scale Qt lets the window grow in steps only (at 150 %: 2, odd sizes), so a smallest width of
	// 1920 asks for 1921 and the window manager does not fit it on 1920
	static constexpr int kEdge{4};
	// pixels: the room left for the panels when there are several screens: Qt then gives each screen whole, without saying
	// where the panels are (Ubuntu 24.04: the dock 66, the top bar 32)
	static constexpr int kDock{72}, kTopBar{32};

	struct Choice {
		int percent{100};  // what is drawn
		int selected{100}; // what was chosen
		int largest{0};    // the largest percent that fits (0: the screen is not known yet, or the scale is the user's)
		QString source{QStringLiteral("ayar")};
		bool setHere{false};     // QT_SCALE_FACTOR was set by prepare() (removed again after the application is made)
		bool hadVariable{false}; // the user's own QT_SCALE_FACTOR before prepare() (given back to the children)
		QByteArray variable;
		bool reopened{false};    // the interface before this one opened it ("Uygula")
	};

	static const QList<int> &choices();
	// a percent of the list, else 0 ("125", 125)
	static int choiceOf(const QVariant &value);

	// The largest percent (a multiple of 5) that leaves kMinWidth × kMinHeight inside room (the screen without its panels,
	// in pixels) below a title bar; never under 50
	static int largestFor(const QSize &room);

	// The room (pixels) the scale must fit: one screen's available part; of several screens the one that fits the least.
	// screens: the whole size of each, available: of each as Qt gives it
	static QSize roomFor(const QList<QSize> &screens, const QList<QSize> &available);

	// After QGuiApplication, before any window: the program starts again in this process when the scale does not fit the
	// screen's room (pixels). Comes back when it fits, or when it could not be started.
	static void reopenToFit(const Choice &choice, const QSize &room, const QList<QByteArray> &arguments);

	// Before QGuiApplication: reads --olcek, QT_SCALE_FACTOR and the saved setting (the --duzen file or the default
	// layout file) and sets QT_SCALE_FACTOR for Qt when the scale does not come from the user's own variable.
	static Choice prepare(int argc, char **argv);

	// After QGuiApplication: gives the environment back as the user had it. restarter: the program "Uygula" starts
	// instead of the interface itself (tests); offscreen: without a restarter nothing is started again.
	UiScale(const Choice &choice, const QString &restarter, bool offscreen, QObject *parent = nullptr);
	~UiScale() override; // the interface is opened again here, when "Uygula" asked for it: after every port is closed

	int applied() const { return _choice.percent; }
	int selected() const { return _choice.selected; }
	int largest() const { return _choice.largest; }
	int minWidth() const { return kMinWidth; }
	int minHeight() const { return kMinHeight; }
	int edge() const { return (kEdge * 100 + _choice.percent - 1) / _choice.percent; }
	int frameHeight() const { return (kFrameHeight * 100 + _choice.percent - 1) / _choice.percent; }
	QString source() const { return _choice.source; }
	bool reopened() const { return _choice.reopened; }
	QVariantList percents() const;

	// The largest window its own screen has room for, in points (below its title bar). screens: how many there are, own:
	// the window's whole screen, desktop: what Qt leaves of all of them together
	Q_INVOKABLE QSize windowRoom(int screens, const QSizeF &own, const QSizeF &desktop) const;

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
