#!/usr/bin/env bash
# Build the native application.  If CMake is not installed on the host, set
# TOOLBOX to the name of a Toolbox container that provides the build tools.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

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

run cmake -S ui -B ui/build -G Ninja -DCMAKE_BUILD_TYPE="${BUILD_TYPE:-Release}"
run cmake --build ui/build -j"$(nproc)"
echo "Built: $ROOT/ui/build/islamic-library"
