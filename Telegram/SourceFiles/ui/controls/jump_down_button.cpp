/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/controls/jump_down_button.h"

#include "ui/effects/ripple_animation.h"
#include "ui/unread_badge_paint.h"
#include "styles/palette.h"

#include "styles/style_chat_helpers.h"

namespace Ui {

JumpDownButton::JumpDownButton(
	QWidget *parent,
	const style::TwoIconButton &st)
: RippleButton(parent, st.ripple)
, _st(st) {
	resize(_st.width, _st.height);
	setCursor(style::cur_pointer);

	auto options = Ui::LiquidGlass::ButtonInteractor::Options();
	options.shape = [=] { return circleRect(); };
	_liquid = std::make_unique<Ui::LiquidGlass::ButtonInteractor>(
		this,
		options);

	hide();
}

QRect JumpDownButton::circleRect() const {
	return QRect(
		_st.rippleAreaPosition,
		QSize(_st.rippleAreaSize, _st.rippleAreaSize));
}

QImage JumpDownButton::prepareRippleMask() const {
	return Ui::RippleAnimation::EllipseMask(
		QSize(_st.rippleAreaSize, _st.rippleAreaSize));
}

QPoint JumpDownButton::prepareRippleStartPosition() const {
	return mapFromGlobal(QCursor::pos()) - _st.rippleAreaPosition;
}

void JumpDownButton::paintEvent(QPaintEvent *e) {
	if (_liquid && _liquid->overlayActive()) {
		return;
	}
	auto p = QPainter(this);

	const auto over = isOver();
	const auto down = isDown();
	{
		// A floating glass circle with a soft shadow.
		const auto circle = circleRect();
		const auto ratio = p.device()->devicePixelRatio();
		const auto light = qGray(st::windowBg->c.rgb()) > 128;
		const auto shadow = Ui::LiquidGlass::Renderer::renderShadow(
			circle.size() * ratio,
			ratio,
			-1.f,
			4.f,
			1.f,
			QColor(0, 0, 0, light ? 50 : 90),
			3);
		if (!shadow.isNull()) {
			p.drawImage(circle.topLeft() - QPoint(3, 3), shadow);
		}
		auto glass = Ui::LiquidGlass::Style();
		glass.surface = st::windowBg->c;
		glass.surface.setAlphaF((over || down) ? 0.96f : 0.86f);
		glass.highlightAlpha = 0.15f;
		const auto image = Ui::LiquidGlass::FlatGlass(
			circle.size() * ratio,
			ratio,
			glass);
		if (!image.isNull()) {
			p.drawImage(circle.topLeft(), image);
		}
	}
	((over || down)
		? _st.iconAboveOver
		: _st.iconAbove).paint(p, _st.iconPosition, width());
	if (_unreadCount > 0) {
		auto unreadString = QString::number(_unreadCount);

		Ui::UnreadBadgeStyle st;
		st.align = style::al_center;
		st.font = st::historyToDownBadgeFont;
		st.size = st::historyToDownBadgeSize;
		st.sizeId = Ui::UnreadBadgeSize::HistoryToDown;
		Ui::PaintUnreadBadge(p, unreadString, width(), 0, st, 4);
	}
}

void JumpDownButton::setUnreadCount(int unreadCount) {
	if (_unreadCount != unreadCount) {
		_unreadCount = unreadCount;
		update();
	}
}

} // namespace Ui
