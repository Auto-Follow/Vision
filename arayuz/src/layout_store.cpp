#include "layout_store.h"

#include <QEvent>

QString LayoutStore::defaultFile()
{
	return QSettings(QSettings::IniFormat, QSettings::UserScope, "Auto-Follow", "arayuz").fileName();
}

LayoutStore::LayoutStore(const QString &file, QObject *parent)
	: QObject(parent), _settings(file.isEmpty() ? defaultFile() : file, QSettings::IniFormat),
	  _writer(new SettingsWriter(_settings.fileName()))
{
	// QSettings would write the file itself in the window thread's next turn: that request is taken here
	_settings.installEventFilter(this);
	_writer->moveToThread(&_thread);
	connect(&_thread, &QThread::finished, _writer, &QObject::deleteLater);
	_thread.setObjectName("layout_file");
	_thread.start();
	_later.setSingleShot(true);
	_later.setInterval(100); // several writes of one change (a view's three splits) make one file write
	_later.setObjectName(QStringLiteral("layout_file_later"));
	connect(&_later, &QTimer::timeout, _writer, &SettingsWriter::sync, Qt::QueuedConnection);
}

LayoutStore::~LayoutStore()
{
	_later.stop();
	_thread.quit();
	_thread.wait();
	_settings.sync(); // what is still unwritten, on closing
}

bool LayoutStore::eventFilter(QObject *watched, QEvent *event)
{
	if (watched == &_settings && event->type() == QEvent::UpdateRequest) {
		_later.start();
		return true;
	}

	return QObject::eventFilter(watched, event);
}

void LayoutStore::changed()
{
	_later.start();
}

void SettingsWriter::sync()
{
	QSettings(_file, QSettings::IniFormat).sync();
	_syncs++;
}

QVariant LayoutStore::read(const QString &key, const QVariant &defaultValue) const
{
	return _settings.value(key, defaultValue);
}

void LayoutStore::write(const QString &key, const QVariant &value)
{
	_settings.setValue(key, value);
	changed();
}

void LayoutStore::resetLayout(const QString &mode)
{
	if (mode.isEmpty()) { return; }

	_settings.remove("layout/" + mode);
	changed();
}
