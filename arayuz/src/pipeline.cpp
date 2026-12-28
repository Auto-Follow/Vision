#include "pipeline.h"

#include "px4_bridge.h"

#include <cmath>

QString trNumber(double value, int digits)
{
	const QString text = QString::number(value, 'f', digits).replace('.', ',');
	// a small negative number rounds to "-0,0": written without its minus
	return text.startsWith('-') && text.count('0') + text.count(',') + 1 == text.size() ? text.mid(1) : text;
}

namespace
{
QString percent(double share)
{
	return Pipeline::percentText(share);
}

QVariantMap slotOf(const QVariantMap &packet, const QString &id)
{
	for (const QVariant &v : packet.value("yuvalar").toList()) {
		if (v.toMap().value("slot").toString() == id) { return v.toMap(); }
	}

	return QVariantMap();
}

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

// a number the chain told, "—" when it did not (null is not 0)
QString told(const QVariantMap &m, const QString &key, int digits)
{
	return has(m, key) ? trNumber(m.value(key).toDouble(), digits) : QStringLiteral("—");
}

// what is on the box's live line, from the slot's own report (m12 requirement 12)
QString liveText(const QString &id, const QVariantMap &slot, const QVariantMap &packet)
{
	const QVariantMap out = slot.value("output").toMap(), settings = slot.value("ayarlar").toMap();
	const double hz = slot.value("hz").toDouble();

	if (slot.value("status").toString() == "off") { return slot.value("reason").toString(); }

	if (id == "kare_kaynagi") {
		const QVariantList size = out.value("size").toList();
		return trNumber(hz, 1) + " FPS" + (size.size() == 2 ? QStringLiteral(" · %1 × %2").arg(size[0].toInt()).arg(size[1].toInt()) : QString());
	}

	if (id == "algilayici") {
		return QStringLiteral("%1 kutu · %2 ms · %3 FPS").arg(told(out, "boxes", 0), told(slot, "ms", 0), trNumber(hz, 1));
	}

	if (id == "hedef_secici") {
		return out.value("selected").isNull() || !out.contains("selected") ? QStringLiteral("hedef yok")
		       : QStringLiteral("seçilen: %1. kutu · confidence %2").arg(out.value("selected").toInt() + 1)
		       .arg(trNumber(packet.value("kutular").toList().value(out.value("selected").toInt()).toList().value(4).toDouble(), 2));
	}

	if (id == "pikselden_yon") {
		if (!has(out, "dir")) { return QStringLiteral("yön yok"); }

		const double right = out.value("right_deg").toDouble(), down = out.value("down_deg").toDouble();
		return QStringLiteral("%1° %2 · %3° aşağı").arg(trNumber(std::abs(right), 1), right < 0 ? "sol" : "sağ", trNumber(down, 1));
	}

	if (id == "bozucu") { // a setting the chain did not tell is "—", never 0
		return QStringLiteral("gecikme %1 ms · her %2 karede bir")
		       .arg(settings.contains("gecikme_ms") ? QString::number(settings.value("gecikme_ms").toInt()) : QStringLiteral("—"))
		       .arg(settings.contains("her") ? QString::number(settings.value("her").toInt()) : QStringLiteral("—"));
	}

	if (id == "gonderici") {
		const bool active = slot.value("mode").toString() == "active";
		return (active ? QStringLiteral("active mode · AF_LOS %1/sn").arg(trNumber(hz, 1))
			: QStringLiteral("shadow mode: PX4'e gitmez")) + QStringLiteral(" · gecikme %1 ms").arg(told(out, "age_ms", 0));
	}

	return QString();
}

// the live line in a box's width (some 24 letters), empty where liveText is short enough
QString briefText(const QString &id, const QVariantMap &slot, const QVariantMap &packet)
{
	const QVariantMap out = slot.value("output").toMap(), settings = slot.value("ayarlar").toMap();
	const bool off = slot.value("status").toString() == "off";

	if (id == "hedef_secici" && !off && has(out, "selected")) {
		return QStringLiteral("%1. kutu · confidence %2").arg(out.value("selected").toInt() + 1)
		       .arg(trNumber(packet.value("kutular").toList().value(out.value("selected").toInt()).toList().value(4).toDouble(), 2));
	}

	if (id == "bozucu") {
		if (off) { return QStringLiteral("kapalı"); }

		const QString every = !settings.contains("her") ? QStringLiteral("—") : settings.value("her").toInt() == 1 ? QStringLiteral("her kare")
				      : QStringLiteral("%1 karede bir").arg(settings.value("her").toInt());
		return (settings.contains("gecikme_ms") ? QString::number(settings.value("gecikme_ms").toInt()) : QStringLiteral("—")) + " ms · " + every;
	}

	if (id == "gonderici" && !off) {
		return slot.value("mode").toString() == "active" ? QStringLiteral("active · AF_LOS %1/sn").arg(trNumber(slot.value("hz").toDouble(), 1))
		       : QStringLiteral("shadow: PX4'e gitmez");
	}

	return QString();
}

// the metrics line: ◆ = against the ground truth (m12 requirement 15)
QString metricsText(const QString &id, const QVariantMap &slot, bool sim)
{
	const QVariantMap m = slot.value("metrikler").toMap();
	const bool truth = slot.value("gercek").toBool();
	const QString mark = truth ? QStringLiteral("◆ ") : QString();
	QStringList parts;

	if (id == "kare_kaynagi") {
		if (has(m, "latency_ms")) { parts << "gecikme " + trNumber(m.value("latency_ms").toDouble(), 0) + " ms"; }

		if (has(m, "dropped")) { parts << QStringLiteral("atlanan %1").arg(m.value("dropped").toInt()); }

		if (has(m, "camera_same")) { parts << (m.value("camera_same").toBool() ? "kamera değerleri aynı" : "kamera değerleri farklı"); }
	} else if (id == "algilayici") {
		if (has(m, "recall")) { parts << "bulma " + percent(m.value("recall").toDouble()); }

		if (has(m, "iou_median")) { parts << "IoU " + trNumber(m.value("iou_median").toDouble(), 2); }

		if (parts.isEmpty() && has(m, "confidence_median")) { parts << "confidence " + trNumber(m.value("confidence_median").toDouble(), 2); }
	} else if (id == "hedef_secici") {
		if (has(m, "right_person")) { parts << "doğru kişi " + percent(m.value("right_person").toDouble()); }
	} else if (id == "pikselden_yon") {
		if (has(m, "err_median_deg")) { parts << "hata " + trNumber(m.value("err_median_deg").toDouble(), 2) + "°"; }

		if (has(m, "alone_median_deg")) { parts << "tek başına " + trNumber(m.value("alone_median_deg").toDouble(), 3) + "°"; }
	} else if (id == "bozucu") {
		if (has(m, "age_median_ms")) { parts << "ölçülen gecikme " + trNumber(m.value("age_median_ms").toDouble(), 0) + " ms"; }
	} else if (id == "gonderici") {
		parts << QStringLiteral("%1 gönderildi · %2 ret")
		      .arg(has(m, "sent") ? QString::number(m.value("sent").toInt()) : QStringLiteral("—"))
		      .arg(has(m, "refused") ? QString::number(m.value("refused").toInt()) : QStringLiteral("—"));
	}

	if (parts.isEmpty()) { return sim ? QStringLiteral("metrik yok") : QStringLiteral("ground truth yok"); }

	return (sim ? mark : QStringLiteral("ground truth yok · ")) + parts.join(" · ");
}

// the boxes found do not sit on the person: the recall counts a box from IoU 0.3 on, so it stays high while one's own block
// forgets to take the letterbox padding back (measured: recall %96,9 at IoU 0,51; good models never went under 0,67)
static QString metricsWarning(const QString &id, const QVariantMap &slot)
{
	static constexpr double LOW_IOU = 0.6;
	static constexpr double FEWEST_FOUND = 30; // [frames] in the metrics' 30 s
	const QVariantMap m = slot.value("metrikler").toMap();

	if (id != "algilayici" || !slot.value("gercek").toBool() || !has(m, "iou_median") || m.value("iou_median").toDouble() >= LOW_IOU
	    || m.value("recall").toDouble() * m.value("visible_frames").toDouble() < FEWEST_FOUND) {
		return QString();
	}

	return QStringLiteral("Kutular insana tam oturmuyor: IoU %1 (iyi modelde 0,60'ın üstünde). Bulma oranı bunu göstermez. Kendi bloğunda "
			      "kutuyu asıl resme geri çevirme adımına (ölçek, dolgu) bak")
	       .arg(trNumber(m.value("iou_median").toDouble(), 2));
}

// PX4's Follow Target estimator in a word: "geçerli", "eski", "geçersiz", "yok"
static QString followTargetState(const QVariantMap &out)
{
	const QVariantMap estimator = out.value("follow_target").toMap().value("estimator").toMap();

	if (estimator.isEmpty()) { return QStringLiteral("yok"); }

	if (!estimator.value("valid").toBool()) { return QStringLiteral("geçersiz"); }

	return estimator.value("stale").toBool() ? QStringLiteral("eski") : QStringLiteral("geçerli");
}

// the horizontal length of a (north, east) velocity; null when it is not told (PX4's NaN comes as null, which is not 0)
static QVariant speedOf(const QVariantList &v)
{
	return v.size() >= 2 && !v[0].isNull() && !v[1].isNull() ? QVariant(std::hypot(v[0].toDouble(), v[1].toDouble())) : QVariant();
}

// Takip modu and Dron from the PX4 bridge's message (m06 requirement 14): their live line and metrics
void bridgeBox(QVariantMap &box, const QString &id, const QVariantMap &m)
{
	const QVariantMap out = m.value("output").toMap(), metrics = m.value("metrikler").toMap();
	const bool listener = out.value("source").toString() == "px4_listener";
	const QString option = m.value("option").toString(), mode = out.value("mode").toString();
	box["option"] = option;
	box["level"] = levelOf(m.value("status").toString());
	box["reason"] = m.value("reason");
	box["groundTruth"] = m.value("gercek").toBool();

	if (id == "takip_modu") {
		const QVariantMap af = out.value("auto_follow").toMap(), guidance = af.value("guidance").toMap();
		box["owner"] = option == "auto_follow" ? "follow" : "px4";
		box["optionText"] = mode.isEmpty() ? QStringLiteral("—") : mode;
		const QVariant asked = speedOf(guidance.value("vel_cmd").toList());
		const QString speed = asked.isNull() ? QStringLiteral("—") : trNumber(asked.toDouble(), 1);
		box["live"] = option == "auto_follow" && !af.isEmpty()
			      ? QStringLiteral("%1 · %2 m · hız isteği %3 m/s").arg(Px4Bridge::stateText(af.value("state_machine").toMap().value("state").toInt()),
					      has(guidance, "range_est") ? trNumber(guidance.value("range_est").toDouble(), 1) : QStringLiteral("—"), speed)
			      : option == "auto_follow" ? QStringLiteral("takip modunun topic'i akışta yok")
			      : option == "follow_target" ? QStringLiteral("Follow Target (PX4) · konum tahmini %1")
			      .arg(followTargetState(out))
			      : option == "hold" ? QStringLiteral("Hold (PX4) · yerinde bekliyor")
			      : QStringLiteral("uçuş modu: %1 · takip modu açık değil").arg(mode.isEmpty() ? QStringLiteral("—") : mode);
		// the mode is the option line above it, the speed asked for on the arrow to Dron
		box["brief"] = option == "auto_follow" && !af.isEmpty()
			       ? QStringLiteral("%1 · %2 m").arg(Px4Bridge::stateText(af.value("state_machine").toMap().value("state").toInt()),
					       has(guidance, "range_est") ? trNumber(guidance.value("range_est").toDouble(), 1) : QStringLiteral("—"))
			       : option == "auto_follow" ? QStringLiteral("topic'i akışta yok")
			       : option == "follow_target" ? QStringLiteral("konum tahmini %1").arg(followTargetState(out))
			       : option == "hold" ? QStringLiteral("yerinde bekliyor") : QStringLiteral("takip modu açık değil");
		QStringList parts;

		if (has(metrics, "in_view_share")) { parts << "◆ yarısı görüntüde %" + trNumber(metrics.value("in_view_share").toDouble(), 1); }

		if (has(metrics, "lost_count")) { parts << QStringLiteral("kayıp %1").arg(metrics.value("lost_count").toInt()); }

		if (has(metrics, "tilt_max_deg")) { parts << "en büyük eğim " + trNumber(metrics.value("tilt_max_deg").toDouble(), 0) + "°"; }

		box["metrics"] = parts.isEmpty() ? QStringLiteral("metrik yok") : parts.join(" · ");
	} else {
		box["owner"] = "px4";
		box["optionText"] = QStringLiteral("PX4'ün kendisi");
		box["live"] = QStringLiteral("eğim %1° · istenen %2 ↔ ölçülen %3 m/s")
			      .arg(has(out, "tilt_deg") ? trNumber(out.value("tilt_deg").toDouble(), 0) : QStringLiteral("—"),
				   has(out, "speed_sp") ? trNumber(out.value("speed_sp").toDouble(), 1) : QStringLiteral("—"),
				   has(out, "speed") ? trNumber(out.value("speed").toDouble(), 1) : QStringLiteral("—"));
		// the wanted speed is on the arrow to it, their difference in the metrics
		box["brief"] = QStringLiteral("hız %1 m/s · eğim %2°")
			       .arg(has(out, "speed") ? trNumber(out.value("speed").toDouble(), 1) : QStringLiteral("—"),
				    has(out, "tilt_deg") ? trNumber(out.value("tilt_deg").toDouble(), 0) : QStringLiteral("—"));
		box["metrics"] = QStringLiteral("hız farkı %1 m/s · en büyük eğim %2°")
				 .arg(has(metrics, "vel_err_median") ? trNumber(metrics.value("vel_err_median").toDouble(), 2) : QStringLiteral("—"),
				      has(metrics, "tilt_max_deg") ? trNumber(metrics.value("tilt_max_deg").toDouble(), 0) : QStringLiteral("—"));
	}

	if (listener) { box["metrics"] = QStringLiteral("canlı akış yok: px4-listener, saniyede ~5 · ") + box["metrics"].toString(); }
}

QString ownerOf(const QString &id, const QString &option, const QString &name, const QVariantMap &card)
{
	for (const QVariant &v : card.value("options").toList()) {
		const QVariantMap o = v.toMap();

		if (o.value("option").toString() == option) {
			const QString owner = o.value("owner").toString().toLower();

			if (owner.contains("ortatepe")) { return "vision"; }

			if (owner.contains("kurt")) { return "follow"; }

			if (owner.contains("px4")) { return "px4"; }

			if (!owner.isEmpty()) { return "sim"; }
		}
	}

	if (id == "pikselden_yon" && (option == "govde_dogrultusu" || option == "ortatepe_m10")) { return "vision"; }

	if (id == "algilayici" && (name.startsWith("v0") || name.contains("ortatepe"))) { return "vision"; } // his models

	return "sim";
}
}

