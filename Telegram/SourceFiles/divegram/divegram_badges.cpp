/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#include "divegram/divegram_badges.h"

#include "base/flat_map.h"
#include "data/data_peer.h"

#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QStandardPaths>
#include <QtCore/QUrl>
#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>

#include <cmath>

namespace DiveGram {
namespace {

const auto kBadgesUrl = u"https://raw.githubusercontent.com/sdvgshni/kfkfkdfkkedk/main/badges.json"_q;
constexpr auto kRefreshEvery = qint64(6 * 3600);
constexpr auto kMaxImageBytes = 2 * 1024 * 1024;
constexpr auto kMaxCacheEntries = 200;

struct BadgeInfo {
	QString title;
	QString imageUrl;
	bool filled = false;
	QImage image;
};

struct State {
	base::flat_map<uint64, QString> users;
	base::flat_map<QString, BadgeInfo> badges;
	base::flat_map<QString, QImage> cache;
	QNetworkAccessManager network;
	qint64 lastRefresh = 0;
	bool started = false;
};

[[nodiscard]] State &Data() {
	static auto instance = new State();
	return *instance;
}

[[nodiscard]] QString CacheDir() {
	const auto dir = QStandardPaths::writableLocation(
		QStandardPaths::GenericDataLocation) + u"/DiveGram/badges"_q;
	QDir().mkpath(dir);
	return dir;
}

[[nodiscard]] QString JsonPath() {
	return CacheDir() + u"/badges.json"_q;
}

[[nodiscard]] QString ImagePath(const QString &id) {
	return CacheDir() + u"/"_q + id + u".png"_q;
}

[[nodiscard]] bool SafeId(const QString &id) {
	if (id.isEmpty() || id.size() > 64) {
		return false;
	}
	for (const auto ch : id) {
		if (!ch.isLetterOrNumber() && ch != '_' && ch != '-') {
			return false;
		}
	}
	return true;
}

[[nodiscard]] bool SafeFileName(const QString &name) {
	if (name.isEmpty() || name.size() > 80 || !name.endsWith(u".png"_q)) {
		return false;
	}
	for (const auto ch : name) {
		if (!ch.isLetterOrNumber()
			&& ch != '_'
			&& ch != '-'
			&& ch != '.') {
			return false;
		}
	}
	return true;
}

void WriteFile(const QString &path, const QByteArray &bytes) {
	auto file = QFile(path);
	if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		file.write(bytes);
	}
}

void RepaintAll() {
	for (const auto widget : QApplication::topLevelWidgets()) {
		widget->update();
	}
}

bool Apply(const QByteArray &json) {
	const auto document = QJsonDocument::fromJson(json);
	if (!document.isObject()) {
		return false;
	}
	const auto root = document.object();
	auto &state = Data();

	auto badges = base::flat_map<QString, BadgeInfo>();
	const auto badgesObject = root.value(u"badges"_q).toObject();
	for (auto i = badgesObject.begin(); i != badgesObject.end(); ++i) {
		const auto id = i.key();
		if (!SafeId(id)) {
			continue;
		}
		const auto object = i.value().toObject();
		auto info = BadgeInfo();
		info.title = object.value(u"title"_q).toString();
		info.imageUrl = object.value(u"image"_q).toString();
		info.filled = object.value(u"filled"_q).toBool(false);
		const auto old = state.badges.find(id);
		if (old != state.badges.end()
			&& old->second.imageUrl == info.imageUrl) {
			info.image = old->second.image;
		}
		badges.emplace_or_assign(id, std::move(info));
	}

	auto users = base::flat_map<uint64, QString>();
	const auto usersObject = root.value(u"users"_q).toObject();
	for (auto i = usersObject.begin(); i != usersObject.end(); ++i) {
		const auto userId = i.key().toULongLong();
		if (userId) {
			users.emplace_or_assign(userId, i.value().toString());
		}
	}

	state.badges = std::move(badges);
	state.users = std::move(users);
	state.cache.clear();
	return true;
}

// The images shipped inside the client.
[[nodiscard]] QImage BuiltinImage(const BadgeInfo &info) {
	const auto name = QUrl(info.imageUrl).fileName();
	return SafeFileName(name)
		? QImage(u":/gui/badges/"_q + name)
		: QImage();
}

// Prefers the downloaded copy, falls back to the built-in one.
void LoadImages() {
	auto &state = Data();
	for (auto &[id, info] : state.badges) {
		if (!info.image.isNull()) {
			continue;
		}
		auto image = QImage(ImagePath(id));
		if (image.isNull()) {
			image = BuiltinImage(info);
		}
		if (!image.isNull()) {
			info.image = std::move(image);
		}
	}
	state.cache.clear();
}

void DownloadImage(const QString &id, const QString &url) {
	if (!SafeId(id) || !url.startsWith(u"https://"_q)) {
		return;
	}
	auto request = QNetworkRequest(QUrl(url));
	request.setAttribute(
		QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::NoLessSafeRedirectPolicy);
	auto &state = Data();
	const auto reply = state.network.get(request);
	QObject::connect(reply, &QNetworkReply::finished, &state.network, [=] {
		reply->deleteLater();
		if (reply->error() != QNetworkReply::NoError) {
			return;
		}
		const auto bytes = reply->read(kMaxImageBytes + 1);
		if (bytes.isEmpty() || bytes.size() > kMaxImageBytes) {
			return;
		}
		auto image = QImage::fromData(bytes);
		if (image.isNull()) {
			return;
		}
		WriteFile(ImagePath(id), bytes);
		auto &state = Data();
		const auto i = state.badges.find(id);
		if (i == state.badges.end()) {
			return;
		}
		i->second.image = std::move(image);
		state.cache.clear();
		RepaintAll();
	});
}

void Refresh() {
	auto &state = Data();
	state.lastRefresh = QDateTime::currentSecsSinceEpoch();
	auto request = QNetworkRequest(QUrl(kBadgesUrl));
	request.setAttribute(
		QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::NoLessSafeRedirectPolicy);
	const auto reply = state.network.get(request);
	QObject::connect(reply, &QNetworkReply::finished, &state.network, [=] {
		reply->deleteLater();
		if (reply->error() != QNetworkReply::NoError) {
			return;
		}
		const auto bytes = reply->readAll();
		if (!Apply(bytes)) {
			return;
		}
		WriteFile(JsonPath(), bytes);
		LoadImages();
		for (const auto &[id, info] : Data().badges) {
			DownloadImage(id, info.imageUrl);
		}
		RepaintAll();
	});
}

void EnsureStarted() {
	auto &state = Data();
	if (!state.started) {
		state.started = true;
		// 1. The list shipped with the client.
		auto builtin = QFile(u":/gui/badges/badges.json"_q);
		if (builtin.open(QIODevice::ReadOnly)) {
			Apply(builtin.readAll());
		}
		// 2. A fresher copy downloaded earlier, if there is one.
		auto cached = QFile(JsonPath());
		if (cached.open(QIODevice::ReadOnly)) {
			Apply(cached.readAll());
		}
		LoadImages();
		// 3. Check for updates in the background.
		Refresh();
		return;
	}
	if (QDateTime::currentSecsSinceEpoch() - state.lastRefresh
		> kRefreshEvery) {
		Refresh();
	}
}

[[nodiscard]] const BadgeInfo *Find(PeerData *peer) {
	if (!peer || !peer->isUser()) {
		return nullptr;
	}
	EnsureStarted();
	const auto &state = Data();
	const auto user = state.users.find(peerToUser(peer->id).bare);
	if (user == state.users.end()) {
		return nullptr;
	}
	const auto badge = state.badges.find(user->second);
	return (badge != state.badges.end()) ? &badge->second : nullptr;
}

} // namespace

