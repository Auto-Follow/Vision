#include "block_catalog.h"

#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>

namespace
{
// prints {"<file>": <content> | {"__error__": "<why>"}} for the files given; -I: nothing of the current folder is loaded.
// A JSON object loses the order of its keys in Qt (QJsonObject sorts them), so the order of a card's settings and
// metrics (and of each option's PX4 parameters) as the file writes them goes along in "__order__" ({"ayarlar": [...],
// "metrikler": [...], "params": {"<option>": [...]}}).
const char *CONVERTER = R"(import json, sys
import yaml
out = {}
for path in sys.argv[1:]:
    try:
        with open(path, encoding="utf-8") as f:
            data = yaml.safe_load(f)
        if isinstance(data, dict):
            order = {k: list(data[k]) for k in ("ayarlar", "metrikler") if isinstance(data.get(k), dict)}
            order["params"] = {o["option"]: list(o["params"]) for o in data.get("options") or []
                               if isinstance(o, dict) and isinstance(o.get("params"), dict) and "option" in o}
            data["__order__"] = order
        out[path] = data
    except Exception as e:
        out[path] = {"__error__": str(e)}
print(json.dumps(out, ensure_ascii=False))
)";

// the top-level keys of a card (m12 spec "Varsayımlar", block catalogue)
const QStringList CARD_KEYS = {"slot", "order", "row", "name", "code_name", "what", "input", "output", "swap", "options",
			       "ayarlar", "metrikler", "__order__"
			      };
}

BlockCatalog::BlockCatalog(QObject *parent) : QObject(parent)
{
	connect(&_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this](int code, QProcess::ExitStatus) {
		QStringList problems;
		_cards = code == 0 ? cardsFromJson(_process.readAllStandardOutput(), &problems) : QVariantMap();

		if (code != 0) {
			problems << QStringLiteral("katalog okunamadı (python3 / PyYAML): %1")
				 .arg(QString::fromUtf8(_process.readAllStandardError()).trimmed().section('\n', -1));
		}

		_problems = problems;
		_ready = true;
		emit loaded();
	});
	connect(&_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
		if (e != QProcess::FailedToStart) { return; }

		_problems = QStringList{QStringLiteral("katalog okunamadı: python3 çalıştırılamadı")};
		_ready = true;
		emit loaded();
	});
}

BlockCatalog::~BlockCatalog()
{
	// task group 12 (yk): ~QProcess (the first member, so destroyed last) kills a reader still running and says
	// finished(); the slot must not run then on the cards and problems already destroyed (as Px4Command, r6 K5)
	disconnect(&_process, nullptr, this, nullptr);
}

void BlockCatalog::load(const QStringList &folders)
{
	_folders = folders;
	QStringList files;

	for (const QString &folder : folders) {
		for (const QString &name : QDir(folder).entryList({"*.yaml"}, QDir::Files, QDir::Name)) { files << QDir(folder).filePath(name); }
	}

	if (files.isEmpty()) {
		_cards.clear();
		_problems = QStringList{QStringLiteral("katalog dosyası yok (%1): kartlarda yalnız canlı değerler").arg(folders.join(", "))};
		_ready = true;
		emit loaded();
		return;
	}

	if (_process.state() != QProcess::NotRunning) { return; }

	startYamlToJson(_process, files);
}

void startYamlToJson(QProcess &process, const QStringList &files)
{
	process.start("python3", QStringList{"-I", "-c", CONVERTER} + files);
}

QVariantMap BlockCatalog::cardsFromJson(const QByteArray &json, QStringList *problems)
{
	QVariantMap cards;
	const QJsonObject all = QJsonDocument::fromJson(json).object();

	for (auto it = all.begin(); it != all.end(); ++it) {
		const QString file = it.key().section('/', -1);
		const QVariantMap card = it.value().toObject().toVariantMap();

		if (card.contains("__error__")) {
			*problems << QStringLiteral("%1: okunamadı (%2)").arg(file, card.value("__error__").toString());
			continue;
		}

		const QString slot = card.value("slot").toString();

		if (slot.isEmpty()) {
			*problems << QStringLiteral("%1: 'slot' yok, kart atlandı").arg(file);
			continue;
		}

		for (const QString &key : card.keys()) {
			if (!CARD_KEYS.contains(key)) { *problems << QStringLiteral("%1: bilinmeyen anahtar '%2'").arg(file, key); }
		}

		cards[slot] = card;
	}

	return cards;
}
