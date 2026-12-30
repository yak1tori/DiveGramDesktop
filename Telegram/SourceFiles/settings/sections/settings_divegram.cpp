/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#include "settings/sections/settings_divegram.h"

#include "base/weak_ptr.h"
#include "core/application.h"
#include "core/click_handler_types.h"
#include "core/core_settings.h"
#include "divegram/divegram_settings.h"
#include "lang/lang_keys.h"
#include "settings/settings_common_session.h"
#include "ui/basic_click_handlers.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/chat_filters_tabs_mode.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/main_window.h"
#include "window/window_session_controller.h"
#include "ui/widgets/continuous_sliders.h"
#include "divegram/divegram_deleted.h"

#include <QtGui/QMouseEvent>

#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_background_preview_box.h"
#include "styles/style_edit_peer_members.h"
#include "styles/style_settings_local_storage.h"
#include "divegram/divegram_performance.h"

namespace Settings {
namespace {

constexpr auto kLogoSize = 112;
constexpr auto kLogoSkip = 24;

struct LinkEntry {
	QString title;
	QString label;
	QString url;
	const style::icon *icon = nullptr;
};

void OpenLink(
		not_null<Window::SessionController*> window,
		const QString &url) {
	UrlClickHandler::Open(url, QVariant::fromValue(ClickHandlerContext{
		.sessionWindow = base::make_weak(window),
	}));
}

void AddLinks(
		not_null<Ui::VerticalLayout*> content,
		not_null<Window::SessionController*> window,
		const QString &header,
		const std::vector<LinkEntry> &entries) {
	Ui::AddSubsectionTitle(content, rpl::single(header));
	for (const auto &entry : entries) {
		const auto button = AddButtonWithLabel(
			content,
			rpl::single(entry.title),
			rpl::single(entry.label),
			st::settingsButton,
			{ entry.icon });
		button->addClickHandler([=, url = entry.url] {
			OpenLink(window, url);
		});
	}
	Ui::AddSkip(content);
	Ui::AddDivider(content);
	Ui::AddSkip(content);
}

void AddToggle(
		not_null<Ui::VerticalLayout*> container,
		const QString &title,
		bool checked,
		Fn<void(bool)> apply) {
	const auto button = AddButtonWithIcon(
		container,
		rpl::single(title),
		st::settingsButtonNoIcon);
	button->toggleOn(rpl::single(checked));
	button->toggledValue(
	) | rpl::on_next([=](bool value) {
		apply(value);
	}, button->lifetime());
}

class DeletedPreview final : public Ui::RpWidget {
public:
	explicit DeletedPreview(QWidget *parent)
	: Ui::RpWidget(parent) {
		paintRequest(
		) | rpl::on_next([=] {
			paintPreview();
		}, lifetime());
	}

	void refresh() {
		update();
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return style::ConvertScale(92);
	}

private:
	void paintPreview() {
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		const auto &settings = DiveGram::Settings::Get();
		const auto area = rect();
		const auto radius = style::ConvertScale(12);
		const auto pad = style::ConvertScale(10);
		const auto chip = style::ConvertScale(28);
		const auto textPad = style::ConvertScale(12);

		p.setPen(Qt::NoPen);
		p.setBrush(st::windowBgOver);
		p.drawRoundedRect(area, radius, radius);

		p.setFont(st::normalFont);
		const auto drawBubble = [&](
				const QString &text,
				bool outgoing,
				float64 opacity) {
			const auto width = st::normalFont->width(text) + textPad * 2;
			const auto bubble = QRect(
				outgoing ? (area.right() - pad - width) : (area.left() + pad),
				outgoing ? (area.top() + pad + chip + pad) : (area.top() + pad),
				width,
				chip);
			p.setOpacity(opacity);
			p.setPen(Qt::NoPen);
			p.setBrush(st::windowBg);
			p.drawRoundedRect(bubble, chip / 2, chip / 2);
			p.setPen(st::windowFg);
			p.drawText(bubble, Qt::AlignCenter, text);
			p.setOpacity(1.);
			return bubble;
		};

		drawBubble(u"Привет! Как дела?"_q, false, 1.);
		const auto kept = settings.keepDeleted();
		const auto bubble = drawBubble(
			u"Это удалённое сообщение"_q,
			true,
			kept ? (settings.deletedOpacity() / 100.) : 1.);
		if (const auto icon = kept
			? DiveGram::DeletedIcon(settings.deletedIcon())
			: nullptr) {
			const auto gap = style::ConvertScale(6);
			icon->paint(
				p,
				bubble.left() - icon->width() - gap,
				bubble.top() + (bubble.height() - icon->height()) / 2,
				width());
		}
	}

};

class DeletedIconPicker final : public Ui::RpWidget {
public:
	explicit DeletedIconPicker(QWidget *parent)
	: Ui::RpWidget(parent) {
		paintRequest(
		) | rpl::on_next([=] {
			paintIcons();
		}, lifetime());
		events(
		) | rpl::on_next([=](not_null<QEvent*> event) {
			if (event->type() != QEvent::MouseButtonPress) {
				return;
			}
			const auto mouse = static_cast<QMouseEvent*>(event.get());
			if (mouse->button() == Qt::LeftButton) {
				select(indexAt(mouse->pos()));
			}
		}, lifetime());
	}

