<p align="center">
  <img src="README/logo.png" alt="Islamic Library" width="160"/>
</p>

<h1 align="center">Islamic Library</h1>

<p align="center">
  Offline Quran, hadith collections and prayer lessons for Linux.<br>
  Native Rust data core + Qt 6 Widgets.
</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-blue.svg" alt="License: GPL v3"/></a>
  <a href="https://www.rust-lang.org/"><img src="https://img.shields.io/badge/Rust-1.85-000000?logo=rust" alt="Rust"/></a>
  <a href="https://www.qt.io/"><img src="https://img.shields.io/badge/Qt-6-41CD52?logo=qt&amp;logoColor=white" alt="Qt 6"/></a>
  <a href="https://www.linux.org/"><img src="https://img.shields.io/badge/Platform-Linux-FCC624?logo=linux&amp;logoColor=black" alt="Linux"/></a>
  <img src="https://img.shields.io/badge/version-0.2.0-orange" alt="Version 0.2.0"/>
</p>

<p align="center">
  <a href="README.md">English</a> · <a href="README.ru.md">Русский</a>
</p>

> **Preview (0.2.0).** The reading workflows and the native interface work.
> Expect smaller rough edges and breaking changes before 1.0.0. The UI is
> currently in Russian; localisation is planned.

## Overview

**Islamic Library** is a free, native Linux application for reading the Quran,
browsing hadith collections and learning the prayer. Everything is stored
locally: no account, no telemetry and no network connection are required.

The project is a native rewrite of the earlier Next.js/React web version. The
data layer is written in Rust and exposed through a small C ABI; the frontend
is Qt 6 Widgets. The interface keeps the web version's layout — one navigation
rail, card-based readers, dialogs and responsive grids — but deliberately uses
the system Qt style, Breeze icons and system fonts, without custom QSS or
hard-coded colours, so it follows the KDE Plasma look and feel.

<p align="center">
  <img src="README/quran.png" alt="Quran reader" width="900"/>
</p>

## Features

- **Quran** — all 114 surahs with Arabic text, transliteration, the Kuliev and
  Abu Adel translations, as-Saadi commentary and Ibn Kathir tafsir. Includes
  ayah search, reading settings, copying an ayah and a detail page with all
  translations and tafsir.
- **Hadith** — nine collections in Arabic and Russian (18 editions), including
  Bukhari, Muslim, Abu Dawud, Tirmidhi, Nasai, Ibn Majah, Malik, an-Nawawi and
  Qudsi. Chapter overview, reading a whole collection, search, language toggles
  and lazy loading for large collections.
- **Prayer** — six prayers, a step-by-step player with illustrations and
  keyboard navigation, wudu lessons, a gallery of prayer positions and an
  “About the prayer” section.
- **Native desktop** — system Qt style and Breeze icons, menus, a collapsible
  navigation rail, native dialogs, responsive card grids and saved window
  geometry.
- **Offline and private** — all texts and images are local; the application
  does not use the network, accounts or telemetry.

<p align="center">
  <img src="README/hadith.png" alt="Hadith collection" width="440"/>
  <img src="README/namaz.png" alt="Prayer lessons" width="440"/>
</p>
<p align="center">
  <img src="README/prayer.png" alt="Step-by-step prayer" width="440"/>
  <img src="README/positions.png" alt="Prayer positions" width="440"/>
</p>

## Building from source

Requirements: Rust 1.85+, CMake 3.21+, Ninja, a C++17 compiler and Qt 6.5+
Widgets.

```bash
git clone https://github.com/ikhlasulov/islamic-library.git
cd islamic-library
./scripts/build.sh
./ui/build/islamic-library
```

Or build manually:

```bash
cmake -S ui -B ui/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build ui/build -j"$(nproc)"
```

The first build also compiles the Rust core through Cargo.

## Installation

```bash
./scripts/install-user.sh
```

The script builds the project and installs it into `~/.local`: the binary, the
Rust core library, about 78 MB of data, the desktop entry and icons. Start the
application from the menu or with:

```bash
~/.local/bin/islamic-library
```

## Data

All texts live in `assets/data`, separately from the binary:

```text
assets/data/quran/meta.json, suras/001.json … 114.json
assets/data/hadith/meta.json, editions/*.json
assets/data/namaz/{steps,quotes,surahs}.json, prayers/*.json, i18n/ru.json
```

The application looks for the data in this order:

1. `ISLAMIC_LIBRARY_DATA_DIR`;
2. `../share/islamic-library/data` next to the binary;
3. `data` next to the binary;
4. `assets/data` in the source tree;
5. `/usr/share/islamic-library/data`.

Updating the texts therefore does not require rebuilding the application.

## Project structure

```text
crates/core        Rust: data access, edition merging, prayer steps,
                   preferences, C ABI
ui/src             Qt 6 Widgets: main window, Quran, hadith, prayer
ui/tests           Qt Test suite
assets/data        texts (JSON)
assets/images      prayer illustrations
packaging          desktop entry, AppStream metadata, icons
scripts            build and user install
```

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for more details.

## Tests

```bash
cargo test --workspace
ctest --test-dir ui/build --output-on-failure
```

## Credits

The Quran text, translations, tafsir and hadith collections come from the
dataset of the earlier web version of Islamic Library. Copyright for the
translations, tafsir and collections belongs to their respective authors and
publishers. The prayer illustrations come from the same dataset.

The application is built with [Qt 6](https://www.qt.io/), the KDE Breeze
style, [Rust](https://www.rust-lang.org/) and
[serde](https://serde.rs/).

## License

Copyright (C) 2026 Ikhlasulov.

The application code is free software: you can redistribute it and/or modify
it under the terms of the **GNU General Public License, version 3 or later**.
See [LICENSE](LICENSE) for the full text.

The texts, translations, tafsir and hadith collections remain subject to the
rights of their respective owners.

## Author

**Ikhlasulov** — [github.com/ikhlasulov](https://github.com/ikhlasulov)

Bug reports and suggestions are welcome.
