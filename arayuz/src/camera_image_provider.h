// The camera's frame as a QML image ("image://kamera/<n>"): the frame the chain's boxes belong to while frame matching
// is on, else the newest one. Used by the small previews of a block's details (design r2: what went in, what the model
// saw); asked at most twice a second, so the copy costs nothing worth measuring.
#pragma once

#include <QQuickImageProvider>

class CameraSource;

class CameraImageProvider : public QQuickImageProvider
{
public:
	explicit CameraImageProvider(CameraSource *camera);
	QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
	CameraSource *_camera;
};
