// what goes in and out of every block. The cards' formats (from, carrier, rule, fields, live) with
// the live values of the messages the interface already gets: where a value comes from and goes to, whether it fits the
// format, whether it arrives (coming / late / missing); the pipeline's arrows get the same lamp. The catalogue of the
// samples (both repositories' cards) has no arrow whose kinds differ without saying how it changes.
#include "block_catalog.h"
#include "block_io.h"
#include "pipeline.h"
#include "px4_bridge.h"
#include "sim_blocks.h"
#include "vision_status_source.h"

#include <cmath>
#include <tuple>
#include <utility>

#include <QJsonDocument>
#include <QSignalSpy>
#include <QtTest/QtTest>

// declared before the samples: Qt 5's moc loses its way in the raw string literals below
class TestBlockIo : public QObject
{
	Q_OBJECT

private slots:
	void valuesAtAPath();
	void misfitSaysWhatDoesNotFit();
	void freshnessComingLateMissing();
	void valuesAsAPersonReadsThem();
	void whereItComesFromAndGoesTo();
	void theEndsOfACardWithTheirLiveValues();
	void aValueThatDoesNotFitOrIsNotThere();
	void theArrowsGetALamp();
	void theLampSaysWhatIsEmpty();
	void anEmptyPartIsAnEmptyValue();
	void theTipSaysWhatTheLampFollows();
	void theValuesOfAChainThatStoppedAreNotShown();
	void theCardWritesThePortItListensOn();
	void eachEndTellsItsOwnMeasuredRate();
	void aRateTheBridgeDoesNotTellSaysWhy();
	void aChainThatGetsNoFrameIsNotShownLive();
	void kindsThatDifferAreReported();
	void theSampleCataloguesHaveNoBrokenArrow();
	void theClosedEndNamesTheDataAndHowItTravels();
	void theArrowsTellTheDataTheyCarry();
	void theRunningOptionNamesItsOwnInput();
	void aPlaybackReadsTheGroundTruthFromTheRecord();
};

namespace
{
QVariantMap json(const char *text)
{
	return QJsonDocument::fromJson(QByteArray(text)).toVariant().toMap();
}

// the cards of the chain as the catalogue gives them (the formats of config/bloklar/, shortened)
QVariantMap cards()
{
	return json(R"({
	 "kare_kaynagi": {"slot": "kare_kaynagi", "order": 1, "name": "Kamera",
	   "input": {"kind": "scene", "text": "dışarıdan", "from": [{"slot": "dunya_insan", "when": "simde", "via": "yalnız resim"}],
	             "carrier": "gz konusu", "no_live": "resim durum mesajında taşınmaz", "fields": [{"name": "resim", "unit": "G×Y"}]},
	   "output": {"kind": "frame", "text": "kare", "carrier": "Python değeri", "hz": 30, "live": "slot.output",
	              "fields": [{"name": "resim", "unit": "Y×G×3"}, {"name": "t_cekim", "unit": "sn", "key": "t"},
	                         {"name": "genislik", "unit": "px", "key": "size.0", "min": 1}]}},
	 "algilayici": {"slot": "algilayici", "order": 2, "name": "İnsanı bul",
	   "input": {"kind": "frame", "text": "kare", "from": ["kare_kaynagi", {"slot": "ground_truth", "when": "gerçek kutu", "via": "kutu konusu"}]},
	   "output": {"kind": "boxes", "text": "kutular", "carrier": "list[Kutu]", "hz": 30, "rule": "kutu_denetle", "live": "kutular.*",
	              "empty": "kutu yok",
	              "fields": [{"name": "u0", "unit": "px", "key": 0, "min": 0}, {"name": "v0", "unit": "px", "key": 1, "min": 0},
	                         {"name": "u1", "unit": "px", "key": 2, "min": 0}, {"name": "v1", "unit": "px", "key": 3, "min": 0},
	                         {"name": "guven", "unit": "-", "key": 4, "min": 0, "max": 1}]}},
	 "hedef_secici": {"slot": "hedef_secici", "order": 3, "name": "Hedefi seç",
	   "input": {"kind": "boxes", "text": "kutular", "from": ["algilayici"]},
	   "output": {"kind": "box", "text": "seçilen", "carrier": "Kutu ya da None", "hz": 30, "live": "slot.output.box", "len": 5,
	              "empty": "bu karede hedef yok", "lamp_empty": "hedef yok", "fields": [{"name": "u0", "unit": "px", "key": 0, "min": 0}]}},
	 "pikselden_yon": {"slot": "pikselden_yon", "order": 4, "name": "Pikselden yön",
	   "input": {"kind": "pixel", "text": "kutunun ortası", "from": [{"slot": "hedef_secici", "via": "Kutu.orta"}],
	             "carrier": "Kutu", "hz": 30, "live": "slot.input.uv", "len": 2, "empty": "hedef yok",
	             "fields": [{"name": "u", "unit": "px", "key": 0, "min": 0}, {"name": "v", "unit": "px", "key": 1, "min": 0}]},
	   "output": {"kind": "direction", "text": "yön", "carrier": "Yon", "hz": 30, "rule": "yon_denetle", "live": "slot.output.dir",
	              "len": 3, "norm": 1, "empty": "yön yok",
	              "fields": [{"name": "x", "unit": "-", "key": 0}, {"name": "y", "unit": "-", "key": 1}, {"name": "z", "unit": "-", "key": 2}]}},
	 "bozucu": {"slot": "bozucu", "order": 5, "name": "Gecikme / gürültü",
	   "input": {"kind": "direction", "text": "yön", "from": [{"slot": "pikselden_yon", "via": "hedef ve t eklenir"}],
	             "carrier": "KareSonucu", "hz": 30, "live": "slot.input",
	             "fields": [{"name": "yon", "unit": "-", "key": "dir", "len": 3, "norm": 1}, {"name": "hedef_var", "unit": "evet / hayır", "key": "target"},
	                        {"name": "t_cekim", "unit": "sn", "key": "t"}]},
	   "output": {"kind": "direction", "text": "yön", "carrier": "aynı", "hz": 30, "live": "slot.output",
	              "fields": [{"name": "yon", "unit": "-", "key": "dir", "len": 3, "norm": 1}]}},
	 "gonderici": {"slot": "gonderici", "order": 6, "name": "PX4'e gönder",
	   "input": {"kind": "direction", "text": "yön", "from": ["bozucu"]},
	   "output": {"kind": "message", "text": "AF_LOS", "carrier": "MAVLink", "hz": 30, "live": "slot.output.data", "len": 6,
	              "fields": [{"name": "data[0]", "unit": "-", "key": 0}, {"name": "time_usec", "unit": "µs"}]}},
	 "takip_modu": {"slot": "takip_modu", "order": 7, "name": "Takip modu",
	   "input": {"kind": "message", "text": "AF_LOS", "from": ["gonderici", {"slot": "konum_kaynagi", "when": "Follow Target"}],
	             "carrier": "auto_follow_status", "hz": 30, "live": "input", "empty": "AF_LOS almıyor",
	             "fields": [{"name": "los_seq", "unit": "-", "key": "los_seq"}]},
	   "output": {"kind": "setpoint", "text": "hız isteği", "carrier": "uORB", "hz": 50, "live": "output.auto_follow.guidance",
	              "fields": [{"name": "vel_cmd", "unit": "m/s", "key": "vel_cmd", "len": 2}]}},
	 "dron": {"slot": "dron", "order": 8, "name": "Dron",
	   "input": {"kind": "setpoint", "text": "hız isteği", "from": ["takip_modu"], "carrier": "uORB", "hz": 50, "live": "input",
	             "fields": [{"name": "vel_sp", "unit": "m/s", "key": "vel_sp", "len": 3}]},
	   "output": {"kind": "motion", "text": "hareket", "carrier": "Gazebo", "hz": 50, "live": "output",
	              "fields": [{"name": "speed", "unit": "m/s", "key": "speed", "min": 0}]}},
	 "dunya_insan": {"slot": "dunya_insan", "order": 9, "name": "Dünya ve insan",
	   "input": {"kind": "motion", "text": "hareket", "from": ["dron"]},
	   "output": {"kind": "scene", "text": "sahne", "carrier": "gz konuları", "no_live": "sahnenin kendi mesajı yok",
	              "fields": [{"name": "image", "unit": "G×Y"}]}}
	})");
}

