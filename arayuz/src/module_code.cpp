#include "module_code.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>

QVariantMap ModuleCode::filesOf(const QString &autopilotDir) const
{
	QVariantMap out{{"folder", autopilotDir}, {"files", QVariantList()}, {"warning", QString()}};

	if (autopilotDir.trimmed().isEmpty()) {
		out["warning"] = QStringLiteral("Autopilot klasörü verilmemiş (Ayarlar → Autopilot klasörü)");
		return out;
	}

	if (!QFileInfo(autopilotDir).isDir()) {
		out["warning"] = "Autopilot klasörü bulunamadı: " + autopilotDir + " (Ayarlar → Autopilot klasörü)";
		return out;
	}

	const QDir module(autopilotDir + "/" + MODULE);

	if (!module.exists()) {
		out["warning"] = "Kurt'un modül klasörü yok: " + module.path()
				 + " (bu Autopilot'ta Kurt'un kodu birleşmemiş olabilir)";
		return out;
	}

	QStringList names = module.entryList(QDir::Files | QDir::Readable);
	auto source = [](const QString &n) {
		return n.endsWith(".cpp") || n.endsWith(".hpp") || n.endsWith(".h") || n.endsWith(".c");
	};
	std::sort(names.begin(), names.end(), [&source](const QString &a, const QString &b) {
		if (source(a) != source(b)) { return source(a); }

		return a.compare(b, Qt::CaseInsensitive) < 0;
	});
	QVariantList files;

	for (const QString &n : names) { files << QVariantMap{{"name", n}, {"path", QString(MODULE) + "/" + n}}; }

	if (QFileInfo(autopilotDir + "/" + MESSAGE).isFile()) {
		files << QVariantMap{{"name", QFileInfo(MESSAGE).fileName()}, {"path", QString(MESSAGE)}};
	}

	out["files"] = files;
	return out;
}

QVariantMap ModuleCode::read(const QString &autopilotDir, const QString &path) const
{
	QVariantMap out{{"text", QString()}, {"lines", 0}, {"bytes", 0}, {"warning", QString()}};
	const QVariantList files = filesOf(autopilotDir).value("files").toList();
	const bool listed = std::any_of(files.begin(), files.end(), [&path](const QVariant &f) {
		return f.toMap().value("path").toString() == path;
	});

	if (!listed) {
		out["warning"] = "Bu dosya Kurt'un modülünden değil: " + path;
		return out;
	}

	QFile f(autopilotDir + "/" + path);

	if (!f.open(QIODevice::ReadOnly)) {
		out["warning"] = "Dosya okunamadı: " + f.fileName() + " (" + f.errorString() + ")";
		return out;
	}

	if (f.size() > MAX_BYTES) {
		out["warning"] = QStringLiteral("Dosya çok büyük (%1 KB): gösterilmedi").arg(f.size() / 1024);
		return out;
	}

	const QString text = QString::fromUtf8(f.readAll());
	out["text"] = text;
	out["bytes"] = f.size();
	out["lines"] = int(text.count('\n')) + (text.isEmpty() || text.endsWith('\n') ? 0 : 1);
	return out;
}
