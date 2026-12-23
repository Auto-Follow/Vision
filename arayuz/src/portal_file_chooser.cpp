#include "portal_file_chooser.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QGuiApplication>
#include <QRandomGenerator>
#include <QUrl>
#include <QWindow>

namespace
{
const char *SERVICE = "org.freedesktop.portal.Desktop";
const char *OBJECT_PATH = "/org/freedesktop/portal/desktop";
const char *INTERFACE = "org.freedesktop.portal.FileChooser";
}

// Portal filter types: a(sa(us)) = list of (name, list of (kind, pattern)); kind 0 = glob, 1 = MIME type
struct PortalPattern {
	uint kind{0};
	QString pattern;
};
struct PortalFilter {
	QString name;
	QList<PortalPattern> patterns;
};
using PortalFilters = QList<PortalFilter>;
Q_DECLARE_METATYPE(PortalPattern)
Q_DECLARE_METATYPE(PortalFilter)
Q_DECLARE_METATYPE(PortalFilters)

QDBusArgument &operator<<(QDBusArgument &arg, const PortalPattern &d)
{
	arg.beginStructure();
	arg << d.kind << d.pattern;
	arg.endStructure();
	return arg;
}
const QDBusArgument &operator>>(const QDBusArgument &arg, PortalPattern &d)
{
	arg.beginStructure();
	arg >> d.kind >> d.pattern;
	arg.endStructure();
	return arg;
}
QDBusArgument &operator<<(QDBusArgument &arg, const PortalFilter &f)
{
	arg.beginStructure();
	arg << f.name << f.patterns;
	arg.endStructure();
	return arg;
}
const QDBusArgument &operator>>(const QDBusArgument &arg, PortalFilter &f)
{
	arg.beginStructure();
	arg >> f.name >> f.patterns;
	arg.endStructure();
	return arg;
}

PortalFileChooser::PortalFileChooser(QObject *parent) : QObject(parent)
{
	qDBusRegisterMetaType<PortalPattern>();
	qDBusRegisterMetaType<QList<PortalPattern>>();
	qDBusRegisterMetaType<PortalFilter>();
	qDBusRegisterMetaType<PortalFilters>();
}

bool PortalFileChooser::portalAvailable()
{
	QDBusConnection bus = QDBusConnection::sessionBus();

	if (!bus.isConnected()) {
		_status = "Oturum D-Bus'ı yok";
		emit statusChanged();
		return false;
	}

	if (!bus.interface()->isServiceRegistered(SERVICE)) {
		_status = "Masaüstü portalı (xdg-desktop-portal) çalışmıyor";
		emit statusChanged();
		return false;
	}

	QDBusMessage def = QDBusMessage::createMethodCall(SERVICE, OBJECT_PATH, "org.freedesktop.DBus.Introspectable",
				"Introspect");
	const QDBusMessage introspectReply = bus.call(def, QDBus::Block, 3000);
	const QString xml = introspectReply.arguments().value(0).toString();
	const bool hasInterface = xml.contains(QStringLiteral("name=\"%1\"").arg(INTERFACE));
	const bool hasMethod = hasInterface && xml.contains("name=\"OpenFile\"");

	QDBusMessage versionMsg = QDBusMessage::createMethodCall(SERVICE, OBJECT_PATH, "org.freedesktop.DBus.Properties", "Get");
	versionMsg << QString(INTERFACE) << QString("version");
	const QDBusMessage versionReply = bus.call(versionMsg, QDBus::Block, 3000);
	const uint ver = versionReply.arguments().value(0).value<QDBusVariant>().variant().toUInt();

	_status = hasMethod ? QStringLiteral("Portal hazır: FileChooser sürüm %1, OpenFile var").arg(ver)
		 : QStringLiteral("Portal var ama FileChooser/OpenFile yok");
	emit statusChanged();
	return hasMethod;
}

void PortalFileChooser::chooseFile(const QString &heading, const QString &filterName, const QStringList &patterns)
{
	// tests and off-screen runs: never open a window on the user's screen
	if (qEnvironmentVariableIsSet("AUTO_FOLLOW_PORTAL_KAPALI") || QGuiApplication::platformName() == "offscreen") {
		emit error("Dosya penceresi bu çalıştırmada kapalı (AUTO_FOLLOW_PORTAL_KAPALI)");
		return;
	}

	QDBusConnection bus = QDBusConnection::sessionBus();
	const QString token = QStringLiteral("af%1").arg(QRandomGenerator::global()->generate());
	QString senderName = bus.baseService().mid(1); // ":1.42" -> "1_42"
	senderName.replace('.', '_');
	const QString requestPath = QStringLiteral("%1/request/%2/%3").arg(OBJECT_PATH, senderName, token);

	if (!_pendingPath.isEmpty()) {
		bus.disconnect(SERVICE, _pendingPath, "org.freedesktop.portal.Request", "Response", this,
			       SLOT(replyArrived(uint, QVariantMap)));
	}

	_pendingPath = requestPath;
	bus.connect(SERVICE, requestPath, "org.freedesktop.portal.Request", "Response", this,
		    SLOT(replyArrived(uint, QVariantMap)));

	PortalFilters filters;
	PortalFilter wanted{filterName, {}};

	for (const QString &p : patterns) { wanted.patterns << PortalPattern{0, p}; }

	filters << wanted
		  << PortalFilter{"Bütün dosyalar", {{0, "*"}}};

	QVariantMap options;
	options["handle_token"] = token;
	options["modal"] = true;
	options["multiple"] = false;
	options["accept_label"] = QStringLiteral("Seç");
	options["filters"] = QVariant::fromValue(filters);
	options["current_filter"] = QVariant::fromValue(filters.first());

	// Parent window: "x11:<id>" under X11; under native Wayland Qt 5 cannot export a handle, so none is given.
	QString parentWindow;
	const auto windows = QGuiApplication::topLevelWindows();

	if (QGuiApplication::platformName() == "xcb" && !windows.isEmpty()) {
		parentWindow = QStringLiteral("x11:%1").arg(windows.first()->winId(), 0, 16);
	}

	QDBusMessage callMsg = QDBusMessage::createMethodCall(SERVICE, OBJECT_PATH, INTERFACE, "OpenFile");
	callMsg << parentWindow << heading << options;
	auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(callMsg), this);
	connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher * w) {
		QDBusPendingReply<QDBusObjectPath> reply = *w;

		if (reply.isError()) { emit error("Dosya penceresi açılamadı: " + reply.error().message()); }

		w->deleteLater();
	});
}

void PortalFileChooser::replyArrived(uint reply, const QVariantMap &results)
{
	if (reply != 0) { // 1 = cancelled by the user, 2 = other end
		emit cancelled();
		return;
	}

	const QStringList uris = results.value("uris").toStringList();

	if (uris.isEmpty()) {
		emit cancelled();
		return;
	}

	emit fileChosen(QUrl(uris.first()).toLocalFile());
}
