#include "camera_item.h"

#include "camera_source.h"
#include "metrics.h"

#include <QQuickWindow>
#include <QSGSimpleRectNode>
#include <QSGSimpleTextureNode>

CameraSource *CameraItem::_source = nullptr;
Metrics *CameraItem::_metrics = nullptr;

CameraItem::CameraItem()
{
	setFlag(ItemHasContents, true);
}

void CameraItem::setup(CameraSource *src, Metrics *metrics)
{
	_source = src;
	_metrics = metrics;
}

void CameraItem::itemChange(ItemChange change, const ItemChangeData &buf)
{
	if (change == ItemSceneChange && buf.window && _source) { _source->addItem(this); }

	QQuickItem::itemChange(change, buf);
}

// Render thread, while the window thread is blocked (scene graph sync). The texture node exists only while there is
// a picture: a texture node without a texture must never be drawn.
QSGNode *CameraItem::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
	auto *bg = static_cast<QSGSimpleRectNode *>(old);

	if (!bg) { bg = new QSGSimpleRectNode(boundingRect(), QColor(0, 0, 0)); }

	bg->setRect(boundingRect());
	auto *texNode = static_cast<QSGSimpleTextureNode *>(bg->firstChild());

	if (_source) {
		const CameraSource::Frame frame = _source->newest();

		if (frame.order != _shown && frame.image.isNull()) { // no picture (any more): the item stays dark
			_shown = frame.order;
			_imageSize = QSize();

			if (texNode) {
				bg->removeChildNode(texNode);
				delete texNode; // owns its texture
				texNode = nullptr;
			}
		} else if (frame.order != _shown) {
			if (!texNode) {
				texNode = new QSGSimpleTextureNode();
				texNode->setOwnsTexture(true);
				texNode->setFiltering(QSGTexture::Linear);
				bg->appendChildNode(texNode);
			}

			texNode->setTexture(window()->createTextureFromImage(frame.image, QQuickWindow::TextureIsOpaque));
			_shown = frame.order;
			_imageSize = frame.image.size();

			if (_metrics && frame.arrivalMs > 0) { _metrics->frameUploaded(frame.arrivalMs); }
		}
	}

	if (!texNode || _imageSize.isEmpty()) {
		if (_area != boundingRect()) { // no picture: the overlays use the whole item
			_area = boundingRect();
			QMetaObject::invokeMethod(this, "imageAreaChanged", Qt::QueuedConnection);
		}

		return bg;
	}

	// fit with the aspect ratio kept
	const double ratio = std::min(width() / _imageSize.width(), height() / _imageSize.height());
	const double w = _imageSize.width() * ratio, h = _imageSize.height() * ratio;
	const QRectF area((width() - w) / 2, (height() - h) / 2, w, h);
	texNode->setRect(area);

	if (area != _area) {
		_area = area;
		QMetaObject::invokeMethod(this, "imageAreaChanged", Qt::QueuedConnection);
	}

	return bg;
}
