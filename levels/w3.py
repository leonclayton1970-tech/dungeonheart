# World 3, The Fungal Kingdom (LLD p.11): floor A is a giant mushroom grove with spore nests and a choice of two
# ways on; floor B is the mycelial cathedral, root eruptions, and a treasure on an island of dry ground; then the
# Mycelial Queen. Budgets p.12: authored enemies 18 / 24, generators 2 / 3, director 18 / 24. Runes: Venom, Ember.
# SPIKE cells are spore puddles here (0.75 s tell, 8 damage); SOFT cells are puffballs that break after 3 damage.

# ---------------------------------------------------------------- floor A: the grove, two ways on
a = Floor("GROVE 3-1", budget=18, pool=(4, 7), world=3)
a.carve(20, 33, 27, 37); a.carve(21, 34, 26, 37, SAFE); a.begin(23, 36)
a.carve(22, 29, 25, 32)
a.carve(16, 22, 31, 28)                                                         # the hub: first Sporelings
r = a.room(16, 22, 31, 28)
a.enemy("rat", 18, 23, r); a.enemy("rat", 29, 27, r); a.enemy("rat", 30, 23, r)
a.enemy("sporeling", 20, 23, r); a.enemy("sporeling", 27, 23, r)
for x, y in ((19, 25), (28, 25), (23, 23)): a.put(x, y, OBST)
a.carve(28, 29, 30, 29, SOFT); a.carve(28, 30, 30, 31, TREASURE)                # puffballs hide an alcove
a.pickup("TREASURE", 29, 31); a.pickup("GOLD", 28, 30); a.pickup("GOLD", 30, 30)
a.carve(10, 24, 15, 26)                                                         # the west way
a.carve(2, 16, 9, 30)
r = a.room(2, 16, 9, 30, mandatory=1, reward="RUNE_VENOM", at=(5, 24))
a.gen(5, 18, r, kind=3)
a.enemy("sporeling", 3, 21, r); a.enemy("sporeling", 8, 21, r); a.enemy("sporeling", 6, 28, r)
a.enemy("spitter", 3, 28, r); a.enemy("rat", 8, 26, r); a.enemy("rat", 3, 24, r)
a.gate("ENCOUNTER", 10, 24, 10, 26, need=r)
a.put(7, 23, OBST); a.put(4, 26, OBST)
a.carve(32, 24, 37, 26)                                                         # the east way: the first Root Stalker
a.carve(38, 16, 45, 30)
r = a.room(38, 16, 45, 30, mandatory=1, reward="RUNE_EMBER", at=(42, 24))
a.gen(42, 18, r, kind=3)
a.enemy("spitter", 39, 20, r); a.enemy("spitter", 44, 28, r); a.enemy("sporeling", 40, 28, r); a.enemy("sporeling", 44, 22, r)
a.enemy("stalker", 42, 25, r)
a.gate("ENCOUNTER", 37, 24, 37, 26, need=r)
a.put(40, 23, OBST); a.put(43, 27, OBST)
a.carve(22, 17, 25, 21)                                                         # north, across the puddles
for x, y in ((22, 18), (24, 19), (23, 20), (25, 18)): a.put(x, y, SPIKE)
a.carve(14, 9, 33, 16)                                                          # the high grove
r = a.room(14, 9, 33, 16)
a.enemy("stalker", 18, 11, r); a.enemy("spitter", 30, 10, r)
for x, y in ((20, 13), (27, 12), (16, 15), (31, 14)): a.put(x, y, OBST)
a.carve(8, 11, 13, 13)
a.carve(2, 8, 7, 14)                                                            # west nook: key and pulse shard
a.pickup("KEY", 3, 9); a.pickup("SHARD", 3, 13); a.pickup("BREAD", 6, 11)
for x, y in ((5, 10), (5, 12), (4, 11)): a.put(x, y, SPIKE)
a.carve(34, 11, 35, 13); a.gate("KEY", 34, 11, 34, 13)                          # locked hollow
a.carve(36, 8, 45, 14, TREASURE)
a.pickup("FEAST", 44, 9); a.pickup("TREASURE", 38, 9); a.pickup("TREASURE", 38, 13); a.pickup("GOLD", 42, 11)
a.carve(22, 6, 25, 8); a.gate("SEAL", 22, 7, 25, 7, need=1)                     # either way's seal opens it
a.carve(18, 2, 29, 5); a.put(23, 3, EXIT); a.pickup("FEAST", 19, 3)
for x, y in ((23, 30), (12, 25), (34, 25), (23, 19), (10, 12), (23, 8), (24, 26)): a.socket(x, y)
floors.append(a)

