#include "px4_params.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <cmath>

namespace
{
QString withoutColours(const QString &text)
{
	static const QRegularExpression colour("\x1b\\[[0-9;]*m");
	QString out = text;
	return out.remove(colour);
}
}

Px4Params::Px4Params(int timeoutMs, QObject *parent) : QObject(parent), _timeoutMs(timeoutMs)
{
	_process.setProcessChannelMode(QProcess::MergedChannels);
	_timer.setSingleShot(true);
	connect(&_timer, &QTimer::timeout, this, [this] {
		_timedOut = true;
		_process.kill(); // ends in finished() (a crash exit)
	});
	connect(&_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
	[this](int code, QProcess::ExitStatus status) { finished(code, status == QProcess::CrashExit); });
	connect(&_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
		// a crash or a kill ends in finished() as well; only a failed start ends here
		if (error == QProcess::FailedToStart) { finished(-1, true); }
	});
}

Px4Params::~Px4Params()
{
	// as Px4Command (r6 K5): ~QProcess kills a running client and says finished(); nothing may run on this then
	disconnect(&_process, nullptr, this, nullptr);
	disconnect(&_timer, nullptr, this, nullptr);
}

QVariantMap Px4Params::parseShow(const QString &output)
{
	// PX4 v1.17.0 param.cpp do_show_print: "%c %c %s [%d,%d] : " then "%ld" or "%4.4f"
	static const QRegularExpression line("^(.) (.) ([A-Z0-9_]+) \\[-?\\d+,-?\\d+\\] : (\\S+)\\s*$");
	QVariantMap values;

	for (const QString &l : withoutColours(output).split('\n')) {
		const QRegularExpressionMatch m = line.match(l);

		if (!m.hasMatch()) { continue; }

		bool ok = false;
		const double v = m.captured(4).toDouble(&ok);

		if (ok && std::isfinite(v)) { values[m.captured(3)] = v; }
	}

	return values;
}

QHash<QString, Px4Params::Meta> Px4Params::parseMeta(const QByteArray &json, const QString &prefix)
{
	QHash<QString, Meta> out;
	const QJsonArray list = QJsonDocument::fromJson(json).object().value("parameters").toArray();

	for (const QJsonValue &v : list) {
		const QJsonObject p = v.toObject();
		Meta m;
		m.name = p.value("name").toString();

		if (!m.name.startsWith(prefix)) { continue; }

		m.type = p.value("type").toString();
		m.units = p.value("units").toString();
		m.shortDesc = p.value("shortDesc").toString();
		m.def = p.value("default").toDouble();
		m.decimals = p.contains("decimalPlaces") ? p.value("decimalPlaces").toInt() : -1;
		m.rebootRequired = p.value("rebootRequired").toBool();

		if (p.contains("min")) { m.min = p.value("min").toDouble(); }

		if (p.contains("max")) { m.max = p.value("max").toDouble(); }

		for (const QJsonValue &c : p.value("values").toArray()) {
			m.choices << qMakePair(c.toObject().value("value").toInt(), c.toObject().value("description").toString());
		}

		out.insert(m.name, m);
	}

	return out;
}

QVariantList Px4Params::rowsOf(const QStringList &named, const QVariantMap &lines, const QString &prefix, const QStringList &known,
				const QHash<QString, Meta> &meta)
{
	const auto ours = [&](const QString &name) { return named.contains(name) || (!prefix.isEmpty() && name.startsWith(prefix)); };
	QStringList there;

	for (const QString &name : known) {
		if (ours(name) && !there.contains(name)) { there << name; }
	}

	QStringList rest;

	for (const QString &name : there) {
		if (!named.contains(name)) { rest << name; }
	}

	rest.sort();
	QVariantList rows;

	for (const QString &name : named) {
		rows << QVariantMap{{"name", name}, {"what", lines.value(name).toString()}, {"extra", false},
			{"missing", !there.isEmpty() && !there.contains(name)}};
	}

	for (const QString &name : rest) {
		rows << QVariantMap{{"name", name}, {"what", meta.value(name).shortDesc}, {"extra", true}, {"missing", false}};
	}

	return rows;
}

