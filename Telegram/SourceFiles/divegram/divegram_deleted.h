/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#pragma once

#include "base/basic_types.h"
#include "data/data_types.h"
#include "ui/style/style_core_types.h"

#include <QtCore/QVector>

#include <vector>

class History;
class HistoryItem;
class QPainter;

namespace HistoryView {
class Element;
} // namespace HistoryView

namespace DiveGram {

// null = no icon
[[nodiscard]] const style::icon *DeletedIcon(int index);

[[nodiscard]] bool IsDeleted(not_null<const HistoryItem*> item);

// Removes from the list the incoming messages that should be kept
// in the chat (marks them as deleted and saves them to disk).
// The rest are destroyed as usual.
void KeepDeleted(std::vector<not_null<HistoryItem*>> &items);

// The user removed these from this device for good.
void ForgetDeleted(not_null<const HistoryItem*> item);
void ForgetDeletedHistory(not_null<History*> history);

// Draws a message; if it was deleted by the sender, draws it faded
// and adds the chosen icon next to it.
void PaintMaybeDeleted(
	QPainter &p,
	not_null<HistoryView::Element*> view,
	Fn<void()> draw);

// Adds saved deleted messages that belong between the messages of a slice
// loaded from the server, so they stay after a restart.
[[nodiscard]] QVector<MTPMessage> RestoreDeleted(
	not_null<History*> history,
	const QVector<MTPMessage> &slice,
	bool older);

} // namespace DiveGram
