// Task group 3: the camera panel's sums. Badge from the visible share (1.0 / 0.7 / 0.3 -> KADRAJDA / KISMEN / KAYIP and
// the edge), boxes from full-size pixels to the panel, the real flight estimate (9 m, 35° down, level, target point
// 0.86 m -> 11.62 m on the ground), and the camera's newest-frame slot (of three fast frames only the last is drawn).
#include "camera_item.h"
#include "camera_source.h"
#include "frame_history.h"
#include "newest_slot.h"
#include "scene_source.h"
#include "shown_frame.h"
#include "view_geometry.h"

#include <QtTest/QtTest>

#include <atomic>
#include <cmath>
#include <thread>

class TestView : public QObject
{
	Q_OBJECT

private slots:
	void badgeFromVisibleShare();
	void boxesScaleToThePanel();
	void estimateOnFlatGround();
	void newestFrameOnly();
	void frameOfTheBoxes();
	void splitAndPixelOfADirection();
	void truthBoxOfTheShownFrame();
	void shownFramesSlowerThanTheCamera();
	void edgesThePictureCutsAreOpen();
	void labelsStayOnThePicture();
	void aFrameOfTheOtherSourceIsRefused();
};

void TestView::badgeFromVisibleShare()
{
	const double w = 2304, h = 1296;
	QVariantMap b = ViewGeometry::badge({1000, 400, 1100, 700, 1.0}, w, h);
	QCOMPARE(b.value("state").toString(), QString("KADRAJDA"));
	QCOMPARE(b.value("edge").toString(), QString());

	b = ViewGeometry::badge({2200, 400, 2340, 700, 0.7}, w, h); // reaches beyond the right edge
	QCOMPARE(b.value("state").toString(), QString("KISMEN"));
	QCOMPARE(b.value("edge").toString(), QString("sağ"));

	b = ViewGeometry::badge({-90, 300, 40, 650, 0.3}, w, h);    // mostly beyond the left edge
	QCOMPARE(b.value("state").toString(), QString("KAYIP"));
	QCOMPARE(b.value("edge").toString(), QString("sol"));

	b = ViewGeometry::badge({1000, 1200, 1080, 1700, 0.2}, w, h);
	QCOMPARE(b.value("edge").toString(), QString("alt"));

	b = ViewGeometry::badge({}, w, h);                          // behind the camera: no box
	QCOMPARE(b.value("state").toString(), QString("KAYIP"));
	QCOMPARE(b.value("edge").toString(), QString("arka"));

	// a playback: the recorded share, the same thresholds, no edge (spec 8b)
	QCOMPARE(ViewGeometry::badgeOfShare(0.995).value("state").toString(), QString("KADRAJDA"));
	QCOMPARE(ViewGeometry::badgeOfShare(0.6).value("state").toString(), QString("KISMEN"));
	QCOMPARE(ViewGeometry::badgeOfShare(0.2).value("state").toString(), QString("KAYIP"));
	QCOMPARE(ViewGeometry::badgeOfShare(0.2).value("edge").toString(), QString());

	QCOMPARE(ViewGeometry::badge({0, 0, 1, 1, 0.5}, w, h).value("state").toString(), QString("KISMEN")); // the limit
}

void TestView::boxesScaleToThePanel()
{
	// the picture shown at 1152 x 648 from x = 20, y = 30 (black bars around it): half size
	const QRectF area(20, 30, 1152, 648);
	const QRectF r = ViewGeometry::boxInView({1092.0, 495.0, 1176.0, 675.0, 0.87}, 2304, 1296, area);
	QCOMPARE(r, QRectF(20 + 546, 30 + 247.5, 42, 90));
	const QRectF whole = ViewGeometry::boxInView({0, 0, 2304, 1296}, 2304, 1296, area);
	QCOMPARE(whole, area);
	QVERIFY(ViewGeometry::boxInView({1, 2}, 2304, 1296, area).isNull()); // malformed

	// what the model saw: the 2304 x 1296 frame shrunk by 0.2778 into a 640 x 384 input, 12 px grey band on top
	const QRectF inModel = ViewGeometry::toModelInput({1104.0, 498.0, 1168.0, 676.0, 0.91}, 0.2778, 0, 12);
	QVERIFY(qAbs(inModel.x() - 306.69) < 0.01 && qAbs(inModel.y() - 150.34) < 0.01);
	QVERIFY(qAbs(inModel.width() - 17.78) < 0.01 && qAbs(inModel.height() - 49.45) < 0.01);
	QCOMPARE(ViewGeometry::edgeMargin({100, 300, 2200, 1000}, 2304, 1296), 100.0);
	QCOMPARE(ViewGeometry::edgeMargin({-20, 300, 200, 1000}, 2304, 1296), -20.0);
}

