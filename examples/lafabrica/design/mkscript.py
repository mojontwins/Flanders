#!/usr/bin/env python3
"""LA FABRICA - writes gfx/script.txt: the four treasures, the three keys
and the cage, two extra lives. Edit the script itself afterwards if you
like; this only saves typing the same clauses nine times."""
import os
HERE = os.path.dirname(os.path.abspath(__file__))

# room numbers: row * 7 + column (map.txt counts them that way)
def n(rm):
    return int(rm[2]) * 7 + int(rm[1])

# name, flag, room, x, y (top left cell), tile, attr, w, hud x, text
TREASURES = [
    ('T1', 0, 'r60', 16, 10, 96, 6, 'THE GOLDEN WATCH!'),
    ('T2', 1, 'r04', 3, 4, 100, 6, 'THE CROWN!'),
    ('T3', 2, 'r22', 15, 9, 104, 5, 'THE GREAT DIAMOND!'),
    ('T4', 3, 'r41', 20, 16, 108, 7, 'THE DEEDS OF THE FACTORY!'),
]
KEYS = [('K1', 4, 'r01', 28, 6), ('K2', 5, 'r21', 20, 3), ('K3', 6, 'r31', 2, 4)]
LIVES = [('H1', 7, 'r03', 3, 5), ('H2', 8, 'r33', 8, 8)]
HUD_T = [1, 4, 7, 10]
HUD_K = [14, 16, 18]

o = []
w = o.append
w('# LA FABRICA - the script (written by design/mkscript.py; edit freely).')
w('# Four treasures, any order; the fourth is in a cage that three keys open.')
w('# Rooms are numbered row * 7 + column: r60 is 6, r04 is 28...')
w('')
for nm, f, *_ in TREASURES:
    w('ALIAS %%%s = %d' % (nm, f))
for nm, f, *_ in KEYS + LIVES:
    w('ALIAS %%%s = %d' % (nm, f))
w('ALIAS %TREASURES = 10')
w('ALIAS %KEYS = 11')
w('')
w('ENTERING GAME')
w('\tIF TRUE')
w('\tTHEN')
for (nm, f, rm, x, y, t, a, txt), hx in zip(TREASURES, HUD_T):
    w('\t\tDRAW pattern %d 22 %d 1 %d 23 2 2' % (hx, t, hx + 1))
for (nm, f, rm, x, y), hx in zip(KEYS, HUD_K):
    w('\t\tDRAW char %d 23 140 1' % hx)
w('\tEND')
w('END')
w('')
# what each room shows while it hasn't been taken
by_room = {}
for (nm, f, rm, x, y, t, a, txt) in TREASURES:
    by_room.setdefault(rm, []).append('\tIF %%%s = 0\n\tTHEN\n\t\tDRAW pattern %d %d %d %d %d %d 2 2\n\tEND' % (nm, x, y, t, a, x + 1, y + 1))
for (nm, f, rm, x, y) in KEYS:
    by_room.setdefault(rm, []).append('\tIF %%%s = 0\n\tTHEN\n\t\tDRAW char %d %d 140 6\n\tEND' % (nm, x, y))
for (nm, f, rm, x, y) in LIVES:
    by_room.setdefault(rm, []).append('\tIF %%%s = 0\n\tTHEN\n\t\tDRAW char %d %d 139 2\n\tEND' % (nm, x, y))
# the cage: open with the three keys (drawn before treasure 4)
by_room['r41'].insert(0, '\tIF %KEYS = 3\n\tTHEN\n\t\tDRAW rect 18 12 0 0 23 17\n\tEND\n'
                      '\tIF %KEYS < 3\n\tTHEN\n\t\tTEXT 5, 2, 70, "THREE KEYS OPEN THE CAGE"\n\tEND')
for rm in sorted(by_room, key=n):
    w('ENTERING SCREEN %s' % rm)
    for c in by_room[rm]:
        w(c)
    w('END')
    w('')

def box(x, y, wd=1):
    # the player's box (16x16 at PX, PY) touching cells x..x+wd-1 of row y
    return 'IF PLAYER IN_X (%d, %d)\n\tIF PLAYER IN_Y (%d, %d)' % (
        max(8 * x - 12, 0), 8 * (x + wd) - 4, max(8 * y - 12, 0), 8 * y + 4)

w('ON EVERY FRAME')
for (nm, f, rm, x, y, t, a, txt), hx in zip(TREASURES, HUD_T):
    w('\tIF NPANT = %d' % n(rm))
    w('\tIF %%%s = 0' % nm)
    w('\t' + box(x, y + 1, 2))
    w('\tTHEN')
    w('\t\t%%%s = 1' % nm)
    w('\t\t%TREASURES += 1')
    w('\t\tDRAW rect %d %d 0 0 %d %d' % (x, y, x + 1, y + 1))
    w('\t\tDRAW pattern %d 22 %d 70 %d 23 2 2' % (hx, t, hx + 1))
    w('\t\tSOUND TREASURE')
    w('\t\tTEXT %d, 2, 70, "%s"' % ((32 - len(txt)) // 2, txt))
    w('\tEND')
for (nm, f, rm, x, y), hx in zip(KEYS, HUD_K):
    w('\tIF NPANT = %d' % n(rm))
    w('\tIF %%%s = 0' % nm)
    w('\t' + box(x, y))
    w('\tTHEN')
    w('\t\t%%%s = 1' % nm)
    w('\t\t%KEYS += 1')
    w('\t\tDRAW char %d %d 0 0' % (x, y))
    w('\t\tDRAW char %d 23 140 70' % hx)
    w('\t\tSOUND KEY')
    w('\t\tTEXT 12, 2, 70, "A KEY!"')
    w('\tEND')
for (nm, f, rm, x, y) in LIVES:
    w('\tIF NPANT = %d' % n(rm))
    w('\tIF %%%s = 0' % nm)
    w('\t' + box(x, y))
    w('\tTHEN')
    w('\t\t%%%s = 1' % nm)
    w('\t\tLIFE += 1')
    w('\t\tDRAW char %d %d 0 0' % (x, y))
    w('\t\tSOUND LIFE')
    w('\t\tTEXT 9, 2, 66, "ONE LIFE MORE"')
    w('\tEND')
w('\tIF %TREASURES = 4')
w('\tTHEN')
w('\t\tSHOW')
w('\t\tPAUSE 50')
w('\t\tWIN GAME')
w('\tEND')
w('END')
open(os.path.join(HERE, '..', 'gfx', 'script.txt'), 'w').write('\n'.join(o) + '\n')
