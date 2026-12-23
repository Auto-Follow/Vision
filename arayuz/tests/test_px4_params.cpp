// kurtk (05.12), kartaf (06.12): Kurt's AF_ settings (Px4Params: px4-param show / set / reset, PX4's limits from parameters.json, the
// read-back) and "Kodu aç" (ModuleCode: his module's files, read only), with the stand-in px4-param of the scenarios
// (samples/bin/sahte_px4_param) in a folder made per test.
#include "module_code.h"
#include "px4_params.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class TestPx4Params : public QObject
{
	Q_OBJECT

private:
	// an Autopilot folder with the stand-in client, the AF_ part of parameters.json and the stand-in PX4's state
	static QString makeAutopilot(const QTemporaryDir &dir, bool client = true)
	{
		const QString build = dir.path() + "/build/px4_sitl_default";
		QDir().mkpath(build + "/bin");
		QDir().mkpath(build + "/rootfs");

		if (client) {
			QFile::copy(QStringLiteral(AF_TEST_DATA) + "/bin/sahte_px4_param", build + "/bin/px4-param");
			QFile(build + "/bin/px4-param").setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
		}

		QFile::copy(QStringLiteral(AF_TEST_DATA) + "/px4_param/parameters.json", build + "/parameters.json");
		write(build + "/rootfs/varsayilanlar.json", "{\"AF_TGT_HGT\": 0.86, \"AF_TRK_ANG\": 35.0}");
		write(build + "/rootfs/kayitli.json", "{\"AF_VEL_MAX\": 5.0}");
		return dir.path();
	}
	static void write(const QString &path, const QByteArray &bytes)
	{
		QFile f(path);
		QVERIFY(f.open(QIODevice::WriteOnly));
		f.write(bytes);
	}
	static QStringList calls(const QString &autopilot)
	{
		QFile f(autopilot + "/build/px4_sitl_default/bin/calls.log");
		return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).split('\n', Qt::SkipEmptyParts) : QStringList();
	}
	static bool settled(Px4Params &params, int ms = 5000)
	{
		return QTest::qWaitFor([&params] { return !params.busy(); }, ms);
	}