QString Px4Params::numberText(double value, int decimals, int keep)
{
	QString text = QString::number(value, 'f', decimals >= 0 ? decimals : 4);

	if (decimals < 0 && text.contains('.')) {
		const int point = int(text.indexOf('.'));

		while (text.endsWith('0') && text.size() - point - 1 > keep) { text.chop(1); }

		if (text.endsWith('.')) { text.chop(1); }
	}

	if (text == "-0") { text = "0"; }

	return text.replace('.', ',');
}

QString Px4Params::unitText(const QString &units)
{
	static const QHash<QString, QString> words = {{"s", "sn"}, {"1/s", "1/sn"}, {"m/s^2", "m/s²"}, {"deg", "°"}, {"deg/s", "°/s"}};
	return words.value(units, units);
}

QString Px4Params::setText(const Meta &meta, double value)
{
	if (meta.type == "Int32") { return QString::number(qint64(std::llround(value))); }

	QString text = QString::number(value, 'g', 7);

	if (!text.contains('.') && !text.contains('e')) { text += ".0"; }

	return text;
}

QVariantMap Px4Params::checkValue(const Meta &meta, const QString &typed)
{
	QVariantMap out{{"ok", false}};
	const QString text = typed.trimmed().replace(',', '.');
	bool ok = false;
	const double value = text.toDouble(&ok);

	if (text.isEmpty()) { out["why"] = QStringLiteral("değer yazılmadı (gönderilmedi)"); return out; }

	if (!ok || !std::isfinite(value)) { out["why"] = QStringLiteral("sayı değil (gönderilmedi)"); return out; }

	if (meta.type == "Int32" && (value != std::floor(value) || std::fabs(value) > 2147483647.0)) {
		out["why"] = QStringLiteral("tam sayı olmalı (gönderilmedi)");
		return out;
	}

	if (!meta.choices.isEmpty()) {
		const bool listed = std::any_of(meta.choices.begin(), meta.choices.end(),
						[value](const QPair<int, QString> &c) { return c.first == value; });

		if (!listed) { out["why"] = QStringLiteral("listede yok (gönderilmedi)"); return out; }
	}

	const double slack = 1e-9 * std::max(1.0, std::fabs(value));
	const bool low = std::isfinite(meta.min) && value < meta.min - slack;
	const bool high = std::isfinite(meta.max) && value > meta.max + slack;

	if (low || high) {
		const QString a = numberText(meta.min, -1), b = numberText(meta.max, -1);
		out["why"] = std::isfinite(meta.min) && std::isfinite(meta.max)
			     ? QStringLiteral("sınır dışı: %1 ile %2 arasında olmalı (gönderilmedi)").arg(a, b)
			     : low ? QStringLiteral("sınır dışı: en az %1 olmalı (gönderilmedi)").arg(a)
			     : QStringLiteral("sınır dışı: en çok %1 olmalı (gönderilmedi)").arg(b);
		return out;
	}

	out["ok"] = true;
	out["value"] = value;
	out["text"] = setText(meta, value);
	return out;
}

void Px4Params::setTarget(const QString &autopilotDir, int instance)
{
	const QString build = autopilotDir + "/build/px4_sitl_default";
	const QString path = build + "/bin/px4-param";
	const QString client = !autopilotDir.isEmpty() && QFileInfo(path).isExecutable() ? path : QString();
	const QString metaPath = autopilotDir.isEmpty() ? QString() : build + "/parameters.json";
	const QFileInfo metaFile(metaPath);
	const QDateTime metaTime = metaFile.exists() ? metaFile.lastModified() : QDateTime();
	const bool metaNew = metaPath != _metaPath || metaTime != _metaTime;

	if (client == _client && path == _clientPath && instance == _instance && !metaNew) { return; }

	const bool other = client != _client || path != _clientPath || instance != _instance;
	_client = client;
	_clientPath = path;
	_instance = instance;

	if (metaNew) {
		_metaPath = metaPath;
		_metaTime = metaTime;
		loadMeta();
	}

	if (other) { forget(); }

	emit targetChanged();
}

void Px4Params::loadMeta()
{
	QFile f(_metaPath);
	const QByteArray json = !_metaPath.isEmpty() && f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
	_metaFile = QJsonDocument::fromJson(json).object().value("parameters").isArray();
	_meta = _metaFile && !_prefix.isEmpty() ? parseMeta(json, _prefix) : QHash<QString, Meta>();
}

