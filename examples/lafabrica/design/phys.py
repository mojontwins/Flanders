"""LA FABRICA - the TOTETE player's physics in Python (PLAYER_MODE 1,
TURN_FIRST 1, WALK_SPEED 2, AIR_CONTROL 0, FALL_KILLS 0), frame by frame
as engine/player.h does it, to check that every room can be crossed.

A room is a 22x32 list of cmap values (bits 0-1: 0 free, 1 solid, 2
deadly, 3 platform; 4/8 conveyor left/right, 16 crumbling).
"""

JUMP_HI = [(-6, 0), (-5, 0), (-5, 1), (-4, 1), (-4, 1), (-3, 1), (-3, 1), (-2, 1), (-1, 1), (-1, 1),
           (1, 1), (1, 1), (2, 1), (3, 1), (3, 1), (4, 1), (5, 1), (5, 1), (5, 0), (5, 0), None]
JUMP_LO = [(-4, 4), (-3, 4), (-3, 6), (-2, 4), (-2, 4), (-1, 6), (-1, 4),
           (1, 4), (1, 6), (2, 4), (2, 4), (3, 6), (3, 4), (4, 4), None]
TABS = {1: JUMP_HI, 2: JUMP_LO}
FALL = [1, 2, 2, 3, 3, 4, 4, 5, 6]
CONVEYOR_SPEED = 1

GROUND, RISE, FALLING = 0, 1, 2


class P:
    """the player: px py state facing(0 right, 1 left) pjt tab pfi pvx"""
    __slots__ = ('room', 'px', 'py', 'st', 'face', 'pjt', 'tab', 'pfi', 'pvx', 'exit', 'dead')

    def __init__(self, room, px, py, st=GROUND, face=0, pjt=0, tab=1, pfi=0, pvx=0):
        self.room, self.px, self.py, self.st, self.face = room, px, py, st, face
        self.pjt, self.tab, self.pfi, self.pvx = pjt, tab, pfi, pvx
        self.exit = 0
        self.dead = 0

    def key(self):
        return (self.room, self.px, self.py, self.st, self.face, self.pjt, self.tab, self.pfi, self.pvx)

    def copy(self):
        q = P(self.room, self.px, self.py, self.st, self.face, self.pjt, self.tab, self.pfi, self.pvx)
        return q


