#!/usr/bin/env bash
# Build the native Windows (.exe) version of each game with CMake + vcpkg.
# Usage:
#   bash scripts/build-windows.sh [game] [--dry-run]
# Env:
#   VCPKG_ROOT              vcpkg checkout (auto-detected if omitted)
#   CMAKE_GENERATOR         default "Visual Studio 17 2022"
#   CMAKE_GENERATOR_PLATFORM default "x64"
#   VCPKG_TARGET_TRIPLET    default "x64-windows"
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && (pwd -W 2>/dev/null || pwd))"

DRY_RUN=0
GAME_FILTER=""
for arg in "$@"; do
  case "$arg" in
    --dry-run) DRY_RUN=1 ;;
    -h|--help)
      echo "Usage: bash scripts/build-windows.sh [game] [--dry-run]" >&2
      exit 0 ;;
    *) GAME_FILTER="$arg" ;;
  esac
done

# --- Locate vcpkg -----------------------------------------------------------
VCPKG_ROOT="${VCPKG_ROOT:-}"
if [ -z "$VCPKG_ROOT" ]; then
  for candidate in 'D:/Projects/vcpkg' 'C:/vcpkg' "$HOME/vcpkg"; do
    if [ -f "$candidate/scripts/buildsystems/vcpkg.cmake" ]; then
      VCPKG_ROOT="$candidate"
      break
    fi
  done
fi
TOOLCHAIN="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
if [ ! -f "$TOOLCHAIN" ]; then
  echo "ERROR: vcpkg not found. Set VCPKG_ROOT to your vcpkg checkout." >&2
  exit 1
fi

# --- Locate CMake -----------------------------------------------------------
CMAKE_BIN="${CMAKE:-$(command -v cmake 2>/dev/null || true)}"
if [ -z "$CMAKE_BIN" ]; then
  CMAKE_BIN="$(find "$VCPKG_ROOT/downloads/tools" -maxdepth 4 -type f -name 'cmake.exe' 2>/dev/null | sort | tail -1)"
fi
if [ -z "$CMAKE_BIN" ]; then
  echo "ERROR: cmake not found in PATH or in vcpkg/downloads/tools." >&2
  exit 1
fi

GEN="${CMAKE_GENERATOR:-Visual Studio 17 2022}"
ARCH="${CMAKE_GENERATOR_PLATFORM:-x64}"
TRIPLET="${VCPKG_TARGET_TRIPLET:-x64-windows}"
echo "vcpkg : $VCPKG_ROOT"
echo "cmake : $CMAKE_BIN ($GEN / $ARCH)"
echo "triplet: $TRIPLET"
[ "$DRY_RUN" -eq 1 ] && echo "[dry-run: commands will only be printed]"

count=0
for dir in "$ROOT"/src/*; do
  [ -f "$dir/vcpkg.json" ] || continue
  game="$(basename "$dir")"
  if [ -n "$GAME_FILTER" ] && [ "$game" != "$GAME_FILTER" ]; then
    continue
  fi
  build="$dir/build-windows"
  echo "=== $game ==="
  cfg=( -S "$dir" -B "$build" -G "$GEN" -A "$ARCH"
        "-DCMAKE_TOOLCHAIN_FILE=$TOOLCHAIN"
        "-DVCPKG_MANIFEST_INSTALL=ON"
        "-DVCPKG_TARGET_TRIPLET=$TRIPLET" )
  bld=( --build "$build" --config Release --parallel )
  if [ "$DRY_RUN" -eq 1 ]; then
    printf '  %q ' "$CMAKE_BIN" "${cfg[@]}"; echo
    printf '  %q ' "$CMAKE_BIN" "${bld[@]}"; echo
  else
    "$CMAKE_BIN" "${cfg[@]}"
    "$CMAKE_BIN" "${bld[@]}"
    for exe in "$build"/Release/*.exe; do
      [ -f "$exe" ] && echo "  exe: $exe"
    done
  fi
  count=$((count + 1))
done

if [ "$count" -eq 0 ]; then
  echo "No matching game. Available: $(ls "$ROOT/src" | tr '\n' ' ')" >&2
  exit 1
fi
echo "build-windows: $count game(s) processed"
