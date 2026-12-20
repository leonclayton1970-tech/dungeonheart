# World 5, The Infernal Forge (LLD p.11): floor A is the broken smithy, conveyor belts and furnace vents; floor B
# is the molten foundry, golem guards and witch circles; then the Furnace Tyrant.
# Budgets p.12: authored enemies 20 / 28, generators 2 / 3, director 22 / 26. Runes: Ice, Ember.
# BELT_E and BELT_S carry whatever stands on them at 20 px/s; DEEP is lava here (solid to feet, shots pass);
# SPIKE cells are furnace vents (0.9 s warning, 15 damage).

# ---------------------------------------------------------------- floor A: the broken smithy
a = Floor("FORGE 5-1", budget=22, pool=(13, 3), world=5)
a.carve(20, 33, 27, 37); a.carve(21, 34, 26, 36, SAFE); a.begin(23, 35)
a.carve(22, 29, 25, 32)
a.carve(12, 18, 35, 28)                                                         # the smithy: two belts and the first Imps
r = a.room(12, 18, 35, 28)
a.carve(14, 21, 33, 21, BELT_E); a.carve(14, 25, 33, 25, BELT_E)
a.enemy("imp", 14, 19, r); a.enemy("imp", 33, 19, r); a.enemy("imp", 28, 23, r)        # three to learn the dodge on
a.enemy("revenant", 14, 27, r)
for x, y in ((17, 23), (24, 23), (30, 23), (18, 19), (29, 27)): a.put(x, y, OBST)
for x, y in ((21, 19), (26, 27), (16, 23)): a.put(x, y, SPIKE)
a.pickup("BREAD", 13, 23)
a.carve(10, 22, 11, 24)                                                         # the west forge
a.carve(2, 14, 9, 28)
r = a.room(2, 14, 9, 28, mandatory=1, reward="RUNE_ICE", at=(5, 22))
a.gen(5, 16, r, kind=5)
a.enemy("imp", 3, 19, r); a.enemy("imp", 8, 19, r); a.enemy("imp", 3, 27, r); a.enemy("golem", 6, 25, r)
a.gate("ENCOUNTER", 11, 22, 11, 24, need=r)
for x, y in ((4, 21), (7, 23), (4, 25)): a.put(x, y, SPIKE)
a.pickup("KEY", 8, 27)
a.carve(36, 22, 37, 24)                                                         # the east forge: the first Witch
a.carve(38, 14, 45, 28)
r = a.room(38, 14, 45, 28, mandatory=1, reward="RUNE_EMBER", at=(41, 22))
a.gen(42, 16, r, kind=5)
a.enemy("imp", 39, 19, r); a.enemy("imp", 44, 27, r); a.enemy("golem", 41, 25, r); a.enemy("witch", 44, 19, r)
a.gate("ENCOUNTER", 36, 22, 36, 24, need=r)
a.carve(40, 23, 43, 23, BELT_S)
a.carve(13, 34, 19, 36); a.gate("KEY", 16, 34, 16, 36)                          # locked store west of the door
a.carve(2, 31, 12, 37, TREASURE)
a.pickup("HEART", 4, 34); a.pickup("TREASURE", 3, 32); a.pickup("TREASURE", 10, 36); a.pickup("SHARD", 7, 33); a.pickup("GOLD", 9, 32)
a.carve(22, 12, 25, 17); a.carve(23, 13, 24, 16, BELT_S)                        # the belt runs against you; walk beside it
a.gate("SEAL", 22, 12, 25, 12, need=2)
a.carve(14, 4, 33, 11)                                                          # the casting floor: lava pits
r = a.room(14, 4, 33, 11)
a.carve(18, 7, 20, 8, DEEP); a.carve(27, 7, 29, 8, DEEP)
a.enemy("witch", 16, 5, r); a.enemy("golem", 31, 5, r); a.enemy("imp", 22, 5, r); a.enemy("imp", 25, 5, r); a.enemy("imp", 15, 10, r); a.enemy("imp", 32, 4, r); a.enemy("imp", 14, 7, r)
a.enemy("revenant", 32, 10, r)
a.put(23, 6, EXIT); a.pickup("FEAST", 24, 8)
for x, y in ((23, 31), (12, 23), (36, 23), (23, 17), (20, 26), (27, 20), (24, 11)): a.socket(x, y)
floors.append(a)