private slots:
	void showOutputOfPx4()
	{
		// PX4 v1.17.0's do_show_print, a colour code and an error line among them
		const QString out = "Symbols: x = used, + = saved, * = unsaved\n"
				    "x + AF_K_DIST [7,123] : 1.0000\n"
				    "x   AF_LOW_BAT [10,130] : 2\n"
				    "  * AF_ALPHA [-1,99] : 0.5000\n"
				    "\x1b[0mx   AF_TRK_ANG [12,140] : 35.0000\x1b[0m\n"
				    "ERROR [param] Parameter AF_X not found.\n"
				    "\n 20/1939 parameters used.\n";
		const QVariantMap v = Px4Params::parseShow(out);
		QCOMPARE(v.size(), 4);
		QCOMPARE(v.value("AF_K_DIST").toDouble(), 1.0);
		QCOMPARE(v.value("AF_LOW_BAT").toDouble(), 2.0);
		QCOMPARE(v.value("AF_ALPHA").toDouble(), 0.5);
		QCOMPARE(v.value("AF_TRK_ANG").toDouble(), 35.0);
	}

	void limitsFromParametersJson()
	{
		QFile f(QStringLiteral(AF_TEST_DATA) + "/px4_param/parameters.json");
		QVERIFY(f.open(QIODevice::ReadOnly));
		const auto meta = Px4Params::parseMeta(f.readAll(), "AF_");
		QVERIFY(meta.contains("AF_K_DIST"));
		QVERIFY(!meta.contains("MPC_XY_VEL_MAX")); // only the prefix
		const auto dist = meta.value("AF_K_DIST"), bat = meta.value("AF_LOW_BAT");
		QCOMPARE(dist.min, 0.0);
		QCOMPARE(dist.max, 2.0);
		QCOMPARE(dist.decimals, 2);
		QCOMPARE(bat.choices.size(), 3);

		QVariantMap c = Px4Params::checkValue(dist, "0,8");
		QVERIFY(c.value("ok").toBool());
		QCOMPARE(c.value("text").toString(), QString("0.8"));
		QCOMPARE(Px4Params::checkValue(dist, " 1 ").value("text").toString(), QString("1.0"));
		QCOMPARE(Px4Params::checkValue(dist, "2,0001").value("why").toString(),
			 QString("sınır dışı: 0 ile 2 arasında olmalı (gönderilmedi)"));
		QCOMPARE(Px4Params::checkValue(dist, "-0,1").value("why").toString(),
			 QString("sınır dışı: 0 ile 2 arasında olmalı (gönderilmedi)"));
		QVERIFY(Px4Params::checkValue(dist, "2").value("ok").toBool()); // the limit itself is inside
		QCOMPARE(Px4Params::checkValue(dist, "abc").value("why").toString(), QString("sayı değil (gönderilmedi)"));
		QCOMPARE(Px4Params::checkValue(dist, "").value("why").toString(), QString("değer yazılmadı (gönderilmedi)"));
		QCOMPARE(Px4Params::checkValue(dist, "nan").value("why").toString(), QString("sayı değil (gönderilmedi)"));
		QCOMPARE(Px4Params::checkValue(bat, "1,5").value("why").toString(), QString("tam sayı olmalı (gönderilmedi)"));
		QCOMPARE(Px4Params::checkValue(bat, "3").value("why").toString(), QString("listede yok (gönderilmedi)"));
		QCOMPARE(Px4Params::checkValue(bat, "2").value("text").toString(), QString("2"));
		Px4Params::Meta minOnly;
		minOnly.type = "Float";
		minOnly.min = 1;
		QCOMPARE(Px4Params::checkValue(minOnly, "0,5").value("why").toString(), QString("sınır dışı: en az 1 olmalı (gönderilmedi)"));
		QCOMPARE(Px4Params::checkValue(minOnly, "1e6").value("text").toString(), QString("1000000.0"));
	}

	void numbersAsTheCardWritesThem()
	{
		QCOMPARE(Px4Params::numberText(0.5, 2), QString("0,50"));
		QCOMPARE(Px4Params::numberText(0.5, -1), QString("0,5"));
		QCOMPARE(Px4Params::numberText(1, -1, 1), QString("1,0"));
		QCOMPARE(Px4Params::numberText(40, -1, 0), QString("40"));
		QCOMPARE(Px4Params::numberText(13.13, -1, 0), QString("13,13"));
		QCOMPARE(Px4Params::numberText(-0.00001, -1), QString("0"));
		QCOMPARE(Px4Params::unitText("1/s"), QString("1/sn"));
		QCOMPARE(Px4Params::unitText("deg"), QString("°"));
		QCOMPARE(Px4Params::unitText("m/s^2"), QString("m/s²"));
	}

	void writeIsReadBack()
	{
		QTemporaryDir dir;
		const QString autopilot = makeAutopilot(dir);
		Px4Params params(5000);
		QSignalSpy reports(&params, &Px4Params::report);
		params.setPrefix("AF_"); // the catalogue's param_prefix of Kurt's option
		params.setTarget(autopilot, 3);
		QVERIFY(params.available());
		QVERIFY(params.metaReady());
		QCOMPARE(params.valueText("AF_K_DIST", 0.5), QString("0,50 1/sn"));
		QCOMPARE(params.valueText("AF_TRK_ANG", 35), QString("35,0°"));
		QCOMPARE(params.valueText("AF_LOW_BAT", 2), QString("2 · Land"));
		QCOMPARE(params.valueText("AF_K_DIST", QVariant()), QString("—"));
		QCOMPARE(params.meta("AF_K_DIST").value("range").toString(), QString("0–2 1/sn"));
		QCOMPARE(params.meta("AF_TRK_ANG").value("range").toString(), QString("5–85°"));

		params.refresh();
		params.refresh(); // one reading waits already: not a second one
		QVERIFY(settled(params));
		QVERIFY(params.isRead());
		QCOMPARE(params.sent(), 2); // show, show -c
		QCOMPARE(params.values().value("AF_TRK_ANG").toDouble(), 35.0); // the airframe's default
		QCOMPARE(params.changedNames(), QStringList{"AF_VEL_MAX"});

		QCOMPARE(params.write("AF_K_DIST", "1,0"), 1);
		QCOMPARE(params.states().value("AF_K_DIST").toMap().value("state").toString(), QString("writing"));
		QVERIFY(settled(params));
		QCOMPARE(params.values().value("AF_K_DIST").toDouble(), 1.0);
		QCOMPARE(params.states().value("AF_K_DIST").toMap().value("text").toString(), QString("yazıldı ✓"));
		QCOMPARE(params.changedNames(), (QStringList{"AF_K_DIST", "AF_VEL_MAX"}));
		QVERIFY(calls(autopilot).contains("--instance 3 set AF_K_DIST 1.0 fail"));
		QStringList said;

		for (const auto &r : reports) { said << r.at(0).toString(); }

		QVERIFY2(said.contains("İstek: param set AF_K_DIST 1.0 (px4-param --instance 3 set AF_K_DIST 1.0 fail)"), qPrintable(said.join(" | ")));
		QVERIFY2(said.contains("AF_K_DIST 0,5 → 1,0 (PX4'e yazıldı)"), qPrintable(said.join(" | ")));

		// back to the default
		reports.clear();
		QCOMPARE(params.reset("AF_VEL_MAX"), 1);
		QVERIFY(settled(params));
		QCOMPARE(params.values().value("AF_VEL_MAX").toDouble(), 2.0);
		QCOMPARE(params.changedNames(), QStringList{"AF_K_DIST"});
		QCOMPARE(params.states().value("AF_VEL_MAX").toMap().value("text").toString(), QString("varsayılana döndü ✓"));
		QVERIFY(calls(autopilot).contains("--instance 3 reset AF_VEL_MAX"));
		QCOMPARE(reports.last().at(0).toString(), QString("AF_VEL_MAX 5,0 → 2,0 (varsayılana döndü)"));
		QCOMPARE(params.writes(), 2);
	}

	void refusedWithoutSending()
	{
		QTemporaryDir dir;
		const QString autopilot = makeAutopilot(dir);
		Px4Params params(5000);
		params.setPrefix("AF_");
		params.setTarget(autopilot, 0);
		QCOMPARE(params.write("AF_K_DIST", "5"), 0);
		QCOMPARE(params.states().value("AF_K_DIST").toMap().value("state").toString(), QString("refused"));
		QCOMPARE(params.write("MPC_XY_VEL_MAX", "3"), 0); // in parameters.json, but not Kurt's
		QCOMPARE(params.states().value("MPC_XY_VEL_MAX").toMap().value("text").toString(),
			 QString("yalnız takip modunun AF_ ayarları yazılır (gönderilmedi)"));
		QCOMPARE(params.write("AF_K_DIST; reboot", "1"), 0);
		QCOMPARE(params.reset("COM_ARM_WO_GPS"), 0);
		QCOMPARE(params.write("AF_NOT_THERE", "1"), 0); // not in parameters.json: its limits are not known
		QCOMPARE(params.sent(), 0);
		QCOMPARE(params.writes(), 0);
		QVERIFY(calls(autopilot).isEmpty());
	}

	void valueNotTakenIsSaid()
	{
		QTemporaryDir dir;
		const QString autopilot = makeAutopilot(dir);
		Px4Params params(5000);
		QSignalSpy reports(&params, &Px4Params::report);
		params.setPrefix("AF_");
		params.setTarget(autopilot, 0);
		params.refresh();
		QVERIFY(settled(params));
		QCOMPARE(params.write("AF_MAX_RNG", "13,13"), 1); // the stand-in takes 13.13 without keeping it
		QVERIFY(settled(params));
		QCOMPARE(params.states().value("AF_MAX_RNG").toMap().value("text").toString(),
			 QString("yazılamadı: PX4'teki değer 40 (istenen 13,13)"));
		QCOMPARE(reports.last().at(1).toInt(), 3);
	}

	void px4ThatDoesNotAnswer()
	{
		QTemporaryDir dir;
		const QString autopilot = makeAutopilot(dir);
		write(autopilot + "/build/px4_sitl_default/rootfs/yavas", "3");
		Px4Params params(400);
		params.setPrefix("AF_");
		params.setTarget(autopilot, 0);
		params.refresh();
		QVERIFY(settled(params, 3000));
		QVERIFY(!params.isRead());
		QVERIFY2(params.problem().contains("cevap vermedi"), qPrintable(params.problem()));
	}

	void noClientNoMeta()
	{
		QTemporaryDir dir;
		const QString autopilot = makeAutopilot(dir, false);
		Px4Params params(5000);
		params.setPrefix("AF_");
		params.setTarget(autopilot, 0);
		QVERIFY(!params.available());
		QVERIFY(params.metaReady());
		params.refresh();
		QCOMPARE(params.sent(), 0);
		QCOMPARE(params.write("AF_K_DIST", "1"), 0);
		QVERIFY(params.states().value("AF_K_DIST").toMap().value("text").toString().startsWith("px4-param bulunamadı"));
		params.setTarget(dir.path() + "/yok", 0);
		QVERIFY(!params.available());
		QVERIFY(!params.metaReady());
		QVERIFY(params.states().isEmpty()); // another target: what was said of the old one is forgotten
	}

	// durum_diger (06.12, kart_af_0612 KÜÇÜK 2): a build whose parameters.json has none of the prefix's names (without
	// Kurt's module) is told apart from one without parameters.json
	void buildWithoutThePrefix()
	{
		QTemporaryDir dir;
		const QString autopilot = makeAutopilot(dir);
		write(autopilot + "/build/px4_sitl_default/parameters.json",
		      "{\"parameters\": [{\"name\": \"MPC_XY_VEL_MAX\", \"type\": \"Float\", \"default\": 12.0}]}");
		Px4Params params(5000);
		params.setPrefix("AF_");
		params.setTarget(autopilot, 0);
		QVERIFY(params.metaFile());
		QVERIFY(!params.metaReady());
		QVERIFY(params.known().isEmpty());
		params.setTarget(dir.path() + "/yok", 0);
		QVERIFY(!params.metaFile());
		QVERIFY(!params.metaReady());
		write(autopilot + "/build/px4_sitl_default/parameters.json", "not json");
		params.setTarget(autopilot, 0);
		QVERIFY(!params.metaFile());        // unreadable: as if there were none
		QTemporaryDir whole;
		params.setTarget(makeAutopilot(whole), 0);
		QVERIFY(params.metaFile());
		QVERIFY(params.metaReady());
	}

	// kartaf (06.12): the rows of the card come from the catalogue's param_prefix, not from a list in the code
	void rowsOfThePrefix()
	{
		Px4Params::Meta enable, added;
		enable.shortDesc = "Start AUTO FOLLOW on boot";
		added.shortDesc = "New gain Kurt added";
		const QHash<QString, Px4Params::Meta> meta{{"AF_ENABLE", enable}, {"AF_YENI", added}};
		const QStringList named{"AF_TRK_ANG", "AF_K_DIST", "AF_GND_OFS"};
		const QVariantMap lines{{"AF_TRK_ANG", "kameranın eğimi"}, {"AF_K_DIST", "uzaklık kazancı"}, {"AF_GND_OFS", "yer"}};
		const auto names = [](const QVariantList &rows) {
			QStringList out;

			for (const QVariant &r : rows) { out << r.toMap().value("name").toString(); }

			return out.join(',');
		};
		// PX4 (or the build) has a new one and AF_ENABLE, not AF_GND_OFS; another prefix's and another option's say nothing
		const QStringList known{"AF_YENI", "AF_K_DIST", "AF_ENABLE", "AF_TRK_ANG", "AFX_OTHER", "FLW_TGT_DST", "AF_K_DIST"};
		const QVariantList rows = Px4Params::rowsOf(named, lines, "AF_", known, meta);
		QCOMPARE(names(rows), QString("AF_TRK_ANG,AF_K_DIST,AF_GND_OFS,AF_ENABLE,AF_YENI"));
		QCOMPARE(rows[0].toMap().value("what").toString(), QString("kameranın eğimi")); // the catalogue's Turkish line
		QVERIFY(!rows[0].toMap().value("extra").toBool());
		QVERIFY(rows[2].toMap().value("missing").toBool());                       // in neither: marked
		QVERIFY(!rows[1].toMap().value("missing").toBool());
		QCOMPARE(rows[3].toMap().value("what").toString(), QString("Start AUTO FOLLOW on boot")); // his own text
		QVERIFY(rows[3].toMap().value("extra").toBool());
		QCOMPARE(rows[4].toMap().value("what").toString(), QString("New gain Kurt added"));
		// nothing known yet (no PX4, no build): the catalogue's names, none marked
		const QVariantList none = Px4Params::rowsOf(named, lines, "AF_", {}, meta);
		QCOMPARE(names(none), QString("AF_TRK_ANG,AF_K_DIST,AF_GND_OFS"));
		QVERIFY(!none[2].toMap().value("missing").toBool());
		// only names of another option known (Follow Target flies, the bridge's values are its): nothing marked
		QVERIFY(!Px4Params::rowsOf(named, lines, "AF_", {"FLW_TGT_DST"}, meta)[2].toMap().value("missing").toBool());
		// no prefix (Follow Target's card): only its names
		QCOMPARE(names(Px4Params::rowsOf({"FLW_TGT_DST"}, {{"FLW_TGT_DST", "uzaklık"}}, "", known, meta)), QString("FLW_TGT_DST"));
	}

	void cardRowsFromTheCatalogueAndTheBuild()
	{
		QTemporaryDir dir;
		const QString autopilot = makeAutopilot(dir);
		Px4Params params(5000);
		params.setTarget(autopilot, 0);
		QVERIFY(!params.metaReady());   // no prefix yet: nothing of parameters.json is Kurt's
		params.refresh();
		QCOMPARE(params.sent(), 0);     // nor read from PX4
		QCOMPARE(params.write("AF_K_DIST", "1"), 0);
		QVERIFY(params.states().value("AF_K_DIST").toMap().value("text").toString().contains("param_prefix"));
		params.setPrefix("af_");        // not PX4's form: none
		QCOMPARE(params.prefix(), QString());
		params.setPrefix("AF_");
		QVERIFY(params.metaReady());
		QVERIFY(params.known().contains("AF_ENABLE"));
		QVERIFY(!params.known().contains("MPC_XY_VEL_MAX"));
		QVERIFY(params.meta("AF_ENABLE").value("rebootRequired").toBool());
		QVERIFY(!params.meta("AF_K_DIST").value("rebootRequired").toBool());
		// a card as BlockCatalog gives it: the option's params (a sorted object), the file's order in __order__
		const QVariantMap card{
			{"options", QVariantList{QVariantMap{{"option", "auto_follow"}, {"param_prefix", "AF_"},
							   {"params", QVariantMap{{"AF_K_DIST", "uzaklık kazancı"}, {"AF_ALPHA", "süzgeç"}}}},
					     QVariantMap{{"option", "hold"}}}},
			{"__order__", QVariantMap{{"params", QVariantMap{{"auto_follow", QStringList{"AF_K_DIST", "AF_ALPHA"}}}}}}};
		// without PX4: the build's parameters.json
		const QVariantList rows = params.cardRows(card, "auto_follow", params.known());
		QCOMPARE(rows.size(), 19);
		QCOMPARE(rows[0].toMap().value("name").toString(), QString("AF_K_DIST"));
		QCOMPARE(rows[1].toMap().value("name").toString(), QString("AF_ALPHA"));
		QCOMPARE(rows[2].toMap().value("name").toString(), QString("AF_ACC_MAX")); // then by name
		QVERIFY(params.cardRows(card, "hold", params.known()).isEmpty());
		// with PX4: what it shows is known too
		params.refresh();
		QVERIFY(settled(params));
		QVERIFY(calls(autopilot).contains("--instance 0 show AF_*"));
		QCOMPARE(params.cardRows(card, "auto_follow", params.known()).size(), 19);
		// another prefix from the data: no AF_ in the code
		params.setPrefix("MPC_");
		QCOMPARE(params.known(), QStringList{"MPC_XY_VEL_MAX"});
		QVERIFY(params.values().isEmpty()); // forgotten with the old prefix
		QCOMPARE(params.write("AF_K_DIST", "1"), 0);
		QCOMPARE(params.states().value("AF_K_DIST").toMap().value("text").toString(), QString("yalnız takip modunun MPC_ ayarları yazılır (gönderilmedi)"));
	}

	void moduleFilesReadOnly()
	{
		QTemporaryDir dir;
		const QString module = dir.path() + "/src/modules/auto_follow";
		QDir().mkpath(module);
		QDir().mkpath(dir.path() + "/msg");
		write(module + "/module.yaml", "module_name: auto_follow\n");
		write(module + "/AutoFollow.cpp", "int a;\n\tint b;\nint c;");
		write(module + "/AlphaBetaFilter.hpp", "#pragma once\n");
		write(module + "/CMakeLists.txt", "px4_add_module()\n");
		write(dir.path() + "/msg/AutoFollowStatus.msg", "uint8 STATE_PASIF = 0\n");
		write(dir.path() + "/CMakeLists.txt", "not his\n");
		ModuleCode code;
		const QVariantMap list = code.filesOf(dir.path());
		QStringList names;

		for (const QVariant &f : list.value("files").toList()) { names << f.toMap().value("name").toString(); }

		QCOMPARE(names, (QStringList{"AlphaBetaFilter.hpp", "AutoFollow.cpp", "CMakeLists.txt", "module.yaml", "AutoFollowStatus.msg"}));
		QCOMPARE(list.value("warning").toString(), QString());
		const QVariantMap cpp = code.read(dir.path(), "src/modules/auto_follow/AutoFollow.cpp");
		QCOMPARE(cpp.value("text").toString(), QString("int a;\n\tint b;\nint c;"));
		QCOMPARE(cpp.value("lines").toInt(), 3);
		QCOMPARE(code.read(dir.path(), "msg/AutoFollowStatus.msg").value("lines").toInt(), 1);
		// only his files: not the folder's CMakeLists.txt, not a path out of it
		QVERIFY(code.read(dir.path(), "CMakeLists.txt").value("warning").toString().startsWith("Bu dosya takip modülünden değil"));
		QVERIFY(code.read(dir.path(), "src/modules/auto_follow/../../../CMakeLists.txt").value("text").toString().isEmpty());

		QCOMPARE(code.filesOf("").value("warning").toString(), QString("Autopilot klasörü verilmemiş (Ayarlar → Autopilot klasörü)"));
		QVERIFY(code.filesOf(dir.path() + "/yok").value("warning").toString().startsWith("Autopilot klasörü bulunamadı: "));
		QDir(module).removeRecursively();
		QVERIFY(code.filesOf(dir.path()).value("warning").toString().startsWith("Takip modülünün klasörü yok: "));
		QVERIFY(code.filesOf(dir.path()).value("files").toList().isEmpty());
	}
};

QTEST_MAIN(TestPx4Params)
#include "test_px4_params.moc"
