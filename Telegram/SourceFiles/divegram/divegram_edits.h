/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#pragma once

#include "base/basic_types.h"

#include <QtCore/QString>

class HistoryItem;

namespace Ui {
class PopupMenu;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace DiveGram {

// Called right before a server edit is applied to the message:
// remembers the text the message had until now.
void RecordEdit(not_null<HistoryItem*> item, const QString &newText);

[[nodiscard]] bool HasEdits(not_null<const HistoryItem*> item);

// Adds "Edit history" to the message context menu if there is something
// to show for this message.
void AddEditHistoryAction(
	not_null<Ui::PopupMenu*> menu,
	not_null<HistoryItem*> item,
	not_null<Window::SessionController*> controller);

} // namespace DiveGram