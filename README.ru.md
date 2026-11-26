<p align="center">
  <img src="README/logo.png" alt="Исламская библиотека" width="160"/>
</p>

<h1 align="center">Исламская библиотека</h1>

<p align="center">
  Офлайн-Коран, сборники хадисов и обучение намазу для Linux.<br>
  Нативное ядро на Rust + интерфейс на Qt 6 Widgets.
</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-blue.svg" alt="Лицензия: GPL v3"/></a>
  <a href="https://www.rust-lang.org/"><img src="https://img.shields.io/badge/Rust-1.85-000000?logo=rust" alt="Rust"/></a>
  <a href="https://www.qt.io/"><img src="https://img.shields.io/badge/Qt-6-41CD52?logo=qt&amp;logoColor=white" alt="Qt 6"/></a>
  <a href="https://www.linux.org/"><img src="https://img.shields.io/badge/Platform-Linux-FCC624?logo=linux&amp;logoColor=black" alt="Linux"/></a>
  <img src="https://img.shields.io/badge/version-0.2.0-orange" alt="Версия 0.2.0"/>
</p>

<p align="center">
  <a href="README.md">English</a> · <a href="README.ru.md">Русский</a>
</p>

> **Предпросмотр (0.2.0).** Чтение и нативный интерфейс уже работают.
> До версии 1.0.0 возможны небольшие шероховатости и заметные изменения.
> Сейчас интерфейс на русском языке;
> локализация запланирована.

## Обзор

**Исламская библиотека** — бесплатное нативное приложение для Linux: чтение
Корана, сборники хадисов и пошаговое обучение намазу. Всё хранится локально:
не нужны аккаунт, телеметрия или подключение к сети.

Проект — нативная переработка прежней веб-версии на Next.js/React. Слой
данных написан на Rust и доступен через небольшой C ABI; интерфейс — Qt 6
Widgets. Компоновка повторяет веб-версию: одна панель навигации, карточки
аятов и хадисов, диалоги и адаптивные сетки. Оформление намеренно использует системный стиль Qt, иконки Breeze и
системные шрифты, без QSS и ручных цветов, поэтому приложение следует
оформлению KDE Plasma.

<p align="center">
  <img src="README/quran.png" alt="Чтение Корана" width="900"/>
</p>

## Возможности

- **Коран** — все 114 сур: арабский текст, транслитерация, переводы Кулиева
  и Абу Аделя, толкование ас-Саади и тафсир Ибн Касира. Есть поиск по аятам,
  настройки чтения, копирование аята и диалог со всеми переводами и
  тафсиром.
- **Хадисы** — девять сборников на арабском и русском (18 изданий), включая
  Бухари, Муслима, Абу Дауда, Тирмизи, Насаи, Ибн Маджу, Малика, ан-Навави
  и Кудси. Обзор глав, чтение всего сборника, поиск, переключатели языков и
  ленивая подгрузка больших сборников.
- **Намаз** — шесть молитв, пошаговый плеер с иллюстрациями и навигацией
  клавиатурой, обучение омовению (вуду), галерея поз намаза и раздел
  «О намазе».
- **Нативное окружение** — системный стиль Qt и иконки Breeze, меню,
  сворачиваемая панель навигации, нативные диалоги, адаптивные сетки
  карточек и сохранение геометрии окна.
- **Офлайн и приватность** — все тексты и изображения локальные; приложение
  не использует сеть, аккаунты и телеметрию.

<p align="center">
  <img src="README/hadith.png" alt="Сборник хадисов" width="440"/>
  <img src="README/namaz.png" alt="Обучение намазу" width="440"/>
</p>
<p align="center">
  <img src="README/prayer.png" alt="Пошаговый намаз" width="440"/>
  <img src="README/positions.png" alt="Позы намаза" width="440"/>
</p>

## Сборка из исходников

Требования: Rust 1.85+, CMake 3.21+, Ninja, компилятор C++17 и Qt 6.5+
(Widgets).

```bash
git clone https://github.com/ikhlasulov/islamic-library.git
cd islamic-library
./scripts/build.sh
./ui/build/islamic-library
```

Или вручную:

```bash
cmake -S ui -B ui/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build ui/build -j"$(nproc)"
```

При первой сборке CMake также собирает Rust-ядро через Cargo.

## Установка

```bash
./scripts/install-user.sh
```

Скрипт собирает проект и устанавливает его в `~/.local`: бинарник, библиотеку
Rust-ядра, около 78 МБ данных, ярлык и иконки. Запуск — из меню или командой:

```bash
~/.local/bin/islamic-library
```

## Данные

Все тексты лежат в `assets/data` отдельно от бинарника:

```text
assets/data/quran/meta.json, suras/001.json … 114.json
assets/data/hadith/meta.json, editions/*.json
assets/data/namaz/{steps,quotes,surahs}.json, prayers/*.json, i18n/ru.json
```

Приложение ищет данные в таком порядке:

1. `ISLAMIC_LIBRARY_DATA_DIR`;
2. `../share/islamic-library/data` рядом с бинарником;
3. `data` рядом с бинарником;
4. `assets/data` в дереве исходников;
5. `/usr/share/islamic-library/data`.

Поэтому обновление текстов не требует пересборки приложения.

## Структура проекта

```text
crates/core        Rust: доступ к данным, слияние изданий, шаги намаза,
                   настройки, C ABI
ui/src             Qt 6 Widgets: главное окно, Коран, хадисы, намаз
ui/tests           тесты Qt Test
assets/data        тексты (JSON)
assets/images      иллюстрации намаза
packaging          desktop-файл, AppStream, иконки
scripts            сборка и установка
```

Подробнее — в [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Тесты

```bash
cargo test --workspace
ctest --test-dir ui/build --output-on-failure
```

## Благодарности

Текст Корана, переводы, тафсиры и сборники хадисов взяты из набора данных
прежней веб-версии «Исламской библиотеки». Права на переводы, тафсиры и
сборники принадлежат их авторам и издателям. Иллюстрации намаза — из того же
набора данных.

Приложение построено на [Qt 6](https://www.qt.io/), стиле KDE Breeze,
[Rust](https://www.rust-lang.org/) и [serde](https://serde.rs/).

## Лицензия

Copyright (C) 2026 Ikhlasulov.

Код приложения — свободное программное обеспечение: его можно
распространять и/или изменять на условиях **GNU General Public License,
версии 3 или более поздней**. Полный текст — в [LICENSE](LICENSE).

Тексты, переводы, тафсиры и сборники хадисов остаются под правами их
соответствующих правообладателей.

## Автор

**Ikhlasulov** — [github.com/ikhlasulov](https://github.com/ikhlasulov)

Сообщения об ошибках и предложения
приветствуются.
