#!/usr/bin/env bash
# Build and install into ~/.local (binary, Rust core, data, desktop entry).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
"$ROOT/scripts/build.sh"

run() {
    if command -v cmake >/dev/null 2>&1; then
        "$@"
    elif [ -n "${TOOLBOX:-}" ]; then
        toolbox run -c "$TOOLBOX" -- "$@"
    else
        echo "cmake not found; install CMake, Ninja and Qt 6 or set TOOLBOX to a Toolbox container" >&2
        exit 1
    fi
}
run cmake --install ui/build --prefix "$HOME/.local"

if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "$HOME/.local/share/applications" || true
fi
if command -v kbuildsycoca6 >/dev/null 2>&1; then
    kbuildsycoca6 >/dev/null 2>&1 || true
fi
echo "Установлено в $HOME/.local"
echo "Запуск: $HOME/.local/bin/islamic-library"
