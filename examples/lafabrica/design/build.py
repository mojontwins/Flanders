#!/usr/bin/env python3
"""LA FABRICA - the room builder. The rooms are drawn as text in
design/rooms_def.py (a character per cell, see LEGEND); this turns them
into gfx/rooms.txt objects (char, rect, zigzag, pattern) and gfx/map.txt,
draws previews (design/preview/*.png) and checks with phys.py that the
game can be played through.

    python3 design/build.py            rooms.txt, map.txt, previews, check
"""
import os, sys
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.dirname(HERE)
sys.path.insert(0, HERE)

# attributes: ink + 8 * paper + 64 BRIGHT (solid) + 128 FLASH (deadly);
# both: a platform
SOL, DEA, PLA = 64, 128, 192

# char -> (kind, tile, attr). kind: c one tile, z zigzag from tile (with
# tile + 1), p2 a 2x1 pattern
LEGEND = {
    'B': ('z', 176, 7 + 2 * 8 + SOL),          # red bricks, solid
    'R': ('z', 176, 7 + 2 * 8),                # red bricks behind
    'Y': ('z', 176, 7 + 6 * 8 + SOL),          # yellow bricks, solid
    'U': ('z', 176, 7 + 1 * 8 + SOL),          # blue bricks, solid
    'S': ('c', 179, 7 + 3 * 8),                # roof slates
    's': ('c', 179, 7 + 3 * 8 + SOL),          # ... solid
    '^': ('c', 181, 6 + SOL),          # roof ridge
    '/': ('c', 148, 3 + SOL),          # roof slopes
    '\\': ('c', 149, 3 + SOL),
    'c': ('c', 182, 7 + 2 * 8 + SOL), 'C': ('c', 183, 7 + 2 * 8 + SOL),      # chimney top
    'h': ('c', 184, 7 + 2 * 8 + SOL), 'H': ('c', 185, 7 + 2 * 8 + SOL),      # chimney stack
    'W': ('c', 186, 7 * 8 + SOL),          # dwelling wall
    'w': ('c', 187, 6 * 8 + SOL),          # its little window
    'T': ('c', 188, 5),                # aerial
    'i': ('c', 189, 5),
    'G': ('p2', 202, 5 + PLA),         # girder (jump through)
    'P': ('c', 204, 5 * 8 + SOL),          # riveted plate
    'Q': ('c', 204, 7 * 8 + SOL),          # white plate
    '<': ('c', 205, 7 + SOL),          # conveyor left: belt, ends
    '{': ('c', 210, 7 + SOL),
    '}': ('c', 211, 7 + SOL),
    '>': ('c', 209, 7 + SOL),          # conveyor right
    '[': ('c', 212, 7 + SOL),
    ']': ('c', 213, 7 + SOL),
    '~': ('c', 214, 2 + DEA),          # lava
    'L': ('c', 217, 2 + 6 * 8 + DEA),
    '=': ('c', 219, 4),                # pipes
    '|': ('c', 220, 4),
    '1': ('c', 221, 4), '2': ('c', 222, 4), '3': ('c', 223, 4), '4': ('c', 224, 4),
    'v': ('c', 225, 2),          # valve wheel
    'X': ('c', 234, 6 + PLA),          # crumbling floor (jump through)
    'n': ('c', 237, 4),                # control panel
    '#': ('c', 239, 7 + SOL),          # the lock
    'o': ('c', 240, 6 + SOL),
    'z': ('c', 241, 6 + SOL),          # hazard stripes, solid
    'f': ('c', 242, 5),                # factory window
    'l': ('c', 243, 6), '!': ('c', 244, 7),   # a lamp hanging
    'g': ('c', 65, 4 + SOL),           # grass
    'e': ('c', 66, 4 + SOL),
    'F': ('c', 200, 7),                # fence
    '*': ('c', 201, 3),                # flowers
    '-': ('c', 177, 7 + PLA),          # a thin ledge (jump through)
    'k': ('c', 68, 7),                 # a star
    'K': ('c', 68, 5),
    'x': ('c', 255, SOL),              # an invisible wall
    'D': ('c', 236, 3 + SOL),          # gravel / rubble
    ' ': ('c', 0, 0),                  # blank (over the backdrop)
}