// the chain's status (version 2) with one frame's values
QVariantMap packet()
{
	return json(R"({"surum": 2, "kutular": [[1102, 548, 1202, 748, 0.9], [10, 0, 15, 5, 0.5]], "secilen": 0,
	  "yuvalar": [
	   {"slot": "kare_kaynagi", "hz": 30, "output": {"frame": 7, "t": 100.2, "size": [2304, 1296], "dropped": 1}},
	   {"slot": "algilayici", "hz": 30, "input": {"frame": 7}, "output": {"boxes": 2}},
	   {"slot": "hedef_secici", "hz": 30, "output": {"selected": 0, "box": [1102, 548, 1202, 748, 0.9]}},
	   {"slot": "pikselden_yon", "hz": 30, "input": {"uv": [1152, 648]}, "output": {"dir": [0.998, 0.0, 0.0632], "right_deg": 0}},
	   {"slot": "bozucu", "hz": 30, "input": {"t": 100.2, "dir": [0.998, 0.0, 0.0632], "target": true},
	    "output": {"queued": 0, "dir": [0.998, 0.0, 0.0632], "target": true, "t": 100.2}},
	   {"slot": "gonderici", "hz": 30, "output": {"seq": 3, "data": [0.998, 0.0, 0.0632, 16.0, 3.0, 1.0]}}
	  ]})");
}

QMap<QString, IoSource> visionSources(const QVariantMap &p, double ageMs = 20)
{
	QMap<QString, IoSource> sources;

	for (const QVariant &item : p.value("yuvalar").toList()) {
		IoSource s;
		s.root = p;
		s.root["slot"] = item.toMap();
		s.ageMs = ageMs;
		s.hz = item.toMap().value("hz").toDouble();
		s.source = "Vision zincirinin durum mesajı (UDP 5610)";
		sources[item.toMap().value("slot").toString()] = s;
	}

	return sources;
}

QVariantMap endOf(const QVariantList &ends, const QString &side)
{
	for (const QVariant &e : ends) {
		if (e.toMap().value("side").toString() == side) { return e.toMap(); }
	}

	return QVariantMap();
}

QStringList slotsOf(const QVariantList &peers)
{
	QStringList out;

	for (const QVariant &p : peers) { out << p.toMap().value("slot").toString(); }

	return out;
}

QString field(const QVariantMap &end, const QString &name)
{
	for (const QVariant &f : end.value("fields").toList()) {
		if (f.toMap().value("name").toString() == name) { return f.toMap().value("value").toString(); }
	}

	return "?";
}
}


void TestBlockIo::valuesAtAPath()
{
	const QVariantMap root = json(R"({"a": {"b": [10, {"c": 3}]}, "n": null})");
	bool found = false;
	QCOMPARE(BlockIo::valueAt(root, "a.b.0", &found).toInt(), 10);
	QVERIFY(found);
	QCOMPARE(BlockIo::valueAt(root, "a.b.1.c", &found).toInt(), 3);
	QVERIFY(found);
	BlockIo::valueAt(root, "n", &found);
	QVERIFY(found); // a null at its end is found
	BlockIo::valueAt(root, "a.x", &found);
	QVERIFY(!found);
	BlockIo::valueAt(root, "a.b.5", &found);
	QVERIFY(!found);
	BlockIo::valueAt(root, "a.b.-1", &found);
	QVERIFY(!found);
	BlockIo::valueAt(root, "n.x", &found);
	QVERIFY(!found);
}

void TestBlockIo::misfitSaysWhatDoesNotFit()
{
	const QVariantMap c = cards();
	const QVariantMap boxes = c["algilayici"].toMap()["output"].toMap();
	QCOMPARE(BlockIo::misfit(boxes, json(R"({"v": [[1, 2, 30, 40, 0.5]]})")["v"]), QString());
	QCOMPARE(BlockIo::misfit(boxes, json(R"({"v": [[1, 2, 30, 40, 1.5]]})")["v"]), QString("guven en çok 1 olmalı, gelen 1,5"));
	QCOMPARE(BlockIo::misfit(boxes, json(R"({"v": [[1, 2, 30, 40, 0.5], [-3, 2, 30, 40, 0.5]]})")["v"]),
		 QString("2. kayıt: u0 en az 0 olmalı, gelen -3"));
	QCOMPARE(BlockIo::misfit(boxes, json(R"({"v": [[1, 2, 30]]})")["v"]), QString("v1 yok"));
	QVERIFY(BlockIo::misfit(boxes, json(R"({"v": {"boxes": 1}})")["v"]).startsWith("kayıt listesi olmalı"));
	QCOMPARE(BlockIo::misfit(boxes, QVariant()), QString()); // null fits: the end's "empty" says what it means
	const QVariantMap dir = c["pikselden_yon"].toMap()["output"].toMap();
	QCOMPARE(BlockIo::misfit(dir, QVariantList{1.0, 0.0, 0.0}), QString());
	QCOMPARE(BlockIo::misfit(dir, QVariantList{0.9, 0.0, 0.0}), QString("değer uzunluğu 1 olmalı, gelen 0,9000"));
	QCOMPARE(BlockIo::misfit(dir, QVariantList{1.0, 0.0}), QString("değer 3 değer olmalı, gelen 2"));
	QVERIFY(BlockIo::misfit(dir, QVariantList{1.0, "x", 0.0}).contains("sayı olmalı"));
	QVERIFY(BlockIo::misfit(dir, QVariantList{std::nan(""), 0.0, 0.0}).contains("sonlu olmalı"));
	const QVariantMap disturber = c["bozucu"].toMap()["output"].toMap();
	QVERIFY(BlockIo::misfit(disturber, json(R"({"dir": [1, 1, 0]})")).startsWith("yon uzunluğu 1 olmalı"));
	QCOMPARE(BlockIo::misfit(disturber, json(R"({"dir": null})")), QString()); // an empty field is allowed
}

void TestBlockIo::freshnessComingLateMissing()
{
	// the Vision chain: a packet with every value (30 a second)
	QCOMPARE(BlockIo::freshness(true, 20, 30, 30, 0), int(BlockIo::Coming));
	QCOMPARE(BlockIo::freshness(true, 450, 30, 30, 0), int(BlockIo::Late));   // older than 300 ms
	QCOMPARE(BlockIo::freshness(true, 20, 12, 30, 0), int(BlockIo::Late));    // less than half the expected rate
	QCOMPARE(BlockIo::freshness(true, 20, 0, 30, 0), int(BlockIo::Missing));  // nothing flows
	QCOMPARE(BlockIo::freshness(true, 2500, 30, 30, 0), int(BlockIo::Missing));
	QCOMPARE(BlockIo::freshness(false, 20, 30, 30, 0), int(BlockIo::Missing));
	QCOMPARE(BlockIo::freshness(true, -1, 30, 30, 0), int(BlockIo::Missing));
	// /auto_follow/sim_durum: twice a second; a message of 600 ms is not late, one of 900 ms is
	QCOMPARE(BlockIo::freshness(true, 600, 30, 30, 500), int(BlockIo::Coming));
	QCOMPARE(BlockIo::freshness(true, 900, 30, 30, 500), int(BlockIo::Late));
	// the PX4 bridge: its rate is ULog's sampling, not the topic's: not compared
	QCOMPARE(BlockIo::freshness(true, 50, 10, 50, 100, false), int(BlockIo::Coming));
	QCOMPARE(BlockIo::freshness(true, 50, -1, -1, 100), int(BlockIo::Coming)); // no rate told, none expected
	QCOMPARE(BlockIo::freshText(BlockIo::Late), QString("gecikiyor"));
}

