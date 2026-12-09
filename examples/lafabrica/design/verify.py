"""Checks the game can be finished: every treasure, key and life can be
reached from the start, and lists the places from which they can't
(dead ends: those must kill, or be left by falling)."""
import build, phys
from collections import defaultdict

ITEMS = {
    'T1': ('r60', 16, 10), 'T2': ('r04', 3, 4), 'T3': ('r22', 15, 9), 'T4': ('r41', 20, 16),
    'K1': ('r01', 28, 6), 'K2': ('r21', 20, 3), 'K3': ('r31', 2, 4),
    'H1': ('r03', 3, 5), 'H2': ('r33', 8, 8),
}


def covers(st, item):
    rm, cx, cy = item
    r, px, py, f = st
    if r != rm:
        return False
    return (px >> 3) <= cx <= ((px + 15) >> 3) and (py >> 3) <= cy <= ((py + 15) >> 3)


def run(open_cage=True, quiet=False):
    build.read_tprops()
    rooms, bad = build.build_world()
    if open_cage:
        r = rooms[(4, 1)]
        r.rows = [row.replace('#', '.').replace('o', '.') if 11 <= i <= 17 else row for i, row in enumerate(r.rows)]
    gs = build.grids(rooms)
    w, seen, edges = build.check(gs)
    ok = True
    for k, it in ITEMS.items():
        got = [s for s in seen if covers(s, it)]
        if not got:
            ok = False
        if not quiet or not got:
            print(k, it, 'reached' if got else 'NOT REACHED')
    # dead ends: states from which no goal and not the start can be reached
    rev = defaultdict(list)
    for a, outs in edges.items():
        for b in outs:
            rev[b].append(a)
    goals = [s for s in seen if any(covers(s, it) for it in ITEMS.values())]
    good = set(goals)
    todo = list(goals)
    while todo:
        s = todo.pop()
        for p in rev[s]:
            if p not in good:
                good.add(p)
                todo.append(p)
    bad_states = defaultdict(list)
    for s in seen:
        if s not in good:
            bad_states[s[0]].append(s)
    for rm in sorted(bad_states):
        ss = bad_states[rm]
        print('dead end in', rm, len(ss), 'states, e.g.', sorted(ss)[:3])
    return ok


if __name__ == '__main__':
    run()


def all_goals():
    build.read_tprops()
    rooms, bad = build.build_world()
    r = rooms[(4, 1)]
    r.rows = [row.replace('#', '.').replace('o', '.') if 11 <= i <= 17 else row for i, row in enumerate(r.rows)]
    gs = build.grids(rooms)
    w, seen, edges = build.check(gs)
    rev = defaultdict(list)
    for a, outs in edges.items():
        for b in outs:
            rev[b].append(a)
    inter = None
    for k, it in ITEMS.items():
        if k.startswith('H'):
            continue
        g = set(s for s in seen if covers(s, it))
        todo = list(g)
        while todo:
            s = todo.pop()
            for p in rev[s]:
                if p not in g:
                    g.add(p)
                    todo.append(p)
        inter = g if inter is None else inter & g
    stuck = defaultdict(int)
    for s in seen:
        if s not in inter:
            stuck[s[0]] += 1
    print('states that cannot reach every treasure and key:', dict(stuck))
