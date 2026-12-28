// Task group 5B (the Takip modu and Dron cards): the PX4 bridge's message (m06 requirement 14, Adım 52a schema;
// made-up messages in samples/kopru/, written by make_bridge_samples.py with the follow mode's field names). The reader
// keeps the newest message of each slot and forgets it after 1 s, keeps the last 10 s of samples and counts the state
// machine's changes; the follow mode's four steps become Turkish lines; the pipeline's boxes 7 and 8 come from the
// bridge when it runs; the Follow Target request goes to the request channel and its answer is read (a fake bridge on a
// test port).
#include "pipeline.h"
#include "px4_bridge.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUdpSocket>
#include <QtTest/QtTest>

#include <cmath>

namespace
{
QByteArray sample(const QString &name)
{
	QFile f(QStringLiteral(AF_TEST_DATA "/kopru/") + name);
	return f.open(QIODevice::ReadOnly) ? f.readAll().trimmed() : QByteArray();
}

QVariantMap sampleMap(const QString &name)
{
	return QJsonDocument::fromJson(sample(name)).object().toVariantMap();
}

QVariantMap box(const QVariantList &boxes, const QString &slot)
{
	for (const QVariant &b : boxes) {
		if (b.toMap().value("slot").toString() == slot) { return b.toMap(); }
	}

	return QVariantMap();
}

// The follow mode's filter before its first measurement: NaN in his topic, null in the message
QVariantMap withoutEstimate(QVariantMap message)
{
	const QVariant null = QVariant::fromValue(nullptr);
	QVariantMap out = message.value("output").toMap(), af = out.value("auto_follow").toMap();
	af["filter"] = QVariantMap{{"target_est_ned", QVariantList{null, null}}, {"target_vel_ned", QVariantList{null, null}},
		{"filter_updated", false}};
	out["auto_follow"] = af;
	message["output"] = out;
	return message;
}
}

class TestPx4Bridge : public QObject
{
	Q_OBJECT

private slots:
	void keepsAndForgets();
	void lastTenSecondsAndStateChanges();
	void followStepsInTurkish();
	void pipelineBoxesFromTheBridge();
	void flowDroneAndEstimate();
	void followTargetFlies();
	void speedRequestOfTheFlyingMode();
	void missingIsNotZeroInTheSteps();
	void missingIsNotZeroInTheFlow();
	void missingEstimateIsNotAPlace();
	void followTargetEstimatorNotStarted();
	void followTargetRequest();
	void sticksGoOutWhileOn();
	void whatPx4TookOfTheSticks();
	void availableModesFromTheDronMessage();
	void followOtherFields();
	void losRateEdgeCases();
};

void TestPx4Bridge::keepsAndForgets()
{
	Px4Bridge bridge(0, "127.0.0.1:1", 500);
	QVERIFY(bridge.take(sample("takip_modu.json"), 1000));
	QVERIFY(bridge.take(sample("dron.json"), 1000));
	QCOMPARE(bridge.received(), 2);
	QCOMPARE(bridge.message("takip_modu", 1900).value("option").toString(), QString("auto_follow"));
	QVERIFY(bridge.message("dron", 2100).isEmpty()); // 1 s without a message: the bridge does not run

	QVERIFY(!bridge.take("not json", 1000));
	QVERIFY(!bridge.take("{\"request\": \"mode\"}", 1000));
	QVERIFY(!bridge.take("{\"slot\": \"dron\", \"x\": \"" + QByteArray(Px4Bridge::MAX_BYTES, 'a') + "\"}", 1000));
	QCOMPARE(bridge.dropped(), 3);
}

void TestPx4Bridge::lastTenSecondsAndStateChanges()
{
	Px4Bridge bridge(0, "127.0.0.1:1", 500);
	bridge.take(sample("takip_modu.json"), 1000);        // 152.28 … 152.36, TAKİP
	bridge.take(sample("takip_modu_kayip.json"), 1100);  // 152.38 … 152.56: TAKİP, KAYIP_BEKLE 0.06 s, TAKİP
	bridge.take(sample("takip_modu_kayip.json"), 1150);  // the same samples again: not counted twice
	QVariantMap changes = bridge.transitions();
	QCOMPARE(changes.value("1>2").toInt(), 1);
	QCOMPARE(changes.value("2>1").toInt(), 1);

	QVariantMap series = bridge.series();
	const QVariantList t = series.value("t").toList(), state = series.value("state").toList();
	QCOMPARE(t.size(), 15);
	QCOMPARE(t.last().toDouble(), 0.0);                   // 0 = the newest sample
	QVERIFY(qAbs(t.first().toDouble() + 0.28) < 1e-6);
	QCOMPARE(state.at(7).toInt(), 2);
	QCOMPARE(series.value("speed").toList().at(7).toDouble(), 0.0);

	// PX4 opened again: its clock went back, the samples and the counts start anew
	QJsonObject again = QJsonDocument::fromJson(sample("takip_modu.json")).object();
	QJsonObject out = again.value("output").toObject();
	QJsonObject s = out.value("series").toObject();
	s["t"] = QJsonArray{3.0, 3.02};
	s["speed_cmd"] = QJsonArray{0.0, 0.0};
	s["tilt_deg"] = QJsonArray{0.0, 0.0};
	s["state"] = QJsonArray{0, 1};
	out["series"] = s;
	again["output"] = out;
	bridge.take(QJsonDocument(again).toJson(QJsonDocument::Compact), 1200);
	QCOMPARE(bridge.series().value("t").toList().size(), 2);
	QCOMPARE(bridge.transitions().value("0>1").toInt(), 1);
	QVERIFY(!bridge.transitions().contains("1>2"));
}

