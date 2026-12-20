# World 4, The Drowned Temple (LLD p.11): floor A is the flooded cloisters, raised walkways round pools with eel
# channels; floor B is the tide chambers, where plates drain optional pools; then the Drowned Leviathan.
# Budgets p.12: authored enemies 18 / 26, generators 2 / 3, director 20 / 24. Runes: Storm, Void.
# WATER is shallow (the Warden wades at 75 %, knights go faster); DEEP stops feet but not shots, and eels swim it.
# Nothing on the way to a seal crosses water that has to be drained (p.11).

def pool(f, x0, y0, x1, y1, lane=None):
    """Shallow water with a deep eel lane through it: lane = (x0, y0, x1, y1)."""
    f.carve(x0, y0, x1, y1, WATER)
    if lane: f.carve(*lane, DEEP)

# ---------------------------------------------------------------- floor A: the flooded cloisters
a = Floor("TEMPLE 4-1", budget=20, pool=(10, 11), world=4)
a.carve(2, 32, 9, 37); a.carve(3, 33, 8, 36, SAFE); a.begin(5, 35)
a.carve(10, 34, 13, 36)
a.carve(14, 28, 27, 38)                                                         # the first cloister: a walkway round a pool
r = a.room(14, 28, 27, 38)
pool(a, 16, 30, 25, 36, (16, 33, 25, 33))
a.enemy("knight", 16, 29, r); a.enemy("knight", 26, 29, r); a.enemy("knight", 26, 37, r)
a.enemy("eel", 18, 33, r); a.enemy("eel", 23, 33, r)
a.pickup("KEY", 20, 31); a.pickup("GOLD", 21, 35)
a.carve(28, 30, 30, 31); a.gate("KEY", 29, 30, 29, 31)                          # locked vault off the cloister
a.carve(31, 28, 38, 36, TREASURE)
a.pickup("FEAST", 37, 29); a.pickup("TREASURE", 33, 30); a.pickup("TREASURE", 36, 34); a.pickup("GOLD", 34, 33); a.pickup("SHARD", 32, 35)
a.carve(20, 24, 22, 27)
a.carve(16, 16, 27, 23)                                                         # the hub: the first Sirens
r = a.room(16, 16, 27, 23)
a.enemy("siren", 18, 17, r); a.enemy("siren", 25, 17, r); a.enemy("knight", 17, 22, r); a.enemy("knight", 26, 22, r)
for x, y in ((19, 19), (24, 19), (19, 21), (24, 21)): a.put(x, y, OBST)
a.pickup("BREAD", 21, 17)
a.carve(10, 18, 15, 20)                                                         # the west way
a.carve(2, 12, 9, 26)
r = a.room(2, 12, 9, 26, mandatory=1, reward="RUNE_STORM", at=(5, 17))
a.gen(5, 14, r, kind=4)
pool(a, 2, 21, 9, 23, (3, 22, 8, 22))
a.enemy("knight", 3, 16, r); a.enemy("knight", 8, 25, r); a.enemy("siren", 3, 25, r)
a.enemy("eel", 4, 22, r); a.enemy("eel", 7, 22, r)
a.gate("ENCOUNTER", 10, 18, 10, 20, need=r)
a.carve(28, 18, 33, 20)                                                         # the east way
a.carve(34, 12, 45, 26)
r = a.room(34, 12, 45, 26, mandatory=1, reward="RUNE_VOID", at=(39, 17))
a.gen(40, 14, r, kind=4)
pool(a, 34, 21, 45, 23, (35, 22, 44, 22))
a.enemy("siren", 36, 13, r); a.enemy("siren", 44, 25, r); a.enemy("knight", 44, 16, r); a.enemy("eel", 40, 22, r)
a.gate("ENCOUNTER", 33, 18, 33, 20, need=r)
a.put(37, 18, OBST); a.put(42, 18, OBST)
a.carve(20, 10, 23, 15); a.gate("SEAL", 20, 12, 23, 12, need=1)                 # either way's seal opens it
a.carve(16, 3, 27, 9); a.put(21, 5, EXIT); a.pickup("FEAST", 17, 4)
for x, y in ((12, 35), (21, 25), (12, 19), (30, 19), (21, 14), (15, 29), (21, 20)): a.socket(x, y)
floors.append(a)

