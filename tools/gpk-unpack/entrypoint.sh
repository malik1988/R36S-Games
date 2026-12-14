#!/bin/sh
# Entry point for the GPK unpack image.
#
# gpk-unpack only installs into a first-level directory under /roms/ports, so
# each archive is unpacked to an in-container stage and then copied to the
# requested destination (normally a mounted volume).
#
#   batch, named : gpk-unpack.sh <src-dir> <dst-dir> <name> [name...]
#   batch, all   : gpk-unpack.sh <src-dir> <dst-dir>
#   single file  : gpk-unpack.sh --input X.gpk --output <dst-dir>
set -eu

UNPACK=/opt/gpk/gpk-unpack
# aarch64 runtime libs (glibc 2.39+) live here, not in the amd64 host root.
SYSROOT=/opt/gpk/sysroot
QEMU=$(command -v qemu-aarch64-static 2>/dev/null || true)
[ -n "$QEMU" ] || QEMU=/usr/libexec/qemu-binfmt/aarch64-binfmt-P

[ -x "$QEMU" ] || { echo "qemu-aarch64 not found" >&2; exit 1; }
[ -x "$UNPACK" ] || { echo "gpk-unpack not found at $UNPACK" >&2; exit 1; }

mkdir -p /roms/ports
STAGE=/roms/ports/.gpk-unpack-stage

unpack_one() {  # $1 = .gpk file, $2 = final output directory
  in=$1
  out=$2
  [ -f "$in" ] || { echo "MISSING: $in" >&2; return 1; }
  rm -rf "$STAGE"
  "$QEMU" -L "$SYSROOT" "$UNPACK" --input "$in" --output "$STAGE"
  rm -rf "$out"
  mkdir -p "$out"
  cp -a "$STAGE"/. "$out"/
  rm -rf "$STAGE"
}

# --- single-file mode: --input X.gpk --output DST ---
input=""
output=""
prev=""
for a in "$@"; do
  case "$prev" in
    --input|-i) input=$a ;;
    --output|-o) output=$a ;;
  esac
  prev=$a
done
if [ -n "$input" ] && [ -n "$output" ]; then
  unpack_one "$input" "$output"
  exit $?
fi

# --- batch mode: <src-dir> <dst-dir> [names...] ---
if [ -d "${1:-}" ] && [ -n "${2:-}" ]; then
  src=$1
  dst=$2
  shift 2
  mkdir -p "$dst"
  rc=0
  if [ $# -gt 0 ]; then
    for n in "$@"; do
      name=$(basename "$n" .gpk)
      echo "=== unpack: $name ==="
      if unpack_one "$src/$name.gpk" "$dst/$name"; then
        echo "OK -> $dst/$name"
      else
        echo "FAILED: $name" >&2
        rc=1
      fi
    done
  else
    for f in "$src"/*.gpk; do
      [ -f "$f" ] || continue
      name=$(basename "$f" .gpk)
      echo "=== unpack: $name ==="
      if unpack_one "$f" "$dst/$name"; then
        echo "OK -> $dst/$name"
      else
        echo "FAILED: $name" >&2
        rc=1
      fi
    done
  fi
  exit $rc
fi

echo "usage: gpk-unpack.sh <src-dir> <dst-dir> [name...]" >&2
echo "       gpk-unpack.sh --input X.gpk --output <dst-dir>" >&2
exit 2
