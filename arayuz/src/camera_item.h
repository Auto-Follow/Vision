// Draws the newest camera frame as one texture, fitted into the item with its aspect ratio kept (black bars).
// The frame is taken from CameraSource during the scene graph sync; nothing is copied on the window thread.
#pragma once

#include <QQuickItem>

class CameraSource;
class Metrics;

class CameraItem : public QQuickItem
{
	Q_OBJECT
	Q_PROPERTY(QRectF imageArea READ imageArea NOTIFY imageAreaChanged) // where the picture is, item coords

public:
	CameraItem();
	static void setup(CameraSource *src, Metrics *metrics);
	QRectF imageArea() const { return _area; }

signals:
	void imageAreaChanged();

protected:
	QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;
	void itemChange(ItemChange change, const ItemChangeData &buf) override;

private:
	static CameraSource *_source;
	static Metrics *_metrics;
	quint64 _shown{0};
	QSize _imageSize;
	QRectF _area;
};
