/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#include "divegram/divegram_mention_all.h"

#include "api/api_chat_participants.h"
#include "api/api_common.h"
#include "apiwrap.h"
#include "base/flat_map.h"
#include "base/weak_ptr.h"
#include "chat_helpers/message_field.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "main/main_session.h"

#include <QtCore/QRegularExpression>
#include <QtCore/QTimer>

#include <algorithm>
#include <memory>
#include <random>
#include <vector>

namespace DiveGram {
namespace {

constexpr auto kToken = 4; // The length of "@all".
constexpr auto kPage = 200;
constexpr auto kMaxMembers = 400;
constexpr auto kPerMessage = 20;
constexpr auto kSendDelay = 1200; // Milliseconds between messages.
constexpr auto kCooldown = crl::time(60 * 1000);

constexpr char32_t kEmojiPool[] = {
	0x1F600, 0x1F60E, 0x1F916, 0x1F98A, 0x1F43C, 0x1F438, 0x1F984,
	0x1F419, 0x1F340, 0x1F308, 0x1F525, 0x1F48E, 0x1F388, 0x1F349,
	0x1F353, 0x1F680, 0x1F338, 0x1F369, 0x1F3AF, 0x1F3B2, 0x1F3B5,
	0x1F319, 0x1F352, 0x1F98B, 0x1F41D, 0x1F42C, 0x1F34B, 0x1F36D,
	0x1F381, 0x1F3C6, 0x1F52E, 0x1F3A8,
};

[[nodiscard]] QString RandomEmoji() {
	static auto generator = std::mt19937(std::random_device()());
	auto distribution = std::uniform_int_distribution<int>(
		0,
		int(std::size(kEmojiPool)) - 1);
	const auto code = kEmojiPool[distribution(generator)];
	return QString::fromUcs4(&code, 1);
}

[[nodiscard]] base::flat_map<not_null<PeerData*>, crl::time> &Cooldowns() {
	static auto result = base::flat_map<not_null<PeerData*>, crl::time>();
	return result;
}

// Position of "@all" as a separate word, or -1.
[[nodiscard]] int FindToken(const QString &text) {
	static const auto expression = QRegularExpression(
		u"(?<![\\w@])@all(?!\\w)"_q,
		QRegularExpression::CaseInsensitiveOption
			| QRegularExpression::UseUnicodePropertiesOption);
	const auto match = expression.match(text);
	return match.hasMatch() ? int(match.capturedStart()) : -1;
}

// Removes the range and fixes the tags: tags inside are dropped,
// tags that contain the range are shortened, later tags are shifted.
void RemoveRange(TextWithTags &text, int position, int length) {
	text.text.remove(position, length);
	auto tags = TextWithTags::Tags();
	for (const auto &tag : text.tags) {
		const auto start = tag.offset;
		const auto end = start + tag.length;
		if (end <= position) {
			tags.push_back(tag);
		} else if (start >= position + length) {
			tags.push_back({ start - length, tag.length, tag.id });
		} else if (start <= position && end >= position + length) {
			if (tag.length > length) {
				tags.push_back({ start, tag.length - length, tag.id });
			}
		}
	}
	text.tags = std::move(tags);
}

[[nodiscard]] bool CanMentionAll(not_null<PeerData*> peer) {
	if (const auto chat = peer->asChat()) {
		return chat->amCreator() || chat->hasAdminRights();
	} else if (const auto channel = peer->asMegagroup()) {
		return channel->amCreator() || channel->hasAdminRights();
	}
	return false;
}

[[nodiscard]] bool Eligible(UserData *user) {
	return user
		&& !user->isSelf()
		&& !user->isBot()
		&& !user->isInaccessible();
}

using Users = std::vector<not_null<UserData*>>;

// Loads the members of a supergroup page by page.
struct Loader : std::enable_shared_from_this<Loader> {
	Loader(not_null<ChannelData*> channel, Fn<void(Users)> done)
	: channel(channel)
	, done(std::move(done)) {
	}