void TestBlockIo::valuesAsAPersonReadsThem()
{
	QCOMPARE(BlockIo::valueText(QVariant()), QString("—"));
	QCOMPARE(BlockIo::valueText(true), QString("evet"));
	QCOMPARE(BlockIo::valueText(3.0), QString("3"));
	QCOMPARE(BlockIo::valueText(0.99812), QString("0,998"));
	QCOMPARE(BlockIo::valueText(16.04), QString("16,04"));
	QCOMPARE(BlockIo::valueText(0.36), QString("0,36"));   // no trailing zeros
	QCOMPARE(BlockIo::valueText(QVariantList{0.998, 0.0, -0.0632}), QString("(0,998 · 0 · -0,063)"));
	QCOMPARE(BlockIo::valueText(json(R"({"v": [[1, 2], [3, 4]]})")["v"]), QString("2 öğe"));
	QCOMPARE(BlockIo::valueText(json(R"({"a": 1, "b": {"c": 2}})")), QString("a 1 · b {…}"));
	QVERIFY(BlockIo::valueText(QString(200, 'x')).size() <= 90);
}

void TestBlockIo::whereItComesFromAndGoesTo()
{
	const QVariantMap c = cards();
	QCOMPARE(slotsOf(BlockIo::peersOf("algilayici", "input", c)), QStringList({"kare_kaynagi", "ground_truth"}));
	const QVariantMap truth = BlockIo::peersOf("algilayici", "input", c)[1].toMap();
	QCOMPARE(truth["when"].toString(), QString("gerçek kutu"));
	QCOMPARE(truth["via"].toString(), QString("kutu konusu"));
	QCOMPARE(truth["known"].toBool(), false);   // ground_truth's card is not in this catalogue
	QCOMPARE(truth["name"].toString(), QString("ground_truth"));
	// where an output goes is found from the inputs, never written twice
	QCOMPARE(slotsOf(BlockIo::peersOf("kare_kaynagi", "output", c)), QStringList({"algilayici"}));
	QCOMPARE(slotsOf(BlockIo::peersOf("gonderici", "output", c)), QStringList({"takip_modu"}));
	QCOMPARE(slotsOf(BlockIo::peersOf("dron", "output", c)), QStringList({"dunya_insan"}));
	QCOMPARE(BlockIo::peersOf("dron", "output", c)[0].toMap()["name"].toString(), QString("Dünya ve insan"));
}

void TestBlockIo::theEndsOfACardWithTheirLiveValues()
{
	const QVariantMap c = cards();
	const QVariantList ends = BlockIo::ends("pikselden_yon", c, visionSources(packet()));
	QCOMPARE(ends.size(), 2);
	const QVariantMap in = endOf(ends, "input"), out = endOf(ends, "output");
	QCOMPARE(in["title"].toString(), QString("GİRDİ"));
	QCOMPARE(slotsOf(in["peers"].toList()), QStringList({"hedef_secici"}));
	QCOMPARE(in["peers"].toList()[0].toMap()["via"].toString(), QString("Kutu.orta"));
	QCOMPARE(field(in, "u"), QString("1152"));
	QCOMPARE(field(in, "v"), QString("648"));
	QCOMPARE(in["fit"].toInt(), 1);
	QCOMPARE(in["fresh"].toInt(), int(BlockIo::Coming));
	QCOMPARE(out["carrier"].toString(), QString("Yon"));
	QCOMPARE(out["rule"].toString(), QString("yon_denetle"));
	QCOMPARE(out["expectedHz"].toDouble(), 30.0);
	QCOMPARE(field(out, "x"), QString("0,998"));
	QCOMPARE(field(out, "z"), QString("0,063"));
	QCOMPARE(out["fit"].toInt(), 1);
	QCOMPARE(out["fitText"].toString(), QString("biçim uygun"));
	QCOMPARE(out["summary"].toString(), QString("x 0,998 · y 0 · z 0,063"));   // the card's short line
	QCOMPARE(in["summary"].toString(), QString("u 1152 px · v 648 px"));
	QCOMPARE(slotsOf(out["peers"].toList()), QStringList({"bozucu"}));
	QVERIFY(out["freshTip"].toString().contains("beklenen 30/sn · ölçülen 30/sn · 20 ms önce"));
	// an input without a format of its own shows the format of the arrow: the output of the block it comes from
	const QVariantMap chooserIn = endOf(BlockIo::ends("hedef_secici", c, visionSources(packet())), "input");
	QCOMPARE(chooserIn["formatFrom"].toString(), QString("algilayici"));
	QCOMPARE(chooserIn["formatFromName"].toString(), QString("İnsanı bul"));
	QCOMPARE(chooserIn["records"].toInt(), 2);
	QCOMPARE(chooserIn["liveText"].toString(), QString("2 kayıt · ilki aşağıda"));
	QCOMPARE(chooserIn["summary"].toString(), QString("2 kayıt · ilki: u0 1102 px · v0 548 px · u1 1202 px · v1 748 px · guven 0,9"));
	QCOMPARE(field(chooserIn, "guven"), QString("0,9"));
	// a field the message does not carry, and a block whose live value cannot be seen
	const QVariantMap senderOut = endOf(BlockIo::ends("gonderici", c, visionSources(packet())), "output");
	QCOMPARE(field(senderOut, "data[0]"), QString("0,998"));
	QCOMPARE(field(senderOut, "time_usec"), QString("mesajda yok"));
	// a "unit" that lists the values ("evet / hayır", "1 / 0") is not said again after the value (the live sim of 13.12:
	// "hedef_var evet evet / hayır"); the table of the fields still has it
	const QVariantMap disturberIn = endOf(BlockIo::ends("bozucu", c, visionSources(packet())), "input");
	QCOMPARE(disturberIn["summary"].toString(), QString("yon (0,998 · 0 · 0,063) · hedef_var evet · t_cekim 100,2 sn"));
	QCOMPARE(field(disturberIn, "hedef_var"), QString("evet"));
	const QVariantMap world = endOf(BlockIo::ends("dunya_insan", c, {}), "output");
	QCOMPARE(world["fresh"].toInt(), int(BlockIo::NoLamp));
	QCOMPARE(world["liveText"].toString(), QString("canlı değer yok: sahnenin kendi mesajı yok"));
	QCOMPARE(world["fit"].toInt(), -1);
	QCOMPARE(world["summary"].toString(), world["liveText"].toString());
	// a card of before (kind and text only): no ends, the card keeps its old line
	QVariantMap old = c;
	old["dron"] = json(R"({"slot": "dron", "input": {"kind": "setpoint", "text": "hız isteği"}, "output": {"kind": "motion", "text": "hareket"}})");
	QVERIFY(BlockIo::ends("dron", old, {}).isEmpty());
	// no target this frame: an empty value fits, the card says what it means; nothing arrives on that arrow
	QVariantMap p = packet();
	QVariantList rows = p["yuvalar"].toList();
	QVariantMap chooser = rows[2].toMap();
	chooser["output"] = json(R"({"selected": null, "box": null})");
	rows[2] = chooser;
	p["yuvalar"] = rows;
	const QVariantMap chosen = endOf(BlockIo::ends("hedef_secici", c, visionSources(p)), "output");
	QCOMPARE(chosen["liveText"].toString(), QString("boş: bu karede hedef yok"));
	QCOMPARE(chosen["fit"].toInt(), 1);
	QCOMPARE(chosen["fresh"].toInt(), int(BlockIo::Missing));
}