void TestPx4Bridge::followStepsInTurkish()
{
	const QVariantList steps = Px4Bridge::stepBoxes(sampleMap("takip_modu.json"), 12.84, 1.6);
	QCOMPARE(steps.size(), 4);
	const QStringList check = steps[0].toMap().value("lines").toStringList();
	QCOMPARE(check.at(0), QString("son örnek: KABUL · gecikme 20 ms"));
	QCOMPARE(check.at(1), QString("kabul 5 940 · ret 3 · \"hedef yok\" 67"));
	QCOMPARE(check.at(2), QString("sıra no 3381 · gecikme 16 ms · hedef var"));
	QCOMPARE(steps[0].toMap().value("level").toInt(), 0);
	QCOMPARE(steps[1].toMap().value("lines").toStringList().at(0), QString("aşağı bakış 33,0° · Altitude farkı 8,3 m"));
	QCOMPARE(steps[1].toMap().value("lines").toStringList().at(2), QString("nişan noktası AF_TGT_HGT 0,86 m"));
	const QStringList filter = steps[2].toMap().value("lines").toStringList();
	QCOMPARE(filter.at(0), QString("tahmini uzaklık 12,7 m (yer: kuzey 41,2 · doğu 13,0 m)"));
	QCOMPARE(filter.at(1), QString("tahmini hedef hızı 1,6 m/s · yeni ölçümle düzeltildi"));
	QCOMPARE(filter.at(2), QString("◆ ground truth: 12,8 m · 1,6 m/s"));
	const QStringList guidance = steps[3].toMap().value("lines").toStringList();
	QCOMPARE(guidance.at(0), QString("tahmini 12,7 m → istenen 11,4 m (fark +1,3 m)"));
	QCOMPARE(guidance.at(1), QString("hız isteği 3,40 m/s (sınır öncesi 3,62)"));
	QCOMPARE(guidance.at(2), QString("burun dönüşü: serbest · burun yönü 7°"));

	// target lost: "hedef yok" is not a fault, it is a warning; a refused sample says why
	const QVariantList lost = Px4Bridge::stepBoxes(sampleMap("takip_modu_kayip_bekle.json"), -1, -1);
	QVERIFY(lost[0].toMap().value("lines").toStringList().at(0).startsWith("son örnek: hedef yok"));
	QCOMPARE(lost[0].toMap().value("level").toInt(), 2);
	QCOMPARE(lost[2].toMap().value("lines").toStringList().at(2), QString("ground truth yok"));
	QCOMPARE(Px4Bridge::checkText("CHECK_AGE"), QString("Ret: yön eski (AF_DATA_TOUT)"));
	// the plain card's red line: the reason alone, only for a refused sample
	QCOMPARE(Px4Bridge::rejectText(sampleMap("takip_modu.json")), QString());
	QCOMPARE(Px4Bridge::rejectText(sampleMap("takip_modu_kayip_bekle.json")), QString());
	QVariantMap refused = sampleMap("takip_modu.json"), out = refused["output"].toMap(), af = out["auto_follow"].toMap();
	af["check_name"] = "CHECK_AGE";
	out["auto_follow"] = af;
	refused["output"] = out;
	const QVariantMap step = Px4Bridge::stepBoxes(refused, -1, -1)[0].toMap();
	QCOMPARE(step.value("level").toInt(), 3);
	QCOMPARE(Px4Bridge::rejectText(refused), QString("yön eski (AF_DATA_TOUT)"));
	QCOMPARE(Px4Bridge::stateText(2), QString("KAYIP_BEKLE"));
	QCOMPARE(Px4Bridge::stepBoxes(QVariantMap(), -1, -1)[0].toMap().value("lines").toStringList().at(0),
		 QString("PX4 köprüsünden mesaj yok"));
}

