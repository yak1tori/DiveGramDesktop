/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#include "divegram/divegram_typing.h"

#include "base/flat_map.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "divegram/divegram_settings.h"
#include "history/history.h"
#include "lang/lang_keys.h"

namespace DiveGram {
namespace {

constexpr auto kShowFor = crl::time(7000);

struct Entry {
	QString title;
	crl::time until = 0;
};

[[nodiscard]] base::flat_map<not_null<UserData*>, Entry> &Storage() {
	static auto result = base::flat_map<not_null<UserData*>, Entry>();
	return result;
}

} // namespace

void HandleGroupTyping(
		not_null<History*> history,
		not_null<UserData*> user,
		Fn<void(not_null<History*>)> registerInPrivate) {
	if (history->peer->isUser()) {
		// The person types directly to us: forget the group context.
		const auto i = Storage().find(user);
		if (i != Storage().end()) {
			Storage().erase(i);
		}
		return;
	}
	if (!Settings::Get().typingInGroups()
		|| user->isSelf()
		|| (!history->peer->isChat() && !history->peer->isMegagroup())) {
		return;
	}
	const auto direct = history->owner().historyLoaded(user->id);
	if (!direct) {
		return;
	}
	Storage().emplace_or_assign(user, Entry{
		.title = history->peer->name(),
		.until = crl::now() + kShowFor,
	});
	registerInPrivate(direct);
}

QString PrivateTypingText(not_null<UserData*> user) {
	const auto i = Storage().find(user);
	if (i != Storage().end() && crl::now() < i->second.until) {
		return u"печатает в «"_q + i->second.title + u"»"_q;
	}
	return tr::lng_typing(tr::now);
}

} // namespace DiveGram