void TestBlockIo::aValueThatDoesNotFitOrIsNotThere()
{
	const QVariantMap c = cards();
	QVariantMap p = packet();
	QVariantList rows = p["yuvalar"].toList();
	QVariantMap direction = rows[3].toMap();
	direction["output"] = json(R"({"dir": [0.5, 0.0, 0.0]})"); // a block's new code that forgot to normalise
	rows[3] = direction;
	QVariantMap sender = rows[5].toMap();
	sender["output"] = json(R"({"seq": 3})");                  // ... and one whose message lost a key
	rows[5] = sender;
	p["yuvalar"] = rows;
	const QVariantMap out = endOf(BlockIo::ends("pikselden_yon", c, visionSources(p)), "output");
	QCOMPARE(out["fit"].toInt(), 0);
	QCOMPARE(out["fitText"].toString(), QString("biçim uymuyor: değer uzunluğu 1 olmalı, gelen 0,5000"));
	const QVariantMap sent = endOf(BlockIo::ends("gonderici", c, visionSources(p)), "output");
	QCOMPARE(sent["fit"].toInt(), 0);
	QCOMPARE(sent["liveText"].toString(), QString("mesajda yok: slot.output.data"));
	// no message at all: said, never a zero
	const QVariantMap follow = endOf(BlockIo::ends("takip_modu", c, {}), "input");
	QCOMPARE(follow["liveText"].toString(), QString("mesaj gelmiyor: PX4 köprüsünün mesajı (sim_px4_kopru)"));
	QCOMPARE(follow["fresh"].toInt(), int(BlockIo::Missing));
	QCOMPARE(follow["fit"].toInt(), -1);
	QCOMPARE(field(follow, "los_seq"), QString());
}

void TestBlockIo::theArrowsGetALamp()
{
	const QVariantMap c = cards();
	QMap<QString, IoSource> sources = visionSources(packet());
	IoSource bridge;
	bridge.root = json(R"({"input": null, "output": {"auto_follow": null}})");  // shadow mode: the follow mode takes no AF_LOS
	bridge.ageMs = 50;
	bridge.hz = 10;
	bridge.reportMs = 100;
	bridge.rateComparable = false;
	sources["takip_modu"] = bridge;
	IoSource drone = bridge;
	drone.root = json(R"({"input": {"vel_sp": [1.5, 0.0, null]}, "output": {"speed": 1.0}})");
	sources["dron"] = drone;
	const QVariantList states = BlockIo::arrowStates(c, sources);
	QCOMPARE(states.size(), Pipeline::slotIds().size() - 1);
	for (int i = 0; i < 5; i++) { QCOMPARE(states[i].toMap()["fresh"].toInt(), int(BlockIo::Coming)); }
	// gonderici → takip_modu: what arrives at the follow mode (its own report), not what Vision sent
	QCOMPARE(states[5].toMap()["fresh"].toInt(), int(BlockIo::Missing));
	QVERIFY(states[5].toMap()["freshTip"].toString().contains("boş: AF_LOS almıyor"));
	QCOMPARE(states[6].toMap()["fresh"].toInt(), int(BlockIo::Coming)); // the speed asked arrives at the drone
	QVERIFY(states[6].toMap()["freshTip"].toString().contains("ULog akışının örneklemesi"));
	// the pipeline's arrows keep their text and get the lamp
	QVariantList arrows;
	for (int i = 0; i < 7; i++) { arrows << QVariantMap{{"text", QString("ok %1").arg(i)}, {"flowing", true}}; }
	const QVariantList lit = BlockIo::withFreshness(arrows, states);
	QCOMPARE(lit[2].toMap()["text"].toString(), QString("ok 2"));
	QCOMPARE(lit[2].toMap()["freshText"].toString(), QString("geliyor"));
	QCOMPARE(lit[5].toMap()["freshText"].toString(), QString("yok"));
	// the chain is slow: its packet is late
	const QVariantList late = BlockIo::arrowStates(c, visionSources(packet(), 600));
	QCOMPARE(late[0].toMap()["fresh"].toInt(), int(BlockIo::Late));
	// no catalogue: no lamp
	QCOMPARE(BlockIo::arrowStates({}, sources)[0].toMap()["fresh"].toInt(), int(BlockIo::NoLamp));
}

// "yok" is a message that does not come; a message whose value is empty says what is empty (the card's lamp_empty)
void TestBlockIo::theLampSaysWhatIsEmpty()
{
	const QVariantMap c = cards();
	QVariantMap p = packet();
	QVariantList slots_ = p["yuvalar"].toList();

	for (QVariant &item : slots_) {
		QVariantMap slot = item.toMap();

		if (slot["slot"].toString() == "hedef_secici") { slot["output"] = QVariantMap{{"selected", QVariant()}, {"box", QVariant()}}; }

		item = slot;
	}

	p["yuvalar"] = slots_;
	QMap<QString, IoSource> sources = visionSources(p);
	const auto lamp = [&c](const QMap<QString, IoSource> &from) { return endOf(BlockIo::ends("hedef_secici", c, from), "output"); };
	QCOMPARE(lamp(sources)["freshText"].toString(), QString("hedef yok"));
	QCOMPARE(lamp(sources)["fresh"].toInt(), int(BlockIo::Missing));   // still grey
	// its value, a late message, no message: as before
	QCOMPARE(lamp(visionSources(packet()))["freshText"].toString(), QString("geliyor"));
	QCOMPARE(lamp(visionSources(p, 2500))["freshText"].toString(), QString("yok"));
	QCOMPARE(lamp({})["freshText"].toString(), QString("yok"));
	// no frame comes (a paused sim): the empty value is the last frame's
	sources["hedef_secici"].stalled = "kare gelmiyor";
	QCOMPARE(lamp(sources)["freshText"].toString(), QString("yok"));
	// a card that writes no word of its own keeps "yok"
	IoSource bridge;
	bridge.root = json(R"({"input": null})");
	bridge.ageMs = 50;
	QCOMPARE(endOf(BlockIo::ends("takip_modu", c, {{"takip_modu", bridge}}), "input")["freshText"].toString(), QString("yok"));
}

// a frame without a target: the chain does not call Pikselden yön and sends its input and output as null; that is an
// empty value, not a card whose place is missing in the message (the live sim of 28.12: a red "biçim uymuyor")
void TestBlockIo::anEmptyPartIsAnEmptyValue()
{
	QVariantMap c = cards();
	IoSource chain;
	chain.root = json(R"({"slot": {"slot": "pikselden_yon", "input": null, "output": null}})");
	chain.ageMs = 20;
	const auto ends = [&]() { return BlockIo::ends("pikselden_yon", c, {{"pikselden_yon", chain}}); };

	for (const char *side : {"input", "output"}) {
		const QVariantMap end = endOf(ends(), side);
		QCOMPARE(end["fit"].toInt(), 1);
		QVERIFY2(end["liveText"].toString().startsWith("boş: "), qPrintable(end["liveText"].toString()));
		QCOMPARE(end["hasValue"].toBool(), false);
		QCOMPARE(end["fresh"].toInt(), int(BlockIo::Missing));
	}

	// a place that is not there is still said, also beside an empty part
	chain.root = json(R"({"slot": {"slot": "pikselden_yon", "input": {"px": [1, 2]}, "output": null}})");
	QCOMPARE(endOf(ends(), "input")["fit"].toInt(), 0);
	QCOMPARE(endOf(ends(), "input")["liveText"].toString(), QString("mesajda yok: slot.input.uv"));
}