void TestPx4Bridge::pipelineBoxesFromTheBridge()
{
	PipelineInputs in;
	in.px4Connected = true;
	in.flightMode = "AUTO FOLLOW";
	in.follow = sampleMap("takip_modu.json");
	in.drone = sampleMap("dron.json");
	QVariantList boxes = Pipeline::boxes(in);
	const QVariantMap follow = box(boxes, "takip_modu"), drone = box(boxes, "dron");
	QCOMPARE(follow.value("live").toString(), QString("TAKİP · 12,7 m · hız isteği 3,4 m/s"));
	QCOMPARE(follow.value("owner").toString(), QString("follow"));
	QCOMPARE(follow.value("metrics").toString(), QString("◆ yarısı görüntüde %98,7 · kayıp 26 · en büyük eğim 25°"));
	QVERIFY(follow.value("groundTruth").toBool());
	QCOMPARE(drone.value("live").toString(), QString("eğim 6° · istenen 3,4 ↔ ölçülen 3,3 m/s"));
	QCOMPARE(drone.value("metrics").toString(), QString("hız farkı 0,08 m/s · en büyük eğim 25°"));
	QCOMPARE(Pipeline::arrows(in).at(6).toMap().value("text").toString(), QString("hız isteği 3,4 m/s"));

	// road C: yellow and said
	in.follow = sampleMap("takip_modu_c.json");
	QCOMPARE(box(Pipeline::boxes(in), "takip_modu").value("level").toInt(), 2);
	QVERIFY(box(Pipeline::boxes(in), "takip_modu").value("metrics").toString().startsWith("canlı akış yok: px4-listener"));

	// no bridge: QGC's flight mode; the inside is "not live" in the sim, "after the flight" in real flight
	in.follow.clear();
	in.drone.clear();
	QCOMPARE(box(Pipeline::boxes(in), "takip_modu").value("live").toString(), QString("uçuş modu: AUTO FOLLOW"));
	QCOMPARE(box(Pipeline::boxes(in), "takip_modu").value("metrics").toString(), QString("canlı akış yok: PX4 köprüsü çalışmıyor"));
	in.sim = false;
	QCOMPARE(box(Pipeline::boxes(in), "takip_modu").value("metrics").toString(), QString("iç durum: uçuştan sonra ULog'dan"));
}

void TestPx4Bridge::flowDroneAndEstimate()
{
	QCOMPARE(Px4Bridge::flowText("takip_modu", sampleMap("takip_modu.json")),
		 QString("Giren: AF_LOS sıra 3381, gecikme 16 ms, hedef var\n"
			 "Çıkan: hız isteği (3,38; 0,36) m/s (kuzey, doğu) · burun yönü 7° · Altitude 9,2 m"));
	QCOMPARE(Px4Bridge::flowText("dron", sampleMap("dron.json")),
		 QString("Giren: hız isteği (3,38; 0,36; —) m/s (kuzey, doğu, aşağı)\n"
			 "Çıkan: ölçülen hız (3,29; 0,31; 0,01) m/s · eğim 6,0° · açısal hız 12°/s"));
	QCOMPARE(Px4Bridge::flowText("dron", QVariantMap()), QString("Giren: —\nÇıkan: — (PX4 köprüsü çalışmıyor: sim_px4_kopru)"));
	QCOMPARE(Px4Bridge::droneLines(sampleMap("dron.json")).at(0), QString("istenen 3,40 m/s ↔ ölçülen 3,30 m/s (fark 0,10)"));

	// The follow mode's estimate (NED north 41.2, east 13.0) in Gazebo's world: x east, y north; the local frame
	// starts at (0, 0)
	QVariantMap world = Px4Bridge::estimateInWorld(sampleMap("takip_modu.json"), sampleMap("dron.json"), 5, 12);
	QVERIFY(qAbs(world.value("x").toDouble() - 13.0) < 1e-9 && qAbs(world.value("y").toDouble() - 41.2) < 1e-9);
	QVERIFY(world.value("assumed").toBool());
	// … unless the drone's local position says where it starts
	QVariantMap drone = sampleMap("dron.json");
	QVariantMap out = drone.value("output").toMap();
	out["pos"] = QVariantList{10.0, 3.0};
	drone["output"] = out;
	world = Px4Bridge::estimateInWorld(sampleMap("takip_modu.json"), drone, 5, 12);
	QVERIFY(qAbs(world.value("x").toDouble() - 15.0) < 1e-9 && qAbs(world.value("y").toDouble() - 43.2) < 1e-9);
	QVERIFY(!world.value("assumed").toBool());
}

