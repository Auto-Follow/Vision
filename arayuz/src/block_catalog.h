// The block catalogue (open blocks, kararlar K12; m12 spec requirement 13): the fixed texts of the block cards (Turkish
// name, what it does, input and output, options with owner and code place, settings with their limits, metrics with how
// they are computed) live in small YAML files next to the code: Vision config/bloklar/<slot>.yaml, the sim and PX4
// blocks in Autopilot tez/sim/bloklar/ (m06, proposal). The interface reads both folders itself.
//
// No YAML library is installed for C++ and no new package may be added: the files are turned into JSON by the system's
// python3 with PyYAML (python3-yaml 6.0.1, already pinned in Autopilot tez/env/VERSIONS.md for the recorder), in a
// process of its own, so the window never waits. A card with a key the schema does not know is still shown; the key is
// reported (the m12 reader refuses it, the interface only warns). A card's "__order__" keeps the file's order of its
// settings and metrics (a JSON object in Qt is sorted).
#pragma once

#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QVariantMap>

// Starts the system's python3 + PyYAML on these files; its output is {"<file>": <content> | {"__error__": "<why>"}}
// as JSON (also used by the preset list).
void startYamlToJson(QProcess &process, const QStringList &files);

class BlockCatalog : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QVariantMap cards READ cards NOTIFY loaded)        // slot -> card
	Q_PROPERTY(QStringList problems READ problems NOTIFY loaded) // Turkish, one line each
	Q_PROPERTY(bool ready READ ready NOTIFY loaded)

public:
	explicit BlockCatalog(QObject *parent = nullptr);
	~BlockCatalog() override;

	QVariantMap cards() const { return _cards; }
	QStringList problems() const { return _problems; }
	bool ready() const { return _ready; }

	// reads every *.yaml of these folders (missing folders are fine); "loaded" comes when done
	Q_INVOKABLE void load(const QStringList &folders);

	// the cards from the JSON the converter printed ({file: content}); public for the tests
	static QVariantMap cardsFromJson(const QByteArray &json, QStringList *problems);

signals:
	void loaded();

private:
	QProcess _process;
	QVariantMap _cards;
	QStringList _problems, _folders;
	bool _ready{false};
};