	void setChanged(Fn<void(int)> callback) {
		_changed = std::move(callback);
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return style::ConvertScale(58);
	}

private:
	static constexpr auto kCount = 5;

	[[nodiscard]] int indexAt(QPoint position) const {
		const auto cell = width() / kCount;
		if (!cell) {
			return -1;
		}
		const auto index = position.x() / cell;
		return (index >= 0 && index < kCount) ? index : -1;
	}

	void select(int index) {
		if (index < 0
			|| index == DiveGram::Settings::Get().deletedIcon()) {
			return;
		}
		// The highlight jumps over to the chosen icon with a spring.
		_from = highlightPosition();
		_to = index;
		DiveGram::Settings::Get().setDeletedIcon(index);
		_slide.start(
			[=] { update(); },
			0.,
			1.,
			360,
			anim::easeOutBack);
		update();
		if (_changed) {
			_changed(index);
		}
	}

	void paintIcons() {
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		const auto current = DiveGram::Settings::Get().deletedIcon();
		const auto cell = width() / kCount;
		const auto pad = style::ConvertScale(6);
		const auto selection = style::ConvertScale(10);
		if (current >= 0 && current < kCount) {
			p.setPen(Qt::NoPen);
			p.setBrush(st::windowBgOver);
			p.drawRoundedRect(
				QRectF(
					highlightPosition() * cell + pad,
					pad,
					cell - pad * 2,
					height() - pad * 2),
				selection,
				selection);
		}
		for (auto i = 0; i != kCount; ++i) {
			const auto inside = QRect(
				i * cell + pad,
				pad,
				cell - pad * 2,
				height() - pad * 2);
			if (const auto icon = DiveGram::DeletedIcon(i)) {
				icon->paint(
					p,
					inside.x() + (inside.width() - icon->width()) / 2,
					inside.y() + (inside.height() - icon->height()) / 2,
					width());
			} else {
				const auto size = style::ConvertScale(18);
				auto circle = QRectF(0, 0, size, size);
				circle.moveCenter(inside.center());
				p.setBrush(Qt::NoBrush);
				p.setPen(QPen(
					st::windowSubTextFg->c,
					style::ConvertScale(1)));
				p.drawEllipse(circle);
				p.drawLine(
					circle.center() + QPointF(-size / 4., -size / 4.),
					circle.center() + QPointF(size / 4., size / 4.));
			}
		}
	}

	[[nodiscard]] float64 highlightPosition() const {
		const auto t = _slide.value(1.);
		const auto to = _slide.animating()
			? _to
			: float64(DiveGram::Settings::Get().deletedIcon());
		return _slide.animating() ? (_from + (to - _from) * t) : to;
	}

