// Task groups 2 and 3: what the interface subscribes to in Gazebo. The sim clock only while the world publishes
// (m06 Adım 33: PX4 starts Gazebo only when no /world/*/clock is in the topic list, and a subscriber alone puts it
// there); the camera's frames only while the camera panel is shown. Runs in a GZ_PARTITION of its own on 127.0.0.1,
// so no other sim sees it. 29.11: the readers can be destroyed while Gazebo's messages keep coming (the crash on
// closing in the sim). 01.12: the frame matched to the chain's boxes is as sharp as the live one.
#include "camera_image_provider.h"
#include "camera_item.h"
#include "camera_source.h"
#include "scene_source.h"
#include "sim_status.h"

#include <QCoreApplication>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

#include <algorithm>
#include <cstring>
#include <functional>
#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <gz/msgs/double.pb.h>
#include <gz/transport/Node.hh>

namespace
{
const std::string CLOCK = "/world/af_sinama/clock";
const std::string IMAGE = "/world/af_sinama/model/x/link/camera_link/sensor/imager/image";

bool listed(gz::transport::Node &probe, const std::string &topic = CLOCK)
{
	std::vector<std::string> topics;
	probe.TopicList(topics);
	return std::find(topics.begin(), topics.end(), topic) != topics.end();
}
}

class TestGzTopics : public QObject
{
	Q_OBJECT

private slots:
	void initTestCase();
	void clockOnlyWhileTheWorldPublishes();
	void imageOnlyWhileThePanelIsShown();
	void readersDestroyedWhileMessagesArrive();
	void aPlaybackNeverShowsAMatchedLiveFrame();
	void aStoppedStreamLeavesNoMatchedFrame();
	void aMatchedFrameIsAsSharpAsTheLiveOne();
	void aSavedFrameIsTheCamerasOwn();
	void theShownFramesAreCounted();
	void theShownRateFollowsTheStream();
	void theSpeedOfTheRoutesGoesToThePerson();
};

void TestGzTopics::initTestCase()
{
	// before the first gz-transport node of this program exists
	qputenv("GZ_PARTITION", QByteArray("af_sinama_saat_") + QByteArray::number(QCoreApplication::applicationPid()));
	qputenv("GZ_IP", "127.0.0.1");
}

void TestGzTopics::clockOnlyWhileTheWorldPublishes()
{
	gz::transport::Node probe;
	CameraSource camera(QString::fromStdString(IMAGE), QString::fromStdString(CLOCK), QString(), true);
	QTest::qWait(1500);                               // time for discovery
	QVERIFY(!camera.clockListening());
	QVERIFY2(!listed(probe), "the clock must not be listed before the world publishes");

	camera.setClockListening(true);                   // the world publishes its statistics
	QVERIFY(camera.clockListening());
	QTRY_VERIFY_WITH_TIMEOUT(listed(probe), 5000);    // a subscriber alone puts it in the list (why the rule exists)

	camera.setClockListening(false);                  // the world stopped
	QVERIFY(!camera.clockListening());
	QTRY_VERIFY_WITH_TIMEOUT(!listed(probe), 5000);
}

void TestGzTopics::imageOnlyWhileThePanelIsShown()
{
	gz::transport::Node probe;
	{
		CameraSource camera(QString::fromStdString(IMAGE), QString(), QString(), true);
		QVERIFY(camera.imageListening());             // until the window says
		QTRY_VERIFY_WITH_TIMEOUT(listed(probe, IMAGE), 5000);

		camera.setImageListening(false);              // the camera panel was closed
		QVERIFY(!camera.imageListening());
		QTRY_VERIFY_WITH_TIMEOUT(!listed(probe, IMAGE), 5000);

		camera.setImageListening(true);               // opened again
		QTRY_VERIFY_WITH_TIMEOUT(listed(probe, IMAGE), 5000);
	}
	QTRY_VERIFY_WITH_TIMEOUT(!listed(probe, IMAGE), 5000); // the source is gone
}