# ---------------------------------------------------------------- floor B: the molten foundry
b = Floor("FORGE 5-2", budget=26, pool=(13, 14, 15), world=5)
b.carve(2, 33, 9, 37); b.carve(3, 34, 8, 36, SAFE); b.begin(5, 35)
b.carve(10, 34, 13, 36); b.pickup("BREAD", 8, 34)
b.carve(14, 26, 29, 38)                                                         # the first foundry: a lava river, two bridges, golem guards
r = b.room(14, 26, 29, 38)
b.carve(14, 31, 29, 32, DEEP); b.carve(17, 31, 18, 32); b.carve(25, 31, 26, 32)
b.enemy("golem", 17, 29, r); b.enemy("golem", 26, 29, r)
b.enemy("imp", 15, 27, r); b.enemy("imp", 28, 27, r); b.enemy("imp", 28, 37, r)
b.pickup("BREAD", 28, 34); b.put(21, 35, OBST); b.put(24, 36, OBST)
b.carve(30, 27, 33, 29)
b.carve(34, 22, 45, 34)                                                         # the belt room
r = b.room(34, 22, 45, 34, mandatory=1, reward="RUNE_EMBER", at=(39, 31))
b.gen(40, 24, r, kind=5)
b.carve(36, 28, 43, 28, BELT_E)
b.enemy("witch", 36, 23, r); b.enemy("witch", 44, 33, r); b.enemy("golem", 43, 26, r)
b.enemy("imp", 35, 33, r); b.enemy("imp", 44, 23, r); b.enemy("imp", 38, 26, r)
b.gate("ENCOUNTER", 33, 27, 33, 29, need=r)
for x, y in ((37, 30), (42, 30), (40, 32)): b.put(x, y, SPIKE)
b.carve(20, 21, 23, 25)
b.carve(10, 8, 33, 20)                                                          # the great foundry: a lava pool in the middle
r = b.room(10, 8, 33, 20, mandatory=1, reward="RUNE_ICE", at=(21, 18))
b.gen(14, 10, r, kind=5); b.gen(29, 10, r, kind=5)
b.carve(18, 13, 25, 15, DEEP)
b.enemy("golem", 12, 12, r); b.enemy("golem", 31, 12, r)                      # the guards stand well back from the door
b.enemy("witch", 11, 9, r); b.enemy("witch", 32, 9, r)
b.enemy("imp", 16, 11, r); b.enemy("imp", 27, 11, r); b.enemy("imp", 21, 10, r)
b.gate("ENCOUNTER", 20, 23, 23, 23, need=r)
for x, y in ((15, 13), (28, 13), (15, 16), (28, 16)): b.put(x, y, SPIKE)
b.carve(8, 12, 9, 14)                                                           # the slag room
b.carve(2, 9, 7, 19)
r = b.room(2, 9, 7, 19)
b.enemy("imp", 3, 10, r); b.enemy("imp", 6, 18, r); b.enemy("imp", 6, 11, r); b.enemy("witch", 3, 18, r); b.enemy("witch", 6, 16, r); b.enemy("golem", 5, 14, r)
b.pickup("KEY", 3, 14); b.pickup("SHARD", 6, 10); b.pickup("BREAD", 6, 14)
b.carve(34, 12, 35, 14); b.gate("KEY", 34, 12, 34, 14)                          # locked armoury east of the foundry
b.carve(36, 8, 45, 18, TREASURE)
r = b.room(36, 8, 45, 18)                                                       # and it is guarded
b.enemy("golem", 41, 13, r); b.enemy("revenant", 44, 10, r); b.enemy("revenant", 44, 16, r); b.enemy("imp", 38, 9, r)
b.pickup("FEAST", 44, 9); b.pickup("TREASURE", 38, 10); b.pickup("TREASURE", 43, 16); b.pickup("RUNE_ICE", 40, 13); b.pickup("GOLD", 37, 17)
b.carve(20, 6, 23, 7); b.gate("SEAL", 20, 7, 23, 7, need=2)                     # seal gate to the stair
b.carve(16, 2, 27, 5); b.put(21, 3, EXIT); b.pickup("FEAST", 21, 5)                 # on the way to the stair, so nobody meets the Tyrant hungry
for x, y in ((12, 35), (21, 27), (31, 28), (21, 22), (21, 17), (9, 13), (22, 11)): b.socket(x, y)
floors.append(b)

# ---------------------------------------------------------------- the Tyrant's hall, 20 x 13: he stands against the north wall
q = Floor("THE TYRANT", w=20, h=13, budget=0, boss=5, world=5)
q.carve(1, 3, 18, 11); q.begin(4, 10)
q.carve(8, 3, 11, 4, OBST)
floors.append(q)
