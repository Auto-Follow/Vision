#include "px4_bridge.h"

#include "camera_source.h" // nowMs
#include "pipeline.h"      // trNumber

#include <QJsonDocument>
#include <QJsonObject>
#include <QUdpSocket>

#include <algorithm>
#include <cmath>

namespace
{
bool has(const QVariantMap &m, const QString &key)
{
	return m.contains(key) && !m.value(key).isNull();
}

QString num(const QVariantMap &m, const QString &key, int digits, double scale = 1.0)
{
	return has(m, key) ? trNumber(m.value(key).toDouble() * scale, digits) : QStringLiteral("—");
}

// the first numbers of a vector are all told (PX4's NaN comes as null, which is not 0)
bool known(const QVariantList &v, int count)
{
	return v.size() >= count && std::none_of(v.cbegin(), v.cbegin() + count, [](const QVariant & x) { return x.isNull(); });
}

// the horizontal length of a 2- or 3-vector of a message, -1 when it is not told
double norm2(const QVariantMap &m, const QString &key)
{
	const QVariantList v = m.value(key).toList();
	return known(v, 2) ? std::hypot(v[0].toDouble(), v[1].toDouble()) : -1.0;
}

QString vec(const QVariantMap &m, const QString &key, int digits, int count)
{
	const QVariantList v = m.value(key).toList();

	QStringList parts;
	bool any = false;

	for (int i = 0; i < count; i++) {
		any = any || known(v.mid(i), 1);
		parts << (known(v.mid(i), 1) ? trNumber(v[i].toDouble(), digits) : QStringLiteral("—"));
	}

	if (v.size() < count || !any) { return QStringLiteral("—"); }

	return "(" + parts.join("; ") + ")";
}

int sumOfRejects(const QVariantMap &check)
{
	int sum = 0;

	for (auto it = check.constBegin(); it != check.constEnd(); ++it) {
		if (it.key().startsWith("reject_") && it.key().endsWith("_count")) { sum += it.value().toInt(); }
	}

	return sum;
}

QString group(int n) // 5940 -> "5 940"
{
	QString s = QString::number(n);

	for (int i = s.size() - 3; i > 0; i -= 3) { s.insert(i, ' '); }

	return s;
}

constexpr double DEG = 180.0 / M_PI;

// a value of a field the card does not know (the follow mode's other fields): a whole number as it is, a fraction with
// at most 4 decimals (trailing zeros dropped), a list in brackets, a yes/no in Turkish, PX4's NaN (null in the message)
// as "—"
QString plain(const QVariant &v)
{
	if (v.isNull()) { return QStringLiteral("—"); }

	switch (v.userType()) {
	case QMetaType::Bool:
		return v.toBool() ? QStringLiteral("evet") : QStringLiteral("hayır");

	case QMetaType::QString:
		return v.toString();

	case QMetaType::QVariantList: {
			QStringList parts;

			for (const QVariant &item : v.toList()) { parts << plain(item); }

			return "(" + parts.join("; ") + ")";
		}

	case QMetaType::QVariantMap:
		return QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(v.toMap())).toJson(QJsonDocument::Compact));

	default:
		break;
	}

	bool ok = false;
	const double d = v.toDouble(&ok);

	if (!ok) { return v.toString(); }

	if (d == std::floor(d) && std::fabs(d) < 1e15) { return QString::number(qint64(d)); }

	QString text = QString::number(d, 'f', 4);

	while (text.endsWith('0')) { text.chop(1); }

	if (text.endsWith('.')) { text.chop(1); }

	if (text == "-0") { text = "0"; }

	return text.replace('.', ',');
}
}

