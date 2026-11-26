# Сборка

Проект состоит из Rust-ядра и Qt 6 Widgets. CMake сам вызывает `cargo`, так
же как в Namaz.

```bash
cmake -S ui -B ui/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build ui/build -j"$(nproc)"
./ui/build/islamic-library
```

Требования: CMake 3.21+, Ninja, Qt 6.5+ (Widgets), Rust 1.85+.
В этом окружении инструменты находятся в контейнере `container`:

```bash
toolbox run -c container -- cmake -S ui -B ui/build -G Ninja -DCMAKE_BUILD_TYPE=Release
toolbox run -c container -- cmake --build ui/build -j"$(nproc)"
```

# Установка в домашний каталог

```bash
./scripts/install-user.sh
```

Скрипт собирает проект и устанавливает его в `~/.local`:
`~/.local/bin/islamic-library`, `~/.local/share/islamic-library/data`,
ярлык и иконки. Данные (77 МБ JSON) ставятся отдельно от бинарника.

# Данные

`assets/data` — JSON-файлы, перенесённые из веб-версии
(`source/public/data`). Приложение ищет их в таком порядке:

1. `ISLAMIC_LIBRARY_DATA_DIR`;
2. `../share/islamic-library/data` рядом с бинарником;
3. `data` рядом с бинарником;
4. `assets/data` в дереве исходников;
5. `/usr/share/islamic-library/data`, `/usr/local/share/...`, `/app/share/...`.

# Тесты

```bash
cargo test --workspace
ctest --test-dir ui/build --output-on-failure
```
