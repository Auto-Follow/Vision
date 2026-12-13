// The 3D attitude view (AttitudeView3D): where a known roll, pitch and yaw put the drone's motors and the compass
// ring on the screen, against an independent reference written with quaternions in Python (the numbers below; same
// view: camera 30° left of behind, 25° above, 2.2 m from a point 0.10 m under the drone, half width 0.56 m and half
// height 0.54 m at that depth, a 400 x 300 view); the faces far to near with those turned away left out; the front
// arms red and grey without PX4; the drone and the ring inside the view at any size and at roll and pitch up to ±60°;
// a new picture only for a new attitude, live or size.
#include "attitude_view_3d.h"

#include <QColor>
#include <QtTest/QtTest>

#include <cmath>

using attitude3d::Face;
using attitude3d::partPoint;
using attitude3d::Projection;

namespace
{
const QSizeF VIEW(400, 300);

// the reference's screen point [px], within a twentieth of a pixel
bool near(const QPointF &got, double x, double y)
{
	return std::abs(got.x() - x) < 0.05 && std::abs(got.y() - y) < 0.05;
}
QString text(const QPointF &p) { return QStringLiteral("(%1, %2)").arg(p.x(), 0, 'f', 3).arg(p.y(), 0, 'f', 3); }

const Face *faceOf(const QVector<Face> &faces, const QString &part)
{
	for (const auto &f : faces) {
		if (f.part == part) { return &f; }
	}

	return nullptr;
}
bool red(const QColor &c) { return (c.hslHue() <= 15 || c.hslHue() >= 345) && c.hslSaturation() > 128; }
bool grey(const QColor &c) { return c.hslSaturation() < 40; }
}

class TestAttitudeView : public QObject
{
	Q_OBJECT

private slots:
	void levelTheFrontIsFarAndUp();
	void rollRightPutsTheRightSideDown();
	void pitchUpPutsTheFrontUp();
	void anyAttitudeAsTheReference();
	void theYawTurnsOnlyTheRing();
	void facesFarToNearTurnedAwayLeftOut();
	void frontArmsRedAndGreyWithoutPx4();
	void everythingInsideTheViewAtAnySize();
	void aNewPictureOnlyForANewAttitude();
	void theItemShowsWhatTheProjectionSays();
};

void TestAttitudeView::levelTheFrontIsFarAndUp()
{
	const Projection p(0, 0, 0, VIEW);
	const QPointF fr = p.onScreen(partPoint("motor_front_right")), fl = p.onScreen(partPoint("motor_front_left"));
	const QPointF rr = p.onScreen(partPoint("motor_rear_right"));
	QVERIFY2(near(fr, 216.744, 91.813), qPrintable(text(fr)));
	QVERIFY2(near(fl, 132.964, 108.318), qPrintable(text(fl)));
	QVERIFY2(near(rr, 270.809, 122.009), qPrintable(text(rr)));
	// seen from behind and above: the front motors higher on the screen than the rear ones, the right ones to the right
	QVERIFY(fr.y() < rr.y());
	QVERIFY(fr.x() > fl.x());
	QVERIFY(p.depthOf(partPoint("motor_front_right")) > p.depthOf(partPoint("motor_rear_left")));
	QVERIFY(std::abs(p.scale() - std::min(400 / (2 * 0.56), 300 / (2 * 0.54))) < 1e-9);
}

void TestAttitudeView::rollRightPutsTheRightSideDown()
{
	const Projection level(0, 0, 0, VIEW), p(30, 0, 0, VIEW);
	const QPointF fr = p.onScreen(partPoint("motor_front_right")), fl = p.onScreen(partPoint("motor_front_left"));
	QVERIFY2(near(fr, 215.178, 114.533), qPrintable(text(fr)));
	QVERIFY2(near(fl, 142.492, 84.352), qPrintable(text(fl)));
	QVERIFY2(near(p.onScreen(partPoint("motor_rear_right")), 268.103, 147.180), qPrintable(text(p.onScreen(partPoint("motor_rear_right")))));
	QVERIFY(fr.y() > level.onScreen(partPoint("motor_front_right")).y());
	QVERIFY(fl.y() < level.onScreen(partPoint("motor_front_left")).y());
}

void TestAttitudeView::pitchUpPutsTheFrontUp()
{
	const Projection level(0, 0, 0, VIEW), p(0, 20, 0, VIEW);
	const QPointF fr = p.onScreen(partPoint("motor_front_right")), rr = p.onScreen(partPoint("motor_rear_right"));
	QVERIFY2(near(fr, 220.055, 79.016), qPrintable(text(fr)));
	QVERIFY2(near(p.onScreen(partPoint("motor_front_left")), 134.870, 94.897), qPrintable(text(p.onScreen(partPoint("motor_front_left")))));
	QVERIFY2(near(rr, 270.174, 138.939), qPrintable(text(rr)));
	QVERIFY(fr.y() < level.onScreen(partPoint("motor_front_right")).y());
	QVERIFY(rr.y() > level.onScreen(partPoint("motor_rear_right")).y());
}

