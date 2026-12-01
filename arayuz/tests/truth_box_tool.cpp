// The purple ground truth box in a full-size picture (task group 12; r5's "Testin sınamadığı": the sample kamera.mkv is
// 64 × 36, so the boxes, in 2304 × 1296 pixels, fell outside it and no scenario looked at where the box is drawn).
//
//   truth_box_tool make <records folder>
//       a trial folder <records folder>/denemeler/<the sample trial's name>: the sample's files, and a kamera.mkv made
//       now at the sim camera's size (2304 × 1296, 48 frames of grey 128, H.264 with GStreamer's openh264enc). The video
//       is made in the build folder at test time and deleted by the test's cleanup: it never goes into the repository
//       (rule 9). Prints how long it took and how big it is.
//   truth_box_tool check <shot.png> <u0> <v0> <u1> <v1>
//       in a window picture taken by the scenario: the video's place (its grey pixels, found in the picture itself,
//       not asked of the interface) and the purple dashed box on the box (u0, v0)–(u1, v1) given in full-size pixels.
//       Control: the same check on the box moved by CONTROL_SHIFT window pixels must fail, else the check could not
//       tell a misplaced box from a right one.
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QRectF>

#include <gst/gst.h>

#include <algorithm>
#include <cstdio>
#include <cmath>
#include <cstdlib>