Px4Bridge::Px4Bridge(int port, const QString &requestAddress, int timeoutMs, QObject *parent)
	: QObject(parent), _port(port)
{
	if (port > 0) {
		_socket = new QUdpSocket(this);
		_portOpen = _socket->bind(QHostAddress::LocalHost, quint16(port));
		connect(_socket, &QUdpSocket::readyRead, this, &Px4Bridge::read);
	}

	const QStringList parts = requestAddress.split(':');
	_requestHost = QHostAddress(parts.value(0));
	_requestPort = quint16(parts.value(1).toInt());
	_requestSocket = new QUdpSocket(this);
	_requestSocket->bind(QHostAddress(QHostAddress::LocalHost), quint16(0)); // the answer comes back to this port
	connect(_requestSocket, &QUdpSocket::readyRead, this, &Px4Bridge::readAnswers);

	_answerTimer.setSingleShot(true);
	_answerTimer.setInterval(timeoutMs);
	connect(&_answerTimer, &QTimer::timeout, this, [this] {
		_waiting = false;
		_answerResult = "timeout";
		_answer = QStringLiteral("köprü cevap vermiyor");
		emit requestChanged();
		emit answered(_answerResult, _answer);
	});

	_sticksTimer.setObjectName(QStringLiteral("sticks_send"));
	_sticksTimer.setTimerType(Qt::PreciseTimer);
	_sticksTimer.setInterval(1000 / STICKS_HZ);
	connect(&_sticksTimer, &QTimer::timeout, this, &Px4Bridge::sendSticks);

	// at most five "changed" a second: a window never redraws for every datagram (spec 10)
	connect(&_tick, &QTimer::timeout, this, [this] {
		const bool nowLive = live();

		if (_dirty || nowLive != _wasLive) { emit changed(); }

		_dirty = false;
		_wasLive = nowLive;
	});
	_tick.setObjectName(QStringLiteral("bridge_tick")); // named in the speed measurement
	_tick.start(200);
}

bool Px4Bridge::live() const
{
	const double now = nowMs();

	for (const Kept &k : _slots) {
		if (now - k.atMs <= STALE_MS) { return true; }
	}

	return false;
}

void Px4Bridge::read()
{
	const double now = nowMs();

	while (_socket->hasPendingDatagrams()) {
		QByteArray datagram;
		datagram.resize(int(_socket->pendingDatagramSize()));
		_socket->readDatagram(datagram.data(), datagram.size());
		take(datagram, now);
	}
}

bool Px4Bridge::take(const QByteArray &text, double nowMs)
{
	const QJsonDocument doc = text.size() <= MAX_BYTES ? QJsonDocument::fromJson(text) : QJsonDocument();
	const QString slot = doc.isObject() ? doc.object().value("slot").toString() : QString();

	if (slot.isEmpty()) {
		_dropped++;
		_dirty = true;
		return false;
	}

	const QVariantMap message = doc.object().toVariantMap();
	_slots[slot] = Kept{message, nowMs};
	_received++;
	_dirty = true;

	if (slot == "takip_modu") {
		keepSamples(message.value("output").toMap().value("series").toMap());
		keepLosSeq(message.value("input").toMap(), nowMs);
	}

	return true;
}

void Px4Bridge::keepLosSeq(const QVariantMap &input, double nowMs)
{
	const QVariant told = input.value("los_seq");
	bool ok = false;
	const double seq = told.isNull() ? 0 : told.toDouble(&ok);

	// no input (the bridge's null: no AF_LOS reaches the follow mode)
	if (!ok) {
		_losSeq.clear();
		return;
	}

	if (!_losSeq.isEmpty() && seq < _losSeq.last().second) { _losSeq.clear(); } // the chain started again: a new sequence

	_losSeq.append(qMakePair(nowMs, seq));

	while (_losSeq.size() > 2 && _losSeq.first().first < nowMs - LOS_RATE_MS) { _losSeq.removeFirst(); }
}

double Px4Bridge::losRate(double nowMs) const
{
	if (_losSeq.size() < 2 || nowMs - _losSeq.last().first > STALE_MS) { return -1; }

	const double span = _losSeq.last().first - _losSeq.first().first; // [ms]
	return span >= 500 ? (_losSeq.last().second - _losSeq.first().second) * 1000 / span : -1;
}