	void next(int offset) {
		const auto self = shared_from_this();
		channel->session().api().request(MTPchannels_GetParticipants(
			channel->inputChannel(),
			MTP_channelParticipantsRecent(),
			MTP_int(offset),
			MTP_int(kPage),
			MTP_long(0)
		)).done([self, offset](
				const MTPchannels_ChannelParticipants &result) {
			result.match([&](const MTPDchannels_channelParticipants &data) {
				const auto parsed = Api::ChatParticipants::Parse(
					self->channel,
					data);
				for (const auto &participant : parsed.list) {
					if (!participant.isUser() || participant.isKicked()) {
						continue;
					}
					const auto user = self->channel->owner().userLoaded(
						participant.userId());
					if (Eligible(user)) {
						self->list.push_back(user);
					}
				}
				const auto got = int(parsed.list.size());
				if (got >= kPage && int(self->list.size()) < kMaxMembers) {
					self->next(offset + got);
				} else {
					self->finish();
				}
			}, [&](const MTPDchannels_channelParticipantsNotModified &) {
				self->finish();
			});
		}).fail([self] {
			self->finish();
		}).send();
	}

	void finish() {
		if (done) {
			base::take(done)(std::move(list));
		}
	}

	not_null<ChannelData*> channel;
	Fn<void(Users)> done;
	Users list;

};

void CollectMembers(not_null<PeerData*> peer, Fn<void(Users)> done) {
	if (const auto chat = peer->asChat()) {
		auto list = Users();
		for (const auto user : chat->participants) {
			if (Eligible(user)) {
				list.push_back(user);
			}
		}
		done(std::move(list));
	} else if (const auto channel = peer->asMegagroup()) {
		std::make_shared<Loader>(channel, std::move(done))->next(0);
	} else {
		done({});
	}
}

[[nodiscard]] TextWithTags BuildChunk(
		TextWithTags text,
		const Users &users,
		int from,
		int count) {
	if (!text.text.isEmpty()
		&& !text.text.endsWith(' ')
		&& !text.text.endsWith('\n')) {
		text.text += ' ';
	}
	for (auto i = from; i != from + count; ++i) {
		const auto emoji = RandomEmoji();
		const auto offset = int(text.text.size());
		text.text += emoji;
		text.tags.push_back({
			offset,
			int(emoji.size()),
			PrepareMentionTag(users[i]),
		});
		text.text += ' ';
	}
	return text;
}

void SendFrom(
		base::weak_ptr<Main::Session> weak,
		Api::SendAction action,
		TextWithTags prefix,
		std::shared_ptr<const Users> users,
		int from) {
	const auto session = weak.get();
	if (!session) {
		return;
	}
	const auto total = int(users->size());
	const auto count = std::min(kPerMessage, total - from);
	if (count <= 0) {
		return;
	}
	auto chunk = Api::MessageToSend(action);
	chunk.textWithTags = BuildChunk(std::move(prefix), *users, from, count);
	session->api().sendMessage(std::move(chunk));

	const auto next = from + count;
	if (next >= total) {
		return;
	}
	// Only the first message replies and clears the draft.
	action.clearDraft = false;
	action.replyTo = FullReplyTo();
	QTimer::singleShot(kSendDelay, [=] {
		SendFrom(weak, action, TextWithTags(), users, next);
	});
}

} // namespace

bool HandleMentionAll(
		not_null<Main::Session*> session,
		Api::MessageToSend &message) {
	if (FindToken(message.textWithTags.text) < 0) {
		return false;
	}
	const auto peer = message.action.history->peer;

	// Only admins and the creator can mention everybody (like
	// @everyone in Discord). Remove this check to allow all members.
	if (!CanMentionAll(peer)) {
		return false;
	}
	const auto now = crl::now();
	auto &last = Cooldowns()[peer];
	if (last && (now - last) < kCooldown) {
		return false;
	}
	last = now;

	auto prefix = message.textWithTags;
	for (auto at = FindToken(prefix.text); at >= 0; at = FindToken(prefix.text)) {
		RemoveRange(prefix, at, kToken);
	}
	if (prefix.text.trimmed().isEmpty()) {
		prefix = TextWithTags();
	}
	const auto action = message.action;
	const auto weak = base::make_weak(session);

	CollectMembers(peer, [=](Users users) {
		if (int(users.size()) > kMaxMembers) {
			users.erase(users.begin() + kMaxMembers, users.end());
		}
		const auto session = weak.get();
		if (!session) {
			return;
		}
		if (users.empty()) {
			// Nobody to mention: send just the text, if there is any.
			if (!prefix.text.isEmpty()) {
				auto only = Api::MessageToSend(action);
				only.textWithTags = prefix;
				session->api().sendMessage(std::move(only));
			}
			return;
		}
		SendFrom(
			weak,
			action,
			prefix,
			std::make_shared<const Users>(std::move(users)),
			0);
	});
	return true;
}

} // namespace DiveGram