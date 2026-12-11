# PHANTOMASA (TOTETE)

The 1993 BASIC game by LOKO SOFT (JLCG), made again with TOTETE for the ZX
Spectrum 48K. `build/game.tap` is the game.

## The game, stage by stage

| Rooms | Stage | Made by |
|---|---|---|
| r1-r9 | Fase 1: the 9 push-block rounds of 1993 | the BASIC lines themselves (design/build.py) |
| bonus1, stop1 | Bonus stage: catch the balls, a life every 1000 points | `rain` + PLAYER HIT, EXTERN 3 (the count) |
| laser | Fase 2: the beam and the mirrors, 5 rounds | EXTERN 4 (extern.h, assembly) |
| x1-x6 | Fase extra: 6 new push rounds | design/newrounds.py (found by the solver) |
| janken | Fase 3: rock, paper, scissors | EXTERN 5 (extern.h) |
| bonus2, stop2 | Bonus stage: catch the falling VIDA | `rain` + PLAYER HIT, EXTERN 2 |
| snot | Fase 4: get out before the snot gets you | `flood` |
| fight | The fight with Phantomas, best of three | EXTERN 6 (fight.h, design/ai.txt, design/FIGHT.md): the fighters are metasprites (engine/msprite.h) in front of block art (design/mkarena.py) |
| (won) | The ending and the rating | the story `ending` (gfx/stories.txt) |

Keys: O P walk, Q jump, H gives up the round (a life), ENTER pauses. For
testing, M + T together skips the round (in the laser, janken and the fight
too: it wins the round being played). In the fight, A
crouches and SPACE (or M) punches: low when crouched, a flying kick in the
air. In the laser stage, O P Q A move the cursor, SPACE puts a mirror or takes
it away (5 at most; ESPEJOS counts the ones left) and ENTER fires.

## Rebuilding

From this folder:

    python3 design/mktiles.py      # gfx/tiles.png, gfx/sprites.png, fighters.h
    python3 design/mkarena.py      # gfx/art/arena_bg.png (the fight's back wall)
    python3 design/build.py        # rooms, map, script, stories, cards.h, ai.h
    totete build .                 # build/game.tap

`build.py` checks every push round with `design/solver.py`, which plays the
1993 rules a loop at a time (TOTETE plays them the same way with
JUMP_RISE, JUMP_HOVER, FALL_SPEED and PUSH_AIR), and stops if one can't be
done. `design/shot.sh ROOM "KEYS" "FRAMES"` takes screenshots in zxheadless.

## The stories

The title, the texts between the stages and the ending are TOTETE stories:
`gfx/stories.txt`, written by `design/stories.py` (the screens drawn by the
1993 program are taken from it there). Once you edit them in TOTETE
Studio's Stories editor, run `python3 design/build.py --no-stories` so it
leaves them as they are.

## Where the art is

- `design/laser_jlcg.png`: the laser stage's cell, mirror and beam.
- `design/tiles_jlcg.png`: JLCG's tiles: bricks, the crate, the water, the
  lever, the barrier, the stalactites (round 4's ceiling is its lower half).
- `design/fighters_jlcg.png`: the fighters, 3 x 5 cells, 7 frames each
  (stand, walk, punch, crouch, low punch, jump, flying kick).
- `design/screens/*.png`: JLCG's ending screens (256 x 192, two colours a
  cell). New cells take tiles from the pool.
- The rest is drawn in `design/mktiles.py` as text, or taken from the 1993
  program (the font, the UDGs, the portrait).

Tiles left in the pool: 10 (246-255). Memory left: 1684 bytes. The C
scenes are mostly assembly because sccz80's C was four times longer.

## The 1993 program

`design/ph1993_ram.bin` (memory), `ph1993.bas` (listing),
`ph1993_lines.pkl` (its lines), `basic.py` (enough of a BASIC interpreter to
draw its screens). Fixed on the way: round 8's column (AT 10-N went
negative), the round cards of rounds 8 and 9, the laser's round 3 target.