// Dron's output is named after the motor commands, its lamp follows the measured motion: the tip says so (lamp_note)
void TestBlockIo::theTipSaysWhatTheLampFollows()
{
	QVariantMap c = cards();
	IoSource bridge;
	bridge.root = json(R"({"output": {"speed": 1.0}})");
	bridge.ageMs = 50;
	bridge.hz = 10;
	bridge.reportMs = 100;
	const auto tip = [&]() { return endOf(BlockIo::ends("dron", c, {{"dron", bridge}}), "output")["freshTip"].toString(); };
	QVERIFY(tip().startsWith("beklenen 50/sn"));
	QVariantMap drone = c["dron"].toMap(), out = drone["output"].toMap();
	out["lamp_note"] = "ölçülen hıza bakar";
	drone["output"] = out;
	c["dron"] = drone;
	QVERIFY2(tip().startsWith("lamba ölçülen hıza bakar · beklenen 50/sn"), qPrintable(tip()));
}

// the data's name and its carrier on every end: a card's closed end begins with them, as PX4's architecture
// diagram labels its arrows, instead of the neighbouring blocks' names (those stay in "Biçimi göster")
static QVariantMap labelledCards()
{
	QVariantMap c = cards();
	auto set = [&c](const char *slot, const char *side, const QVariantMap & label) {
		QVariantMap card = c[slot].toMap();
		QVariantMap end = card[side].toMap();
		for (auto it = label.begin(); it != label.end(); ++it) { end[it.key()] = it.value(); }
		card[side] = end;
		c[slot] = card;
	};
	set("bozucu", "input", {{"signal", "yön ve hedef"}, {"link", "aynı programda"}});
	set("bozucu", "output", {{"signal", "yön, hedef var / yok"}, {"link", "aynı programda"}});
	set("gonderici", "output", {{"signal", "hedef yönü (AF_LOS)"}, {"link", "MAVLink 2 DEBUG_FLOAT_ARRAY, UDP 14540"},
		{"link_real", "MAVLink 2, TELEM2 (UART)"}});
	set("dunya_insan", "output", {{"signal", "kamera resmi"}, {"link", "gz topic …/image"}});
	set("hedef_secici", "input", {{"signal", "kutular"}, {"link", "aynı programda"}});
	return c;
}

void TestBlockIo::theClosedEndNamesTheDataAndHowItTravels()
{
	const QVariantMap c = labelledCards();
	const QMap<QString, IoSource> sources = visionSources(packet());
	const QVariantMap sent = endOf(BlockIo::ends("gonderici", c, sources), "output");
	QCOMPARE(sent["signal"].toString(), QString("hedef yönü (AF_LOS)"));
	QCOMPARE(sent["link"].toString(), QString("MAVLink 2 DEBUG_FLOAT_ARRAY, UDP 14540"));
	QCOMPARE(sent["linkReal"].toString(), QString("MAVLink 2, TELEM2 (UART)"));
	QCOMPARE(sent["label"].toString(), QString("hedef yönü (AF_LOS) · MAVLink 2 DEBUG_FLOAT_ARRAY, UDP 14540 · 30 Hz"));
	QCOMPARE(sent["labelReal"].toString(), QString("hedef yönü (AF_LOS) · MAVLink 2, TELEM2 (UART) · 30 Hz"));
	// an input with no format of its own takes the name of the output it comes from, as it takes its format
	const QVariantMap taken = endOf(BlockIo::ends("gonderici", c, sources), "input");
	QCOMPARE(taken["label"].toString(), QString("yön, hedef var / yok · aynı programda · 30 Hz"));
	QCOMPARE(taken["labelReal"].toString(), QString());
	// an input with a format of its own says its own
	QCOMPARE(endOf(BlockIo::ends("bozucu", c, sources), "input")["label"].toString(), QString("yön ve hedef · aynı programda · 30 Hz"));
	// an input that names its data but writes no format: the rate of the format it takes (its producer's)
	QCOMPARE(endOf(BlockIo::ends("hedef_secici", c, sources), "input")["label"].toString(), QString("kutular · aynı programda · 30 Hz"));
	// no rate written: no rate said
	QCOMPARE(endOf(BlockIo::ends("dunya_insan", c, sources), "output")["label"].toString(), QString("kamera resmi · gz topic …/image"));
	// a card of before (no signal): no label, the card shows the blocks it comes from as it did
	const QVariantMap old = endOf(BlockIo::ends("takip_modu", c, sources), "input");
	QCOMPARE(old["signal"].toString(), QString());
	QCOMPARE(old["label"].toString(), QString());
	QCOMPARE(slotsOf(old["peers"].toList()), QStringList({"gonderici", "konum_kaynagi"}));
	// the same label for the SİM row's arrows
	QCOMPARE(BlockIo::labelOf("gonderici", "output", c)["label"].toString(), QString("hedef yönü (AF_LOS) · MAVLink 2 DEBUG_FLOAT_ARRAY, UDP 14540"));
	QCOMPARE(BlockIo::labelOf("takip_modu", "output", c)["label"].toString(), QString());
}

void TestBlockIo::theArrowsTellTheDataTheyCarry()
{
	const QVariantMap c = labelledCards();
	const QVariantList states = BlockIo::arrowStates(c, visionSources(packet()));
	QCOMPARE(states[0].toMap()["label"].toString(), QString());                         // no name written: none
	QCOMPARE(states[3].toMap()["label"].toString(), QString("yön ve hedef · aynı programda")); // the next block's input
	QCOMPARE(states[4].toMap()["label"].toString(), QString("yön, hedef var / yok · aynı programda")); // its format's
	// The follow mode's card names nothing yet: the arrow says what the sender sends
	QCOMPARE(states[5].toMap()["label"].toString(), QString("hedef yönü (AF_LOS) · MAVLink 2 DEBUG_FLOAT_ARRAY, UDP 14540"));
	QCOMPARE(states[5].toMap()["labelReal"].toString(), QString("hedef yönü (AF_LOS) · MAVLink 2, TELEM2 (UART)"));
	QVariantList arrows;
	for (int i = 0; i < 7; i++) { arrows << QVariantMap{{"text", QString("ok %1").arg(i)}, {"flowing", true}}; }
	QCOMPARE(BlockIo::withFreshness(arrows, states)[5].toMap()["label"].toString(), states[5].toMap()["label"].toString());
	// no catalogue: no label
	QCOMPARE(BlockIo::arrowStates({}, {})[5].toMap()["label"].toString(), QString());
}

