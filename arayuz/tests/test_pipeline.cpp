// Task group 5 (open blocks, K12): the pipeline's eight boxes from a status version 2 packet (and from version 1, no
// chain, real flight), the arrows, the block catalogue read through python3 + PyYAML, and the settings channel (a slider
// sends at most 5 requests a second, the last value surely; the answer's settings are shown; no answer: "zincir cevap
// vermiyor").
#include "block_catalog.h"
#include "block_file.h"
#include "model_check.h"
#include "pipeline.h"
#include "presets.h"
#include "settings_channel.h"

#include <cstdio>
#include <functional>

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUdpSocket>
#include <QtTest/QtTest>

namespace
{
QVariantMap samplePacket(const QString &name)
{
	QFile f(QStringLiteral(AF_TEST_DATA "/vision/") + name);
	return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object().toVariantMap() : QVariantMap();
}

QVariantMap box(const QVariantList &boxes, const QString &slot)
{
	for (const QVariant &b : boxes) {
		if (b.toMap().value("slot").toString() == slot) { return b.toMap(); }
	}

	return QVariantMap();
}
}

class TestPipeline : public QObject
{
	Q_OBJECT

private slots:
	void boxesBesideThePersonWarn();
	void percentNeverRoundsToAllOrNothing();
	void aNewPresetFileShowsInTheList();
	void boxesFromVersion2();
	void boxesWithoutAChain();
	void arrowsShowWhatFlows();
	void arrowFiveOfAStoppedChain();
	void arrowFiveOfAPausedSim();
	void missingIsNotZero();
	void boxesInAPlayback();
	void catalogueThroughPython();
	void sliderRequestsAreLimited();
	void slowRequestsAreWaitedForLonger();
	void unansweredRequest();
	void readableLabelsAndFlow();
	void presetsAndWhatChanges();
	void numbers();
	void modelFileCheck();
	void presetSourcesAndBlockCard();
	void blockCardsPerFile();
	void aSavedFileIsReadAgain();
};

void TestPipeline::numbers()
{
	QCOMPARE(trNumber(-0.04, 1), QString("0,0"));   // never "-0,0"
	QCOMPARE(trNumber(-0.4, 0), QString("0"));
	QCOMPARE(trNumber(-0.06, 1), QString("-0,1"));
	QCOMPARE(trNumber(-100, 0), QString("-100"));
	QCOMPARE(trNumber(12.34, 1), QString("12,3"));
}

void TestPipeline::boxesFromVersion2()
{
	PipelineInputs in;
	in.chainRunning = in.statusLive = true;
	in.packet = samplePacket("durum_v2.json");
	in.px4Connected = true;
	in.flightMode = "AUTO FOLLOW";
	in.tiltDeg = 12;
	in.altitude = 9.2;
	const QVariantList boxes = Pipeline::boxes(in);
	QCOMPARE(boxes.size(), 8);
	QCOMPARE(boxes[0].toMap().value("name").toString(), QString("Kamera"));
	QCOMPARE(boxes[7].toMap().value("name").toString(), QString("Dron"));

	const QVariantMap detector = box(boxes, "algilayici");
	QCOMPARE(detector.value("order").toInt(), 2);
	QCOMPARE(detector.value("optionText").toString(), QString("yolov8s_384x640.onnx"));
	QCOMPARE(detector.value("live").toString(), QString("2 kutu · 69 ms · 13,5 FPS"));
	QCOMPARE(detector.value("metrics").toString(), QString("◆ bulma %98,6 · IoU 0,80"));
	QCOMPARE(detector.value("level").toInt(), 0);
	QVERIFY(detector.value("groundTruth").toBool());

	QCOMPARE(box(boxes, "kare_kaynagi").value("live").toString(), QString("13,5 FPS · 2304 × 1296"));
	QCOMPARE(box(boxes, "hedef_secici").value("live").toString(), QString("seçilen: 1. kutu · confidence 0,91"));
	const QVariantMap direction = box(boxes, "pikselden_yon");
	QCOMPARE(direction.value("owner").toString(), QString("vision"));

	for (const char *option : {"govde_dogrultusu", "ortatepe_m10"}) { // by its name of today and of before 23.12.2026, no card
		PipelineInputs other = in;
		other.packet["yuvalar"] = QVariantList{QVariantMap{{"slot", "pikselden_yon"}, {"option", option}, {"status", "running"}}};
		QCOMPARE(box(Pipeline::boxes(other), "pikselden_yon").value("owner").toString(), QString("vision"));
	}
	QCOMPARE(direction.value("live").toString(), QString("0,5° sol · 33,0° aşağı"));
	QCOMPARE(direction.value("metrics").toString(), QString("◆ hata 0,21° · tek başına 0,002°"));
	const QVariantMap noise = box(boxes, "bozucu");
	QCOMPARE(noise.value("level").toInt(), 1);                 // off: grey
	QCOMPARE(noise.value("live").toString(), QString("kapalı: yön olduğu gibi geçer"));
	QVERIFY(box(boxes, "gonderici").value("live").toString().startsWith("shadow mode: PX4'e gitmez"));
	QCOMPARE(box(boxes, "takip_modu").value("owner").toString(), QString("follow"));
	QCOMPARE(box(boxes, "dron").value("live").toString(), QString("eğim 12° · 9,2 m"));

	// in the box: shorter, where the card's line is too long for it
	QCOMPARE(box(boxes, "hedef_secici").value("brief").toString(), QString("1. kutu · confidence 0,91"));
	QCOMPARE(noise.value("brief").toString(), QString("kapalı"));
	QCOMPARE(box(boxes, "gonderici").value("brief").toString(), QString("shadow: PX4'e gitmez"));
	QVERIFY(box(boxes, "algilayici").value("brief").toString().isEmpty());

	for (const auto &wanted : {std::make_pair(1, "250 ms · her kare"), std::make_pair(3, "250 ms · 3 karede bir")}) {
		PipelineInputs late = in;
		late.packet["yuvalar"] = QVariantList{QVariantMap{{"slot", "bozucu"}, {"option", "gecikme_her"}, {"status", "running"},
				{"ayarlar", QVariantMap{{"gecikme_ms", 250}, {"her", wanted.first}}}}};
		QCOMPARE(box(Pipeline::boxes(late), "bozucu").value("brief").toString(), QString(wanted.second));
	}

	in.sim = false;                                            // real flight: no ground truth
	QVERIFY(box(Pipeline::boxes(in), "algilayici").value("metrics").toString().startsWith("ground truth yok · "));
}

