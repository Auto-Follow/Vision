// Which graphics card draws the sim (m06 "ekran kartı"): on 27.12.2026 a laptop's strong card disappeared, the sim went
// on at 0.7 of real time on the weak one and nothing said so. Asked of m06's own program when the sim opens:
//   python3 <Autopilot>/tez/sim/ekran_karti.py --json      → {kart, durum: iyi | zayif | yazilim | bilinmiyor, neden}
// Gazebo writes the card's name a moment after it opens, so "bilinmiyor" is asked again a few times before it is told.
// An Autopilot from before the program: nothing is told.
#pragma once

#include <QObject>
#include <QProcess>
#include <QTimer>

class GraphicsCard : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QString state READ state NOTIFY changed)   // "iyi", "zayif", "yazilim", "bilinmiyor"; empty: nothing to tell
	Q_PROPERTY(QString name READ name NOTIFY changed)     // empty: not known
	Q_PROPERTY(QString reason READ reason NOTIFY changed) // Turkish

public:
	explicit GraphicsCard(QObject *parent = nullptr, int againMs = 3000);
	~GraphicsCard() override;

	QString state() const { return _state; }
	QString name() const { return _name; }
	QString reason() const { return _reason; }

	Q_INVOKABLE void ask(const QString &autopilotDir); // the sim opened
	Q_INVOKABLE void clear();                          // the sim closed: an answer still on its way is dropped

signals:
	void changed();

private:
	static constexpr int TRIES = 10;

	void run();
	void take(const QByteArray &out);
	void tell(const QString &state, const QString &name, const QString &reason);

	QProcess _process;
	QTimer _again;
	QString _script, _state, _name, _reason;
	int _tries{0}; // left; 0: not asking
};
