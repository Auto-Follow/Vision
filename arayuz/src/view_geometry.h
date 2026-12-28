// The small sums of the camera panel, the numbers and the top view, kept out of QML so they can be tested:
//  - badge: KADRAJDA / KISMEN / KAYIP from the share of the person inside the picture (sim_kutu_paylas, spec 4) and
//    the edge it left by;
//  - boxInView: a box in full-size camera pixels (2304 x 1296) placed on the picture's area in the panel (boxOnPicture:
//    only its part on the picture, the edges the picture cuts open);
//  - estimate (real flight, "tahmin"): the Vision chain's direction (body FRD unit vector, the camera's tilt inside it)
//    turned level with PX4's roll and pitch, down to flat ground at the target point's height.
// Assumption (update when m03/m05 are written): flat ground, the target point 0.86 m above it (like AF_TGT_HGT).
#pragma once

#include <QObject>
#include <QRectF>
#include <QVariantList>
#include <QVariantMap>

class ViewGeometry : public QObject
{
	Q_OBJECT

public:
	using QObject::QObject;

	static constexpr double FULL_SEEN = 0.99;   // KADRAJDA at or above this share
	static constexpr double PARTLY_SEEN = 0.5;  // KISMEN at or above: sim_yon_paylas's "target there" rule
	static constexpr double TARGET_HEIGHT = 0.86; // [m] the target point above the ground

	// box: [u_min, v_min, u_max, v_max, visible] (sim_kutu_paylas, not cut to the picture) or [] (behind the camera).
	// Returns {state: "KADRAJDA" | "KISMEN" | "KAYIP", edge: "sol" | "sağ" | "üst" | "alt" | "arka" | "", visible}.
	Q_INVOKABLE static QVariantMap badge(const QVariantList &box, double width, double height);
	// the same badge from a recorded visible share (a playback, spec 8b: gercek_degerler.csv; the edge is not known)
	Q_INVOKABLE static QVariantMap badgeOfShare(double visible);

	// [u0, v0, u1, v1, ...] in a picture of srcWidth x srcHeight -> the rectangle on area (the picture's place)
	Q_INVOKABLE static QRectF boxInView(const QVariantList &box, double srcWidth, double srcHeight, const QRectF &area);
	// the same box as drawn: only its part on the picture, and which of its edges are its own. An edge the
	// picture's edge cuts is left open, so the picture's edge is not taken for where the person ends: the chain cuts its
	// boxes to the picture (they end at exactly 0 / the width / the height: yolo_cikti, kutu_kirp), the ground truth box
	// may reach beyond it. {rect: the part on area (a null rectangle when none of it is there), top, bottom, left, right:
	// true = that edge is drawn}
	Q_INVOKABLE static QVariantMap boxOnPicture(const QVariantList &box, double srcWidth, double srcHeight, const QRectF &area);
	// where a box's label (width x height) goes: above the box (below: under it) from its left edge; no room there: inside
	// the box at that edge; never beyond area, the picture's place, as far as the label fits it
	Q_INVOKABLE static QPointF labelPlace(const QRectF &box, double width, double height, const QRectF &area, bool below);
	static constexpr double CUT_PX = 0.5;     // [px of the full-size picture] an edge this near the picture's or beyond is cut

	// direction [x, y, z] body FRD, roll and pitch [rad], altitude [m] above the ground ->
	// {valid, ahead, right [m], ground [m], camera [m] straight line, bearing [deg, + right], down [deg below level]}
	Q_INVOKABLE static QVariantMap estimate(const QVariantList &direction, double roll, double pitch, double altitude,
						double targetHeight = TARGET_HEIGHT);

	// a box in full-size pixels -> the model's input pixels ("modelin gördüğü kare": the frame shrunk by scale and moved
	// by offset into the network's input, m08's model card)
	Q_INVOKABLE static QRectF toModelInput(const QVariantList &box, double scale, double offsetX, double offsetY);

	// direction [x, y, z] body FRD -> where it points in the picture of width x height [px] (camera hfov [deg],
	// tilted tilt [deg] down, no roll; the same model as the guides' rings): {valid, u, v} in full-size pixels;
	// valid false when it points behind the camera. A live comparison's "A | B" marks Pikselden yön's two outputs.
	Q_INVOKABLE static QVariantMap pixelOf(const QVariantList &direction, double width, double height, double hfovDeg,
					       double tiltDeg);

	// the box's nearest distance to an edge of the picture [px], negative when it reaches beyond
	Q_INVOKABLE static double edgeMargin(const QVariantList &box, double width, double height);
};
