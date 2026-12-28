#include "view_geometry.h"

#include <algorithm>
#include <cmath>

QVariantMap ViewGeometry::badge(const QVariantList &box, double width, double height)
{
	if (box.size() < 5) { return {{"state", "KAYIP"}, {"edge", "arka"}, {"visible", 0.0}}; } // behind the camera

	const double u0 = box[0].toDouble(), v0 = box[1].toDouble(), u1 = box[2].toDouble(), v1 = box[3].toDouble();
	const double visible = std::clamp(box[4].toDouble(), 0.0, 1.0);
	QString state = visible >= FULL_SEEN ? "KADRAJDA" : visible >= PARTLY_SEEN ? "KISMEN" : "KAYIP";

	// the edge the box reaches beyond the most (the way the person went out)
	const double out[4] = {std::max(0.0, -u0), std::max(0.0, u1 - width), std::max(0.0, -v0), std::max(0.0, v1 - height)};
	static const char *names[4] = {"sol", "sağ", "üst", "alt"};
	const int most = int(std::max_element(out, out + 4) - out);
	const QString edge = state == "KADRAJDA" || out[most] <= 0 ? QString() : QString::fromUtf8(names[most]);
	return {{"state", state}, {"edge", edge}, {"visible", visible}};
}

QRectF ViewGeometry::boxInView(const QVariantList &box, double srcWidth, double srcHeight, const QRectF &area)
{
	if (box.size() < 4 || srcWidth <= 0 || srcHeight <= 0) { return QRectF(); }

	const double sx = area.width() / srcWidth, sy = area.height() / srcHeight;
	const double u0 = box[0].toDouble(), v0 = box[1].toDouble(), u1 = box[2].toDouble(), v1 = box[3].toDouble();
	return QRectF(area.x() + u0 * sx, area.y() + v0 * sy, (u1 - u0) * sx, (v1 - v0) * sy);
}

QVariantMap ViewGeometry::boxOnPicture(const QVariantList &box, double srcWidth, double srcHeight, const QRectF &area)
{
	const QRectF part = boxInView(box, srcWidth, srcHeight, area).intersected(area);

	if (!(part.width() > 0 && part.height() > 0)) {
		return {{"rect", QRectF()}, {"top", false}, {"bottom", false}, {"left", false}, {"right", false}};
	}

	const double u0 = box[0].toDouble(), v0 = box[1].toDouble(), u1 = box[2].toDouble(), v1 = box[3].toDouble();
	return {{"rect", part}, {"top", v0 > CUT_PX}, {"bottom", v1 < srcHeight - CUT_PX}, {"left", u0 > CUT_PX},
		{"right", u1 < srcWidth - CUT_PX}};
}

QPointF ViewGeometry::labelPlace(const QRectF &box, double width, double height, const QRectF &area, bool below)
{
	double y = below ? box.bottom() : box.top() - height;

	if (below && y + height > area.bottom()) { y = box.bottom() - height; }

	if (!below && y < area.top()) { y = box.top(); }

	return {std::max(area.left(), std::min(box.left(), area.right() - width)),
		std::max(area.top(), std::min(y, area.bottom() - height))};
}

QVariantMap ViewGeometry::estimate(const QVariantList &direction, double roll, double pitch, double altitude,
				   double targetHeight)
{
	if (direction.size() != 3) { return {{"valid", false}}; }

	const double x = direction[0].toDouble(), y = direction[1].toDouble(), z = direction[2].toDouble();
	// body -> level (heading kept): R = Ry(pitch) * Rx(roll), NED / FRD, z down
	const double cr = std::cos(roll), sr = std::sin(roll), cp = std::cos(pitch), sp = std::sin(pitch);
	const double y1 = cr * y - sr * z, z1 = sr * y + cr * z;
	const double lx = cp * x + sp * z1, ly = y1, lz = -sp * x + cp * z1;
	const double drop = altitude - targetHeight;

	if (!(lz > 1e-3) || !(drop > 0) || !std::isfinite(lx + ly + lz)) { return {{"valid", false}}; } // at or above level

	const double t = drop / lz;
	const double ahead = lx * t, right = ly * t, ground = std::hypot(ahead, right);
	return {{"valid", true}, {"ahead", ahead}, {"right", right}, {"ground", ground}, {"camera", std::hypot(ground, drop)},
		{"bearing", std::atan2(right, ahead) * 180 / M_PI}, {"down", std::atan2(drop, ground) * 180 / M_PI}};
}

QVariantMap ViewGeometry::pixelOf(const QVariantList &direction, double width, double height, double hfovDeg, double tiltDeg)
{
	if (direction.size() != 3 || width <= 0 || height <= 0) { return {{"valid", false}}; }

	const double x = direction[0].toDouble(), y = direction[1].toDouble(), z = direction[2].toDouble();
	const double tilt = tiltDeg * M_PI / 180, f = (width / 2) / std::tan(hfovDeg / 2 * M_PI / 180); // [px]
	const double forward = x * std::cos(tilt) + z * std::sin(tilt); // along the camera's axis
	const double down = -x * std::sin(tilt) + z * std::cos(tilt);   // down in the picture

	if (!(forward > 1e-6) || !std::isfinite(forward + down + y)) { return {{"valid", false}}; }

	return {{"valid", true}, {"u", width / 2 + f * y / forward}, {"v", height / 2 + f * down / forward}};
}

double ViewGeometry::edgeMargin(const QVariantList &box, double width, double height)
{
	if (box.size() < 4) { return -1; }

	return std::min({box[0].toDouble(), box[1].toDouble(), width - box[2].toDouble(), height - box[3].toDouble()});
}

QRectF ViewGeometry::toModelInput(const QVariantList &box, double scale, double offsetX, double offsetY)
{
	if (box.size() < 4 || scale <= 0) { return QRectF(); }

	const double u0 = box[0].toDouble(), v0 = box[1].toDouble(), u1 = box[2].toDouble(), v1 = box[3].toDouble();
	return QRectF(u0 * scale + offsetX, v0 * scale + offsetY, (u1 - u0) * scale, (v1 - v0) * scale);
}

QVariantMap ViewGeometry::badgeOfShare(double visible)
{
	const QString state = visible >= FULL_SEEN ? "KADRAJDA" : visible >= PARTLY_SEEN ? "KISMEN" : "KAYIP";
	return {{"state", state}, {"edge", QString()}, {"visible", visible}};
}
