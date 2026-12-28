// Auto-Follow general ground interface (roadmap m20): one window for the sim and for real flight. It owns nothing:
// the sim, PX4, the Vision chain and the recorder run as their own programs; the interface reads their topics and
// messages and, in the sim only, starts a route or asks PX4 for a take-off with PX4's own client. Killing it changes
// nothing in the flight.
//
// auto-follow-arayuz                 opens the window
// auto-follow-arayuz --senaryo <f>   runs a test scenario off screen (QT_QPA_PLATFORM=offscreen): tests never open a window
#include "app_settings.h"
#include "attitude_view_3d.h"
#include "block_catalog.h"
#include "block_file.h"
#include "block_io.h"
#include "camera_image_provider.h"
#include "camera_item.h"
#include "camera_source.h"
#include "graphics_card.h"
#include "launcher.h"
#include "layout_store.h"
#include "mavlink_source.h"
#include "model_check.h"
#include "module_code.h"
#include "metrics.h"
#include "portal_file_chooser.h"
#include "presets.h"
#include "process_finder.h"
#include "pipeline.h"
#include "px4_bridge.h"
#include "px4_command.h"
#include "px4_params.h"
#include "recorded_scene.h"
#include "records.h"
#include "replay_video.h"
#include "scenario_driver.h"
#include "scene_source.h"
#include "sim_blocks.h"
#include "sim_control.h"
#include "sim_helpers.h"
#include "sim_launch.h"
#include "settings_channel.h"
#include "repo_versions.h"
#include "setup_check.h"
#include "signal_watch.h"
#include "sim_status.h"
#include "status_summary.h"
#include "single_instance.h"
#include "stop_all.h"
#include "trial_timeline.h"
#include "ui_scale.h"
#include "view_geometry.h"
#include "vision_status_source.h"

#include <QCommandLineParser>
#include <QDir>
#include <QFont>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScreen>

#include <cstdio>
#include <algorithm>
#include <cstring>

namespace
{
// The command line is read twice: once before QGuiApplication exists (off screen or not), once with QCommandLineParser.
bool hasArgument(int argc, char **argv, const char *name)
{
	for (int i = 1; i < argc; i++) {
		if (std::strcmp(argv[i], name) == 0) { return true; }
	}

	return false;
}
}

