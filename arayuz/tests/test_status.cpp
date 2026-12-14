// Task group 2: the Vision chain's status read generally (missing field "bilinmiyor", > 8 KB thrown away), the Durum
// headline (all well: one green "Durum"; else the worst item's name and "+n") and the sim speed over 10 s (< 0.95 slow).
#include "camera_source.h" // nowMs
#include "status_summary.h"
#include "vision_status.h"
#include "vision_status_source.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest/QtTest>

class TestStatus : public QObject
{
	Q_OBJECT

private slots:
	void visionStatusFields();
	void visionStatusMissingAndTooBig();
	void sourceKeepsTheNewestGoodDatagram();
	void sourceTellsModeChanges();
	void shadowReturnLines();
	void directionPixelOfThePacket();
	void playedResultsByFrame();
	void headlineAllWellAndWorst();
	void speedOverTenSeconds();
};

void TestStatus::visionStatusFields()
{
	// m12 G8's fields (a datagram as p1/m12 send it), plus one the interface does not know
	const QByteArray d = R"({"surum": 1, "t_kare": 12.5, "kare_no": 300, "kip": "golge",
		"kutular": [[1092.0, 495.0, 1176.0, 675.0, 0.87], [1700, 300, 1730, 380, 0.31], [1, 2]],
		"secilen": 0, "yon": [0.79, 0.01, 0.6], "hedef_var": true, "karar": "gonder", "seq": 300, "yas_ms": 98.5,
		"sureler": {"algila_ms": 62.4, "sec_ms": 0.05}, "px4": {"bagli": true, "armed": false}, "hata": null,
		"yeni_alan": "x"})";
	const VisionStatus s = VisionStatus::parse(d);
	QVERIFY(s.valid());
	QCOMPARE(s.boxes().size(), 2);                      // the malformed third box is left out
	QCOMPARE(s.boxes()[0].toList()[4].toDouble(), 0.87);
	QCOMPARE(s.selected(), 0);
	QCOMPARE(s.direction().size(), 3);
	QVERIFY(s.targetSeen());
	QCOMPARE(s.ageMs(), 98.5);
	QCOMPARE(s.error(), QString());
	QCOMPARE(s.text("sureler.algila_ms"), QString("62,40")); // Turkish decimal comma
	QCOMPARE(s.text("kare_no"), QString("300"));
	QCOMPARE(s.text("px4.armed"), QString("hayır"));
	QCOMPARE(s.text("yeni_alan"), QString("x"));        // kept although unknown
}

void TestStatus::visionStatusMissingAndTooBig()
{
	const VisionStatus s = VisionStatus::parse(R"({"surum": 1, "hata": null})");
	QVERIFY(s.valid());
	QCOMPARE(s.text("yas_ms"), QString("bilinmiyor"));
	QCOMPARE(s.text("hata"), QString("bilinmiyor"));
	QCOMPARE(s.text("sureler.algila_ms"), QString("bilinmiyor"));
	QCOMPARE(s.ageMs(), -1.0);
	QCOMPARE(s.selected(), -1);
	QVERIFY(s.direction().isEmpty());

	QString why;
	QJsonObject big{{"dolgu", QString(9000, 'a')}};
	QVERIFY(!VisionStatus::parse(QJsonDocument(big).toJson(), &why).valid());
	QVERIFY(why.contains("çok büyük"));
	QVERIFY(!VisionStatus::parse("[1, 2]", &why).valid());
	QVERIFY(!VisionStatus::parse("{bozuk", &why).valid());
}