	Fn<void(int)> _changed;
	Ui::Animations::Simple _slide;
	float64 _from = 0.;
	float64 _to = 0.;

};

class DiveGramPrivacy : public Section<DiveGramPrivacy> {
public:
	DiveGramPrivacy(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();

};

DiveGramPrivacy::DiveGramPrivacy(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

rpl::producer<QString> DiveGramPrivacy::title() {
	return rpl::single(u"Режим призрака"_q);
}

void DiveGramPrivacy::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	auto &settings = DiveGram::Settings::Get();

	const auto addCheck = [&](
			const QString &text,
			bool checked,
			Fn<void(bool)> apply) {
		const auto box = content->add(
			object_ptr<Ui::Checkbox>(
				content,
				text,
				checked,
				st::settingsCheckbox),
			st::settingsCheckboxPadding);
		box->checkedChanges(
		) | rpl::on_next(std::move(apply), box->lifetime());
	};

	Ui::AddSkip(content);
	Ui::AddSubsectionTitle(content, rpl::single(u"Что скрывать"_q));
	addCheck(
		u"Статус «в сети»"_q,
		settings.hideOnline(),
		[](bool value) { DiveGram::Settings::Get().setHideOnline(value); });
	addCheck(
		u"Прочтение в личных чатах"_q,
		settings.hideRead(),
		[](bool value) { DiveGram::Settings::Get().setHideRead(value); });
	addCheck(
		u"Прочтение в группах"_q,
		settings.hideReadGroups(),
		[](bool value) { DiveGram::Settings::Get().setHideReadGroups(value); });
	addCheck(
		u"Прочтение в каналах"_q,
		settings.hideReadChannels(),
		[](bool value) {
			DiveGram::Settings::Get().setHideReadChannels(value);
		});
	addCheck(
		u"«Печатает…»"_q,
		settings.hideTyping(),
		[](bool value) { DiveGram::Settings::Get().setHideTyping(value); });
	addCheck(
		u"Прогресс загрузки"_q,
		settings.hideUploadProgress(),
		[](bool value) {
			DiveGram::Settings::Get().setHideUploadProgress(value);
		});
	addCheck(
		u"Просмотр историй"_q,
		settings.hideReadStories(),
		[](bool value) {
			DiveGram::Settings::Get().setHideReadStories(value);
		});

	Ui::AddSkip(content);
	Ui::AddSubsectionTitle(content, rpl::single(u"Действия"_q));
	addCheck(
		u"Отмечать прочитанным только то сообщение, с которым работал"_q,
		settings.markReadAfterAction(),
		[](bool value) {
			DiveGram::Settings::Get().setMarkReadAfterAction(value);
		});

	Ui::AddSkip(content);
	Ui::AddDividerText(
		content,
		rpl::single(u"Каждый пункт работает независимо. Telegram хранит "
			"одну отметку «прочитано» на аккаунт: если сообщения не "
			"отмечены на ПК, на телефоне они тоже будут непрочитанными. "
			"В группах и каналах отправитель обычно не видит галочек, "
			"поэтому имеет смысл включать режим призрака только для "
			"личных чатов. Отметка появится, когда ты сам ответишь "
			"в чате."_q));

	Ui::ResizeFitChild(this, content);
}

class DiveGramMessages : public Section<DiveGramMessages> {
public:
	DiveGramMessages(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();

};

DiveGramMessages::DiveGramMessages(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

rpl::producer<QString> DiveGramMessages::title() {
	return rpl::single(u"Сообщения"_q);
}

void DiveGramMessages::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	auto &settings = DiveGram::Settings::Get();

	const auto iconNames = std::vector<QString>{
		u"Без иконки"_q,
		u"Помечено как удалённое"_q,
		u"Скрыто от собеседника"_q,
		u"Отменено"_q,
		u"Исчезающее сообщение"_q,
	};

	Ui::AddSkip(content);
	Ui::AddSubsectionTitle(content, rpl::single(u"Удалённые сообщения"_q));

	const auto preview = content->add(
		object_ptr<DeletedPreview>(content),
		style::margins(0, 0, 0, st::settingsCheckboxesSkip));

	AddToggle(
		content,
		u"Сохранять удалённые сообщения"_q,
		settings.keepDeleted(),
		[=](bool value) {
			DiveGram::Settings::Get().setKeepDeleted(value);
			preview->refresh();
		});
	AddToggle(
		content,
		u"Сохранять историю изменений сообщений"_q,
		settings.keepEdits(),
		[](bool value) { DiveGram::Settings::Get().setKeepEdits(value); });

	const auto opacityText = [](int value) {
		return u"Прозрачность удалённых: "_q + QString::number(value) + u"%"_q;
	};
	const auto opacityLabel
		= content->lifetime().make_state<rpl::variable<QString>>(
			opacityText(settings.deletedOpacity()));
	content->add(
		object_ptr<Ui::FlatLabel>(
			content,
			opacityLabel->value(),
			st::defaultFlatLabel),
		st::localStorageLimitLabelMargin);

	const auto slider = content->add(
		object_ptr<Ui::MediaSlider>(content, st::localStorageLimitSlider),
		st::localStorageLimitMargin);
	slider->resize(st::localStorageLimitSlider.seekSize);
	slider->setPseudoDiscrete(
		91,
		[](int index) { return 10 + index; },
		settings.deletedOpacity(),
		[=](int value) {
			DiveGram::Settings::Get().setDeletedOpacity(value);
			opacityLabel->force_assign(opacityText(value));
			preview->refresh();
		});

	Ui::AddSkip(content);
	Ui::AddSubsectionTitle(
		content,
		rpl::single(u"Иконка удалённого сообщения"_q));
	const auto iconName
		= content->lifetime().make_state<rpl::variable<QString>>(
			iconNames[settings.deletedIcon()]);
	const auto picker = content->add(
		object_ptr<DeletedIconPicker>(content));
	content->add(
		object_ptr<Ui::FlatLabel>(
			content,
			iconName->value(),
			st::boxDividerLabel),
		style::margins(0, 0, 0, st::settingsCheckboxesSkip),
		style::al_top);
	picker->setChanged([=](int index) {
		iconName->force_assign(iconNames[index]);
		preview->refresh();
	});

	Ui::AddSkip(content);
	Ui::AddDividerText(
		content,
		rpl::single(u"Сообщения, которые удалил собеседник, остаются "
			"в чате, пока открыт клиент. Свои удалённые сообщения "
			"исчезают как обычно. Историю правок смотри в меню "
			"сообщения (правая кнопка мыши): «История изменений». "
			"После перезапуска клиента сохранённое пропадает."_q));

	Ui::ResizeFitChild(this, content);
}

class DiveGramAppearance : public Section<DiveGramAppearance> {
public:
	DiveGramAppearance(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();

};

DiveGramAppearance::DiveGramAppearance(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

rpl::producer<QString> DiveGramAppearance::title() {
	return rpl::single(u"Оформление"_q);
}

void DiveGramAppearance::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);

