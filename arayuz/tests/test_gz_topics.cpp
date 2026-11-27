// Task groups 2 and 3: what the interface subscribes to in Gazebo. The sim clock only while the world publishes
// (m06 Adım 33: PX4 starts Gazebo only when no /world/*/clock is in the topic list, and a subscriber alone puts it
// there); the camera's frames only while the camera panel is shown. Runs in a GZ_PARTITION of its own on 127.0.0.1,
// so no other sim sees it.
#include "camera_source.h"

#include <QCoreApplication>
#include <QtTest/QtTest>

#include <algorithm>
#include <string>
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

QTEST_GUILESS_MAIN(TestGzTopics)
#include "test_gz_topics.moc"