void TestStatus::sourceKeepsTheNewestGoodDatagram()
{
	VisionStatusSource source(0); // port 0: any free port, nothing is sent to it here
	source.take({R"({"secilen": 1, "kutular": [[0,0,1,1,0.4],[0,0,1,1,0.9]]})", "{bozuk", QByteArray(9000, ' ')}, 1000);
	QCOMPARE(source.dropped(), 2);
	QCOMPARE(source.selected(), 1);
	QCOMPARE(source.bestConfidence(), 0.9);           // the chosen box's confidence
	source.take({R"({"kutular": [[0,0,1,1,0.3],[0,0,1,1,0.6]]})", R"({"kutular": [], "hata": "kamera yok"})"}, 1100);
	QCOMPARE(source.error(), QString("kamera yok")); // only the newest one counts
	QCOMPARE(source.boxes().size(), 0);
	QCOMPARE(source.fieldText("yas_ms"), QString("bilinmiyor"));
}

// every change of "kip" between two datagrams, with that datagram's "son_olay"
void TestStatus::sourceTellsModeChanges()
{
	VisionStatusSource source(0);
	QSignalSpy spy(&source, &VisionStatusSource::modeChanged);
	const double now = nowMs();
	auto change = [&spy](int i) {
		const QList<QVariant> c = spy.at(i);
		return QStringList{c.at(0).toString(), c.at(1).toString(), c.at(2).toString()};
	};
	// every datagram is looked at, not only the newest of a read: active mode and its return in one read are both told
	source.take({R"({"kip": "golge"})", R"({"kip": "etkin", "son_olay": "kip etkin kabul: PX4 bulundu"})", R"({"kip": "etkin"})",
		     R"({"kip": "golge", "son_olay": "sim yeniden başladı: sim saati 812,4 s'den 0,6 s'ye döndü; önceki simin kareleri"})"},
		    now);
	QCOMPARE(spy.count(), 3);
	QCOMPARE(change(0), (QStringList{"", "golge", ""}));
	QCOMPARE(change(1), (QStringList{"golge", "etkin", "kip etkin kabul: PX4 bulundu"}));
	QCOMPARE(change(2), (QStringList{"etkin", "golge", "sim yeniden başladı: sim saati 812,4 s'den 0,6 s'ye döndü; önceki simin kareleri"}));
	source.take({R"({"kip": "golge", "son_olay": "kamera AYNI"})"}, now + 100); // the same kip in every packet: told once
	QCOMPARE(spy.count(), 3);
	source.take({R"({"kip": "etkin"})"}, now + 200);
	QCOMPARE(spy.count(), 4);
	// a chain that falls silent is forgotten: the next chain's first kip (shadow, as every chain starts) is no return
	source.take({R"({"kip": "etkin"})"}, now - 10000);
	QTRY_VERIFY_WITH_TIMEOUT(!source.live(), 3000);
	source.take({R"({"kip": "golge"})"}, nowMs());
	QCOMPARE(spy.count(), 5);
	QCOMPARE(change(4), (QStringList{"", "golge", ""}));
}

// the Olaylar line of a return to shadow mode the interface did not ask for
void TestStatus::shadowReturnLines()
{
	const QString todo = "Yön PX4'e gitmiyor; yeniden göndermek için PX4'e gönder → Active mode";
	// the chain's own event (Vision m12, dongu.py, _sim_yeniden_basladi)
	QVariantMap l = VisionStatus::shadowReturnLine("sim yeniden başladı: sim saati 812,4 s'den 0,6 s'ye döndü; önceki simin kareleri "
						       "ve bekleyen kararları unutuldu; active mode kapandı, shadow mode'dayız: PX4'e "
						       "göndermek için active mode'u yeniden seç");
	QCOMPARE(l["text"].toString(), "Zincir shadow mode'a döndü: sim yeniden başladı (sim saati 812,4 s'den 0,6 s'ye döndü). " + todo);
	QCOMPARE(l["kind"].toInt(), 2);
	QVERIFY(!l["wait"].toBool());
	// the event without its details: still the sim, without the clock
	l = VisionStatus::shadowReturnLine("sim yeniden başladı");
	QCOMPARE(l["text"].toString(), "Zincir shadow mode'a döndü: sim yeniden başladı. " + todo);
	// a request from elsewhere (vision_ayar kip golge) the chain accepted: kip_iste's own event; information, not a warning
	l = VisionStatus::shadowReturnLine("kip golge kabul: Shadow mode: PX4'e hiçbir şey gönderilmez");
	QVERIFY(l["text"].toString().startsWith("Zincir shadow mode'a geçti: istek arayüzün dışından geldi"));
	QCOMPARE(l["kind"].toInt(), 1);
	QVERIFY(!l["wait"].toBool());
	// a reason the interface does not know, or none: the chain's last event, and the line waits for the process finder
	l = VisionStatus::shadowReturnLine("kamera FARKLI: en büyük fark 12.000 px");
	QCOMPARE(l["text"].toString(), "Zincir kendiliğinden shadow mode'a döndü (zincirin son olayı: kamera FARKLI: en büyük fark 12.000 px). " + todo);
	QCOMPARE(l["kind"].toInt(), 2);
	QVERIFY(l["wait"].toBool());
	l = VisionStatus::shadowReturnLine("");
	QCOMPARE(l["text"].toString(), "Zincir kendiliğinden shadow mode'a döndü (zincir nedenini söylemedi). " + todo);
	QVERIFY(l["wait"].toBool());
}