class World:
    def __init__(self, cmaps, exits):
        self.cm = cmaps          # room -> 22x32
        self.ex = exits          # room -> [L, R, U, D] (None: none)

    def cell(self, r, row, col):
        if row < 0 or row >= 22 or col < 0 or col >= 32:
            return 0
        return self.cm[r][row][col]

    def cols(self, p):
        c = p.px >> 3
        return range(c, c + (3 if p.px & 7 else 2))

    def rows(self, p):
        r = p.py >> 3
        return range(r, r + (3 if p.py & 7 else 2))

    def col_solid(self, p, col):
        return any(self.cell(p.room, r, col) & 3 == 1 for r in self.rows(p))

    def row_or(self, p, row):
        o, solid = 0, 0
        for c in self.cols(p):
            v = self.cell(p.room, row, c)
            o |= v
            if v & 3 == 1:
                solid = 1
        return o, solid

    def on_floor(self, p):
        if p.py & 7:
            return 0
        return self.row_or(p, (p.py >> 3) + 2)[0] & 1

    # each returns True if it could not move
    def left(self, p):
        if p.px == 0:
            if self.ex[p.room][0] is not None:
                p.exit = 1
            return True
        if (p.px & 7) == 0 and self.col_solid(p, (p.px >> 3) - 1):
            return True
        p.px -= 1
        return False

    def right(self, p):
        if p.px >= 240:
            if self.ex[p.room][1] is not None:
                p.exit = 2
            return True
        if (p.px & 7) == 0 and self.col_solid(p, (p.px >> 3) + 2):
            return True
        p.px += 1
        return False

    def up(self, p):
        if p.py == 0:
            if self.ex[p.room][2] is not None:
                p.exit = 3
            return True
        if (p.py & 7) == 0 and self.row_or(p, (p.py >> 3) - 1)[1]:
            return True
        p.py -= 1
        return False

    def down(self, p):
        if p.py >= 160:
            if self.ex[p.room][3] is not None:
                p.exit = 4
            else:
                p.dead = 1
            return True
        if (p.py & 7) == 0 and self.on_floor(p):
            return True
        p.py += 1
        return False

    def across(self, p, n):
        if not n or p.exit or not p.pvx:
            return
        for _ in range(n):
            if (self.right if p.pvx > 0 else self.left)(p):
                return

    def touch(self, p):
        r0, r1 = (p.py + 2) >> 3, (p.py + 15) >> 3
        c0, c1 = (p.px + 4) >> 3, (p.px + 11) >> 3
        for r in range(r0, r1 + 1):
            for c in range(c0, c1 + 1):
                if self.cell(p.room, r, c) & 3 == 2:
                    return True
        return False

    def land(self, p):
        if p.exit or p.dead:
            return
        p.st, p.pvx = GROUND, 0

    def fall(self, p):
        b = FALL[p.pfi]
        if p.pfi != 8:
            p.pfi += 1
        for _ in range(b):
            if self.down(p):
                self.land(p)
                return
        self.across(p, 1)

    def frame(self, p, kl=0, kr=0, jump=0):
        """one frame; jump 1 high, 2 long. Then the room change, if any."""
        p.exit = 0
        if p.st == GROUND:
            if self.on_floor(p) and not (p.py & 7):
                o = self.row_or(p, (p.py >> 3) + 2)[0] & 12
                if o in (4, 8):
                    for _ in range(CONVEYOR_SPEED):
                        if (self.left if o == 4 else self.right)(p):
                            break
            if kl:
                if p.face == 0:
                    p.face = 1
                else:
                    for _ in range(2):
                        if self.left(p):
                            break
            elif kr:
                if p.face == 1:
                    p.face = 0
                else:
                    for _ in range(2):
                        if self.right(p):
                            break
            if jump:
                p.tab, p.pvx, p.pjt, p.st = jump, (-1 if p.face else 1), 0, RISE
            elif not self.on_floor(p):
                p.pvx, p.pfi, p.st = 0, 0, FALLING
        elif p.st == RISE:
            e = TABS[p.tab][p.pjt]
            if e is None:
                p.pfi, p.st = 6, FALLING
                self.fall(p)
            else:
                p.pjt += 1
                dy, dx = e
                if dy < 0:
                    bumped = False
                    for _ in range(-dy):
                        if self.up(p):
                            bumped = True
                            break
                    if bumped:
                        if not p.exit:
                            p.pvx, p.pfi, p.st = 0, 0, FALLING
                            self.fall(p)
                    else:
                        self.across(p, dx)
                elif dy > 0:
                    landed = False
                    for _ in range(dy):
                        if self.down(p):
                            landed = True
                            break
                    if landed:
                        self.land(p)
                    else:
                        self.across(p, dx)
                else:
                    self.across(p, dx)
        else:
            self.fall(p)
        if not p.exit and not p.dead and self.touch(p):
            p.dead = 1
        if p.exit and not p.dead:
            nr = self.ex[p.room][p.exit - 1]
            p.room = nr
            if p.exit == 1:
                p.px = 240
            elif p.exit == 2:
                p.px = 0
            elif p.exit == 3:
                p.py = 160
            else:
                p.py = 0
        return p


ACTIONS = [(0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1), (0, 0, 2),
           (1, 0, 1), (0, 1, 1), (1, 0, 2), (0, 1, 2)]


def settle(w, p, limit=400):
    """frames with no keys until on the ground (or dead): the path of cells"""
    n = 0
    while p.st != GROUND and not p.dead and n < limit:
        w.frame(p)
        n += 1
    return p


def explore(w, starts, limit=300000):
    """every ground state (room px py face) reachable from starts (P)"""
    seen = {}
    todo = []
    for s in starts:
        s = settle(w, s.copy())
        if not s.dead:
            k = (s.room, s.px, s.py, s.face)
            seen[k] = None
            todo.append(s)
    edges = {}
    while todo and len(seen) < limit:
        s = todo.pop()
        k0 = (s.room, s.px, s.py, s.face)
        out = []
        for a in ACTIONS:
            q = s.copy()
            w.frame(q, *a)
            q = settle(w, q)
            if q.dead:
                continue
            k = (q.room, q.px, q.py, q.face)
            out.append(k)
            if k not in seen:
                seen[k] = k0
                todo.append(q)
        edges[k0] = out
    return seen, edges
