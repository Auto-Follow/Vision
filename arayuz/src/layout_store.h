// Remembers the layout and the choices in one ini file (QSettings; default ~/.config/Auto-Follow/arayuz.ini): the
// last mode, and for every mode on its own ("layout/sim/...", "layout/real/...") which panels are open, the split
// sizes, the front tab of the bottom dock and the chosen gauges. A test run passes its own file, so the user's file is
// never touched by a test.
// The file is written on a thread of its own (spec 14a): a view change wrote it three times on the window thread (each
// a whole-file sync, 10-24 ms together under load). Writes go into the in-memory settings at once (reads see them);
// the file follows 100 ms later from the writer thread, and on closing.
#pragma once

#include <QObject>
#include <QSettings>
#include <QThread>
#include <QTimer>
#include <QVariant>

#include <atomic>

// lives on LayoutStore's writer thread: its own QSettings on the same file writes what any QSettings of this program
// changed in that file (Qt keeps one shared, locked copy of a file per program)
class SettingsWriter : public QObject
{
	Q_OBJECT

public:
	explicit SettingsWriter(const QString &file) : _file(file) {}
	Q_INVOKABLE void sync();
	int syncs() const { return _syncs; }

private:
	QString _file;
	std::atomic<int> _syncs{0};
};

class LayoutStore : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QString file READ file CONSTANT)

public:
	explicit LayoutStore(const QString &file, QObject *parent = nullptr);
	~LayoutStore() override;
	QString file() const { return _settings.fileName(); }

	// the default file: ~/.config/Auto-Follow/arayuz.ini (XDG_CONFIG_HOME is respected)
	static QString defaultFile();

	Q_INVOKABLE QVariant read(const QString &key, const QVariant &defaultValue = QVariant()) const;
	Q_INVOKABLE void write(const QString &key, const QVariant &value);
	Q_INVOKABLE bool has(const QString &key) const { return _settings.contains(key); }
	// "Varsayılan düzene dön": forgets the layout of one mode only (the other mode and the settings stay)
	Q_INVOKABLE void resetLayout(const QString &mode);
	int fileWrites() const { return _writer->syncs(); } // syncs done on the writer thread (tests)

protected:
	bool eventFilter(QObject *watched, QEvent *event) override;

private:
	void changed();

	mutable QSettings _settings;
	QThread _thread;
	SettingsWriter *_writer;
	QTimer _later;
};