void TestPipeline::boxesWithoutAChain()
{
	PipelineInputs in;
	QVariantList boxes = Pipeline::boxes(in);
	QCOMPARE(box(boxes, "algilayici").value("live").toString(), QString("zincir çalışmıyor"));
	QCOMPARE(box(boxes, "algilayici").value("level").toInt(), 1);
	QCOMPARE(box(boxes, "takip_modu").value("live").toString(), QString("PX4 bilgisi yok"));

	in.chainRunning = in.statusLive = true;
	in.packet = samplePacket("durum_ornek.json");              // version 1: no slots
	boxes = Pipeline::boxes(in);
	QCOMPARE(box(boxes, "kare_kaynagi").value("live").toString(), QString("zincir slot bildirmiyor (durum sürüm 1)"));

	in.statusLive = false;
	QCOMPARE(box(Pipeline::boxes(in), "gonderici").value("level").toInt(), 2); // runs but sends no status
}

void TestPipeline::arrowsShowWhatFlows()
{
	PipelineInputs in;
	in.chainRunning = in.statusLive = true;
	in.packet = samplePacket("durum_v2.json");
	QVariantList arrows = Pipeline::arrows(in);
	QCOMPARE(arrows.size(), 7);
	QCOMPARE(arrows[0].toMap().value("text").toString(), QString("kare 14 FPS"));
	QVERIFY(arrows[0].toMap().value("flowing").toBool());
	QCOMPARE(arrows[1].toMap().value("text").toString(), QString("2 kutu"));
	QCOMPARE(arrows[5].toMap().value("text").toString(), QString("shadow: gitmez")); // nothing goes to PX4
	QVERIFY(!arrows[5].toMap().value("flowing").toBool());
	QVERIFY(!arrows[6].toMap().value("flowing").toBool());     // PX4 not connected

	in.statusLive = false;
	QVERIFY(!Pipeline::arrows(in)[0].toMap().value("flowing").toBool());
}

// 14.12 (the live sim of 13.12): the chain stopped in active mode and its last packet stayed; arrow 5 went on writing
// that packet's rate ("AF_LOS 30/sn") while its lamp said "yok". It writes no rate then and says why; the measured rate
// comes back when the chain's status flows again
void TestPipeline::arrowFiveOfAStoppedChain()
{
	PipelineInputs in;
	in.chainRunning = in.statusLive = true;
	in.packet = samplePacket("durum_v2.json");
	QVariantList slotList = in.packet.value("yuvalar").toList();

	for (QVariant &v : slotList) {
		QVariantMap slot = v.toMap();

		if (slot.value("slot").toString() == "gonderici") {
			slot["mode"] = "active";
			slot["hz"] = 30.0;
			slot["metrikler"] = QVariantMap{{"window_s", 30}, {"msg_hz", 30.0}};
		}

		v = slot;
	}

	in.packet["yuvalar"] = slotList;
	QVariantMap five = Pipeline::arrows(in)[5].toMap();
	QCOMPARE(five.value("text").toString(), QString("AF_LOS 30/sn"));
	QVERIFY(five.value("flowing").toBool());

	in.chainRunning = in.statusLive = false; // the chain was closed: its last packet stays
	five = Pipeline::arrows(in)[5].toMap();
	QCOMPARE(five.value("text").toString(), QString("AF_LOS: durdu"));
	QVERIFY(!five.value("flowing").toBool());

	in.chainRunning = true;                   // it runs, but no status comes: whether AF_LOS goes is not known
	five = Pipeline::arrows(in)[5].toMap();
	QCOMPARE(five.value("text").toString(), QString("AF_LOS: bilgi yok"));
	QVERIFY(!five.value("flowing").toBool());

	in.statusLive = true;                     // it flows again
	five = Pipeline::arrows(in)[5].toMap();
	QCOMPARE(five.value("text").toString(), QString("AF_LOS 30/sn"));
	QVERIFY(five.value("flowing").toBool());
}

