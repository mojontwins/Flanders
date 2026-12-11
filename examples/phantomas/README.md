# Phantomas: la colección (LOKO SOFT 1990-1992) — TOTETE project

The six games of the pheng2 remake (`phcomp`), as one TOTETE Studio game.
Open this folder in TOTETE Studio (flanders.exe) and build.

| key | game | rooms |
|---|---|---|
| 1 | En el país brujil | bru_01 … bru_12 |
| 2 | En la luna | luna_01 … luna_14 (the original 1992 rooms) |
| 3 | Cinco (versión 1) | v1_* |
| 4 | Cinco (versión 2) | v2_* |
| 5 | Infinito (versión 1) | i1_* |
| 6 | Infinito (versión 3) | i3_* (plus i3_blue, i3_matrix, i3_vehicle from the original) |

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

## Luna: the original rooms

`design/luna/luna_rooms.py` replaced the luna section with the rooms of the
original tape (Phantomas en la luna, LOKO SOFT 1992), taken cell for cell
from the running game (`design/luna/cells.json`; `luna_new.bas.txt` is the
decompiled program):

- rooms 1-7 on the backdrop `bg luna` (the sky with the mountains, the
  grass); solid cells (in the original, any cell that isn't white on black)
  are BRIGHT, the water of room 6 FLASH. The rooms are as the original drew
  them: some need platforms moved to work with these jumps.
- 7 → 8 → 9 down (the hole, the cave), 9 → 10 the rocket takes off (story
  `luna_launch`, once: `%LAUNCH`), 11 → 12 the door at column 27 (ON EVERY
  FRAME), 12 → 13 → 14 up (falling back down).
- the patrollers are `android` (ink 1, as the original's blue), the green
  aliens of room 9 `blob`, the three computers `item` (PLAYER HIT shows
  their part of the password: OSCO, PIO, ESTET).
- the white square of room 14 asks for the password (EXTERN 1 in
  `extern.h`): ESTETOSCOPIO plays `end_luna` (stars, the ship, Phantomas,
  the original's text, "LEGO" sic) and wins; a wrong one sends you back.

Run once (it edits the files in place).

## Infinito 3: the original's missing rooms and cutscenes

`design/inf3/inf3_scenes.py` added what the remake lacked from the original
(`design/inf3/inf3.bas.txt`, the decompiled program):

- `i3_blue` (the empty blue room) after i3_06; leaving it to the right plays
  `i3_stairs` (Phantomas down the stairs) and goes on to i3_07.
- leaving `i3_09` (the robots) to the right plays `i3_falling` and lands in
  `i3_matrix` ("THE ANDROID MATRIX", the blinking figure: an `item` with a
  blank frame), which leads to i3_10.
- `i3_vehicle` after i3_14: walking up to the vehicle plays `i3_ride`
  (across one screen, into the hole on the next, and off) and goes on to
  the final room, i3_15.
- `bg andromeda` now has the red floor: the Infinito rooms that had it don't
  draw it again, the ones with a hole cut it out, the blue and green ones
  draw theirs over it.

Run once (it edits the files in place).

`design/to_totete.py` made this project from `phcomp` (run once; running
it again overwrites everything). `design/orig/` has the BASIC listings.

## Cinco 2: el bosque de los canutos

The original's forest (16 screens, 8x2, built from 10 fixed pieces per
screen on or off: `design/bosque/bosque_16.png`) is redesigned as a 4x4
maze that works with these jumps (`design/bosque/PLAN.md`,
`design/bosque/bosque_4x4.png`): rooms `bq_00` … `bq_15` (they replace
v2_09 … v2_13, and the backdrop `bg mountains` they used).

- all 16 use one room design, `bq` (HDR1 7): draw its background in the
  room editor (decoration only: no BRIGHT or FLASH colours): Map, Shared
  designs, bq in the tree, or any bq_XX room (they all draw it).
- `ENTERING ANY: IF HDR1 = 7 THEN EXTERN 2` draws each room's pieces
  (`bq_draw` in `extern.h`) from its word in `bq_words`: middle band and
  floor (log or 2x2 stone per slot), trunks; the top band is the floor of
  the room above; stepping stones under the stones; walls on the map's
  edges; spikes in the floor's gaps on the bottom row; sometimes a pool.
  Colours and the middle band's heights are random, from ROM bytes picked
  by the room number, so a room always looks the same. The Studio's map
  shows only the background: the pieces appear in the game.
- in from v2_08 at bq_15 (the bottom right, its wall open at rows 18-19);
  the treasure (`key`, `%ITEM`) in bq_03, the bird and the EXIT in bq_00.
- the stones and trunks are the original's (tiles 208-219, `gfx/tiles.txt`
  keeps them and the logs, the water and the spikes the code draws).
- COMPRESS_ROOMS is on (config.h) to make room for it.

## Brujil: the Phantomas Engine rooms (phe_1 … phe_5, phe_sky)

Five screens of the 2013 Phantomas Engine demo (br003, room02, room03,
room05, room06; `design/pheng/demo_screens.png` has all its screens) go
between bru_05 and bru_06 (`design/pheng/in_game.png`). Converted by
`design/pheng/convert.py` (and `mapedit.py` for the map) with these rules:
no broken bricks (the bru brick), no green dots, our water and grass, the
yellow rocks as yellow stones (ab); the demo's bushes and the lightning are
new tiles (220-226). Its slopes are whole steps a jump reaches (room03's
staircase: 4 rows a step; room05's tower a row lower), and the edges meet
bru_05 and bru_06 level. Above each one, a sky room (`phe_N_sky`, all on
the design `phe_sky`, the demo's room 4; no baddies): up from any of them,
down back. The baddies are the demo's (world.h), as linear bats and witches.