void Px4Bridge::keepSamples(const QVariantMap &series)
{
	const QVariantList t = series.value("t").toList(), speed = series.value("speed_cmd").toList(),
			    tilt = series.value("tilt_deg").toList(), state = series.value("state").toList();

	for (int i = 0; i < t.size(); i++) {
		const double ti = t[i].toDouble();

		if (!_t.isEmpty() && ti < _t.last() - 0.5) { // PX4's clock went back: PX4 opened again
			_t.clear();
			_speed.clear();
			_tilt.clear();
			_state.clear();
			_transitions.clear();
			_lastState = -1;
		}

		if (!_t.isEmpty() && ti <= _t.last()) { continue; } // a sample already kept

		const int s = i < state.size() && !state[i].isNull() ? state[i].toInt() : -1;

		if (s >= 0 && _lastState >= 0 && s != _lastState) {
			const QString key = QStringLiteral("%1>%2").arg(_lastState).arg(s);
			_transitions[key] = _transitions.value(key).toInt() + 1;
		}

		if (s >= 0) { _lastState = s; }

		_t << ti;
		_speed << (i < speed.size() && !speed[i].isNull() ? speed[i].toDouble() : qQNaN());
		_tilt << (i < tilt.size() && !tilt[i].isNull() ? tilt[i].toDouble() : qQNaN());
		_state << s;
	}

	// keep a little more than the graph shows
	int first = 0;

	while (first < _t.size() && _t[first] < _t.last() - SERIES_S - 1) { first++; }

	if (first > 0) {
		_t.remove(0, first);
		_speed.remove(0, first);
		_tilt.remove(0, first);
		_state.remove(0, first);
	}
}

double Px4Bridge::ageMs(const QString &slot, double nowMs) const
{
	const auto it = _slots.constFind(slot);
	return it == _slots.constEnd() ? -1 : nowMs - it->atMs;
}

QVariantMap Px4Bridge::message(const QString &slot, double nowMs) const
{
	const auto it = _slots.constFind(slot);

	if (it == _slots.constEnd() || nowMs - it->atMs > STALE_MS) { return QVariantMap(); }

	return it->message;
}

QVariantMap Px4Bridge::availableModes(double nowMs) const
{
	return message("dron", nowMs).value("output").toMap().value("available_modes").toMap();
}

QVariantMap Px4Bridge::availableModes() const
{
	return availableModes(nowMs());
}

QVariantMap Px4Bridge::messageOf(const QString &slot) const
{
	return message(slot, nowMs());
}

QVariantMap Px4Bridge::series() const
{
	QVariantList t, speed, tilt, state;

	if (!_t.isEmpty()) {
		const double last = _t.last();

		for (int i = 0; i < _t.size(); i++) {
			if (_t[i] < last - SERIES_S) { continue; }

			t << _t[i] - last;
			speed << (std::isnan(_speed[i]) ? QVariant() : QVariant(_speed[i]));
			tilt << (std::isnan(_tilt[i]) ? QVariant() : QVariant(_tilt[i]));
			state << _state[i];
		}
	}

	return QVariantMap{{"t", t}, {"speed", speed}, {"tilt", tilt}, {"state", state}};
}

bool Px4Bridge::requestFollowTarget()
{
	if (_requestPort == 0) { return false; }

	const QByteArray request = QJsonDocument(QJsonObject{{"request", "mode"}, {"mode", "follow_target"}}).toJson(QJsonDocument::Compact);
	const bool sent = _requestSocket->writeDatagram(request, _requestHost, _requestPort) == request.size();

	if (sent) {
		_waiting = true;
		_answer = QStringLiteral("deneniyor…");
		_answerResult.clear();
		_answerTimer.start();
		emit requestChanged();
	}

	return sent;
}

QVariantMap Px4Bridge::sticks() const
{
	return {{"roll", _roll}, {"pitch", _pitch}, {"yaw", _yaw}, {"throttle", _throttle}};
}

void Px4Bridge::setSticksOn(bool on)
{
	if (on == _sticksOn) { return; }

	_sticksOn = on;
	_roll = _pitch = _yaw = _throttle = 0;
	_sticksAtMs = nowMs();

	if (on) {
		sendSticks();
		_sticksTimer.start();

	} else {
		_sticksTimer.stop();
	}

	emit sticksChanged();
}

