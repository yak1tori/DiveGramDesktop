/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#pragma once

#include "base/basic_types.h"

class QWidget;

namespace Ui {
class RpWidget;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace DiveGram {

[[nodiscard]] int TabBarHeight();

// floating bar with contacts / calls / chats / settings. the backdrop is
// the widget whose content is behind the bar, it gets blurred under the glass
[[nodiscard]] not_null<Ui::RpWidget*> CreateTabBar(
	QWidget *parent,
	not_null<Window::SessionController*> controller,
	QWidget *backdrop,
	Fn<void()> showChats);

} // namespace DiveGram