// options[].input: an option that takes other data than its card's input names it, and the end
// follows the running option: the ground truth's box instead of the picture, FOLLOW_TARGET instead of AF_LOS
static QVariantMap cardsWithOptions()
{
	QVariantMap c = labelledCards();
	QVariantMap person = c["algilayici"].toMap(), follow = c["takip_modu"].toMap();
	QVariantMap frame = person["input"].toMap(), los = follow["input"].toMap();
	frame["signal"] = "kamera karesi";
	frame["link"] = "aynı programda";
	person["input"] = frame;
	person["options"] = QVariantList{
		QVariantMap{{"option", "kusursuz_kutu"}, {"input", QVariantMap{{"from", QVariantList{"ground_truth"}}, {"signal", "gerçek kutu (Float_V)"},
			{"link", "gz topic /kutu"}, {"link_replay", "gercek_degerler.csv"}, {"text", "gerçek kutu; resim kullanılmaz"}}}},
		QVariantMap{{"option", "opencv_onnx"}}};
	c["algilayici"] = person;
	los["signal"] = "hedef yönü (AF_LOS)";
	los["link"] = "UDP 14540";
	los["link_real"] = "TELEM2";
	follow["input"] = los;
	follow["options"] = QVariantList{QVariantMap{{"option", "auto_follow"}},
		QVariantMap{{"option", "follow_target"}, {"input", QVariantMap{{"from", QVariantList{"konum_kaynagi"}}, {"signal", "FOLLOW_TARGET"}, {"link", "UDP 14030"}}}}};
	c["takip_modu"] = follow;
	auto made = [](int order, const char *slot, const char *name, const char *signal, double hz, const char *key) {
		return QVariantMap{{"slot", slot}, {"order", order}, {"name", name}, {"input", QVariantMap{{"kind", "scene"}, {"text", "—"}}},
			{"output", QVariantMap{{"kind", slot}, {"text", "—"}, {"signal", signal}, {"hz", hz}, {"live", "output"},
				{"fields", QVariantList{QVariantMap{{"name", key}, {"unit", "-"}, {"key", key}}}}}}};
	};
	c["ground_truth"] = made(11, "ground_truth", "Ground truth", "gerçek kutu (Float_V)", 30, "visible");
	c["konum_kaynagi"] = made(13, "konum_kaynagi", "Konum kaynağı", "FOLLOW_TARGET", 4, "speed");
	return c;
}

static QMap<QString, IoSource> sourcesWithOptions(const char *detector, const char *mode)
{
	QMap<QString, IoSource> sources = visionSources(packet());
	QVariantMap person = sources["algilayici"].root["slot"].toMap();
	person["option"] = detector;
	sources["algilayici"].root["slot"] = person;
	auto live = [&sources](const char *slot, const QVariantMap & root, double hz) {
		IoSource s;
		s.root = root;
		s.ageMs = 20;
		s.hz = hz;
		s.source = slot;
		sources[slot] = s;
	};
	live("ground_truth", {{"option", "acik"}, {"output", QVariantMap{{"visible", 0.9}}}}, 30);
	live("konum_kaynagi", {{"option", "sim_konum_paylas"}, {"output", QVariantMap{{"speed", 1.4}}}}, 4);
	live("takip_modu", {{"option", mode}, {"input", QVariantMap{{"los_seq", 3}}}}, 50);
	return sources;
}

void TestBlockIo::theRunningOptionNamesItsOwnInput()
{
	const QVariantMap c = cardsWithOptions();
	QMap<QString, IoSource> sources = sourcesWithOptions("kusursuz_kutu", "follow_target");
	QVariantMap in = endOf(BlockIo::ends("algilayici", c, sources), "input");
	QCOMPARE(in["label"].toString(), QString("gerçek kutu (Float_V) · gz topic /kutu · 30 Hz"));
	QCOMPARE(in["text"].toString(), QString("gerçek kutu; resim kullanılmaz"));
	// its format, its live value and its lamp are the ground truth's, not the frame's
	QCOMPARE(in["formatFrom"].toString(), QString("ground_truth"));
	QCOMPARE(field(in, "visible"), QString("0,9"));
	QCOMPARE(in["fresh"].toInt(), int(BlockIo::Coming));
	QMap<QString, IoSource> noTruth = sources;
	noTruth.remove("ground_truth");
	QCOMPARE(endOf(BlockIo::ends("algilayici", c, noTruth), "input")["fresh"].toInt(), int(BlockIo::Missing));
	// both sources stay in "Kimden": the card says when each holds
	QCOMPARE(slotsOf(in["peers"].toList()), QStringList({"kare_kaynagi", "ground_truth"}));
	in = endOf(BlockIo::ends("takip_modu", c, sources), "input");
	QCOMPARE(in["label"].toString(), QString("FOLLOW_TARGET · UDP 14030 · 4 Hz"));
	QCOMPARE(in["labelReal"].toString(), QString()); // AF_LOS's TELEM2 is not its carrier
	QCOMPARE(field(in, "speed"), QString("1,4"));
	QCOMPARE(field(in, "los_seq"), QString("?"));
	// the arrows still carry the previous block's data; their label adds that the running option takes other data
	QVariantList arrows = BlockIo::arrowStates(c, sources);
	QCOMPARE(arrows[0].toMap()["label"].toString(), QString("kamera karesi · aynı programda\nkullanılmıyor: İnsanı bul şu an bunu alıyor: gerçek kutu (Float_V) · gz topic /kutu"));
	QCOMPARE(arrows[5].toMap()["label"].toString(), QString("hedef yönü (AF_LOS) · UDP 14540\nkullanılmıyor: Takip modu şu an bunu alıyor: FOLLOW_TARGET · UDP 14030"));
	QVERIFY(arrows[5].toMap()["labelReal"].toString().startsWith("hedef yönü (AF_LOS) · TELEM2\nkullanılmıyor: "));
	QCOMPARE(arrows[0].toMap()["fresh"].toInt(), int(BlockIo::Coming));

	// an option that writes no input, and no option told: the card's own, as before
	for (const char *detector : {"opencv_onnx", ""}) {
		sources = sourcesWithOptions(detector, "auto_follow");
		in = endOf(BlockIo::ends("algilayici", c, sources), "input");
		QCOMPARE(in["label"].toString(), QString("kamera karesi · aynı programda · 30 Hz"));
		QCOMPARE(in["formatFrom"].toString(), QString("kare_kaynagi"));
		QCOMPARE(endOf(BlockIo::ends("takip_modu", c, sources), "input")["label"].toString(), QString("hedef yönü (AF_LOS) · UDP 14540 · 30 Hz"));
		arrows = BlockIo::arrowStates(c, sources);
		QCOMPARE(arrows[0].toMap()["label"].toString(), QString("kamera karesi · aynı programda"));
		QCOMPARE(arrows[5].toMap()["label"].toString(), QString("hedef yönü (AF_LOS) · UDP 14540"));
	}
}

void TestBlockIo::aPlaybackReadsTheGroundTruthFromTheRecord()
{
	// a played trial: the boxes come from its gercek_degerler.csv, no topic; no live value to wait for, so no lamp
	const QVariantMap c = cardsWithOptions();
	QMap<QString, IoSource> sources = sourcesWithOptions("kusursuz_kutu", "auto_follow");
	IoSource record;
	record.recorded = true;
	sources["ground_truth"] = record;
	const QVariantMap in = endOf(BlockIo::ends("algilayici", c, sources), "input");
	QCOMPARE(in["label"].toString(), QString("gerçek kutu (Float_V) · gercek_degerler.csv · 30 Hz"));
	QCOMPARE(in["fresh"].toInt(), int(BlockIo::NoLamp));
	QCOMPARE(in["liveText"].toString(), QString("kayıttan okunur: canlı değer yok"));
	QVERIFY(BlockIo::arrowStates(c, sources)[0].toMap()["label"].toString().endsWith("gerçek kutu (Float_V) · gercek_degerler.csv"));
}