	Ui::AddSkip(content);
	Ui::AddSubsectionTitle(content, rpl::single(u"Папки"_q));
	{
		const auto placeGroup = std::make_shared<Ui::RadioenumGroup<bool>>(
			Core::App().settings().chatFiltersHorizontal());
		const auto addPlace = [&](bool value, const QString &text) {
			content->add(
				object_ptr<Ui::Radioenum<bool>>(
					content,
					placeGroup,
					value,
					text,
					st::settingsSendType),
				st::settingsSendTypePadding);
		};
		addPlace(true, u"Снизу (плавающая pill)"_q);
		addPlace(false, u"Слева (вертикально)"_q);
		placeGroup->setChangedCallback([=](bool value) {
			Core::App().settings().setChatFiltersHorizontal(value);
			Core::App().saveSettingsDelayed();
		});
	}
	Ui::AddSkip(content);
	Ui::AddSubsectionTitle(content, rpl::single(u"Вид папок"_q));
	{
		using Mode = Ui::ChatsFiltersTabsMode;
		const auto modeGroup = std::make_shared<Ui::RadioenumGroup<Mode>>(
			Ui::HorizontalChatsFiltersTabsMode(
				Core::App().settings().chatFiltersTabsMode()));
		const auto addMode = [&](Mode value, const QString &text) {
			content->add(
				object_ptr<Ui::Radioenum<Mode>>(
					content,
					modeGroup,
					value,
					text,
					st::settingsSendType),
				st::settingsSendTypePadding);
		};
		addMode(Mode::TextOnly, u"Только название"_q);
		addMode(Mode::TextAndIcons, u"Иконка и название"_q);
		addMode(Mode::IconsOnly, u"Только иконка"_q);
		modeGroup->setChangedCallback([=](Mode value) {
			Core::App().settings().setChatFiltersTabsMode(value);
			Core::App().saveSettingsDelayed();
		});
	}
	Ui::AddSkip(content);

