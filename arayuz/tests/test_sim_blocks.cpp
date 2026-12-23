// Task group 5C: the SİM row live (m06 requirement 13, Adım 51). The reader keeps the newest message of every slot and
// throws away what is not one; a slot silent for 2 s is "bilgi yok"; the chips' lines and the cards' sentences are made
// from messages recorded in m06's headless trial (samples/sim/, sk's run 2), and a message published on Gazebo's topic
// reaches the reader (in a GZ_PARTITION of its own, on 127.0.0.1).
#include "camera_source.h" // nowMs
#include "sim_blocks.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest/QtTest>

#include <atomic>
#include <cmath>
#include <thread>

#include <gz/transport/Node.hh>

namespace
{
QList<QByteArray> lines(const QString &name)
{
	QFile f(QStringLiteral(AF_TEST_DATA "/sim/") + name);
	QList<QByteArray> result;

	if (!f.open(QIODevice::ReadOnly)) { return result; }

	for (const QByteArray &line : f.readAll().split('\n')) {
		if (!line.trimmed().isEmpty()) { result << line; }
	}

	return result;
}

QVariantMap chip(const QVariantList &chips, const QString &slot)
{
	for (const QVariant &c : chips) {
		if (c.toMap().value("slot").toString() == slot) { return c.toMap(); }
	}

	return QVariantMap();
}

SimRowInputs scene(double now)
{
	SimRowInputs in;
	in.world = "duz_alan";
	in.personHeight = 1.72;
	in.sceneLive = true;
	in.route = "takip_testi";
	in.section = "slalom";
	in.percent = 58;
	in.flightMode = "AUTO FOLLOW";
	in.nowMs = now;
	return in;
}
}

class TestSimBlocks : public QObject
{
	Q_OBJECT

private slots:
	void initTestCase();
	void keepsTheNewestOfEachSlot();
	void silentForTwoSeconds();
	void chipsFromRecordedMessages();
	void offNoDataAndWarnings();
	void flowTextsAndRecordFiles();
	void positionsInTheDronesFrame();
	void messagesThroughGazebo();
	void destroyedWhileMessagesArrive();
	void streamLinesOfTheKamera();
};

void TestSimBlocks::initTestCase()
{
	// before the first gz-transport node of this program exists
	qputenv("GZ_PARTITION", QByteArray("af_sinama_sim_") + QByteArray::number(QCoreApplication::applicationPid()));
	qputenv("GZ_IP", "127.0.0.1");
}

void TestSimBlocks::keepsTheNewestOfEachSlot()
{
	SimBlocks blocks(false);
	const QList<QByteArray> run = lines("kosu.jsonl");
	QCOMPARE(run.size(), 3);

	for (const QByteArray &line : run) { QVERIFY(blocks.take(line, 1000)); }

	QCOMPARE(blocks.received(), 3);
	QCOMPARE(blocks.message("kayit", 1000).value("output").toMap().value("folder").toString(), QString("2026-11-28_03-57-23_sk_B1"));
	QCOMPARE(blocks.message("ground_truth", 1000).value("program").toString(), QString("sim_kutu_paylas"));

	// thrown away and counted: not JSON, no slot, over 8 KB
	QVERIFY(!blocks.take("not json", 1000));
	QVERIFY(!blocks.take("{\"status\": \"running\"}", 1000));
	QVERIFY(!blocks.take("{\"slot\": \"kayit\", \"x\": \"" + QByteArray(SimBlocks::MAX_BYTES, 'a') + "\"}", 1000));
	QCOMPARE(blocks.dropped(), 3);
	QCOMPARE(blocks.received(), 3);

	// a newer message of the same slot replaces the older one
	QVERIFY(blocks.take(lines("kapali.jsonl").at(1), 1100));
	QCOMPARE(blocks.message("kayit", 1100).value("status").toString(), QString("off"));
}