void TestAttitudeView::anyAttitudeAsTheReference()
{
	const Projection a(20, -10, 135, VIEW), b(-30, 15, -90, VIEW);
	QVERIFY2(near(a.onScreen(partPoint("motor_front_right")), 217.775, 114.726), qPrintable(text(a.onScreen(partPoint("motor_front_right")))));
	QVERIFY2(near(a.onScreen(partPoint("motor_front_left")), 136.842, 99.236), qPrintable(text(a.onScreen(partPoint("motor_front_left")))));
	QVERIFY2(near(a.onScreen(partPoint("motor_rear_right")), 271.058, 130.619), qPrintable(text(a.onScreen(partPoint("motor_rear_right")))));
	QVERIFY2(near(b.onScreen(partPoint("motor_front_right")), 212.772, 64.534), qPrintable(text(b.onScreen(partPoint("motor_front_right")))));
	QVERIFY2(near(b.onScreen(partPoint("motor_front_left")), 134.021, 118.903), qPrintable(text(b.onScreen(partPoint("motor_front_left")))));
	QVERIFY2(near(b.onScreen(partPoint("motor_rear_right")), 265.578, 117.430), qPrintable(text(b.onScreen(partPoint("motor_rear_right")))));
}

void TestAttitudeView::theYawTurnsOnlyTheRing()
{
	const Projection north(20, -10, 0, VIEW), southEast(20, -10, 135, VIEW), west(-30, 15, -90, VIEW);
	// the chase camera: the drone looks the same whatever its heading ...
	QVERIFY(north.onScreen(partPoint("motor_front_right")) == southEast.onScreen(partPoint("motor_front_right")));
	QVERIFY(north.onScreen(partPoint("camera")) == southEast.onScreen(partPoint("camera")));
	// ... the ring turns: facing north, N is ahead (far: higher than the middle of the ring); facing south-east, N is
	// behind on the left (near: low) and E ahead on the left; facing west, N is on the right and E behind
	const Projection level(0, 0, 0, VIEW);
	QVERIFY2(near(level.onRing(0, Projection::RING_RADIUS_M), 150.909, 156.439), qPrintable(text(level.onRing(0, Projection::RING_RADIUS_M))));
	QVERIFY2(near(level.onRing(90, Projection::RING_RADIUS_M), 289.816, 172.844), qPrintable(text(level.onRing(90, Projection::RING_RADIUS_M))));
	QVERIFY2(near(southEast.onRing(0, Projection::RING_RADIUS_M), 165.344, 262.449), qPrintable(text(southEast.onRing(0, Projection::RING_RADIUS_M))));
	QVERIFY2(near(southEast.onRing(90, Projection::RING_RADIUS_M), 95.965, 184.702), qPrintable(text(southEast.onRing(90, Projection::RING_RADIUS_M))));
	QVERIFY2(near(west.onRing(0, Projection::RING_RADIUS_M), 289.816, 172.844), qPrintable(text(west.onRing(0, Projection::RING_RADIUS_M))));
	QVERIFY2(near(west.onRing(90, Projection::RING_RADIUS_M), 265.648, 254.718), qPrintable(text(west.onRing(90, Projection::RING_RADIUS_M))));
	// the ring does not follow the roll and the pitch: it is the level ground
	QVERIFY(level.onRing(0, Projection::RING_RADIUS_M) == north.onRing(0, Projection::RING_RADIUS_M));
}

void TestAttitudeView::facesFarToNearTurnedAwayLeftOut()
{
	for (const auto &att : {QVector3D(0, 0, 0), QVector3D(35, -20, 40), QVector3D(-60, 60, 200)}) {
		const auto faces = Projection(att.x(), att.y(), att.z(), VIEW).faces(true);
		QVERIFY2(faces.size() > 30 && faces.size() < 110, qPrintable(QString::number(faces.size())));

		for (int i = 1; i < faces.size(); i++) {
			QVERIFY2(faces[i - 1].depth >= faces[i].depth, qPrintable(QStringLiteral("%1 before %2").arg(faces[i - 1].part, faces[i].part)));
		}

		for (const auto &f : faces) { QVERIFY(f.corners.size() >= 3); }
	}

	// level and seen from above: the body's top is drawn, its bottom is turned away
	const auto level = Projection(0, 0, 0, VIEW).faces(true);
	QVERIFY(faceOf(level, "body_top") != nullptr);
	QVERIFY(faceOf(level, "body_bottom") == nullptr);
	QVERIFY(faceOf(level, "arrow") != nullptr);
}

