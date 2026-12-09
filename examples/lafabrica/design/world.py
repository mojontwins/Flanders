"""LA FABRICA - the world: one canvas of 7x7 rooms.

Rooms share their edges as the engine does: room (C, R) is columns
30C..30C+31 and rows 20R..20R+21 of the canvas (a room's last two columns
are the first two of the room on its right, and so on), so a wall or a
floor between two rooms is drawn once and both show it.

Everything here is in canvas cells (X, Y); the baddies are in each room's
pixels (map.txt).
"""

W, H = 30 * 7 + 2, 20 * 7 + 2
CV = [['.'] * W for _ in range(H)]
OVR = {}        # (C, R) -> [(x, y, x2, y2, ch)]: cells of one room only
BAD = {}        # (C, R) -> [map.txt baddie lines]
NAMES = {}


def fill(ch, x, y, x2, y2):
    for j in range(y, y2 + 1):
        for i in range(x, x2 + 1):
            CV[j][i] = ch


def stamp(x, y, text):
    """text (lines) at (x, y); '.' leaves what is there, ',' clears"""
    for j, l in enumerate(text.strip('\n').split('\n')):
        for i, ch in enumerate(l):
            if ch == '.':
                continue
            CV[y + j][x + i] = '.' if ch == ',' else ch


def room_stamp(C, R, text, x0=2, y0=2):
    stamp(30 * C + x0, 20 * R + y0, text)


def cloud(x, y):
    stamp(x, y, '(@)\numy')


def bad(C, R, line):
    BAD.setdefault((C, R), []).append(line)


def ovr(C, R, x, y, x2, y2, ch):
    OVR.setdefault((C, R), []).append((x, y, x2, y2, ch))
EXTRA = {}      # (C, R) -> [objects in the room's cells]


def extra(C, R, obj):
    EXTRA.setdefault((C, R), []).append(obj)
