# Архитектура

```
crates/core        Rust-ядро и C ABI
ui/src             Qt 6 Widgets
ui/tests           Qt Test
assets/data        JSON-тексты (около 78 МБ), внешние по отношению к бинарнику
assets/images      иллюстрации намаза (встроены в Qt-ресурсы)
packaging          desktop, AppStream, иконки
```

## Почему так же, как в Namaz

Namaz разделён на UI-независимое ядро и тонкий фронтенд. Здесь принята та
же схема:

- Rust владеет файлами, кэшем, производными данными и настройками;
- C++ не знает, как устроены JSON-файлы, и получает готовые документы;
- обмен — C ABI со строками JSON, освобождаемыми `library_core_free_string`.

Это позволяет тестировать логику без GUI и позже переиспользовать ядро в
другом фронтенде.

## C ABI (`ui/src/Core.h`)

| Функция | Назначение |
|---|---|
| `library_core_new/free` | жизненный цикл ядра |
| `library_core_set_data_dir` | каталог с `quran/meta.json` и `hadith/meta.json` |
| `library_core_quran_meta_json` | список 114 сур |
| `library_core_sura_json` | сура целиком (как в файле) |
| `library_core_hadith_meta_json` | сборники и издания |
| `library_core_hadith_collection_json` | слияние арабского и русского издания, главы, строки |
| `library_core_namaz_*_json` | шаги, цитаты, суры, i18n, молитва |
| `library_core_resolve_prayer_json` | готовый список шагов молитвы |
| `library_core_prefs_json`, `set_pref`, `remove_pref` | настройки |

Каждый вызов блокирует внутренний `Mutex`, поэтому ядро можно вызывать не
только из GUI-потока. Тяжёлые коллекции парсятся один раз и кэшируются.

## Rust-ядро

- `Inner::read` — ленивое чтение файла с кэшем по относительному пути.
- `Inner::hadith_collection` — выбирает русское издание, если оно есть,
  строит карту `hadithnumber → перевод`, отдаёт строки с полями
  `n/ar/ru/book/ref` и главы.
- `steps::resolve` — порт `resolveSteps()` из веб-версии: шаблоны шагов,
  подстановки `{placeholder}`, суры, счётчик ракаатов, карта иллюстраций.
- `prefs::Prefs` — JSON-объект строк в
  `$XDG_CONFIG_HOME/islamic-library/config.json`; запись атомарная.
  Ключи совпадают с localStorage-ключами веб-версии (`qo_translate`,
  `qo_show_ar`, `qo_last_sura`, `hh_show_arabic`, …).

## Qt-фронтенд

- `MainWindow` — меню, панель инструментов, `QDockWidget` с боковой
  панелью, `QStackedWidget` разделов. Тема — системная, из KDE Plasma.
- `Sidebar` — плоский список разделов (`QListWidget` с заголовками групп) и
  контекстный список сур или сборников с фильтром; без фиксированных высот.
- `QuranView` — `QListView` + `Reader::Model` + `ReaderDelegate`, поиск
  через `QSortFilterProxyModel`, страница подробностей вместо диалога,
  меню настроек чтения.
- `HadithView` — обзор глав (`QListWidget`), читалка на общей модели,
  отложенный поиск (350 мс), ленивая подгрузка больших сборников,
  переключатели языков, страница подробностей.
- `reader/` — общая модель строк, делегат с `QStyle::PE_PanelItemViewItem`
  и страница подробностей для Корана и хадисов.
- `NamazView` — сетка молитв на `QCommandLinkButton`, `StepPlayer`,
  омовение, галерея поз (`QListWidget` в IconMode), страница позы вместо
  диалога, «О намазе» с рекурсивными блоками в `QTextBrowser`.
- `Common` — метрики из `QStyle`, иконки темы, типографика от системного
  шрифта, текстовые утилиты (удаление HTML, ▾/▼, транслит с `<u>`),
  русские числительные, системный арабский шрифт, масштабируемая картинка,
  empty state.

### Нативный вид

Никакого QSS, встроенных шрифтов и ручных цветов. Отступы и размеры берутся
из `QStyle::pixelMetric` и метрик системного шрифта, иконки — из темы
FreeDesktop/Breeze (с `-symbolic` для мелких размеров), фон строк списка
рисует `QStyle::PE_PanelItemViewItem`. Используются `QPushButton`,
`QListView`, `QListWidget`, `QTextBrowser`, `QProgressBar` и
`QCommandLinkButton`. Арабский текст набирается системным шрифтом
(Vazirmatn → Noto Naskh Arabic → Amiri → Noto Sans Arabic). Тема и цвета
полностью принадлежат KDE Plasma; при запуске вне Plasma включается
fallback-тема иконок Breeze.

### Потоки и производительность

Загрузка сборника (до ~9 МБ JSON) синхронная, под курсором ожидания: один
разбор занимает доли секунды, после чего данные находятся в памяти. Если в
будущем появятся более крупные наборы, вызов ядра можно перенести в
`QtConcurrent` — мьютекс внутри Rust уже это допускает.

## Настройки

| Ключ | Значение |
|---|---|
| `qo_translate` | `kuliev`, `abuadel`, `saadi`, `ibn_kasir` |
| `qo_show_ar`, `qo_show_tr`, `qo_show_ru`, `qo_h`, `qo_bw` | флаги чтения |
| `qo_last_sura`, `hh_last_collection` | последняя позиция |
| `hh_show_arabic`, `hh_show_russian` | языки хадисов |

Геометрия окна, состояние `QDockWidget`/`QMainWindow` и видимость панели
хранятся в QSettings (`io.github.ikhlasulov` / `Islamic Library`).

## Тесты

- Rust: подстановки шагов, резольвер на реальных данных, слияние изданий,
  защита от path traversal, настройки.
- Qt Test: текстовые утилиты, загрузка метаданных, суры, сборника и шагов
  через C ABI.
