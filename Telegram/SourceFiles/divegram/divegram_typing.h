/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#pragma once

#include "base/basic_types.h"

#include <QtCore/QString>

class History;
class UserData;

namespace DiveGram {

// Called for every "user is typing" update. If the user types in a group,
// remembers the group title and asks to show the typing animation in the
// private chat with the same user.
void HandleGroupTyping(
	not_null<History*> history,
	not_null<UserData*> user,
	Fn<void(not_null<History*>)> registerInPrivate);

// The text shown in the private chat with the user while he is typing:
// "typing in «Group»" or the usual "typing".
[[nodiscard]] QString PrivateTypingText(not_null<UserData*> user);

} // namespace DiveGram