// the review of 14.12 (O1): the sim paused, the camera gives no frame, the chain sends no AF_LOS, but it goes on sending
// its status every second (vision.live, flowing) and its msg_hz (a 30 s window that ends at the last frame) stays 30.
// Arrow 5 said "AF_LOS 30/sn" and flowed while its lamp said "yok". It reads the sender's own rate (its slot's hz: the
// last 2 s of wall time, null when nothing was sent in them)
void TestPipeline::arrowFiveOfAPausedSim()
{
	const auto chain = [](const QVariant &hz) {
		PipelineInputs in;
		in.chainRunning = in.statusLive = true;
		in.packet = samplePacket("durum_v2.json");
		QVariantList slotList = in.packet.value("yuvalar").toList();

		for (QVariant &v : slotList) {
			QVariantMap slot = v.toMap();

			if (slot.value("slot").toString() == "gonderici") {
				slot["mode"] = "active";
				slot["hz"] = hz;
				slot["metrikler"] = QVariantMap{{"window_s", 30}, {"msg_hz", 30.0}};
			}

			v = slot;
		}

		in.packet["yuvalar"] = slotList;
		return Pipeline::arrows(in)[5].toMap();
	};
	QVariantMap five = chain(29.8);
	QCOMPARE(five.value("text").toString(), QString("AF_LOS 30/sn"));
	QVERIFY(five.value("flowing").toBool());
	five = chain(14.6);                                  // the first seconds of the pause: fewer in the window
	QCOMPARE(five.value("text").toString(), QString("AF_LOS 15/sn"));
	five = chain(QVariant::fromValue(nullptr));          // nothing sent in the last 2 s
	QCOMPARE(five.value("text").toString(), QString("AF_LOS: gitmiyor"));
	QVERIFY(!five.value("flowing").toBool());
}

// 04.12: what the chain did not tell is "—", never 0. The slots' input and output are null before the first frame and in
// a packet made smaller (durum.py, kirp step 4); ms and msg_hz are null until they were measured. A real 0 stays 0.
void TestPipeline::missingIsNotZero()
{
	auto chain = [](const std::function<void(const QString &, QVariantMap &)> &change) {
		PipelineInputs in;
		in.chainRunning = in.statusLive = true;
		in.packet = samplePacket("durum_v2.json");
		QVariantList slotList = in.packet.value("yuvalar").toList();

		for (QVariant &v : slotList) {
			QVariantMap slot = v.toMap();
			change(slot.value("slot").toString(), slot);
			v = slot;
		}

		in.packet["yuvalar"] = slotList;
		return in;
	};
	const QVariant null = QVariant::fromValue(nullptr);
	PipelineInputs in = chain([null](const QString & id, QVariantMap & slot) {
		slot["input"] = slot["output"] = null;
		slot["ms"] = null;

		if (id == "gonderici") {
			slot["mode"] = "active";
			slot["hz"] = null;
			slot["metrikler"] = QVariantMap{{"window_s", 30}, {"msg_hz", null}};
		}
	});
	QVariantList boxes = Pipeline::boxes(in), arrows = Pipeline::arrows(in);
	QVERIFY(box(boxes, "algilayici").value("live").toString().startsWith("— kutu · — ms · "));
	QVERIFY(box(boxes, "gonderici").value("live").toString().endsWith("gecikme — ms"));
	QCOMPARE(arrows[1].toMap().value("text").toString(), QString("kutular"));
	QCOMPARE(arrows[5].toMap().value("text").toString(), QString("AF_LOS: gitmiyor")); // none sent in the last 2 s
	QVERIFY(Pipeline::flowText("kare_kaynagi", in.packet).endsWith("Çıkan: —"));
	QVERIFY(Pipeline::flowText("algilayici", in.packet).startsWith("Giren: —\nÇıkan: —"));
	QCOMPARE(Pipeline::flowText("hedef_secici", in.packet).section('\n', 0, 0), QString("Giren: —"));
	QCOMPARE(Pipeline::flowText("bozucu", in.packet).section('\n', 0, 0), QString("Giren: —"));

	for (const bool target : {true, false}) { // a frame without a target is not called a direction
		const QVariantMap packet{{"yuvalar", QVariantList{QVariantMap{{"slot", "bozucu"}, {"status", "running"},
			{"input", QVariantMap{{"t", 12.0}, {"target", target}}}, {"output", QVariantMap{{"queued", 3}}}}}}};
		QCOMPARE(Pipeline::flowText("bozucu", packet), QString(target
				? "Giren: yön, kare zamanı 12,0 sn\nÇıkan: aynı yön, gecikmeli · kuyrukta 3 yön"
				: "Giren: hedef yok (yön yok), kare zamanı 12,0 sn\nÇıkan: aynı bilgi, gecikmeli · kuyrukta 3 kare"));
	}
	QCOMPARE(Pipeline::flowText("gonderici", in.packet), QString("Giren: —\nÇıkan: —"));

	// told, and 0
	in = chain([](const QString & id, QVariantMap & slot) {
		if (id == "algilayici") {
			slot["output"] = QVariantMap{{"boxes", 0}};
			slot["ms"] = 0.0;
		} else if (id == "gonderici") {
			slot["mode"] = "active";
			slot["hz"] = 0.0;
			slot["output"] = QVariantMap{{"seq", 0}, {"age_ms", 0.0}, {"target", 0}};
			slot["metrikler"] = QVariantMap{{"window_s", 30}, {"msg_hz", 0.0}};
		}
	});
	boxes = Pipeline::boxes(in);
	arrows = Pipeline::arrows(in);
	QVERIFY(box(boxes, "algilayici").value("live").toString().startsWith("0 kutu · 0 ms · "));
	QVERIFY(box(boxes, "gonderici").value("live").toString().endsWith("gecikme 0 ms"));
	QCOMPARE(arrows[1].toMap().value("text").toString(), QString("0 kutu"));
	QCOMPARE(arrows[5].toMap().value("text").toString(), QString("AF_LOS 0/sn"));
	QVERIFY(Pipeline::flowText("algilayici", in.packet).contains("Çıkan: 0 kutu"));
	QVERIFY(Pipeline::flowText("gonderici", in.packet).contains("Çıkan: AF_LOS sıra 0, gecikme 0 ms, hedef 0"));
}

