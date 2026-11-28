#include "camera_image_provider.h"

#include "camera_source.h"

CameraImageProvider::CameraImageProvider(CameraSource *camera) : QQuickImageProvider(QQuickImageProvider::Image), _camera(camera)
{
}

QImage CameraImageProvider::requestImage(const QString &, QSize *size, const QSize &requestedSize)
{
	QImage image = _camera->newest().image; // thread safe; the matched frame while matching is on

	if (image.isNull()) {
		image = QImage(16, 9, QImage::Format_RGBX8888);
		image.fill(Qt::black);
	}

	if (requestedSize.isValid() && !requestedSize.isEmpty()) {
		image = image.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
	}

	if (size) { *size = image.size(); }

	return image;
}