void TestPx4Bridge::followTargetFlies()
{
	// PX4's own Follow Target flies: its estimator and status in Turkish, its estimate on the top view, box 7 says so
	const QVariantMap ft = sampleMap("takip_modu_ft.json");
	const QStringList lines = Px4Bridge::followTargetLines(ft);
	QCOMPARE(lines.size(), 4);
	QCOMPARE(lines.at(0), QString("konum tahmini: geçerli · füzyon 812"));
	QCOMPARE(lines.at(1), QString("insanın tahmini yeri kuzey 40,0 · doğu 14,0 m · hızı 1,5 m/s"));
	QCOMPARE(lines.at(2), QString("takip açısı 180° (FLW_TGT_FA) · yörünge açısı isteği 191° · dönüş 0°/s"));
	QCOMPARE(lines.at(3), QString("insanın gidiş yönü 11° · acil yükselme: hayır"));
	QCOMPARE(Px4Bridge::flowText("takip_modu", ft), QString("Giren: insanın paylaşılan konumu (FOLLOW_TARGET; simde "
			"sim_konum_paylas)\nÇıkan: PX4'ün Follow Target'ının hız isteği (Dron kartında \"istenen\")"));
	QCOMPARE(Px4Bridge::followTargetLines(sampleMap("takip_modu.json")).at(0),
		 QString("Follow Target'ın topic'leri (follow_target_estimator, follow_target_status) akışta yok"));

	const QVariantMap drone = sampleMap("dron.json");
	QVariantMap world = Px4Bridge::modeEstimate(ft, drone, 5, 12);
	QCOMPARE(world.value("who").toString(), QString("Follow Target"));
	QVERIFY(qAbs(world.value("x").toDouble() - 14.0) < 1e-9 && qAbs(world.value("y").toDouble() - 40.0) < 1e-9);
	world = Px4Bridge::modeEstimate(sampleMap("takip_modu.json"), drone, 5, 12); // AUTO FOLLOW active: the follow mode's
	QCOMPARE(world.value("who").toString(), QString("AUTO FOLLOW"));
	QVERIFY(qAbs(world.value("x").toDouble() - 13.0) < 1e-9);
	QVariantMap hold = ft;
	hold["option"] = "hold";
	QVERIFY(Px4Bridge::modeEstimate(hold, drone, 5, 12).isEmpty()); // Hold: no mode's estimate

	PipelineInputs in;
	in.px4Connected = true;
	in.flightMode = "Follow Target";
	in.follow = ft;
	QCOMPARE(box(Pipeline::boxes(in), "takip_modu").value("live").toString(), QString("Follow Target (PX4) · konum tahmini geçerli"));
	QCOMPARE(box(Pipeline::boxes(in), "takip_modu").value("owner").toString(), QString("px4"));
	in.follow = hold;
	QCOMPARE(box(Pipeline::boxes(in), "takip_modu").value("live").toString(), QString("Hold (PX4) · yerinde bekliyor"));
}

void TestPx4Bridge::speedRequestOfTheFlyingMode()
{
	// The arrow from Takip modu to Dron tells what the flying mode asks. The follow module runs beside every mode
	// and leaves vel_cmd NaN while his mode is not active: null in the message (measured 04.12, Follow Target: all
	// samples), not 0
	auto withCommand = [](QVariantMap message, const QVariantList & cmd) {
		QVariantMap out = message.value("output").toMap(), af = out.value("auto_follow").toMap(), guidance = af.value("guidance").toMap();
		guidance["vel_cmd"] = cmd;
		af["guidance"] = guidance;
		out["auto_follow"] = af;
		message["output"] = out;
		return message;
	};
	auto asked = [](const QVariant & speed) {
		QVariantMap drone = sampleMap("dron.json"), out = drone.value("output").toMap();
		out["speed_sp"] = speed;
		drone["output"] = out;
		return drone;
	};
	const QVariant null = QVariant::fromValue(nullptr);
	auto arrow = [](const PipelineInputs & in) { return Pipeline::arrows(in).at(6).toMap().value("text").toString(); };

	PipelineInputs in;
	in.px4Connected = true;
	in.follow = sampleMap("takip_modu_ft.json"); // vel_cmd: null, null
	in.drone = asked(1.2);
	QCOMPARE(arrow(in), QString("hız isteği 1,2 m/s")); // PX4's Follow Target: the same number as Dron's "istenen"
	QVERIFY(box(Pipeline::boxes(in), "dron").value("live").toString().contains("istenen 1,2 "));
	in.follow = withCommand(in.follow, {0.0, 0.0});
	QCOMPARE(arrow(in), QString("hız isteği 1,2 m/s")); // a number of the mode that does not fly is not shown
	in.drone = asked(9.94);
	QCOMPARE(arrow(in), QString("hız isteği 9,9 m/s"));
	in.drone = asked(10.4);
	QCOMPARE(arrow(in), QString("hız isteği 10 m/s"));  // one line under the arrow: no decimal
	in.drone = asked(0.0);
	QCOMPARE(arrow(in), QString("hız isteği 0,0 m/s")); // asked to stand still: a real 0
	in.drone = asked(null);
	QCOMPARE(arrow(in), QString("hız isteği"));          // nothing asked: no number
	in.drone.clear();
	QCOMPARE(arrow(in), QString("hız isteği"));

	QVariantMap other = sampleMap("takip_modu_ft.json");
	other["option"] = "hold";
	in.follow = other;
	in.drone = asked(0.4);
	QCOMPARE(arrow(in), QString("hız isteği 0,4 m/s")); // Hold
	other["option"] = "yok";
	in.follow = other;
	QCOMPARE(arrow(in), QString("hız isteği"));          // takeoff, landing …: Takip modu asks for nothing

	in.follow = sampleMap("takip_modu.json");
	QCOMPARE(arrow(in), QString("hız isteği 3,4 m/s")); // AUTO FOLLOW flies: the follow mode's number
	in.follow = withCommand(in.follow, {null, null});
	QCOMPARE(arrow(in), QString("hız isteği"));          // … which he has not told yet
	QVERIFY(box(Pipeline::boxes(in), "takip_modu").value("live").toString().endsWith("hız isteği — m/s"));
}

