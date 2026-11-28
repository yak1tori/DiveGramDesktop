/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#pragma once

#include "base/basic_types.h"

struct TextWithEntities;

namespace Main {
class Session;
} // namespace Main

namespace DiveGram {

// Incoming: replaces "dive://emoji/<id>" with a real custom emoji.
void ExpandEmojiLinks(TextWithEntities &text);

// Outgoing: for accounts without Premium replaces custom emoji
// with "dive://emoji/<id>" text.
void CollapseEmojiToLinks(
	not_null<Main::Session*> session,
	TextWithEntities &text);

} // namespace DiveGram