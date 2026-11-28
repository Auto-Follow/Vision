#include "model_check.h"

#include <QFile>
#include <QFileInfo>

QString ModelCheck::check(const QString &path, bool sim)
{
	const QFileInfo info(path);
	const QString ext = info.suffix().toLower();

	if (ext == "hef") {
		return sim ? QStringLiteral(".hef Hailo'nun biçimi: yalnız Pi'de çalışır, simde .onnx ya da .pt seçin") : QString();
	}

	if (ext != "onnx" && ext != "pt") { return QStringLiteral("Model dosyası değil (.onnx ya da .pt olmalı): %1").arg(info.fileName()); }

	QFile f(path);

	if (!f.open(QIODevice::ReadOnly)) { return QStringLiteral("Dosya okunamıyor: %1").arg(info.fileName()); }

	const QByteArray head = f.read(4);

	if (ext == "pt" && !head.startsWith(QByteArray("PK\x03\x04", 4))) {
		return QStringLiteral("Bu .pt dosyası PyTorch'un zip biçiminde değil (bozuk ya da yanlış dosya)");
	}

	if (ext == "onnx" && (head.isEmpty() || uchar(head[0]) != 0x08)) {
		return QStringLiteral("Bu .onnx dosyası ONNX biçiminde başlamıyor (bozuk ya da yanlış dosya)");
	}

	return QString();
}