void Px4Bridge::moveSticks(double roll, double pitch, double yaw, double throttle)
{
	if (!_sticksOn) { return; }

	const auto within = [](double v) { return std::isfinite(v) ? std::clamp(v, -1.0, 1.0) : 0.0; };
	_roll = within(roll);
	_pitch = within(pitch);
	_yaw = within(yaw);
	_throttle = within(throttle);
	_sticksAtMs = nowMs();
	emit sticksChanged();
}

void Px4Bridge::sendSticks()
{
	if (_requestPort == 0) { return; }

	QJsonObject request = QJsonObject::fromVariantMap(sticks());
	request["request"] = "sticks";
	_requestSocket->writeDatagram(QJsonDocument(request).toJson(QJsonDocument::Compact), _requestHost, _requestPort);
}

QVariantMap Px4Bridge::takenSticks(const QVariantMap &drone)
{
	const QVariantMap taken = drone.value("output").toMap().value("manual_control").toMap();
	return taken.value("valid").toBool() ? taken : QVariantMap();
}

QString Px4Bridge::sticksProblem(bool on, const QVariantMap &sent, const QVariantMap &drone, double quietMs)
{
	const QVariantMap output = drone.value("output").toMap();

	if (drone.isEmpty()) { return QStringLiteral("PX4 köprüsünden mesaj gelmiyor: sim açık mı?"); }

	if (!output.contains("manual_control")) { return QStringLiteral("Köprü stickleri tanımıyor: Autopilot deposunun eski sürümü"); }

	if (quietMs < STICKS_SETTLE_MS) { return QString(); }

	const QVariantMap taken = takenSticks(drone);
	const QString other = QStringLiteral("PX4 başka bir kumandayı dinliyor (QGC'nin sanal kumandası açık olabilir): önce onu kapat");

	if (!on) { return taken.isEmpty() ? QString() : other; }

	if (taken.isEmpty()) {
		return output.value("source").toString() == "ulog_akisi"
		       ? QStringLiteral("PX4 stickleri almıyor (COM_RC_IN_MODE MAVLink kumandasına kapalı olabilir)")
		       : QStringLiteral("PX4'ün ne aldığı bilinmiyor: köprünün canlı akışı yok");
	}

	for (auto it = sent.constBegin(); it != sent.constEnd(); ++it) {
		if (std::fabs(it.value().toDouble() - taken.value(it.key()).toDouble()) > 0.1) { return other; }
	}

	return QString();
}

QString Px4Bridge::sticksProblemOf(const QVariantMap &drone) const
{
	return sticksProblem(_sticksOn, sticks(), drone, nowMs() - _sticksAtMs);
}

void Px4Bridge::forget()
{
	setSticksOn(false); // the next PX4 starts without an RC
	_answerTimer.stop();
	_waiting = false;
	_answer.clear();
	_answerResult.clear();
	emit requestChanged();
}

void Px4Bridge::readAnswers()
{
	while (_requestSocket->hasPendingDatagrams()) {
		QByteArray datagram;
		datagram.resize(int(_requestSocket->pendingDatagramSize()));
		_requestSocket->readDatagram(datagram.data(), datagram.size());
		const QVariantMap answer = QJsonDocument::fromJson(datagram).object().toVariantMap();

		if (answer.value("request").toString() != "mode") { continue; }

		_answerTimer.stop();
		_waiting = false;
		_answerResult = answer.value("result").toString();
		_answer = answerText(answer);
		emit requestChanged();
		emit answered(_answerResult, _answer);
	}
}

QString Px4Bridge::answerText(const QVariantMap &answer)
{
	const QString result = answer.value("result").toString(), reason = answer.value("reason").toString();
	const QString why = reason.isEmpty() ? QString() : QStringLiteral(": ") + reason;

	if (result == "accepted") { return QStringLiteral("PX4 kabul etti: Follow Target"); }

	if (result == "rejected") { return QStringLiteral("PX4 reddetti") + why; }

	if (result == "no_answer") { return QStringLiteral("PX4 cevap vermedi (3 sn)") + why; }

	if (result == "no_link") { return QStringLiteral("köprünün PX4 bağlantısı yok") + why; }

	if (result == "unsupported") { return QStringLiteral("köprü bu isteği bilmiyor") + why; }

	return QStringLiteral("köprünün cevabı anlaşılmadı (%1); Autopilot ile Vision'ın sürümleri farklı olabilir").arg(result);
}