bool HasBadge(PeerData *peer) {
	return Find(peer) != nullptr;
}

void PaintBadge(
		QPainter &p,
		PeerData *peer,
		int x,
		int y,
		int size,
		const QColor &tint) {
	const auto badge = Find(peer);
	if (!badge || badge->image.isNull() || size <= 0) {
		return;
	}
	auto &state = Data();
	const auto ratio = p.device()->devicePixelRatio();
	const auto pixels = int(std::lround(size * ratio));
	auto key = badge->imageUrl
		+ u"|"_q
		+ QString::number(pixels);
	if (!badge->filled) {
		key += u"|"_q + QString::number(tint.rgba(), 16);
	}
	auto i = state.cache.find(key);
	if (i == state.cache.end()) {
		if (state.cache.size() > kMaxCacheEntries) {
			state.cache.clear();
		}
		auto image = badge->image.scaled(
			pixels,
			pixels,
			Qt::KeepAspectRatio,
			Qt::SmoothTransformation
		).convertToFormat(QImage::Format_ARGB32_Premultiplied);
		if (!badge->filled) {
			auto q = QPainter(&image);
			q.setCompositionMode(QPainter::CompositionMode_SourceIn);
			q.fillRect(image.rect(), tint);
		}
		image.setDevicePixelRatio(ratio);
		i = state.cache.emplace(key, std::move(image)).first;
	}
	p.drawImage(QPoint(x, y), i->second);
}

} // namespace DiveGram