const QStringList &Pipeline::slotIds()
{
	static const QStringList ids = {"kare_kaynagi", "algilayici", "hedef_secici", "pikselden_yon", "bozucu", "gonderici",
					"takip_modu", "dron"
				       };
	return ids;
}

QString Pipeline::slotName(const QString &slot)
{
	static const QVariantMap names = {{"kare_kaynagi", "Kamera"}, {"algilayici", "İnsanı bul"}, {"hedef_secici", "Hedefi seç"},
		{"pikselden_yon", "Pikselden yön"}, {"bozucu", "Gecikme / gürültü"}, {"gonderici", "PX4'e gönder"},
		{"takip_modu", "Takip modu"}, {"dron", "Dron"}
	};
	return names.value(slot).toString();
}

QString Pipeline::slotCodeName(const QString &slot)
{
	static const QVariantMap names = {{"kare_kaynagi", "kare kaynağı"}, {"algilayici", "algılayıcı"},
		{"hedef_secici", "hedef seçici"}, {"pikselden_yon", "pikselden yön"}, {"bozucu", "bozucu"},
		{"gonderici", "gönderici"}, {"takip_modu", "PX4 modu"}, {"dron", "uçuş denetimi"}
	};
	return names.value(slot).toString();
}

QString Pipeline::optionText(const QString &slot, const QString &option, const QString &name)
{
	Q_UNUSED(slot)
	static const QVariantMap texts = {{"gz", "Gazebo kamerası"}, {"video", "Kayıttan (video)"}, {"picamera2", "Pi kamerası"},
		{"kusursuz_kutu", "Ground truth kutusu"}, {"en_guvenli", "En yüksek confidence'lı kutu"},
		{"govde_dogrultusu", "Gövde doğrultusu (Vision)"}, {"ortatepe_m10", "Gövde doğrultusu (Vision)"} /* its name before 23.12.2026 */, {"sim_gercek_yon", "Ground truth yönü"}, {"gecikme_her", "Gecikme / her N kare"},
		{"af_los", "AF_LOS → PX4"}, {"dosya", "Kendi dosyan"}, {"kapali", "Kapalı"}
	};

	if (option == "opencv_onnx" || option == "ultralytics_pt" || option == "dosya") {
		const QString file = name.section('@', 0, 0).section('+', 0, 0);
		return file.isEmpty() ? texts.value(option, option).toString() : file;
	}

	return texts.value(option, option).toString();
}

