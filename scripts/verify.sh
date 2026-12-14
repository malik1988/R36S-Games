#!/usr/bin/env bash
# Validate the generated dist/ports artifact against EmulationStation rules.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && (pwd -W 2>/dev/null || pwd))"
OUT="$ROOT/dist/ports"
if command -v py >/dev/null 2>&1; then PY="py -3"; else PY="python3"; fi
failed=0

check() { if [ "$1" -ne 0 ]; then failed=$((failed + 1)); fi; }

echo "=== launchers ==="
for s in "$OUT"/*.sh; do
  [ -f "$s" ] || continue
  name=$(basename "$s")
  head -c2 "$s" | grep -q '#!' || { echo "BAD no shebang: $name"; check 1; }
  if grep -q $'\r' "$s"; then echo "BAD CRLF: $name"; check 1; fi
  [ -x "$s" ] || { echo "BAD not executable: $name"; check 1; }
  game=$($PY -c 'import re,sys; t=open(sys.argv[1],encoding="utf-8").read(); m=re.findall(r"GAMEDIR=.*?/([A-Za-z0-9_.-]+)[\"\x27]", t); print(m[-1] if m else "")' "$s")
  if [ -n "$game" ] && [ ! -d "$OUT/$game" ]; then echo "BAD data dir missing: $name -> $game"; check 1; fi
  echo "OK $name (data: ${game:-?})"
done

echo "=== gamelist ==="
$PY - "$OUT/gamelist.xml" "$OUT" <<'PY'
import os, sys, xml.etree.ElementTree as ET
gl, base = sys.argv[1], sys.argv[2]
try:
    games = ET.parse(gl).getroot().findall('game')
except Exception as e:
    print('BAD gamelist parse:', e); sys.exit(1)
for g in games:
    for tag in ('path', 'image'):
        rel = (g.findtext(tag) or '').removeprefix('./')
        if not rel or not os.path.exists(os.path.join(base, rel)):
            print('BAD', tag, 'missing:', rel, '<-', g.findtext('name')); sys.exit(1)
print(f'OK {len(games)} gamelist entries, all paths/images exist')
PY
check $?

if [ "$failed" -eq 0 ]; then echo "VERIFY_OK"; else echo "VERIFY_FAILED ($failed)"; fi
exit "$failed"