// Kareyi kaydet: the frame as Gazebo sent it (full size, every pixel), not the half-size picture shown; each its own
// file; without a picture, or a folder that cannot be made, the reason
void TestGzTopics::aSavedFrameIsTheCamerasOwn()
{
	QTemporaryDir dir;
	CameraSource camera(QString::fromStdString(IMAGE), QString(), QString(), true);
	QSignalSpy saved(&camera, &CameraSource::frameSaved);
	camera.saveFrame(dir.path() + "/kareler");
	QCOMPARE(saved.size(), 1);
	QCOMPARE(saved[0][3].toString(), QString("görüntü yok"));
	QVERIFY(!QFileInfo::exists(dir.path() + "/kareler"));

	const int w = 192, h = 108, step = w * 3;
	std::string data(size_t(step * h), '\0');

	for (size_t i = 0; i < data.size(); i++) { data[i] = char((i * 37 + i / 251) % 256); }

	gz::transport::Node node;
	auto pub = node.Advertise<gz::msgs::Image>(IMAGE);
	gz::msgs::Image msg;
	msg.set_width(w);
	msg.set_height(h);
	msg.set_step(step);
	msg.set_pixel_format_type(gz::msgs::PixelFormatType::RGB_INT8);
	msg.set_data(data);
	QTimer sender;
	connect(&sender, &QTimer::timeout, [&] { pub.Publish(msg); });
	sender.start(30);
	QTRY_VERIFY_WITH_TIMEOUT(camera.live(), 8000);
	QTRY_COMPARE_WITH_TIMEOUT(camera.fullFrame().width(), w, 3000);

	saved.clear();
	camera.saveFrame(dir.path() + "/kareler");
	camera.saveFrame(dir.path() + "/kareler"); // in the same second
	QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 8000);
	QVERIFY(saved[0][0].toString() != saved[1][0].toString());

	for (const QList<QVariant> &one : saved) {
		QCOMPARE(one[3].toString(), QString());
		QCOMPARE(one[1].toInt(), w);
		const QImage read = QImage(one[0].toString()).convertToFormat(QImage::Format_RGB888);
		QCOMPARE(read.size(), QSize(w, h));

		for (int y = 0; y < h; y++) { QVERIFY(memcmp(read.constScanLine(y), data.data() + y * step, size_t(step)) == 0); }
	}

	saved.clear();
	camera.saveFrame("/proc/yok/kareler");
	QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 3000);
	QVERIFY(saved[0][3].toString().startsWith("klasör açılamadı"));
}

// the poses (~60 a second in the sim) and the world's statistics keep coming while the scene and the sim status are
// made and destroyed: their gz node goes first, no callback touches a destroyed reader
void TestGzTopics::readersDestroyedWhileMessagesArrive()
{
	std::atomic<bool> stop{false};
	std::atomic<int> sent{0};
	std::thread sender([&] {
		gz::transport::Node node;
		auto poses = node.Advertise<gz::msgs::Pose_V>("/world/af_sinama/pose/info");
		auto stats = node.Advertise<gz::msgs::WorldStatistics>("/world/af_sinama/stats");
		gz::msgs::Pose_V v;

		for (const char *name : {"x500_kamera_35_0", "insan_izle", "insan"}) {
			auto *pose = v.add_pose();
			pose->set_name(name);
			pose->mutable_position()->set_x(3);
			pose->mutable_orientation()->set_w(1);
		}

		gz::msgs::WorldStatistics s;
		s.set_real_time_factor(1.0);

		while (!stop) {
			poses.Publish(v);
			stats.Publish(s);
			sent++;
		}
	});

	for (int i = 0; i < 100; i++) {
		auto scene = std::make_unique<SceneSource>("af_sinama", "x500_kamera_35", "insan_izle", "insan", QString(), true);
		auto status = std::make_unique<SimStatus>("af_sinama", true);
		QTest::qWait(i % 10 == 0 ? 50 : 3);
	}

	stop = true;
	sender.join();
	QVERIFY(sent > 1000);
}