QVariantList Pipeline::boxes(const PipelineInputs &in)
{
	QVariantList list;
	const bool version2 = in.packet.value("surum").toInt() >= 2 && in.packet.contains("yuvalar");
	int order = 0;

	for (const QString &id : slotIds()) {
		order++;
		QVariantMap box{{"order", order}, {"slot", id}, {"name", slotName(id)}, {"codeName", slotCodeName(id)}};
		const QVariantMap card = in.cards.value(id).toMap();

		if (card.contains("name")) { box["name"] = card.value("name"); }

		if (card.contains("code_name")) { box["codeName"] = card.value("code_name"); }

		if ((id == "takip_modu" && !in.follow.isEmpty()) || (id == "dron" && !in.drone.isEmpty())) {
			bridgeBox(box, id, id == "takip_modu" ? in.follow : in.drone);
			list << box;
			continue;
		}

		if (id == "takip_modu" || id == "dron") {
			box["owner"] = id == "takip_modu" && in.flightMode == "AUTO FOLLOW" ? "follow" : "px4";
			box["option"] = id == "takip_modu" ? in.flightMode : QString();
			box["optionText"] = id == "takip_modu" ? (in.px4Connected ? in.flightMode : QStringLiteral("—"))
					    : QStringLiteral("PX4'ün kendisi");
			box["level"] = in.px4Connected ? 0 : 1;
			box["live"] = !in.px4Connected ? QStringLiteral("PX4 bilgisi yok")
				      : id == "takip_modu" ? QStringLiteral("uçuş modu: %1").arg(in.flightMode)
				      : QStringLiteral("eğim %1° · %2 m").arg(trNumber(in.tiltDeg, 0), trNumber(in.altitude, 1));
			// no bridge: QGC's standard messages only (design §5.6, road A); the inside after the flight from the ULog
			box["metrics"] = id == "dron" ? QStringLiteral("izlenir, değişmez")
					 : in.sim && in.bridgeRunning ? QStringLiteral("canlı akış yok: PX4 köprüsünden mesaj yok")
					 : in.sim ? QStringLiteral("canlı akış yok: PX4 köprüsü çalışmıyor")
					 : QStringLiteral("iç durum: uçuştan sonra ULog'dan");
			box["groundTruth"] = false;
			list << box;
			continue;
		}

		if (!in.chainRunning && !in.statusLive) {
			box.insert({{"option", QString()}, {"optionText", "—"}, {"owner", "sim"}, {"level", 1},
				{"live", "zincir çalışmıyor"}, {"metrics", ""}, {"groundTruth", false}});
		} else if (!in.statusLive) {
			box.insert({{"option", QString()}, {"optionText", "—"}, {"owner", "sim"}, {"level", 2},
				{"live", "zincirden durum gelmiyor"}, {"metrics", ""}, {"groundTruth", false}});
		} else if (!version2) {
			box.insert({{"option", QString()}, {"optionText", "—"}, {"owner", "sim"}, {"level", 1},
				{"live", "zincir slot bildirmiyor (durum sürüm 1)"}, {"metrics", ""}, {"groundTruth", false}});
		} else {
			const QVariantMap slot = slotOf(in.packet, id);

			if (slot.isEmpty()) {
				box.insert({{"option", QString()}, {"optionText", "—"}, {"owner", "sim"}, {"level", 1},
					{"live", "zincir bu slotu bildirmiyor"}, {"metrics", ""}, {"groundTruth", false}});
			} else {
				const QString option = slot.value("option").toString(), name = slot.value("name").toString();
				box["option"] = option;
				box["optionText"] = optionText(id, option, name);
				box["owner"] = ownerOf(id, option, name, card);
				box["level"] = levelOf(slot.value("status").toString());
				box["live"] = liveText(id, slot, in.packet);
				box["brief"] = briefText(id, slot, in.packet);
				box["metrics"] = metricsText(id, slot, in.sim);
				box["metricsWarning"] = in.sim ? metricsWarning(id, slot) : QString();
				box["groundTruth"] = slot.value("gercek").toBool();
				box["reason"] = slot.value("reason");
				box["mode"] = slot.value("mode");
			}
		}

		list << box;
	}

	return list;
}