	Ui::ResizeFitChild(this, content);
}

class DiveGramExtras : public Section<DiveGramExtras> {
public:
	DiveGramExtras(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();

};

DiveGramExtras::DiveGramExtras(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

rpl::producer<QString> DiveGramExtras::title() {
	return rpl::single(u"Дополнительно"_q);
}

void DiveGramExtras::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	auto &settings = DiveGram::Settings::Get();

	Ui::AddSkip(content);
	Ui::AddSubsectionTitle(content, rpl::single(u"Дополнительно"_q));
	AddToggle(
		content,
		u"Скрывать рекламу"_q,
		settings.hideAds(),
		[](bool value) { DiveGram::Settings::Get().setHideAds(value); });
	AddToggle(
		content,
		u"Локальный Premium"_q,
		settings.localPremium(),
		[](bool value) { DiveGram::Settings::Get().setLocalPremium(value); });
	AddToggle(
		content,
		u"Показывать «печатает в группе»"_q,
		settings.typingInGroups(),
		[](bool value) { DiveGram::Settings::Get().setTypingInGroups(value); });
	AddToggle(
		content,
		u"Экономия ресурсов для игр"_q,
		settings.lowPriority(),
		[](bool value) {
			DiveGram::Settings::Get().setLowPriority(value);
			DiveGram::ApplyPerformanceMode();
		});
	AddToggle(
		content,
		u"Шрифт Inter (нужен перезапуск)"_q,
		settings.interFont(),
		[](bool value) { DiveGram::Settings::Get().setInterFont(value); });
	Ui::AddSkip(content);
	Ui::AddDividerText(
		content,
		rpl::single(u"Локальный Premium меняет только вид интерфейса на "
			"этом устройстве; сервер по-прежнему считает аккаунт обычным. "
			"После включения перезапусти клиент. «Печатает в группе»: если "
			"человек пишет в общей группе, в лc с ним будет видно, "
			"в какой именно."_q));

	Ui::ResizeFitChild(this, content);
}


class DiveGramLinks : public Section<DiveGramLinks> {
public:
	DiveGramLinks(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();

};

DiveGramLinks::DiveGramLinks(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

rpl::producer<QString> DiveGramLinks::title() {
	return rpl::single(u"Ссылки и сайты"_q);
}

void DiveGramLinks::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	const auto window = controller();

	Ui::AddSkip(content);
	AddLinks(content, window, u"DiveGram"_q, {
		{
			u"DiveGram"_q,
			u"@DiveGram"_q,
			u"https://t.me/DiveGram"_q,
			&st::menuIconChannel,
		},
		{
			u"Релизы"_q,
			u"@DiveGramReleases"_q,
			u"https://t.me/DiveGramReleases"_q,
			&st::menuIconDownload,
		},
		{
			u"Форум"_q,
			u"@DiveGramForum"_q,
			u"https://t.me/DiveGramForum"_q,
			&st::menuIconDiscussion,
		},
		{
			u"FAQ"_q,
			u"@DiveGramFAQ"_q,
			u"https://t.me/DiveGramFAQ"_q,
			&st::menuIconFaq,
		},
		{
			u"Разработка"_q,
			u"@DiveGramDev"_q,
			u"https://t.me/DiveGramDev"_q,
			&st::menuIconManage,
		},
	});

	AddLinks(content, window, u"Соцсети"_q, {
		{
			u"TikTok"_q,
			u"@divegram"_q,
			u"https://www.tiktok.com/@divegram"_q,
			&st::menuIconLinks,
		},
	});

	AddLinks(content, window, u"Сайты"_q, {
		{
			u"Основной сайт"_q,
			u"divegram-splitter.github.io"_q,
			u"https://divegram-splitter.github.io"_q,
			&st::menuIconIpAddress,
		},
		{
			u"GitHub"_q,
			u"divegram.github.io"_q,
			u"https://divegram.github.io"_q,
			&st::menuIconIpAddress,
		},
		{
			u"Cloudflare"_q,
			u"divegram.pages.dev"_q,
			u"https://divegram.pages.dev"_q,
			&st::menuIconIpAddress,
		},
	});

	Ui::ResizeFitChild(this, content);
}

class DiveGram : public Section<DiveGram> {
public:
	DiveGram(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();

};

DiveGram::DiveGram(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

rpl::producer<QString> DiveGram::title() {
	return rpl::single(u"DiveGram"_q);
}

void DiveGram::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	const auto window = controller();

	const auto header = content->add(object_ptr<Ui::RpWidget>(content));
	header->resize(0, kLogoSize + kLogoSkip * 2);
	header->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(header);
		auto hq = PainterHighQualityEnabler(p);
		const auto left = (header->width() - kLogoSize) / 2;
		p.drawImage(
			QRect(left, kLogoSkip, kLogoSize, kLogoSize),
			Window::LogoNoMargin());
	}, header->lifetime());

