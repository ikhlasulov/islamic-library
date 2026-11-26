# Упаковка

- `io.github.ikhlasulov.IslamicLibrary.desktop` — ярлык меню.
- `io.github.ikhlasulov.IslamicLibrary.metainfo.xml` — AppStream.
- `icons/` — PNG-иконки 16…512, собранные из `assets/app.png`.

`cmake --install` кладёт их в `share/applications`, `share/metainfo` и
`share/icons/hicolor`. Для домашней установки:

```bash
./scripts/install-user.sh
```