QVariantList Pipeline::arrows(const PipelineInputs &in)
{
	QVariantList list;
	const bool flowing = in.statusLive && in.packet.value("surum").toInt() >= 2;
	auto arrow = [](const QString & text, bool live) { return QVariantMap{{"text", text}, {"flowing", live}}; };
	const QVariantMap camera = slotOf(in.packet, "kare_kaynagi"), detector = slotOf(in.packet, "algilayici"),
			  chooser = slotOf(in.packet, "hedef_secici"), direction = slotOf(in.packet, "pikselden_yon"),
			  sender = slotOf(in.packet, "gonderici");
	const QVariantMap found = detector.value("output").toMap();
	const bool chosen = !chooser.value("output").toMap().value("selected").isNull()
			    && chooser.value("output").toMap().contains("selected");
	const bool hasDirection = direction.value("output").toMap().contains("dir")
				  && !direction.value("output").toMap().value("dir").isNull();
	const bool active = sender.value("mode").toString() == "active";

	list << arrow(flowing ? "kare " + trNumber(camera.value("hz").toDouble(), 0) + " FPS" : "kare", flowing && camera.value("hz").toDouble() > 0);
	list << arrow(flowing && has(found, "boxes") ? told(found, "boxes", 0) + " kutu" : "kutular", flowing);
	list << arrow(flowing ? (chosen ? "1 kutu" : "hedef yok") : "seçilen kutu", flowing && chosen);
	list << arrow("yön", flowing && hasDirection);
	list << arrow("yön", flowing && hasDirection);
	// AF_LOS's rate only while the chain's status flows: a chain that stopped leaves its last packet, "active" with its
	// last rate (the live sim of 13.12). Then whether it stopped (no chain process) or only its status does not come.
	// The rate is the sender's own (its slot's hz: the last 2 s of wall time, null when it sent none in them), not the
	// 30 s msg_hz: a paused sim gives no frame, the chain sends no AF_LOS but its status every second, and msg_hz's
	// window ends at the last frame, so it stayed 30
	const bool sending = has(sender, "hz") && sender.value("hz").toDouble() > 0;
	const QString afLos = !active ? (flowing ? QStringLiteral("shadow: gitmez") : QStringLiteral("AF_LOS"))
			      : !flowing ? (in.chainRunning ? QStringLiteral("AF_LOS: bilgi yok") : QStringLiteral("AF_LOS: durdu"))
			      : has(sender, "hz") ? "AF_LOS " + told(sender, "hz", 0) + "/sn" : QStringLiteral("AF_LOS: gitmiyor");
	list << arrow(afLos, flowing && active && sending);
	// what the flying mode asks: the follow mode's vel_cmd in AUTO FOLLOW; in PX4's Follow Target and Hold the
	// number of Dron's "istenen"
	const QString mode = in.follow.value("option").toString();
	const QVariantMap followOut = in.follow.value("output").toMap();
	const QVariant asked = mode == "auto_follow" ? speedOf(followOut.value("auto_follow").toMap().value("guidance").toMap().value("vel_cmd").toList())
			       : mode == "follow_target" || mode == "hold" ? in.drone.value("output").toMap().value("speed_sp") : QVariant();
	// "stopped": the sim is paused or PX4 closed, the bridge goes on sending the last values
	const bool stopped = in.follow.value("status").toString() == "stopped";
	list << (asked.isNull() || stopped ? arrow("hız isteği", in.px4Connected && !stopped) : arrow("hız isteği " + trNumber(asked.toDouble(), asked.toDouble() < 9.95 ? 1 : 0) + " m/s", true));
	return list;
}

