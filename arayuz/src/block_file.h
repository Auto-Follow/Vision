// "Kendi .py dosyam…" (spec 12; Vision m12 §27–29, y7): the header of a block file (YAZAN, NE_YAPAR, AYARLAR with their
// limits) read WITHOUT running the file, by the chain's own reader (vision.zincir.blok_dosyasi.baslik_oku: Python's ast,
// literal values only) in a process of its own: the window thread never waits for it. The Vision folder's .venv is
// used when it is there (the reader imports numpy), else python3.
// Per file (spec 14e): every file keeps its own card, reading or error, so reading one's own file never takes the
// running file block's card (its sliders) away. file / card / error / running are those of the file asked last.
#pragma once

#include <QHash>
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
	Q_PROPERTY(int revision READ revision NOTIFY changed)  // bumps on every change: a binding on cardOf() reads it too

public:
	explicit BlockFileReader(QObject *parent = nullptr);

	bool running() const { return readingOf(_file); }
	QString file() const { return _file; }
	QVariantMap card() const { return cardOf(_file); }
	QString error() const { return errorOf(_file); }
	int revision() const { return _revision; }

	Q_INVOKABLE void read(const QString &file, const QString &visionDir);
	Q_INVOKABLE void clear(); // every file's card
	Q_INVOKABLE QVariantMap cardOf(const QString &file) const;
	Q_INVOKABLE QString errorOf(const QString &file) const;
	Q_INVOKABLE bool readingOf(const QString &file) const;
	// the reader's output (one JSON line) -> card or error; public for the tests
	static QVariantMap parse(const QByteArray &output, QString *error);
	static QString python(const QString &visionDir);

signals:
	void changed();

private:
	struct Entry {
		QProcess *process{nullptr}; // while it reads; owned by this object
		QVariantMap card;
		QString error;
	};

	void finished(const QString &file, QProcess *process);
	void bump();

	QHash<QString, Entry> _files;
	QString _file;
	int _revision{0};
};