// frame matching keeps the live camera's last second; a playback that starts meanwhile shows its own frames, and
// after it the old live frames are not shown as new ones
void TestGzTopics::aPlaybackNeverShowsAMatchedLiveFrame()
{
	CameraSource camera(QString::fromStdString(IMAGE), QString(), QString(), true);
	camera.setMatching(true);
	gz::transport::Node node;
	auto pub = node.Advertise<gz::msgs::Image>(IMAGE);
	gz::msgs::Image m;
	m.mutable_header()->mutable_stamp()->set_sec(261);
	m.set_width(8);
	m.set_height(4);
	m.set_step(24);
	m.set_pixel_format_type(gz::msgs::PixelFormatType::RGB_INT8);
	m.set_data(std::string(96, '\x50'));
	QTRY_VERIFY_WITH_TIMEOUT(pub.Publish(m) && camera.matching(), 5000);
	camera.setMatchTime(261.0);
	QCOMPARE(camera.newest().image.size(), QSize(4, 2)); // live: the matched frame, at the live frame's size

	camera.setReplay(true, "deneme");
	QVERIFY(!camera.matching());
	QImage recorded(64, 36, QImage::Format_RGBX8888);
	recorded.fill(Qt::red);
	camera.showReplayFrame(recorded, 64, 36);
	camera.setMatchTime(261.0);                          // the chain's packets go on (its frames' times)
	QCOMPARE(camera.newest().image.size(), recorded.size());

	camera.setReplay(false);
	QVERIFY(!camera.matching());                         // nothing kept from before the playback
}

// the sim closed while the chain goes on (a status packet once a second): the last matched frame must not stay on the
// screen as if it were live
void TestGzTopics::aStoppedStreamLeavesNoMatchedFrame()
{
	CameraSource camera(QString::fromStdString(IMAGE), QString(), QString(), true);
	camera.setMatching(true);
	gz::transport::Node node;
	auto pub = node.Advertise<gz::msgs::Image>(IMAGE);
	gz::msgs::Image m;
	m.mutable_header()->mutable_stamp()->set_sec(261);
	m.set_width(8);
	m.set_height(4);
	m.set_step(24);
	m.set_pixel_format_type(gz::msgs::PixelFormatType::RGB_INT8);
	m.set_data(std::string(96, '\x50'));
	QTRY_VERIFY_WITH_TIMEOUT(pub.Publish(m) && camera.matching(), 5000);
	QTRY_VERIFY_WITH_TIMEOUT(pub.Publish(m) && camera.live(), 3000);
	camera.setMatchTime(261.0);
	QCOMPARE(camera.newest().image.size(), QSize(4, 2));
	QTRY_VERIFY_WITH_TIMEOUT(!camera.live(), 4000); // no frame for 1.5 s
	camera.setMatchTime(261.0);                     // the chain's next packet, for the same frame
	QVERIFY(camera.newest().image.isNull());
}

// while the chain runs, the frame its boxes belong to is shown at the live
// frame's size (half of the camera's), not smaller; the boxes and the cross stay where they were on the picture. A sim
// frame (2304 x 1296) black with a white box where the sample status's chosen box is ([1104, 498, 1168, 676]).
// 14.12: the camera's title says how many frames are shown in frame matching: a different matched frame counts once,
// however often it is drawn again (a new camera frame redraws the item without changing the matched one)
void TestGzTopics::theShownFramesAreCounted()
{
	CameraSource camera(QString::fromStdString(IMAGE), QString(), QString(), true);
	QCOMPARE(camera.shownRate(), 0.0);
	QVERIFY(!camera.shownSlow());
	camera.setMatching(true);
	gz::transport::Node node;
	auto pub = node.Advertise<gz::msgs::Image>(IMAGE);
	gz::msgs::Image m;
	m.set_width(8);
	m.set_height(4);
	m.set_step(24);
	m.set_pixel_format_type(gz::msgs::PixelFormatType::RGB_INT8);
	m.set_data(std::string(96, '\x50'));

	for (const int ms : {0, 100, 200}) { // three frames 0.1 s apart, each kept before the next is sent
		m.mutable_header()->mutable_stamp()->set_sec(400);
		m.mutable_header()->mutable_stamp()->set_nsec(ms * 1000000);
		QTRY_VERIFY_WITH_TIMEOUT(pub.Publish(m) && (camera.setMatchTime(400 + ms / 1000.0), camera.newest(),
							   camera.matchGapMs() >= 0 && camera.matchGapMs() < 1), 5000);
	}

	const int before = camera.shownFrames();
	camera.setMatchTime(400.0);
	camera.newest();
	camera.newest();                       // drawn again: the same frame
	camera.setMatchTime(400.1);
	camera.newest();
	camera.setMatchTime(400.1);            // a packet of the same frame
	camera.newest();
	camera.setMatchTime(400.2);
	camera.newest();
	QCOMPARE(camera.shownFrames() - before, 3);

	camera.setMatching(false);             // "En yeni kare": the newest frame, nothing counted
	camera.newest();
	QCOMPARE(camera.shownFrames() - before, 3);
}

