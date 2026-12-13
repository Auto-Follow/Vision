// The drone's attitude in 3D (Ahmet: "dronun anlık olarak sürekli olarak o anki canlı 3 boyutlu görüntüsünü ...
// attitude'unu görmek istiyorum"): an X500 V2 drawn in software with the Qt the interface already has (no Qt 3D, no
// Qt Quick 3D: neither is in tez/env/VERSIONS.md). Four arms in an X (the front two red, the rear two grey, as the
// red front of QGC's and Mission Planner's drone symbols), a motor and a propeller disc at the end of each, the body
// with the white arrow of the flight controller pointing forward, the camera under the nose, the GPS mast at the back
// (the real X500 V2: the Pixhawk's arrow and the camera to the front, the GPS mast behind) and the two skids.
//
// The view is a chase camera: it stays behind the drone (30° to its left, 25° above it), so the roll and the pitch are
// always seen the same way, as in the attitude indicator (right wing down is the right side down; nose up is the
// front up). The heading is read off a compass ring on the ground under the drone (level, N red, E S W and a mark
// every 30°) that turns as the drone yaws, with the heading in degrees under it. A camera fixed to the world would turn
// the drone with the yaw instead: facing the viewer, a right roll would look like a left one.
//
// Rotation as PX4's (FRD body against NED, Z-Y-X: yaw, then pitch, then roll); seen from the heading frame the yaw
// only turns the ring. Perspective projection; faces turned away are left out, the others drawn far to near
// (painter's algorithm) and shaded by a light fixed to the view (ambient + Lambert). Without PX4's attitude (live
// false) everything is grey.
//
// Cheap to redraw: AttitudeView3D asks for a new picture only when its attitude, live or size changes (one setter
// per new ATTITUDE: the attitude is one value), never on a timer; about 70 faces after culling, painted with QPainter.
#pragma once

#include <QColor>
#include <QPointF>
#include <QPolygonF>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QVector>
#include <QVector3D>

#include <atomic>

namespace attitude3d
{
struct Point {
	double x{0}, y{0}, z{0}; // [m]
};

// one face as drawn: its corners on screen [px], its shaded colour, its depth along the view [m]
struct Face {
	QPolygonF corners;
	QColor color;
	double depth{0};
	QString part;       // "arm_front_right", "propeller_rear_left", "body", "camera", ...
	bool outline{false}; // drawn with a thin darker edge (the propellers' discs)
};

// a named point of the drone, FRD [m]: "motor_front_right", "motor_front_left", "motor_rear_right",
// "motor_rear_left" (the middles of the motors), "camera", "gps"; (0, 0, 0) for another name
Point partPoint(const QString &part);

class Projection
{
public:
	static constexpr double VIEW_AZIMUTH_DEG = 30;    // the camera behind the drone, this much to its left
	static constexpr double VIEW_ELEVATION_DEG = 25;  // and this much above it
	static constexpr double VIEW_DISTANCE_M = 2.2;    // from the point it looks at
	static constexpr double VIEW_TARGET_DOWN_M = 0.10; // the point it looks at: this far under the drone's middle
	static constexpr double RING_RADIUS_M = 0.42;     // the compass ring, level under the drone ...
	static constexpr double RING_DOWN_M = 0.30;       // ... this far under its middle
	static constexpr double LABEL_RADIUS_M = 0.50;    // N, E, S, W
	// half the width and half the height the view keeps for the drone and the ring, in metres at the target: the
	// farthest propeller rim at roll and pitch up to ±60° (0.39, 0.49 up) and the ring's labels (0.49, 0.47 down),
	// with room for the labels' text
	static constexpr double HALF_WIDTH_M = 0.56;
	static constexpr double HALF_HEIGHT_M = 0.54;

	// roll, pitch, yaw [deg] (PX4's: right wing down, nose up, clockwise from north positive); the view's size [px]
	Projection(double rollDeg, double pitchDeg, double yawDeg, const QSizeF &size);

	double scale() const { return _k; }                     // px per metre at the target's depth
	QPointF onScreen(const Point &body) const;              // a point of the drone (FRD [m])
	double depthOf(const Point &body) const;                // [m] along the view
	QPointF onRing(double bearingDeg, double radiusM) const; // a point of the ground under the drone, bearing from north
	// the drone's faces, far to near, those turned away left out, shaded; grey when not live
	QVector<Face> faces(bool live) const;

private:
	Point toHeading(const Point &body) const;   // the attitude without the yaw
	QPointF project(const Point &heading) const;
	double depth(const Point &heading) const;

	double _yaw{0};
	double _r[3][3]{};                          // body -> heading frame
	double _w{0}, _h{0}, _k{1};
	Point _camera, _forward, _right, _up;
};
}

class AttitudeView3D : public QQuickPaintedItem
{
	Q_OBJECT
	// roll, pitch, yaw [deg] in one value: one new ATTITUDE is one setter call and at most one picture
	Q_PROPERTY(QVector3D attitude READ attitude WRITE setAttitude NOTIFY attitudeChanged)
	Q_PROPERTY(bool live READ live WRITE setLive NOTIFY liveChanged)
	// how many times a new picture was asked for (attitude, live or size changed); a test reads it
	Q_PROPERTY(int redrawRequests READ redrawRequests NOTIFY redrawRequestsChanged)

public:
	explicit AttitudeView3D(QQuickItem *parent = nullptr);

	QVector3D attitude() const { return _attitude; }
	void setAttitude(const QVector3D &attitude);
	bool live() const { return _live; }
	void setLive(bool live);
	int redrawRequests() const { return _redrawRequests; }

	Q_INVOKABLE int paintCount() const { return _paints.load(); }      // pictures painted (scene graph's thread)
	// pictures painted since the attitude, live or size last changed: 1 once the new picture is up, and it stays 1
	// while nothing changes (a test reads it)
	Q_INVOKABLE int paintsSinceChange() const { return _paintsSinceChange.load(); }
	Q_INVOKABLE QPointF partOnScreen(const QString &part) const;        // in the item's coordinates
	Q_INVOKABLE QPointF ringOnScreen(double bearingDeg) const;          // the ring's point at this bearing
	Q_INVOKABLE QRectF drawnBounds() const;                             // every corner of the drone and the ring's labels

	void paint(QPainter *painter) override;

signals:
	void attitudeChanged();
	void liveChanged();
	void redrawRequestsChanged();

protected:
	void geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry) override;

private:
	void redraw();
	attitude3d::Projection projection() const;

	QVector3D _attitude;
	bool _live{false};
	int _redrawRequests{0};
	std::atomic<int> _paints{0}, _paintsSinceChange{0};
};
