/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#include "divegram/divegram_deleted.h"

#include "api/api_text_entities.h"
#include "data/data_media_types.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "divegram/divegram_settings.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/view/history_view_element.h"
#include "main/main_session.h"
#include "ui/painter.h"

#include "styles/style_menu_icons.h"

#include <QtCore/QDataStream>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QSaveFile>
#include <QtCore/QStandardPaths>

#include <algorithm>
#include <limits>
#include <map>

namespace DiveGram {
namespace {

constexpr auto kIconGap = 6;
constexpr auto kMagic = quint32(0x44474D31);
constexpr auto kMaxSaved = 20000;

struct Record {
	quint64 from = 0;
	qint32 date = 0;
	QString text;
	EntitiesInText entities;
};

// (peer, message id)
using Key = std::pair<quint64, qint64>;

struct Account {
	std::map<Key, Record> records;
};

[[nodiscard]] QString FilePath(quint64 account) {
	const auto dir = QStandardPaths::writableLocation(
		QStandardPaths::GenericDataLocation) + u"/DiveGram"_q;
	QDir().mkpath(dir);
	return dir + u"/deleted_"_q + QString::number(account) + u".dat"_q;
}

void Load(quint64 account, Account &data) {
	auto file = QFile(FilePath(account));
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	auto stream = QDataStream(&file);
	stream.setVersion(QDataStream::Qt_5_15);
	auto magic = quint32();
	auto count = qint32();
	stream >> magic >> count;
	if (magic != kMagic || count < 0 || count > kMaxSaved) {
		return;
	}
	for (auto i = 0; i != count; ++i) {
		auto peer = quint64();
		auto id = qint64();
		auto record = Record();
		auto entities = qint32();
		stream
			>> peer
			>> id
			>> record.from
			>> record.date
			>> record.text
			>> entities;
		if (stream.status() != QDataStream::Ok
			|| entities < 0
			|| entities > 4096) {
			return;
		}
		for (auto j = 0; j != entities; ++j) {
			auto type = qint32();
			auto offset = qint32();
			auto length = qint32();
			auto value = QString();
			stream >> type >> offset >> length >> value;
			record.entities.push_back(EntityInText(
				static_cast<EntityType>(type),
				offset,
				length,
				value));
		}
		if (stream.status() != QDataStream::Ok) {
			return;
		}
		data.records.emplace(Key(peer, id), std::move(record));
	}
}

void Save(quint64 account, const Account &data) {
	auto file = QSaveFile(FilePath(account));
	if (!file.open(QIODevice::WriteOnly)) {
		return;
	}
	auto stream = QDataStream(&file);
	stream.setVersion(QDataStream::Qt_5_15);
	stream << kMagic << qint32(data.records.size());
	for (const auto &[key, record] : data.records) {
		stream
			<< key.first
			<< key.second
			<< record.from
			<< record.date
			<< record.text
			<< qint32(record.entities.size());
		for (const auto &entity : record.entities) {
			stream
				<< qint32(entity.type())
				<< qint32(entity.offset())
				<< qint32(entity.length())
				<< entity.data();
		}
	}
	file.commit();
}

[[nodiscard]] quint64 AccountId(not_null<const History*> history) {
	return quint64(history->session().userId().bare);
}

[[nodiscard]] Account &AccountData(quint64 account) {
	static auto accounts = std::map<quint64, Account>();
	const auto i = accounts.find(account);
	if (i != accounts.end()) {
		return i->second;
	}
	auto &result = accounts[account];
	Load(account, result);
	return result;
}

[[nodiscard]] Key KeyFor(not_null<const HistoryItem*> item) {
	return Key(
		quint64(item->history()->peer->id.value),
		qint64(item->id.bare));
}

[[nodiscard]] Record RecordFor(not_null<HistoryItem*> item) {
	auto result = Record();
	result.from = quint64(item->from()->id.value);
	result.date = item->date();
	const auto media = item->media();
	const auto text = media
		? media->notificationText()
		: item->originalText();
	result.text = text.text;
	result.entities = text.entities;
	return result;
}

[[nodiscard]] MTPMessage Restored(
		not_null<History*> history,
		qint64 id,
		const Record &record) {
	using Flag = MTPDmessage::Flag;
	const auto from = PeerId(PeerIdHelper{ record.from });
	const auto self = history->session().userPeerId();
	const auto entities = Api::EntitiesToMTP(
		&history->session(),
		record.entities,
		Api::ConvertOption::SkipLocal);
	auto flags = Flag::f_from_id | Flag(0);
	if (from == self) {
		flags |= Flag::f_out;
	}
	if (!entities.v.isEmpty()) {
		flags |= Flag::f_entities;
	}
	return MTP_message(
		MTP_flags(flags),
		MTP_int(int(id)),
		peerToMTP(from),
		MTPint(), // from_boosts_applied
		MTPstring(), // from_rank
		peerToMTP(history->peer->id),
		MTPPeer(), // saved_peer_id
		MTPMessageFwdHeader(),
		MTPlong(), // via_bot_id
		MTPlong(), // via_business_bot_id
		MTPPeer(), // guestchat_via_from
		MTPMessageReplyHeader(),
		MTP_int(record.date),
		MTP_string(record.text),
		MTPMessageMedia(),
		MTPReplyMarkup(),
		entities,
		MTPint(), // views
		MTPint(), // forwards
		MTPMessageReplies(),
		MTPint(), // edit_date
		MTPstring(), // post_author
		MTPlong(), // grouped_id
		MTPMessageReactions(),
		MTPVector<MTPRestrictionReason>(),
		MTPint(), // ttl_period
		MTPint(), // quick_reply_shortcut_id
		MTPlong(), // effect
		MTPFactCheck(),
		MTPint(), // report_delivery_until_date
		MTPlong(), // paid_message_stars
		MTPSuggestedPost(),
		MTPint(), // schedule_repeat_period
		MTPstring(), // summary_from_language
		MTPRichMessage());
}

[[nodiscard]] const style::icon *IconFor(int index) {
	switch (index) {
	case 1: return &st::menuIconDelete;
	case 2: return &st::menuIconBlock;
	case 3: return &st::menuIconCancel;
	case 4: return &st::menuIconTTL;
	}
	return nullptr;
}

} // namespace

const style::icon *DeletedIcon(int index) {
	return IconFor(index);
}

bool IsDeleted(not_null<const HistoryItem*> item) {
	const auto &records = AccountData(AccountId(item->history())).records;
	return !records.empty() && records.count(KeyFor(item)) > 0;
}

void KeepDeleted(std::vector<not_null<HistoryItem*>> &items) {
	if (!Settings::Get().keepDeleted()) {
		return;
	}
	auto changed = std::vector<quint64>();
	items.erase(std::remove_if(
		items.begin(),
		items.end(),
		[&](not_null<HistoryItem*> item) {
			if (item->out() || item->isService() || !item->isRegular()) {
				return false;
			}
			const auto account = AccountId(item->history());
			auto &records = AccountData(account).records;
			records.insert_or_assign(KeyFor(item), RecordFor(item));
			if (std::find(changed.begin(), changed.end(), account)
				== changed.end()) {
				changed.push_back(account);
			}
			item->history()->owner().requestItemRepaint(item);
			return true;
		}), items.end());
	for (const auto account : changed) {
		auto &records = AccountData(account).records;
		while (records.size() > kMaxSaved) {
			records.erase(std::min_element(
				records.begin(),
				records.end(),
				[](const auto &a, const auto &b) {
					return a.second.date < b.second.date;
				}));
		}
		Save(account, AccountData(account));
	}
}

void ForgetDeleted(not_null<const HistoryItem*> item) {
	const auto account = AccountId(item->history());
	auto &data = AccountData(account);
	if (data.records.erase(KeyFor(item))) {
		Save(account, data);
	}
}

void ForgetDeletedHistory(not_null<History*> history) {
	const auto account = AccountId(history);
	auto &data = AccountData(account);
	const auto peer = quint64(history->peer->id.value);
	auto removed = false;
	for (auto i = data.records.begin(); i != data.records.end();) {
		if (i->first.first == peer) {
			i = data.records.erase(i);
			removed = true;
		} else {
			++i;
		}
	}
	if (removed) {
		Save(account, data);
	}
}

void PaintMaybeDeleted(
		QPainter &p,
		not_null<HistoryView::Element*> view,
		Fn<void()> draw) {
	const auto &settings = Settings::Get();
	if (!settings.keepDeleted() || !IsDeleted(view->data())) {
		draw();
		return;
	}

	const auto previous = p.opacity();
	p.setOpacity(previous * settings.deletedOpacity() / 100.);
	draw();
	p.setOpacity(previous);

	if (const auto icon = IconFor(settings.deletedIcon())) {
		const auto inner = view->innerGeometry();
		const auto x = view->hasOutLayout()
			? (inner.x() - icon->width() - kIconGap)
			: (inner.x() + inner.width() + kIconGap);
		const auto y = inner.y() + inner.height() - icon->height();
		icon->paint(p, x, y, view->width());
	}
}

QVector<MTPMessage> RestoreDeleted(
		not_null<History*> history,
		const QVector<MTPMessage> &slice,
		bool older) {
	if (!Settings::Get().keepDeleted()) {
		return slice;
	}
	const auto &records = AccountData(AccountId(history)).records;
	const auto peer = quint64(history->peer->id.value);
	if (records.lower_bound(Key(peer, 0))
		== records.upper_bound(
			Key(peer, std::numeric_limits<qint64>::max()))) {
		return slice;
	}

	constexpr auto kNoLimit = std::numeric_limits<qint64>::max();
	auto sliceMin = kNoLimit;
	auto sliceMax = qint64(0);
	for (const auto &message : slice) {
		const auto id = qint64(IdFromMessage(message).bare);
		sliceMin = std::min(sliceMin, id);
		sliceMax = std::max(sliceMax, id);
	}

	// The range of ids this slice covers, so that every saved message
	// lands exactly once between its neighbors.
	auto lower = qint64(0);
	auto upper = kNoLimit;
	if (older) {
		lower = slice.isEmpty() ? 0 : sliceMin;
		const auto loaded = qint64(history->minMsgId().bare);
		if (loaded > 0) {
			upper = loaded;
		} else if (!slice.isEmpty()) {
			const auto last = history->lastMessage();
			if (last && sliceMax < qint64(last->id.bare)) {
				upper = sliceMax; // Not the newest page.
			}
		}
	} else {
		lower = qint64(history->maxMsgId().bare);
		if (!lower) {
			lower = slice.isEmpty() ? 0 : sliceMin;
		}
		upper = slice.isEmpty() ? kNoLimit : sliceMax;
	}

	auto result = slice;
	for (auto i = records.upper_bound(Key(peer, lower))
		; i != records.end() && i->first.first == peer
		; ++i) {
		const auto id = i->first.second;
		if (id >= upper) {
			break;
		}
		const auto existing = history->owner().message(
			history->peer->id,
			MsgId(id));
		if (existing && existing->mainView()) {
			continue;
		}
		result.push_back(Restored(history, id, i->second));
	}
	if (result.size() != slice.size()) {
		// The history expects the newest message first.
		std::stable_sort(
			result.begin(),
			result.end(),
			[](const MTPMessage &a, const MTPMessage &b) {
				return IdFromMessage(a) > IdFromMessage(b);
			});
	}
	return result;
}

} // namespace DiveGram