QString Px4Bridge::stateText(int state)
{
	switch (state) {
	case 0: return QStringLiteral("PASİF");

	case 1: return QStringLiteral("TAKİP");

	case 2: return QStringLiteral("KAYIP_BEKLE");

	case 3: return QStringLiteral("HOLD isteği");

	default: return QStringLiteral("—");
	}
}

QString Px4Bridge::checkText(const QString &checkName)
{
	static const QVariantMap why = {{"CHECK_NAME", "adı AF_LOS değil"}, {"CHECK_NONFINITE", "NaN ya da sonsuz değer"},
		{"CHECK_NORM", "yönün uzunluğu 1 değil (AF_NORM_TOL)"}, {"CHECK_SEQ", "sıra numarası ilerlemedi"},
		{"CHECK_AGE", "yön eski (AF_DATA_TOUT)"}, {"CHECK_POSITION", "dronun konumu geçersiz"},
		{"CHECK_DEPRESSION", "aşağı bakış açısı küçük (AF_MIN_DEP)"}, {"CHECK_RANGE", "uzaklık sınır dışında (AF_MAX_RNG)"}
	};

	if (checkName == "CHECK_OK") { return QStringLiteral("KABUL"); }

	if (checkName == "CHECK_NO_TARGET") { return QStringLiteral("hedef yok"); }

	if (checkName.isEmpty()) { return QStringLiteral("—"); }

	return QStringLiteral("Ret: ") + why.value(checkName, checkName).toString();
}

QString Px4Bridge::rejectText(const QVariantMap &follow)
{
	const QString checkName = follow.value("output").toMap().value("auto_follow").toMap().value("check_name").toString();
	const QString refused = QStringLiteral("Ret: ");
	const QString verdict = checkText(checkName);
	return verdict.startsWith(refused) ? verdict.mid(refused.size()) : QString();
}

