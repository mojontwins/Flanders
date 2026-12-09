#!/bin/bash
# tour.sh ROOM... : a screenshot of each room (build/tour_NN.ppm), warped
# into after the game starts. ZX = the zxheadless binary; TX TY = where the
# player lands (pixels); TS = the frame of the screenshot.
# Run from the game folder after a build: design/tour.sh $(seq 0 48)
ZX=${ZX:-zxheadless}
M=build/game.map
addr(){ grep -E "^_$1\s" $M | head -1 | sed 's/.*= \([0-9A-F]*\),.*/\1/'; }
W=$(addr SC_WARP); N=$(addr SC_WARP_N); X=$(addr SC_WARP_X); Y=$(addr SC_WARP_Y)
for n in "$@"; do
  $ZX -l build/game.bin@24200 -f 300 -k 100-104:SPACE \
    -pokeat 220:0x$N=$n -pokeat 220:0x$X=${TX:-120} -pokeat 220:0x$Y=${TY:-0} -pokeat 220:0x$W=1 \
    -s ${TS:-270}:build/tour_$(printf %02d $n).ppm >/dev/null 2>&1
done
