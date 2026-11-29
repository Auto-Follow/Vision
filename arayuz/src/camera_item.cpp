#include "camera_item.h"

#include "camera_source.h"
#include "metrics.h"

#include <QQuickWindow>
#include <QSGSimpleRectNode>
#include <QSGSimpleTextureNode>

#include <algorithm>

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

void CameraItem::setSplit(bool split)
{
	if (split == _split) { return; }

	_split = split;
	emit splitChanged();
	update();
}

QRectF CameraItem::fitted(const QSizeF &itemSize, const QSize &imageSize, bool split, bool right)
{
	if (imageSize.isEmpty()) { return split && right ? QRectF() : QRectF(QPointF(0, 0), itemSize); }

	const double slot = split ? (itemSize.width() - SPLIT_GAP) / 2 : itemSize.width();
	const double ratio = std::min(slot / imageSize.width(), itemSize.height() / imageSize.height());
	const double w = imageSize.width() * ratio, h = imageSize.height() * ratio;
	const double left = split && right ? slot + SPLIT_GAP : 0;
	return QRectF(left + (slot - w) / 2, (itemSize.height() - h) / 2, w, h);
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
	// the right copy of a split: the same texture, not owned (texNode owns it)
	auto *copyNode = texNode ? static_cast<QSGSimpleTextureNode *>(texNode->nextSibling()) : nullptr;

	if (_source) {
		const CameraSource::Frame frame = _source->newest();

		if (frame.order != _shown && frame.image.isNull()) { // no picture (any more): the item stays dark
			_shown = frame.order;
			_imageSize = QSize();

			if (copyNode) {
				bg->removeChildNode(copyNode);
				delete copyNode;
				copyNode = nullptr;
			}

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

			QSGTexture *texture = window()->createTextureFromImage(frame.image, QQuickWindow::TextureIsOpaque);

			if (copyNode) { copyNode->setTexture(texture); } // before texNode deletes the old one

			texNode->setTexture(texture);
			_shown = frame.order;
			_imageSize = frame.image.size();

			if (_metrics && frame.arrivalMs > 0) { _metrics->frameUploaded(frame.arrivalMs); }
		}
	}

	if (!texNode || _imageSize.isEmpty()) {
		if (_area != boundingRect() || !_second.isEmpty()) { // no picture: the overlays use the whole item
			_area = boundingRect();
			_second = QRectF();
			QMetaObject::invokeMethod(this, "imageAreaChanged", Qt::QueuedConnection);
		}

		return bg;
	}

	if (_split && !copyNode) {
		copyNode = new QSGSimpleTextureNode();
		copyNode->setOwnsTexture(false);
		copyNode->setFiltering(QSGTexture::Linear);
		copyNode->setTexture(texNode->texture());
		bg->appendChildNode(copyNode);
	} else if (!_split && copyNode) {
		bg->removeChildNode(copyNode);
		delete copyNode;
		copyNode = nullptr;
	}

	// fit with the aspect ratio kept (each copy in its half while split)
	const QRectF area = fitted(size(), _imageSize, _split, false);
	const QRectF second = _split ? fitted(size(), _imageSize, true, true) : QRectF();
	texNode->setRect(area);

	if (copyNode) { copyNode->setRect(second); }

	if (area != _area || second != _second) {
		_area = area;
		_second = second;
		QMetaObject::invokeMethod(this, "imageAreaChanged", Qt::QueuedConnection);
	}

	return bg;
}