QVariantList Px4Bridge::stepBoxes(const QVariantMap &follow, double truthRange, double truthSpeed)
{
	const QVariantMap out = follow.value("output").toMap(), af = out.value("auto_follow").toMap(), in = follow.value("input").toMap();
	const QVariantMap check = af.value("check").toMap(), geometry = af.value("geometry").toMap(),
			  filter = af.value("filter").toMap(), guidance = af.value("guidance").toMap(),
			  settings = follow.value("ayarlar").toMap();
	auto box = [](const QString & key, const QString & title, const QString & head, const QStringList & lines, int level) {
		return QVariantMap{{"key", key}, {"title", title}, {"head", head}, {"lines", lines}, {"level", level}};
	};
	QVariantList list;

	if (af.isEmpty()) {
		const QString none = follow.isEmpty() ? QStringLiteral("PX4 köprüsünden mesaj yok")
				     : QStringLiteral("takip modunun topic'i (auto_follow_status) akışta yok");
		list << box("check", "adım 1 · denetle", "Yön geçerli mi?", {none}, 1)
		     << box("geometry", "adım 2 · geometri", "Yön → yerdeki nokta", {none}, 1)
		     << box("filter", "adım 3 · süzgeç (alfa-beta)", "Hedefin yeri ve hızı", {none}, 1)
		     << box("guidance", "adım 4 · yönlendirme", "Hız isteği", {none}, 1);
		return list;
	}

	// 1 · check: the last AF_LOS sample accepted or not, and the counters (the follow mode's check_input)
	const QString checkName = af.value("check_name").toString();
	const QString verdict = checkText(checkName);
	const int checkLevel = checkName == "CHECK_OK" ? 0 : checkName == "CHECK_NO_TARGET" ? 2 : checkName.isEmpty() ? 1 : 3;
	list << box("check", "adım 1 · denetle", "Yön geçerli mi?",
		    {QStringLiteral("son örnek: %1 · gecikme %2 ms").arg(verdict, num(check, "latency", 0)),
		     QStringLiteral("kabul %1 · ret %2 · \"hedef yok\" %3").arg(group(check.value("accept_count").toInt()))
		     .arg(group(sumOfRejects(check))).arg(group(check.value("no_target_count").toInt())),
		     QStringLiteral("sıra no %1 · gecikme %2 ms · hedef %3").arg(in.value("los_seq", check.value("los_seq")).toString(),
				     num(in.contains("los_age") ? in : check, "los_age", 0),
				     (in.contains("los_target") ? in : check).value("los_target").toBool() ? "var" : "yok")}, checkLevel);

	// 2 · geometry: the direction to a point on the ground (compute_geometry); his angles are radians
	list << box("geometry", "adım 2 · geometri", "Yön → yerdeki nokta",
		    {QStringLiteral("aşağı bakış %1° · Altitude farkı %2 m").arg(num(geometry, "depression", 1, DEG),
				    num(geometry, "height_diff", 1)),
		     QStringLiteral("ölçülen yer uzaklığı %1 m").arg(num(geometry, "range_meas", 1)),
		     QStringLiteral("nişan noktası AF_TGT_HGT %1 m").arg(num(settings, "AF_TGT_HGT", 2))}, has(geometry, "range_meas") ? 0 : 1);

	// 3 · filter: the alpha-beta filter's estimate, beside the ground truth (sim)
	const double speedEst = norm2(filter, "target_vel_ned");
	const QVariantList est = filter.value("target_est_ned").toList();
	const QString place = known(est, 2) ? QStringLiteral(" (yer: kuzey %1 · doğu %2 m)").arg(trNumber(est[0].toDouble(), 1),
			      trNumber(est[1].toDouble(), 1)) : QString();
	QStringList filterLines = {QStringLiteral("tahmini uzaklık %1 m%2").arg(num(guidance, "range_est", 1), place),
				   QStringLiteral("tahmini hedef hızı %1 m/s%2").arg(speedEst >= 0 ? trNumber(speedEst, 1) : QStringLiteral("—"),
						   filter.value("filter_updated").toBool() ? QStringLiteral(" · yeni ölçümle düzeltildi") : QString())
				  };
	filterLines << (truthRange >= 0 ? QStringLiteral("◆ ground truth: %1 m · %2 m/s").arg(trNumber(truthRange, 1),
			truthSpeed >= 0 ? trNumber(truthSpeed, 1) : QStringLiteral("—"))
			: QStringLiteral("ground truth yok"));
	list << box("filter", "adım 3 · süzgeç (alfa-beta)", "Hedefin yeri ve hızı", filterLines, known(est, 2) ? 0 : 1);

	// 4 · guidance: from the estimated range to the speed request and the nose (compute_guidance)
	const double law = norm2(guidance, "vel_cmd_law"), cmd = norm2(guidance, "vel_cmd");
	const double gap = guidance.value("range_est").toDouble() - guidance.value("range_desired").toDouble();
	const bool gapKnown = has(guidance, "range_est") && has(guidance, "range_desired");
	list << box("guidance", "adım 4 · yönlendirme", "Hız isteği",
		    {QStringLiteral("tahmini %1 m → istenen %2 m (fark %3%4 m)").arg(num(guidance, "range_est", 1), num(guidance, "range_desired", 1),
				    gapKnown && gap >= 0 ? "+" : "", gapKnown ? trNumber(gap, 1) : QStringLiteral("—")),
		     QStringLiteral("hız isteği %1 m/s (sınır öncesi %2)").arg(cmd >= 0 ? trNumber(cmd, 2) : QStringLiteral("—"),
				     law >= 0 ? trNumber(law, 2) : QStringLiteral("—")),
		     QStringLiteral("burun dönüşü: %1 · burun yönü %2°").arg(guidance.value("yaw_frozen").toBool()
				     ? QStringLiteral("donmuş (insan çok yakın, AF_YAW_MIN_D)") : QStringLiteral("serbest"),
				     num(guidance, "yaw_cmd", 0, DEG))}, cmd >= 0 ? 0 : 1);
	return list;
}

