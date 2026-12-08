# TOTETE

**T**ime, **O**bjects, **T**riggers, **E**nemies, **T**raps, **E**xit: a
flip-screen platform game engine for the ZX Spectrum 48K, grown from the
Phantomas compilation's engine (pheng2). z88dk classic (sccz80) and
splib2tc (coloured masked sprites).

A game is a folder of plain files; `totete build GAME` makes the tape.

```
totete-studio.exe            the application (Windows)
totete-studio-linux-x86_64   the application (Linux)
engine/                      the engine, ready to copy (New project does it)
  engine.c printer.h player.h enemies.h script.h, behaviours/, splib/,
  sfx_player.h, beeptune.h, config.def, sound/
examples/starter/            one room: the smallest game, New project's default
examples/demo/               a three-room game using every part
examples/lafabrica/          a 49-room game: conveyors, floors that crumble,
                             animated tiles, chimneys puffing gas (and the
                             Python tools that designed and checked it)
examples/phantomasa/          JLCG's 1993 BASIC game: block graphics, push
                             puzzles, a fight, stories
examples/phantomas/          Phantomas, la coleccion: six games, one map,
                             a menu in C, items in the script, endings
docs/                        the manual (English, Spanish; F1 in the Studio)
env/bin/windows, env/bin/linux   command line tools: totete, zx0...
env/z88dk/                   the minimal z88dk (both systems)
app/src/totete/              the command line tool (also a library)
app/src/totete-studio/       the application (FLTK)
app/tests/                   build + run a key script in SkoolKit
app/dist.sh                  makes this package
```

The application and the command line tool find `engine/` and `env/z88dk/`
by themselves: nothing to install or set up. A game made with New project
gets its own copy of the engine.

TOTETE Studio has an editor for every part of a game: the configuration
form, the room graph, the room editor (tiles and baddies), the script, the
sound effects (with the exact sound), the title music (a tracker), and
the pixel editor for tiles.png and sprites.png. The manual
(`docs/manual-en.html`, `docs/manual-es.html`) explains it all.

## Building

The command line tool needs only a C compiler:

```
cd app/src/totete && make              # Linux, macOS, or Windows with MSYS2
env/bin/linux/totete-linux-x86_64 build examples/demo   # -> examples/demo/build/game.tap
```

The application needs FLTK 1.4 (`app/src/totete-studio/deps.sh` builds it)
and CMake: see `app/src/totete-studio/README.md`.

### On Windows

Install [MSYS2](https://www.msys2.org), open its **UCRT64** shell, and:

```
pacman -S --needed git make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake
cd app/src/totete && make                            # totete.exe
cd ../totete-studio && ./deps.sh                     # FLTK into deps/win
cmake -S . -B build -G "MSYS Makefiles" -DFLTK_DIR=$PWD/deps/win/CMake
cmake --build build                                  # build/totete-studio.exe
```

The programs it makes need nothing from MSYS2 to run (FLTK and the C++
library are linked in).

### The command line

`totete build GAME` makes the tape; `totete conv GAME` only converts
(build/*.h); `totete tap GAME` only makes the tape from build/game.bin;
`totete sfxwav GAME` writes each sound effect as `build/sfx_NAME.wav`,
timed as the player plays it. The engine is the game's own `engine/`
folder if it has one, else `-e DIR`, `$TOTETE_ENGINE`, or the package's.
z88dk: `$TOTETE_Z88DK` (its folder), else the package's `env/z88dk`, else
`zcc` in the PATH with its environment (ZCCCFG...).

## A game folder

| file | what |
|---|---|
| `config.h` | settings: player mode, jumps, damage, keys, MAX_ENEMIES... `engine/config.def` lists them all with their ranges and defaults; the build checks the values and fills in what config.h leaves out |
| `gfx/tiles.png` | 256x64, 32 tiles a row, light = ink; tiles 0-63 are the font |
| `gfx/rooms.txt` | rooms in roomed's format (`encoding compact`, `solid_bit 6`); `header BG HDR1`; rooms named `bg ...` are backdrops |
| `gfx/sprites.png` | 16x16 frames, 16 a row. 0-5 the player facing right: stand, walk, walk, jump, fall, dead (optional). A frame with red pixels has its own mask (red see-through, dark ink, light paper); without: light ink, the mask made around it |
| `gfx/sprites.txt` | the baddies' figures: `FIRST NAME [face]` (2 frames; `face`: mirrored when going left) |
| `gfx/map.txt` | `start ROOM X Y`; `room [N] NAME LEFT RIGHT UP DOWN [fly] [uses DESIGN] [at X Y]` and its baddies `BEHAVIOUR X1 Y1 X2 Y2 SPEED FIGURE INK`. `uses`: draw another room of rooms.txt (one drawing, several map rooms); `at`: where editors show the room |
| `gfx/script.txt` | the script (optional) |
| `gfx/loading.scr` | the loading screen (optional, 6912 bytes) |
| `sound/sfx.txt` | the sound effects (default: the engine's); it must have those in `engine/sound/required.txt` |
| `sound/title.txt` | the title song, Beeptune's text format (or `title.bts`); optional |
| `title.h` `ending.h` `hud.h` `user.h` | your code: title, endings, HUD (rows 22-23), `user_frame ()` |

Colours in rooms say what a cell is: BRIGHT solid, FLASH deadly (not
shown), both a platform (solid from above).

Only what the game uses is compiled: the behaviours map.txt names, the
script conditions and actions script.txt uses, the tiles the rooms draw.

## Behaviours

`engine/behaviours/list.txt`: linear, chaser, random, drop, ghost,
bouncer, hopper, platform (harmless, carries), faller, toggle (tiles). A
new one is a line there (`NAME ID sprite|tiles [harmless] [carries]
[shape S] [X1 "label"...]`: the shape and labels tell editors how to show
its parameters) and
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
X, Y`, `SOUND n` (or `SOUND NAME`, an effect of sfx.txt), `SHOW`, `PAUSE n`, `WIN GAME`, `GAME OVER`, `BREAK`,
`OVERRIDE HIT` (in PLAYER HIT: no damage this time), `CALL name`.

The bytecode is described at the top of `tools/scc.c`.

## Sound

Effects are played by `sfx_player.h` in the time each frame leaves over,
so they never stop the game; a more important effect (higher priority)
isn't cut by a lesser one. `sfx_play (SFX_NAME)` in your code. The title
plays `sound/title.txt` with `bt_loop (title_song)` until a key is pressed
(the demo's `title.h`).
