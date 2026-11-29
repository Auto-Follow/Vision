#include "presets.h"

#include "block_catalog.h"

#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QJsonDocument>
#include <QJsonObject>

namespace
{
// the slots a preset sets (m12 requirement 11; the preset's sections have the slots' names)
const QStringList SLOTS = {"kare_kaynagi", "algilayici", "hedef_secici", "pikselden_yon", "bozucu", "gonderici"};
}

PresetList::PresetList(QObject *parent) : QObject(parent)
{
	connect(&_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this](int code, QProcess::ExitStatus) {
		_problems.clear();
		_presets = code == 0 ? tagSources(presetsFromJson(_process.readAllStandardOutput(), &_problems), _gitFolder) : QVariantList();

		if (code != 0) { _problems << QStringLiteral("preset'ler okunamadı (python3 / PyYAML)"); }

		_ready = true;
		emit loaded();
	});
}

void PresetList::load(const QStringList &folders)
{
	_gitFolder = folders.isEmpty() ? QString() : QDir(folders.first()).absolutePath();
	QStringList files;

	for (const QString &folder : folders) {
		for (const QString &name : QDir(folder).entryList({"*.yaml"}, QDir::Files, QDir::Name)) { files << QDir(folder).filePath(name); }
	}

	if (files.isEmpty()) {
		_presets.clear();
		_problems = QStringList{QStringLiteral("preset dosyası yok (%1)").arg(folders.join(", "))};
		_ready = true;
		emit loaded();
		return;
	}

	if (_process.state() == QProcess::NotRunning) { startYamlToJson(_process, files); }
}

QVariantMap PresetList::optionsOf(const QVariantMap &content)
{
	QVariantMap options;

	for (const QString &slot : SLOTS) {
		const QVariant v = content.value(slot);

		// a section with "tur" names the option; one without (bozucu, gonderici: only settings) keeps the slot's one option
		if (v.type() == QVariant::Map) {
			if (v.toMap().contains("tur")) { options[slot] = v.toMap().value("tur").toString(); }
		}
		else if (v.isValid() && !v.isNull()) {
			options[slot] = v.toString();
		}
	}

	return options;
}

QVariantList PresetList::presetsFromJson(const QByteArray &json, QStringList *problems)
{
	QVariantList list;
	const QJsonObject all = QJsonDocument::fromJson(json).object();

	for (auto it = all.begin(); it != all.end(); ++it) {
		const QVariantMap content = it.value().toObject().toVariantMap();
		const QString file = it.key();

		if (content.contains("__error__")) {
			*problems << QStringLiteral("%1: okunamadı (%2)").arg(file.section('/', -1), content.value("__error__").toString());
			continue;
		}

		const QString name = content.value("ad", file.section('/', -1).section('.', 0, 0)).toString();
		list << QVariantMap{{"name", name}, {"file", file}, {"description", content.value("aciklama").toString()},
			{"mode", content.value("kip").toString()}, {"profile", content.value("profil").toString()},
			{"options", optionsOf(content)}};
	}

	std::sort(list.begin(), list.end(), [](const QVariant & a, const QVariant & b) {
		return a.toMap().value("name").toString() < b.toMap().value("name").toString();
	});
	return list;
}

QVariantList PresetList::tagSources(const QVariantList &presets, const QString &gitFolder)
{
	QSet<QString> gitNames;
	QVariantList git, own;

	for (const QVariant &v : presets) {
		QVariantMap p = v.toMap();
		const bool inGit = !gitFolder.isEmpty() && QFileInfo(p.value("file").toString()).absolutePath() == gitFolder;
		p["source"] = inGit ? "git" : "kendi";
		p["label"] = inGit ? QStringLiteral("herkeste aynı") : QStringLiteral("senin");

		if (inGit) {
			gitNames << p.value("name").toString().toLower();
			git << p;
		} else {
			own << p;
		}
	}

	for (QVariant &v : own) {
		QVariantMap p = v.toMap();
		p["hidden"] = gitNames.contains(p.value("name").toString().toLower());
		v = p;
	}

	return git + own;
}

QVariantList PresetList::changes(const QVariantMap &preset, const QVariantMap &packet)
{
	QVariantMap now;

	for (const QVariant &v : packet.value("yuvalar").toList()) {
		now[v.toMap().value("slot").toString()] = v.toMap().value("option").toString();
	}

	QVariantList list;
	const QVariantMap then = preset.value("options").toMap();

	for (const QString &slot : SLOTS) {
		if (!then.contains(slot)) { continue; }

		const QString a = now.value(slot).toString(), b = then.value(slot).toString();

		if (a != b) { list << QVariantMap{{"slot", slot}, {"now", a.isEmpty() ? QStringLiteral("—") : a}, {"then", b}}; }
	}

	return list;
}