QString Px4Bridge::flowText(const QString &slot, const QVariantMap &message, bool running)
{
	if (message.isEmpty() && running) {
		return QStringLiteral("Giren: —\nÇıkan: — (PX4 köprüsünden mesaj yok: köprü çalışıyor, PX4'ü bekliyor olabilir)");
	}

	if (message.isEmpty()) { return QStringLiteral("Giren: —\nÇıkan: — (PX4 köprüsü çalışmıyor: sim_px4_kopru)"); }

	const QVariantMap in = message.value("input").toMap(), out = message.value("output").toMap();

	if (slot == "takip_modu" && message.value("option").toString() == "follow_target") { // PX4's own mode flies
		return QStringLiteral("Giren: insanın paylaşılan konumu (FOLLOW_TARGET; simde sim_konum_paylas)\n"
				      "Çıkan: PX4'ün Follow Target'ının hız isteği (Dron kartında \"istenen\")");
	}

	if (slot == "takip_modu" && message.value("option").toString() == "hold") {
		return QStringLiteral("Giren: —\nÇıkan: yerinde bekle (Hold; Dron kartında \"istenen\")");
	}

	if (slot == "takip_modu") {
		const QVariantMap guidance = out.value("auto_follow").toMap().value("guidance").toMap();
		const QString input = in.isEmpty() ? QStringLiteral("AF_LOS: —")
				      : QStringLiteral("AF_LOS sıra %1, gecikme %2 ms, hedef %3").arg(in.value("los_seq").toString(),
						      num(in, "los_age", 0), in.value("los_target").toBool() ? "var" : "yok");
		const QString output = guidance.isEmpty() ? QStringLiteral("hız isteği: — (%1)").arg(out.value("mode").toString())
				       : QStringLiteral("hız isteği %1 m/s (kuzey, doğu) · burun yönü %2° · Altitude %3 m")
				       .arg(vec(guidance, "vel_cmd", 2, 2), num(guidance, "yaw_cmd", 0, DEG), num(guidance, "alt_hold_z", 1, -1));
		return QStringLiteral("Giren: %1\nÇıkan: %2").arg(input, output);
	}

	return QStringLiteral("Giren: hız isteği %1 m/s (kuzey, doğu, aşağı)\nÇıkan: ölçülen hız %2 m/s · eğim %3° · açısal hız %4°/s")
	       .arg(vec(in, "vel_sp", 2, 3), vec(out, "vel", 2, 3), num(out, "tilt_deg", 1), num(out, "rate_dps", 0));
}

QStringList Px4Bridge::droneLines(const QVariantMap &drone)
{
	const QVariantMap out = drone.value("output").toMap();

	if (drone.isEmpty()) { return {QStringLiteral("PX4 köprüsü çalışmıyor (sim_px4_kopru): istenen hız yok")}; }

	const bool both = has(out, "speed_sp") && has(out, "speed");
	const QString gap = both ? trNumber(std::abs(out.value("speed_sp").toDouble() - out.value("speed").toDouble()), 2) : QStringLiteral("—");
	return {QStringLiteral("istenen %1 m/s ↔ ölçülen %2 m/s (fark %3)").arg(num(out, "speed_sp", 2), num(out, "speed", 2), gap),
		QStringLiteral("eğim %1° · açısal hız %2°/s").arg(num(out, "tilt_deg", 1), num(out, "rate_dps", 0)),
		QStringLiteral("uçuş modu %1 · motorlar %2").arg(out.value("mode").toString().isEmpty() ? QStringLiteral("—") : out.value("mode").toString(),
				out.value("armed").toBool() ? QStringLiteral("çalışıyor") : QStringLiteral("duruyor"))};
}

namespace
{
// a point of PX4's local NED frame (north, east [m]) in Gazebo's world (ENU: x east, y north); the local frame's start
// from the drone's local position when told, else Gazebo's (0, 0) (the airframe gives no spawn pose)
QVariantMap toWorld(const QVariantList &ned, const QVariantMap &drone, double droneX, double droneY)
{
	if (!known(ned, 2)) { return QVariantMap(); }

	double startX = 0, startY = 0;
	const QVariantList pos = drone.value("output").toMap().value("pos").toList();

	if (known(pos, 2)) {
		startX = droneX - pos[1].toDouble();
		startY = droneY - pos[0].toDouble();
	}

	return QVariantMap{{"x", startX + ned[1].toDouble()}, {"y", startY + ned[0].toDouble()}, {"assumed", !known(pos, 2)}};
}
}

