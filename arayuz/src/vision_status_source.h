// What the Vision chain tells about every frame it worked on: one JSON datagram per frame on UDP (127.0.0.1:5610 in
// the sim; in real flight the ground computer's address, m24). Fields as p1's prototype sends them (zincir.py):
// t_kare, sira, kip, kutular [[u0, v0, u1, v1, guven], ...] in full-size pixels, secilen, yon [x, y, z] (body FRD),
// hedef_var, karar, seq, sureler {algila_ms, sec_ms, yon_ms}, yas_ms, bloklar {algilayici, hedef_secici,
// pikselden_yon}, hata. The interface only reads it; a missing field is shown as unknown, never guessed.
#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class QUdpSocket;

class VisionStatusSource : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool live READ live NOTIFY statusChanged)              // a datagram in the last 1.5 s
	Q_PROPERTY(bool portOpen READ portOpen CONSTANT)
	Q_PROPERTY(int port READ port CONSTANT)
	Q_PROPERTY(double frameRate READ frameRate NOTIFY statusChanged)      // [frames/s] worked on by the chain
	Q_PROPERTY(double detectMs READ detectMs NOTIFY frameChanged)       // [ms] detector time of the newest frame
	Q_PROPERTY(double ageMs READ ageMs NOTIFY frameChanged)             // [ms] age of the direction when sent
	Q_PROPERTY(bool targetSeen READ targetSeen NOTIFY frameChanged)
	Q_PROPERTY(QString mode READ mode NOTIFY frameChanged)                // "golge" (sends nothing) or "etkin"
	Q_PROPERTY(QVariantList boxes READ boxes NOTIFY frameChanged)
	Q_PROPERTY(int selected READ selected NOTIFY frameChanged)            // index in kutular, -1 = none
	Q_PROPERTY(double bestConfidence READ bestConfidence NOTIFY frameChanged)   // [0-1] of the chosen box (or the best)
	Q_PROPERTY(QVariantList direction READ direction NOTIFY frameChanged)           // [x, y, z] or empty
	Q_PROPERTY(QVariantMap blocks READ blocks NOTIFY frameChanged)
	Q_PROPERTY(QString error READ error NOTIFY frameChanged)

public:
	explicit VisionStatusSource(int port, QObject *parent = nullptr);

	bool live() const { return _live; }
	bool portOpen() const { return _portOpen; }
	int port() const { return _port; }
	double frameRate() const { return _frameRate; }
	double detectMs() const { return _detectMs; }
	double ageMs() const { return _ageMs; }
	bool targetSeen() const { return _targetSeen; }
	QString mode() const { return _mode; }
	QVariantList boxes() const { return _boxes; }
	int selected() const { return _selected; }
	double bestConfidence() const { return _bestConfidence; }
	QVariantList direction() const { return _direction; }
	QVariantMap blocks() const { return _blocks; }
	QString error() const { return _error; }

signals:
	void statusChanged();
	void frameChanged();

private:
	void read();
	void refresh();

	int _port;
	QUdpSocket *_socket;
	bool _portOpen{false};
	QTimer _timer;
	double _lastMs{0};
	int _counter{0};
	double _prevMs{0};

	bool _live{false}, _targetSeen{false};
	double _frameRate{0}, _detectMs{0}, _ageMs{0}, _bestConfidence{0};
	QString _mode, _error;
	QVariantList _boxes, _direction;
	QVariantMap _blocks;
	int _selected{-1};
};