QVariantList Pipeline::replayBoxes(const QVariantList &boxes, const QVariantMap &replay, const QVariantMap &values)
{
	if (replay.isEmpty()) { return boxes; }

	const int frame = replay.value("kare_no").toInt(), total = replay.value("toplam").toInt();
	const QString state = replay.value("durum").toString();
	const QString stateText = state == "oynuyor" ? QStringLiteral("oynuyor") : state == "bitti" ? QStringLiteral("bitti")
				  : QStringLiteral("duraklatıldı");
	const QString speedText = replay.value("hiz").toString() == "gercek" ? QStringLiteral("gerçek zaman") : QStringLiteral("kare kare");
	const bool haveValues = !values.isEmpty();
	auto number = [&values](const char *key, int digits) {
		const QVariant v = values.value(key);
		return v.isValid() && !v.isNull() ? trNumber(v.toDouble(), digits) : QStringLiteral("—");
	};
	const QString mode = values.value("mode").toString();
	QVariantList out;

	for (const QVariant &item : boxes) {
		QVariantMap box = item.toMap();
		const QString id = box.value("slot").toString();
		box["replay"] = true;

		if (id == "kare_kaynagi") {
			box["optionText"] = QStringLiteral("kayıttan: ") + replay.value("deneme").toString();
			box["live"] = QStringLiteral("kayıttan: kamera.mkv · kare %1 / %2").arg(frame + 1).arg(total);
			box["brief"] = QStringLiteral("kare %1 / %2").arg(frame + 1).arg(total);
			const int skipped = replay.value("atlanan").toInt();
			box["metrics"] = stateText + " · " + speedText + (skipped > 0 ? QStringLiteral(" · atlanan %1").arg(skipped) : QString());
			box["level"] = 0;
		} else if (id == "gonderici") {
			box["level"] = 1;
			box["live"] = QStringLiteral("gönderilmez (kayıttan oynatma)");
			box["brief"] = QStringLiteral("gönderilmez");
			box["metrics"] = QStringLiteral("PX4'e hiçbir şey gitmez");
		} else if (id == "takip_modu") {
			box["owner"] = mode == "AUTO FOLLOW" ? "follow" : "px4";
			box["option"] = mode;
			box["optionText"] = mode.isEmpty() ? QStringLiteral("—") : mode;
			box["level"] = 1;
			box["live"] = haveValues ? QStringLiteral("o uçuşun kaydı · uzaklık %1 m · görünen %2")
				      .arg(number("range", 1), values.value("visible").isNull() ? QStringLiteral("—")
					   : percent(values.value("visible").toDouble()))
				      : QStringLiteral("o uçuşun kaydı · deneme okunuyor");
			// the arrow beside it says "o uçuşun kaydı"
			box["brief"] = haveValues ? QStringLiteral("kayıtta: uzaklık %1 m").arg(number("range", 1)) : QStringLiteral("deneme okunuyor");
			box["metrics"] = QStringLiteral("iç durum: px4.ulg'de (PlotJuggler)");
			box["groundTruth"] = false;
		} else if (id == "dron") {
			box["owner"] = "px4";
			box["optionText"] = QStringLiteral("PX4'ün kendisi");
			box["level"] = 1;
			box["live"] = haveValues ? QStringLiteral("o uçuşun kaydı · hız %1 m/s · eğim %2°").arg(number("speed", 1), number("tiltDeg", 0))
				      : QStringLiteral("o uçuşun kaydı · deneme okunuyor");
			box["brief"] = haveValues ? QStringLiteral("kayıtta: hız %1 m/s").arg(number("speed", 1)) : QStringLiteral("deneme okunuyor");
			box["metrics"] = QStringLiteral("gercek_degerler.csv'nin o anki satırı");
			box["groundTruth"] = false;
		} else {
			box["rerun"] = true;   // the chain's own blocks run again on the recorded frames
		}

		out << box;
	}

	return out;
}