// PX4's NaN comes as null: "—", never a 0 nobody told. A real 0 stays 0.
void TestPx4Bridge::missingIsNotZeroInTheSteps()
{
	// KAYIP_BEKLE: the mode asks to stand still (a real 0) and has no law, no range
	QVariantList steps = Px4Bridge::stepBoxes(sampleMap("takip_modu_kayip_bekle.json"), -1, -1);
	QStringList guidance = steps[3].toMap().value("lines").toStringList();
	QCOMPARE(guidance.at(0), QString("tahmini — m → istenen — m (fark — m)"));
	QCOMPARE(guidance.at(1), QString("hız isteği 0,00 m/s (sınır öncesi —)"));
	QCOMPARE(steps[3].toMap().value("level").toInt(), 0);

	// his mode does not fly: it asks for nothing
	steps = Px4Bridge::stepBoxes(sampleMap("takip_modu_ft.json"), -1, -1);
	guidance = steps[3].toMap().value("lines").toStringList();
	QCOMPARE(guidance.at(1), QString("hız isteği — m/s (sınır öncesi —)"));
	QCOMPARE(steps[3].toMap().value("level").toInt(), 1);

	// no measurement yet, or none for AF_DATA_TOUT: the filter has no estimate
	steps = Px4Bridge::stepBoxes(withoutEstimate(sampleMap("takip_modu_kayip_bekle.json")), -1, -1);
	const QStringList filter = steps[2].toMap().value("lines").toStringList();
	QCOMPARE(filter.at(0), QString("tahmini uzaklık — m"));
	QCOMPARE(filter.at(1), QString("tahmini hedef hızı — m/s"));
	QCOMPARE(steps[2].toMap().value("level").toInt(), 1);
}

void TestPx4Bridge::missingIsNotZeroInTheFlow()
{
	// AUTO FOLLOW asks for a height, not for a vertical speed: only the third number is missing
	QVariantMap drone = sampleMap("dron.json");
	QVERIFY(Px4Bridge::flowText("dron", drone).startsWith("Giren: hız isteği (3,38; 0,36; —) m/s"));
	drone["input"] = QVariantMap{{"vel_sp", QVariantList{0.0, 0.0, 0.0}}};
	QVERIFY(Px4Bridge::flowText("dron", drone).startsWith("Giren: hız isteği (0,00; 0,00; 0,00) m/s")); // a real 0
	const QVariant null = QVariant::fromValue(nullptr);
	drone["input"] = QVariantMap{{"vel_sp", QVariantList{null, null, null}}};
	QVERIFY(Px4Bridge::flowText("dron", drone).startsWith("Giren: hız isteği — m/s"));

	QVariantMap takeoff = sampleMap("takip_modu_ft.json"); // takeoff: no following mode flies, the follow mode's asks for nothing
	takeoff["option"] = "yok";
	QVERIFY(Px4Bridge::flowText("takip_modu", takeoff).endsWith("Çıkan: hız isteği — m/s (kuzey, doğu) · burun yönü —° · Altitude — m"));
}

void TestPx4Bridge::missingEstimateIsNotAPlace()
{
	// the top view draws a cross where x is told: without an estimate none (old code: at PX4's start)
	const QVariantMap drone = sampleMap("dron.json");
	QVERIFY(!Px4Bridge::modeEstimate(withoutEstimate(sampleMap("takip_modu.json")), drone, 5, 12).contains("x"));
	QVERIFY(Px4Bridge::modeEstimate(sampleMap("takip_modu.json"), drone, 5, 12).contains("x"));

	// a drone position that is not told is not (0, 0): the start is assumed and said
	QVariantMap unknown = drone, out = unknown.value("output").toMap();
	out["pos"] = QVariantList{QVariant::fromValue(nullptr), QVariant::fromValue(nullptr)};
	unknown["output"] = out;
	const QVariantMap world = Px4Bridge::estimateInWorld(sampleMap("takip_modu.json"), unknown, 5, 12);
	QVERIFY(world.value("assumed").toBool());
	QVERIFY(qAbs(world.value("x").toDouble() - 13.0) < 1e-9);
}

