// Draws the newest camera frame as one texture, fitted into the item with its aspect ratio kept (black bars).
// The frame is taken from CameraSource during the scene graph sync; nothing is copied on the window thread.
// split (a live comparison's "A | B", spec 14d): the same texture drawn twice side by side, uploaded once.
#pragma once

#include <QQuickItem>

class CameraSource;
class Metrics;

class CameraItem : public QQuickItem
{
	Q_OBJECT
	Q_PROPERTY(QRectF imageArea READ imageArea NOTIFY imageAreaChanged) // where the picture is, item coords
	Q_PROPERTY(QRectF secondArea READ secondArea NOTIFY imageAreaChanged) // split: the right copy's place, else empty
	Q_PROPERTY(bool split READ split WRITE setSplit NOTIFY splitChanged)

public:
	CameraItem();
	static void setup(CameraSource *src, Metrics *metrics);
	QRectF imageArea() const { return _area; }
	QRectF secondArea() const { return _second; }
	bool split() const { return _split; }
	void setSplit(bool split);
	static constexpr double SPLIT_GAP = 6; // [px] between the two copies
	// where the picture of imageSize goes in an item of itemSize: one copy, or two side by side (left, right)
	static QRectF fitted(const QSizeF &itemSize, const QSize &imageSize, bool split, bool right);

signals:
	void imageAreaChanged();
	void splitChanged();

protected:
	QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;
	void itemChange(ItemChange change, const ItemChangeData &buf) override;

private:
	static CameraSource *_source;
	static Metrics *_metrics;
	quint64 _shown{0};
	QSize _imageSize;
	QRectF _area, _second;
	bool _split{false};
};