QVariantList Pipeline::replayArrows(const QVariantList &arrows, const QVariantMap &replay)
{
	if (replay.isEmpty()) { return arrows; }

	QVariantList out = arrows;

	if (out.size() >= 7) {
		out[5] = QVariantMap{{"text", QStringLiteral("kayıttan: gitmez")}, {"flowing", false}};
		out[6] = QVariantMap{{"text", QStringLiteral("o uçuşun kaydı")}, {"flowing", false}};
	}

	if (!out.isEmpty()) {
		QVariantMap first = out[0].toMap();
		first["text"] = QStringLiteral("kare %1").arg(replay.value("kare_no").toInt() + 1);
		out[0] = first;
	}

	return out;
}

QVariantList Pipeline::boxes(bool sim, bool chainRunning, bool statusLive, const QVariantMap &packet, bool px4Connected,
			     const QString &flightMode, double tiltDeg, double altitude, const QVariantMap &follow,
			     const QVariantMap &drone, bool bridgeRunning) const
{
	PipelineInputs in;
	in.sim = sim;
	in.chainRunning = chainRunning;
	in.statusLive = statusLive;
	in.packet = packet;
	in.cards = _cards;
	in.px4Connected = px4Connected;
	in.flightMode = flightMode;
	in.tiltDeg = tiltDeg;
	in.altitude = altitude;
	in.follow = follow;
	in.drone = drone;
	in.bridgeRunning = bridgeRunning;
	return boxes(in);
}

