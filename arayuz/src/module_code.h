// "Kodu aç" on the Takip modu card (kurtk, 05.12): the files of Kurt's PX4 module, to read inside the interface. His
// folder src/modules/auto_follow/ (every file, sources first) and the message of his status, msg/AutoFollowStatus.msg,
// of an Autopilot folder. Only read, never written: the window shows them read only (his code is not changed here,
// Ahmet 27.11), and only these files can be read through this class.
#pragma once

#include <QObject>
#include <QVariantMap>

class ModuleCode : public QObject
{
	Q_OBJECT

public:
	static constexpr qint64 MAX_BYTES = 2 * 1024 * 1024; // a larger file is not shown (his are ~10-40 KB)
	static constexpr const char *MODULE = "src/modules/auto_follow";
	static constexpr const char *MESSAGE = "msg/AutoFollowStatus.msg";

	using QObject::QObject;

	// {folder: <Autopilot>, files: [{name, path (relative to the folder)}], warning: Turkish, "" = none}
	Q_INVOKABLE QVariantMap filesOf(const QString &autopilotDir) const;
	// {text, lines, bytes, warning}: one of filesOf()'s files; any other path is refused
	Q_INVOKABLE QVariantMap read(const QString &autopilotDir, const QString &path) const;
};
