// Test camera for measuring the interface without a simulation: publishes frames exactly like the sim's camera
// (gz.msgs.Image, RGB_INT8, 2304 x 1296, header stamp) on a gz-transport topic, and a clock (/world/<w>/clock) with the
// same time, at a given rate. The picture is the interface's sample frame with a bar moving across it, so every frame
// is different. Run it in a partition of its own (GZ_PARTITION) so nothing else sees it.
//   af_fake_camera <image topic> <clock topic> <frames/s> <seconds> <picture>
#include <QCoreApplication>
#include <QImage>
#include <QPainter>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>

#include <gz/msgs/clock.pb.h>
#include <gz/msgs/image.pb.h>
#include <gz/transport/Node.hh>

int main(int argc, char **argv)
{
	if (argc < 6) {
		fprintf(stderr, "kullanım: af_fake_camera <görüntü topic> <saat topic> <kare/sn> <saniye> <resim>\n");
		return 1;
	}

	const double rate = atof(argv[3]), seconds = atof(argv[4]); // [frames/s], [s]
	const QImage base = QImage(argv[5]).convertToFormat(QImage::Format_RGB888).scaled(2304, 1296);
	gz::transport::Node node;
	auto video = node.Advertise<gz::msgs::Image>(argv[1]);
	auto clock = node.Advertise<gz::msgs::Clock>(argv[2]);
	using namespace std::chrono;
	const auto start = steady_clock::now();
	auto next = start;
	int n = 0;

	while (duration<double>(steady_clock::now() - start).count() < seconds) {
		const double t = duration<double>(steady_clock::now() - start).count();
		QImage frame = base;
		QPainter painter(&frame);
		painter.fillRect(int(fmod(t * 600, 2304)), 0, 40, 1296, QColor(255, 255, 255, 120));
		painter.end();

		gz::msgs::Clock c;
		c.mutable_sim()->set_sec(int64_t(t));
		c.mutable_sim()->set_nsec(int32_t((t - int64_t(t)) * 1e9));
		clock.Publish(c);

		gz::msgs::Image m;
		m.mutable_header()->mutable_stamp()->CopyFrom(c.sim());
		m.set_width(2304);
		m.set_height(1296);
		m.set_step(2304 * 3);
		m.set_pixel_format_type(gz::msgs::PixelFormatType::RGB_INT8);

		for (int y = 0; y < 1296; y++) { m.mutable_data()->append(reinterpret_cast<const char *>(frame.constScanLine(y)), 2304 * 3); }

		video.Publish(m);
		n++;
		next += microseconds(int64_t(1e6 / rate));
		std::this_thread::sleep_until(next);
	}

	printf("af_fake_camera: %d kare gönderildi\n", n);
	return 0;
}
