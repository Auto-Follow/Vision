#include "app_settings.h"

#include "layout_store.h"
#include "ui_scale.h"

#include <QDir>
#include <QFileInfo>

AppSettings::AppSettings(const QString &file, const QVariantMap &overrides, QObject *parent)
	: QObject(parent), _store(file.isEmpty() ? LayoutStore::defaultFile() : file, QSettings::IniFormat),
	  _overrides(overrides)
{
}

QVariant AppSettings::defaultValue(const QString &name) const
{
	if (name == "autopilotDir") { return QDir::homePath() + "/Desktop/Projects/Auto-Follow/Autopilot"; }

	if (name == "qgcPath") { return findAppImage("QGroundControl"); }

	if (name == "plotJugglerPath") { return findAppImage("PlotJuggler"); }

	if (name == "mavlinkPort") { return 14445; }

	if (name == "visionStatusPort") { return 5610; }

	if (name == "visionCommandAddress") { return QStringLiteral("127.0.0.1:5611"); }

	if (name == "realVideoPort") { return 5600; }

	if (name == "bridgePort") { return 5613; }  // the PX4 bridge's message (m06 requirement 14; sim only)

	if (name == "bridgeRequestAddress") { return QStringLiteral("127.0.0.1:5612"); } // its request channel

	if (name == "world") { return QStringLiteral("duz_alan"); }

	if (name == "droneModel") { return QStringLiteral("x500_kamera_35_0"); }

	if (name == "terminal") { return QStringLiteral("gnome-terminal"); } // Ubuntu's terminal

	if (name == "visionDir") { return QDir::homePath() + "/Desktop/Projects/Auto-Follow/Vision"; }

	if (name == "chainCommand") { return QStringLiteral("vision_zinciri"); } // the chain's short command (m12)

	// the records' short commands (m06 Adım 45) and their folder (outside every repository)
	if (name == "recordCommand") { return QStringLiteral("sim_kayit"); }

	if (name == "summaryCommand") { return QStringLiteral("sim_ozet"); }

	if (name == "compareCommand") { return QStringLiteral("sim_karsilastir"); }

	if (name == "recordsDir") { return QDir::homePath() + "/auto-follow-kayitlar"; }

	// the sim's helpers the interface starts itself (yb, sim_helpers.h); not on the Ayarlar window: the command line
	// gives the tests' stand-ins
	if (name == "bridgeCommand") { return QStringLiteral("sim_px4_kopru"); }

	if (name == "truthCommand") { return QStringLiteral("sim_kutu_paylas"); }

	if (name == "positionCommand") { return QStringLiteral("sim_konum_paylas"); }

	if (name == "uiScale") { return 100; } // Arayüz ölçeği, percent (ui_scale.h; read again before the window is made)

	return QVariant();
}

QString AppSettings::oldRecordsDir() const
{
	return recordsDir() == defaultValue("recordsDir").toString() ? QDir::homePath() + "/auto_follow_kayitlar" : QString();
}

QVariant AppSettings::value(const QString &name) const
{
	if (_overrides.contains(name)) { return _overrides.value(name); }

	const QVariant saved = _store.value("settings/" + name);
	return saved.isValid() && !saved.toString().isEmpty() ? saved : defaultValue(name);
}

bool AppSettings::needsRestart(const QString &name) const
{
	return name.endsWith("Port") || name == "visionCommandAddress" || name == "bridgeRequestAddress" || name == "world"
	       || name == "droneModel"
	       || name == "visionDir"     // the catalogue and the presets are read when the interface opens
	       || name == "autopilotDir"  // the routes, px4-commander's folder and the SİM blocks too (r5 AY)
	       || name == "uiScale";      // Qt takes the scale only when the application is made
}

QString AppSettings::set(const QString &name, const QVariant &v)
{
	if (!defaultValue(name).isValid() && name != "qgcPath" && name != "plotJugglerPath") {
		return QStringLiteral("Bilinmeyen ayar: %1").arg(name);
	}

	QVariant value = v;

	if (name.endsWith("Port")) {
		bool ok = false;
		const int port = v.toString().trimmed().toInt(&ok);

		if (!ok || port < 1024 || port > 65535) { return QStringLiteral("Port 1024 ile 65535 arasında bir sayı olmalı."); }

		value = port;
	} else if (name == "autopilotDir") {
		const QString dir = expandPath(v.toString().trimmed());

		if (!isAutopilotDir(dir)) { return QStringLiteral("Bu klasörde PX4'ün Makefile'ı ya da tez/sim yok: %1").arg(dir); }

		value = dir;
	} else if (name == "visionDir") {
		const QString dir = expandPath(v.toString().trimmed());

		if (!QDir(dir + "/config").exists()) { return QStringLiteral("Bu klasörde config/ yok (Vision klasörü değil): %1").arg(dir); }

		value = dir;
	} else if (name == "chainCommand" || name == "recordCommand" || name == "summaryCommand" || name == "compareCommand"
		   || name == "bridgeCommand" || name == "truthCommand" || name == "positionCommand") {
		if (v.toString().trimmed().isEmpty()) { return QStringLiteral("Komut boş olamaz."); }

		value = v.toString().trimmed();
	} else if (name == "qgcPath" || name == "plotJugglerPath") {
		const QString path = expandPath(v.toString().trimmed());

		if (!path.isEmpty() && !isExecutableFile(path)) { return QStringLiteral("Dosya yok ya da çalıştırılamıyor: %1").arg(path); }

		value = path;
	} else if (name == "uiScale") {
		value = UiScale::choiceOf(v);

		if (value.toInt() == 0) { return QStringLiteral("Ölçek şunlardan biri olmalı: %80, 90, 100, 110, 125, 150, 175, 200."); }
	} else if (name == "visionCommandAddress" || name == "bridgeRequestAddress") {
		const QStringList parts = v.toString().trimmed().split(':');

		if (parts.size() != 2 || parts[0].isEmpty() || parts[1].toInt() < 1024) {
			return QStringLiteral("Adres <ip>:<port> biçiminde olmalı (ör. %1).").arg(defaultValue(name).toString());
		}

		value = v.toString().trimmed();
	}

	_store.setValue("settings/" + name, value);
	_store.sync();
	emit changed();
	return QString();
}

QString AppSettings::findAppImage(const QString &prefix)
{
	for (const QString &dir : {QDir::homePath() + "/Applications", QDir::homePath() + "/Desktop"}) {
		const QStringList found = QDir(dir).entryList({prefix + "*.AppImage"}, QDir::Files, QDir::Name | QDir::Reversed);

		if (!found.isEmpty()) { return QDir(dir).filePath(found.first()); }
	}

	return QString();
}

bool AppSettings::isAutopilotDir(const QString &path)
{
	const QDir dir(expandPath(path));
	return !path.isEmpty() && dir.exists("Makefile") && QFileInfo(dir.filePath("tez/sim")).isDir();
}

bool AppSettings::isExecutableFile(const QString &path)
{
	const QFileInfo info(expandPath(path));
	return info.isFile() && info.isExecutable();
}

QString AppSettings::shortPath(const QString &path)
{
	const QString home = QDir::homePath();
	return path.startsWith(home + "/") ? "~" + path.mid(home.size()) : path;
}

QString AppSettings::expandPath(const QString &path)
{
	return path.startsWith("~/") ? QDir::homePath() + path.mid(1) : path;
}
