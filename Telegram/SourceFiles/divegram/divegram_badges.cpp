/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#include "divegram/divegram_badges.h"

#include "base/flat_map.h"
#include "data/data_peer.h"
#include "styles/palette.h"
#include "styles/style_layers.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QPointer>
#include <QtCore/QStandardPaths>
#include <QtCore/QUrl>
#include <QtCore/QVariantAnimation>
#include <QtGui/QColor>
#include <QtGui/QFontMetrics>
#include <QtGui/QImage>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPaintEvent>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>

#include <algorithm>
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
	QObject *filter = nullptr;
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

[[nodiscard]] const BadgeInfo *FindBadgeById(uint64 userId) {
	const auto &state = Data();
	const auto user = state.users.find(userId);
	if (user == state.users.end()) {
		return nullptr;
	}
	const auto badge = state.badges.find(user->second);
	return (badge != state.badges.end()) ? &badge->second : nullptr;
}

struct BadgeHit {
	QPointer<QWidget> widget;
	QRect rect;
	uint64 userId = 0;
};

std::vector<BadgeHit> &Hits() {
	static auto result = std::vector<BadgeHit>();
	return result;
}

void RemoveHits(QWidget *widget, const QRect &repainted = QRect()) {
	auto &hits = Hits();
	hits.erase(std::remove_if(hits.begin(), hits.end(), [&](const BadgeHit &hit) {
		if (hit.widget.isNull()) {
			return true;
		} else if (hit.widget.data() != widget) {
			return false;
		}
		return repainted.isEmpty() || hit.rect.intersects(repainted);
	}), hits.end());
}

void RegisterHit(
		const QPainter &p,
		QWidget *widget,
		const QRect &rect,
		uint64 userId) {
	const auto transform = p.worldTransform();
	const auto mapped = QRectF(
		transform.map(QPointF(rect.topLeft())),
		transform.map(QPointF(rect.bottomRight()))
	).toAlignedRect();
	auto &hits = Hits();
	const auto same = std::find_if(hits.begin(), hits.end(), [&](const BadgeHit &hit) {
		return hit.widget.data() == widget
			&& hit.rect == mapped
			&& hit.userId == userId;
	});
	if (same == hits.end()) {
		hits.push_back({ widget, mapped, userId });
	}
}

constexpr auto kPopupCardWidth = 320;
constexpr auto kPopupPadding = 24;
constexpr auto kPopupIcon = 72;
constexpr auto kPopupGap = 16;
constexpr auto kPopupRadius = 14;

class BadgeOverlay final : public QWidget {
public:
	BadgeOverlay(QWidget *window, QString title, QImage image)
	: QWidget(window)
	, _title(std::move(title))
	, _image(std::move(image)) {
		setAttribute(Qt::WA_TranslucentBackground);
		_padding = style::ConvertScale(kPopupPadding);
		_width = style::ConvertScale(kPopupCardWidth);
		_iconSize = _image.isNull() ? 0 : style::ConvertScale(kPopupIcon);
		_gap = _iconSize ? style::ConvertScale(kPopupGap) : 0;
		_radius = style::ConvertScale(kPopupRadius);
		const auto metrics = QFontMetrics(st::boxLabelStyle.font);
		_textRect = metrics.boundingRect(
			QRect(0, 0, _width - 2 * _padding, 2000),
			Qt::TextWordWrap,
			_title);
		_height = _padding + _iconSize + _gap + _textRect.height() + _padding;
		scaleIcon();

		window->installEventFilter(this);
		_animation = new QVariantAnimation(this);
		_animation->setDuration(150);
		_animation->setStartValue(0.);
		_animation->setEndValue(1.);
		_animation->setEasingCurve(QEasingCurve::OutCubic);
		QObject::connect(
			_animation,
			&QVariantAnimation::valueChanged,
			this,
			[this](const QVariant &value) {
				_fade = value.toReal();
				update();
			});
		QObject::connect(
			_animation,
			&QVariantAnimation::finished,
			this,
			[this] {
				if (_closing) {
					deleteLater();
				}
			});
	}