// spec 8b: Kamera says which frame of kamera.mkv, PX4'e gönder sends nothing, Takip modu and Dron are the flight's record
void TestPipeline::boxesInAPlayback()
{
	PipelineInputs in;
	in.chainRunning = in.statusLive = true;
	in.packet = samplePacket("durum_v2.json");
	const QVariantMap replay{{"deneme", "tam_deneme"}, {"kare_no", 20}, {"toplam", 48}, {"durum", "oynuyor"}, {"hiz", "gercek"},
		{"atlanan", 3}};
	const QVariantMap values{{"mode", "AUTO FOLLOW"}, {"section", "duz"}, {"speed", 1.42}, {"tiltDeg", 6.4}, {"range", 12.61},
		{"visible", 1.0}};
	const QVariantList boxes = Pipeline::replayBoxes(Pipeline::boxes(in), replay, values);
	QCOMPARE(box(boxes, "kare_kaynagi").value("live").toString(), QString("kayıttan: kamera.mkv · kare 21 / 48"));
	QCOMPARE(box(boxes, "kare_kaynagi").value("metrics").toString(), QString("oynuyor · gerçek zaman · atlanan 3"));
	QVERIFY(box(boxes, "algilayici").value("rerun").toBool());
	QVERIFY(!box(boxes, "gonderici").contains("rerun"));
	QCOMPARE(box(boxes, "gonderici").value("live").toString(), QString("gönderilmez (kayıttan oynatma)"));
	QCOMPARE(box(boxes, "gonderici").value("level").toInt(), 1);
	QCOMPARE(box(boxes, "takip_modu").value("owner").toString(), QString("follow"));
	QCOMPARE(box(boxes, "takip_modu").value("live").toString(), QString("o uçuşun kaydı · uzaklık 12,6 m · görünen %100"));
	QCOMPARE(box(boxes, "dron").value("live").toString(), QString("o uçuşun kaydı · hız 1,4 m/s · eğim 6°"));
	QCOMPARE(box(boxes, "takip_modu").value("brief").toString(), QString("kayıtta: uzaklık 12,6 m"));
	QCOMPARE(box(boxes, "dron").value("brief").toString(), QString("kayıtta: hız 1,4 m/s"));
	// the trial not read yet: no made-up numbers
	QCOMPARE(box(Pipeline::replayBoxes(Pipeline::boxes(in), replay, {}), "dron").value("brief").toString(), QString("deneme okunuyor"));
	QCOMPARE(box(Pipeline::replayBoxes(Pipeline::boxes(in), replay, {}), "dron").value("live").toString(),
		 QString("o uçuşun kaydı · deneme okunuyor"));
	// no playback: nothing changes
	QCOMPARE(Pipeline::replayBoxes(Pipeline::boxes(in), {}, values), Pipeline::boxes(in));

	const QVariantList arrows = Pipeline::replayArrows(Pipeline::arrows(in), replay);
	QCOMPARE(arrows[0].toMap().value("text").toString(), QString("kare 21"));
	QCOMPARE(arrows[5].toMap().value("text").toString(), QString("kayıttan: gitmez"));
	QVERIFY(!arrows[5].toMap().value("flowing").toBool());
	QCOMPARE(arrows[6].toMap().value("text").toString(), QString("o uçuşun kaydı"));
}

void TestPipeline::catalogueThroughPython()
{
	BlockCatalog catalog;
	QSignalSpy loaded(&catalog, &BlockCatalog::loaded);
	catalog.load({QStringLiteral(AF_TEST_DATA "/catalog/vision"), QStringLiteral(AF_TEST_DATA "/catalog/yok")});
	QVERIFY(loaded.count() == 1 || loaded.wait(10000));
	const QVariantMap card = catalog.cards().value("algilayici").toMap();
	QCOMPARE(card.value("name").toString(), QString("İnsanı bul"));
	QCOMPARE(card.value("ayarlar").toMap().value("guven").toMap().value("max").toDouble(), 0.95);
	QCOMPARE(card.value("options").toList().size(), 4);
	QVERIFY(catalog.cards().contains("hedef_secici"));         // shown although it has an unknown key
	QVERIFY(catalog.problems().join("\n").contains("bozuk.yaml: bilinmeyen anahtar 'renk'"));
	QVERIFY(!catalog.problems().join("\n").contains("'row'"));  // the cards' row (pipeline, sim, konum) is known

	PipelineInputs in;
	in.chainRunning = in.statusLive = true;
	in.packet = samplePacket("durum_v2.json");
	in.cards = catalog.cards();
	QCOMPARE(box(Pipeline::boxes(in), "algilayici").value("owner").toString(), QString("sim")); // the card's owner

	BlockCatalog none;
	QSignalSpy noneLoaded(&none, &BlockCatalog::loaded);
	none.load({QStringLiteral(AF_TEST_DATA "/catalog/yok")});
	QVERIFY(none.ready());
	QVERIFY(none.problems().value(0).startsWith("katalog dosyası yok"));
}

