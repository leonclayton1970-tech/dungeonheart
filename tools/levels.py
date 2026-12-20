#!/usr/bin/env python3
"""Build the floors: levels/*.py describe each floor by carving rooms; this writes build/floors.c and checks every
floor can be finished (LLD p.11: reachability with seals, keys and doors). Run: python3 tools/levels.py [--show]"""
import sys, os, glob, collections
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FLOOR, WALL, SPIKE, EXIT, GATE, SECRET, SAFE, TREASURE, OBST, SHRINE, SOFT, WATER, DEEP, PLATE, BELT_E, BELT_S = range(16)
PICK = "BREAD FEAST KEY SEAL GOLD TREASURE SHARD HEART RUNE_EMBER RUNE_STORM RUNE_ICE RUNE_VOID RUNE_VENOM RUNE_LIGHT STONE".split()
ENEMY = {"runner": 1, "archer": 2, "revenant": 3, "rat": 4, "wraith": 5, "priest": 6, "sporeling": 7, "spitter": 8, "stalker": 9, "knight": 10, "siren": 11, "eel": 12, "imp": 13, "golem": 14, "witch": 15, "crawler": 16, "sentinel": 17, "weeper": 18, "seraph": 19, "hound": 20, "breaker": 21}
CH = ".#^X+%s$o&*~=_>v"