void TestView::estimateOnFlatGround()
{
	const double down = 35 * M_PI / 180;
	const QVariantList ahead35{std::cos(down), 0.0, std::sin(down)}; // FRD: forward and 35° down, in the middle
	QVariantMap e = ViewGeometry::estimate(ahead35, 0, 0, 9.0);
	QVERIFY(e.value("valid").toBool());
	QVERIFY(qAbs(e.value("ground").toDouble() - 11.62) <= 0.01);
	QVERIFY(qAbs(e.value("bearing").toDouble()) < 1e-9);
	QVERIFY(qAbs(e.value("down").toDouble() - 35) < 1e-6);

	// nose 10° up (pitch +10°): the same direction in the body looks only 25° down
	e = ViewGeometry::estimate(ahead35, 0, 10 * M_PI / 180, 9.0);
	QVERIFY(qAbs(e.value("ground").toDouble() - 8.14 / std::tan(25 * M_PI / 180)) <= 0.01);

	// 20° to the right in the picture
	const QVariantList right{std::cos(down) * std::cos(0.349), std::cos(down) * std::sin(0.349), std::sin(down)};
	e = ViewGeometry::estimate(right, 0, 0, 9.0);
	QVERIFY(e.value("bearing").toDouble() > 19.9 && e.value("bearing").toDouble() < 20.1);
	QVERIFY(e.value("right").toDouble() > 0);

	QVERIFY(!ViewGeometry::estimate({1.0, 0.0, 0.0}, 0, 0, 9.0).value("valid").toBool());   // level: never reaches the ground
	QVERIFY(!ViewGeometry::estimate(ahead35, 0, 0, 0.5).value("valid").toBool());           // on the ground
	QVERIFY(!ViewGeometry::estimate({1.0, 0.0}, 0, 0, 9.0).value("valid").toBool());        // malformed
}

void TestView::newestFrameOnly()
{
	NewestSlot<int> slot;
	int skipped = 0;

	for (int frame = 1; frame <= 3; frame++) {
		if (slot.put(frame)) { skipped++; } // three frames faster than the worker takes them
	}

	int drawn = 0;
	QVERIFY(slot.tryTake(drawn));
	QCOMPARE(drawn, 3);                    // only the newest one
	QCOMPARE(skipped, 2);                  // the two older ones counted as skipped
	QVERIFY(!slot.tryTake(drawn));
	QVERIFY(!slot.put(4));                 // taken: nothing dropped
	slot.stop();
	QVERIFY(!slot.take(drawn));            // a stopped slot lets the worker end
}

void TestView::frameOfTheBoxes()
{
	// frames at 30 FPS from sim time 10 s; the chain's boxes belong to the frame of t_kare (design §5.2)
	FrameHistory history;
	QImage image(4, 4, QImage::Format_RGBX8888);

	for (int i = 0; i <= 60; i++) {
		image.fill(QColor(i, 0, 0));
		history.push(10.0 + i / 30.0, image);
	}

	QVERIFY(history.size() <= 32);                     // only the last second is kept
	FrameHistory::Match m = history.nearest(11.5);     // a frame 0,5 s back: still there
	QVERIFY(m.matched);
	QVERIFY(qAbs(m.stamp - 11.5) < 1.0 / 60);
	QCOMPARE(qRed(m.image.pixel(0, 0)), 45);            // the very frame
	m = history.nearest(10.2);                         // older than the kept second: the nearest, not a match
	QVERIFY(!m.matched);
	QVERIFY(m.gap > FrameHistory::MATCH_S);
	history.push(0.5, image);                          // the sim started again: a new history
	QCOMPARE(history.size(), 1);
}

