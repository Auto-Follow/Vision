#include "sim_blocks.h"

#include "camera_source.h" // nowMs
#include "pipeline.h"      // trNumber

#include <QJsonDocument>
#include <QJsonObject>

#include <cmath>

const char *SimBlocks::TOPIC = "/auto_follow/sim_durum";

namespace
{
const QStringList MESSAGE_SLOTS = {"ground_truth", "kayit", "konum_kaynagi"};
const QStringList ROW = {"dunya_insan", "rota", "ground_truth", "kayit", "konum_kaynagi", "follow_target"};
// the record's files in the order a person checks them (m06 requirement 13; the rest after these, by name)
const QStringList RECORD_FILES = {"px4.ulg", "kamera.mkv", "gercek_degerler.csv", "olaylar.txt"};

int levelOf(const QString &status)
{
	if (status == "running") { return 0; }

	if (status == "warning") { return 2; }

	if (status == "stopped") { return 3; }

	return 1; // off, no_data, not told
}

bool has(const QVariantMap &m, const QString &key)
{
	return m.contains(key) && !m.value(key).isNull();
}

QString share(double value)
{
	return "%" + trNumber(value * 100, 0);
}

QString defaultName(const QString &slot)
{
	static const QVariantMap names = {{"dunya_insan", "Dünya ve insan"}, {"rota", "Rota"}, {"ground_truth", "Ground truth"},
		{"kayit", "Kayıt"}, {"konum_kaynagi", "Konum kaynağı"}, {"follow_target", "Follow Target"}
	};
	return names.value(slot).toString();
}

QString chipName(const QString &slot)
{
	static const QVariantMap names = {{"dunya_insan", "Dünya"}, {"rota", "Rota"}, {"ground_truth", "Ground truth"},
		{"kayit", "Kayıt"}, {"konum_kaynagi", "Konum kaynağı"}, {"follow_target", "Follow Target"}
	};
	return names.value(slot).toString();
}

QString defaultCodeName(const QString &slot)
{
	static const QVariantMap names = {{"dunya_insan", "dünya"}, {"rota", "rota"}, {"ground_truth", "ground truth"},
		{"kayit", "kayıt"}, {"konum_kaynagi", "konum kaynağı"}, {"follow_target", "PX4'ün Follow Target'ı"}
	};
	return names.value(slot).toString();
}

// a number of a message as Turkish text, "—" when it is missing or null
QString numberText(const QVariantMap &m, const QString &key, int digits)
{
	return has(m, key) ? trNumber(m.value(key).toDouble(), digits) : QStringLiteral("—");
}

QString clockOf(const QVariantMap &m, const QString &key)
{
	return has(m, key) ? SimBlocks::clockText(m.value(key).toDouble()) : QStringLiteral("--:--");
}

QString pair(const QVariantList &xy, int digits)
{
	return xy.size() >= 2 ? QStringLiteral("(%1; %2)").arg(trNumber(xy[0].toDouble(), digits), trNumber(xy[1].toDouble(), digits))
	       : QStringLiteral("—");
}

// what a slot's message says when it is not running: off, no data, stopped, or nothing at all
bool quietText(const QString &slot, const QVariantMap &m, QString *live)
{
	if (m.isEmpty()) {
		*live = QStringLiteral("bilgi yok: %1 çalışmıyor").arg(SimBlocks::programOf(slot));
		return true;
	}

	const QString status = m.value("status").toString(), reason = m.value("reason").toString();

	if (status == "off") {
		*live = reason.isEmpty() ? QStringLiteral("kapalı") : QStringLiteral("kapalı: ") + reason;
		return true;
	}

	if (status == "no_data") {
		*live = reason.isEmpty() ? QStringLiteral("veri yok") : QStringLiteral("veri yok: ") + reason;
		return true;
	}

	if (status == "stopped") {
		*live = reason.isEmpty() ? QStringLiteral("durdu") : QStringLiteral("durdu: ") + reason;
		return true;
	}

	return false;
}
}