// r5 B5: the point Pikselden yön turned into a direction, from the packet itself
void TestStatus::directionPixelOfThePacket()
{
	auto pixel = [](const QByteArray & slots_) { return VisionStatus::parse("{\"yuvalar\": " + slots_ + "}").directionPixel(); };
	QCOMPARE(pixel(R"([{"slot": "algilayici", "input": {"uv": [1, 2]}}, {"slot": "pikselden_yon", "input": {"uv": [1136.5, 587]}}])"),
		 (QVariantList{1136.5, 587.0}));
	QVERIFY(pixel(R"([{"slot": "pikselden_yon", "input": null}])").isEmpty());          // no chosen box in this frame
	QVERIFY(pixel(R"([{"slot": "pikselden_yon", "input": {"uv": [1136.5]}}])").isEmpty());
	QVERIFY(pixel(R"([{"slot": "pikselden_yon", "input": {"uv": [null, 587]}}])").isEmpty());
	QVERIFY(pixel("[]").isEmpty());
	QVERIFY(VisionStatus::parse(R"({"surum": 1})").directionPixel().isEmpty());
}

// r5 B5: a playback's results by the video's frame (the packet comes before its frame is on the screen)
void TestStatus::playedResultsByFrame()
{
	auto packet = [](const QString & trial, int frame, double u, const QByteArray & more = QByteArray()) {
		return QStringLiteral(R"({"oynatma": {"klasor": "%1", "kare_no": %2}, "kutular": [[0, 0, 1, 1, 0.5]], "secilen": 0,
			"yuvalar": [{"slot": "pikselden_yon", "input": {"uv": [%3, 300]}}]%4})")
		       .arg(trial, frame < 0 ? QStringLiteral("null") : QString::number(frame)).arg(u).arg(QString(more)).toUtf8();
	};
	VisionStatusSource source(0);
	auto u = [&](int frame) { return source.playedResult(frame).value("pixel").toList().value(0).toDouble(); };
	// two datagrams read together: both frames are kept, not only the newest
	source.take({packet("/d/a", 7, 100), packet("/d/a", 8, 200, R"(, "karsilastirma": {"tur": "canli", "son": {"a": [1, 0, 0]}})")}, nowMs());
	QCOMPARE(u(7), 100.0);
	QCOMPARE(u(8), 200.0);
	QCOMPARE(source.playedResult(8).value("selected").toInt(), 0);
	QCOMPARE(source.playedResult(8).value("boxes").toList().size(), 1);
	QCOMPARE(source.playedResult(8).value("compare").toMap().value("a").toList().size(), 3);
	QVERIFY(source.playedResult(7).value("compare").isNull());
	QVERIFY(source.playedResult(9).isEmpty());               // nothing about this frame: nothing drawn
	QVERIFY(source.playedResult(-1).isEmpty());              // no frame on the screen
	source.take({packet("/d/a", 7, 150)}, nowMs());          // the same frame again (another block): the new result
	QCOMPARE(u(7), 150.0);
	source.take({packet("/d/a", -1, 999)}, nowMs());         // a jump asked, its frame not worked yet: the old ones stay
	QCOMPARE(u(7), 150.0);
	QVERIFY(source.playedResult(-1).isEmpty());
	source.take({packet("/d/b", 8, 300)}, nowMs());          // another trial
	QVERIFY(source.playedResult(7).isEmpty());
	QCOMPARE(u(8), 300.0);
	source.take({R"({"yuvalar": []})"}, nowMs());            // no playback any more
	QVERIFY(source.playedResult(8).isEmpty());

	PlayedResults r;

	for (int k = 0; k < 200; k++) { r.add(VisionStatus::parse(packet("/d/a", k, k))); }

	QCOMPARE(r.size(), PlayedResults::KEEP);
	QVERIFY(r.of(199) && r.of(200 - PlayedResults::KEEP) && !r.of(199 - PlayedResults::KEEP));

	// the chain went quiet (1.5 s): the next chain's results are its own
	source.take({packet("/d/a", 3, 400)}, nowMs());
	QCOMPARE(u(3), 400.0);
	QTRY_VERIFY_WITH_TIMEOUT(source.playedResult(3).isEmpty(), 4000);
}