namespace
{
constexpr int FULL_W = 2304, FULL_H = 1296; // [px] the sim camera (m06 x500_kamera_35)
constexpr int GREY = 128;                   // the video's colour: no part of the interface draws it in a large area
constexpr int GREY_TOLERANCE = 10;
constexpr int SEARCH = 3;                   // [window px] how far from the expected line a purple pixel may be
constexpr double EDGE_HIT = 0.5;            // the dash is 6 on, 4 off: 60 % of an edge is drawn
constexpr double CONTROL_SHIFT = 12;        // [window px] the moved box of the control, right and down
const char *TRIAL = "2026-11-28_02-11-31_tam_deneme";

bool isGrey(QRgb c)
{
	return std::abs(qRed(c) - GREY) <= GREY_TOLERANCE && std::abs(qGreen(c) - GREY) <= GREY_TOLERANCE
	       && std::abs(qBlue(c) - GREY) <= GREY_TOLERANCE;
}

// CameraPanel's #c58cff, also half blended with the grey under it: blue above red above green (grey has none)
bool isPurple(QRgb c)
{
	return qBlue(c) - qGreen(c) >= 35 && qRed(c) - qGreen(c) >= 20;
}

int make(const QString &records)
{
	const QString source = QStringLiteral(AF_TEST_DATA) + "/kayitlar/denemeler/" + TRIAL;
	const QString trial = records + "/denemeler/" + TRIAL;

	if (!QDir().mkpath(trial)) { fprintf(stderr, "klasör açılamadı: %s\n", qPrintable(trial)); return 2; }

	for (const QString &f : QDir(source).entryList(QDir::Files)) {
		if (f == "kamera.mkv") { continue; }

		QFile::remove(trial + "/" + f);

		if (!QFile::copy(source + "/" + f, trial + "/" + f)) { fprintf(stderr, "kopyalanamadı: %s\n", qPrintable(f)); return 2; }
	}

	QElapsedTimer clock;
	clock.start();
	gst_init(nullptr, nullptr);
	const QString video = trial + "/kamera.mkv";
	const QString line = QStringLiteral("videotestsrc num-buffers=48 pattern=solid-color foreground-color=0xff%1%1%1 ! "
					    "video/x-raw,format=I420,width=%2,height=%3,framerate=30/1 ! openh264enc ! h264parse ! "
					    "matroskamux ! filesink location=\"%4\"").arg(GREY, 2, 16, QChar('0')).arg(FULL_W).arg(FULL_H).arg(video);
	GError *error = nullptr;
	GstElement *pipeline = gst_parse_launch(line.toUtf8().constData(), &error);

	if (!pipeline) {
		fprintf(stderr, "GStreamer: %s\n", error ? error->message : "?");
		g_clear_error(&error);
		return 2;
	}

	gst_element_set_state(pipeline, GST_STATE_PLAYING);
	GstBus *bus = gst_element_get_bus(pipeline);
	GstMessage *end = gst_bus_timed_pop_filtered(bus, 60 * GST_SECOND, GstMessageType(GST_MESSAGE_EOS | GST_MESSAGE_ERROR));
	const bool ok = end && GST_MESSAGE_TYPE(end) == GST_MESSAGE_EOS;

	if (end && !ok) {
		GError *why = nullptr;
		gst_message_parse_error(end, &why, nullptr);
		fprintf(stderr, "video yazılamadı: %s\n", why ? why->message : "?");
		g_clear_error(&why);
	}

	if (end) { gst_message_unref(end); }

	gst_object_unref(bus);
	gst_element_set_state(pipeline, GST_STATE_NULL);
	gst_object_unref(pipeline);

	if (!ok) { return 2; }

	printf("video: %s, %d × %d, 48 kare, %lld bayt, %lld ms'de yazıldı\n", qPrintable(video), FULL_W, FULL_H,
	       QFileInfo(video).size(), clock.elapsed());
	return 0;
}

// the share of an edge's length that has a purple pixel within SEARCH of it; the corners' 4 px left out
double edgeHits(const QImage &img, double x0, double y0, double x1, double y1)
{
	const bool across = std::abs(x1 - x0) > std::abs(y1 - y0);
	const double length = across ? x1 - x0 : y1 - y0;
	int hit = 0, all = 0;

	for (double s = 4; s <= length - 4; s += 1) {
		const int x = int(std::lround(across ? x0 + s : x0)), y = int(std::lround(across ? y0 : y0 + s));
		bool found = false;

		for (int d = -SEARCH; d <= SEARCH && !found; d++) {
			const int px = across ? x : x + d, py = across ? y + d : y;
			found = img.valid(px, py) && isPurple(img.pixel(px, py));
		}

		hit += found;
		all++;
	}

	return all > 0 ? double(hit) / all : 0;
}

struct Edges {
	double top, bottom, left, right;
	bool all(double at) const { return top >= at && bottom >= at && left >= at && right >= at; }
};

Edges edgesOf(const QImage &img, const QRectF &r)
{
	return {edgeHits(img, r.left(), r.top(), r.right(), r.top()), edgeHits(img, r.left(), r.bottom(), r.right(), r.bottom()),
		edgeHits(img, r.left(), r.top(), r.left(), r.bottom()), edgeHits(img, r.right(), r.top(), r.right(), r.bottom())};
}

int check(const QString &shot, double u0, double v0, double u1, double v1)
{
	const QImage img = QImage(shot).convertToFormat(QImage::Format_RGB32);

	if (img.isNull()) { fprintf(stderr, "resim okunamadı: %s\n", qPrintable(shot)); return 2; }

	// the video's place: the rows and columns that are mostly its grey (the panel's labels cover a little of it)
	QVector<int> rows(img.height()), cols(img.width());

	for (int y = 0; y < img.height(); y++) {
		for (int x = 0; x < img.width(); x++) {
			if (isGrey(img.pixel(x, y))) { rows[y]++; cols[x]++; }
		}
	}

	const int rowMax = *std::max_element(rows.begin(), rows.end()), colMax = *std::max_element(cols.begin(), cols.end());
	int top = -1, bottom = -1, left = -1, right = -1;

	for (int y = 0; y < rows.size(); y++) { if (rows[y] > rowMax / 2) { if (top < 0) { top = y; } bottom = y; } }

	for (int x = 0; x < cols.size(); x++) { if (cols[x] > colMax / 2) { if (left < 0) { left = x; } right = x; } }

	if (rowMax < 200 || top < 0 || left < 0) {
		printf("BAŞARISIZ: resimde videonun gri karesi yok (en dolu satırda %d gri piksel)\n", rowMax);
		return 1;
	}

	const QRectF area(left, top, right - left + 1, bottom - top + 1);
	const double ratio = area.width() / area.height();
	printf("video resimde: x %d, y %d, %d × %d (en / boy %.4f; 2304 / 1296 = %.4f)\n", left, top, int(area.width()),
	       int(area.height()), ratio, double(FULL_W) / FULL_H);
	int failures = 0;

	if (std::abs(ratio - double(FULL_W) / FULL_H) > 0.01) {
		printf("BAŞARISIZ: videonun en / boy oranı 2304 / 1296 değil\n");
		failures++;
	}

	const double sx = area.width() / FULL_W, sy = area.height() / FULL_H;
	const QRectF box(area.x() + u0 * sx, area.y() + v0 * sy, (u1 - u0) * sx, (v1 - v0) * sy);
	const Edges e = edgesOf(img, box);
	printf("beklenen kutu (pencere pikseli): x %.1f, y %.1f, %.1f × %.1f; kenarlarda mor: üst %.0f %%, alt %.0f %%, sol %.0f %%, sağ %.0f %%\n",
	       box.x(), box.y(), box.width(), box.height(), e.top * 100, e.bottom * 100, e.left * 100, e.right * 100);

	if (e.all(EDGE_HIT)) { printf("geçti: mor kesik kutu, kaydın kutusunun resimdeki yerinde\n"); }
	else { printf("BAŞARISIZ: mor kutu beklenen yerde değil (dört kenarda da en az %.0f %% olmalı)\n", EDGE_HIT * 100); failures++; }

	// nothing purple elsewhere in the video but the box's own label under it ("◆ ground truth", 11 px bold)
	const QRectF band = box.adjusted(-SEARCH - 1, -SEARCH - 1, SEARCH + 1, SEARCH + 1);
	const QRectF label(box.x() - 2, box.bottom(), 120, 20);
	int stray = 0;

	for (int y = int(area.top()); y <= int(area.bottom()); y++) {
		for (int x = int(area.left()); x <= int(area.right()); x++) {
			const QPointF p(x, y);
			const bool onBox = band.contains(p) && !box.adjusted(SEARCH + 1, SEARCH + 1, -SEARCH - 1, -SEARCH - 1).contains(p);

			if (!onBox && !label.contains(p) && isPurple(img.pixel(x, y))) { stray++; }
		}
	}

	if (stray <= 20) { printf("geçti: videonun başka yerinde mor yok (%d piksel)\n", stray); }
	else { printf("BAŞARISIZ: videoda kutunun dışında %d mor piksel (başka bir kutu ya da kaymış bir çizim)\n", stray); failures++; }

	const Edges moved = edgesOf(img, box.translated(CONTROL_SHIFT, CONTROL_SHIFT));
	printf("kontrol: %.0f px sağa ve aşağı kaymış kutu: üst %.0f %%, alt %.0f %%, sol %.0f %%, sağ %.0f %%\n", CONTROL_SHIFT,
	       moved.top * 100, moved.bottom * 100, moved.left * 100, moved.right * 100);

	if (!moved.all(EDGE_HIT)) { printf("geçti: kontrol: kaymış kutu reddedildi\n"); }
	else { printf("BAŞARISIZ: kontrol: kaymış kutu da geçti, denetim yerini ayırt edemiyor\n"); failures++; }

	return failures == 0 ? 0 : 1;
}
}

int main(int argc, char **argv)
{
	QCoreApplication app(argc, argv);
	const QStringList a = app.arguments();

	if (a.size() == 3 && a[1] == "make") { return make(a[2]); }

	if (a.size() == 7 && a[1] == "check") { return check(a[2], a[3].toDouble(), a[4].toDouble(), a[5].toDouble(), a[6].toDouble()); }

	fprintf(stderr, "kullanım: truth_box_tool make <kayıt klasörü> | check <resim.png> <u0> <v0> <u1> <v1>\n");
	return 2;
}
