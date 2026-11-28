// "Model yükle…"'s check before any request goes (spec requirement 7): the extension and the first bytes. An .onnx file
// begins with ONNX's protobuf field 1 (ir_version, byte 0x08), a .pt file is a zip ("PK\3\4"); .hef is Hailo's (Pi only),
// refused in the sim. The last word is the chain's own check in a process of its own (m08); the interface never opens
// or runs a model.
#pragma once

#include <QObject>
#include <QString>

class ModelCheck : public QObject
{
	Q_OBJECT

public:
	using QObject::QObject;

	// empty when it may be sent, else the Turkish reason
	Q_INVOKABLE static QString check(const QString &path, bool sim);
};
