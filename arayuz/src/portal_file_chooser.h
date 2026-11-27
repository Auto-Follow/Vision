// Ubuntu's own "Open file" window through the desktop portal (org.freedesktop.portal.FileChooser.OpenFile),
// called with QtDBus: no extra package and the window looks like Ubuntu's Files. The answer arrives later as the
// Response signal of a request object; the signal is subscribed before the call so it cannot be missed.
// portalVarMi() only reads the portal's description and version; it never opens a window.
#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

class PortalFileChooser : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QString status READ status NOTIFY statusChanged)

public:
	explicit PortalFileChooser(QObject *parent = nullptr);
	QString status() const { return _status; }

	Q_INVOKABLE bool portalAvailable();             // read only: service, interface, OpenFile method, version
	// Opens Ubuntu's file window (never in an off-screen run): filterName + glob patterns, then "all files".
	Q_INVOKABLE void chooseFile(const QString &heading, const QString &filterName, const QStringList &patterns);

signals:
	void fileChosen(const QString &path);
	void cancelled();
	void error(const QString &msg);
	void statusChanged();

private slots:
	void replyArrived(uint reply, const QVariantMap &results);

private:
	QString _status;
	QString _pendingPath; // request object path we are waiting on
};
