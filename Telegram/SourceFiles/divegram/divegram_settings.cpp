/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#include "divegram/divegram_settings.h"

#include <algorithm>

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QStandardPaths>
#include "data/data_peer.h"

namespace DiveGram {

Settings &Settings::Get() {
	static auto instance = [] {
		auto result = Settings();
		result.load();
		return result;
	}();
	return instance;
}

QString Settings::Path() {
	const auto dir = QStandardPaths::writableLocation(
		QStandardPaths::GenericDataLocation) + u"/DiveGram"_q;
	QDir().mkpath(dir);
	return dir + u"/settings.json"_q;
}

void Settings::load() {
	auto file = QFile(Path());
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	const auto document = QJsonDocument::fromJson(file.readAll());
	if (!document.isObject()) {
		return;
	}
	const auto object = document.object();
	_hideOnline = object.value(u"hide_online"_q).toBool(_hideOnline);
	_hideRead = object.value(u"hide_read"_q).toBool(_hideRead);
	_hideTyping = object.value(u"hide_typing"_q).toBool(_hideTyping);
	_keepDeleted = object.value(u"keep_deleted"_q).toBool(_keepDeleted);
	_deletedOpacity = std::clamp(
		object.value(u"deleted_opacity"_q).toInt(55),
		10,
		100);
	_deletedIcon = std::clamp(
		object.value(u"deleted_icon"_q).toInt(1),
		0,
		4);
	_keepEdits = object.value(u"keep_edits"_q).toBool(_keepEdits);
	_hideAds = object.value(u"hide_ads"_q).toBool(_hideAds);
	_localPremium = object.value(u"local_premium"_q).toBool(_localPremium);
	_typingInGroups = object.value(u"typing_in_groups"_q).toBool(
		_typingInGroups);
	_emojiBridge = object.value(u"emoji_bridge"_q).toBool(_emojiBridge);
	_hideReadGroups = object.value(u"hide_read_groups"_q).toBool(
		_hideReadGroups);
	_hideReadChannels = object.value(u"hide_read_channels"_q).toBool(
		_hideReadChannels);
	_lowPriority = object.value(u"low_priority"_q).toBool(_lowPriority);
	_interFont = object.value(u"inter_font"_q).toBool(_interFont);
	_foldersTopDone = object.value(u"folders_top_done"_q).toBool(_foldersTopDone);
}


void Settings::save() const {
	auto object = QJsonObject();
	object.insert(u"hide_online"_q, _hideOnline);
	object.insert(u"hide_read"_q, _hideRead);
	object.insert(u"hide_typing"_q, _hideTyping);
	object.insert(u"keep_deleted"_q, _keepDeleted);
	object.insert(u"deleted_opacity"_q, _deletedOpacity);
	object.insert(u"deleted_icon"_q, _deletedIcon);
	object.insert(u"keep_edits"_q, _keepEdits);
	object.insert(u"hide_ads"_q, _hideAds);
	object.insert(u"local_premium"_q, _localPremium);
	object.insert(u"typing_in_groups"_q, _typingInGroups);
	object.insert(u"emoji_bridge"_q, _emojiBridge);
	object.insert(u"hide_read_groups"_q, _hideReadGroups);
	object.insert(u"hide_read_channels"_q, _hideReadChannels);
	object.insert(u"low_priority"_q, _lowPriority);
	object.insert(u"inter_font"_q, _interFont);
	object.insert(u"folders_top_done"_q, _foldersTopDone);

	auto file = QFile(Path());
	if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		return;
	}
	file.write(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

void Settings::setFoldersTopDone(bool value) {
	if (_foldersTopDone != value) {
		_foldersTopDone = value;
		save();
	}
}

void Settings::setHideOnline(bool value) {
	if (_hideOnline != value) {
		_hideOnline = value;
		save();
	}
}

void Settings::setHideRead(bool value) {
	if (_hideRead != value) {
		_hideRead = value;
		save();
	}
}

void Settings::setHideTyping(bool value) {
	if (_hideTyping != value) {
		_hideTyping = value;
		save();
	}
}

void Settings::setKeepDeleted(bool value) {
	if (_keepDeleted != value) {
		_keepDeleted = value;
		save();
	}
}

void Settings::setDeletedOpacity(int percent) {
	percent = std::clamp(percent, 10, 100);
	if (_deletedOpacity != percent) {
		_deletedOpacity = percent;
		save();
	}
}

void Settings::setDeletedIcon(int index) {
	index = std::clamp(index, 0, 4);
	if (_deletedIcon != index) {
		_deletedIcon = index;
		save();
	}
}

void Settings::setKeepEdits(bool value) {
	if (_keepEdits != value) {
		_keepEdits = value;
		save();
	}
}

void Settings::setHideAds(bool value) {
	if (_hideAds != value) {
		_hideAds = value;
		save();
	}
}

void Settings::setLocalPremium(bool value) {
	if (_localPremium != value) {
		_localPremium = value;
		save();
	}
}

void Settings::setTypingInGroups(bool value) {
	if (_typingInGroups != value) {
		_typingInGroups = value;
		save();
	}
}

void Settings::setEmojiBridge(bool value) {
	if (_emojiBridge != value) {
		_emojiBridge = value;
		save();
	}
}

bool Settings::hideReadFor(not_null<PeerData*> peer) const {
	if (peer->isUser()) {
		return _hideRead;
	} else if (peer->isBroadcast()) {
		return _hideReadChannels;
	}
	return _hideReadGroups;
}

void Settings::setHideReadGroups(bool value) {
	if (_hideReadGroups != value) {
		_hideReadGroups = value;
		save();
	}
}

void Settings::setHideReadChannels(bool value) {
	if (_hideReadChannels != value) {
		_hideReadChannels = value;
		save();
	}
}

void Settings::setLowPriority(bool value) {
	if (_lowPriority != value) {
		_lowPriority = value;
		save();
	}
}

void Settings::setInterFont(bool value) {
	if (_interFont != value) {
		_interFont = value;
		save();
	}
}

} // namespace DiveGram