void TestSimBlocks::silentForTwoSeconds()
{
	SimBlocks blocks(false);

	for (const QByteArray &line : lines("kosu.jsonl")) { blocks.take(line, 1000); }

	QVERIFY(!blocks.message("ground_truth", 2900).isEmpty());
	QVERIFY(blocks.message("ground_truth", 3100).isEmpty());
	const QVariantMap truth = chip(blocks.chips(scene(3100)), "ground_truth");
	QCOMPARE(truth.value("level").toInt(), 1);
	QCOMPARE(truth.value("live").toString(), QString("bilgi yok: sim_kutu_paylas çalışmıyor"));
	QCOMPARE(chip(blocks.chips(scene(3100)), "kayit").value("live").toString(), QString("bilgi yok: sim_kayit çalışmıyor"));
	// nothing came at all: the same words; the card's "Kapalı" option for the ground truth
	SimBlocks none(false);
	QCOMPARE(chip(none.chips(scene(0)), "konum_kaynagi").value("live").toString(),
		 QString("bilgi yok: sim_konum_paylas çalışmıyor"));
	QCOMPARE(none.cardInfo("ground_truth", scene(0)).value("option").toString(), QString("kapali"));
}

void TestSimBlocks::chipsFromRecordedMessages()
{
	SimBlocks blocks(false);

	for (const QByteArray &line : lines("kosu.jsonl")) { blocks.take(line, 1000); }

	const QVariantList chips = blocks.chips(scene(1200));
	QCOMPARE(chips.size(), 6);
	QCOMPARE(chips[0].toMap().value("slot").toString(), QString("dunya_insan"));
	QCOMPARE(chips[5].toMap().value("slot").toString(), QString("follow_target"));

	QCOMPARE(chip(chips, "dunya_insan").value("live").toString(), QString("duz_alan · insan 1,72 m"));
	QCOMPARE(chip(chips, "dunya_insan").value("order").toInt(), 9);
	QCOMPARE(chip(chips, "rota").value("live").toString(), QString("takip_testi · slalom %58"));

	const QVariantMap truth = chip(chips, "ground_truth");
	QCOMPARE(truth.value("level").toInt(), 0);
	QCOMPARE(truth.value("live").toString(), QString("görünen %100 · 26,8 m"));
	QCOMPARE(truth.value("metrics").toString(), QString("29,4 mesaj/sn · hedef var payı %100"));
	QVERIFY(truth.value("truthSource").toBool());
	QVERIFY(!truth.value("groundTruth").toBool());

	const QVariantMap record = chip(chips, "kayit");
	QCOMPARE(record.value("live").toString(), QString("00:18 · 13,6 MB"));
	QCOMPARE(record.value("metrics").toString(), QString("dosyalar 5/5 · RTF 1,00"));

	const QVariantMap position = chip(chips, "konum_kaynagi");
	QCOMPARE(position.value("live").toString(), QString("◆ hata 2,2 m · 4/sn"));
	QVERIFY(position.value("groundTruth").toBool());
	QCOMPARE(position.value("metrics").toString(), QString("◆ konum hatası medyan 2,18 m · %95 sınırı 4,07 m (son 30 sn)"));

	// the position line: Follow Target uses the position only in its own mode
	QCOMPARE(chip(chips, "follow_target").value("live").toString(), QString("kullanılmıyor"));
	SimRowInputs follow = scene(1200);
	follow.flightMode = "Follow Target";
	QCOMPARE(chip(blocks.chips(follow), "follow_target").value("level").toInt(), 0);
	follow.nowMs = 9000; // the position stopped coming
	QCOMPARE(chip(blocks.chips(follow), "follow_target").value("level").toInt(), 2);

	// the catalogue's names win; the sim closed
	SimRowInputs closed = scene(1200);
	closed.sceneLive = false;
	closed.cards = QVariantMap{{"dunya_insan", QVariantMap{{"name", "Dünya ve insan"}, {"order", 9}}}};
	QCOMPARE(chip(blocks.chips(closed), "dunya_insan").value("live").toString(), QString("sim kapalı (duz_alan)"));
	QCOMPARE(chip(blocks.chips(closed), "dunya_insan").value("name").toString(), QString("Dünya ve insan"));
	QCOMPARE(chip(blocks.chips(closed), "rota").value("level").toInt(), 1);
}

