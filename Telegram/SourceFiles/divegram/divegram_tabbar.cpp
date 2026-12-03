/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#include "divegram/divegram_tabbar.h"

#include "base/call_delayed.h"
#include "boxes/contacts_box.h"
#include "calls/calls_box_controller.h"
#include "data/data_session.h"
#include "divegram/divegram_glass.h"
#include "main/main_session.h"
#include "ui/abstract_button.h"
#include "ui/effects/animations.h"
#include "ui/layers/box_content.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/ui_utility.h"
#include "window/window_session_controller.h"

#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"

#include <algorithm>
#include <vector>

namespace DiveGram {
namespace {

constexpr auto kBarHeight = 70;
constexpr auto kPillHeight = 54;
constexpr auto kPillMaxWidth = 290;
constexpr auto kSide = 12;
constexpr auto kOvalWidth = 64;
constexpr auto kOvalHeight = 44;
constexpr auto kButtons = 4;
constexpr auto kChats = 2;
constexpr auto kDot = 9;
constexpr auto kBlurRadius = 18;

struct State {
	int selected = kChats;
	int previous = kChats;
	Ui::Animations::Simple slide;
	std::vector<Ui::AbstractButton*> buttons;
};

} // namespace

int TabBarHeight() {
	return kBarHeight;
}

not_null<Ui::RpWidget*> CreateTabBar(
		QWidget *parent,
		not_null<Window::SessionController*> controller,
		QWidget *backdrop,
		Fn<void()> showChats) {
	const auto bar = Ui::CreateChild<Ui::RpWidget>(parent);
	bar->resize(0, kBarHeight);
	const auto state = bar->lifetime().make_state<State>();

	// the island sits at the bottom of the bar, a little above the edge
	const auto pillRect = [=] {
		const auto width = std::min(bar->width() - 2 * kSide, kPillMaxWidth);
		return QRect(
			(bar->width() - width) / 2,
			bar->height() - kPillHeight - 10,
			std::max(width, 0),
			kPillHeight);
	};
	const auto ovalLeft = [](const QRect &pill, int index) {
		const auto slot = pill.width() / double(kButtons);
		return pill.x() + slot * index + (slot - kOvalWidth) / 2.;
	};

	// a blurred copy of what is under the island
	const auto grabBackdrop = [=](const QRect &pill) {
		if (!backdrop || pill.isEmpty()) {
			return QImage();
		}
		const auto topLeft = backdrop->mapFromGlobal(
			bar->mapToGlobal(pill.topLeft()));
		const auto area = QRect(topLeft, pill.size()).intersected(
			backdrop->rect());
		if (area.isEmpty()) {
			return QImage();
		}
		return BlurImage(Ui::GrabWidget(backdrop, area).toImage(), kBlurRadius);
	};

	bar->paintRequest() | rpl::on_next([=] {
		const auto pill = pillRect();
		if (pill.width() <= 0) {
			return;
		}
		auto p = QPainter(bar);
		PaintBlurGlass(p, QRectF(pill), pill.height() / 2., grabBackdrop(pill));

		// the oval under the selected item, it slides between the items
		const auto progress = state->slide.value(1.);
		const auto from = ovalLeft(pill, state->previous);
		const auto to = ovalLeft(pill, state->selected);
		const auto left = from + (to - from) * progress;
		auto hq = PainterHighQualityEnabler(p);
		auto color = QColor(st::windowBgActive->c);
		color.setAlpha(46);
		p.setPen(Qt::NoPen);
		p.setBrush(color);
		p.drawRoundedRect(
			QRectF(
				left,
				pill.y() + (pill.height() - kOvalHeight) / 2.,
				kOvalWidth,
				kOvalHeight),
			kOvalHeight / 2.,
			kOvalHeight / 2.);
	}, bar->lifetime());

	const auto select = [=](int index) {
		if (state->selected == index) {
			return;
		}
		state->previous = state->selected;
		state->selected = index;
		state->slide.stop();
		state->slide.start(
			[=] { bar->update(); },
			0.,
			1.,
			220,
			anim::easeOutCubic);
	};

	const auto add = [&](
			const style::icon *icon,
			int index,
			bool unreadDot,
			Fn<void()> callback) {
		const auto button = Ui::CreateChild<Ui::AbstractButton>(bar);
		button->resize(kOvalWidth, kOvalHeight);
		button->setClickedCallback(std::move(callback));
		button->paintRequest() | rpl::on_next([=] {
			auto p = QPainter(button);
			auto hq = PainterHighQualityEnabler(p);
			if (button->isOver() && state->selected != index) {
				auto color = QColor(st::windowBgOver->c);
				color.setAlpha(120);
				p.setPen(Qt::NoPen);
				p.setBrush(color);
				p.drawRoundedRect(
					button->rect(),
					kOvalHeight / 2.,
					kOvalHeight / 2.);
			}
			icon->paintInCenter(p, button->rect());
			if (unreadDot
				&& controller->session().data().unreadBadge() > 0) {
				p.setPen(Qt::NoPen);
				p.setBrush(QColor(st::windowBgActive->c));
				p.drawEllipse(
					QRectF(button->width() - kDot - 12, 6, kDot, kDot));
			}
		}, button->lifetime());
		if (unreadDot) {
			controller->session().data().unreadBadgeChanges(
			) | rpl::on_next([=] {
				button->update();
			}, button->lifetime());
		}
		state->buttons.push_back(button);
	};

	add(&st::menuIconProfile, 0, false, [=] {
		select(0);
		auto box = PrepareContactsBox(controller);
		box->boxClosing() | rpl::on_next([=] {
			select(kChats);
		}, box->lifetime());
		controller->show(std::move(box));
	});
	add(&st::menuIconPhone, 1, false, [=] {
		select(1);
		Calls::ShowCallsBox(controller);
		// the calls box gives no closing event, so just go back after a moment
		base::call_delayed(700, bar, [=] {
			select(kChats);
		});
	});
	add(&st::menuIconChats, kChats, true, [=] {
		select(kChats);
		if (showChats) {
			showChats();
		}
	});
	add(&st::menuIconSettings, 3, false, [=] {
		select(3);
		controller->showSettings();
		base::call_delayed(700, bar, [=] {
			select(kChats);
		});
	});

	bar->sizeValue() | rpl::on_next([=](QSize) {
		const auto pill = pillRect();
		if (pill.width() <= 0) {
			return;
		}
		for (auto i = 0; i != int(state->buttons.size()); ++i) {
			state->buttons[i]->move(
				int(ovalLeft(pill, i)),
				pill.y() + (pill.height() - kOvalHeight) / 2);
		}
	}, bar->lifetime());

	return bar;
}

} // namespace DiveGram