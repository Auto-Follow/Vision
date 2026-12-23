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

		// r5 P: a load asked while the reader ran (Farklı kaydet's new file) is read now, not dropped
		if (_again) {
			_again = false;
			load(_folders);
		}
	});
	// r5 P: a preset written or removed in a preset folder (Kaydet, Farklı kaydet, by hand) shows in the list
	_settle.setSingleShot(true);
	_settle.setInterval(300);
	connect(&_settle, &QTimer::timeout, this, [this] { load(_folders); });
	connect(&_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { _settle.start(); });
	connect(&_watcher, &QFileSystemWatcher::fileChanged, this, [this] { _settle.start(); });
}

PresetList::~PresetList()
{
	// task group 12 (yk): ~QProcess (the first member, so destroyed last) kills a reader still running and says
	// finished(); the slot must not run then on the list, the folders and the watcher already destroyed, nor start
	// python3 again for a load asked while it read (as Px4Command, r6 K5)
	disconnect(&_process, nullptr, this, nullptr);
}

void PresetList::load(const QStringList &folders)
{
	_folders = folders;
	_gitFolder = folders.isEmpty() ? QString() : QDir(folders.first()).absolutePath();
	QStringList files;

	QSet<QString> ownNames; // one's own preset of the same name in two folders: the first folder's (as the chain)

	for (const QString &folder : folders) {
		if (QFileInfo(folder).isDir() && !_watcher.directories().contains(folder)) { _watcher.addPath(folder); }

		for (const QString &name : QDir(folder).entryList({"*.yaml"}, QDir::Files, QDir::Name)) {
			if (folder != folders.first()) {
				if (ownNames.contains(name)) { continue; }

				ownNames << name;
			}

			files << QDir(folder).filePath(name);

			if (!_watcher.files().contains(files.last())) { _watcher.addPath(files.last()); } // a preset written over
		}
	}

	if (files.isEmpty()) {
		_presets.clear();
		_problems = QStringList{QStringLiteral("preset dosyası yok (%1)").arg(folders.join(", "))};
		_ready = true;
		emit loaded();
		return;
	}

	if (_process.state() == QProcess::NotRunning) { startYamlToJson(_process, files); }
	else { _again = true; }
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

QVariantMap PresetList::modelsOf(const QVariantMap &content)
{
	QVariantMap models;

	for (const QString &slot : SLOTS) {
		const QString model = content.value(slot).toMap().value("model").toString();

		if (!model.isEmpty()) { models[slot] = QFileInfo(model).fileName(); }
	}

	return models;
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
			{"options", optionsOf(content)}, {"models", modelsOf(content)}};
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
		p["label"] = inGit ? QStringLiteral("ortak") : QStringLiteral("kişisel");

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
	QVariantMap now, nowFile;

	for (const QVariant &v : packet.value("yuvalar").toList()) {
		const QString slot = v.toMap().value("slot").toString();
		now[slot] = v.toMap().value("option").toString();
		// the running block's file: the status's name "yolov8s_384x640.onnx@<sha>" (or a path)
		nowFile[slot] = QFileInfo(v.toMap().value("name").toString().section('@', 0, 0)).fileName();
	}

	QVariantList list;
	const QVariantMap then = preset.value("options").toMap(), thenModel = preset.value("models").toMap();

	for (const QString &slot : SLOTS) {
		if (!then.contains(slot)) { continue; }

		const QString a = now.value(slot).toString(), b = then.value(slot).toString();

		if (a != b) {
			list << QVariantMap{{"slot", slot}, {"now", a.isEmpty() ? QStringLiteral("—") : a}, {"then", b}};
		} else if (thenModel.contains(slot) && thenModel.value(slot) != nowFile.value(slot)) {
			// r5 PR: the same kind with another model file is a change too (coco_onnx -> v02_onnx)
			const QString f = nowFile.value(slot).toString();
			list << QVariantMap{{"slot", slot}, {"now", f.isEmpty() ? QStringLiteral("—") : f}, {"then", thenModel.value(slot)}};
		}
	}

	return list;
}