void TestPipeline::sliderRequestsAreLimited()
{
	QUdpSocket chain; // a made-up chain: answers every request with the value it got
	QVERIFY(chain.bind(QHostAddress(QHostAddress::LocalHost), 0));
	QList<double> received;
	connect(&chain, &QUdpSocket::readyRead, this, [&] {
		while (chain.hasPendingDatagrams()) {
			QByteArray buf;
			buf.resize(int(chain.pendingDatagramSize()));
			QHostAddress from;
			quint16 port = 0;
			chain.readDatagram(buf.data(), buf.size(), &from, &port);
			const QJsonObject r = QJsonDocument::fromJson(buf).object();
			received << r.value("deger").toDouble();
			const QJsonObject answer{{"tamam", true}, {"mesaj", "confidence eşiği değişti"}, {"no", r.value("no")},
				{"ayarlar", QJsonObject{{"guven", r.value("deger")}}}};
			chain.writeDatagram(QJsonDocument(answer).toJson(QJsonDocument::Compact), from, port);
		}
	});

	SettingsChannel channel(QStringLiteral("127.0.0.1:%1").arg(chain.localPort()));

	for (int i = 1; i <= 20; i++) {                             // dragged for ~1 s
		channel.setLive("guven", 0.25 + i * 0.01);
		QTest::qWait(50);
	}

	channel.commit("guven", 0.45);                              // let go
	QTRY_VERIFY_WITH_TIMEOUT(!received.isEmpty() && received.last() == 0.45, 2000);
	QVERIFY2(received.size() <= 8, qPrintable(QStringLiteral("%1 istek gitti").arg(received.size()))); // ~5/s + the last
	QVERIFY(received.size() >= 4);
	QTRY_COMPARE_WITH_TIMEOUT(channel.settings().value("guven").toDouble(), 0.45, 2000); // what the chain answered
	QTRY_VERIFY_WITH_TIMEOUT(!channel.waiting(), 2000);
}

void TestPipeline::unansweredRequest()
{
	QUdpSocket silent;
	QVERIFY(silent.bind(QHostAddress(QHostAddress::LocalHost), 0));
	SettingsChannel channel(QStringLiteral("127.0.0.1:%1").arg(silent.localPort()), 300);
	QSignalSpy answered(&channel, &SettingsChannel::answered);
	channel.request({{"komut", "durum"}});
	QVERIFY(channel.waiting());
	QVERIFY(answered.wait(2000));
	QCOMPARE(answered[0][1].toBool(), false);
	QCOMPARE(channel.message(), QString("zincir cevap vermiyor"));
	QVERIFY(!channel.waiting());
}

void TestPipeline::slowRequestsAreWaitedForLonger()
{
	// a block, a model or the preset's own blocks are tried and started by the chain first (30 s at most)
	QUdpSocket silent;
	QVERIFY(silent.bind(QHostAddress(QHostAddress::LocalHost), 0));
	SettingsChannel channel(QStringLiteral("127.0.0.1:%1").arg(silent.localPort()), 100);
	QSignalSpy answered(&channel, &SettingsChannel::answered);
	bool heard = true;
	channel.setChainHeard([&heard] { return heard; });

	for (const char *name : {"blok", "model", "revert"}) { channel.request({{"komut", name}}); }

	QTest::qWait(400);
	QCOMPARE(answered.count(), 0);
	QVERIFY(channel.waiting());
	heard = false; // a chain that sends nothing any more is not waited for
	channel.request({{"komut", "blok"}});
	QTRY_COMPARE_WITH_TIMEOUT(answered.count(), 1, 1000);
	QCOMPARE(answered[0][2].toString(), QString("zincir cevap vermiyor"));
	QVERIFY(SettingsChannel::SLOW_TIMEOUT_MS > 30000);
}

