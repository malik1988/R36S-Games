#!/usr/bin/env bash
# Cross-compile every game that has a build-cross.sh (Docker required).
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && (pwd -W 2>/dev/null || pwd))"
failed=0
for script in "$ROOT"/src/*/build-cross.sh; do
  [ -f "$script" ] || continue
  game=$(basename "$(dirname "$script")")
  echo "=== building $game ==="
  (cd "$(dirname "$script")" && bash ./build-cross.sh) || failed=$((failed + 1))
done
echo "build-all: $failed failed"
exit "$failed"