class Room:
    def __init__(self, name, rows, bg=0, extra=(), hdr1=0):
        self.name = name
        rows = list(rows)
        if len(rows) != 22:
            raise SystemExit('%s: %d rows' % (name, len(rows)))
        for i, r in enumerate(rows):
            if len(r) != 32:
                raise SystemExit('%s row %d: %d columns: [%s]' % (name, i, len(r), r))
        self.rows = rows
        self.bg = bg
        self.extra = list(extra)     # ('figure'|'rect'|'char'|..., words)
        self.hdr1 = hdr1


def objects(room):
    """the room's text into objects: (kind, x, y, tile, attr, x2, y2[, w, h])"""
    done = [[False] * 32 for _ in range(22)]
    out = []
    g = room.rows
    for y in range(22):
        for x in range(32):
            ch = g[y][x]
            if ch == '.' or done[y][x]:
                continue
            if ch not in LEGEND:
                raise SystemExit('%s: (%d,%d) %r not in the legend' % (room.name, x, y, ch))
            x2 = x
            while x2 + 1 < 32 and g[y][x2 + 1] == ch and not done[y][x2 + 1]:
                x2 += 1
            y2 = y
            while y2 + 1 < 22 and all(g[y2 + 1][i] == ch and not done[y2 + 1][i] for i in range(x, x2 + 1)):
                y2 += 1
            for j in range(y, y2 + 1):
                for i in range(x, x2 + 1):
                    done[j][i] = True
            kind, t, a = LEGEND[ch]
            if kind == 'z':
                out.append(('zigzag', x, y, t if (x + y) % 2 == 0 else t + 1, a, x2, y2))
            elif kind == 'p2':
                if x == x2 and y == y2:
                    out.append(('char', x, y, t + (x & 1), a))
                else:
                    tt = t if x % 2 == 0 else t + 1
                    if tt == t:
                        out.append(('pattern', x, y, t, a, x2, y2, 2, 1))
                    else:   # starts on the second tile: a char, then the rest
                        out.append(('char', x, y, t + 1, a))
                        for j in range(y + 1, y2 + 1):
                            out.append(('char', x, j, t + 1, a))
                        if x2 > x:
                            out.append(('pattern', x + 1, y, t, a, x2, y2, 2, 1))
            elif x == x2 and y == y2:
                out.append(('char', x, y, t, a))
            else:
                out.append(('rect', x, y, t, a, x2, y2))
    for e in room.extra:
        out.append(e)
    return out


def draw(objs, grid):
    """the engine's room_fill: objs on grid [row][col] = (tile, attr)"""
    for o in objs:
        k = o[0]
        if k == 'char':
            _, x, y, t, a = o[:5]
            x2, y2, w, h, zz = x, y, 1, 1, 0
        elif k == 'rect':
            _, x, y, t, a, x2, y2 = o[:7]
            w, h, zz = 1, 1, 0
        elif k == 'zigzag':
            _, x, y, t, a, x2, y2 = o[:7]
            w, h, zz = 1, 1, 1
        elif k == 'pattern':
            _, x, y, t, a, x2, y2, w, h = o
            zz = 0
        elif k == 'figure':
            _, x, y, t, a, w, h = o
            x2, y2, zz = x + w - 1, y + h - 1, 0
        for row in range(y, y2 + 1):
            for col in range(x, x2 + 1):
                if zz:
                    tile = t + ((col - x + row - y) & 1)
                elif t == 255:
                    tile = 255
                else:
                    tile = t + ((row - y) % h) * w + (col - x) % w
                if 0 <= row < 24 and 0 <= col < 32:
                    grid[row][col] = (tile, a)


def obj_line(o):
    k = o[0]
    if k == 'figure':       # a pattern of one copy
        _, x, y, t, a, w, h = o
        return 'pattern %d %d %d %d %d %d %d %d' % (x, y, t, a, x + w - 1, y + h - 1, w, h)
    return k + ' ' + ' '.join(str(v) for v in o[1:])


# ---------------------------------------------------------------- tiles.txt
TPROPS = {}     # tile -> set of 'L' 'R' 'C' 'A'


def read_tprops():
    p = os.path.join(GAME, 'gfx', 'tiles.txt')
    for l in open(p):
        w = l.split('#')[0].split()
        if not w:
            continue
        if w[0] in ('conveyor_left', 'conveyor_right'):
            for t in w[1:]:
                TPROPS.setdefault(int(t), set()).add('L' if w[0] == 'conveyor_left' else 'R')
        elif w[0] == 'crumble':
            TPROPS.setdefault(int(w[1]), set()).add('C')


