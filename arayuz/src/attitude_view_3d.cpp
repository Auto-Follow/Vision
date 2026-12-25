#include "attitude_view_3d.h"

#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QPen>

#include <algorithm>
#include <cmath>

namespace attitude3d
{
namespace
{
constexpr double PI = 3.14159265358979323846;
double rad(double deg) { return deg * PI / 180.0; }

Point add(const Point &a, const Point &b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Point sub(const Point &a, const Point &b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Point mul(const Point &a, double k) { return {a.x * k, a.y * k, a.z * k}; }
double dot(const Point &a, const Point &b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Point cross(const Point &a, const Point &b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
Point unit(const Point &a)
{
	const double n = std::sqrt(dot(a, a));
	return n > 0 ? mul(a, 1 / n) : a;
}

// The X500 V2 (Holybro's drawing and the frame on the desk; FRD [m], the middle of the body at 0): a 500 mm wheelbase,
// 10" propellers, the arms at the top of the body, the skids 20 cm under it
constexpr double MOTOR_R = 0.25;                                          // motor axis from the middle
constexpr double ARM_FROM = 0.05, ARM_HALF = 0.011, ARM_TOP = -0.021, ARM_BOTTOM = 0.001;
constexpr double MOTOR_RADIUS = 0.022, MOTOR_TOP = -0.05, MOTOR_BOTTOM = ARM_TOP;
constexpr double PROP_RADIUS = 0.127, PROP_Z = -0.055;
constexpr double BODY_X = 0.075, BODY_Y = 0.06, BODY_TOP = -0.03, BODY_BOTTOM = 0.03;
constexpr double SKID_Y = 0.12, SKID_Z = 0.20, SKID_X = 0.13, SKID_HALF = 0.008, LEG_X = 0.05, LEG_HALF = 0.006;
constexpr int MOTOR_SIDES = 8, PROP_SIDES = 20, GPS_SIDES = 8;
// drawn a little later than their middle's depth says: a disc over its motor, the arrow on the body's top
constexpr double PROP_DEPTH_BIAS = 0.03, ARROW_DEPTH_BIAS = 0.01;

const QColor BODY("#6b6f75"), ARM_FRONT("#e53935"), ARM_REAR("#8d8d8d"), MOTOR("#b0b0b0"), LEG("#9a9a9a");
const QColor CAMERA("#3c3c3c"), LENS("#4fc3f7"), GPS_PUCK("#dcdcdc"), ARROW("#ffffff");
const QColor PROP_FRONT(229, 57, 53, 80), PROP_REAR(205, 205, 205, 64);

struct ModelFace {
	QVector<Point> corners;
	Point normal;           // outward, FRD
	QColor color;
	QString part;
	bool twoSided{false};   // a propeller disc: seen from both sides, never left out
	bool outline{false};
	double bias{0};
};

// a box around the segment from p0 to p1 (its faces' normals outward): half sides h and hz across it, hz along the
// part of across that is square to the segment; the face at p1 may have a name and a colour of its own
void beam(QVector<ModelFace> &m, const Point &p0, const Point &p1, const Point &across, double h, double hz,
          const QColor &color, const QString &part, const QString &endName = QString(), const QColor &endColor = QColor())
{
	const Point a = unit(sub(p1, p0));
	const Point b = unit(cross(across, a)), c = unit(cross(a, b)); // b and c across the beam
	auto corner = [&](const Point &p, double sb, double sc) { return add(p, add(mul(b, sb * h), mul(c, sc * hz))); };
	const Point mid = mul(add(p0, p1), 0.5);
	auto face = [&](QVector<Point> pts, const QColor &col, const QString &name) {
		ModelFace f;
		f.corners = pts;
		Point centre;

		for (const auto &p : pts) { centre = add(centre, mul(p, 1.0 / pts.size())); }

		Point n = unit(cross(sub(pts[1], pts[0]), sub(pts[2], pts[0])));

		if (dot(n, sub(centre, mid)) < 0) { n = mul(n, -1); }

		f.normal = n;
		f.color = col;
		f.part = name.isEmpty() ? part : name;
		m << f;
	};
	face({corner(p0, -1, -1), corner(p1, -1, -1), corner(p1, 1, -1), corner(p0, 1, -1)}, color, part);
	face({corner(p0, -1, 1), corner(p1, -1, 1), corner(p1, 1, 1), corner(p0, 1, 1)}, color, part);
	face({corner(p0, -1, -1), corner(p1, -1, -1), corner(p1, -1, 1), corner(p0, -1, 1)}, color, part);
	face({corner(p0, 1, -1), corner(p1, 1, -1), corner(p1, 1, 1), corner(p0, 1, 1)}, color, part);
	face({corner(p0, -1, -1), corner(p0, 1, -1), corner(p0, 1, 1), corner(p0, -1, 1)}, color, part);
	face({corner(p1, -1, -1), corner(p1, 1, -1), corner(p1, 1, 1), corner(p1, -1, 1)}, endColor.isValid() ? endColor : color,
	     endName.isEmpty() ? part : endName);
}

// an upright prism of n sides: the motors, the GPS puck
void cylinder(QVector<ModelFace> &m, double cx, double cy, double radius, double top, double bottom, int n, const QColor &color,
              const QString &part)
{
	QVector<Point> upper, lower;

	for (int i = 0; i < n; i++) {
		const double t = 2 * PI * (i + 0.5) / n;
		upper << Point{cx + radius * std::cos(t), cy + radius * std::sin(t), top};
		lower << Point{cx + radius * std::cos(t), cy + radius * std::sin(t), bottom};
	}

	ModelFace cap;
	cap.corners = upper;
	cap.normal = {0, 0, -1};
	cap.color = color;
	cap.part = part;
	m << cap;
	ModelFace base = cap;
	base.corners = lower;
	base.normal = {0, 0, 1};
	m << base;

	for (int i = 0; i < n; i++) {
		const int j = (i + 1) % n;
		const double t = 2 * PI * (i + 1) / n;
		ModelFace side;
		side.corners = {upper[i], upper[j], lower[j], lower[i]};
		side.normal = {std::cos(t), std::sin(t), 0};
		side.color = color;
		side.part = part;
		m << side;
	}
}

void disc(QVector<ModelFace> &m, double cx, double cy, double z, double radius, int n, const QColor &color, const QString &part)
{
	ModelFace f;

	for (int i = 0; i < n; i++) {
		const double t = 2 * PI * i / n;
		f.corners << Point{cx + radius * std::cos(t), cy + radius * std::sin(t), z};
	}

	f.normal = {0, 0, -1};
	f.color = color;
	f.part = part;
	f.twoSided = true;
	f.outline = true;
	f.bias = PROP_DEPTH_BIAS;
	m << f;
}

QVector<ModelFace> makeModel()
{
	QVector<ModelFace> m;
	// the body: a box, its faces named for the tests (top seen from above, bottom turned away)
	const Point lo{-BODY_X, -BODY_Y, BODY_TOP}, hi{BODY_X, BODY_Y, BODY_BOTTOM};
	auto bodyFace = [&](QVector<Point> pts, Point n, const QString &name) {
		ModelFace f;
		f.corners = pts;
		f.normal = n;
		f.color = BODY;
		f.part = name;
		m << f;
	};
	bodyFace({{lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, lo.z}}, {0, 0, -1}, "body_top");
	bodyFace({{lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}}, {0, 0, 1}, "body_bottom");
	bodyFace({{hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {hi.x, lo.y, hi.z}}, {1, 0, 0}, "body_front");
	bodyFace({{lo.x, lo.y, lo.z}, {lo.x, hi.y, lo.z}, {lo.x, hi.y, hi.z}, {lo.x, lo.y, hi.z}}, {-1, 0, 0}, "body_back");
	bodyFace({{lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}}, {0, 1, 0}, "body_right");
	bodyFace({{lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, lo.y, hi.z}, {lo.x, lo.y, hi.z}}, {0, -1, 0}, "body_left");
	// the flight controller's arrow on the top, pointing forward (white)
	ModelFace arrow;
	arrow.corners = {{0.06, 0, BODY_TOP - 0.0005}, {-0.025, 0.032, BODY_TOP - 0.0005}, {-0.01, 0, BODY_TOP - 0.0005},
	                 {-0.025, -0.032, BODY_TOP - 0.0005}};
	arrow.normal = {0, 0, -1};
	arrow.color = ARROW;
	arrow.part = "arrow";
	arrow.bias = ARROW_DEPTH_BIAS;
	m << arrow;

	// the four arms, motors and propellers: front two red (QGC's and Mission Planner's red front)
	const struct { double deg; const char *name; bool front; } corners[] = {
		{45, "front_right", true}, {-45, "front_left", true}, {135, "rear_right", false}, {-135, "rear_left", false}};

	for (const auto &c : corners) {
		const double cx = std::cos(rad(c.deg)), cy = std::sin(rad(c.deg));
		const double mz = (ARM_TOP + ARM_BOTTOM) / 2;
		const QColor arm = c.front ? ARM_FRONT : ARM_REAR;
		beam(m, {ARM_FROM * cx, ARM_FROM * cy, mz}, {MOTOR_R * cx, MOTOR_R * cy, mz}, {0, 0, 1}, ARM_HALF, (ARM_BOTTOM - ARM_TOP) / 2,
		     arm, QStringLiteral("arm_") + c.name);
		cylinder(m, MOTOR_R * cx, MOTOR_R * cy, MOTOR_RADIUS, MOTOR_TOP, MOTOR_BOTTOM, MOTOR_SIDES, MOTOR, QStringLiteral("motor_") + c.name);
		disc(m, MOTOR_R * cx, MOTOR_R * cy, PROP_Z, PROP_RADIUS, PROP_SIDES, c.front ? PROP_FRONT : PROP_REAR,
		     QStringLiteral("propeller_") + c.name);
	}

	// the landing gear: four struts out and down to two skids along the body
	for (int sx : {-1, 1}) {
		for (int sy : {-1, 1}) {
			beam(m, {sx * LEG_X, sy * 0.055, BODY_BOTTOM}, {sx * LEG_X, sy * SKID_Y, SKID_Z}, {1, 0, 0}, LEG_HALF, LEG_HALF, LEG,
			     QStringLiteral("leg"));
		}
	}

	for (int sy : {-1, 1}) {
		beam(m, {-SKID_X, sy * SKID_Y, SKID_Z}, {SKID_X, sy * SKID_Y, SKID_Z}, {0, 0, 1}, SKID_HALF, SKID_HALF, LEG,
		     sy > 0 ? QStringLiteral("skid_right") : QStringLiteral("skid_left"));
	}

	// the camera under the nose, its lens forward; the GPS mast at the back
	beam(m, {0.07, 0, 0.05}, {0.11, 0, 0.05}, {0, 0, 1}, 0.025, 0.02, CAMERA, "camera", "camera_lens", LENS);
	beam(m, {-0.06, 0, BODY_TOP}, {-0.06, 0, -0.13}, {1, 0, 0}, 0.005, 0.005, LEG, "gps_mast");
	cylinder(m, -0.06, 0, 0.035, -0.15, -0.13, GPS_SIDES, GPS_PUCK, "gps");
	return m;
}

const QVector<ModelFace> &model()
{
	static const QVector<ModelFace> m = makeModel();
	return m;
}

QColor greyOf(const QColor &c)
{
	const int g = int(qGray(c.rgb()) * 0.8);
	return QColor(g, g, g, c.alpha());
}
}

Point partPoint(const QString &part)
{
	const double c45 = MOTOR_R * std::cos(rad(45));
	const double mz = (MOTOR_TOP + MOTOR_BOTTOM) / 2;

	if (part == QLatin1String("motor_front_right")) { return {c45, c45, mz}; }
	if (part == QLatin1String("motor_front_left")) { return {c45, -c45, mz}; }
	if (part == QLatin1String("motor_rear_right")) { return {-c45, c45, mz}; }
	if (part == QLatin1String("motor_rear_left")) { return {-c45, -c45, mz}; }
	if (part == QLatin1String("camera")) { return {0.11, 0, 0.05}; }
	if (part == QLatin1String("gps")) { return {-0.06, 0, -0.14}; }

	return {};
}

Projection::Projection(double rollDeg, double pitchDeg, double yawDeg, const QSizeF &size)
	: _yaw(yawDeg), _w(size.width()), _h(size.height())
{
	const double cr = std::cos(rad(rollDeg)), sr = std::sin(rad(rollDeg));
	const double cp = std::cos(rad(pitchDeg)), sp = std::sin(rad(pitchDeg));
	// Ry(pitch) * Rx(roll): PX4's Z-Y-X without the yaw (seen from the heading frame)
	const double r[3][3] = {{cp, sp * sr, sp * cr}, {0, cr, -sr}, {-sp, cp * sr, cp * cr}};
	std::copy(&r[0][0], &r[0][0] + 9, &_r[0][0]);

	const double az = rad(VIEW_AZIMUTH_DEG), el = rad(VIEW_ELEVATION_DEG);
	const Point toCamera{-std::cos(el) * std::cos(az), -std::cos(el) * std::sin(az), -std::sin(el)};
	_camera = add(Point{0, 0, VIEW_TARGET_DOWN_M}, mul(toCamera, VIEW_DISTANCE_M));
	_forward = mul(toCamera, -1);
	_right = unit(cross(_forward, Point{0, 0, -1}));
	_up = cross(_right, _forward);
	_k = _w > 0 && _h > 0 ? std::min(_w / (2 * HALF_WIDTH_M), _h / (2 * HALF_HEIGHT_M)) : 0;
}

Point Projection::toHeading(const Point &p) const
{
	return {_r[0][0] * p.x + _r[0][1] * p.y + _r[0][2] * p.z, _r[1][0] * p.x + _r[1][1] * p.y + _r[1][2] * p.z,
	        _r[2][0] * p.x + _r[2][1] * p.y + _r[2][2] * p.z};
}

double Projection::depth(const Point &h) const { return dot(sub(h, _camera), _forward); }

QPointF Projection::project(const Point &h) const
{
	const Point v = sub(h, _camera);
	const double d = std::max(1e-6, dot(v, _forward));
	return {_w / 2 + _k * dot(v, _right) / d * VIEW_DISTANCE_M, _h / 2 - _k * dot(v, _up) / d * VIEW_DISTANCE_M};
}

QPointF Projection::onScreen(const Point &body) const { return project(toHeading(body)); }

double Projection::depthOf(const Point &body) const { return depth(toHeading(body)); }

QPointF Projection::onRing(double bearingDeg, double radiusM) const
{
	const double a = rad(bearingDeg - _yaw); // from the drone's heading, clockwise
	return project(Point{radiusM * std::cos(a), radiusM * std::sin(a), RING_DOWN_M});
}

QVector<Face> Projection::faces(bool live) const
{
	QVector<Face> out;

	if (_k <= 0) { return out; }

	// a light fixed to the view: from above, behind and to the left of the camera
	const Point light = unit(Point{-0.35, -0.45, -1.0});

	for (const auto &f : model()) {
		Face face;
		Point centre;
		double sum = 0;
		QVector<Point> corners;

		for (const auto &c : f.corners) {
			const Point h = toHeading(c);
			corners << h;
			centre = add(centre, mul(h, 1.0 / f.corners.size()));
			sum += depth(h);
		}

		const Point n = toHeading(f.normal);
		const double facing = dot(n, sub(_camera, centre));

		if (!f.twoSided && facing <= 0) { continue; } // turned away

		for (const auto &h : corners) { face.corners << project(h); }

		double lit = dot(n, light);

		if (f.twoSided) { lit = std::abs(lit); }

		const double shade = 0.55 + 0.45 * std::max(0.0, lit);
		const QColor base = live ? f.color : greyOf(f.color);
		face.color = QColor(std::min(255, int(base.red() * shade + 0.5)), std::min(255, int(base.green() * shade + 0.5)),
		                    std::min(255, int(base.blue() * shade + 0.5)), base.alpha());
		face.depth = sum / f.corners.size() - f.bias;
		face.part = f.part;
		face.outline = f.outline;
		out << face;
	}

	std::stable_sort(out.begin(), out.end(), [](const Face &a, const Face &b) { return a.depth > b.depth; });
	return out;
}
}

using attitude3d::Projection;

AttitudeView3D::AttitudeView3D(QQuickItem *parent) : QQuickPaintedItem(parent)
{
	setAntialiasing(true);
}

void AttitudeView3D::setAttitude(const QVector3D &attitude)
{
	if (attitude == _attitude) { return; }

	_attitude = attitude;
	emit attitudeChanged();
	redraw();
}

void AttitudeView3D::setLive(bool live)
{
	if (live == _live) { return; }

	_live = live;
	emit liveChanged();
	redraw();
}

void AttitudeView3D::geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry)
{
	QQuickPaintedItem::geometryChanged(newGeometry, oldGeometry);

	if (newGeometry.size() != oldGeometry.size()) { redraw(); }
}

void AttitudeView3D::redraw()
{
	_redrawRequests++;
	_paintsSinceChange = 0;
	emit redrawRequestsChanged();
	update();
}

Projection AttitudeView3D::projection() const
{
	return Projection(_attitude.x(), _attitude.y(), _attitude.z(), QSizeF(width(), height()));
}

QPointF AttitudeView3D::partOnScreen(const QString &part) const { return projection().onScreen(attitude3d::partPoint(part)); }

QPointF AttitudeView3D::ringOnScreen(double bearingDeg) const { return projection().onRing(bearingDeg, Projection::RING_RADIUS_M); }

QRectF AttitudeView3D::drawnBounds() const
{
	const Projection p = projection();
	QRectF r;
	auto take = [&r](const QRectF &a) { r = r.isNull() ? a : r.united(a); };

	for (const auto &f : p.faces(_live)) { take(f.corners.boundingRect()); }

	for (int b = 0; b < 360; b += 10) {
		const QPointF c = p.onRing(b, Projection::RING_RADIUS_M);
		take(QRectF(c, QSizeF(0, 0)));
	}

	for (int b = 0; b < 360; b += 90) { // the labels' text, about 8 px from its middle
		const QPointF c = p.onRing(b, Projection::LABEL_RADIUS_M);
		take(QRectF(c.x() - 8, c.y() - 8, 16, 16));
	}

	return r;
}

void AttitudeView3D::paint(QPainter *painter)
{
	_paints++;
	_paintsSinceChange++;
	const Projection p = projection();

	if (p.scale() <= 0) { return; }

	painter->setRenderHint(QPainter::Antialiasing, true);
	const QColor ink = _live ? QColor("#bfbfbf") : QColor("#8c8c8c");

	// the ground under the drone: the compass ring, a mark every 30°, N E S W (N red), the heading mark in front
	QPolygonF ring;

	for (int b = 0; b < 360; b += 5) { ring << p.onRing(b, Projection::RING_RADIUS_M); }

	painter->setPen(QPen(ink, 1.5));
	painter->setBrush(QColor(255, 255, 255, 14));
	painter->drawPolygon(ring);

	for (int b = 0; b < 360; b += 30) {
		const double inner = b % 90 == 0 ? Projection::RING_RADIUS_M - 0.04 : Projection::RING_RADIUS_M - 0.025;
		painter->setPen(QPen(b == 0 && _live ? QColor("#ff5252") : ink, b % 90 == 0 ? 2 : 1.2));
		painter->drawLine(p.onRing(b, inner), p.onRing(b, Projection::RING_RADIUS_M));
	}

	QFont font = painter->font();
	font.setPixelSize(14);
	font.setBold(true);
	painter->setFont(font);
	const QFontMetricsF metrics(font);
	const char *names[] = {"N", "E", "S", "W"};

	for (int i = 0; i < 4; i++) {
		const QPointF c = p.onRing(i * 90, Projection::LABEL_RADIUS_M);
		painter->setPen(i == 0 && _live ? QColor("#ff5252") : ink);
		const QString t = QString::fromLatin1(names[i]);
		painter->drawText(QPointF(c.x() - metrics.horizontalAdvance(t) / 2, c.y() + metrics.capHeight() / 2), t);
	}

	// the heading mark: a small triangle on the ring straight ahead of the drone (the ring turns under it)
	const double ahead = _attitude.z();
	const QPointF tip = p.onRing(ahead, Projection::RING_RADIUS_M + 0.035);
	const QPointF l = p.onRing(ahead - 5, Projection::RING_RADIUS_M), r = p.onRing(ahead + 5, Projection::RING_RADIUS_M);
	painter->setPen(Qt::NoPen);
	painter->setBrush(_live ? QColor("#ffffff") : ink);
	painter->drawPolygon(QPolygonF({tip, l, r}));

	// the drone, far to near
	for (const auto &f : p.faces(_live)) {
		painter->setBrush(f.color);

		if (f.outline) {
			QColor edge = f.color;
			edge.setAlpha(200);
			painter->setPen(QPen(edge, 1));
		} else {
			painter->setPen(QPen(f.color.darker(130), 0.6));
		}

		painter->drawPolygon(f.corners);
	}

	// the three angles, top left (QGC's names); the heading on a line of its own where one line is too narrow
	if (_live) {
		font.setPixelSize(13);
		font.setBold(false);
		painter->setFont(font);
		painter->setPen(QColor("#bfbfbf"));
		const int heading = (int(std::lround(_attitude.z())) % 360 + 360) % 360;
		const QFontMetricsF small(font);
		const QString tilt = QStringLiteral("Roll %1° · Pitch %2°").arg(std::lround(_attitude.x())).arg(std::lround(_attitude.y()));
		const QString turn = QStringLiteral("Heading %1°").arg(heading);
		const QString all = tilt + QStringLiteral(" · ") + turn;
		// the widest numbers decide, so that the line does not jump between one and two as the drone turns
		const bool one = small.horizontalAdvance(QStringLiteral("Roll -180° · Pitch -90° · Heading 360°")) <= width() - 8;
		painter->drawText(QPointF(4, 4 + small.ascent()), one ? all : tilt);

		if (!one) { painter->drawText(QPointF(4, 4 + small.ascent() + small.height()), turn); }
	}
}
