#!/usr/bin/env bash
# Build the native application.  If CMake is not installed on the host, the
# same commands are run inside the development toolbox container.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

run() {
    if command -v cmake >/dev/null 2>&1; then
        "$@"
    else
        toolbox run -c "${TOOLBOX:-container}" -- "$@"
    fi
}

run cmake -S ui -B ui/build -G Ninja -DCMAKE_BUILD_TYPE="${BUILD_TYPE:-Release}"
run cmake --build ui/build -j"$(nproc)"
echo "Built: $ROOT/ui/build/islamic-library"
