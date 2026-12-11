# The fight with Phantomas: how it works

The last stage of Phantomasa: Phantomasa against Phantomas, best of three
rounds, in the arena of the 1993 program. The code is `fight.h`. It is
entered from the script of room `fight` (`EXTERN 6` → `ex_fight ()` in
`extern.h`). Phantomas's behaviour comes from `design/ai.txt`, which
`design/build.py` turns into `ai.h`.

## 1. From 1993 to now

| | 1993 (lines 2850-2950, 7000-7700) | Now |
|---|---|---|
| Phantomas | a fixed list of 202 moves (DATA, line 6580), played in a loop: 1 left, 2 right, 3 punch, 4 jump | a weighted choice from a table, by distance and by what she is doing, with a reaction time that shrinks each round |
| Moves | walk, jump, punch | walk, jump, punch, crouch, low punch, flying kick |
| Hits | a punch hits where the fist is (1 energy) | a rock-paper-scissors rule (section 4) |
| Drawing | PRINT of UDGs | tiles, 3 x 5 cells a frame, 7 frames each (JLCG's `design/fighters_jlcg.png`) |
| Kept | energy 10, best of three, the texts ("GRR- VEO QUE HAS LLEGADO", "GANA PHANTOMAS"...), the arena |

## 2. The shape of the code

```
ex_fight                      the match: texts, rounds until one side has 2,
 │                            a lost match costs a life and starts again
 └ f_one                      one round, until someone is knocked out
    └ every 2 frames (a tick):
       f_turn (her)    f_load → f_keys  → f_step → f_save
       f_turn (him)    f_load → f_brain → f_step → f_save
       f_show                 rub out who changed, then draw them again
```

**Two records and a scratch pair.**
- `F0` is Phantomasa and `F1` is Phantomas: 14 bytes each (x, y, state,
  timer, energy, jump tick, jump direction, air kick, has hit, where it was
  drawn, walk counter, forward).
- `f_load` copies the fighter whose turn it is to `C` and the other one to
  `O`. `f_save` copies both back.
- So the assembly always works on fixed addresses (`_C+2` is "my state",
  `_O+4` is "his energy") and the same code serves both fighters. The README
  says why it is assembly: sccz80's C for this came out four times longer.

**Intent, then move.** Each turn splits into two steps:
1. **An intent byte**, `f_in`: LEFT 1, RIGHT 2, JUMP 4, DOWN 8, HIT 16.
   - For her it comes from the keys (`f_keys`: O P Q A, SPACE or M,
     Sinclair, Kempston). HIT counts only on the press, not while it is held.
   - For him it comes from the AI (`f_brain`).
2. **The move**, `f_step`. It only applies the intent and doesn't care
   who produced it, so both fighters obey the same rules exactly.

## 3. States and timing

A tick is 2 frames (25 a second). The states (`FS_*`):

| State | Frame | Lasts | Leaves to |
|---|---|---|---|
| STAND 0 | stand | while there is no intent | any |
| WALK 1 | walk / stand, every 2 steps | while LEFT/RIGHT is held; a column every other tick | any |
| CROUCH 3 | crouch | while DOWN is held | any |
| PUNCH 2 | punch | 4 ticks; it hits on the 2nd | STAND |
| CKICK 4 (low punch) | ckick | 6 ticks; it hits on the 3rd | CROUCH |
| JUMP 5 | jump, or akick once HIT is pressed | 8 ticks: rows -1 -1 -1 0 0 +1 +1 +1 (`f_jdy`); across, a column on odd ticks (4 at most) | STAND |
| HURT 7 | stand, blinking red | 5 ticks | STAND |
| KO 8 | crouch, in red | until the round ends | — |

- **Free states:** STAND, WALK and CROUCH take a new intent each tick.
  - JUMP beats HIT, which beats DOWN, which beats walking.
  - HIT while crouched, or HIT together with DOWN, is a low punch.
- **Busy states:** the other states run out their timer first.
- **The flying kick:** HIT pressed during a jump turns it on for the rest
  of the jump. From then on, every tick tests for a hit until one lands.

**Space.**
- The fighters are 3 columns wide. Phantomasa is always on the left and
  faces right; Phantomas is always on the right and faces left. Neither
  ever turns round.
- `fcan` keeps their left columns at least 4 apart, so there is at least
  one free column between them. It also keeps both fighters inside
  columns 0-29.
- **Jumping over the other:** a jump towards the other may take the gap to
  3 for one tick. On the next tick `f_step` sees it, reverses the jump, and
  throws the jumper back up to 3 columns, with the OUCH sound.
- So nobody gets past the other, and "forward" never has to change.

## 4. Hitting (`fattack`)

An attack lands only if:
- the gap (his left column minus hers) is under 5. In practice that means
  4, the closest they can be, so attacks only reach a fighter who is right
  next to you;
- the other fighter isn't knocked out;
- the other fighter's state is one this attack can hit:

| Attack | Damage | Hits | Misses |
|---|---|---|---|
| punch | 1 | standing, walking, jumping, hurt | crouched, low punching |
| low punch | 2 | everything on the ground | jumping |
| flying kick | 2 | everything on the ground | jumping |

Low attacks are worth twice a punch. Every move has an answer:
- **Crouching** beats a punch.
- **Jumping** beats a low punch and a flying kick.
- **A punch** beats a jump.

**After a hit:**
- The victim loses the energy and goes HURT for 5 ticks, or KO at 0.
- A victim who was in the air is put back on the ground at once, and loses
  their kick.
- The victim is pushed back one column, if there is room.
- The attacker's "has hit" flag stops the same attack from hitting twice.
- HURT doesn't protect anyone, so a hurt fighter can be hit again (a
  combo). Only KO does.

