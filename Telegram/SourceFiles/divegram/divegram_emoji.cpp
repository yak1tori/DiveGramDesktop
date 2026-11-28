/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#include "divegram/divegram_emoji.h"

#include "data/data_user.h"
#include "data/stickers/data_custom_emoji.h"
#include "divegram/divegram_settings.h"
#include "main/main_session.h"
#include "ui/text/text_entity.h"

#include <algorithm>

namespace DiveGram {
namespace {

const auto kPrefix = u"dive://emoji/"_q;
const auto kPlaceholder = QString::fromUtf8("\xF0\x9F\x99\x82");
constexpr auto kDelimiter = QChar(0x200B);
constexpr auto kMaxDigits = 19;

// Replaces [position, position + length) in the text and fixes the entities:
// entities inside the range are dropped, entities that contain the range
// are resized, entities after the range are shifted.
void ReplaceRange(
		TextWithEntities &text,
		int position,
		int length,
		const QString &replacement) {
	const auto delta = int(replacement.size()) - length;
	text.text.replace(position, length, replacement);

	auto rebuilt = text.entities;
	rebuilt.clear();
	for (const auto &entity : text.entities) {
		const auto start = entity.offset();
		const auto end = start + entity.length();
		if (end <= position) {
			rebuilt.push_back(entity);
		} else if (start >= position + length) {
			rebuilt.push_back(EntityInText(
				entity.type(),
				start + delta,
				entity.length(),
				entity.data()));
		} else if (start <= position && end >= position + length) {
			if (start == position && end == position + length) {
				continue;
			}
			rebuilt.push_back(EntityInText(
				entity.type(),
				start,
				entity.length() + delta,
				entity.data()));
		}
		// Everything else overlaps the range partially: drop it.
	}
	text.entities = rebuilt;
}

} // namespace

void ExpandEmojiLinks(TextWithEntities &text) {
	if (!Settings::Get().emojiBridge()
		|| !text.text.contains(kPrefix)) {
		return;
	}
	auto from = 0;
	auto changed = false;
	while (true) {
		const auto at = text.text.indexOf(kPrefix, from);
		if (at < 0) {
			break;
		}
		const auto digitsStart = at + int(kPrefix.size());
		auto end = digitsStart;
		while (end < text.text.size()
			&& text.text[end].unicode() >= '0'
			&& text.text[end].unicode() <= '9') {
			++end;
		}
		const auto digits = end - digitsStart;
		if (digits <= 0 || digits > kMaxDigits) {
			from = digitsStart;
			continue;
		}
		const auto id = text.text.mid(digitsStart, digits).toULongLong();
		if (!id) {
			from = digitsStart;
			continue;
		}
		if (end < text.text.size() && text.text[end] == kDelimiter) {
			++end;
		}
		ReplaceRange(text, at, end - at, kPlaceholder);
		text.entities.push_back(EntityInText(
			EntityType::CustomEmoji,
			at,
			int(kPlaceholder.size()),
			Data::SerializeCustomEmojiId(DocumentId(id))));
		from = at + int(kPlaceholder.size());
		changed = true;
	}
	if (changed) {
		std::stable_sort(
			text.entities.begin(),
			text.entities.end(),
			[](const EntityInText &a, const EntityInText &b) {
				return a.offset() < b.offset();
			});
	}
}

void CollapseEmojiToLinks(
		not_null<Main::Session*> session,
		TextWithEntities &text) {
	if (!Settings::Get().emojiBridge()) {
		return;
	}
	if (session->user()->flags() & UserDataFlag::Premium) {
		return; // A real Premium account sends real custom emoji.
	}
	while (true) {
		// Always take the last custom emoji, so earlier offsets stay valid.
		auto found = -1;
		for (auto i = 0; i != int(text.entities.size()); ++i) {
			if (text.entities[i].type() != EntityType::CustomEmoji) {
				continue;
			}
			if (found < 0
				|| text.entities[i].offset()
					> text.entities[found].offset()) {
				found = i;
			}
		}
		if (found < 0) {
			break;
		}
		const auto entity = text.entities[found];
		const auto id = Data::ParseCustomEmojiData(entity.data());
		if (!id || entity.length() <= 0) {
			text.entities.removeAt(found);
			continue;
		}
		auto replacement = kPrefix + QString::number(id);
		const auto end = entity.offset() + entity.length();
		if (end < text.text.size() && text.text[end].isDigit()) {
			replacement += kDelimiter;
		}
		ReplaceRange(text, entity.offset(), entity.length(), replacement);
	}
}

} // namespace DiveGram