/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#pragma once

#include "base/basic_types.h"

namespace Main {
class Session;
} // namespace Main

namespace Api {
struct MessageToSend;
} // namespace Api

namespace DiveGram {

// If the message contains "@all" and it is sent to a group by an admin,
// sends it as messages with random emoji that mention every member and
// returns true. Otherwise returns false and the message is sent as usual.
[[nodiscard]] bool HandleMentionAll(
	not_null<Main::Session*> session,
	Api::MessageToSend &message);

} // namespace DiveGram