void TestPipeline::readableLabelsAndFlow()
{
	// every metric a person reads by its name, never by its key (K13 terms); an unknown key still readable
	QCOMPARE(Pipeline::metricLabel("confidence_median"), QString("Confidence (medyan)"));
	QCOMPARE(Pipeline::metricLabel("ms_p95"), QString("Süre (%95 sınırı)"));
	QCOMPARE(Pipeline::metricLabel("visible_frames"), QString("Görünen kare"));
	QCOMPARE(Pipeline::metricLabel("yeni_olcu_deg"), QString("Yeni olcu deg"));
	QCOMPARE(Pipeline::metricUnit("recall"), QString("%"));
	QCOMPARE(Pipeline::metricLabel("b_skipped"), QString("B'nin atladığı kare"));   // the live comparison's new metric
	QCOMPARE(Pipeline::metricUnit("err_p95_deg"), QString("°"));
	QCOMPARE(Pipeline::metricUnit("ms_p95"), QString("ms"));
	QCOMPARE(Pipeline::settingLabel("guven"), QString("Confidence eşiği"));

	const QVariantMap packet = samplePacket("durum_v2.json");
	QCOMPARE(Pipeline::flowText("algilayici", packet),
		 QString("Giren: kamera karesi 4812 (renkli, 2304×1296)\nÇıkan: 2 kutu (u0, v0, u1, v1, confidence)"));
	QCOMPARE(Pipeline::flowText("pikselden_yon", packet),
		 QString("Giren: kutunun ortası (u, v) = (1136, 587) px\nÇıkan: yön 0,5° sol, 33,0° aşağı · (ileri, sağ, aşağı) = (0,837; -0,008; 0,546)"));
	QCOMPARE(Pipeline::flowText("hedef_secici", packet), QString("Giren: 2 kutu\nÇıkan: seçilen 1. kutu (confidence 0,91)"));
	QVERIFY(Pipeline::flowText("gonderici", packet).endsWith("(shadow mode: PX4'e gitmez)"));
	QVERIFY(Pipeline::flowText("algilayici", QVariantMap()).contains("zincir bu slotu bildirmiyor"));
}

void TestPipeline::presetsAndWhatChanges()
{
	PresetList presets;
	QSignalSpy loaded(&presets, &PresetList::loaded);
	presets.load({QStringLiteral(AF_TEST_DATA "/presets")});
	QVERIFY(loaded.count() == 1 || loaded.wait(10000));
	QCOMPARE(presets.presets().size(), 2);
	const QVariantMap coco = presets.presets()[0].toMap(), truth = presets.presets()[1].toMap();
	QCOMPARE(coco.value("name").toString(), QString("coco_onnx"));
	QCOMPARE(coco.value("mode").toString(), QString("golge"));
	QCOMPARE(coco.value("options").toMap().value("algilayici").toString(), QString("opencv_onnx")); // {tur: ...}
	QCOMPARE(truth.value("options").toMap().value("pikselden_yon").toString(), QString("sim_gercek_yon")); // plain word

	const QVariantMap packet = samplePacket("durum_v2.json");   // the chain runs coco_onnx's blocks
	QVERIFY(PresetList::changes(coco, packet).isEmpty());
	const QVariantList changes = PresetList::changes(truth, packet);
	QCOMPARE(changes.size(), 2);                               // İnsanı bul and Pikselden yön change
	// the same kind of detector with another model file (coco_onnx -> v02_onnx) is a change (old code: none)
	QCOMPARE(coco.value("models").toMap().value("algilayici").toString(), QString("yolov8s_384x640.onnx"));
	QVariantMap v02 = coco;
	v02["models"] = QVariantMap{{"algilayici", "v0.2_384x640.onnx"}};
	const QVariantList model = PresetList::changes(v02, packet);
	QCOMPARE(model.size(), 1);
	QCOMPARE(model[0].toMap().value("now").toString(), QString("yolov8s_384x640.onnx"));
	QCOMPARE(model[0].toMap().value("then").toString(), QString("v0.2_384x640.onnx"));
	QCOMPARE(changes[0].toMap().value("slot").toString(), QString("algilayici"));
	QCOMPARE(changes[0].toMap().value("now").toString(), QString("opencv_onnx"));
	QCOMPARE(changes[0].toMap().value("then").toString(), QString("kusursuz_kutu"));
	QCOMPARE(changes[1].toMap().value("then").toString(), QString("sim_gercek_yon"));
}

void TestPipeline::modelFileCheck()
{
	const QString dir = QStringLiteral(AF_TEST_DATA "/models/");
	QCOMPARE(ModelCheck::check(dir + "ok.onnx", true), QString());
	QCOMPARE(ModelCheck::check(dir + "ok.pt", true), QString());
	QVERIFY(ModelCheck::check(dir + "bozuk.onnx", true).contains("ONNX biçiminde başlamıyor"));
	QVERIFY(ModelCheck::check(dir + "notlar.txt", true).contains(".onnx ya da .pt"));
	QVERIFY(ModelCheck::check(dir + "model.hef", true).contains("yalnız Pi'de"));
	QCOMPARE(ModelCheck::check(dir + "model.hef", false), QString());  // real flight (the Pi): Hailo's own
	QVERIFY(ModelCheck::check(dir + "yok.onnx", true).contains("okunamıyor"));
}

