/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#include "divegram/divegram_edits.h"

#include "base/flat_map.h"
#include "base/unixtime.h"
#include "data/data_session.h"
#include "divegram/divegram_emoji.h"
#include "divegram/divegram_settings.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/layers/generic_box.h"
#include "ui/text/text_entity.h"
#include "ui/vertical_list.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/popup_menu.h"
#include "window/window_session_controller.h"

#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"

#include <vector>

namespace DiveGram {
namespace {

struct Version {
	QString text;
	TimeId when = 0;
};

struct Entry {
	QString title;
	QString text;
};

[[nodiscard]] base::flat_map<FullMsgId, std::vector<Version>> &Storage() {
	static auto result
		= base::flat_map<FullMsgId, std::vector<Version>>();
	return result;
}

[[nodiscard]] QString FormatTime(TimeId when) {
	return base::unixtime::parse(when).toString(u"dd.MM.yyyy HH:mm"_q);
}

[[nodiscard]] TimeId CurrentVersionTime(not_null<const HistoryItem*> item) {
	if (const auto edited = item->Get<HistoryMessageEdited>()) {
		if (edited->date) {
			return edited->date;
		}
	}
	return item->date();
}

[[nodiscard]] std::vector<Entry> BuildEntries(
		not_null<const HistoryItem*> item) {
	auto result = std::vector<Entry>();
	const auto i = Storage().find(item->fullId());
	if (i == Storage().end()) {
		return result;
	}
	auto index = 0;
	for (const auto &version : i->second) {
		const auto name = (index == 0)
			? u"Оригинал"_q
			: (u"Правка "_q + QString::number(index));
		result.push_back({
			.title = name + u" • "_q + FormatTime(version.when),
			.text = version.text,
		});
		++index;
	}
	result.push_back({
		.title = u"Сейчас • "_q + FormatTime(CurrentVersionTime(item)),
		.text = item->originalText().text,
	});
	return result;
}

void ShowHistoryBox(
		not_null<Window::SessionController*> controller,
		std::vector<Entry> entries) {
	controller->show(Box([entries = std::move(entries)](
			not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(u"История изменений"_q));
		const auto content = box->verticalLayout();
		for (auto i = size_t(0); i != entries.size(); ++i) {
			const auto &entry = entries[i];
			Ui::AddSubsectionTitle(content, rpl::single(entry.title));
			box->addRow(
				object_ptr<Ui::FlatLabel>(
					box,
					entry.text.isEmpty()
						? u"(без текста)"_q
						: entry.text,
					st::boxLabel),
				st::boxRowPadding);
			Ui::AddSkip(content);
			if (i + 1 != entries.size()) {
				Ui::AddDivider(content);
			}
		}
		box->addButton(tr::lng_close(), [=] {
			box->closeBox();
		});
	}));
}

} // namespace

void RecordEdit(not_null<HistoryItem*> item, const QString &newText) {
	if (!Settings::Get().keepEdits()) {
		return;
	}
	auto expanded = TextWithEntities{ newText, {} };
	ExpandEmojiLinks(expanded);
	const auto &old = item->originalText().text;
	if (old == expanded.text) {
		return;
	}
	auto &versions = Storage()[item->fullId()];
	if (!versions.empty() && versions.back().text == old) {
		return;
	}
	versions.push_back({ old, CurrentVersionTime(item) });
}

bool HasEdits(not_null<const HistoryItem*> item) {
	return Storage().find(item->fullId()) != Storage().end();
}

void AddEditHistoryAction(
		not_null<Ui::PopupMenu*> menu,
		not_null<HistoryItem*> item,
		not_null<Window::SessionController*> controller) {
	if (!Settings::Get().keepEdits() || !HasEdits(item)) {
		return;
	}
	const auto id = item->fullId();
	menu->addAction(u"История изменений"_q, [=] {
		const auto item = controller->session().data().message(id);
		if (!item) {
			return;
		}
		ShowHistoryBox(controller, BuildEntries(item));
	}, &st::menuIconEdit);
}

} // namespace DiveGram