void TestSimBlocks::offNoDataAndWarnings()
{
	SimBlocks blocks(false);

	for (const QByteArray &line : lines("kapali.jsonl")) { blocks.take(line, 1000); }

	QVariantList chips = blocks.chips(scene(1000));
	QCOMPARE(chip(chips, "ground_truth").value("live").toString(), QString("kapalı: durduruldu"));
	QCOMPARE(chip(chips, "kayit").value("live").toString(), QString("kapalı: kayıt bitti: 2026-11-28_03-57-23_sk_B1"));
	QCOMPARE(chip(chips, "kayit").value("level").toInt(), 1);

	for (const QByteArray &line : lines("veri_yok.jsonl")) { blocks.take(line, 1000); }

	chips = blocks.chips(scene(1000));
	QCOMPARE(chip(chips, "konum_kaynagi").value("live").toString(), QString("veri yok: PX4 bekleniyor"));
	QCOMPARE(chip(chips, "ground_truth").value("level").toInt(), 1);

	blocks.take(lines("uyari.jsonl").at(0), 1000);
	const QVariantMap record = chip(blocks.chips(scene(1000)), "kayit");
	QCOMPARE(record.value("level").toInt(), 2);
	QCOMPARE(record.value("live").toString(), QString("00:18 · 13,6 MB · 2 uyarı"));
	QVERIFY(record.value("reason").toString().startsWith("video yayını gelmiyor"));
}

void TestSimBlocks::flowTextsAndRecordFiles()
{
	SimBlocks blocks(false);

	for (const QByteArray &line : lines("kosu.jsonl")) { blocks.take(line, 1000); }

	QCOMPARE(blocks.flowText("ground_truth", scene(1000)),
		 QString("Giren: dronun, kameranın ve insanın konumları (kare sim 103,3 sn, konumların gecikmesi 0 ms)\n"
			 "Çıkan: kutu (1264, 47)–(1304, 166) px · görünen %100 · yön 4,3° sağ, 18,0° aşağı · 26,8 m · "
			 "hedef var"));
	QCOMPARE(blocks.flowText("konum_kaynagi", scene(1000)),
		 QString("Giren: ground truth konumu (25,50; -2,08) m (x doğu, y kuzey)\n"
			 "Çıkan: FOLLOW_TARGET · paylaşılan konum (23,22; -1,04) m · hız (0,11; -0,96) m/s · "
			 "modelin hatası 2,51 m"));
	QCOMPARE(blocks.flowText("kayit", scene(1000)),
		 QString("Giren: PX4 instance 15 · Gazebo partition claude_sk\n"
			 "Çıkan: 2026-11-28_03-57-23_sk_B1/ · video yayin · 00:18 (gerçek saat 00:18) · RTF 1,00"));
	QCOMPARE(blocks.flowText("kayit", scene(5000)), QString("Giren: —\nÇıkan: — (bilgi yok: sim_kayit çalışmıyor)"));
	QVERIFY(blocks.flowText("rota", scene(1000)).endsWith("insanın yürüyüşü · takip_testi slalom"));
	// hiz (05.12): the plugin's own message tells the speed of the "git" lines in force
	QVERIFY(blocks.take(R"({"surum": 1, "program": "InsanHareket", "t_sim": 1.0, "slot": "rota", "option": "takip_testi", "status": "running", "ayarlar": {"secilen_hiz_m_s": 3.5}})", 1000));
	QVERIFY(blocks.flowText("rota", scene(1000)).endsWith("insanın yürüyüşü · takip_testi slalom · hız 3,5 m/s (rotanın git hızları yerine)"));
	QVERIFY(blocks.take(R"({"surum": 1, "program": "InsanHareket", "t_sim": 1.5, "slot": "rota", "option": "takip_testi", "status": "running", "ayarlar": {"secilen_hiz_m_s": null}})", 1000));
	QVERIFY(blocks.flowText("rota", scene(1000)).endsWith("takip_testi slalom · hız rotadaki gibi"));

	// the record's files: the four of every record first, then the chain's (by name); a file not written is "—"
	const QVariantList files = SimBlocks::recordFiles(QJsonDocument::fromJson(lines("uyari.jsonl").at(0)).object().toVariantMap());
	QStringList names;

	for (const QVariant &f : files) { names << f.toMap().value("name").toString(); }

	QCOMPARE(names, QStringList({"px4.ulg", "kamera.mkv", "gercek_degerler.csv", "olaylar.txt", "af_los.csv", "algilama.csv"}));
	QVERIFY(files[0].toMap().value("present").toBool());
	QVERIFY(qAbs(files[0].toMap().value("mb").toDouble() - 5.5119) < 1e-9);
	QVERIFY(!files[1].toMap().value("present").toBool());
	QCOMPARE(SimBlocks::clockText(161), QString("02:41"));
	QCOMPARE(SimBlocks::clockText(3725), QString("1:02:05"));

	// what a card of the two boxes without a message shows
	const QVariantMap world = blocks.cardInfo("dunya_insan", scene(1000));
	QCOMPARE(world.value("option").toString(), QString("duz_alan"));
	QCOMPARE(world.value("ayarlar").toMap().value("insan_boyu").toDouble(), 1.72);
	QCOMPARE(blocks.cardInfo("rota", scene(1000)).value("option").toString(), QString("takip_testi"));
}