// spec 12: git's presets first ("herkeste aynı"), then one's own ("senin"); an own one with a git name is hidden;
// a block file's card from the chain's reader (its JSON line), or its Turkish reason
void TestPipeline::presetSourcesAndBlockCard()
{
	const QVariantList list = PresetList::tagSources(
	{QVariantMap{{"name", "yon"}, {"file", "/k/tarifler/yon.yaml"}}, QVariantMap{{"name", "kusursuz"}, {"file", "/g/config/tarifler/kusursuz.yaml"}},
	 QVariantMap{{"name", "Kusursuz"}, {"file", "/k/tarifler/Kusursuz.yaml"}}}, "/g/config/tarifler");
	QCOMPARE(list.size(), 3);
	QCOMPARE(list[0].toMap().value("source").toString(), QString("git"));
	QCOMPARE(list[0].toMap().value("label").toString(), QString("ortak"));
	QCOMPARE(list[1].toMap().value("label").toString(), QString("kişisel"));
	QVERIFY(!list[1].toMap().value("hidden").toBool());
	QVERIFY(list[2].toMap().value("hidden").toBool()); // the name opens git's (case does not matter)

	QString error;
	const QVariantMap card = BlockFileReader::parse("warning: x\n{\"yazan\": \"Örnek\", \"ne_yapar\": \"yön\", \"ayarlar\": "
							"{\"egim_duzeltme_deg\": {\"varsayilan\": 0.0, \"en_az\": -10.0, \"en_cok\": 10.0, \"adim\": 0.5}}}\n", &error);
	QVERIFY(error.isEmpty());
	QCOMPARE(card.value("yazan").toString(), QString("Örnek"));
	QCOMPARE(card.value("ayarlar").toMap().value("egim_duzeltme_deg").toMap().value("en_cok").toDouble(), 10.0);
	QVERIFY(BlockFileReader::parse("{\"__error__\": \"yon.py: AYARLAR bir sözlük olmalı\"}", &error).isEmpty());
	QCOMPARE(error, QString("yon.py: AYARLAR bir sözlük olmalı"));
}

// spec 14e: reading one's own file keeps the running file block's card (its sliders' limits): one card per file. The
// chain's reader is a stand-in (samples/okuyucu: the card from the file's first line; "yavas" takes 1.5 s)
void TestPipeline::blockCardsPerFile()
{
	const QString vision = QStringLiteral(AF_TEST_DATA) + "/okuyucu";
	const QString running = vision + "/bloklar/calisan.py", other = vision + "/bloklar/yeni_yavas.py";
	BlockFileReader reader;
	reader.read(running, vision);
	QVERIFY(reader.readingOf(running));
	QTRY_VERIFY_WITH_TIMEOUT(!reader.readingOf(running), 10000);
	QCOMPARE(reader.errorOf(running), QString());
	QCOMPARE(reader.cardOf(running).value("ayarlar").toMap().value("kaydir").toMap().value("en_cok").toDouble(), 4.0);
	const int revision = reader.revision();
	reader.read(other, vision);
	QVERIFY(reader.revision() > revision);
	QCOMPARE(reader.file(), other);
	QVERIFY(reader.running() && reader.readingOf(other) && !reader.readingOf(running));
	// while the other file is read, the running one's card stays
	QCOMPARE(reader.cardOf(running).value("yazan").toString(), QString("Örnek"));
	QVERIFY(reader.cardOf(running).value("ayarlar").toMap().contains("kaydir"));
	QVERIFY(reader.cardOf(other).isEmpty());
	QTRY_VERIFY_WITH_TIMEOUT(!reader.readingOf(other), 10000);
	QCOMPARE(reader.card().value("ne_yapar").toString(), QString("yeni_secici"));
	QVERIFY(reader.cardOf(running).value("ayarlar").toMap().contains("kaydir"));
	// a wrong file: its own error, the others' cards stay
	reader.read("/sinama/yok.py", vision);
	QVERIFY(reader.error().startsWith("bir .py dosyası değil"));
	QCOMPARE(reader.errorOf(running), QString());
	QVERIFY(!reader.cardOf(other).isEmpty());
	reader.clear();
	QVERIFY(reader.cardOf(running).isEmpty() && reader.file().isEmpty());
}

// zb N2: a block file saved in an editor is read again by itself (no "Tak" needed): written in place, and replaced as
// editors save (a new file renamed over the old one); the old card stays while the new one is read, never empty
void TestPipeline::aSavedFileIsReadAgain()
{
	const QString vision = QStringLiteral(AF_TEST_DATA) + "/okuyucu";
	QTemporaryDir dir;
	const QString file = dir.filePath("yon_benim.py"), other = dir.filePath("baska.py");
	auto write = [](const QString &path, const QByteArray &text) {
		QFile f(path);
		QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
		f.write(text);
	};
	write(file, "# adını_yaz Şablon egim -10 10\n");
	write(other, "# Örnek yon_kaydir kaydir -4 4\n");
	BlockFileReader reader;
	reader.read(file, vision);
	reader.read(other, vision);
	QTRY_VERIFY_WITH_TIMEOUT(!reader.readingOf(file) && !reader.readingOf(other), 10000);
	QCOMPARE(reader.cardOf(file).value("yazan").toString(), QString("adını_yaz"));
	bool emptied = false;   // the card never goes blank while the file is read again (no flash of the template's card)
	connect(&reader, &BlockFileReader::changed, this, [&] { emptied = emptied || reader.cardOf(file).isEmpty(); });
	// in place (the stand-in chain, nano, VS Code)
	write(file, "# Zeynep Kaydırır kaydir -4 4\n");
	QTRY_COMPARE_WITH_TIMEOUT(reader.cardOf(file).value("yazan").toString(), QString("Zeynep"), 5000);   // old code: only at Tak
	QCOMPARE(reader.cardOf(file).value("ne_yapar").toString(), QString("Kaydırır"));
	QCOMPARE(reader.file(), other);   // a reading by itself is not "the file asked last"
	// replaced (gedit: a new file renamed over the old one); while it is read the old card is still there
	const QString saved = dir.filePath(".yon_benim.py.yeni");
	write(saved, "# Zeynep Düzeltilmiş kaydir -2 6\n");
	QVERIFY(std::rename(QFile::encodeName(saved).constData(), QFile::encodeName(file).constData()) == 0);
	QTRY_COMPARE_WITH_TIMEOUT(reader.cardOf(file).value("ne_yapar").toString(), QString("Düzeltilmiş"), 5000);
	// and once more after the rename: the file is still watched
	write(file, "# Ayşe Üçüncü kaydir 0 1\n");
	QTRY_COMPARE_WITH_TIMEOUT(reader.cardOf(file).value("yazan").toString(), QString("Ayşe"), 5000);
	// the other file was not touched: not read again
	QCOMPARE(reader.cardOf(other).value("yazan").toString(), QString("Örnek"));
	QVERIFY(!reader.readingOf(other));
	// a file removed (an editor's in-between moment): the last card stays, no error
	QVERIFY(QFile::remove(file));
	QTest::qWait(800);
	QCOMPARE(reader.cardOf(file).value("yazan").toString(), QString("Ayşe"));
	QCOMPARE(reader.errorOf(file), QString());
	QVERIFY(!emptied);
}