`fattack` changes `O`. That is why it saves both records and redraws the
HUD (row 23: one block of the energy bar per point), then loads them again.

## 5. How Phantomas decides (`f_brain`, `design/ai.txt`)

Each tick, he does one of the following:

1. **Jumping:** if the jump was a `jumpin`, he presses HIT from the jump's
   2nd tick on, which makes it a flying kick.
2. **Busy** (punch, low punch, hurt, KO): nothing.
3. **An action still running** (`ai_t` > 0): he keeps holding its
   direction or DOWN.
   - wait lasts 2 ticks, crouch 5.
   - approach and retreat last 3 ticks, and approach gets 0-3 more at
     random.
   - A punch is a single press and its state does the rest.
4. **Reaction time still running** (`ai_wait` > 0): nothing, which shows as
   standing.
5. **Otherwise he thinks:**
   - **Distance:** close (gap ≤ 4), mid (≤ 8) or far.
   - **What she is doing:** ground (stand, walk), low (crouch, low punch),
     air (jump) or busy (punch, hurt, KO).
   - **The choice:** that row of `ai_w` holds 9 weights: wait, approach,
     retreat, punch, crouch, ckick, jump, jumpin, jumpback. A random number
     below their sum picks one action, each as likely as its weight.
   - **The intent:** `ai_in` turns the action into an intent (approach is
     LEFT, because he faces left). `ai_len` gives how long it lasts.
   - **The next think:** `ai_wait` is set to the reaction time of the round
     (`ai_react`: 7, 5, then 3 ticks, about 0.28 s, 0.2 s and 0.12 s).

So the time between two decisions is the action's length plus the reaction
time, and he speeds up round by round. The table in `ai.txt`, in words:
- **Close:** punch her if she stands or jumps; flying-kick her if she
  crouches; trade blows if she is busy.
- **Mid:** come closer, or jump in.
- **Far:** come closer.

**To tune him:** edit `design/ai.txt` (the weights, and the `react` line),
then run `python3 design/build.py` (or `--no-stories` to leave the stories
alone), then `totete build .`. Nothing in `fight.h` needs to change.

## 6. Drawing (`f_show`, `fcells`, `fframe`)

The fighters are tiles, not sprites, so they don't flicker and can be as big
as 3 x 5 cells.

- **The frames:** `fr_tab` (`fighters.h`, made by `design/mkfighters.py`)
  holds 2 fighters x 7 frames x 15 cells. That is 98 different tiles; 0 is
  an empty cell.
- **The colours:** the cells are written with `pr_put`. White is
  Phantomasa, cyan Phantomas; red means hurt (on odd ticks) or KO.
- **What is drawn:** `fframe` picks the frame from the state. A frame
  number + 8 means red.
- **Updating:** `f_show` works in two passes over both fighters.
  - First it rubs out every fighter whose frame, column or row changed.
  - Then it draws those fighters again.
  - Doing all the rubbing out first means one fighter's old cells can't
    wipe the other's new ones when they are close.
- **Only what moved:** the cells last drawn are remembered (`c_dx`, `c_dy`,
  `c_df`), so a fighter who hasn't changed costs nothing.

## 7. Rounds and the match

- **Each round** (`f_one`):
  - redraws the arena (story `arena`);
  - puts her at column 8 and him at 21, energy 10, standing;
  - gives him 8 ticks before he thinks for the first time;
  - shows "ROUND n" for 50 frames;
  - runs until a KO, then "GANA PHANTOMASA" or "GANA PHANTOMAS".
- **To win the match** she needs 2 rounds.
- **If he gets 2 first,** she loses a life (`ex_lose`) and the whole match
  starts again from 0-0, opening texts included. With no lives left it is
  game over.
- **M + T** (the testers' skip) knocks him out on the spot.

## 8. Things worth knowing when changing it

- **Reach** comes from two numbers: the minimum gap of 4 in `fcan`, and the
  `cp 5` in `fattack`. To give attacks more reach, raise the second; to let
  the fighters come closer, lower the first.
- **Damage** is the 1 or 2 put into B in `fattack`.
- **Timings** are the `ld a, 4` (punch) and `ld a, 6` (low punch) in
  `f_step`, and its `cp 2` and `cp 3` (the tick the attack hits). The jump
  is `f_jdy` and its `cp 8`. HURT is the `ld a, 5` in `fattack`.
- **No turning round:** `c_fw` is set once per round. If you ever let the
  fighters pass each other, `fcan`, `fattack`'s push back and the
  approach/retreat intents of `ai_in` all assume she is on the left.
- **Assembly comments:** no apostrophes in them (z88dk's assembler stops
  there), and keep `jr` jumps within ±127 bytes.