// 14.12 (review K3): the shown rate as the window computes it twice a second, end to end: camera frames at ~30 a second
// through gz-transport, the chain's packets for every fourth frame (the COCO model on the CPU: slow), then for every
// frame (keeps up), then no matching. The rates come from wall time, so the checks are loose: only which side of the
// thresholds they are on.
void TestGzTopics::theShownRateFollowsTheStream()
{
	CameraSource camera(QString::fromStdString(IMAGE), QString(), QString(), true);
	camera.setMatching(true);
	gz::transport::Node node;
	auto pub = node.Advertise<gz::msgs::Image>(IMAGE);
	gz::msgs::Image m;
	m.set_width(8);
	m.set_height(4);
	m.set_step(24);
	m.set_pixel_format_type(gz::msgs::PixelFormatType::RGB_INT8);
	m.set_data(std::string(96, '\x50'));
	int frame = 0;
	// one camera frame (33 ms of sim time apart); every <every>-th one the chain's packet for the frame before it (that
	// one is kept by now) and the window drawing it
	auto stream = [&](int every, int frames) {
		for (int k = 0; k < frames; k++, frame++) {
			const double stamp = 500 + frame / 30.0;
			m.mutable_header()->mutable_stamp()->set_sec(int(stamp));
			m.mutable_header()->mutable_stamp()->set_nsec(int((stamp - int(stamp)) * 1e9));
			pub.Publish(m);

			if (frame > 0 && frame % every == 0) {
				camera.setMatchTime(500 + (frame - 1) / 30.0);
				camera.newest();
			}

			QTest::qWait(33);
		}
	};
	m.mutable_header()->mutable_stamp()->set_sec(499); // a frame with no stamp is not kept for matching
	QTRY_VERIFY_WITH_TIMEOUT(pub.Publish(m) && camera.matching(), 5000); // the subscription is up

	stream(4, 60); // ~2 s: a quarter of the frames shown
	QVERIFY2(camera.frameRate() > 15, qPrintable(QString::number(camera.frameRate())));
	QVERIFY2(camera.shownSlow(), qPrintable(QString("%1 of %2").arg(camera.shownRate()).arg(camera.frameRate())));
	QVERIFY(camera.shownRate() > 0 && camera.shownRate() < CameraSource::SLOW_BELOW * camera.frameRate());

	stream(1, 45); // every frame shown: back (a frame or two of jitter at a window's edge: at most a few windows more)

	for (int more = 0; more < 4 && camera.shownSlow(); more++) { stream(1, 15); }

	QVERIFY2(!camera.shownSlow(), qPrintable(QString("%1 of %2").arg(camera.shownRate()).arg(camera.frameRate())));
	QVERIFY(camera.shownRate() >= CameraSource::SLOW_BELOW * camera.frameRate());

	camera.setMatching(false); // "En yeni kare": nothing shown is counted, never slow
	stream(4, 30);
	QCOMPARE(camera.shownRate(), 0.0);
	QVERIFY(!camera.shownSlow());
}

