/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#pragma once

#include "base/basic_types.h"

class HistoryItem;

namespace DiveGram {

// Sends a read mark for a single message the user interacted with.
// Used when ghost mode hides ordinary read receipts, but an explicit
// action should still look like it was seen by the sender.
void MarkReadAfterAction(not_null<HistoryItem*> item);

} // namespace DiveGram