QVariantList Pipeline::arrows(bool sim, bool chainRunning, bool statusLive, const QVariantMap &packet, bool px4Connected,
			      const QString &flightMode, const QVariantMap &follow, const QVariantMap &drone) const
{
	PipelineInputs in;
	in.sim = sim;
	in.chainRunning = chainRunning;
	in.statusLive = statusLive;
	in.packet = packet;
	in.px4Connected = px4Connected;
	in.flightMode = flightMode;
	in.follow = follow;
	in.drone = drone;
	return arrows(in);
}

QString Pipeline::metricLabel(const QString &key)
{
	// the metrics of m12 requirement 15
	static const QVariantMap labels = {
		{"fps", "FPS"}, {"dropped", "Atlanan kare"}, {"latency_ms", "Gecikme (medyan)"},
		{"camera_same", "Kamera değerleri aynı mı"}, {"recall", "Bulma oranı (recall)"}, {"false_alarm", "Yanlış alarm"},
		{"iou_median", "IoU (medyan)"}, {"ms_median", "Süre (medyan)"}, {"ms_p95", "Süre (%95 sınırı)"},
		{"confidence_median", "Confidence (medyan)"}, {"visible_frames", "Görünen kare"},
		{"right_person", "Doğru kişi"}, {"target_true", "\"Hedef var\" kararının doğruluğu"},
		{"err_median_deg", "Açı hatası (medyan)"}, {"err_p95_deg", "Açı hatası (%95 sınırı)"}, {"err_max_deg", "Açı hatası (en çok)"},
		{"alone_median_deg", "Tek başına açı hatası (medyan)"}, {"alone_p95_deg", "Tek başına açı hatası (%95 sınırı)"},
		{"delay_ms", "İstenen gecikme"}, {"her", "Her N karede bir"}, {"age_median_ms", "Ölçülen gecikme (medyan)"},
		{"age_p95_ms", "Ölçülen gecikme (%95 sınırı)"}, {"skipped_share", "Atlanan pay"}, {"msg_hz", "Mesaj / sn"},
		{"sent", "Gönderilen"}, {"shadow", "Shadow mode'da sayılan"}, {"refused", "Reddedilen"}, {"old", "Eski (atılan)"},
		{"window_s", "Pencere (sn)"}, {"frames", "Pencerede kare"},
		{"b_skipped", "B'nin atladığı kare"}   // the live comparison's: B was busy
	};

	if (labels.contains(key)) { return labels.value(key).toString(); }

	QString readable = QString(key).replace('_', ' ');

	if (!readable.isEmpty()) { readable[0] = readable[0].toUpper(); }

	return readable;
}

QString Pipeline::metricUnit(const QString &key)
{
	static const QStringList shares = {"recall", "false_alarm", "right_person", "target_true", "skipped_share"};

	if (shares.contains(key)) { return "%"; }

	if (key.endsWith("_deg")) { return "°"; }

	if (key.endsWith("_ms") || key.startsWith("ms_")) { return "ms"; } // latency_ms, ms_median, ms_p95

	return QString();
}

QString Pipeline::settingLabel(const QString &key)
{
	static const QVariantMap labels = {{"guven", "Confidence eşiği"}, {"gorunen_esigi", "Görünen kısım eşiği"},
		{"gecikme_ms", "Gecikme (ms)"}, {"her", "Her N karede bir"}, {"en_eski_s", "En eski mesaj (sn)"}
	};
	return labels.contains(key) ? labels.value(key).toString() : metricLabel(key);
}

