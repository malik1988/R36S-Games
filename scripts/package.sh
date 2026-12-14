#!/usr/bin/env bash
# Assemble the deployable ports tree from src/ into dist/ports/.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && (pwd -W 2>/dev/null || pwd))"
SRC="$ROOT/src"
OUT="$ROOT/dist/ports"

rm -rf "$OUT"
mkdir -p "$OUT/images"

count=0
for meta in "$SRC"/*/meta; do
  [ -d "$meta" ] || continue
  game=$(basename "$(dirname "$meta")")
  launcher=$(find "$meta" -maxdepth 1 -name '*.sh' -print -quit)
  if [ -z "$launcher" ]; then
    echo "[skip] $game: no launcher in meta/"
    continue
  fi
  name=$(basename "$launcher" .sh)
  binary="$SRC/$game/$game.aarch64"
  if [ ! -f "$binary" ]; then
    echo "[skip] $game: $game.aarch64 not built (run build-all.sh first)"
    continue
  fi

  mkdir -p "$OUT/$game"
  cp -f "$binary" "$OUT/$game/"
  cp -f "$meta/gameinfo.xml" "$meta/port.json" "$OUT/$game/"
  for asset in "$SRC/$game/assets"/*; do
    [ -f "$asset" ] && cp -f "$asset" "$OUT/$game/"
  done

  # ArkOS runs launchers directly: force LF + shebang even if Windows checkout added CR.
  sed 's/\r$//' "$launcher" > "$OUT/$name.sh"
  if [ "$(head -c2 "$OUT/$name.sh")" != "#!" ]; then
    printf '#!/bin/bash\n' | cat - "$OUT/$name.sh" > "$OUT/$name.sh.tmp"
    mv "$OUT/$name.sh.tmp" "$OUT/$name.sh"
  fi
  chmod 755 "$OUT/$name.sh"
  if [ -f "$SRC/$game/assets/cover.png" ]; then
    cp -f "$SRC/$game/assets/cover.png" "$OUT/images/$name.png"
  fi
  echo "[ok] $game -> $name.sh + $game/"
  count=$((count + 1))
done

if command -v py >/dev/null 2>&1; then PY="py -3"; else PY="python3"; fi
$PY "$ROOT/scripts/gen-gamelist.py" "$SRC" "$OUT/gamelist.xml"
echo "packaged $count game(s) into $OUT"