void TestPx4Bridge::followTargetEstimatorNotStarted()
{
	// PX4's estimator right after its mode starts: all NaN until the person's first position comes
	const QVariant null = QVariant::fromValue(nullptr);
	QVariantMap message = sampleMap("takip_modu_ft.json"), out = message.value("output").toMap(), ft = out.value("follow_target").toMap();
	QVariantMap estimator = ft.value("estimator").toMap();
	estimator["valid"] = false;
	estimator["pos_est"] = QVariantList{null, null, null};
	estimator["vel_est"] = QVariantList{null, null, null};
	ft["estimator"] = estimator;
	out["follow_target"] = ft;
	message["output"] = out;
	QCOMPARE(Px4Bridge::followTargetLines(message).at(1), QString("insanın tahmini yeri — · hızı — m/s"));
}

void TestPx4Bridge::followTargetRequest()
{
	QUdpSocket fake; // the bridge's request channel
	QVERIFY(fake.bind(QHostAddress(QHostAddress::LocalHost), 0));
	Px4Bridge bridge(0, QStringLiteral("127.0.0.1:%1").arg(fake.localPort()), 500);
	QSignalSpy answered(&bridge, &Px4Bridge::answered);

	auto answer = [&](const QByteArray & reply) {
		QTRY_VERIFY_WITH_TIMEOUT(fake.hasPendingDatagrams(), 2000);
		QByteArray request(int(fake.pendingDatagramSize()), 0);
		QHostAddress from;
		quint16 port = 0;
		fake.readDatagram(request.data(), request.size(), &from, &port);
		const QVariantMap r = QJsonDocument::fromJson(request).object().toVariantMap();
		QCOMPARE(r.value("request").toString(), QString("mode"));
		QCOMPARE(r.value("mode").toString(), QString("follow_target"));

		if (!reply.isEmpty()) { fake.writeDatagram(reply, from, port); }
	};

	QVERIFY(bridge.requestFollowTarget());
	QVERIFY(bridge.waiting());
	answer("{\"request\": \"mode\", \"mode\": \"follow_target\", \"result\": \"accepted\", \"reason\": null, \"t_sim\": 12.0}");
	QTRY_VERIFY_WITH_TIMEOUT(!bridge.waiting(), 2000);
	QCOMPARE(bridge.answerResult(), QString("accepted"));
	QCOMPARE(bridge.answer(), QString("PX4 kabul etti: Follow Target"));

	QVERIFY(bridge.requestFollowTarget());
	answer("{\"request\": \"mode\", \"mode\": \"follow_target\", \"result\": \"rejected\", \"reason\": \"PX4 modu reddetti\"}");
	QTRY_COMPARE_WITH_TIMEOUT(bridge.answerResult(), QString("rejected"), 2000);
	QCOMPARE(bridge.answer(), QString("PX4 reddetti: PX4 modu reddetti"));

	QVERIFY(bridge.requestFollowTarget()); // no answer at all
	answer(QByteArray());
	QTRY_COMPARE_WITH_TIMEOUT(bridge.answerResult(), QString("timeout"), 2000);
	QCOMPARE(bridge.answer(), QString("köprü cevap vermiyor"));
	QCOMPARE(answered.count(), 3);

	QVERIFY(bridge.requestFollowTarget()); // PX4 is closed while it is asked: nothing of it is told of the next PX4
	bridge.forget();
	QVERIFY(!bridge.waiting() && bridge.answer().isEmpty() && bridge.answerResult().isEmpty());
	QTest::qWait(700);                     // nor "köprü cevap vermiyor" later
	QCOMPARE(answered.count(), 3);
}

