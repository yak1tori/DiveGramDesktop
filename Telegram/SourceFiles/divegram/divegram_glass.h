/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#pragma once

#include <QtGui/QImage>

class QPainter;
class QRectF;

namespace DiveGram {

// plain translucent glass, for places where there is nothing to blur
void PaintGlass(QPainter &p, const QRectF &rect, double radius);

// glass over a blurred picture of whatever is behind it
void PaintBlurGlass(
	QPainter &p,
	const QRectF &rect,
	double radius,
	const QImage &blurred);

// soft blur, the radius is in pixels of the source image
[[nodiscard]] QImage BlurImage(const QImage &source, int radius);

} // namespace DiveGram