void TestSimBlocks::positionsInTheDronesFrame()
{
	// drone at (10, 0) with its nose to the east (yaw 0): 10 m further east is ahead, south is to the right
	QVariantMap p = SimBlocks::toDroneFrame(20, 0, 10, 0, 0);
	QVERIFY(qAbs(p.value("ahead").toDouble() - 10) < 1e-9 && qAbs(p.value("right").toDouble()) < 1e-9);
	p = SimBlocks::toDroneFrame(10, -5, 10, 0, 0);
	QVERIFY(qAbs(p.value("right").toDouble() - 5) < 1e-9);
	// nose to the north (yaw 90°): north is ahead, east is to the right
	p = SimBlocks::toDroneFrame(10, 10, 10, 0, M_PI / 2);
	QVERIFY(qAbs(p.value("ahead").toDouble() - 10) < 1e-9);
	p = SimBlocks::toDroneFrame(15, 0, 10, 0, M_PI / 2);
	QVERIFY(qAbs(p.value("right").toDouble() - 5) < 1e-9);
}

void TestSimBlocks::messagesThroughGazebo()
{
	SimBlocks blocks(true);
	gz::transport::Node node;
	auto publisher = node.Advertise<gz::msgs::StringMsg>(SimBlocks::TOPIC);
	QTRY_VERIFY_WITH_TIMEOUT(publisher.HasConnections(), 5000); // discovery
	gz::msgs::StringMsg msg;
	msg.set_data(lines("kosu.jsonl").at(1).toStdString());
	QVERIFY(publisher.Publish(msg));
	QTRY_VERIFY_WITH_TIMEOUT(!blocks.messageOf("kayit").isEmpty(), 5000);
	QCOMPARE(blocks.received(), 1);
	msg.set_data("not json");
	publisher.Publish(msg);
	QTRY_COMPARE_WITH_TIMEOUT(blocks.dropped(), 1, 5000);
}

// 29.11: the interface crashed on closing in the sim ("double free or corruption"): the gz node was the first member,
// so it was destroyed last, after the lock and the queue its callback writes to. Messages keep coming while readers are
// made and destroyed: no callback may touch a destroyed reader.
void TestSimBlocks::destroyedWhileMessagesArrive()
{
	std::atomic<bool> stop{false};
	std::atomic<int> sent{0};
	std::thread sender([&] {
		gz::transport::Node node;
		auto publisher = node.Advertise<gz::msgs::StringMsg>(SimBlocks::TOPIC);
		gz::msgs::StringMsg msg;
		msg.set_data(lines("kosu.jsonl").at(1).toStdString());

		while (!stop) {
			publisher.Publish(msg);
			sent++;
		}
	});

	for (int i = 0; i < 150; i++) {
		auto blocks = std::make_unique<SimBlocks>(true);
		QTest::qWait(i % 10 == 0 ? 50 : 3);
	}

	stop = true;
	sender.join();
	QVERIFY(sent > 1000);
}

