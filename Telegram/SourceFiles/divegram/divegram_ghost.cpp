/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#include "divegram/divegram_ghost.h"

#include "apiwrap.h"
#include "data/data_channel.h"
#include "data/data_peer.h"
#include "divegram/divegram_settings.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_session.h"

namespace DiveGram {

void MarkReadAfterAction(not_null<HistoryItem*> item) {
	const auto &settings = Settings::Get();
	if (!settings.markReadAfterAction() || !item->isRegular()) {
		return;
	}
	const auto history = item->history();
	const auto peer = history->peer;
	if (!settings.hideReadFor(peer)) {
		return;
	}
	const auto api = &history->session().api();
	if (const auto channel = peer->asChannel()) {
		const auto finish = [] {};
		api->request(MTPchannels_ReadHistory(
			channel->inputChannel(),
			MTP_int(item->id)
		)).done(finish).fail(finish).send();
	} else {
		api->request(MTPmessages_ReadHistory(
			peer->input(),
			MTP_int(item->id)
		)).done([=](const MTPmessages_AffectedMessages &result) {
			api->applyAffectedMessages(peer, result);
		}).send();
	}
}

} // namespace DiveGram
