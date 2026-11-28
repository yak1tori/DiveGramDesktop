# DiveGram Desktop

<p align="center">
  <b>Неофициальный клиент Telegram для компьютера</b><br>
  Fork of <a href="https://github.com/telegramdesktop/tdesktop">Telegram Desktop</a> · built on the <a href="https://core.telegram.org/api">Telegram API</a>
</p>

<p align="center">
  <a href="https://t.me/DiveGram">Канал</a> ·
  <a href="https://t.me/DiveGramReleases">Релизы</a> ·
  <a href="https://t.me/DiveGramForum">Форум</a> ·
  <a href="https://t.me/DiveGramFAQ">FAQ</a> ·
  <a href="https://t.me/DiveGramDev">Разработка</a> ·
  <a href="https://divegram-splitter.github.io">Сайт</a>
</p>

![Скриншот DiveGram](docs/assets/divegram/screenshot.png)

## Возможности

Всё настраивается отдельными переключателями: **Настройки → DiveGram**.

**Приватность**
- Режим призрака: не показывать «в сети», не отмечать сообщения прочитанными
  (отдельно для личных чатов, групп и каналов), не показывать «печатает…»

**Сообщения**
- Сохранение удалённых сообщений (с настройкой прозрачности и иконки),
  в том числе после перезапуска
- История правок сообщений: ПКМ по сообщению → «История изменений»
- «Печатает в «название группы»» в личном чате, если человек пишет
  в общей группе
- Платные эмодзи без Premium между клиентами DiveGram
  (остальные видят `dive://emoji/<id>`)

**Оформление**
- Бейджи DiveGram рядом с именем: в чатах, списках, профиле
- Шрифт Inter, плавный рендер текста
- Режим экономии ресурсов для игр

## Скачать

Готовая сборка для Windows 10/11 (64 бит): раздел
[Releases](https://github.com/yak1tori/DiveGramDesktop/releases).
Проверьте контрольную сумму SHA-256, указанную в описании релиза.

## Сборка из исходников

1. Получите свои `api_id` и `api_hash` на https://my.telegram.org
   (раздел *API development tools*), см. [docs/api_credentials.md](docs/api_credentials.md).
2. Следуйте инструкции [docs/building-win.md](docs/building-win.md).
3. Передайте ключи в `configure.bat`:

```
configure.bat x64 -D TDESKTOP_API_ID=ВАШ_ID -D TDESKTOP_API_HASH=ВАШ_HASH -D DESKTOP_APP_DISABLE_AUTOUPDATE=ON
```

Не публикуйте свои ключи в репозитории.

## Лицензия

Исходный код распространяется на условиях GNU GPLv3 с исключением для
OpenSSL, как и Telegram Desktop (см. [LICENSE](LICENSE) и [LEGAL](LEGAL)).
Шрифт Inter распространяется по SIL Open Font License
(`Telegram/Resources/fonts/Inter-OFL-LICENSE.txt`).

DiveGram Desktop не связан с Telegram FZ-LLC и не является официальным
приложением Telegram.