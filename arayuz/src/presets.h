// The presets of the pipeline (open blocks, design §4.7): small YAML files naming an option for every slot (the
// Vision chain's "tarif"; Vision config/tarifler/ in git, everybody's own in ~/auto-follow-kayitlar/tarifler/, the ones of before in ~/auto_follow_kayitlar/tarifler/). Choosing
// one first shows what changes (slot, now, then); starting the chain with it is "vision_zinciri <preset>". Read with the
// same python3 + PyYAML converter as the block catalogue, in a process of its own.
#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class PresetList : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QVariantList presets READ presets NOTIFY loaded) // [{name, file, description, mode, profile, options}]
	Q_PROPERTY(QStringList problems READ problems NOTIFY loaded)
	Q_PROPERTY(bool ready READ ready NOTIFY loaded)

public:
	explicit PresetList(QObject *parent = nullptr);
	~PresetList() override;

	QVariantList presets() const { return _presets; }
	QStringList problems() const { return _problems; }
	bool ready() const { return _ready; }

	Q_INVOKABLE void load(const QStringList &folders);
	Q_INVOKABLE void reload() { load(_folders); }   // after Kaydet / Farklı kaydet (r5 P)
	// spec 12 (Vision m12 §31, y7): "git" (herkeste aynı) or "kendi" (senin); an own preset with the name of a git one is
	// "hidden" (the name opens git's); git's first, then one's own, by name
	static QVariantList tagSources(const QVariantList &presets, const QString &gitFolder);

	// the presets from the converter's JSON; public for the tests
	static QVariantList presetsFromJson(const QByteArray &json, QStringList *problems);
	// slot -> option of a preset ("algilayici: {tur: opencv_onnx, ...}" or "hedef_secici: en_guvenli")
	static QVariantMap optionsOf(const QVariantMap &content);
	// slot -> the model's file name of a preset (algilayici: {model: ~/auto-follow-modeller/v0.2_384x640.onnx})
	static QVariantMap modelsOf(const QVariantMap &content);
	// what choosing the preset changes against the running chain (status version 2): [{slot, now, then}]
	Q_INVOKABLE static QVariantList changes(const QVariantMap &preset, const QVariantMap &packet);

signals:
	void loaded();

private:
	QProcess _process;
	QVariantList _presets;
	QStringList _problems;
	QString _gitFolder;     // the first folder: the presets in git ("herkeste aynı"); the others are one's own ("senin")
	QStringList _folders;
	QFileSystemWatcher _watcher; // the folders and their files: a new or rewritten preset is read again (r5 P)
	QTimer _settle;
	bool _ready{false}, _again{false};
};