void TestStatus::headlineAllWellAndWorst()
{
	StatusSummary summary;
	auto item = [](const QString & name, int level, const QString & shortName = QString()) {
		return QVariantMap{{"name", name}, {"level", level}, {"shortName", shortName}, {"message", "..."}};
	};

	QVariantMap h = summary.headline({item("Sim", 0), item("PX4", 0), item("Kayıt", 1)}); // information is not a problem
	QCOMPARE(h.value("text").toString(), QString("Durum"));
	QCOMPARE(h.value("level").toInt(), 0);
	QCOMPARE(h.value("more").toInt(), 0);

	h = summary.headline({item("Sim", 2, "Sim yavaş"), item("PX4", 0)});
	QCOMPARE(h.value("text").toString(), QString("Sim yavaş"));
	QCOMPARE(h.value("level").toInt(), 2);
	QCOMPARE(h.value("more").toInt(), 0);

	h = summary.headline({item("Sim", 2, "Sim yavaş"), item("PX4", 3, "QGC kapalı"), item("Kamera", 2), item("Motorlar", 0)});
	QCOMPARE(h.value("text").toString(), QString("QGC kapalı")); // the worst comes forward
	QCOMPARE(h.value("level").toInt(), 3);
	QCOMPARE(h.value("more").toInt(), 2);

	h = summary.headline({item("Kamera", 2)});         // no short name: the item's name
	QCOMPARE(h.value("text").toString(), QString("Kamera"));
}

void TestStatus::speedOverTenSeconds()
{
	SpeedWindow w;
	QCOMPARE(w.average(), -1.0);

	for (int i = 0; i <= 40; i++) { w.add(i * 0.5, i * 0.5); } // 20 s at real time

	QVERIFY(qAbs(w.average() - 1.0) < 1e-9);

	for (int i = 1; i <= 20; i++) { w.add(20 + i * 0.5, 20 + i * 0.5 * 0.9); } // the last 10 s at 0.9

	QVERIFY(qAbs(w.average() - 0.9) < 0.006);
	QVERIFY(w.average() < SpeedWindow::SLOW);

	for (int i = 1; i <= 4; i++) { w.add(30 + i * 0.5, 29 + i * 0.5); } // 2 s fast again: still slow over 10 s

	QVERIFY(w.average() < SpeedWindow::SLOW);

	w.add(31, 0.1);                                     // a new sim (its clock went back) starts a new window
	QCOMPARE(w.average(), -1.0);
}

QTEST_GUILESS_MAIN(TestStatus)
#include "test_status.moc"