// Kumanda: 20 datagrams a second while on, none while off, each with the four positions of now
void TestPx4Bridge::sticksGoOutWhileOn()
{
	QUdpSocket fake;
	QVERIFY(fake.bind(QHostAddress(QHostAddress::LocalHost), 0));
	Px4Bridge bridge(0, QStringLiteral("127.0.0.1:%1").arg(fake.localPort()), 500);
	QVariantMap last;
	auto arrived = [&] {
		int n = 0;

		for (; fake.hasPendingDatagrams(); n++) {
			QByteArray d(int(fake.pendingDatagramSize()), 0);
			fake.readDatagram(d.data(), d.size());
			last = QJsonDocument::fromJson(d).object().toVariantMap();
		}

		return n;
	};

	bridge.moveSticks(1, 1, 1, 1); // off: nothing moves, nothing goes
	QTest::qWait(200);
	QCOMPARE(arrived(), 0);
	QCOMPARE(bridge.sticks().value("roll").toDouble(), 0.0);

	bridge.setSticksOn(true);
	QTest::qWait(1000);
	const int n = arrived();
	QVERIFY2(n >= 15 && n <= 22, qPrintable(QString::number(n)));
	QCOMPARE(last.value("request").toString(), QString("sticks"));

	for (const char *name : {"roll", "pitch", "yaw", "throttle"}) { QCOMPARE(last.value(name, 9).toDouble(), 0.0); }

	bridge.moveSticks(0.25, -3, 0.5, qQNaN()); // beyond the end: the end; no number: the centre
	QTest::qWait(150);
	QVERIFY(arrived() > 0);
	QCOMPARE(last.value("roll").toDouble(), 0.25);
	QCOMPARE(last.value("pitch").toDouble(), -1.0);
	QCOMPARE(last.value("yaw").toDouble(), 0.5);
	QCOMPARE(last.value("throttle").toDouble(), 0.0);

	bridge.forget(); // PX4 is gone
	QVERIFY(!bridge.sticksOn());
	QCOMPARE(bridge.sticks().value("pitch").toDouble(), 0.0);
	QTest::qWait(100);
	arrived();
	QTest::qWait(200);
	QCOMPARE(arrived(), 0);
	QVERIFY(!bridge.waiting()); // no answer is awaited
}

void TestPx4Bridge::whatPx4TookOfTheSticks()
{
	auto drone = [](const QVariant & manual, const QString & source = "ulog_akisi") {
		return QVariantMap{{"output", QVariantMap{{"source", source}, {"manual_control", manual}}}};
	};
	const QVariant none = QVariant::fromValue(nullptr);
	const QVariantMap centre{{"roll", 0.0}, {"pitch", 0.0}, {"yaw", 0.0}, {"throttle", 0.0}};
	QVariantMap right = centre, taken = centre, lost = centre;
	right["roll"] = 0.5;
	taken["valid"] = true;
	lost["valid"] = false;
	auto problem = [](bool on, const QVariantMap & sent, const QVariantMap & d, double quiet = 5000) {
		return Px4Bridge::sticksProblem(on, sent, d, quiet);
	};

	QCOMPARE(Px4Bridge::takenSticks(drone(taken)).value("roll").toDouble(), 0.0);
	QVERIFY(Px4Bridge::takenSticks(drone(lost)).isEmpty() && Px4Bridge::takenSticks(drone(none)).isEmpty());

	QCOMPARE(problem(true, centre, drone(taken)), QString());
	QCOMPARE(problem(false, centre, drone(none)), QString());
	QCOMPARE(problem(false, centre, drone(lost)), QString());
	QVERIFY(problem(false, centre, QVariantMap()).startsWith("PX4 köprüsünden mesaj gelmiyor"));
	QVERIFY(problem(false, centre, {{"output", QVariantMap{{"source", "ulog_akisi"}}}}).startsWith("Köprü stickleri tanımıyor"));
	QVERIFY(problem(false, centre, drone(taken)).startsWith("PX4 başka bir kumandayı dinliyor")); // off, and PX4 has one
	QVERIFY(problem(true, right, drone(taken)).startsWith("PX4 başka bir kumandayı dinliyor"));   // not where ours is
	QVERIFY(problem(true, centre, drone(none)).startsWith("PX4 stickleri almıyor"));
	QVERIFY(problem(true, centre, drone(none, "px4-listener")).startsWith("PX4'ün ne aldığı bilinmiyor"));
	QCOMPARE(problem(true, right, drone(taken), 500), QString());   // just moved: PX4 tells five a second
	QCOMPARE(problem(false, centre, drone(taken), 500), QString()); // just turned off
}

// PX4's mode list the bridge asked for on its own link, in its Dron message
void TestPx4Bridge::availableModesFromTheDronMessage()
{
	Px4Bridge bridge(0, "127.0.0.1:1", 500);
	QVERIFY(bridge.take(sample("dron.json"), 1000));
	QVERIFY(bridge.availableModes(1000).isEmpty()); // a bridge of before Adım 62, or no whole list yet: none
	QVERIFY(bridge.take(sample("dron_modlar.json"), 1000));
	const QVariantMap modes = bridge.availableModes(1500);
	QCOMPARE(modes.value("system").toInt(), 1);
	const QVariantList list = modes.value("modes").toList();
	QCOMPARE(list.size(), 15);
	QCOMPARE(list.last().toMap().value("name").toString(), QString("AUTO FOLLOW"));
	QCOMPARE(list.last().toMap().value("custom_mode").toLongLong(), qint64((11u << 24) | (4u << 16)));
	QVERIFY(bridge.availableModes(2100).isEmpty()); // 1 s without a Dron message: the bridge does not run
}