SimBlocks::SimBlocks(bool listen, QObject *parent) : QObject(parent)
{
	if (listen) {
		_node = std::make_unique<gz::transport::Node>();
		_node->Subscribe(TOPIC, GzGuard::wrap(_guard, this, &SimBlocks::arrived));
	}

	connect(&_timer, &QTimer::timeout, this, &SimBlocks::drain);
	_timer.setObjectName(QStringLiteral("sim_blocks")); // named in the speed measurement
	_timer.start(200);
}

SimBlocks::~SimBlocks()
{
	// gz callbacks first: they run on gz-transport's threads, even after the node unsubscribed (gz_guard.h), and use the
	// other members: the "double free or corruption" on closing in the sim, 29.11
	_guard->close();
	_node.reset();
}

void SimBlocks::arrived(const gz::msgs::StringMsg &msg)
{
	QMutexLocker lock(&_lock);

	if (_queue.size() >= 64) { // the window thread stood still: keep the newest, count the rest
		_queue.removeFirst();
		_queueDropped++;
	}

	_queue << QByteArray::fromStdString(msg.data());
}

void SimBlocks::drain()
{
	QList<QByteArray> texts;
	int lost = 0;
	{
		QMutexLocker lock(&_lock);
		texts.swap(_queue);
		lost = _queueDropped;
		_queueDropped = 0;
	}
	_dropped += lost;
	const double now = nowMs();

	for (const QByteArray &text : texts) { take(text, now); }

	if (!texts.isEmpty() || lost > 0) { emit changed(); }
}

bool SimBlocks::take(const QByteArray &text, double nowMs)
{
	if (text.size() > MAX_BYTES) {
		_dropped++;
		return false;
	}

	const QJsonDocument doc = QJsonDocument::fromJson(text);
	const QString slot = doc.isObject() ? doc.object().value("slot").toString() : QString();

	if (slot.isEmpty()) {
		_dropped++;
		return false;
	}

	_slots[slot] = Kept{doc.object().toVariantMap(), nowMs};
	_received++;
	return true;
}

void SimBlocks::takeText(const QString &text)
{
	take(text.toUtf8(), nowMs());
	emit changed();
}

double SimBlocks::ageMs(const QString &slot, double nowMs) const
{
	const auto it = _slots.constFind(slot);
	return it == _slots.constEnd() ? -1 : nowMs - it->atMs;
}

QVariantMap SimBlocks::message(const QString &slot, double nowMs) const
{
	const auto it = _slots.constFind(slot);

	if (it == _slots.constEnd() || nowMs - it->atMs > STALE_MS) { return QVariantMap(); }

	return it->message;
}

QVariantMap SimBlocks::messageOf(const QString &slot) const
{
	return message(slot, nowMs());
}

bool SimBlocks::isSimSlot(const QString &slot)
{
	return ROW.contains(slot) && slot != "follow_target";
}

QString SimBlocks::programOf(const QString &slot)
{
	static const QVariantMap programs = {{"ground_truth", "sim_kutu_paylas"}, {"kayit", "sim_kayit"},
		{"konum_kaynagi", "sim_konum_paylas"}
	};
	return programs.value(slot).toString();
}

