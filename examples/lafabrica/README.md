# LA FABRICA

A TOTETE game for the ZX Spectrum 48K, rebuilt from a written description of a
game lost thirty years ago: an industrial-revolution city whose factory runs
itself. Phantomas has to bring back four treasures.

`build/game.tap` is ready to play. Open the folder in TOTETE Studio (or
Flanders Studio) to change anything; `totete build .` from the command line.

**Keys:** O P walk (the other way first turns round), Q high jump, A long jump.
Sinclair and Kempston joysticks too. 9 lives.

## The map (7 x 7 rooms)

```
        columns 0 ........................ 4  | 5 ..... 6
row 0   ROOFS: start at the left, walk right  | the shaft opens; TREASURE 1 (watch), top right
row 1   under the roof: floors that give way  | clouds all the way up and down
        over lava, KEY 1 / KEY 2 / KEY 3,     |
        the CAGE with TREASURE 4 (deeds)      |
rows 2-3  the hard climb; falls drop you back |
          to the belts. TREASURE 3 (diamond)  |
          in the middle                       |
rows 4-6  the belts over lava; TREASURE 2     |
          (crown) top left; the gate at the   |
          bottom (rooms 3-4,6: outside)       | the ground
```

The route: the roofs (gas from the chimneys: time your jumps; robots and crows)
lead to the shaft; fall down, walk left past the grass to the factory gate. In
the factory: the belts (conveyors carry you, lava under them) up and to the
left, the crown; the climb right and left, the diamond; the top floor with
floors that crumble, the three keys, the cage. A door in the cage room opens
on the shaft (from the shaft side it takes a long jump from a cloud to get
in). The clouds take you back up: to the roofs,
and to the watch at the very top. The treasures can be taken in any order; the
fourth found ends the game. Two extra lives are hidden (a side room left of the
climb, and a ledge in the climb).

`design/preview/map.png` is the whole map.

## The files

As any TOTETE game (see the manual), plus:

* `gfx/tiles.txt`: what some tiles do. The conveyors (left, right, animated),
  lava (animated), gears and panels (animated), the floors that crumble, and
  `keep 152-167` (the Spectrum block graphics: the title is drawn with them).
* `engine/`: the TOTETE engine this game is built with (tiles.txt support, the
  `vent` behaviour for the chimneys' gas).
* `design/`: the tools that made the rooms (Python 3 + Pillow). Not needed to
  build or to edit the game in the Studio; they are there to remake it:
  * `rooms_def.py` + `world.py`: the whole world drawn as one canvas of 7 x 7
    rooms sharing their edges as the engine does (a room's last two rows and
    columns are the next room's first two).
  * `build.py`: writes `gfx/rooms.txt` and `gfx/map.txt` from it, the previews,
    and checks with `phys.py` (the player's physics in Python, frame by frame
    as `engine/player.h`) that every room can be reached.
  * `verify.py`: every treasure, key and life reachable, and no place you can
    get stuck in (`python3 design/verify.py`).
  * `mkscript.py`: writes `gfx/script.txt` (treasures, keys, cage, lives).
  * `mktiles.py`: the new tiles and sprites, drawn as text, over the Phantomas
    compilation's sets.
  * `sim.py ROOM PX PY FACE JUMP`, `where.py ROOM`, `view.py ROOM...`: to look
    at one jump, at where the player can stand in a room, at rooms.
  * `tour.sh ROOM...`: after a build, a screenshot of each room in the
    headless emulator (`ZX=path/to/zxheadless design/tour.sh $(seq 0 48)`).

  Running `build.py` or `mkscript.py` overwrites rooms.txt, map.txt or
  script.txt: edit those in the Studio, or edit the design files, not both.

## Defaults to change

* The name, "LA FABRICA" (config.h GAME_NAME, title.h, hud.h).
* The title music is the TOTETE demo's (sound/title.txt).
* The texts (title.h, ending.h, the script's TEXT lines).