	content->add(
		object_ptr<Ui::FlatLabel>(
			content,
			rpl::single(u"DiveGram Desktop"_q),
			st::boxTitle),
		style::margins(0, 0, 0, 4),
		style::al_top);
	content->add(
		object_ptr<Ui::FlatLabel>(
			content,
			rpl::single(u"Клиент DiveGram"_q),
			st::boxDividerLabel),
		style::margins(0, 0, 0, 16),
		style::al_top);
	Ui::AddDivider(content);
	Ui::AddSkip(content);

	const auto privacy = AddButtonWithIcon(
		content,
		rpl::single(u"Режим призрака"_q),
		st::settingsButton,
		{ &st::menuIconLock });
	privacy->addClickHandler([=] {
		showOther(DiveGramPrivacy::Id());
	});

	const auto messages = AddButtonWithIcon(
		content,
		rpl::single(u"Сообщения"_q),
		st::settingsButton,
		{ &st::menuIconDelete });
	messages->addClickHandler([=] {
		showOther(DiveGramMessages::Id());
	});

	const auto appearance = AddButtonWithIcon(
		content,
		rpl::single(u"Оформление"_q),
		st::settingsButton,
		{ &st::menuIconPalette });
	appearance->addClickHandler([=] {
		showOther(DiveGramAppearance::Id());
	});

	const auto extras = AddButtonWithIcon(
		content,
		rpl::single(u"Дополнительно"_q),
		st::settingsButton,
		{ &st::menuIconManage });
	extras->addClickHandler([=] {
		showOther(DiveGramExtras::Id());
	});

	const auto links = AddButtonWithIcon(
		content,
		rpl::single(u"Ссылки и сайты"_q),
		st::settingsButton,
		{ &st::menuIconLinks });
	links->addClickHandler([=] {
		showOther(DiveGramLinks::Id());
	});

	Ui::AddSkip(content);
	Ui::AddDivider(content);
	Ui::AddSkip(content);

	AddLinks(content, window, u"Главное"_q, {
		{
			u"DiveGram"_q,
			u"@DiveGram"_q,
			u"https://t.me/DiveGram"_q,
			&st::menuIconChannel,
		},
		{
			u"Релизы"_q,
			u"@DiveGramReleases"_q,
			u"https://t.me/DiveGramReleases"_q,
			&st::menuIconDownload,
		},
	});

	Ui::ResizeFitChild(this, content);
}

} // namespace

Type DiveGramId() {
	return DiveGram::Id();
}

} // namespace Settings