QString SimBlocks::clockText(double seconds)
{
	const int s = int(std::lround(std::max(0.0, seconds)));
	return s >= 3600 ? QStringLiteral("%1:%2:%3").arg(s / 3600).arg((s / 60) % 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'))
	       : QStringLiteral("%1:%2").arg(s / 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'));
}

QVariantList SimBlocks::recordFiles(const QVariantMap &message)
{
	const QVariantMap files = message.value("output").toMap().value("files").toMap();
	QStringList names = RECORD_FILES;

	for (const QString &name : files.keys()) {
		if (!names.contains(name)) { names << name; } // keys() is sorted: the others by name
	}

	QVariantList list;

	for (const QString &name : names) {
		if (!files.contains(name) && !RECORD_FILES.contains(name)) { continue; }

		const QVariant mb = files.value(name);
		const bool present = files.contains(name) && !mb.isNull();
		list << QVariantMap{{"name", name}, {"mb", present ? mb.toDouble() : -1.0}, {"present", present}};
	}

	return list;
}

QVariantMap SimBlocks::toDroneFrame(double x, double y, double droneX, double droneY, double droneYaw)
{
	// Gazebo's world is ENU (x east, y north, yaw from x to the left), as in SceneSource
	const double dx = x - droneX, dy = y - droneY;
	return QVariantMap{{"ahead", dx * std::cos(droneYaw) + dy * std::sin(droneYaw)},
		{"right", dx * std::sin(droneYaw) - dy * std::cos(droneYaw)}};
}

QVariantList SimBlocks::chips(const SimRowInputs &in) const
{
	QVariantList list;
	int defaultOrder = 9; // after the pipeline's eight boxes, as in the catalogue

	for (const QString &slot : ROW) {
		const QVariantMap card = in.cards.value(slot).toMap();
		QVariantMap chip{{"slot", slot}, {"name", card.value("name", defaultName(slot))}, {"chipName", chipName(slot)},
			{"codeName", card.value("code_name", defaultCodeName(slot))}, {"truthSource", slot == "ground_truth"},
			{"groundTruth", false}, {"metrics", QString()}, {"reason", QString()}, {"program", programOf(slot)}};
		chip["order"] = slot == "follow_target" ? 0 : card.value("order", defaultOrder).toInt();

		if (slot != "follow_target") { defaultOrder++; }

		const QVariantMap m = MESSAGE_SLOTS.contains(slot) ? message(slot, in.nowMs) : QVariantMap();
		QString live;
		int level = 1;

		if (in.replaying) {
			live = QStringLiteral("oynatmada gösterilmez");
		} else if (slot == "dunya_insan") {
			const QString height = in.personHeight > 0 ? QStringLiteral(" · insan %1 m").arg(trNumber(in.personHeight, 2))
					       : QStringLiteral(" · insan boyu bilinmiyor");
			level = in.sceneLive ? 0 : 1;
			live = in.sceneLive ? in.world + height : QStringLiteral("sim kapalı (%1)").arg(in.world);
		} else if (slot == "rota") {
			level = in.sceneLive && !in.route.isEmpty() ? 0 : 1;
			live = !in.sceneLive ? QStringLiteral("sim kapalı") : in.route.isEmpty() ? QStringLiteral("rota yok")
			       : in.route + (in.section.isEmpty() ? QString() : " · " + in.section)
			       + (in.percent >= 0 ? QStringLiteral(" %%1").arg(in.percent) : QString());
		} else if (slot == "follow_target") {
			const bool used = in.flightMode == "Follow Target";
			const bool position = !message("konum_kaynagi", in.nowMs).isEmpty()
					      && message("konum_kaynagi", in.nowMs).value("status").toString() == "running";
			level = !used ? 1 : position ? 0 : 2;
			live = !used ? QStringLiteral("kullanılmıyor") : position ? QStringLiteral("kullanılıyor")
			       : QStringLiteral("kullanılıyor, ama konum gelmiyor");
		} else if (quietText(slot, m, &live)) {
			level = 1;
			chip["reason"] = m.value("reason").toString();
		} else {
			level = levelOf(m.value("status").toString());
			const QVariantMap out = m.value("output").toMap(), metrics = m.value("metrikler").toMap();
			chip["reason"] = m.value("reason").toString();
			chip["groundTruth"] = m.value("gercek").toBool();

			if (slot == "ground_truth") {
				const QString seen = share(out.value("visible").toDouble()), range = numberText(out, "range_m", 1);
				const QString target = out.value("target").toBool() ? QString() : QStringLiteral(" · hedef yok");
				live = !has(out, "box") ? QStringLiteral("insan kamerada değil")
				       : QStringLiteral("görünen %1 · %2 m%3").arg(seen, range, target);
				const QString targetShare = has(metrics, "target_share") ? share(metrics.value("target_share").toDouble())
							    : QStringLiteral("—");
				chip["metrics"] = QStringLiteral("%1 mesaj/sn · hedef var payı %2")
						  .arg(numberText(metrics, "msg_hz", 1), targetShare);
			} else if (slot == "kayit") {
				const QVariantList warnings = m.value("warnings").toList();
				live = clockOf(out, "duration_s") + QStringLiteral(" · %1 MB").arg(numberText(metrics, "size_mb", 1))
				       + (warnings.isEmpty() ? QString() : QStringLiteral(" · %1 uyarı").arg(warnings.size()));
				const int needed = out.value("video").toString() == "yok" ? 4 : 5;
				chip["metrics"] = QStringLiteral("dosyalar %1/%2 · RTF %3").arg(metrics.value("files_ok").toInt())
						  .arg(needed).arg(numberText(out, "rtf", 2));
			} else if (slot == "konum_kaynagi") {
				const QString error = has(metrics, "pos_err_median_m")
						      ? QStringLiteral("◆ hata %1 m").arg(numberText(metrics, "pos_err_median_m", 1))
						      : QStringLiteral("hata henüz yok");
				live = error + QStringLiteral(" · %1/sn").arg(numberText(m, "hz", 0));
				chip["metrics"] = QStringLiteral("◆ konum hatası medyan %1 m · %95 sınırı %2 m (son 30 sn)")
						  .arg(numberText(metrics, "pos_err_median_m", 2), numberText(metrics, "pos_err_p95_m", 2));
			}
		}

		chip["level"] = level;
		chip["live"] = live;
		list << chip;
	}

	return list;
}

QVariantMap SimBlocks::cardInfo(const QString &slot, const SimRowInputs &in) const
{
	if (in.replaying) { return QVariantMap(); }

	if (slot == "dunya_insan") {
		QVariantMap settings;

		if (in.personHeight > 0) { settings["insan_boyu"] = in.personHeight; }

		return QVariantMap{{"option", in.world}, {"status", in.sceneLive ? "running" : "off"}, {"ayarlar", settings}};
	}

	if (slot == "rota") {
		return QVariantMap{{"option", in.route}, {"status", in.sceneLive && !in.route.isEmpty() ? "running" : "off"}};
	}

	const QVariantMap m = message(slot, in.nowMs);

	if (m.isEmpty() && slot == "ground_truth") { return QVariantMap{{"option", "kapali"}}; } // the card's "Kapalı"

	return m;
}

QString SimBlocks::flowText(const QString &slot, const SimRowInputs &in) const
{
	QString input = "—", output = "—";

	if (in.replaying) { return QStringLiteral("Giren: —\nÇıkan: — (kayıttan oynatma: simin canlı değeri gösterilmez)"); }

	if (slot == "dunya_insan") {
		input = QStringLiteral("— (sahnenin kendisi)");
		output = QStringLiteral("kamera kareleri, dronun ve insanın konumları")
			 + (in.sceneLive ? QStringLiteral(" (geliyor)") : QStringLiteral(" (sim kapalı)"))
			 + (in.personHeight > 0 ? QStringLiteral(" · insan %1 m").arg(trNumber(in.personHeight, 2)) : QString());
		return QStringLiteral("Giren: %1\nÇıkan: %2").arg(input, output);
	}

	if (slot == "rota") {
		input = QStringLiteral("rota ve bölüm adı (sim_rota <rota> <bölüm>), rotaların hızı (Hız; sim_rota --hiz) ya da klavye");
		output = QStringLiteral("insanın yürüyüşü · ") + (in.route.isEmpty() ? QStringLiteral("rota yok")
				: in.route + (in.section.isEmpty() ? QString() : " " + in.section));
		// the speed of the "git" lines in force, as the plugin tells it (05.12; ayarlar.secilen_hiz_m_s, null: their own)
		const QVariantMap settings = message(slot, in.nowMs).value("ayarlar").toMap();

		if (settings.contains("secilen_hiz_m_s")) {
			const double speed = settings.value("secilen_hiz_m_s").toDouble();
			output += speed > 0 ? QStringLiteral(" · hız %1 m/s (rotanın git hızları yerine)").arg(trNumber(speed, std::abs(speed * 10 - std::round(speed * 10)) < 1e-6 ? 1 : 2))
					    : QStringLiteral(" · hız rotadaki gibi");
		}

		return QStringLiteral("Giren: %1\nÇıkan: %2").arg(input, output);
	}

	const QVariantMap m = message(slot, in.nowMs);

	if (m.isEmpty()) {
		return QStringLiteral("Giren: —\nÇıkan: — (bilgi yok: %1 çalışmıyor)").arg(programOf(slot));
	}

	const QVariantMap i = m.value("input").toMap(), o = m.value("output").toMap();

	if (slot == "ground_truth") {
		input = QStringLiteral("dronun, kameranın ve insanın konumları") + (i.isEmpty() ? QString()
				: QStringLiteral(" (kare sim %1 sn, konumların gecikmesi %2 ms)").arg(trNumber(i.value("t").toDouble(), 1),
						trNumber(i.value("age_ms").toDouble(), 0)));
		const QVariantList box = o.value("box").toList();

		if (o.isEmpty()) {
			output = QStringLiteral("— (%1)").arg(m.value("reason").toString());
		} else if (box.size() < 4) {
			output = QStringLiteral("boş kutu ([]): insanın bir kısmı kameranın arkasında");
		} else {
			const double right = o.value("right_deg").toDouble();
			const QString where = QStringLiteral("kutu (%1, %2)–(%3, %4) px").arg(box[0].toDouble(), 0, 'f', 0)
					      .arg(box[1].toDouble(), 0, 'f', 0).arg(box[2].toDouble(), 0, 'f', 0)
					      .arg(box[3].toDouble(), 0, 'f', 0);
			const QString target = o.value("target").toBool() ? QStringLiteral("hedef var") : QStringLiteral("hedef yok");
			output = QStringLiteral("%1 · görünen %2 · yön %3° %4, %5° aşağı · %6 m · %7")
				 .arg(where, share(o.value("visible").toDouble()), trNumber(std::abs(right), 1), right < 0 ? "sol" : "sağ",
				      numberText(o, "down_deg", 1), numberText(o, "range_m", 1), target);
		}
	} else if (slot == "konum_kaynagi") {
		input = i.isEmpty() ? QStringLiteral("insanın ground truth konumu (henüz yok)")
			: QStringLiteral("ground truth konumu %1 m (x doğu, y kuzey)").arg(pair(i.value("position").toList(), 2));
		output = o.isEmpty() ? QStringLiteral("— (%1)").arg(m.value("reason").toString())
			 : QStringLiteral("FOLLOW_TARGET · paylaşılan konum %1 m · hız %2 m/s · modelin hatası %3 m")
			 .arg(pair(o.value("position").toList(), 2), pair(o.value("speed").toList(), 2), numberText(o, "model_error_m", 2));
	} else if (slot == "kayit") {
		const QString partition = i.value("gazebo_bolumu").toString();
		input = QStringLiteral("PX4 instance %1 · Gazebo partition %2").arg(i.value("px4").toString(),
				partition.isEmpty() ? QStringLiteral("—") : partition);
		const QString ended = o.value("recording").toBool() ? QString() : QStringLiteral(" · kayıt bitti");
		output = o.isEmpty() ? QStringLiteral("—")
			 : QStringLiteral("%1/ · video %2 · %3 (gerçek saat %4) · RTF %5%6")
			 .arg(o.value("folder").toString(), o.value("video").toString(), clockOf(o, "duration_s"), clockOf(o, "wall_s"),
			      numberText(o, "rtf", 2), ended);
	}

	return QStringLiteral("Giren: %1\nÇıkan: %2").arg(input, output);
}

SimRowInputs SimBlocks::inputsFrom(const QVariantMap &scene, const QVariantMap &cards, double nowMs)
{
	SimRowInputs in;
	in.world = scene.value("world").toString();
	in.personHeight = scene.value("personHeight", -1).toDouble();
	in.sceneLive = scene.value("sceneLive").toBool();
	in.route = scene.value("route").toString();
	in.section = scene.value("section").toString();
	in.percent = scene.value("percent", -1).toInt();
	in.flightMode = scene.value("flightMode").toString();
	in.replaying = scene.value("replaying").toBool();
	in.cards = cards;
	in.nowMs = nowMs;
	return in;
}

QVariantList SimBlocks::chipsOf(const QVariantMap &scene, const QVariantMap &cards) const
{
	return chips(inputsFrom(scene, cards, nowMs()));
}

QVariantMap SimBlocks::cardInfoOf(const QString &slot, const QVariantMap &scene) const
{
	return cardInfo(slot, inputsFrom(scene, QVariantMap(), nowMs()));
}

QString SimBlocks::flowTextOf(const QString &slot, const QVariantMap &scene) const
{
	return flowText(slot, inputsFrom(scene, QVariantMap(), nowMs()));
}

QStringList SimBlocks::streamLines(const QVariantMap &recordMessage, const QVariantMap &trialStream, bool replaying)
{
	const QVariantMap out = recordMessage.value("output").toMap();
	const QVariantMap live = out.value("stream").toMap();
	const bool recording = !replaying && out.value("recording").toBool() && !live.isEmpty();

	if (!recording && !(replaying && !trialStream.isEmpty())) {
		return {replaying ? QStringLiteral("yayın: bu denemenin kartında yayın bilgisi yok (yayın ölçümü eklenmeden önceki kayıt)")
				  : QStringLiteral("yayın: kayıt sürerken ölçülür (Kayıt kutusu çalışmıyor)")};
	}

	auto has = [](const QVariant &v) { return v.isValid() && !v.isNull() && v.toString() != ""; };
	auto count = [&](const QVariant &v) { return has(v) ? QString::number(qint64(std::llround(v.toDouble()))) : QStringLiteral("ölçülmedi"); };
	const QString size = recording ? out.value("video").toString() : trialStream.value("size").toString();
	const bool stream = size == "yayin";
	QStringList lines;
	lines << (recording ? QStringLiteral("yayın · canlı kayıt · video %1").arg(size.isEmpty() ? "—" : size)
			    : QStringLiteral("yayın · o uçuşun kaydı · video %1").arg(size.isEmpty() ? "—" : size))
		     + (stream ? QStringLiteral(" (QGC'ye giden UDP 5600 H.264 yayını)") : QString());

	// the delay of the frame's sim time: yayin a fixed 60 ms (k2's measurement), the other sizes Gazebo's own stamp
	const QVariant delay = recording ? live.value("delay_ms") : trialStream.value("delayMs");
	QString source = trialStream.value("delaySource").toString();

	if (!has(delay)) {
		lines << QStringLiteral("gecikme: kartta yok");
	} else if (stream) {
		lines << QStringLiteral("gecikme: %1 ms, sabit (her denemede ölçülmez%2)")
			     .arg(qint64(std::llround(delay.toDouble())))
			     .arg(source.isEmpty() ? QStringLiteral("; 27.11.2026 ölçümü") : "; " + source.section(':', 0, 0));
	} else {
		lines << QStringLiteral("gecikme: %1 ms (Gazebo'nun damgası)").arg(qint64(std::llround(delay.toDouble())));
	}

	const QVariant codec = trialStream.value("codec");
	lines << (has(codec) ? QStringLiteral("kodlama: %1").arg(codec.toString())
			     : recording ? QStringLiteral("kodlama: kayıt bitince karta yazılır") : QStringLiteral("kodlama: kartta yok"));

	const QVariant frames = recording ? live.value("frames") : trialStream.value("frames");
	const QVariant gazebo = recording ? live.value("gazebo_frames") : trialStream.value("gazeboFrames");
	const QVariant missing = recording ? recordMessage.value("metrikler").toMap().value("missing_frames") : trialStream.value("missing");
	lines << QStringLiteral("kare %1 · Gazebo'nun karesi %2 · eksik %3").arg(count(frames), count(gazebo), count(missing));

	// copies: the stream never repeats a frame and they are not counted there (not "0")
	const QVariant copies = recording ? live.value("copies") : trialStream.value("copies");

	if (stream || !has(copies)) {
		lines << QStringLiteral("kopya kare yok (ölçülmez: GstCameraSystem kare tekrarlamaz)");
	} else {
		lines << QStringLiteral("kopya kare %1 (geç gelen Gazebo karesinin yerine bir öncekinin kopyası)").arg(count(copies));
	}

	return lines;
}
