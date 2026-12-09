import sys, build, phys
build.read_tprops()
rooms, bad = build.build_world()
gs = build.grids(rooms)
cms = {build.name(*k): build.cmap_of(g) for k, g in gs.items()}
exs = {build.name(*k): [build.name(*x) if x else None for x in build.exits(*k)] for k in gs}
w = phys.World(cms, exs)
# sim.py ROOM PX PY FACE(0/1) JUMP(1/2) [KEYS: l r]
rm, px, py, face, jump = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])
p = phys.P(rm, px, py, phys.GROUND, face=face)
w.frame(p, 0, 0, jump)
for i in range(60):
    w.frame(p)
    print(p.room, p.px, p.py, p.st, end=' | ')
    if p.st == 0 or p.dead:
        break
print('DEAD' if p.dead else '')