class Floor:
    def __init__(self, name, w=48, h=40, budget=12, boss=0, pool=(1, 4), world=1):
        self.name, self.w, self.h, self.budget, self.boss, self.pool, self.world = name, w, h, budget, boss, list(pool), world
        self.c = [[WALL] * w for _ in range(h)]
        self.ents, self.rooms, self.gates, self.start = [], [], [], None
    def carve(self, x0, y0, x1, y1, kind=FLOOR):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1): self.c[y][x] = kind
    def put(self, x, y, kind): self.c[y][x] = kind
    def room(self, x0, y0, x1, y1, mandatory=0, reward=None, at=None):
        """A combat room: its enemies appear when the Warden steps inside. Returns the room number."""
        rx, ry = at or ((x0 + x1) // 2, (y0 + y1) // 2)
        self.rooms.append((x0, y0, x1, y1, mandatory, PICK.index(reward) + 1 if reward else 0, rx, ry))
        return len(self.rooms) - 1
    def enemy(self, kind, x, y, room): self.ents.append((1, ENEMY[kind], x, y, room, 0))
    def gen(self, x, y, room=255, kind=1):                                         # 1 Ossuary, 2 Spirit Gate, 3 Spore Nest
        self.ents.append((2, kind, x, y, room, 0))
        self.c[y][x] = OBST; self.c[y][x - 1] = OBST; self.c[y][x + 1] = OBST      # the nest is solid, 3 tiles wide
    def pickup(self, kind, x, y): self.ents.append((3, PICK.index(kind), x, y, 255, 0))
    def socket(self, x, y): self.ents.append((4, 0, x, y, 255, 0))
    def begin(self, x, y): self.start = (x, y); self.ents.append((5, 0, x, y, 255, 0))
    def gate(self, kind, x0, y0, x1, y1, need=0): self.gates.append(("ENCOUNTER KEY SEAL TIDE SHUT PART".split().index(kind), x0, y0, x1, y1, need))
    def switch(self, x, y, n):                                                     # a tide plate: standing on it drains the TIDE gates with need=n
        self.c[y][x] = PLATE; self.ents.append((6, 0, x, y, 255, n))

    def shift(self, n, x, y, shut=(), part=()):
        """Wall event n (LLD p.7): passing (x, y) closes the shut rectangles and opens the part rectangles."""
        self.ents.append((7, 0, x, y, 255, n))
        for r in shut: self.gates.append((4,) + tuple(r) + (n,))
        for r in part:
            self.gates.append((5,) + tuple(r) + (n,))
            if not any(g[0] == 4 and g[1:5] == tuple(r) for g in self.gates): self.carve(*r, kind=WALL)   # shut by an earlier event: it starts open

    def check(self):
        """Every state the walls can be in must work: before any event the first trigger can be reached; after each
        event the next can be reached from the last; after the final one the floor can be finished from there."""
        shifts = sorted((e for e in self.ents if e[0] == 7), key=lambda e: e[5])
        base, start0, errs, lost, line, have = [row[:] for row in self.c], self.start, [], None, "", 0
        for s in range(len(shifts) + 1):
            self.c = [row[:] for row in base]
            for g in sorted((g for g in self.gates if g[0] in (4, 5) and g[5] <= s), key=lambda g: g[5]):
                for y in range(g[2], g[4] + 1):
                    for x in range(g[1], g[3] + 1): self.c[y][x] = WALL if g[0] == 4 else FLOOR
            self.start = start0 if s == 0 else (shifts[s - 1][2], shifts[s - 1][3])
            e2, line, gone, r_plain, have = self.check_state(have)       # seals won before an event are still in hand after it
            lost = gone if lost is None else lost & gone
            if s < len(shifts):
                if (shifts[s][2], shifts[s][3]) not in r_plain: errs.append("wall event %d cannot be reached in state %d" % (shifts[s][5], s))
                errs += [e for e in e2 if "stands in a wall" in e]
            else: errs += e2
        self.c, self.start = base, start0
        return errs + ["entity %r unreachable" % (e,) for e in sorted(lost)], line

    def check_state(self, have=0):
        errs = []
        solid = lambda x, y: self.c[y][x] in (WALL, SECRET, OBST, SHRINE, SOFT, DEEP)  # a route must never need a soft obstacle broken
        eel = lambda e: e[0] == 1 and e[1] == ENEMY['eel']                             # eels live in the water and are shot from the bank
        for e in self.ents:
            if e[0] != 2 and solid(e[2], e[3]) and not eel(e): errs.append("entity %r stands in a wall" % (e,))
        gate_at = {}
        for i, g in enumerate(self.gates):
            for y in range(g[2], g[4] + 1):
                for x in range(g[1], g[3] + 1): gate_at[(x, y)] = i
        def reach(keys_allowed, seals):
            seen, q = {self.start}, collections.deque([self.start])
            while q:
                x, y = q.popleft()
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    n = (x + dx, y + dy)
                    if n in seen or not (0 <= n[0] < self.w and 0 <= n[1] < self.h): continue
                    g = gate_at.get(n)
                    tide = g is not None and self.gates[g][0] == 3        # a drained pool: optional, like a locked door
                    if solid(*n) and not (tide and keys_allowed): continue
                    if g is not None:
                        k = self.gates[g]
                        if k[0] in (1, 3) and not keys_allowed: continue
                        if k[0] == 2 and seals < k[5]: continue
                    seen.add(n); q.append(n)
            return seen
        # seals come from mandatory rooms and pedestals reachable without the seal gate
        r0 = reach(False, 0)
        seals = sum(1 for r in self.rooms if r[4] and (r[6], r[7]) in r0)       # where the room's seal drops
        seals += sum(1 for e in self.ents if e[0] == 3 and e[1] == PICK.index("SEAL") and (e[2], e[3]) in r0)
        seals = max(seals, have)
        keys = sum(1 for e in self.ents if e[0] == 3 and e[1] == PICK.index("KEY") and (e[2], e[3]) in r0)
        r1 = reach(keys > 0 or any(g[0] == 3 for g in self.gates), seals)
        exits = [(x, y) for y in range(self.h) for x in range(self.w) if self.c[y][x] == EXIT]
        if not self.boss and not any(e in reach(False, seals) for e in exits): errs.append("exit not reachable with %d seals and no key" % seals)
        need = max([g[5] for g in self.gates if g[0] == 2] or [0])
        if seals < need: errs.append("seal gate needs %d, floor gives %d" % (need, seals))
        gone = {e for e in self.ents if e[0] in (1, 3, 4, 6, 7) and not eel(e) and (e[2], e[3]) not in r1 and not self.secret_side(e, r1)}
        n_en = sum(1 for e in self.ents if e[0] == 1); n_gen = sum(1 for e in self.ents if e[0] == 2)
        return errs, "%s: %d authored enemies, %d generators, budget %d, seals %d, keys %d" % (self.name, n_en, n_gen, self.budget, seals, keys), gone, reach(False, seals), seals
    def secret_side(self, e, r1):
        # things behind a cracked wall are allowed to be unreachable until it is shot open
        seen, q = {(e[2], e[3])}, collections.deque([(e[2], e[3])])
        while q:
            x, y = q.popleft()
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                n = (x + dx, y + dy)
                if n in seen: continue
                if self.c[n[1]][n[0]] in (SECRET, SOFT): return True
                if self.c[n[1]][n[0]] in (WALL, OBST, SHRINE): continue
                seen.add(n); q.append(n)
        return False
    def show(self):
        ov = {}
        for e in self.ents: ov[(e[2], e[3])] = {1: "e", 2: "G", 3: "p", 4: ":", 5: "@", 6: "_", 7: "!"}[e[0]]
        for g in self.gates:
            for y in range(g[2], g[4] + 1):
                for x in range(g[1], g[3] + 1): ov[(x, y)] = "EKSTcp"[g[0]]
        return "\n".join("".join(ov.get((x, y), CH[self.c[y][x]]) for x in range(self.w)) for y in range(self.h))

def main():
    floors = []
    for path in sorted(glob.glob(os.path.join(ROOT, "levels", "w*.py"))):
        ns = {"Floor": Floor, "floors": floors}
        ns.update({k: v for k, v in globals().items() if k.isupper()})
        exec(compile(open(path).read(), path, "exec"), ns)
    out = ['// made by tools/levels.py from levels/*.py', '#include "game.h"']
    bad = 0
    for i, f in enumerate(floors):
        errs, line = f.check(); print(line)
        for e in errs: print("  ERROR", e); bad += 1
        if "--show" in sys.argv: print(f.show())
        out.append("static const u8 cells%d[] = {%s};" % (i, ",".join(str(v) for row in f.c for v in row)))
        out.append("static const Ent ents%d[] = {%s};" % (i, ",".join("{%d,%d,%d,%d,%d,%d}" % e for e in f.ents)))
        out.append("static const Room rooms%d[] = {%s};" % (i, ",".join("{%d,%d,%d,%d,%d,%d,%d,%d}" % r for r in f.rooms) or "{0}"))
        out.append("static const Gate gates%d[] = {%s};" % (i, ",".join("{%d,%d,%d,%d,%d,%d}" % g for g in f.gates) or "{0}"))
        pool = (f.pool + [0, 0, 0, 0])[:4]
        out.append('static const FloorDef floor%d = {"%s", %d, %d, cells%d, 0, ents%d, %d, rooms%d, %d, gates%d, %d, %d, %d, {%s}, %d};' % (
            i, f.name, f.w, f.h, i, i, len(f.ents), i, len(f.rooms), i, len(f.gates), f.budget, f.boss, ",".join(map(str, pool)), f.world))
    out.append("const FloorDef *const floors[] = {%s};" % ",".join("&floor%d" % i for i in range(len(floors))))
    out.append("const int floor_count = %d;" % len(floors))
    os.makedirs(os.path.join(ROOT, "build"), exist_ok=True)
    open(os.path.join(ROOT, "build", "floors.c"), "w").write("\n".join(out) + "\n")
    sys.exit(1 if bad else 0)
main()