QVariantMap Px4Bridge::estimateInWorld(const QVariantMap &follow, const QVariantMap &drone, double droneX, double droneY)
{
	return toWorld(follow.value("output").toMap().value("auto_follow").toMap().value("filter").toMap()
		       .value("target_est_ned").toList(), drone, droneX, droneY);
}

QVariantMap Px4Bridge::modeEstimate(const QVariantMap &follow, const QVariantMap &drone, double droneX, double droneY)
{
	const QString option = follow.value("option").toString();
	const QVariantMap out = follow.value("output").toMap();
	QVariantMap world;

	if (option == "auto_follow" && out.value("auto_follow").toMap().value("state_machine").toMap().value("mode_active").toBool()) {
		world = estimateInWorld(follow, drone, droneX, droneY);
		world["who"] = QStringLiteral("AUTO FOLLOW");
	} else if (option == "follow_target") {
		const QVariantMap estimator = out.value("follow_target").toMap().value("estimator").toMap();

		if (estimator.value("valid").toBool()) {
			world = toWorld(estimator.value("pos_est").toList(), drone, droneX, droneY);

			if (!world.isEmpty()) { world["who"] = QStringLiteral("Follow Target"); }
		}
	}

	return world;
}

QStringList Px4Bridge::otherFields(const QVariantMap &follow)
{
	const QVariantMap other = follow.value("output").toMap().value("auto_follow").toMap().value("other").toMap();
	QStringList lines;

	for (auto it = other.constBegin(); it != other.constEnd(); ++it) { lines << it.key() + " = " + plain(it.value()); }

	return lines; // a QVariantMap is in the order of its names
}

QStringList Px4Bridge::followTargetLines(const QVariantMap &follow)
{
	const QVariantMap ft = follow.value("output").toMap().value("follow_target").toMap();
	const QVariantMap estimator = ft.value("estimator").toMap(), status = ft.value("status").toMap();

	if (estimator.isEmpty() && status.isEmpty()) {
		return {QStringLiteral("Follow Target'ın topic'leri (follow_target_estimator, follow_target_status) akışta yok")};
	}

	QStringList lines;

	if (!estimator.isEmpty()) {
		const QVariantList p = estimator.value("pos_est").toList();
		const double speed = norm2(estimator, "vel_est");
		lines << QStringLiteral("konum tahmini: %1%2 · füzyon %3")
		      .arg(estimator.value("valid").toBool() ? QStringLiteral("geçerli") : QStringLiteral("geçersiz"),
			   estimator.value("stale").toBool() ? QStringLiteral(" (eski: yeni konum gelmiyor)") : QString(),
			   group(estimator.value("fusion_count").toInt()));
		lines << QStringLiteral("insanın tahmini yeri %1 · hızı %2 m/s")
		      .arg(known(p, 2) ? QStringLiteral("kuzey %1 · doğu %2 m").arg(trNumber(p[0].toDouble(), 1), trNumber(p[1].toDouble(), 1))
			   : QStringLiteral("—"), speed >= 0 ? trNumber(speed, 1) : QStringLiteral("—"));
	}

	if (!status.isEmpty()) {
		lines << QStringLiteral("takip açısı %1° (FLW_TGT_FA) · yörünge açısı isteği %2° · dönüş %3°/s")
		      .arg(num(status, "follow_angle", 0, DEG), num(status, "orbit_angle_setpoint", 0, DEG),
			   num(status, "angular_rate_setpoint", 0, DEG));
		lines << QStringLiteral("insanın gidiş yönü %1° · acil yükselme: %2").arg(num(status, "tracked_target_course", 0, DEG),
				status.value("in_emergency_ascent").toBool() ? QStringLiteral("evet") : QStringLiteral("hayır"));
	}

	return lines;
}