void TestAttitudeView::frontArmsRedAndGreyWithoutPx4()
{
	const auto live = Projection(0, 0, 0, VIEW).faces(true);
	const Face *front = faceOf(live, "arm_front_right"), *rear = faceOf(live, "arm_rear_right");
	QVERIFY(front && rear);
	QVERIFY2(red(front->color), qPrintable(front->color.name()));
	QVERIFY2(grey(rear->color), qPrintable(rear->color.name()));
	QVERIFY(faceOf(live, "propeller_front_left") && faceOf(live, "propeller_rear_left"));

	for (const auto &f : Projection(0, 0, 0, VIEW).faces(false)) { QVERIFY2(grey(f.color), qPrintable(f.part + " " + f.color.name())); }
}

void TestAttitudeView::everythingInsideTheViewAtAnySize()
{
	for (const QSizeF &size : {QSizeF(200, 150), QSizeF(400, 300), QSizeF(800, 600), QSizeF(300, 600), QSizeF(900, 300)}) {
		const double k = std::min(size.width() / (2 * Projection::HALF_WIDTH_M), size.height() / (2 * Projection::HALF_HEIGHT_M));
		const QRectF view(QPointF(0, 0), size);

		for (double roll : {-60.0, -30.0, 0.0, 30.0, 60.0}) {
			for (double pitch : {-60.0, -30.0, 0.0, 30.0, 60.0}) {
				for (double yaw : {0.0, 77.0, 200.0}) {
					const Projection p(roll, pitch, yaw, size);
					QVERIFY(std::abs(p.scale() - k) < 1e-9);

					for (const auto &f : p.faces(true)) {
						for (const auto &c : f.corners) {
							QVERIFY2(view.contains(c), qPrintable(QStringLiteral("%1 x %2, %3 %4 %5: %6 at %7").arg(size.width()).arg(size.height())
							                                       .arg(roll).arg(pitch).arg(yaw).arg(f.part, text(c))));
						}
					}

					for (int b = 0; b < 360; b += 90) { QVERIFY(view.contains(p.onRing(b, Projection::LABEL_RADIUS_M))); }
				}
			}
		}
	}

	// twice the size, twice the drone
	const QPointF small = Projection(0, 0, 0, QSizeF(200, 150)).onScreen(partPoint("motor_front_right"));
	const QPointF big = Projection(0, 0, 0, QSizeF(400, 300)).onScreen(partPoint("motor_front_right"));
	QVERIFY(std::abs((big.x() - 200) - 2 * (small.x() - 100)) < 1e-6 && std::abs((big.y() - 150) - 2 * (small.y() - 75)) < 1e-6);
}

void TestAttitudeView::aNewPictureOnlyForANewAttitude()
{
	AttitudeView3D v;
	v.setSize(QSizeF(400, 300));
	const int start = v.redrawRequests();
	QSignalSpy asked(&v, &AttitudeView3D::redrawRequestsChanged);
	v.setAttitude(QVector3D(20, -10, 135));
	QCOMPARE(v.redrawRequests(), start + 1);
	v.setAttitude(QVector3D(20, -10, 135)); // the same attitude again (a summary repeated): no new picture
	QCOMPARE(v.redrawRequests(), start + 1);
	v.setLive(true);
	QCOMPARE(v.redrawRequests(), start + 2);
	v.setLive(true);
	QCOMPARE(v.redrawRequests(), start + 2);
	v.setSize(QSizeF(400, 300));
	QCOMPARE(v.redrawRequests(), start + 2);
	v.setSize(QSizeF(500, 300)); // the card was made larger
	QCOMPARE(v.redrawRequests(), start + 3);
	v.setAttitude(QVector3D(20.5f, -10, 135));
	QCOMPARE(v.redrawRequests(), start + 4);
	QCOMPARE(asked.count(), 4);
}

void TestAttitudeView::theItemShowsWhatTheProjectionSays()
{
	AttitudeView3D v;
	v.setSize(VIEW);
	v.setAttitude(QVector3D(30, 0, 0));
	QVERIFY2(near(v.partOnScreen("motor_front_right"), 215.178, 114.533), qPrintable(text(v.partOnScreen("motor_front_right"))));
	v.setAttitude(QVector3D(20, -10, 135));
	QVERIFY2(near(v.ringOnScreen(0), 165.344, 262.449), qPrintable(text(v.ringOnScreen(0))));
	QVERIFY(QRectF(QPointF(0, 0), VIEW).contains(v.drawnBounds()));
	QVERIFY(v.drawnBounds().width() > 0.5 * VIEW.width());
}

QTEST_MAIN(TestAttitudeView)
#include "test_attitude_view.moc"
