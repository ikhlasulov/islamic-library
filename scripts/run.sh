#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
if [ ! -x "$ROOT/ui/build/islamic-library" ]; then
    "$ROOT/scripts/build.sh"
fi
exec "$ROOT/ui/build/islamic-library" "$@"