void TestBlockIo::theValuesOfAChainThatStoppedAreNotShown()
{
	// the live sim of 13.12: the chain stopped, its last status stayed in VisionStatusSource and the cards of
	// Vision's blocks kept its values with "biçim uygun". When the chain is no longer live (1.5 s without a status, as
	// vision.live) they say "mesaj gelmiyor", as the cards of the bridge and of the sim do; no old value, no 0
	VisionStatusSource vision(0); // port 0: any free port, nothing is sent to it here
	BlockIo io(nullptr, &vision, nullptr, nullptr);
	const double t0 = 1000000;
	vision.take({QJsonDocument::fromVariant(packet()).toJson(QJsonDocument::Compact)}, t0);
	const QVariantMap c = cards();
	const QVariantMap coming = endOf(BlockIo::ends("pikselden_yon", c, io.liveSources(t0 + 500)), "output");
	QCOMPARE(coming["summary"].toString(), QString("x 0,998 · y 0 · z 0,063"));
	QVERIFY(!io.liveSources(t0 + 1400).value("pikselden_yon").root.isEmpty()); // a paused chain sends its status every second
	const QMap<QString, IoSource> later = io.liveSources(t0 + 1600);
	QVERIFY(later.value("pikselden_yon").root.isEmpty()); // no message: only where it would come from (its port)
	const QVariantMap gone = endOf(BlockIo::ends("pikselden_yon", c, later), "output");
	QVERIFY2(gone["liveText"].toString().startsWith("mesaj gelmiyor: "), qPrintable(gone["liveText"].toString()));
	QCOMPARE(gone["summary"].toString(), gone["liveText"].toString());
	QCOMPARE(gone["fit"].toInt(), -1);
	QCOMPARE(gone["fresh"].toInt(), int(BlockIo::Missing));
	QCOMPARE(BlockIo::arrowStates(c, later)[3].toMap()["fresh"].toInt(), int(BlockIo::Missing));
	// it comes again: its values again
	vision.take({QJsonDocument::fromVariant(packet()).toJson(QJsonDocument::Compact)}, t0 + 5000);
	QVERIFY(!io.liveSources(t0 + 5100).value("pikselden_yon").root.isEmpty());
}

// 14.12 (the live sim of 13.12, its chain sent to UDP 27643): "mesaj gelmiyor: Vision zincirinin durum mesajı (UDP 5610)"
// wrote a port of its own, not the one the interface listens on (--durum-port)
void TestBlockIo::theCardWritesThePortItListensOn()
{
	VisionStatusSource vision(26029); // a port no scenario uses (block card scenarios: offsets 415–418)
	BlockIo io(nullptr, &vision, nullptr, nullptr);
	const QVariantMap c = cards();
	const QString none = QStringLiteral("mesaj gelmiyor: Vision zincirinin durum mesajı (UDP 26029)");
	const double t0 = 1000000;
	// none came yet
	QCOMPARE(endOf(BlockIo::ends("pikselden_yon", c, io.liveSources(t0)), "output")["liveText"].toString(), none);
	QCOMPARE(endOf(BlockIo::ends("algilayici", c, io.liveSources(t0)), "input")["liveText"].toString(), none);
	// it came, then the chain stopped
	vision.take({QJsonDocument::fromVariant(packet()).toJson(QJsonDocument::Compact)}, t0);
	QVERIFY(endOf(BlockIo::ends("pikselden_yon", c, io.liveSources(t0 + 500)), "output")["liveText"].toString().isEmpty());
	QCOMPARE(endOf(BlockIo::ends("pikselden_yon", c, io.liveSources(t0 + 1600)), "output")["liveText"].toString(), none);
}

// 14.12 (the live sim of 13.12): a tip's "ölçülen" was the rate of the slot's message, not of the end. Takip modu's
// input (the AF_LOS that reach PX4) said 50/sn, the rate of the follow mode's status; Konum kaynağı's input (a new position once a
// second) said 4/sn, the rate of the messages it sends; Dron's input (the speed asked) the rate of the measured motion.
// Each end tells its own measured rate, or that its message does not carry one
void TestBlockIo::eachEndTellsItsOwnMeasuredRate()
{
	QVariantMap c = cards();
	c["konum_kaynagi"] = json(R"({"slot": "konum_kaynagi", "order": 13, "name": "Konum kaynağı",
	  "input": {"kind": "position", "text": "konum", "from": [{"slot": "dunya_insan", "via": "konum konusu"}], "carrier": "Pose_V",
	            "hz": 1, "live": "input", "fields": [{"name": "t", "unit": "sn", "key": "t"}]},
	  "output": {"kind": "position", "text": "FOLLOW_TARGET", "carrier": "MAVLink", "hz": 4, "live": "output",
	             "fields": [{"name": "position", "unit": "m", "key": "position", "len": 2}]}})");
	const auto sample = [](const char *name) {
		QFile f(QStringLiteral(AF_TEST_DATA "/kopru/") + name);
		return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).toVariant().toMap() : QVariantMap();
	};
	Px4Bridge bridge(0, "127.0.0.1:1", 500);
	SimBlocks sim(false);
	BlockIo io(nullptr, nullptr, &sim, &bridge);
	QVariantMap follow = sample("takip_modu.json"), drone = sample("dron.json");
	QVERIFY(!follow.isEmpty() && !drone.isEmpty());
	QCOMPARE(follow["hz"].toDouble(), 50.0); // The follow mode's status, every cycle
	drone["hz"] = 47.0;                      // the measured motion's rate (vehicle_local_position)
	const double t0 = 1000000;

	// two seconds of the bridge's messages, ten a second; three AF_LOS reached PX4 between two of them (30/s)
	for (int i = 0; i <= 20; i++) {
		QVariantMap input = follow["input"].toMap();
		input["los_seq"] = 3381 + 3 * i;
		follow["input"] = input;
		QVERIFY(bridge.take(QJsonDocument::fromVariant(follow).toJson(QJsonDocument::Compact), t0 + 100 * i));
		QVERIFY(bridge.take(QJsonDocument::fromVariant(drone).toJson(QJsonDocument::Compact), t0 + 100 * i));
	}

	QFile run(QStringLiteral(AF_TEST_DATA "/sim/kosu.jsonl"));
	QVERIFY(run.open(QIODevice::ReadOnly));

	for (const QByteArray &line : run.readAll().split('\n')) {
		if (line.contains("\"konum_kaynagi\"")) { QVERIFY(sim.take(line, t0 + 1900)); }
	}

	const QMap<QString, IoSource> sources = io.liveSources(t0 + 2050);
	const QVariantMap followIn = endOf(BlockIo::ends("takip_modu", c, sources), "input"),
			  followOut = endOf(BlockIo::ends("takip_modu", c, sources), "output");
	QVERIFY2(followIn["freshTip"].toString().contains("ölçülen 30/sn"), qPrintable(followIn["freshTip"].toString()));
	QVERIFY2(!followIn["freshTip"].toString().contains("50/sn"), qPrintable(followIn["freshTip"].toString()));
	QCOMPARE(followIn["measuredHz"].toDouble(), 30.0);
	QCOMPARE(followIn["fresh"].toInt(), int(BlockIo::Coming));
	QVERIFY2(followOut["freshTip"].toString().contains("ölçülen 50/sn (ULog akışının örneklemesi)"), qPrintable(followOut["freshTip"].toString()));
	// arrow 5 (PX4'e gönder → Takip modu) reads Takip modu's input: the same rate
	const QString arrowTip = BlockIo::arrowStates(c, sources)[5].toMap()["freshTip"].toString();
	QVERIFY2(arrowTip.contains("ölçülen 30/sn") && !arrowTip.contains("50/sn"), qPrintable(arrowTip));

	const QVariantMap droneIn = endOf(BlockIo::ends("dron", c, sources), "input"),
			  droneOut = endOf(BlockIo::ends("dron", c, sources), "output");
	QVERIFY2(droneIn["freshTip"].toString().contains("ölçülen —") && !droneIn["freshTip"].toString().contains("47"),
		 qPrintable(droneIn["freshTip"].toString()));
	QVERIFY2(droneOut["freshTip"].toString().contains("ölçülen 47/sn"), qPrintable(droneOut["freshTip"].toString()));

	const QVariantMap placeIn = endOf(BlockIo::ends("konum_kaynagi", c, sources), "input"),
			  placeOut = endOf(BlockIo::ends("konum_kaynagi", c, sources), "output");
	QVERIFY2(placeIn["freshTip"].toString().contains("ölçülen —") && !placeIn["freshTip"].toString().contains("ölçülen 4"),
		 qPrintable(placeIn["freshTip"].toString()));
	QCOMPARE(placeIn["fresh"].toInt(), int(BlockIo::Coming)); // its message comes: the lamp by its age
	QVERIFY2(placeOut["freshTip"].toString().contains("ölçülen 4,0/sn"), qPrintable(placeOut["freshTip"].toString()));
}