// spec 14c: the Kamera card's "yayın" lines. Live: the Kayıt box's message in m06 Adım 53q's form (output.stream,
// metrikler.missing_frames); a playback: rd's real card (kanit_rd/sim/2026-11-29_01-14-59_rd_a/deneme.yaml). Nothing that is
// not measured becomes 0 or %0.
void TestSimBlocks::streamLinesOfTheKamera()
{
	const QString source = QStringLiteral("k2'nin 27.11 ölçümü (aynı yayın yolu): 412 yayın karesi en benzer Gazebo karesiyle "
					      "eşlendi, ortanca 60 ms, %90'ı 48-68 ms; her denemede ölçülmez");
	auto noZero = [](const QStringList &lines) {
		for (const QString &l : lines) {
			if (l.contains("%0") || l.contains("kopya kare 0")) { return false; }
		}
		return true;
	};
	const QVariantMap recording{{"output", QVariantMap{{"recording", true}, {"video", "yayin"},
							{"stream", QVariantMap{{"delay_ms", 60.0}, {"frames", 300}, {"gazebo_frames", 302},
									       {"copies", QVariant()}}}}},
				    {"metrikler", QVariantMap{{"missing_frames", 2}}}};
	const QStringList live = SimBlocks::streamLines(recording, {{"delayMs", 60.0}, {"delaySource", source}}, false);
	QCOMPARE(live, (QStringList{"yayın · canlı kayıt · video yayin (QGC'ye giden UDP 5600 H.264 yayını)",
				   "gecikme: 60 ms, sabit (her denemede ölçülmez; k2'nin 27.11 ölçümü (aynı yayın yolu))",
				   "kodlama: kayıt bitince karta yazılır", "kare 300 · Gazebo'nun karesi 302 · eksik 2",
				   "kopya kare yok (ölçülmez: GstCameraSystem kare tekrarlamaz)"}));
	QVERIFY(noZero(live));
	// 720p: Gazebo's own stamp, copies counted; a measured 0 is a 0
	const QVariantMap hd{{"output", QVariantMap{{"recording", true}, {"video", "720p"},
						 {"stream", QVariantMap{{"delay_ms", 0.0}, {"frames", 290}, {"gazebo_frames", 300}, {"copies", 10}}}}},
			     {"metrikler", QVariantMap{{"missing_frames", 0}}}};
	const QStringList hdLines = SimBlocks::streamLines(hd, {}, false);
	QCOMPARE(hdLines[1], QString("gecikme: 0 ms (Gazebo'nun damgası)"));
	QCOMPARE(hdLines[3], QString("kare 290 · Gazebo'nun karesi 300 · eksik 0"));
	QCOMPARE(hdLines[4], QString("kopya kare 10 (geç gelen Gazebo karesinin yerine bir öncekinin kopyası)"));
	// the gazebo count not known yet: said so
	QVariantMap early = recording;
	QVariantMap out = early["output"].toMap(), st = out["stream"].toMap();
	st["gazebo_frames"] = QVariant();
	out["stream"] = st;
	early["output"] = out;
	early["metrikler"] = QVariantMap{{"missing_frames", QVariant()}};
	QCOMPARE(SimBlocks::streamLines(early, {}, false)[3], QString("kare 300 · Gazebo'nun karesi ölçülmedi · eksik ölçülmedi"));
	// a playback: the played trial's card
	const QVariantMap card{{"delayMs", 60.0}, {"delaySource", source}, {"size", "yayin"},
			       {"codec", "h264 High 4:4:4 Predictive, yuv444p, 2304×1296"}, {"frames", 5581}, {"copies", QVariant()},
			       {"copiesNote", "yayında kopya kare yok"}, {"gazeboFrames", 5581}, {"missing", 0}};
	const QStringList replay = SimBlocks::streamLines(recording, card, true); // a recording of now is not the played one
	QCOMPARE(replay[0], QString("yayın · o uçuşun kaydı · video yayin (QGC'ye giden UDP 5600 H.264 yayını)"));
	QCOMPARE(replay[2], QString("kodlama: h264 High 4:4:4 Predictive, yuv444p, 2304×1296"));
	QCOMPARE(replay[3], QString("kare 5581 · Gazebo'nun karesi 5581 · eksik 0"));
	QCOMPARE(replay[4], QString("kopya kare yok (ölçülmez: GstCameraSystem kare tekrarlamaz)"));
	// an old card (before Adım 53: kopya_kare 0 for the stream, no delay, no codec): still not "0"
	const QStringList old = SimBlocks::streamLines({}, {{"size", "yayin"}, {"frames", 48}, {"copies", 0}}, true);
	QCOMPARE(old[1], QString("gecikme: kartta yok"));
	QCOMPARE(old[2], QString("kodlama: kartta yok"));
	QCOMPARE(old[3], QString("kare 48 · Gazebo'nun karesi ölçülmedi · eksik ölçülmedi"));
	QVERIFY(noZero(old));
	// nothing records, nothing plays
	QCOMPARE(SimBlocks::streamLines({}, {}, false), QStringList{"yayın: kayıt sürerken ölçülür (Kayıt kutusu çalışmıyor)"});
	QCOMPARE(SimBlocks::streamLines({}, {}, true).size(), 1);
}

QTEST_GUILESS_MAIN(TestSimBlocks)
#include "test_sim_blocks.moc"
