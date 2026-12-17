#!/usr/bin/env bash
# Linux equivalent of scripts/recomp.ps1: build the function map, then
# recompile game/SLUS_214.19 into generated/ (never commit generated/).
# Needs: python3, and ps2_recomp built (see README), or PS2_RECOMP=/path/to/ps2_recomp
set -euo pipefail
repo="$(cd "$(dirname "$0")/.." && pwd)"
cd "$repo"

recomp="${PS2_RECOMP:-$(find out/tools -type f -name ps2_recomp 2>/dev/null | head -1)}"
[ -x "$recomp" ] || { echo "ps2_recomp not found; build the tools first or set PS2_RECOMP" >&2; exit 1; }
[ -f game/SLUS_214.19 ] || { echo "game/SLUS_214.19 not found" >&2; exit 1; }

python3 -I tools/find_functions.py game/SLUS_214.19 config/SLUS-21419/functions.csv config/SLUS-21419/overlay_calls.txt
rm -rf generated && mkdir generated
"$recomp" config/SLUS-21419/doc.toml

# Code the game loads at runtime: needs the disc image (ISO=/path/to/disc.iso, or an .iso in game/).
iso="${ISO:-$(find game -maxdepth 1 -name '*.iso' 2>/dev/null | head -1)}"
if [ -n "$iso" ]; then
  python3 -I tools/recomp_overlays.py "$iso" "$recomp"
else
  echo "No disc image: skipped the code overlays, so bosses that use them will not work." >&2
fi
echo "Recompiled output is in generated/ (not tracked by git)."
