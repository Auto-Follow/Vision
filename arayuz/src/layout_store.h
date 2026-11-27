// Remembers the layout and the choices in one ini file (QSettings; default ~/.config/Auto-Follow/arayuz.ini): the
// last mode, and for every mode on its own ("layout/sim/...", "layout/real/...") which panels are open, the split
// sizes, the front tab of the bottom dock and the chosen gauges. A test run passes its own file, so the user's file is
// never touched by a test.
#pragma once

#include <QObject>
#include <QSettings>
#include <QVariant>

class LayoutStore : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QString file READ file CONSTANT)

public:
	explicit LayoutStore(const QString &file, QObject *parent = nullptr);
	QString file() const { return _settings.fileName(); }

	// the default file: ~/.config/Auto-Follow/arayuz.ini (XDG_CONFIG_HOME is respected)
	static QString defaultFile();

	Q_INVOKABLE QVariant read(const QString &key, const QVariant &defaultValue = QVariant()) const;
	Q_INVOKABLE void write(const QString &key, const QVariant &value);
	Q_INVOKABLE bool has(const QString &key) const { return _settings.contains(key); }
	// "Varsayılan düzene dön": forgets the layout of one mode only (the other mode and the settings stay)
	Q_INVOKABLE void resetLayout(const QString &mode);

private:
	mutable QSettings _settings;
};
