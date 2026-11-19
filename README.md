# TOTETE

**T**ime, **O**bjects, **T**riggers, **E**nemies, **T**raps, **E**xit: a
flip-screen platform game engine for the ZX Spectrum 48K, grown from the
Phantomas compilation's engine (pheng2). z88dk classic (sccz80) and
splib2tc (coloured masked sprites).

A game is a folder of plain files; `totete build GAME` makes the tape.

```
engine/            the engine (C + inline assembly)
  engine.c         main loop, keys, sound, damage, room changes
  printer.h        tiles, texts, rooms, sprites
  player.h         walking, jumping (modes 1 and 2), falling, flying
  enemies.h        the baddies; behaviours/NAME.h each, list.txt
  script.h         the script interpreter
  splib/           splib2tc.lib, spritepack.h
tools/             totete: converter, script compiler, compiler driver, tape
examples/demo/     a three-room game using every part
tests/go.sh        build + run a key script in SkoolKit (screenshots)
```

## Building

```
cd tools && make                 # ./totete (make windows: totete.exe)
. env.sh                         # z88dk in the PATH (zcc, ZCCCFG)
tools/totete build examples/demo # examples/demo/build/game.tap
```

`totete conv GAME` only converts (build/*.h); `totete tap GAME` only makes
the tape from build/game.bin. The engine is found next to the program
(`../engine`), or with `-e DIR` / `$TOTETE_ENGINE`.

## A game folder

| file | what |
|---|---|
| `config.h` | settings: player mode, jumps, damage, keys, MAX_ENEMIES... (see the demo's, every option is there) |
| `gfx/tiles.png` | 256x64, 32 tiles a row, white = ink; tiles 0-63 are the font |
| `gfx/rooms.txt` | rooms in roomed's format (`encoding compact`, `solid_bit 6`); `header BG HDR1`; rooms named `bg ...` are backdrops |
| `gfx/sprites.png` | 16x16 frames, 16 a row. 0-5 the player facing right: stand, walk, walk, jump, fall, dead (optional) |
| `gfx/sprites.txt` | the baddies' figures: `FIRST NAME [face]` (2 frames; `face`: mirrored when going left) |
| `gfx/map.txt` | `start ROOM X Y`; `room [N] NAME LEFT RIGHT UP DOWN [fly]` and its baddies `BEHAVIOUR X1 Y1 X2 Y2 SPEED FIGURE INK` |
| `gfx/script.txt` | the script (optional) |
| `gfx/loading.scr` | the loading screen (optional, 6912 bytes) |
| `title.h` `ending.h` `hud.h` `user.h` | your code: title, endings, HUD (rows 22-23), `user_frame ()` |

Colours in rooms say what a cell is: BRIGHT solid, FLASH deadly (not
shown), both a platform (solid from above).

Only what the game uses is compiled: the behaviours map.txt names, the
script conditions and actions script.txt uses, the tiles the rooms draw.

## Behaviours

`engine/behaviours/list.txt`: linear, chaser, random, drop, ghost,
bouncer, hopper, platform (harmless, carries), faller, toggle (tiles). A
new one is a line there (`NAME ID sprite|tiles [harmless] [carries]`) and
`engine/behaviours/NAME.h` with two assembly routines, `ei_NAME` (set up)
and `em_NAME` (move), IX pointing at the baddie's record (enemies.h).

## Script

Sections: `ENTERING GAME`, `ENTERING ANY`, `ENTERING SCREEN n`,
`PRESS FIRE AT ANY`, `PRESS FIRE AT n`, `PLAYER HIT`, `ON EVERY FRAME`,
`SUB name`, each `END`ed, made of clauses `IF ... THEN ... END` (one
condition per IF line, one action per line). `ALIAS %NAME = n`.

Values: `12`, `$4` (flag 4), `$$4` (the flag flag 4 says), `%NAME`,
`&%NAME` (the number), engine variables `NPANT PX PY LIFE EN_T EN_X EN_Y
HDR1`.

Conditions: `A = B`, `<`, `>`, `<=`, `>=`, `<>`, `TRUE`, `PLAYER IN_X
(A, B)`, `PLAYER IN_Y (A, B)`, `PLAYER AT (X, Y)` (any part of the player
covers the cell), `PLAYER FALLING`, `PLAYER NOT_FALLING`, `PLAYER STILL`.

Actions: `P = V`, `P += V`, `P -= V`, `DRAW char|rect|pattern|zigzag ...`
(a roomed line), `TEXT X, Y[, ATTR], "TEXT"` (`|` next line), `WARP TO n,
X, Y`, `SOUND n`, `SHOW`, `PAUSE n`, `WIN GAME`, `GAME OVER`, `BREAK`,
`OVERRIDE HIT` (in PLAYER HIT: no damage this time), `CALL name`.

The bytecode is described at the top of `tools/scc.c`.
