// Task groups 2 and 3: what the interface subscribes to in Gazebo. The sim clock only while the world publishes
// (m06 Adım 33: PX4 starts Gazebo only when no /world/*/clock is in the topic list, and a subscriber alone puts it
// there); the camera's frames only while the camera panel is shown. Runs in a GZ_PARTITION of its own on 127.0.0.1,
// so no other sim sees it. 29.11: the readers can be destroyed while Gazebo's messages keep coming (the crash on
// closing in the sim).
#include "camera_source.h"
#include "scene_source.h"
#include "sim_status.h"

#include <QCoreApplication>
#include <QtTest/QtTest>

#include <algorithm>
#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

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

// r5 B5: frame matching keeps the live camera's last second; a playback that starts meanwhile shows its own frames, and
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
	QCOMPARE(camera.newest().image.size(), QSize(2, 1)); // live: the matched quarter-size frame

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

QTEST_GUILESS_MAIN(TestGzTopics)
#include "test_gz_topics.moc"
