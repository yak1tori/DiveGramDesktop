/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#pragma once

#include "base/basic_types.h"

class PeerData;

#include <QtCore/QString>

namespace DiveGram {

class Settings final {
public:
	[[nodiscard]] static Settings &Get();

	[[nodiscard]] bool hideOnline() const {
		return _hideOnline;
	}
	[[nodiscard]] bool hideRead() const {
		return _hideRead;
	}
	[[nodiscard]] bool hideTyping() const {
		return _hideTyping;
	}
	[[nodiscard]] bool hideUploadProgress() const {
		return _hideUploadProgress;
	}
	[[nodiscard]] bool hideReadStories() const {
		return _hideReadStories;
	}
	[[nodiscard]] bool ghostMode() const {
		return _hideOnline
			&& _hideRead
			&& _hideReadGroups
			&& _hideReadChannels
			&& _hideTyping
			&& _hideUploadProgress
			&& _hideReadStories;
	}
	[[nodiscard]] bool markReadAfterAction() const {
		return _markReadAfterAction;
	}
	[[nodiscard]] bool keepDeleted() const {
		return _keepDeleted;
	}
	[[nodiscard]] int deletedOpacity() const {
		return _deletedOpacity;
	}
	[[nodiscard]] int deletedIcon() const {
		return _deletedIcon;
	}
	[[nodiscard]] bool keepEdits() const {
		return _keepEdits;
	}
	[[nodiscard]] bool hideAds() const {
		return _hideAds;
	}
	[[nodiscard]] bool localPremium() const {
		return _localPremium;
	}

	[[nodiscard]] bool typingInGroups() const {
		return _typingInGroups;
	}
	[[nodiscard]] bool emojiBridge() const {
		return true;
	}
	[[nodiscard]] bool hideReadGroups() const {
		return _hideReadGroups;
	}
	[[nodiscard]] bool hideReadChannels() const {
		return _hideReadChannels;
	}
	[[nodiscard]] bool lowPriority() const {
		return _lowPriority;
	}
	[[nodiscard]] bool interFont() const {
		return _interFont;
	}
	[[nodiscard]] bool hideReadFor(not_null<PeerData*> peer) const;

	void setHideOnline(bool value);
	void setHideRead(bool value);
	void setHideTyping(bool value);
	void setHideUploadProgress(bool value);
	void setHideReadStories(bool value);
	void setGhostMode(bool value);
	void setMarkReadAfterAction(bool value);
	void setKeepDeleted(bool value);
	void setDeletedOpacity(int percent);
	void setDeletedIcon(int index);
	void setKeepEdits(bool value);
	void setHideAds(bool value);
	void setLocalPremium(bool value);
	void setTypingInGroups(bool value);
	void setHideReadGroups(bool value);
	void setHideReadChannels(bool value);
	void setLowPriority(bool value);
	void setInterFont(bool value);

private:
	Settings() = default;

	void load();
	void save() const;
	[[nodiscard]] static QString Path();

	bool _hideOnline = false;
	bool _hideRead = false;
	bool _hideTyping = false;
	bool _hideUploadProgress = false;
	bool _hideReadStories = false;
	bool _markReadAfterAction = false;
	bool _keepDeleted = false;
	int _deletedOpacity = 55;
	int _deletedIcon = 1;
	bool _keepEdits = false;
	bool _hideAds = false;
	bool _localPremium = false;
	bool _typingInGroups = true;
	bool _hideReadGroups = false;
	bool _hideReadChannels = false;
	bool _lowPriority = true;
	bool _interFont = true;

};

} // namespace DiveGram