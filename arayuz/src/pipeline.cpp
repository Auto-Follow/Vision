#include "pipeline.h"

#include <cmath>

QString trNumber(double value, int digits)
{
	return QString::number(value, 'f', digits).replace('.', ',');
}

namespace
{
QString percent(double share)
{
	return "%" + trNumber(share * 100, share >= 0.995 || share < 0.1 ? 0 : 1);
}

QVariantMap slotOf(const QVariantMap &packet, const QString &id)
{
	for (const QVariant &v : packet.value("slots").toList()) {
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

// what is on the box's live line, from the slot's own report (m12 requirement 12)
QString liveText(const QString &id, const QVariantMap &slot, const QVariantMap &packet)
{
	const QVariantMap out = slot.value("output").toMap(), settings = slot.value("settings").toMap();
	const double hz = slot.value("hz").toDouble(), ms = slot.value("ms").toDouble();

	if (slot.value("status").toString() == "off") { return slot.value("reason").toString(); }

	if (id == "kare_kaynagi") {
		const QVariantList size = out.value("size").toList();
		return trNumber(hz, 1) + " FPS" + (size.size() == 2 ? QStringLiteral(" · %1 × %2").arg(size[0].toInt()).arg(size[1].toInt()) : QString());
	}

	if (id == "algilayici") {
		return QStringLiteral("%1 kutu · %2 ms · %3 FPS").arg(out.value("boxes").toInt()).arg(trNumber(ms, 0), trNumber(hz, 1));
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

	if (id == "bozucu") {
		return QStringLiteral("gecikme %1 ms · her %2 karede bir").arg(settings.value("gecikme_ms").toInt()).arg(settings.value("her").toInt());
	}

	if (id == "gonderici") {
		const bool active = slot.value("mode").toString() == "active";
		return (active ? QStringLiteral("active mode · AF_LOS %1/sn").arg(trNumber(hz, 1))
			: QStringLiteral("shadow mode: PX4'e gitmez")) + QStringLiteral(" · gecikme %1 ms").arg(trNumber(out.value("age_ms").toDouble(), 0));
	}

	return QString();
}

// the metrics line: ◆ = against the ground truth (m12 requirement 15)
QString metricsText(const QString &id, const QVariantMap &slot, bool sim)
{
	const QVariantMap m = slot.value("metrics").toMap();
	const bool truth = slot.value("ground_truth").toBool();
	const QString mark = truth ? QStringLiteral("◆ ") : QString();
	QStringList parts;

	if (id == "kare_kaynagi") {
		if (has(m, "latency_ms")) { parts << "gecikme " + trNumber(m.value("latency_ms").toDouble(), 0) + " ms"; }

		if (has(m, "dropped")) { parts << QStringLiteral("atlanan %1").arg(m.value("dropped").toInt()); }

		if (has(m, "camera_same")) { parts << (m.value("camera_same").toBool() ? "kamera değerleri AYNI" : "kamera değerleri FARKLI"); }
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
		parts << QStringLiteral("%1 gönderildi · %2 ret").arg(m.value("sent").toInt()).arg(m.value("refused").toInt());
	}

	if (parts.isEmpty()) { return sim ? QStringLiteral("metrik yok") : QStringLiteral("ground truth yok"); }

	return (sim ? mark : QStringLiteral("ground truth yok · ")) + parts.join(" · ");
}

QString ownerOf(const QString &id, const QString &option, const QString &name, const QVariantMap &card)
{
	for (const QVariant &v : card.value("options").toList()) {
		const QVariantMap o = v.toMap();

		if (o.value("option").toString() == option) {
			const QString owner = o.value("owner").toString().toLower();

			if (owner.contains("ortatepe")) { return "ortatepe"; }

			if (owner.contains("kurt")) { return "kurt"; }

			if (owner.contains("px4")) { return "px4"; }

			if (!owner.isEmpty()) { return "us"; }
		}
	}

	if (id == "pikselden_yon" && option.startsWith("ortatepe")) { return "ortatepe"; }

	if (id == "algilayici" && (name.startsWith("v0") || name.contains("ortatepe"))) { return "ortatepe"; } // his models

	return "us";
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
		{"ortatepe_m10", "Ortatepe m10"}, {"sim_gercek_yon", "Ground truth yönü"}, {"gecikme_her", "Gecikme / her N kare"},
		{"af_los", "AF_LOS → PX4"}, {"dosya", "Kendi dosyan"}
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
	const bool version2 = in.packet.value("surum").toInt() >= 2 && in.packet.contains("slots");
	int order = 0;

	for (const QString &id : slotIds()) {
		order++;
		QVariantMap box{{"order", order}, {"slot", id}, {"name", slotName(id)}, {"codeName", slotCodeName(id)}};
		const QVariantMap card = in.cards.value(id).toMap();

		if (card.contains("name")) { box["name"] = card.value("name"); }

		if (card.contains("code_name")) { box["codeName"] = card.value("code_name"); }

		if (id == "takip_modu" || id == "dron") {
			box["owner"] = id == "takip_modu" && in.flightMode == "AUTO FOLLOW" ? "kurt" : "px4";
			box["option"] = id == "takip_modu" ? in.flightMode : QString();
			box["optionText"] = id == "takip_modu" ? (in.px4Connected ? in.flightMode : QStringLiteral("—"))
					    : QStringLiteral("PX4'ün kendisi");
			box["level"] = in.px4Connected ? 0 : 1;
			box["live"] = !in.px4Connected ? QStringLiteral("PX4 bilgisi yok")
				      : id == "takip_modu" ? QStringLiteral("uçuş modu: %1").arg(in.flightMode)
				      : QStringLiteral("eğim %1° · %2 m").arg(trNumber(in.tiltDeg, 0), trNumber(in.altitude, 1));
			box["metrics"] = id == "takip_modu" ? QStringLiteral("iç durum: PX4 köprüsü gelince") : QStringLiteral("izlenir, değişmez");
			box["groundTruth"] = false;
			list << box;
			continue;
		}

		if (!in.chainRunning && !in.statusLive) {
			box.insert({{"option", QString()}, {"optionText", "—"}, {"owner", "us"}, {"level", 1},
				{"live", "zincir çalışmıyor"}, {"metrics", ""}, {"groundTruth", false}});
		} else if (!in.statusLive) {
			box.insert({{"option", QString()}, {"optionText", "—"}, {"owner", "us"}, {"level", 2},
				{"live", "zincirden durum gelmiyor"}, {"metrics", ""}, {"groundTruth", false}});
		} else if (!version2) {
			box.insert({{"option", QString()}, {"optionText", "—"}, {"owner", "us"}, {"level", 1},
				{"live", "zincir slot bildirmiyor (durum sürüm 1)"}, {"metrics", ""}, {"groundTruth", false}});
		} else {
			const QVariantMap slot = slotOf(in.packet, id);

			if (slot.isEmpty()) {
				box.insert({{"option", QString()}, {"optionText", "—"}, {"owner", "us"}, {"level", 1},
					{"live", "zincir bu slotu bildirmiyor"}, {"metrics", ""}, {"groundTruth", false}});
			} else {
				const QString option = slot.value("option").toString(), name = slot.value("name").toString();
				box["option"] = option;
				box["optionText"] = optionText(id, option, name);
				box["owner"] = ownerOf(id, option, name, card);
				box["level"] = levelOf(slot.value("status").toString());
				box["live"] = liveText(id, slot, in.packet);
				box["metrics"] = metricsText(id, slot, in.sim);
				box["groundTruth"] = slot.value("ground_truth").toBool();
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
	const int boxes = detector.value("output").toMap().value("boxes").toInt();
	const bool chosen = !chooser.value("output").toMap().value("selected").isNull()
			    && chooser.value("output").toMap().contains("selected");
	const bool hasDirection = direction.value("output").toMap().contains("dir")
				  && !direction.value("output").toMap().value("dir").isNull();
	const bool active = sender.value("mode").toString() == "active";

	list << arrow(flowing ? "kare " + trNumber(camera.value("hz").toDouble(), 0) + " FPS" : "kare", flowing && camera.value("hz").toDouble() > 0);
	list << arrow(flowing ? QStringLiteral("%1 kutu").arg(boxes) : "kutular", flowing);
	list << arrow(flowing ? (chosen ? "1 kutu" : "hedef yok") : "seçilen kutu", flowing && chosen);
	list << arrow("yön", flowing && hasDirection);
	list << arrow("yön", flowing && hasDirection);
	list << arrow(active ? "AF_LOS " + trNumber(sender.value("metrics").toMap().value("msg_hz").toDouble(), 0) + "/sn"
		      : (flowing ? "shadow: gitmez" : "AF_LOS"), flowing && active);
	list << arrow("hız isteği", in.px4Connected);
	return list;
}

QVariantList Pipeline::boxes(bool sim, bool chainRunning, bool statusLive, const QVariantMap &packet, const QVariantMap &cards,
			     bool px4Connected, const QString &flightMode, double tiltDeg, double altitude) const
{
	PipelineInputs in;
	in.sim = sim;
	in.chainRunning = chainRunning;
	in.statusLive = statusLive;
	in.packet = packet;
	in.cards = cards;
	in.px4Connected = px4Connected;
	in.flightMode = flightMode;
	in.tiltDeg = tiltDeg;
	in.altitude = altitude;
	return boxes(in);
}

QVariantList Pipeline::arrows(bool sim, bool chainRunning, bool statusLive, const QVariantMap &packet, bool px4Connected,
			      const QString &flightMode) const
{
	PipelineInputs in;
	in.sim = sim;
	in.chainRunning = chainRunning;
	in.statusLive = statusLive;
	in.packet = packet;
	in.px4Connected = px4Connected;
	in.flightMode = flightMode;
	return arrows(in);
}

QString Pipeline::metricLabel(const QString &key)
{
	// the metrics of m12 requirement 15
	static const QVariantMap labels = {
		{"fps", "FPS"}, {"dropped", "Atlanan kare"}, {"latency_ms", "Gecikme (ortanca)"},
		{"camera_same", "Kamera değerleri aynı mı"}, {"recall", "Bulma oranı (recall)"}, {"false_alarm", "Yanlış alarm"},
		{"iou_median", "IoU (ortanca)"}, {"ms_median", "Süre (ortanca)"}, {"ms_p95", "Süre (p95)"},
		{"confidence_median", "Confidence (ortanca)"}, {"visible_frames", "Görünen kare"},
		{"right_person", "Doğru kişi"}, {"target_true", "\"Hedef var\" kararının doğruluğu"},
		{"err_median_deg", "Açı hatası (ortanca)"}, {"err_p95_deg", "Açı hatası (p95)"}, {"err_max_deg", "Açı hatası (en çok)"},
		{"alone_median_deg", "Tek başına açı hatası (ortanca)"}, {"alone_p95_deg", "Tek başına açı hatası (p95)"},
		{"delay_ms", "İstenen gecikme"}, {"her", "Her N karede bir"}, {"age_median_ms", "Ölçülen gecikme (ortanca)"},
		{"age_p95_ms", "Ölçülen gecikme (p95)"}, {"skipped_share", "Atlanan pay"}, {"msg_hz", "Mesaj / sn"},
		{"sent", "Gönderilen"}, {"shadow", "Shadow mode'da sayılan"}, {"refused", "Reddedilen"}, {"old", "Eski (atılan)"},
		{"window_s", "Pencere (sn)"}, {"frames", "Pencerede kare"}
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
	static const QVariantMap labels = {{"guven", "Confidence eşiği"}, {"gorunen_esigi", "Görünen eşiği"},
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
		output = QStringLiteral("kare %1 (renkli, %2), sim %3 sn · atlanan %4").arg(out.value("frame").toInt()).arg(sizeText)
			 .arg(trNumber(out.value("t").toDouble(), 1)).arg(out.value("dropped").toInt());
	} else if (slot == "algilayici") {
		input = QStringLiteral("kamera karesi %1 (renkli, %2)").arg(in.value("frame").toInt()).arg(sizeText);
		output = QStringLiteral("%1 kutu (u0, v0, u1, v1, confidence)").arg(out.value("boxes").toInt());
	} else if (slot == "hedef_secici") {
		input = QStringLiteral("%1 kutu").arg(in.value("boxes").toInt());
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
		input = QStringLiteral("yön, kare zamanı %1 sn").arg(trNumber(in.value("t").toDouble(), 1));
		output = s.value("status").toString() == "off" ? QStringLiteral("aynı yön (kapalı: olduğu gibi geçer)")
			 : QStringLiteral("aynı yön, gecikmeli · kuyrukta %1 yön").arg(out.value("queued").toInt());
	} else if (slot == "gonderici") {
		input = in.value("target").toInt() ? QStringLiteral("yön, hedef var") : QStringLiteral("yön, hedef yok");
		output = QStringLiteral("AF_LOS sıra %1, gecikme %2 ms, hedef %3%4").arg(out.value("seq").toInt())
			 .arg(trNumber(out.value("age_ms").toDouble(), 0)).arg(out.value("target").toInt())
			 .arg(s.value("mode").toString() == "active" ? QString() : QStringLiteral(" (shadow mode: PX4'e gitmez)"));
	}

	return QStringLiteral("Giren: %1\nÇıkan: %2").arg(input, output);
}