// A field the module adds to auto_follow_status that the bridge does not place in a
// step comes in output.auto_follow.other; the card lists each as "name = value" by name, none when there is none. No
// such name is in the code: whatever is added is shown (the bridge gives no units for them).
void TestPx4Bridge::followOtherFields()
{
	QVERIFY(Px4Bridge::otherFields(sampleMap("takip_modu.json")).isEmpty()); // "other": {}
	QVERIFY(Px4Bridge::otherFields(QVariantMap()).isEmpty());                // no message

	QVariantMap message = sampleMap("takip_modu.json"), out = message.value("output").toMap(),
		    af = out.value("auto_follow").toMap();
	af["other"] = QVariantMap{{"zz_count", 7}, {"a_ratio", 0.25}, {"b_flag", true}, {"c_vec", QVariantList{1.5, QVariant::fromValue(nullptr), -2.0}},
		{"d_none", QVariant::fromValue(nullptr)}, {"e_text", "x"}, {"f_small", 0.00012}, {"g_stamp", 152360000.0}};
	out["auto_follow"] = af;
	message["output"] = out;
	QCOMPARE(Px4Bridge::otherFields(message), (QStringList{"a_ratio = 0,25", "b_flag = evet", "c_vec = (1,5; —; -2)",
						    "d_none = —", "e_text = x", "f_small = 0,0001", "g_stamp = 152360000",
						    "zz_count = 7"}));
	// the same through a JSON datagram, as the bridge sends it (numbers are doubles there)
	Px4Bridge bridge(0, "127.0.0.1:1", 500);
	QByteArray text = sample("takip_modu.json");
	text.replace("\"other\": {}", "\"other\": {\"est_quality\": 0.8731, \"hold_reason\": 2}");
	QVERIFY(bridge.take(text, 1000));
	QCOMPARE(bridge.otherFieldsOf(bridge.message("takip_modu", 1000)),
		 (QStringList{"est_quality = 0,8731", "hold_reason = 2"}));
}

// losRate (blok kartı): how fast the sequence number of the last AF_LOS that reached PX4 grows (the rejected
// ones and the ones lost on the way included). The edges: too short, a sequence that goes back (the chain started
// again), no input (null), no message for a second, the same number again and again (a paused sim: 0)
void TestPx4Bridge::losRateEdgeCases()
{
	Px4Bridge bridge(0, "127.0.0.1:1", 500);
	const auto send = [&bridge](const QVariant &seq, double ms) {
		const QVariantMap input = seq.isValid() ? QVariantMap{{"los_seq", seq}} : QVariantMap();
		const QVariantMap message{{"slot", "takip_modu"}, {"status", "running"},
			{"input", seq.isValid() ? QVariant(input) : QVariant::fromValue(nullptr)}};
		QVERIFY(bridge.take(QJsonDocument::fromVariant(message).toJson(QJsonDocument::Compact), ms));
	};
	const double t0 = 1000000;
	QCOMPARE(bridge.losRate(t0), -1.0); // none came

	send(100, t0);
	send(103, t0 + 100);
	QCOMPARE(bridge.losRate(t0 + 100), -1.0); // less than half a second

	for (int i = 2; i <= 20; i++) { send(100 + 3 * i, t0 + 100 * i); }

	QCOMPARE(bridge.losRate(t0 + 2000), 30.0);
	QCOMPARE(bridge.losRate(t0 + 2900), 30.0);  // the newest message is 0.9 s old
	QCOMPARE(bridge.losRate(t0 + 3100), -1.0);  // more than a second: no fresh message

	// the chain started again: its sequence anew, no mixing with the old one
	send(2, t0 + 3200);
	QCOMPARE(bridge.losRate(t0 + 3200), -1.0);

	for (int i = 1; i <= 10; i++) { send(2 + 3 * i, t0 + 3200 + 100 * i); }

	QCOMPARE(bridge.losRate(t0 + 4200), 30.0);

	// no input (no AF_LOS reaches the follow mode: the bridge's null): forgotten
	send(QVariant(), t0 + 4300);
	QCOMPARE(bridge.losRate(t0 + 4300), -1.0);
	send(40, t0 + 4400);
	QCOMPARE(bridge.losRate(t0 + 4400), -1.0);

	// the same number again and again for more than the window (a paused sim): 0, not "—"
	for (int i = 1; i <= 25; i++) { send(40, t0 + 4400 + 100 * i); }

	QCOMPARE(bridge.losRate(t0 + 6900), 0.0);
}

QTEST_GUILESS_MAIN(TestPx4Bridge)
#include "test_px4_bridge.moc"