// the review of 14.12 (K2): the bridge sends hz null when the follow mode's status is not in PX4's ULog stream (a PX4
// without that mode); the tip said "ölçülen — (ULog akışının örneklemesi)", which is not why. It says why the rate is not known
void TestBlockIo::aRateTheBridgeDoesNotTellSaysWhy()
{
	const QVariantMap c = cards();
	IoSource bridge;
	bridge.root = json(R"({"input": null, "output": {"auto_follow": {"guidance": {"vel_cmd": [1.0, 0.0]}}}})");
	bridge.ageMs = 50;
	bridge.hz = -1;
	bridge.reportMs = 100;
	bridge.rateComparable = false;
	const QString tip = endOf(BlockIo::ends("takip_modu", c, {{"takip_modu", bridge}}), "output")["freshTip"].toString();
	QVERIFY2(tip.contains("ölçülen — (köprü hız bildirmiyor") && !tip.contains("örneklemesi"), qPrintable(tip));
	// a Vision slot that tells no rate: nothing about it, as before
	QMap<QString, IoSource> vision = visionSources(packet());
	vision["pikselden_yon"].hz = -1;
	QVERIFY(!endOf(BlockIo::ends("pikselden_yon", c, vision), "output")["freshTip"].toString().contains("ölçülen"));
}

// after the review of 14.12: the sim paused, the chain gets no frame but goes on sending its status every second; its
// slots' rates (the last 2 s) become null, and a null rate read as "not told" left every Vision card "geliyor". A chain
// that tells its frame rate (kare_kaynagi has "hz") and tells null gets no frame: its six slots' values are the last
// frame's, the lamp says "yok", the card keeps the values. A chain that tells no rate, a playback (paused on purpose)
// and a slot of its own with a null rate while frames come (no target: pikselden_yon) are as before
void TestBlockIo::aChainThatGetsNoFrameIsNotShownLive()
{
	const QVariantMap c = cards();
	const double t0 = 1000000;
	const auto withRates = [](const QVariant &frameHz, const QVariant &otherHz, bool told = true) {
		QVariantMap p = packet();
		QVariantList slotList = p.value("yuvalar").toList();

		for (QVariant &v : slotList) {
			QVariantMap slot = v.toMap();

			if (!told) {
				slot.remove("hz");
			} else {
				slot["hz"] = slot.value("slot").toString() == "kare_kaynagi" ? frameHz : otherHz;
			}

			v = slot;
		}

		p["yuvalar"] = slotList;
		return p;
	};
	const auto endsWith = [&c, t0](const QVariantMap &p, const QString &slot) {
		VisionStatusSource vision(0);
		BlockIo io(nullptr, &vision, nullptr, nullptr);
		vision.take({QJsonDocument::fromVariant(p).toJson(QJsonDocument::Compact)}, t0);
		const QMap<QString, IoSource> sources = io.liveSources(t0 + 300);
		return std::make_pair(endOf(BlockIo::ends(slot, c, sources), "output"), BlockIo::arrowStates(c, sources));
	};
	const QVariant null = QVariant::fromValue(nullptr);

	// no frame in the last 2 s
	auto [out, arrows] = endsWith(withRates(null, null), "pikselden_yon");
	QCOMPARE(out["fresh"].toInt(), int(BlockIo::Missing));
	QVERIFY2(out["freshTip"].toString().contains("kare gelmiyor"), qPrintable(out["freshTip"].toString()));
	QVERIFY(!out["stalled"].toString().isEmpty());
	QCOMPARE(out["summary"].toString(), QString("x 0,998 · y 0 · z 0,063")); // the last values stay
	QCOMPARE(arrows[0].toMap()["fresh"].toInt(), int(BlockIo::Missing));
	QCOMPARE(arrows[3].toMap()["fresh"].toInt(), int(BlockIo::Missing));

	// frames come; pikselden_yon gave nothing in the last 2 s (no target): not a chain without frames
	std::tie(out, arrows) = endsWith(withRates(30.0, null), "pikselden_yon");
	QCOMPARE(out["fresh"].toInt(), int(BlockIo::Coming));
	QVERIFY(out["stalled"].toString().isEmpty());

	// a chain that tells no rate: as before
	std::tie(out, arrows) = endsWith(withRates(null, null, false), "pikselden_yon");
	QCOMPARE(out["fresh"].toInt(), int(BlockIo::Coming));
	QVERIFY(out["stalled"].toString().isEmpty());

	// a playback paused on purpose: not "gelmiyor"
	QVariantMap played = withRates(null, null);
	played["oynatma"] = QVariantMap{{"kare", 10}, {"durdu", true}};
	std::tie(out, arrows) = endsWith(played, "pikselden_yon");
	QCOMPARE(out["fresh"].toInt(), int(BlockIo::Coming));
	QVERIFY(out["stalled"].toString().isEmpty());
}

void TestBlockIo::kindsThatDifferAreReported()
{
	QVariantMap c = cards();
	QCOMPARE(BlockIo::edgeProblems(c), QStringList());
	QVariantMap chooser = c["hedef_secici"].toMap();
	QVariantMap in = chooser["input"].toMap();
	in["kind"] = "pixel";
	chooser["input"] = in;
	c["hedef_secici"] = chooser;
	const QStringList problems = BlockIo::edgeProblems(c);
	QCOMPARE(problems.size(), 1);
	QCOMPARE(problems[0], QString("İnsanı bul → Hedefi seç: tür uyuşmuyor (boxes çıkıyor, pixel bekleniyor) ve dönüşümü (via) yazılı değil; Autopilot ile Vision'ın sürümleri farklı olabilir"));
	QCOMPARE(endOf(BlockIo::ends("hedef_secici", c, {}), "input")["note"].toString(), problems[0]);
}

void TestBlockIo::theSampleCataloguesHaveNoBrokenArrow()
{
	BlockCatalog catalog;
	QSignalSpy loaded(&catalog, &BlockCatalog::loaded);
	catalog.load({QStringLiteral(AF_TEST_DATA "/catalog/vision"), QStringLiteral(AF_TEST_DATA "/catalog/autopilot")});
	QVERIFY(loaded.wait(10000));
	const QVariantMap c = catalog.cards();
	QVERIFY(c.contains("takip_modu") && c.contains("algilayici"));
	QCOMPARE(BlockIo::edgeProblems(c), QStringList());
	// both repositories' cards: the world takes the drone and the route, gives the ground truth, the record, the position
	QCOMPARE(slotsOf(BlockIo::peersOf("dunya_insan", "output", c)), QStringList({"ground_truth", "kayit", "konum_kaynagi"}));
	QCOMPARE(slotsOf(BlockIo::peersOf("dunya_insan", "input", c)), QStringList({"dron", "rota"}));
	const QVariantMap world = endOf(BlockIo::ends("dunya_insan", c, {}), "output");
	QVERIFY(world["liveText"].toString().startsWith("canlı değer yok: "));
	const QVariantMap follow = endOf(BlockIo::ends("takip_modu", c, {}), "output");
	QCOMPARE(follow["expectedHz"].toDouble(), 50.0);
	QVERIFY(follow["fields"].toList().size() >= 3);
}

QTEST_GUILESS_MAIN(TestBlockIo)
#include "test_block_io.moc"
