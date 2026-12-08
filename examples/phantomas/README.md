# Phantomas: la colección (LOKO SOFT 1990-1992) — TOTETE project

The six games of the pheng2 remake (`phcomp`), as one TOTETE Studio game.
Open this folder in TOTETE Studio (flanders.exe) and build.

| key | game | rooms |
|---|---|---|
| 1 | En el país brujil | bru_01 … bru_12 |
| 2 | En la luna | luna_01 … luna_14 |
| 3 | Cinco (versión 1) | v1_* |
| 4 | Cinco (versión 2) | v2_* |
| 5 | Infinito (versión 1) | i1_* |
| 6 | Infinito (versión 3) | i3_* |

## Where things are now

| pheng2 (`phcomp`) | here |
|---|---|
| `gfx/rooms.txt` | the same drawings (`gfx/rooms.txt`; the room editor). The header's second number (the text set) is 0: the texts are in the script |
| `gfx/games.txt` rooms, exits, enemies | `gfx/map.txt` (the map editor, the room editor's Baddies layer): every game in one map, no exits between games |
| `start`, `lives` of each game | the script, `ENTERING GAME`: `IF %GAME = n THEN WARP TO room, x, y` (and `LIFE = 3` for Infinito 1) |
| `gfx/texts.txt` | the script, `ENTERING SCREEN room` … `TEXT x, y, attr, "..."` |
| `item`, `goal` | the `item` baddie (stands there, animating) + the script's `PLAYER HIT`: an item sets `%ITEM` (X2 = 1: it goes once `%ITEM` is set); a goal plays the game's ending story and `WIN GAME` (Luna and Cinco 2: only with `%ITEM`) |
| `ending` texts | `gfx/stories.txt`: `end_brujas` … `end_infinito3` (the Stories editor); `pressakey` after any of them; `over` for game over |
| the menu (`src/phcomp.c`) | `title.h` (C): keys 1-6, Phantomas walking |
| the score line | `hud.h` |
| `ink` of each game | `hud.h` (`ph_inks`), given to the player by `extern.h` (EXTERN 0 in ENTERING GAME, which also sets `%GAME`) |
| hit box \|dx\| < 12, \|dy\| < 13 | `config.h`: PLAYER_HIT 12x12 @ 4,4 and BADDIE_HIT 11x13 @ 5,4 (the same) |
| sprites (4 frames: left, right) | TOTETE's layout: 2 frames facing right, mirrored (`face`) when they were mirrors |

`design/to_totete.py` made this project from `phcomp` (run once; running
it again overwrites everything). `design/orig/` has the BASIC listings.