void Px4Params::setPrefix(const QString &prefix)
{
	static const QRegularExpression form("^[A-Z][A-Z0-9]*_$");
	const QString given = form.match(prefix).hasMatch() ? prefix : QString();

	if (given == _prefix) { return; }

	_prefix = given;
	loadMeta();
	forget();
	emit targetChanged();
}

QStringList Px4Params::known() const
{
	QStringList names = _meta.keys();

	for (auto it = _values.begin(); it != _values.end(); ++it) {
		if (!_meta.contains(it.key())) { names << it.key(); }
	}

	names.sort();
	return names;
}

QVariantList Px4Params::cardRows(const QVariantMap &card, const QString &option, const QStringList &known) const
{
	QVariantMap chosen;

	for (const QVariant &o : card.value("options").toList()) {
		if (o.toMap().value("option").toString() == option) { chosen = o.toMap(); break; }
	}

	const QVariantMap lines = chosen.value("params").toMap();
	// the catalogue file's order (a JSON object in Qt is sorted: BlockCatalog keeps it in __order__)
	const QVariant order = card.value("__order__").toMap().value("params").toMap().value(option);
	const QStringList named = order.isValid() ? order.toStringList() : lines.keys();
	return rowsOf(named, lines, chosen.value("param_prefix").toString(), known, _meta);
}

bool Px4Params::allowed(const QString &name, QString *why) const
{
	static const QRegularExpression form("^[A-Z0-9_]+$");

	if (_prefix.isEmpty()) {
		*why = QStringLiteral("katalogda takip modunun param_prefix'i yok: ayarları bilinmiyor (gönderilmedi)");
		return false;
	}

	if (!name.startsWith(_prefix) || name.size() == _prefix.size() || !form.match(name).hasMatch()) {
		*why = QStringLiteral("yalnız takip modunun %1 ayarları yazılır (gönderilmedi)").arg(_prefix);
		return false;
	}

	if (!_meta.contains(name)) {
		*why = QStringLiteral("parameters.json'da yok: sınırları bilinmiyor (gönderilmedi)");
		return false;
	}

	if (_client.isEmpty()) {
		*why = QStringLiteral("px4-param bulunamadı, PX4 derlenmemiş olabilir (gönderilmedi)");
		return false;
	}

	if (_queue.size() >= QUEUE_MAX) {
		*why = QStringLiteral("sırada çok istek var, PX4 cevap vermiyor olabilir (gönderilmedi)");
		return false;
	}

	return true;
}

QVariantMap Px4Params::check(const QString &name, const QString &typed) const
{
	QString why;

	if (!allowed(name, &why)) { return {{"ok", false}, {"why", why}}; }

	return checkValue(_meta.value(name), typed);
}

void Px4Params::setState(const QString &name, const QString &state, const QString &text)
{
	_states[name] = QVariantMap{{"state", state}, {"text", text}};
}

int Px4Params::write(const QString &name, const QString &typed)
{
	const QVariantMap c = check(name, typed);

	if (!c.value("ok").toBool()) {
		setState(name, "refused", c.value("why").toString());
		emit changed();
		return 0;
	}

	Pending p;
	p.asked = c.value("value").toDouble();
	p.hadBefore = _values.contains(name);
	p.before = _values.value(name).toDouble();
	_pending[name] = p;
	_writes++;
	setState(name, "writing", QStringLiteral("yazılıyor…"));
	const QStringList words{"set", name, c.value("text").toString(), "fail"};
	emit report("İstek: param set " + name + " " + c.value("text").toString() + " (" + commandLine(words) + ")", 1);
	enqueue({Kind::Set, words, name});
	refresh();
	return 1;
}

int Px4Params::reset(const QString &name)
{
	QString why;

	if (!allowed(name, &why)) {
		setState(name, "refused", why);
		emit changed();
		return 0;
	}

	Pending p;
	p.reset = true;
	p.hadBefore = _values.contains(name);
	p.before = _values.value(name).toDouble();
	_pending[name] = p;
	_writes++;
	setState(name, "writing", QStringLiteral("varsayılana dönülüyor…"));
	const QStringList words{"reset", name};
	emit report("İstek: param reset " + name + " (" + commandLine(words) + ")", 1);
	enqueue({Kind::Reset, words, name});
	refresh();
	return 1;
}