# ---------------------------------------------------------------- floor B: the mycelial cathedral
b = Floor("GROVE 3-2", budget=24, pool=(4, 7, 8), world=3)
b.carve(2, 17, 7, 22); b.carve(3, 18, 6, 21, SAFE); b.begin(4, 19)
b.carve(8, 18, 11, 20)
b.carve(12, 14, 19, 24)                                                         # the narthex
r = b.room(12, 14, 19, 24)
b.enemy("rat", 14, 15, r); b.enemy("rat", 18, 23, r); b.enemy("rat", 18, 15, r)
b.enemy("sporeling", 16, 16, r); b.enemy("sporeling", 17, 21, r); b.enemy("sporeling", 14, 23, r)
b.put(15, 18, OBST); b.put(15, 20, OBST); b.pickup("BREAD", 13, 22)
b.carve(20, 18, 22, 20)
b.carve(23, 8, 38, 30)                                                          # the nave, encounter A
r = b.room(23, 8, 38, 30, mandatory=1, reward="RUNE_EMBER", at=(30, 20))
b.gen(30, 10, r, kind=3)
b.enemy("stalker", 26, 26, r); b.enemy("stalker", 36, 14, r); b.enemy("spitter", 37, 28, r); b.enemy("spitter", 24, 12, r)
b.enemy("sporeling", 30, 13, r); b.enemy("sporeling", 34, 24, r); b.enemy("sporeling", 27, 18, r)
b.gate("ENCOUNTER", 22, 18, 22, 20, need=r); b.gate("ENCOUNTER", 29, 31, 31, 31, need=r); b.gate("ENCOUNTER", 39, 17, 39, 19, need=r)
for x in (26, 35):
    for y in (15, 20, 25): b.put(x, y, OBST)                                    # the pillars
b.carve(29, 31, 31, 32)
b.carve(20, 33, 40, 37)                                                         # the undercroft, encounter B
r = b.room(20, 33, 40, 37, mandatory=1, at=(30, 35))
b.gen(37, 34, r, kind=3)
b.enemy("stalker", 22, 36, r); b.enemy("stalker", 39, 36, r); b.enemy("spitter", 21, 34, r)
b.enemy("rat", 25, 34, r); b.enemy("rat", 33, 36, r); b.enemy("rat", 27, 36, r)
b.gate("ENCOUNTER", 29, 32, 31, 32, need=r)
b.put(24, 35, OBST); b.put(34, 35, OBST)
b.carve(14, 25, 16, 26)
b.carve(2, 27, 17, 37)                                                          # the bog: treasure on an island of dry ground
r = b.room(2, 27, 17, 37)
b.gen(14, 36, r, kind=3)
b.enemy("spitter", 3, 28, r); b.enemy("spitter", 16, 33, r)
b.enemy("sporeling", 4, 35, r); b.enemy("sporeling", 14, 29, r); b.enemy("sporeling", 10, 36, r)
for x in range(6, 13):
    for y in range(30, 35):
        if x in (6, 12) or y in (30, 34): b.put(x, y, SPIKE)
b.carve(7, 31, 11, 33, TREASURE)
b.pickup("HEART", 9, 32); b.pickup("TREASURE", 8, 31); b.pickup("TREASURE", 10, 33); b.pickup("KEY", 3, 36)
b.carve(14, 11, 16, 13); b.gate("KEY", 14, 13, 16, 13)                          # locked crypt north of the narthex
b.carve(10, 5, 20, 10, TREASURE)
b.pickup("RUNE_VENOM", 15, 7); b.pickup("FEAST", 11, 6); b.pickup("GOLD", 19, 6); b.pickup("GOLD", 18, 9)
b.carve(39, 17, 40, 19)                                                         # side chapel
b.carve(41, 14, 45, 22)
b.pickup("SHARD", 44, 15); b.pickup("BREAD", 44, 21)
b.put(42, 17, SOFT); b.put(42, 18, SOFT); b.put(42, 19, SOFT)
b.carve(29, 5, 31, 7); b.gate("SEAL", 29, 6, 31, 6, need=2)                     # seal gate to the stair
b.carve(24, 2, 36, 4); b.put(30, 3, EXIT); b.pickup("FEAST", 25, 3)
for x, y in ((9, 19), (21, 19), (15, 26), (30, 32), (40, 18), (30, 6), (16, 19)): b.socket(x, y)
floors.append(b)

# ---------------------------------------------------------------- the Queen's hall, 20 x 13: she is rooted in the middle
q = Floor("THE QUEEN", w=20, h=13, budget=0, boss=3, world=3)
q.carve(1, 3, 18, 11); q.begin(4, 10)
for x, y in ((9, 7), (10, 7), (9, 8), (10, 8)): q.put(x, y, OBST)
floors.append(q)