// Farklı kaydet writes a new preset into one's own folder: the list shows it without reopening the interface
void TestPipeline::aNewPresetFileShowsInTheList()
{
	QTemporaryDir git, own;
	QVERIFY(QFile::copy(QStringLiteral(AF_TEST_DATA) + "/presets/coco_onnx.yaml", git.filePath("coco_onnx.yaml")));
	PresetList presets;
	QSignalSpy loaded(&presets, &PresetList::loaded);
	presets.load({git.path(), own.path()});
	QVERIFY(loaded.wait(10000));
	QCOMPARE(presets.presets().size(), 1);
	QVERIFY(QFile::copy(QStringLiteral(AF_TEST_DATA) + "/presets/kusursuz.yaml", own.filePath("benim.yaml")));
	QTRY_COMPARE_WITH_TIMEOUT(presets.presets().size(), 2, 8000);   // old code: read only at opening

	// one's own folder of before 23.12.2026 is the third: its presets are listed, one with the same name is the new one
	QTemporaryDir before;
	QVERIFY(QFile::copy(QStringLiteral(AF_TEST_DATA) + "/presets/kusursuz.yaml", before.filePath("benim.yaml")));
	QVERIFY(QFile::copy(QStringLiteral(AF_TEST_DATA) + "/presets_own/yon_denemesi.yaml", before.filePath("yon_denemesi.yaml")));
	presets.load({git.path(), own.path(), before.path()});
	QVERIFY(loaded.wait(10000));
	QStringList files;

	for (const QVariant &p : presets.presets()) { files << p.toMap().value("file").toString(); }

	files.sort();
	QStringList wanted{git.filePath("coco_onnx.yaml"), own.filePath("benim.yaml"), before.filePath("yon_denemesi.yaml")};
	wanted.sort();
	QCOMPARE(files, wanted);
}

// boxes beside the person: the recall stays high, only the IoU tells
void TestPipeline::boxesBesideThePersonWarn()
{
	PipelineInputs in;
	in.sim = in.chainRunning = in.statusLive = true;
	auto warning = [&in](double iou, double recall, bool truth) {
		in.packet = samplePacket("durum_v2.json");
		QVariantList slots_ = in.packet.value("yuvalar").toList();
		QVariantMap slot = slots_[1].toMap(), metrics = slot.value("metrikler").toMap();
		metrics["iou_median"] = iou;
		metrics["recall"] = recall;       // of 380 visible frames
		slot["metrikler"] = metrics;
		slot["gercek"] = truth;
		slots_[1] = slot;
		in.packet["yuvalar"] = slots_;
		return box(Pipeline::boxes(in), "algilayici").value("metricsWarning").toString();
	};
	QVERIFY(warning(0.51, 0.969, true).startsWith("Kutular insana tam oturmuyor: IoU 0,51"));
	QCOMPARE(warning(0.67, 0.969, true), QString());   // a good model's lowest
	QCOMPARE(warning(0.51, 0.05, true), QString());    // 19 frames found: too few to say
	QCOMPARE(warning(0.51, 0.969, false), QString());  // no ground truth
	in.sim = false;
	QCOMPARE(warning(0.51, 0.969, true), QString());   // a real flight has none either
}

// a recall of 0.996 is not "%100", a false alarm of 0.004 is not "%0"
void TestPipeline::percentNeverRoundsToAllOrNothing()
{
	QCOMPARE(Pipeline::percentText(1.0), QString("%100"));
	QCOMPARE(Pipeline::percentText(0.0), QString("%0"));
	QCOMPARE(Pipeline::percentText(0.996), QString("%99,6"));   // old: "%100"
	QCOMPARE(Pipeline::percentText(0.004), QString("%0,4"));    // old: "%0"
	QCOMPARE(Pipeline::percentText(0.9996), QString(">%99,9"));
	QCOMPARE(Pipeline::percentText(0.0001), QString("<%0,1"));
	QCOMPARE(Pipeline::percentText(0.5), QString("%50,0"));
}

QTEST_GUILESS_MAIN(TestPipeline)
#include "test_pipeline.moc"