void Px4Params::refresh()
{
	if (_client.isEmpty() || _prefix.isEmpty()) { return; }

	// a reading that still waits or runs after the last set or reset will show what this one would
	bool afterWrite = false;

	for (int i = int(_queue.size()) - 1; i >= 0; i--) {
		if (_queue[i].kind == Kind::Set || _queue[i].kind == Kind::Reset) { afterWrite = true; break; }

		if (_queue[i].kind == Kind::Show || _queue[i].kind == Kind::Changed) { return; }
	}

	const bool reading = _process.state() != QProcess::NotRunning
			     && (_current.kind == Kind::Show || _current.kind == Kind::Changed) && !_current.words.isEmpty();

	if (!afterWrite && reading) { return; }

	enqueue({Kind::Show, {"show", _prefix + "*"}, QString()});
	enqueue({Kind::Changed, {"show", "-c", _prefix + "*"}, QString()});
}

void Px4Params::forget()
{
	_queue.clear();
	_pending.clear();
	_values.clear();
	_states.clear();
	_changed.clear();
	_read = false;
	_problem.clear();
	emit changed();
}

void Px4Params::enqueue(const Job &job)
{
	_queue << job;
	startNext();
	emit changed();
}

void Px4Params::startNext()
{
	if (_process.state() != QProcess::NotRunning || _queue.isEmpty()) { return; }

	if (_client.isEmpty()) {
		_queue.clear();
		return;
	}

	_current = _queue.takeFirst();
	_timedOut = false;
	_sent++;
	_timer.start(_timeoutMs);
	_process.start(_client, QStringList{"--instance", QString::number(_instance)} + _current.words);
}

void Px4Params::finished(int code, bool crashed)
{
	_timer.stop();
	const QString output = withoutColours(QString::fromUtf8(_process.readAll())).trimmed();
	const QString last = output.section('\n', -1).trimmed();
	const bool ok = !crashed && !_timedOut && code == 0;
	const QString why = _timedOut ? QStringLiteral("px4-param %1 sn'de cevap vermedi (PX4 donmuş olabilir)").arg(_timeoutMs / 1000)
			    : code == -1 && crashed ? "px4-param çalıştırılamadı: " + _process.errorString()
			    : crashed ? QStringLiteral("px4-param çöktü")
			    : output.contains("not found") ? QStringLiteral("PX4 bu ayarı tanımıyor (takip modülü bu derlemede olmayabilir)")
			    : QStringLiteral("px4-param hata %1").arg(code) + (last.isEmpty() ? QString() : ": " + last);
	const Job job = _current;
	_current = Job{Kind::Show, {}, QString()};

	switch (job.kind) {
	case Kind::Show:
		_readValues = ok ? parseShow(output) : QVariantMap();
		_showOk = ok;

		if (!ok) { _problem = why; }

		break;

	case Kind::Changed:
		_readChanged = ok ? parseShow(output).keys() : QStringList();
		_changedOk = ok;

		if (!ok && _problem.isEmpty()) { _problem = why; }

		settle(_showOk && _changedOk);
		break;

	case Kind::Set:
	case Kind::Reset:
		if (_pending.contains(job.name)) {
			Pending &p = _pending[job.name];
			p.failed = !ok;

			if (!ok) {
				_pending.remove(job.name);
				setState(job.name, "error", "yazılamadı: " + why);
				emit report(job.name + (job.kind == Kind::Reset ? " varsayılana dönmedi: " : " yazılamadı: ") + why, 3);
			} else {
				_states[job.name] = QVariantMap{{"state", "writing"}, {"text", "PX4'ten yeniden okunuyor…"}, {"sent", true}};
			}
		}

		break;
	}

	startNext();
	emit changed();
}