QString Pipeline::flowText(const QString &slot, const QVariantMap &packet)
{
	const QVariantMap s = slotOf(packet, slot);
	const QVariantMap in = s.value("input").toMap(), out = s.value("output").toMap();
	const QVariantList size = slotOf(packet, "kare_kaynagi").value("output").toMap().value("size").toList();
	const QString sizeText = size.size() == 2 ? QStringLiteral("%1×%2").arg(size[0].toInt()).arg(size[1].toInt()) : QStringLiteral("boyu bilinmiyor");
	QString input = "—", output = "—";

	if (s.isEmpty()) { return QStringLiteral("Giren: —\nÇıkan: — (zincir bu slotu bildirmiyor)"); }

	if (slot == "kare_kaynagi") {
		input = QStringLiteral("kamera (%1)").arg(optionText(slot, s.value("option").toString(), QString()));

		if (!out.isEmpty()) {
			output = QStringLiteral("kare %1 (renkli, %2), sim %3 sn · atlanan %4")
				 .arg(told(out, "frame", 0), sizeText, told(out, "t", 1), told(out, "dropped", 0));
		}
	} else if (slot == "algilayici") {
		if (has(in, "frame")) { input = QStringLiteral("kamera karesi %1 (renkli, %2)").arg(told(in, "frame", 0), sizeText); }

		if (has(out, "boxes")) { output = QStringLiteral("%1 kutu (u0, v0, u1, v1, confidence)").arg(told(out, "boxes", 0)); }
	} else if (slot == "hedef_secici") {
		if (has(in, "boxes")) { input = told(in, "boxes", 0) + " kutu"; }

		const QVariant chosen = out.value("selected");
		output = !out.contains("selected") || chosen.isNull() ? QStringLiteral("hedef yok")
			 : QStringLiteral("seçilen %1. kutu (confidence %2)").arg(chosen.toInt() + 1)
			 .arg(trNumber(packet.value("kutular").toList().value(chosen.toInt()).toList().value(4).toDouble(), 2));
	} else if (slot == "pikselden_yon") {
		const QVariantList uv = in.value("uv").toList(), dir = out.value("dir").toList();
		input = uv.size() == 2 ? QStringLiteral("kutunun ortası (u, v) = (%1, %2) px").arg(uv[0].toDouble(), 0, 'f', 0).arg(uv[1].toDouble(), 0, 'f', 0)
			: QStringLiteral("kutu yok");
		const double right = out.value("right_deg").toDouble();
		output = dir.size() == 3 ? QStringLiteral("yön %1° %2, %3° aşağı · (ileri, sağ, aşağı) = (%4; %5; %6)")
			 .arg(trNumber(std::abs(right), 1), right < 0 ? "sol" : "sağ", trNumber(out.value("down_deg").toDouble(), 1),
			      trNumber(dir[0].toDouble(), 3), trNumber(dir[1].toDouble(), 3), trNumber(dir[2].toDouble(), 3))
			 : QStringLiteral("yön yok");
	} else if (slot == "bozucu") {
		// a frame without a target goes through it too, with no direction (a chain that does not tell: as before)
		const bool none = has(in, "target") && !in.value("target").toBool();

		if (has(in, "t")) { input = QStringLiteral("%1, kare zamanı %2 sn").arg(none ? "hedef yok (yön yok)" : "yön", told(in, "t", 1)); }

		output = s.value("status").toString() == "off" ? QStringLiteral("aynı %1 (kapalı: olduğu gibi geçer)").arg(none ? "bilgi" : "yön")
			 : QStringLiteral("aynı %1, gecikmeli · kuyrukta %2 %3").arg(none ? "bilgi" : "yön", told(out, "queued", 0), none ? "kare" : "yön");
	} else if (slot == "gonderici") {
		if (has(in, "target")) { input = in.value("target").toInt() ? QStringLiteral("yön, hedef var") : QStringLiteral("yön, hedef yok"); }

		if (!out.isEmpty()) {
			output = QStringLiteral("AF_LOS sıra %1, gecikme %2 ms, hedef %3%4")
				 .arg(told(out, "seq", 0), told(out, "age_ms", 0), told(out, "target", 0),
				      s.value("mode").toString() == "active" ? QString() : QStringLiteral(" (shadow mode: PX4'e gitmez)"));
		}
	}

	return QStringLiteral("Giren: %1\nÇıkan: %2").arg(input, output);
}

// "%100" only for all of it and "%0" only for none: 0.996 is not perfect, 0.004 is not nothing
QString Pipeline::percentText(double share)
{
	if (share >= 1.0) { return QStringLiteral("%100"); }

	if (share <= 0.0) { return QStringLiteral("%0"); }

	if (share >= 0.9995) { return QStringLiteral(">%99,9"); }

	if (share < 0.0005) { return QStringLiteral("<%0,1"); }

	return "%" + trNumber(share * 100, 1);
}
