/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#include "divegram/divegram_glass.h"

#include "ui/painter.h"

#include "styles/style_layers.h"

#include <QtCore/QRectF>
#include <QtGui/QBrush>
#include <QtGui/QColor>
#include <QtGui/QLinearGradient>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>

#include <algorithm>
#include <vector>

namespace DiveGram {
namespace {

[[nodiscard]] bool IsDark() {
	return st::windowBg->c.lightness() < 128;
}

// the pictures here are tiny, so a plain box blur is fast enough
void BoxBlur(QImage &image, int radius) {
	const auto width = image.width();
	const auto height = image.height();
	if (width < 2 || height < 2) {
		return;
	}
	const auto blurLine = [&](const QRgb *from, QRgb *to, int count) {
		for (auto i = 0; i != count; ++i) {
			auto a = 0;
			auto r = 0;
			auto g = 0;
			auto b = 0;
			const auto first = std::max(i - radius, 0);
			const auto last = std::min(i + radius, count - 1);
			for (auto k = first; k <= last; ++k) {
				a += qAlpha(from[k]);
				r += qRed(from[k]);
				g += qGreen(from[k]);
				b += qBlue(from[k]);
			}
			const auto n = last - first + 1;
			to[i] = qRgba(r / n, g / n, b / n, a / n);
		}
	};

	auto temp = image;
	// horizontal pass
	for (auto y = 0; y != height; ++y) {
		blurLine(
			reinterpret_cast<const QRgb*>(image.constScanLine(y)),
			reinterpret_cast<QRgb*>(temp.scanLine(y)),
			width);
	}
	// vertical pass, column by column
	auto column = std::vector<QRgb>(height);
	auto result = std::vector<QRgb>(height);
	for (auto x = 0; x != width; ++x) {
		for (auto y = 0; y != height; ++y) {
			column[y] = reinterpret_cast<const QRgb*>(
				temp.constScanLine(y))[x];
		}
		blurLine(column.data(), result.data(), height);
		for (auto y = 0; y != height; ++y) {
			reinterpret_cast<QRgb*>(image.scanLine(y))[x] = result[y];
		}
	}
}

} // namespace

QImage BlurImage(const QImage &source, int radius) {
	if (source.isNull() || radius < 1) {
		return source;
	}
	const auto ratio = source.devicePixelRatio();
	const auto factor = std::max(radius / 2, 1);

	// blur a small copy and scale it back, looks the same but much cheaper
	auto small = source.scaled(
		std::max(source.width() / factor, 2),
		std::max(source.height() / factor, 2),
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation
	).convertToFormat(QImage::Format_ARGB32_Premultiplied);
	BoxBlur(small, 1);
	BoxBlur(small, 1);

	auto result = small.scaled(
		source.size(),
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation);
	result.setDevicePixelRatio(ratio);
	return result;
}

void PaintGlass(QPainter &p, const QRectF &rect, double radius) {
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	p.setBrush(IsDark() ? QColor(255, 255, 255, 24) : QColor(255, 255, 255, 120));
	p.drawRoundedRect(rect, radius, radius);
}

void PaintBlurGlass(
		QPainter &p,
		const QRectF &rect,
		double radius,
		const QImage &blurred) {
	const auto dark = IsDark();
	auto hq = PainterHighQualityEnabler(p);

	auto path = QPainterPath();
	path.addRoundedRect(rect, radius, radius);
	p.save();
	p.setClipPath(path);
	if (!blurred.isNull()) {
		p.drawImage(rect, blurred);
	}
	// a light veil on top, so the glass reads on any content
	p.fillRect(
		rect,
		dark ? QColor(255, 255, 255, 22) : QColor(255, 255, 255, 105));
	// a bit of light on the upper part
	auto light = QLinearGradient(rect.topLeft(), rect.bottomLeft());
	// dark glass on dark themes, light glass on light ones
	p.fillRect(
		rect,
		dark ? QColor(8, 8, 14, 105) : QColor(255, 255, 255, 105));
	light.setColorAt(0., QColor(255, 255, 255, dark ? 14 : 70));
	light.setColorAt(0.6, QColor(255, 255, 255, 0));
	p.fillRect(rect, light);
	p.restore();
}

} // namespace DiveGram