void Px4Params::settle(bool readOk)
{
	if (readOk) {
		const bool problemBefore = !_problem.isEmpty();
		_values = _readValues;
		_changed = _readChanged;
		_read = true;
		_problem.clear();

		if (problemBefore) { emit report("Takip modunun ayarları yine PX4'ten okunuyor", 1); }
	} else {
		emit report("Takip modunun ayarları PX4'ten okunamadı: " + _problem, 2);
	}

	// only the sets and resets PX4 has answered: a reading queued before them says nothing of them
	const QStringList names = _pending.keys();

	for (const QString &name : names) {
		if (!_states.value(name).toMap().value("sent").toBool()) { continue; }

		const Pending p = _pending.take(name);
		const QString before = p.hadBefore ? shortText(name, p.before) + " → " : QString();

		if (!readOk) {
			setState(name, "error", "yazıldı mı bilinmiyor: " + _problem);
			emit report(name + ": yazıldı mı bilinmiyor: " + _problem, 3);
		} else if (!_values.contains(name)) {
			setState(name, "error", QStringLiteral("yazılamadı: PX4 bu ayarı göstermiyor"));
			emit report(name + " yazılamadı: PX4 bu ayarı göstermiyor", 3);
		} else if (p.reset) {
			const double now = _values.value(name).toDouble();

			if (_changed.contains(name)) {
				setState(name, "error", QStringLiteral("varsayılana dönmedi: PX4 hâlâ değiştirilmiş sayıyor"));
				emit report(name + " varsayılana dönmedi: PX4 hâlâ değiştirilmiş sayıyor", 3);
			} else {
				setState(name, "ok", QStringLiteral("varsayılana döndü ✓"));
				emit report(name + " " + before + shortText(name, now) + " (varsayılana döndü)", 1);
			}
		} else {
			const double got = _values.value(name).toDouble();

			// "param show" prints four decimals (%4.4f)
			if (std::fabs(got - p.asked) <= 0.5e-4 + 1e-6 * std::fabs(p.asked)) {
				setState(name, "ok", QStringLiteral("yazıldı ✓"));
				emit report(name + " " + before + shortText(name, got) + " (PX4'e yazıldı)", 1);
			} else {
				const QString text = QStringLiteral("yazılamadı: PX4'teki değer %1 (istenen %2)").arg(shortText(name, got),
						     shortText(name, p.asked));
				setState(name, "error", text);
				emit report(name + " " + text, 3);
			}
		}
	}
}

QVariantMap Px4Params::meta(const QString &name) const
{
	if (!_meta.contains(name)) { return {}; }

	const Meta m = _meta.value(name);
	QVariantList choices;

	for (const auto &c : m.choices) { choices << QVariantMap{{"value", c.first}, {"text", QString::number(c.first) + " · " + c.second}}; }

	const QString unit = unitText(m.units);
	const QString a = numberText(m.min, -1), b = numberText(m.max, -1);
	const bool hasMin = std::isfinite(m.min), hasMax = std::isfinite(m.max);
	const QString range = !m.choices.isEmpty() ? QString()
			      : hasMin && hasMax ? a + "–" + b : hasMin ? "en az " + a : hasMax ? "en çok " + b : QString();
	return {{"name", m.name}, {"type", m.type}, {"units", m.units}, {"unitText", unit}, {"min", hasMin ? QVariant(m.min) : QVariant()},
		{"max", hasMax ? QVariant(m.max) : QVariant()}, {"hasMin", hasMin}, {"hasMax", hasMax}, {"decimals", m.decimals},
		{"def", m.def}, {"shortDesc", m.shortDesc}, {"rebootRequired", m.rebootRequired}, {"values", choices},
		{"range", range.isEmpty() ? range : range + (unit.isEmpty() ? QString() : unit == "°" ? unit : " " + unit)}};
}

QString Px4Params::valueText(const QString &name, const QVariant &value) const
{
	bool ok = false;
	const double v = value.toDouble(&ok);

	if (!value.isValid() || value.isNull() || !ok) { return QStringLiteral("—"); }

	if (!_meta.contains(name)) { return numberText(v, -1); }

	const Meta m = _meta.value(name);

	for (const auto &c : m.choices) {
		if (c.first == v) { return QString::number(c.first) + " · " + c.second; }
	}

	const QString unit = unitText(m.units);
	const QString number = m.type == "Int32" ? QString::number(qint64(std::llround(v))) : numberText(v, m.decimals);
	return number + (unit.isEmpty() ? QString() : unit == "°" ? unit : " " + unit);
}

QString Px4Params::shortText(const QString &name, double value) const
{
	const Meta m = _meta.value(name);

	if (m.type == "Int32") { return QString::number(qint64(std::llround(value))); }

	return numberText(value, -1, m.decimals == 0 ? 0 : 1);
}

QString Px4Params::commandLine(const QStringList &words) const
{
	return QStringLiteral("px4-param --instance %1 %2").arg(_instance).arg(words.join(' '));
}