void TestGzTopics::aMatchedFrameIsAsSharpAsTheLiveOne()
{
	const int W = 2304, H = 1296;
	const QRect box(QPoint(1104, 498), QPoint(1167, 675)); // [x1, y1, x2) of the original frame
	std::string pixels(size_t(W) * H * 3, '\0');

	for (int y = box.top(); y <= box.bottom(); y++) {
		std::memset(&pixels[(size_t(y) * W + box.left()) * 3], 0xff, size_t(box.width()) * 3);
	}

	CameraSource camera(QString::fromStdString(IMAGE), QString(), QString(), true);
	camera.setMatching(true);
	gz::transport::Node node;
	auto pub = node.Advertise<gz::msgs::Image>(IMAGE);
	gz::msgs::Image m;
	m.mutable_header()->mutable_stamp()->set_sec(300);
	m.set_width(W);
	m.set_height(H);
	m.set_step(3 * W);
	m.set_pixel_format_type(gz::msgs::PixelFormatType::RGB_INT8);
	m.set_data(pixels);
	QTRY_VERIFY_WITH_TIMEOUT(pub.Publish(m) && camera.matching(), 10000);

	const QImage live = camera.newest().image;           // no time asked yet: the newest frame
	QCOMPARE(live.size(), QSize(W / 2, H / 2));
	camera.setMatchTime(300.0);                           // the chain's status packet: t_kare of that frame
	const QImage matched = camera.newest().image;
	QVERIFY(camera.matchGapMs() >= 0 && camera.matchGapMs() < 1); // the matched frame, not the newest by chance
	QCOMPARE(matched.size(), live.size());                // as sharp as the live one
	QVERIFY(matched == live);                             // the very same picture

	// the box lands where it did: in the picture (scaled from the original frame) and in the item (the picture's place
	// in it does not depend on its pixel size)
	const double k = double(matched.width()) / W;
	const QPoint middle(qRound(box.center().x() * k), qRound(box.center().y() * k));
	QCOMPARE(qRed(matched.pixel(middle)), 255);
	QCOMPARE(qRed(matched.pixel(int(box.left() * k) - 2, middle.y())), 0);
	QCOMPARE(qRed(matched.pixel(int(box.right() * k) + 3, middle.y())), 0);
	QCOMPARE(qRed(matched.pixel(middle.x(), int(box.top() * k) - 2)), 0);
	QCOMPARE(qRed(matched.pixel(middle.x(), int(box.bottom() * k) + 3)), 0);
	QCOMPARE(CameraItem::fitted(QSizeF(1200, 500), matched.size(), false, false),
		 CameraItem::fitted(QSizeF(1200, 500), live.size(), false, false));

	// "Modelin gördüğü kare" (a block's details) gets the same frame
	CameraImageProvider provider(&camera);
	QSize given;
	QVERIFY(provider.requestImage(QStringLiteral("1"), &given, QSize()) == live);
	QCOMPARE(given, live.size());
}

// Rota's Hız sends the speed of the routes to the plugin of the person, /model/insan/hiz (gz.msgs.Double,
// m/s; 0 = the route's own), the topic InsanHareket listens to (tez/sim/plugins/insan_hareket)
void TestGzTopics::theSpeedOfTheRoutesGoesToThePerson()
{
	std::atomic<double> heard{-1};
	std::atomic<int> count{0};
	gz::transport::Node listener;
	QVERIFY(listener.Subscribe("/model/insan/hiz", std::function<void(const gz::msgs::Double &)>(
		[&](const gz::msgs::Double &m) { heard = m.data(); count++; })));
	SceneSource scene("af_sinama", "x500_kamera_35", "insan_izle", "insan", QString(), true);
	QTRY_VERIFY_WITH_TIMEOUT((scene.setRouteSpeed(3.5), heard == 3.5), 5000);
	QVERIFY(scene.setRouteSpeed(0));
	QTRY_COMPARE_WITH_TIMEOUT(heard.load(), 0.0, 5000);
	const int before = count;
	QVERIFY(!scene.setRouteSpeed(9)); // out of the plugin's limits: not sent
	QTest::qWait(300);
	QCOMPARE(count.load(), before);
}

QTEST_GUILESS_MAIN(TestGzTopics)
#include "test_gz_topics.moc"
