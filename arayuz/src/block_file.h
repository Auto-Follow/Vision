// "Kendi .py dosyam…" (spec 12; Vision m12 §27–29, y7): the header of a block file (YAZAN, NE_YAPAR, AYARLAR with their
// limits) read WITHOUT running the file, by the chain's own reader (vision.zincir.blok_dosyasi.baslik_oku: Python's ast,
// literal values only) in a process of its own: the window thread never waits for it. The Vision folder's .venv is
// used when it is there (the reader imports numpy), else python3.
#pragma once

#include <QObject>
#include <QProcess>
#include <QVariantMap>

class BlockFileReader : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool running READ running NOTIFY changed)
	Q_PROPERTY(QString file READ file NOTIFY changed)
	Q_PROPERTY(QVariantMap card READ card NOTIFY changed)   // {yazan, ne_yapar, ayarlar: {ad: {varsayilan, en_az, en_cok, adim}}}
	Q_PROPERTY(QString error READ error NOTIFY changed)    // Turkish: the reader's reason, or why it could not run

public:
	explicit BlockFileReader(QObject *parent = nullptr);

	bool running() const { return _process.state() != QProcess::NotRunning; }
	QString file() const { return _file; }
	QVariantMap card() const { return _card; }
	QString error() const { return _error; }

	Q_INVOKABLE void read(const QString &file, const QString &visionDir);
	Q_INVOKABLE void clear();
	// the reader's output (one JSON line) -> card or error; public for the tests
	static QVariantMap parse(const QByteArray &output, QString *error);
	static QString python(const QString &visionDir);

signals:
	void changed();

private:
	QProcess _process;
	QString _file, _error;
	QVariantMap _card;
};