def cmap_of(grid):
    cm = [[0] * 32 for _ in range(22)]
    for r in range(22):
        for c in range(32):
            t, a = grid[r][c]
            v = (a >> 6) & 3
            v = ((a >> 7) & 1) << 1 | ((a >> 6) & 1)
            pr = TPROPS.get(t, ())
            if 'L' in pr: v |= 4
            if 'R' in pr: v |= 8
            if 'C' in pr: v |= 16
            cm[r][c] = v
    return cm


# ---------------------------------------------------------------- previews
ZX = [(0, 0, 0), (0, 0, 205), (205, 0, 0), (205, 0, 205), (0, 205, 0), (0, 205, 205), (205, 205, 0), (205, 205, 205)]
ZXB = [(0, 0, 0), (0, 0, 255), (255, 0, 0), (255, 0, 255), (0, 255, 0), (0, 255, 255), (255, 255, 0), (255, 255, 255)]
_tiles = None


def render(grid, sprites=(), marks=()):
    global _tiles
    if _tiles is None:
        _tiles = Image.open(os.path.join(GAME, 'gfx', 'tiles.png')).convert('L')
    im = Image.new('RGB', (256, 192))
    px = im.load()
    for r in range(24):
        for c in range(32):
            t, a = grid[r][c]
            if t == 255:
                t = 0
            ink = (ZXB if a & 64 else ZX)[a & 7]
            pap = (ZXB if a & 64 else ZX)[(a >> 3) & 7]
            tx, ty = (t % 32) * 8, (t // 32) * 8
            for y in range(8):
                for x in range(8):
                    px[c * 8 + x, r * 8 + y] = ink if _tiles.getpixel((tx + x, ty + y)) > 128 else pap
    for (x, y, col) in marks:
        for i in range(16):
            for j in (0, 15):
                if 0 <= x + i < 256 and 0 <= y + j < 192:
                    px[x + i, y + j] = col
                if 0 <= x + j < 256 and 0 <= y + i < 192:
                    px[x + j, y + i] = col
    return im

LEGEND.update({
    '(': ('c', 194, 7 + PLA), '@': ('c', 195, 7 + PLA), ')': ('c', 196, 7 + PLA),
    'u': ('c', 197, 7), 'm': ('c', 198, 7), 'y': ('c', 199, 7),
    '5': ('c', 226, 6), '6': ('c', 227, 6), '7': ('c', 228, 6), '8': ('c', 229, 6),
})


# ====================================================================== the game
BG_NIGHT = Room('bg night', ['.' * 32] * 22)
BG_WORKS = Room('bg works', ['.' * 32] * 22)


def bg_objects():
    night = [('char', x, y, 68, a) for (x, y, a) in
             ((3, 1, 7), (12, 3, 5), (19, 0, 7), (27, 2, 5), (7, 6, 5), (24, 7, 7),
              (15, 9, 7), (30, 11, 5), (2, 12, 7), (10, 15, 5), (21, 17, 7), (28, 19, 5), (5, 20, 5))]
    # (sprites take their colour only over blank cells: the works stay dark)
    works = [('char', x, y, 68, 1) for y in range(4, 20, 5) for x in range(5 + (y % 2) * 4, 30, 8)]
    return night, works


def name(C, R):
    return 'r%d%d' % (C, R)


def build_world():
    import importlib
    import world
    importlib.reload(world)
    if 'rooms_def' in sys.modules:
        importlib.reload(sys.modules['rooms_def'])
    else:
        import rooms_def
    from world import CV, OVR, BAD, EXTRA
    rooms = {}
    for R in range(7):
        for C in range(7):
            rows = [''.join(CV[20 * R + y][30 * C:30 * C + 32]) for y in range(22)]
            g = [list(r) for r in rows]
            for (x, y, x2, y2, ch) in OVR.get((C, R), []):
                for j in range(y, y2 + 1):
                    for i in range(x, x2 + 1):
                        g[j][i] = ch
            factory = 1 <= R <= 5 and C <= 4 or R == 6 and C <= 2
            rooms[(C, R)] = Room(name(C, R), [''.join(r) for r in g], bg=2 if factory else 1,
                                 extra=EXTRA.get((C, R), []))
    return rooms, BAD


def exits(C, R):
    """L R U D: the neighbours, but walls where the world has them"""
    def ok(c, r):
        return 0 <= c < 7 and 0 <= r < 7
    e = [(C - 1, R), (C + 1, R), (C, R - 1), (C, R + 1)]
    e = [n if ok(*n) else None for n in e]
    shaft = C >= 5
    outside = R == 6 and C in (3, 4)
    if R == 0 and C <= 4:
        e[3] = None                     # the roofs: falls to the street
    if R == 1 and C <= 4:
        e[2] = None                     # the factory: the roof above
    if C == 4 and 1 <= R <= 5 and R != 1:
        e[1] = None                     # the factory wall on the shaft
    if C == 5 and 1 <= R <= 5 and R != 1:
        e[0] = None
    if outside:
        e[2] = None
    if R == 5 and C in (3, 4):
        e[3] = None
    return e


START = ('r00', 24, 96)


def write_files(rooms, bad):
    night, works = bg_objects()
    out = ['# LA FABRICA: the rooms. Made by design/build.py from design/rooms_def.py',
           '# (or edit them here, in TOTETE Studio). "header BG HDR1": BG 1 night, 2 the works.',
           'encoding compact', 'solid_bit 6', '']
    for nm, objs in (('bg night', night), ('bg works', works)):
        out += ['room ' + nm, 'header 0 0'] + [obj_line(o) for o in objs] + ['end', '']
    for R in range(7):
        for C in range(7):
            rm = rooms[(C, R)]
            out += ['room ' + rm.name, 'header %d %d' % (rm.bg, rm.hdr1)]
            out += [obj_line(o) for o in objects(rm)] + ['end', '']
    open(os.path.join(GAME, 'gfx', 'rooms.txt'), 'w').write('\n'.join(out))
    m = ['# LA FABRICA: the map (7 x 7 rooms). Made by design/build.py.',
         '#   room N NAME LEFT RIGHT UP DOWN, then its baddies:',
         '#   BEHAVIOUR X1 Y1 X2 Y2 SPEED FIGURE INK (pixels; INK + 64 BRIGHT)', '',
         'start %s %d %d' % START, '']
    n = 0
    for R in range(7):
        for C in range(7):
            e = exits(C, R)
            m.append('room %d %s %s at %d %d' % (n, name(C, R),
                     ' '.join(name(*x) if x else '-' for x in e), C * 300, R * 220))
            m += bad.get((C, R), [])
            n += 1
    open(os.path.join(GAME, 'gfx', 'map.txt'), 'w').write('\n'.join(m) + '\n')


def grids(rooms):
    night, works = bg_objects()
    gs = {}
    for k, rm in rooms.items():
        g = [[(0, 7)] * 32 for _ in range(24)]
        draw(night if rm.bg == 1 else works, g)
        draw(objects(rm), g)
        gs[k] = g
    return gs


def world_png(gs, path, dots=(), marks=None):
    im = Image.new('RGB', (7 * 260, 7 * 180), (40, 40, 60))
    for (C, R), g in gs.items():
        r = render(g, marks=(marks or {}).get((C, R), ()))
        im.paste(r.crop((0, 0, 256, 176)), (C * 260, R * 180))
    px = im.load()
    for (C, R, x, y) in dots:
        X, Y = C * 260 + x + 8, R * 180 + y + 15
        for d in ((0, 0), (1, 0), (0, 1), (1, 1)):
            if 0 <= X + d[0] < im.size[0] and 0 <= Y + d[1] < im.size[1]:
                px[X + d[0], Y + d[1]] = (0, 255, 0)
    im.save(path)


def check(gs, extra_starts=()):
    import phys
    idx = {}
    cms, exs = {}, {}
    for (C, R), g in gs.items():
        cms[name(C, R)] = cmap_of(g)
        e = exits(C, R)
        exs[name(C, R)] = [name(*x) if x else None for x in e]
    w = phys.World(cms, exs)
    starts = [phys.P(START[0], START[1], START[2], phys.FALLING)] + list(extra_starts)
    seen, edges = phys.explore(w, starts)
    return w, seen, edges


def main():
    read_tprops()
    rooms, bad = build_world()
    write_files(rooms, bad)
    gs = grids(rooms)
    w, seen, edges = check(gs)
    dots = []
    for (rm, x, y, f) in seen:
        C, R = int(rm[1]), int(rm[2])
        dots.append((C, R, x, y))
    os.makedirs(os.path.join(HERE, 'preview'), exist_ok=True)
    world_png(gs, os.path.join(HERE, 'preview', 'world.png'), dots)     # with where you can stand
    world_png(gs, os.path.join(HERE, 'preview', 'map.png'))
    vis = sorted({k[0] for k in seen})
    print('reachable rooms:', len(vis), ' '.join(vis))
    print('ground states:', len(seen))
    return rooms, gs, w, seen, edges


if __name__ == '__main__':
    main()
