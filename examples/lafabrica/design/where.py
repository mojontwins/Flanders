import sys, build
build.read_tprops()
rooms, bad = build.build_world()
gs = build.grids(rooms)
w, seen, edges = build.check(gs)
rm = sys.argv[1]
by = {}
for (r, x, y, f) in seen:
    if r == rm:
        by.setdefault(y, []).append(x)
for y in sorted(by):
    xs = sorted(set(by[y]))
    print('py', y, 'row', y // 8 + 2, 'px', xs[0], '..', xs[-1], len(xs))