// spec 14d: "A | B" puts the same picture twice side by side, the same size; a direction (body FRD) is marked where it
// points in the picture with the guides' camera model (the chain's own: the sample status's direction lands on the
// middle of its chosen box)
void TestView::splitAndPixelOfADirection()
{
	const QRectF one = CameraItem::fitted(QSizeF(1200, 500), QSize(2304, 1296), false, false);
	QVERIFY(std::abs(one.width() / one.height() - 2304.0 / 1296) < 1e-9);
	QVERIFY(std::abs(one.height() - 500) < 1e-9);
	const QRectF left = CameraItem::fitted(QSizeF(1200, 500), QSize(2304, 1296), true, false);
	const QRectF right = CameraItem::fitted(QSizeF(1200, 500), QSize(2304, 1296), true, true);
	QCOMPARE(left.size(), right.size());
	QVERIFY(std::abs(left.width() - (1200 - CameraItem::SPLIT_GAP) / 2) < 1e-9); // the width decides
	QVERIFY(right.left() >= left.right() + CameraItem::SPLIT_GAP - 1e-9);
	QVERIFY(right.right() <= 1200 + 1e-9);
	QVERIFY(CameraItem::fitted(QSizeF(1200, 500), QSize(), true, true).isEmpty());

	// along the camera's axis (35° down): the middle of the picture
	const double t = 35 * M_PI / 180;
	QVariantMap m = ViewGeometry::pixelOf({std::cos(t), 0.0, std::sin(t)}, 2304, 1296, 66, 35);
	QVERIFY(m.value("valid").toBool());
	QVERIFY(std::abs(m.value("u").toDouble() - 1152) < 1e-6 && std::abs(m.value("v").toDouble() - 648) < 1e-6);
	// the sample status's direction and its chosen box [1104, 498, 1168, 676]: its middle (1136, 587)
	m = ViewGeometry::pixelOf({0.837, -0.008, 0.546}, 2304, 1296, 66, 35);
	QVERIFY(std::abs(m.value("u").toDouble() - 1136) < 3 && std::abs(m.value("v").toDouble() - 587) < 4);
	// to the right is right in the picture; behind the camera is not drawn
	QVERIFY(ViewGeometry::pixelOf({0.8, 0.2, 0.55}, 2304, 1296, 66, 35).value("u").toDouble() > 1152);
	QVERIFY(!ViewGeometry::pixelOf({-1.0, 0.0, -0.2}, 2304, 1296, 66, 35).value("valid").toBool());
	QVERIFY(!ViewGeometry::pixelOf({1.0, 0.0}, 2304, 1296, 66, 35).value("valid").toBool());
}

// with frame matching the camera shows the chain's frame (~60 ms old): the ground truth box must be that frame's,
// not the newest one (a recorded data: 60 ms moves the box 26 px at the median, IoU 0.63)
void TestView::truthBoxOfTheShownFrame()
{
	BoxHistory h;

	for (int k = 0; k <= 60; k++) {           // 2 s at 30 frames/s: the box moves 10 px a frame
		const double u = 1000 + 10 * k;
		h.add(100.0 + k / 30.0, {u, 400.0, u + 100, 700.0, 1.0});
	}

	QVERIFY(h.size() <= 32);                 // only the last ~1 s
	// the shown frame is the one at 101.0 s (frame 30), the newest is 102.0 s (frame 60)
	QCOMPARE(h.nearest(101.0).value(0).toDouble(), 1300.0);
	QCOMPARE(h.nearest(101.0 + 0.004).value(0).toDouble(), 1300.0); // stamps a little off: still that frame
	QVERIFY(h.nearest(100.0).isEmpty());     // older than kept: no box rather than a wrong one
	QVERIFY(h.nearest(102.2).isEmpty());     // no frame within 50 ms
	h.add(5.0, {1.0, 2.0, 3.0, 4.0, 1.0});   // a new sim (time back): the old boxes go
	QCOMPARE(h.size(), 1);
	QVERIFY(h.nearest(101.0).isEmpty());
}

// 14.12: in frame matching the camera's title says the shown rate too, only while it is visibly lower than
// the received one; a chain that keeps up (a frame or two less in half a second) does not make the title waver
void TestView::shownFramesSlowerThanTheCamera()
{
	QVERIFY(!CameraSource::slowAfter(false, 30, 30));
	QVERIFY(!CameraSource::slowAfter(false, 30, 26));   // 13 of 15 frames in half a second: keeps up
	QVERIFY(CameraSource::slowAfter(false, 30, 8));     // the COCO model on the CPU
	QVERIFY(CameraSource::slowAfter(false, 30, 0));     // nothing shown while frames come
	QVERIFY(CameraSource::slowAfter(true, 30, 26));     // slow stays slow until clearly back
	QVERIFY(!CameraSource::slowAfter(true, 30, 28));
	QVERIFY(!CameraSource::slowAfter(false, 0, 0));     // no stream
	QVERIFY(!CameraSource::slowAfter(true, 0.5, 0));
}