	void open() {
		setGeometry(parentWidget()->rect());
		show();
		raise();
		_animation->start();
	}

	void dismiss() {
		if (_closing) {
			return;
		}
		_closing = true;
		_animation->stop();
		_animation->setDuration(110);
		_animation->setEasingCurve(QEasingCurve::InCubic);
		_animation->setStartValue(_fade);
		_animation->setEndValue(0.);
		_animation->start();
	}

	[[nodiscard]] bool contains(const QPoint &global) const {
		return cardRect().contains(mapFromGlobal(global));
	}

protected:
	void paintEvent(QPaintEvent *) override {
		auto p = QPainter(this);
		p.setOpacity(_fade);
		p.fillRect(rect(), st::layerBg->c);
		p.setRenderHint(QPainter::Antialiasing);

		const auto card = cardRect();
		p.setPen(Qt::NoPen);
		const auto steps = style::ConvertScale(8);
		for (auto i = steps; i > 0; --i) {
			const auto expand = qreal(i);
			p.setBrush(QColor(0, 0, 0, int(34 * (1. - i / qreal(steps + 1)))));
			p.drawRoundedRect(
				QRectF(card).adjusted(
					-expand,
					-expand,
					expand,
					expand + style::ConvertScale(2)),
				_radius + expand,
				_radius + expand);
		}
		p.setBrush(st::boxBg->c);
		p.setPen(QPen(st::shadowFg->c, 1.));
		p.drawRoundedRect(
			QRectF(card).adjusted(0.5, 0.5, -0.5, -0.5),
			_radius,
			_radius);

		auto top = card.top() + _padding;
		if (!_icon.isNull()) {
			const auto left = card.left() + (card.width() - _iconSize) / 2;
			p.drawImage(QPoint(left, top), _icon);
			top += _iconSize + _gap;
		}
		p.setFont(st::boxLabelStyle.font);
		p.setPen(st::boxTextFg->c);
		p.drawText(
			QRect(
				card.left() + _padding,
				top,
				card.width() - 2 * _padding,
				_textRect.height() + 2),
			Qt::TextWordWrap | Qt::AlignHCenter,
			_title);
	}

	void mousePressEvent(QMouseEvent *e) override {
		if (!cardRect().contains(e->pos())) {
			dismiss();
		}
	}

	bool eventFilter(QObject *object, QEvent *event) override {
		if (object == parentWidget()) {
			if (event->type() == QEvent::Resize) {
				setGeometry(parentWidget()->rect());
			} else if (event->type() == QEvent::ChildAdded) {
				raise();
			}
		}
		return false;
	}

private:
	void scaleIcon() {
		if (_iconSize <= 0 || _image.isNull()) {
			return;
		}
		const auto ratio = devicePixelRatioF();
		const auto pixels = int(std::lround(_iconSize * ratio));
		_icon = _image.scaled(
			pixels,
			pixels,
			Qt::KeepAspectRatio,
			Qt::SmoothTransformation);
		_icon.setDevicePixelRatio(ratio);
	}

	[[nodiscard]] QRect cardRect() const {
		return QRect(
			(width() - _width) / 2,
			(height() - _height) / 2,
			_width,
			_height);
	}

	QString _title;
	QImage _image;
	QImage _icon;
	QRect _textRect;
	QVariantAnimation *_animation = nullptr;
	int _padding = 0;
	int _width = 0;
	int _height = 0;
	int _iconSize = 0;
	int _gap = 0;
	int _radius = 0;
	qreal _fade = 0.;
	bool _closing = false;
};

QPointer<BadgeOverlay> GlobalOverlay;

[[nodiscard]] QWidget *PopupWindow(QWidget *context) {
	auto window = context ? context->window() : nullptr;
	const auto usable = [](QWidget *widget) {
		return widget
			&& widget->isWindow()
			&& widget->isVisible()
			&& widget->windowType() != Qt::Popup
			&& widget->windowType() != Qt::ToolTip;
	};
	if (!usable(window)) {
		window = QApplication::activeWindow();
	}
	if (!usable(window)) {
		window = nullptr;
		for (const auto candidate : QApplication::topLevelWidgets()) {
			if (!usable(candidate)) {
				continue;
			}
			window = candidate;
			if (candidate->isActiveWindow()) {
				break;
			}
		}
	}
	return window;
}

