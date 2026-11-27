#include "layout_store.h"

QString LayoutStore::defaultFile()
{
	return QSettings(QSettings::IniFormat, QSettings::UserScope, "Auto-Follow", "arayuz").fileName();
}

LayoutStore::LayoutStore(const QString &file, QObject *parent)
	: QObject(parent), _settings(file.isEmpty() ? defaultFile() : file, QSettings::IniFormat)
{
}

QVariant LayoutStore::read(const QString &key, const QVariant &defaultValue) const
{
	return _settings.value(key, defaultValue);
}

void LayoutStore::write(const QString &key, const QVariant &value)
{
	_settings.setValue(key, value);
	_settings.sync();
}

void LayoutStore::resetLayout(const QString &mode)
{
	if (mode.isEmpty()) { return; }

	_settings.remove("layout/" + mode);
	_settings.sync();
}