# ---------------------------------------------------------------- floor B: the tide chambers
b = Floor("TEMPLE 4-2", budget=24, pool=(10, 11, 5), world=4)
b.carve(20, 33, 27, 37); b.carve(21, 34, 26, 36, SAFE); b.begin(23, 35)
b.carve(22, 29, 25, 32)
b.carve(16, 22, 31, 28)                                                         # the antechamber, with the first tide plate
r = b.room(16, 22, 31, 28)
b.enemy("knight", 17, 23, r); b.enemy("knight", 30, 23, r); b.enemy("knight", 30, 27, r)
b.enemy("siren", 20, 23, r); b.enemy("siren", 27, 23, r)
b.put(21, 25, OBST); b.put(26, 25, OBST)
b.switch(18, 27, 1)
b.carve(10, 24, 15, 26); b.carve(10, 24, 13, 26, DEEP); b.gate("TIDE", 10, 24, 13, 26, need=1)   # the pool the plate drains
b.carve(2, 22, 9, 28, TREASURE)
b.pickup("HEART", 5, 25); b.pickup("TREASURE", 3, 23); b.pickup("TREASURE", 8, 27); b.pickup("KEY", 3, 27)
b.carve(16, 29, 17, 29)
b.carve(8, 30, 18, 37)                                                          # the pond room
r = b.room(8, 30, 18, 37)
pool(b, 10, 32, 15, 35, (11, 33, 14, 34))
b.enemy("knight", 9, 31, r); b.enemy("knight", 17, 36, r); b.enemy("siren", 9, 36, r)
b.enemy("eel", 11, 33, r); b.enemy("eel", 14, 34, r)
b.pickup("BREAD", 17, 31); b.pickup("SHARD", 9, 33)
b.carve(32, 24, 35, 26)
b.carve(36, 16, 45, 30)                                                         # tide chamber A
r = b.room(36, 16, 45, 30, mandatory=1, reward="RUNE_VOID", at=(40, 20))
b.gen(41, 18, r, kind=4)
pool(b, 37, 23, 44, 27, (38, 25, 43, 25))
b.enemy("knight", 37, 17, r); b.enemy("knight", 44, 29, r); b.enemy("siren", 44, 17, r); b.enemy("siren", 37, 29, r)
b.enemy("eel", 39, 25, r); b.enemy("eel", 42, 25, r); b.enemy("wraith", 40, 21, r)
b.gate("ENCOUNTER", 35, 24, 35, 26, need=r)
b.carve(22, 17, 25, 21)
b.carve(12, 6, 35, 16)                                                          # the great tide hall: a channel with two fords
r = b.room(12, 6, 35, 16, mandatory=1, reward="RUNE_STORM", at=(24, 14))
b.gen(16, 8, r, kind=4); b.gen(31, 8, r, kind=4)
b.carve(12, 11, 35, 12, DEEP); b.carve(18, 11, 19, 12, WATER); b.carve(28, 11, 29, 12, WATER)
b.enemy("knight", 14, 14, r); b.enemy("knight", 33, 14, r); b.enemy("knight", 23, 8, r)
b.enemy("siren", 20, 7, r); b.enemy("siren", 27, 7, r)
b.enemy("eel", 14, 11, r); b.enemy("eel", 33, 12, r)
b.enemy("wraith", 13, 7, r); b.enemy("wraith", 34, 7, r)
b.gate("ENCOUNTER", 22, 19, 25, 19, need=r)
for x, y in ((16, 14), (31, 14), (23, 9), (24, 9)): b.put(x, y, OBST)
b.switch(13, 15, 2)                                                             # the second plate, and the pool it drains
b.carve(8, 13, 11, 15, DEEP); b.gate("TIDE", 8, 13, 11, 15, need=2)
b.carve(2, 10, 7, 17, TREASURE)
b.pickup("FEAST", 3, 11); b.pickup("SHARD", 6, 16); b.pickup("GOLD", 4, 14); b.pickup("TREASURE", 3, 16)
b.carve(36, 8, 37, 10); b.gate("KEY", 36, 8, 36, 10)                            # locked reliquary east of the hall
b.carve(38, 4, 45, 13, TREASURE)
b.pickup("FEAST", 44, 5); b.pickup("TREASURE", 40, 6); b.pickup("TREASURE", 43, 11); b.pickup("RUNE_VOID", 41, 9)
b.carve(22, 5, 25, 5); b.gate("SEAL", 22, 5, 25, 5, need=2)                     # seal gate to the stair
b.carve(18, 2, 29, 4); b.put(23, 3, EXIT); b.pickup("FEAST", 19, 3)
for x, y in ((23, 30), (17, 25), (33, 25), (23, 20), (23, 15), (24, 7), (29, 25)): b.socket(x, y)
floors.append(b)

# ---------------------------------------------------------------- the Leviathan's hall, 20 x 13: a channel, two fords, two bays
q = Floor("LEVIATHAN", w=20, h=13, budget=0, boss=4, world=4)
q.carve(1, 3, 18, 11); q.begin(4, 10)
q.carve(1, 6, 18, 8, DEEP); q.carve(5, 6, 6, 8, WATER); q.carve(13, 6, 14, 8, WATER)
q.carve(9, 4, 10, 5, DEEP); q.carve(9, 9, 10, 10, DEEP)
floors.append(q)
