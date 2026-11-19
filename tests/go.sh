#!/bin/sh
# tests/go.sh PROJECT SCRIPT PREFIX: build PROJECT with totete, load its tap
# in SkoolKit and run a key script (/home/claude/work/harness/seq.py);
# screenshots go to PREFIXname.png
set -e
T="$(cd "$(dirname "$0")/.." && pwd)"
P="$(cd "$1" && pwd)"
. /home/claude/tools/env.sh
"$T/tools/totete" build "$P" | tail -1
cd /home/claude/tools/skoolkit && python3 tap2sna.py -c finish-tape=1 --start 24200 "$P/build/game.tap" "$P/build/test.z80" >/dev/null 2>&1
cd "$OLDPWD"
MAP="$P/build/game.map" BIN="$P/build/game.bin" python3 /home/claude/work/harness/seq.py "$P/build/test.z80" "$2" "$3"
