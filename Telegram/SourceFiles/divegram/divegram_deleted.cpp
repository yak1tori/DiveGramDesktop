/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#include "divegram/divegram_deleted.h"

#include "base/flat_set.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "divegram/divegram_settings.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/view/history_view_element.h"
#include "ui/painter.h"

#include "styles/style_menu_icons.h"

#include <algorithm>

namespace DiveGram {
namespace {

constexpr auto kIconGap = 6;

[[nodiscard]] base::flat_set<FullMsgId> &Storage() {
	static auto result = base::flat_set<FullMsgId>();
	return result;
}

[[nodiscard]] const style::icon *IconFor(int index) {
	switch (index) {
	case 1: return &st::menuIconDelete;
	case 2: return &st::menuIconBlock;
	case 3: return &st::menuIconCancel;
	case 4: return &st::menuIconTTL;
	}
	return nullptr;
}

} // namespace

const style::icon *DeletedIcon(int index) {
	return IconFor(index);
}

void MarkDeleted(not_null<HistoryItem*> item) {
	Storage().emplace(item->fullId());
	item->history()->owner().requestItemRepaint(item);
}

bool IsDeleted(not_null<const HistoryItem*> item) {
	return Storage().contains(item->fullId());
}

void KeepDeleted(std::vector<not_null<HistoryItem*>> &items) {
	if (!Settings::Get().keepDeleted()) {
		return;
	}
	items.erase(std::remove_if(
		items.begin(),
		items.end(),
		[](not_null<HistoryItem*> item) {
			if (item->out()) {
				return false;
			}
			MarkDeleted(item);
			return true;
		}), items.end());
}

void PaintMaybeDeleted(
		QPainter &p,
		not_null<HistoryView::Element*> view,
		Fn<void()> draw) {
	const auto &settings = Settings::Get();
	if (!settings.keepDeleted() || !IsDeleted(view->data())) {
		draw();
		return;
	}

	const auto previous = p.opacity();
	p.setOpacity(previous * settings.deletedOpacity() / 100.);
	draw();
	p.setOpacity(previous);

	if (const auto icon = IconFor(settings.deletedIcon())) {
		const auto inner = view->innerGeometry();
		const auto x = view->hasOutLayout()
			? (inner.x() - icon->width() - kIconGap)
			: (inner.x() + inner.width() + kIconGap);
		const auto y = inner.y() + inner.height() - icon->height();
		icon->paint(p, x, y, view->width());
	}
}

QVector<MTPMessage> RestoreDeleted(
		not_null<History*> history,
		const QVector<MTPMessage> &slice) {
	if (!Settings::Get().keepDeleted()) {
		return slice;
	}
	// Kept messages are never destroyed, so a newly loaded slice only
	// has to keep their faded look instead of recreating them.
	for (const auto &id : Storage()) {
		if (id.peer != history->peer->id) {
			continue;
		}
		if (const auto item = history->owner().message(id)) {
			history->owner().requestItemRepaint(item);
		}
	}
	return slice;
}

} // namespace DiveGram