void ShowPopup(uint64 userId, QWidget *context) {
	const auto badge = FindBadgeById(userId);
	if (!badge) {
		return;
	}
	const auto window = PopupWindow(context);
	if (!window) {
		return;
	}
	const auto title = badge->title.isEmpty() ? u"DiveGram"_q : badge->title;
	if (GlobalOverlay) {
		delete GlobalOverlay.data();
	}
	auto overlay = new BadgeOverlay(window, title, badge->image);
	GlobalOverlay = overlay;
	overlay->open();
}

bool TryShowPopup(QPoint global) {
	auto &hits = Hits();
	for (auto i = hits.size(); i != 0; --i) {
		const auto &hit = hits[i - 1];
		const auto widget = hit.widget.data();
		if (!widget || !widget->isVisible() || !widget->isEnabled()) {
			continue;
		}
		if (!Data().users.contains(hit.userId)) {
			continue;
		}
		if (hit.rect.contains(widget->mapFromGlobal(global))) {
			ShowPopup(hit.userId, widget);
			return true;
		}
	}
	return false;
}

class BadgeClickFilter final : public QObject {
public:
	bool eventFilter(QObject *object, QEvent *event) override {
		const auto type = event->type();
		if (type == QEvent::Paint) {
			if (const auto widget = qobject_cast<QWidget*>(object)) {
				const auto e = static_cast<QPaintEvent*>(event);
				RemoveHits(widget, e->rect());
			}
			return false;
		}
		if (const auto overlay = GlobalOverlay.data()) {
			if (overlay->isVisible()) {
				return filterPopup(overlay, event);
			}
		}
		if (type != QEvent::MouseButtonPress
			&& type != QEvent::MouseButtonRelease) {
			return false;
		}
		const auto e = static_cast<QMouseEvent*>(event);
		if (e->button() != Qt::LeftButton) {
			return false;
		}
		if (type == QEvent::MouseButtonPress) {
			_consumed = TryShowPopup(e->globalPosition().toPoint());
			return _consumed;
		}
		if (_consumed) {
			_consumed = false;
			return true;
		}
		return false;
	}

private:
	bool filterPopup(BadgeOverlay *overlay, QEvent *event) {
		const auto type = event->type();
		if (type == QEvent::KeyPress) {
			if (static_cast<QKeyEvent*>(event)->key() != Qt::Key_Escape) {
				return false;
			}
			overlay->dismiss();
			return true;
		} else if (type == QEvent::Wheel) {
			return true;
		} else if (type == QEvent::MouseButtonPress
			|| type == QEvent::MouseButtonDblClick) {
			const auto e = static_cast<QMouseEvent*>(event);
			if (!overlay->contains(e->globalPosition().toPoint())) {
				overlay->dismiss();
			}
			return true;
		} else if (type == QEvent::MouseButtonRelease) {
			return true;
		}
		return false;
	}

	bool _consumed = false;
};

void EnsureStarted() {
	auto &state = Data();
	if (!state.filter) {
		state.filter = new BadgeClickFilter();
		if (const auto app = QCoreApplication::instance()) {
			app->installEventFilter(state.filter);
		}
	}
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
	if (const auto widget = dynamic_cast<QWidget*>(p.device())) {
		RegisterHit(p, widget, QRect(x, y, size, size), peerToUser(peer->id).bare);
	}
}

ClickHandlerPtr BadgeLink(PeerData *peer) {
	if (!HasBadge(peer)) {
		return nullptr;
	}
	const auto userId = peerToUser(peer->id).bare;
	return std::make_shared<LambdaClickHandler>([=] {
		ShowPopup(userId, nullptr);
	});
}

} // namespace DiveGram