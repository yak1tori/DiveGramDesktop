/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#include "settings/sections/settings_divegram.h"

#include "base/weak_ptr.h"
#include "core/click_handler_types.h"
#include "divegram/divegram_settings.h"
#include "lang/lang_keys.h"
#include "settings/settings_common_session.h"
#include "ui/basic_click_handlers.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/main_window.h"
#include "window/window_session_controller.h"
#include "ui/widgets/continuous_sliders.h"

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

	Ui::AddSkip(content);
	Ui::AddSubsectionTitle(content, rpl::single(u"Приватность"_q));
	AddToggle(
		content,
		u"Не показывать статус «в сети»"_q,
		settings.hideOnline(),
		[](bool value) { DiveGram::Settings::Get().setHideOnline(value); });
	AddToggle(
		content,
		u"Не отмечать прочитанным: личные чаты"_q,
		settings.hideRead(),
		[](bool value) { DiveGram::Settings::Get().setHideRead(value); });
	AddToggle(
		content,
		u"Не отмечать прочитанным: группы"_q,
		settings.hideReadGroups(),
		[](bool value) { DiveGram::Settings::Get().setHideReadGroups(value); });
	AddToggle(
		content,
		u"Не отмечать прочитанным: каналы"_q,
		settings.hideReadChannels(),
		[](bool value) { DiveGram::Settings::Get().setHideReadChannels(value); });
	AddToggle(
		content,
		u"Не показывать «печатает…»"_q,
		settings.hideTyping(),
		[](bool value) { DiveGram::Settings::Get().setHideTyping(value); });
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

	const auto icons = std::vector<QString>{
		u"Нет"_q,
		u"Корзина"_q,
		u"Запрет"_q,
		u"Крестик"_q,
		u"Таймер"_q,
	};

	const auto iconLabel
		= content->lifetime().make_state<rpl::variable<QString>>(
			icons[settings.deletedIcon()]);

	Ui::AddSkip(content);
	Ui::AddSubsectionTitle(content, rpl::single(u"Удалённые сообщения"_q));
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
		19,
		[](int index) { return 10 + index * 5; },
		settings.deletedOpacity(),
		[=](int value) {
			DiveGram::Settings::Get().setDeletedOpacity(value);
			opacityLabel->force_assign(opacityText(value));
		});

	const auto iconButton = AddButtonWithLabel(
		content,
		rpl::single(u"Иконка удалённых"_q),
		iconLabel->value(),
		st::settingsButtonNoIcon,
		{});
	iconButton->addClickHandler([=] {
		const auto count = int(icons.size());
		const auto next
			= (DiveGram::Settings::Get().deletedIcon() + 1) % count;
		DiveGram::Settings::Get().setDeletedIcon(next);
		iconLabel->force_assign(icons[next]);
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
		u"Платные эмодзи без Premium"_q,
		settings.emojiBridge(),
		[](bool value) { DiveGram::Settings::Get().setEmojiBridge(value); });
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
	AddLinks(content, window, u"Telegram"_q, {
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
			rpl::single(u"Клиент Telegram"_q),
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