int main(int argc, char **argv)
{
	GzQueues::setDefaults(); // before any gz-transport node; the helpers, the terminal and Gazebo's window inherit it

	const bool offscreen = hasArgument(argc, argv, "--senaryo") || hasArgument(argc, argv, "--ekran-disi");

	if (offscreen) { qputenv("QT_QPA_PLATFORM", "offscreen"); } // a test never opens a window on the user's screen

	QGuiApplication::setAttribute(Qt::AA_EnableHighDpiScaling, false);
	UiScale::Choice scale = UiScale::prepare(argc, argv); // Arayüz ölçeği: Qt reads it while the application is made
	QList<QByteArray> arguments; // as given: QGuiApplication takes its own ones out of argv

	for (int i = 0; i < argc; i++) { arguments << argv[i]; }

	TimedApplication app(argc, argv);

	QSize room; // of several screens the one the window must fit, in pixels

	if (!offscreen && app.primaryScreen()) { // the screens without their panels; off screen there is none to fit
		QList<QSize> whole, available; // of every screen, in pixels

		for (const QScreen *screen : app.screens()) {
			whole << (QSizeF(screen->geometry().size()) * screen->devicePixelRatio()).toSize();
			available << (QSizeF(screen->availableGeometry().size()) * screen->devicePixelRatio()).toSize();
		}

		const QSize pixels = UiScale::roomFor(whole, available);

		if (whole.size() > 1) { room = pixels; }

		UiScale::reopenToFit(scale, pixels, arguments);

		if (scale.largest == 0 && !pixels.isEmpty() && scale.source != "ortam") { scale.largest = UiScale::largestFor(pixels); }
	}

	if (QFileInfo(QString::fromLocal8Bit(argv[0])).fileName() == "af_arayuz") { // its name until 23.12.2026
		qInfo("Not: af_arayuz komutunun yeni adı auto-follow-arayuz; eskisi bir süre daha çalışır.");
	}

	app.setApplicationName("Auto-Follow arayüzü");
	app.setOrganizationName("Auto-Follow");
	app.setDesktopFileName("auto-follow-arayuz"); // the menu entry written by derle.sh (its icon on Wayland)
	app.setWindowIcon(QIcon(":/resources/icons/app.svg"));

	QCommandLineParser parser;
	parser.setApplicationDescription("Auto-Follow genel arayüzü: simülasyon ve gerçek uçuş.");
	parser.addHelpOption();
	parser.addOptions({
		{"senaryo", "Bir sınama senaryosunu (JSON) ekran dışında çalıştır.", "dosya"},
		{"ekran-disi", "Pencereyi ekrana açmadan çiz (sınama ve resim için)."},
		{"cikti", "Senaryonun resim ve ölçüm dosyaları için klasör.", "klasör", QDir::currentPath()},
		{"duzen", "Düzen ve ayar dosyası (yoksa ~/.config/Auto-Follow/arayuz.ini).", "dosya"},
		{"kip", "Açılıştaki ortam: sim ya da gercek (verilmezse son kullanılan).", "kip"},
		{"dunya", "Gazebo dünyasının adı (ayarı ezer).", "ad"},
		{"dron", "Dronun Gazebo'daki adı (ayarı ezer).", "ad"},
		{"kamera-topic", "Kamera topic'i (verilmezse dünya ve dron adından).", "topic"},
		{"gz-yok", "Gazebo'yu dinleme (sim kapalıyken sınamak için)."},
		{"h264-port", "Kamerayı Gazebo topic'i yerine bu UDP portundaki H.264 yayınından al.", "port"},
		{"mavlink-port", "QGC'nin MAVLink yönlendirmesinin geldiği UDP portu (ayarı ezer).", "port"},
		{"durum-port", "Vision zincirinin durum paketlerinin geldiği UDP portu (ayarı ezer).", "port"},
		{"kopru-port", "PX4 köprüsünün mesajlarının geldiği UDP portu (ayarı ezer).", "port"},
		{"kopru-istek", "PX4 köprüsünün istek kanalı, <ip>:<port> (ayarı ezer).", "adres"},
		{"ayar-adresi", "Vision zincirinin ayar kanalı, <ip>:<port> (ayarı ezer; sınamada gerçek 5611'e gitmez).", "adres"},
		{"autopilot", "Autopilot klasörü (ayarı ezer).", "klasör"},
		{"px4-ornek", "Simdeki PX4'ün numarası (px4-commander --instance).", "n", "0"},
		{"rota-klasoru", "İnsanın rota dosyaları (verilmezse Autopilot klasöründen).", "klasör"},
		{"boyut", "Pencere boyu (verilmezse ekranı kaplar).", "GxY"},
		{"ornek-kare", "Kamera yokken gösterilecek örnek kare (yalnız ekran dışında; etiketli).", "dosya"},
		{"proc-kok", "Süreç bulucunun okuyacağı /proc yerine sahte bir ağaç (yalnız sınama).", "klasör", "/proc"},
		{"vision-klasoru", "Vision klasörü: blok kataloğu ve preset'ler (ayarı ezer).", "klasör"},
		{"zincir-komutu", "Zinciri preset'le başlatan komut (ayarı ezer; sınamada sahte).", "komut"},
		{"preset-klasoru", "Preset'lerin klasörü (Vision'ınki yerine; yalnız sınama).", "klasör"},
		{"katalog", "Blok kataloğunun klasörü (Vision ve Autopilot'unkiler yerine; yalnız sınama).", "klasör"},
		{"terminal", "\"Simi aç\"ın açacağı terminal programı (ayarı ezer; sınamada sahte).", "program"},
		{"gunluk-klasoru", "Başlatılan programların günlükleri (verilmezse ~/auto-follow-kayitlar/arayuz/gunluk).", "klasör"},
		{"kayit-klasoru", "Kayıtların klasörü: denemeler/, karsilastirmalar/ (ayarı ezer).", "klasör"},
		{"gazebo-kayitlari", "Gazebo'nun kendi kayıtları (disk hesabı; verilmezse ~/.gz/sim/log).", "klasör"},
		{"disk-siniri", "Kayıtların disk uyarısı [GB] (verilmezse 20).", "GB", "20"},
		{"kayit-komutu", "Denemeyi kaydeden komut (ayarı ezer; sınamada sahte).", "komut"},
		{"ozet-komutu", "Denemenin özetini yazan komut (ayarı ezer; sınamada sahte).", "komut"},
		{"karsilastir-komutu", "Denemeleri karşılaştıran komut (ayarı ezer; sınamada sahte).", "komut"},
		{"kopru-komutu", "PX4 köprüsünü başlatan komut (sim_px4_kopru yerine; sınamada sahte).", "komut"},
		{"kutu-komutu", "Ground truth'u paylaşan komut (sim_kutu_paylas yerine; sınamada sahte).", "komut"},
		{"konum-komutu", "İnsanın konumunu paylaşan komut (sim_konum_paylas yerine; sınamada sahte).", "komut"},
		{"olcek", "Arayüz ölçeği, yüzde: 80 90 100 110 125 150 175 200 (ayarı ezer; kaydedilmez).", "yüzde"},
		{"yeniden-baslatici", "Arayüz ölçeğinin Uygula'sı arayüz yerine bunu açar (yalnız sınama).", "program"},
		{"tanitim-turu", "İlk açılışın tanıtım turu ekran dışında da kendiliğinden açılsın (yalnız sınama ve resim)."},
	});
	parser.process(app);
	UiScale uiScale(scale, parser.value("yeniden-baslatici"), offscreen); // destroyed after the rest: opens it again

	QFont uiFont("Ubuntu");
	uiFont.setPixelSize(14);
	QGuiApplication::setFont(uiFont);
	QQuickStyle::setStyle("Default");

	// command line values win over the saved settings and are not saved (tests use their own ports)
	QVariantMap overrides;
	const QList<QPair<QString, QString>> optionToSetting = {{"dunya", "world"}, {"dron", "droneModel"},
		{"mavlink-port", "mavlinkPort"}, {"durum-port", "visionStatusPort"}, {"autopilot", "autopilotDir"},
		{"kopru-port", "bridgePort"}, {"kopru-istek", "bridgeRequestAddress"}, {"ayar-adresi", "visionCommandAddress"},
		{"terminal", "terminal"}, {"vision-klasoru", "visionDir"}, {"zincir-komutu", "chainCommand"},
		{"kayit-klasoru", "recordsDir"}, {"kayit-komutu", "recordCommand"}, {"ozet-komutu", "summaryCommand"},
		{"karsilastir-komutu", "compareCommand"}, {"kopru-komutu", "bridgeCommand"}, {"kutu-komutu", "truthCommand"},
		{"konum-komutu", "positionCommand"}};

	for (const auto &o : optionToSetting) {
		if (parser.isSet(o.first)) { overrides[o.second] = parser.value(o.first); }
	}

	if (scale.source == "komut") { overrides["uiScale"] = scale.selected; }

	AppSettings settings(parser.value("duzen"), overrides);
	const SingleInstance only(settings.visionStatusPort()); // after uiScale: freed before that opens the interface again

	if (only.alreadyOpen()) { return SingleInstance::tell(!offscreen); }

	LayoutStore layoutStore(parser.value("duzen"));

	const bool gz = !parser.isSet("gz-yok");
	const QString world = settings.world(), drone = settings.droneModel();
	const QString cameraTopic = parser.isSet("kamera-topic") ? parser.value("kamera-topic")
				    : QStringLiteral("/world/%1/model/%2/link/camera_link/sensor/imager/image").arg(world, drone);
	const QString autopilot = settings.autopilotDir();
	const QString routeFolder = parser.isSet("rota-klasoru") ? parser.value("rota-klasoru")
				    : autopilot + "/tez/sim/models/insan/rotalar";
	const QString sample = offscreen ? parser.value("ornek-kare") : QString();

	CameraSource camera(cameraTopic, gz ? QStringLiteral("/world/%1/clock").arg(world) : QString(), sample, gz,
			    parser.value("h264-port").toInt());
	SimStatus simStatus(world, gz);
	SceneSource scene(world, drone, "insan_izle", "insan", routeFolder, gz);
	SimBlocks simBlocks(gz); // the SİM row's live state (/auto_follow/sim_durum, m06 Adım 51)
	MavlinkSource mavlink(settings.mavlinkPort());
	VisionStatusSource vision(settings.visionStatusPort());
	Px4Bridge bridge(settings.bridgePort(), settings.bridgeRequestAddress()); // PX4's inside in the sim (m06 Adım 52)
	// in the sim, PX4's mode list the bridge asked for, used when QGC's did not come
	QObject::connect(&bridge, &Px4Bridge::changed, &mavlink, [&mavlink, &bridge] { mavlink.setBridgeModes(bridge.availableModes()); });
	PortalFileChooser portal;
	Metrics metrics;
	Px4Command px4(autopilot + "/build/px4_sitl_default/bin", parser.value("px4-ornek").toInt());
	Px4Params params;          // The follow mode's AF_ settings, sim only: px4-param show / set / reset
	ModuleCode moduleCode;      // "Kodu aç": the module's files, read only
	ProcessFinder processes(parser.value("proc-kok"), QString::fromLocal8Bit(qgetenv("GZ_PARTITION")));
	Launcher launcher(parser.value("gunluk-klasoru"));
	Launcher::pruneLogs(launcher.logDir());
	// the sim's helpers: "Simi aç" and the cards start them
	SimHelpers simHelpers(&launcher, &processes, {{"sim_px4_kopru", settings.value("bridgeCommand").toString()},
		{"sim_kutu_paylas", settings.value("truthCommand").toString()},
		{"sim_konum_paylas", settings.value("positionCommand").toString()}}, offscreen);
	StatusSummary statusSummary;
	ViewGeometry geometry;
	SimControl simControl;
	// "Simi aç" checks the set-up (kur.sh when PX4 was built again) and watches the terminal's command
	SimLaunch simLaunch(launcher.logDir(), [&processes] { return processes.px4Running(); });
	Pipeline pipeline;
	SettingsChannel channel(settings.visionCommandAddress());
	channel.setChainHeard([&vision] { return vision.heard(); });
	BlockCatalog catalog;
	BlockIo blockIo(&catalog, &vision, &simBlocks, &bridge); // what goes in and out of every block
	PresetList presets;
	ModelCheck modelCheck;
	SetupCheck setupCheck;              // Kurulum denetimi and the route check: m06's own, only run (spec 13)
	RepoVersions repoVersions;          // Kurulum: the two repositories' commits and tez-* tags
	GraphicsCard graphicsCard;          // the card that draws the sim (Durum)
	BlockFileReader blockFile;          // "Kendi .py dosyam…": the header read without running (spec 12)
	Records records(settings.recordsDir(), parser.isSet("gazebo-kayitlari") ? parser.value("gazebo-kayitlari")
			: QDir::homePath() + "/.gz/sim/log", parser.value("disk-siniri").toDouble() * 1e9, nullptr,
			settings.oldRecordsDir());
	ReplayVideo replayVideo(&camera);   // the Kamera box "kayıttan" (spec 8b)
	TrialTimeline timeline;             // the played trial's time line, the comparison's result
	RecordedScene recordedScene(&timeline); // the played trial's scene for the top view and the numbers (spec 14b)
	// the easy shutdown: Simi kapat, closing the window and the signals stop what runs in order
	// (sim only)
	StopAll stopAll(&processes, &simHelpers, &records, &simControl);
	// SIGHUP / SIGINT / SIGTERM: the first goes to the window (StopAll in the sim), a second closes the interface at once
	SignalWatch signalWatch;
	QObject::connect(&signalWatch, &SignalWatch::arrived, &app, [&signalWatch](int signal, int count) {
		if (count < 2) { return; }

		if (!SignalWatch::endsAtOnce(signal, signalWatch.sinceFirstMs())) { // the closed terminal's second SIGHUP
			StopAll::say(QStringLiteral("arayüz: %1 yine geldi: durdurma sürüyor").arg(SignalWatch::name(signal)));
			return;
		}

		StopAll::say(QStringLiteral("arayüz kapanıyor: ikinci sinyal (%1): beklemeden çıkılıyor").arg(SignalWatch::name(signal)));
		QCoreApplication::exit(128 + signal);
	});
	presets.load(parser.isSet("preset-klasoru") ? parser.values("preset-klasoru")
		     : QStringList{settings.visionDir() + "/config/tarifler", QDir::homePath() + "/auto-follow-kayitlar/tarifler",
				   QDir::homePath() + "/auto_follow_kayitlar/tarifler"});
	QObject::connect(&catalog, &BlockCatalog::loaded, &pipeline, [&] { pipeline.setCards(catalog.cards()); simBlocks.setCards(catalog.cards()); });
	catalog.load(parser.isSet("katalog") ? parser.values("katalog")
		     : QStringList{settings.visionDir() + "/config/bloklar", autopilot + "/tez/sim/bloklar"});

	// frame matching: the chain's boxes belong to the frame of sim time t_kare (open blocks, design §5.2)
	QObject::connect(&vision, &VisionStatusSource::frameChanged, &camera, [&] { camera.setMatchTime(vision.frameTime()); });
	// the sim clock only while the world publishes (CameraSource header, m06 Adım 33)
	QObject::connect(&simStatus, &SimStatus::changed, &camera, [&] { camera.setClockListening(simStatus.running()); });

	CameraItem::setup(&camera, &metrics);
	qmlRegisterType<CameraItem>("AutoFollow", 1, 0, "CameraItem");
	qmlRegisterType<AttitudeView3D>("AutoFollow", 1, 0, "AttitudeView3D"); // "Yönelim (3B)" on the Sayılar card

	const QStringList windowSize = parser.value("boyut").split('x');
	const QString startMode = parser.value("kip");
	QVariantMap appInfo;
	appInfo["windowed"] = !offscreen;
	appInfo["offscreen"] = offscreen;
	appInfo["gz"] = gz;
	appInfo["startMode"] = startMode == "gercek" ? "real" : startMode == "sim" ? "sim" : "";
	appInfo["maximized"] = !offscreen && !parser.isSet("boyut");
	appInfo["winWidth"] = parser.isSet("boyut") ? windowSize.value(0).toInt() : 1920;
	appInfo["winHeight"] = parser.isSet("boyut") ? windowSize.value(1).toInt() : 1080;

	if (appInfo["maximized"].toBool() && !room.isEmpty()) { // the size it has when it is not maximised
		appInfo["winWidth"] = std::min(1920, room.width() * 100 / scale.percent - uiScale.edge());
		appInfo["winHeight"] = std::min(1080, room.height() * 100 / scale.percent - uiScale.frameHeight());
	}

	appInfo["scenario"] = parser.isSet("senaryo");
	appInfo["layoutFile"] = layoutStore.file();
	appInfo["home"] = QDir::homePath();
	appInfo["px4Instance"] = parser.value("px4-ornek").toInt(); // the instance px4-commander uses when none runs
	// the introduction tour opens by itself at the first opening in a window; off screen only when asked (its scenarios)
	appInfo["introTour"] = parser.isSet("tanitim-turu");

	if (parser.isSet("senaryo")) { ScenarioDriver::watchQmlWarnings(); }

	QQmlApplicationEngine engine;
	QQmlContext *context = engine.rootContext();
	context->setContextProperty("camera", &camera);
	context->setContextProperty("simStatus", &simStatus);
	context->setContextProperty("scene", &scene);
	context->setContextProperty("simBlocks", &simBlocks);
	context->setContextProperty("mavlink", &mavlink);
	context->setContextProperty("vision", &vision);
	context->setContextProperty("bridge", &bridge);
	context->setContextProperty("portal", &portal);
	context->setContextProperty("layoutStore", &layoutStore);
	context->setContextProperty("settings", &settings);
	context->setContextProperty("uiScale", &uiScale);
	context->setContextProperty("metrics", &metrics);
	context->setContextProperty("px4", &px4);
	context->setContextProperty("params", &params);
	context->setContextProperty("moduleCode", &moduleCode);
	context->setContextProperty("processes", &processes);
	context->setContextProperty("launcher", &launcher);
	context->setContextProperty("simHelpers", &simHelpers);
	context->setContextProperty("statusSummary", &statusSummary);
	context->setContextProperty("geometry", &geometry);
	context->setContextProperty("simControl", &simControl);
	context->setContextProperty("simLaunch", &simLaunch);
	context->setContextProperty("pipeline", &pipeline);
	context->setContextProperty("channel", &channel);
	context->setContextProperty("catalog", &catalog);
	context->setContextProperty("blockIo", &blockIo);
	context->setContextProperty("presets", &presets);
	context->setContextProperty("modelCheck", &modelCheck);
	context->setContextProperty("blockFile", &blockFile);
	context->setContextProperty("setupCheck", &setupCheck);
	context->setContextProperty("repoVersions", &repoVersions);
	context->setContextProperty("graphicsCard", &graphicsCard);
	context->setContextProperty("records", &records);
	context->setContextProperty("replayVideo", &replayVideo);
	context->setContextProperty("timeline", &timeline);
	context->setContextProperty("recordedScene", &recordedScene);
	context->setContextProperty("stopAll", &stopAll);
	context->setContextProperty("signalWatch", &signalWatch);
	context->setContextProperty("appInfo", appInfo);
	engine.addImageProvider("kamera", new CameraImageProvider(&camera)); // the engine owns it
	engine.load(QUrl("qrc:/qml/main.qml"));

	if (engine.rootObjects().isEmpty()) { return 1; }

	auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
	mavlink.followMode(window); // the decoder's sim-only rule of which PX4 is shown follows the window's mode
	metrics.attach(window);
	app.metrics = &metrics;

	ScenarioDriver driver(&engine, window, &metrics, parser.value("cikti"));

	if (parser.isSet("senaryo")) {
		if (!driver.load(parser.value("senaryo"))) {
			fprintf(stderr, "senaryo açılamadı: %s\n", qPrintable(parser.value("senaryo")));
			return 2;
		}

		driver.begin();
	}

	const int code = app.exec();
	app.metrics = nullptr; // destroyed before the application
	return code;
}