// A box the picture's edge cuts is drawn only on the picture, the cut edges open; the chain's boxes end at
// exactly 0 / the width / the height (cut by the chain), the ground truth box may reach beyond the picture
void TestView::edgesThePictureCutsAreOpen()
{
	const QRectF area(100, 50, 1152, 648); // a 2304 x 1296 picture at half size
	auto edges = [](const QVariantMap &m) {
		QString e;

		for (const char *k : {"top", "bottom", "left", "right"}) { e += m.value(k).toBool() ? k[0] : '-'; }

		return e;
	};
	QVariantMap m = ViewGeometry::boxOnPicture({1104.0, 498.0, 1168.0, 676.0, 0.9}, 2304, 1296, area);
	QCOMPARE(m.value("rect").toRectF(), ViewGeometry::boxInView({1104.0, 498.0, 1168.0, 676.0}, 2304, 1296, area));
	QCOMPARE(edges(m), QString("tblr"));                            // wholly on the picture: as before
	m = ViewGeometry::boxOnPicture({2150.0, 900.0, 2304.0, 1296.0, 0.9}, 2304, 1296, area);
	QCOMPARE(edges(m), QString("t-l-"));                            // cut by the chain at the right and the bottom
	QCOMPARE(m.value("rect").toRectF(), QRectF(1175, 500, 77, 198));
	m = ViewGeometry::boxOnPicture({0.0, 0.0, 300.0, 400.0, 0.9}, 2304, 1296, area);
	QCOMPARE(edges(m), QString("-b-r"));
	m = ViewGeometry::boxOnPicture({2250.0, 700.0, 2390.0, 1050.0, 0.2}, 2304, 1296, area); // beyond the right edge
	QCOMPARE(edges(m), QString("tbl-"));
	QCOMPARE(m.value("rect").toRectF(), QRectF(1225, 400, 27, 175)); // only its part on the picture
	m = ViewGeometry::boxOnPicture({2400.0, 0.0, 2500.0, 100.0, 0.2}, 2304, 1296, area);   // wholly outside
	QVERIFY(m.value("rect").toRectF().isNull());
	QCOMPARE(edges(m), QString("----"));
	QVERIFY(ViewGeometry::boxOnPicture({}, 2304, 1296, area).value("rect").toRectF().isNull());
}

// a box's label stays on the picture: above the box (the ground truth's under it), inside the box when there is no room,
// moved to the left at the right edge
void TestView::labelsStayOnThePicture()
{
	const QRectF area(100, 50, 1152, 648);
	QCOMPARE(ViewGeometry::labelPlace({300, 200, 40, 90}, 90, 18, area, false), QPointF(300, 182));
	QCOMPARE(ViewGeometry::labelPlace({300, 200, 40, 90}, 90, 18, area, true), QPointF(300, 290));
	QCOMPARE(ViewGeometry::labelPlace({300, 50, 40, 90}, 90, 18, area, false), QPointF(300, 50));    // cut at the top
	QCOMPARE(ViewGeometry::labelPlace({300, 600, 40, 98}, 90, 18, area, true), QPointF(300, 680));   // ... at the bottom
	QCOMPARE(ViewGeometry::labelPlace({1225, 400, 27, 175}, 90, 18, area, false), QPointF(1162, 382)); // at the right
	QCOMPARE(ViewGeometry::labelPlace({1240, 690, 12, 8}, 90, 18, area, true), QPointF(1162, 680));  // in the corner
	QCOMPARE(ViewGeometry::labelPlace({1240, 50, 12, 8}, 90, 18, area, false), QPointF(1162, 50));
	QCOMPARE(ViewGeometry::labelPlace({100, 50, 60, 60}, 90, 18, {100, 50, 60, 60}, false), QPointF(100, 50)); // too wide
}

// the worker was still shrinking a live frame when the playback began: it does not come on the screen; the same for a
// video's frame that is ready after the playback ended
void TestView::aFrameOfTheOtherSourceIsRefused()
{
	QImage none(4, 4, QImage::Format_RGBX8888), live = none, video = none;
	none.fill(Qt::black);
	live.fill(Qt::green);
	video.fill(Qt::blue);
	ShownFrame shown;
	QVERIFY(!shown.replay());
	QVERIFY(shown.put(live, 10, false));
	QVERIFY(!shown.put(video, 11, true));
	QCOMPARE(shown.newest().image, live);
	QCOMPARE(shown.newest().arrivalMs, 10.0);

	shown.switchTo(true, none);
	QCOMPARE(shown.newest().image, none);
	const quint64 order = shown.newest().order;
	QVERIFY(!shown.put(live, 12, false));
	QCOMPARE(shown.newest().image, none);
	QCOMPARE(shown.newest().order, order);
	QVERIFY(shown.put(video, 13, true));
	QCOMPARE(shown.newest().image, video);

	shown.switchTo(false, none);
	QVERIFY(!shown.put(video, 14, true));
	QCOMPARE(shown.newest().image, none);

	// two threads that write while a third one switches: the frame shown is never the other source's
	std::atomic<bool> stop{false};
	std::thread a([&] { while (!stop) { shown.put(live, 1, false); } });
	std::thread b([&] { while (!stop) { shown.put(video, 2, true); } });
	int wrong = 0;

	for (int i = 0; i < 20000; i++) {
		const bool replay = i % 2;
		shown.switchTo(replay, none);
		const double arrival = shown.newest().arrivalMs;
		wrong += arrival != 0 && arrival != (replay ? 2 : 1);
	}

	stop = true;
	a.join();
	b.join();
	QCOMPARE(wrong, 0);
}

QTEST_GUILESS_MAIN(TestView)
#include "test_view.moc"
