# World 6, The Living Labyrinth (LLD p.11): floor A, masonry turning to rib and vein, with the first wall event
# at an authored demonstration; floor B, a moving organ maze with two alternative paths; then the Maw of Vhal-Kor.
# Budgets p.12: authored enemies 22 / 30, generators 3 / 3, director 24 / 28. Runes: Light, Venom.
# SPIKE cells are acid pits here (1.25 s warning). Wall events: p.7, at most two a floor, 20 s apart.

# ---------------------------------------------------------------- floor A
a = Floor("LABYRINTH 6-1", budget=24, pool=(16, 20, 18), world=6)
a.carve(20, 33, 27, 37); a.carve(21, 34, 26, 36, SAFE); a.begin(23, 35)
a.carve(22, 29, 25, 32)
a.carve(12, 20, 35, 28)                                                         # the rib hall: crawlers in a pack, the first wall mouth
r = a.room(12, 20, 35, 28)
for x, y in ((14, 21), (16, 22), (15, 24), (32, 21), (33, 23), (31, 24)): a.enemy("crawler", x, y, r)
a.enemy("sentinel", 19, 21, r); a.enemy("hound", 28, 22, r)
for x, y in ((18, 25), (29, 25), (23, 24)): a.put(x, y, OBST)
for x, y in ((20, 27), (27, 27)): a.put(x, y, SPIKE)
a.pickup("BREAD", 13, 27)
a.carve(10, 23, 11, 25)                                                         # west chamber
a.carve(2, 14, 9, 28)
r = a.room(2, 14, 9, 28, mandatory=1, reward="RUNE_LIGHT", at=(5, 22))
a.gen(5, 16, r, kind=6)
a.enemy("crawler", 3, 19, r); a.enemy("crawler", 8, 19, r); a.enemy("crawler", 3, 27, r); a.enemy("weeper", 6, 25, r)
a.gate("ENCOUNTER", 11, 23, 11, 25, need=r)
a.pickup("KEY", 8, 27)
a.carve(36, 23, 37, 25)                                                         # east chamber
a.carve(38, 14, 45, 28)
r = a.room(38, 14, 45, 28, mandatory=1, reward="RUNE_VENOM", at=(41, 22))
a.gen(42, 16, r, kind=6)
a.enemy("hound", 39, 19, r); a.enemy("hound", 44, 27, r); a.enemy("weeper", 41, 25, r); a.enemy("sentinel", 44, 20, r)
a.gate("ENCOUNTER", 36, 23, 36, 25, need=r)
for x, y in ((40, 18), (43, 24)): a.put(x, y, SPIKE)
a.carve(28, 34, 29, 36); a.gate("KEY", 28, 34, 28, 36)                          # locked store east of the door
a.carve(30, 31, 39, 37, TREASURE)
a.pickup("HEART", 37, 34); a.pickup("TREASURE", 32, 32); a.pickup("TREASURE", 38, 36); a.pickup("SHARD", 34, 35); a.pickup("GOLD", 31, 36)
a.carve(22, 9, 25, 19); a.gate("SEAL", 22, 16, 25, 16, need=2)                  # north, through the seal gate
a.carve(14, 2, 33, 6)                                                           # the last hall
a.carve(22, 7, 25, 8)                                                           # the straight way into it, and
a.carve(14, 7, 15, 12)                                                          # a side passage that ends in a wall
a.carve(16, 11, 21, 12)
# the demonstration: as the Warden comes up the passage, the straight way closes and the side wall opens
a.shift(1, 23, 13, shut=[(22, 7, 25, 8)], part=[(16, 11, 21, 12)])
r = a.room(14, 2, 33, 6)
a.gen(18, 3, r, kind=6)
for x, y in ((15, 5), (21, 3), (26, 5), (32, 5)): a.enemy("crawler", x, y, r)
a.enemy("weeper", 24, 3, r); a.enemy("hound", 29, 4, r)
a.put(31, 3, EXIT); a.pickup("FEAST", 28, 5)
for x, y in ((23, 31), (12, 24), (35, 24), (23, 20), (20, 26), (27, 22), (23, 10)): a.socket(x, y)
floors.append(a)

# ---------------------------------------------------------------- floor B: two ways up, and they change
b = Floor("LABYRINTH 6-2", budget=28, pool=(16, 20, 18), world=6)
b.carve(2, 33, 9, 37); b.carve(3, 34, 8, 36, SAFE); b.begin(5, 35)
b.carve(10, 34, 13, 36); b.pickup("BREAD", 8, 34)
b.carve(14, 25, 33, 38)                                                         # the lower maze
r = b.room(14, 25, 33, 38, mandatory=1, reward="FEAST", at=(23, 32))             # it shuts its ways up until it is cleared, so nobody runs the pack into the heart
for x, y in ((18, 29), (20, 26), (27, 27), (31, 26)): b.enemy("crawler", x, y, r)
b.enemy("hound", 32, 36, r)
b.enemy("sentinel", 23, 26, r); b.enemy("sentinel", 30, 37, r)
b.gate("ENCOUNTER", 16, 24, 19, 24, need=r); b.gate("ENCOUNTER", 28, 24, 31, 24, need=r); b.gate("ENCOUNTER", 13, 34, 13, 36, need=r)
for x, y in ((19, 31), (20, 31), (21, 31), (26, 31), (27, 31), (28, 31), (23, 34), (24, 34)): b.put(x, y, OBST)
for x, y in ((22, 28), (25, 36), (16, 35)): b.put(x, y, SPIKE)
b.pickup("BREAD", 32, 31)
b.carve(12, 27, 13, 28)                                                         # a side pocket west of the maze
b.carve(2, 23, 11, 30)
r = b.room(2, 23, 11, 30)
b.enemy("crawler", 3, 24, r); b.enemy("crawler", 4, 29, r); b.enemy("hound", 8, 26, r)
b.pickup("SHARD", 3, 27); b.pickup("GOLD", 10, 24)
b.carve(16, 18, 19, 24)                                                         # the left way up
b.carve(28, 18, 31, 24)                                                         # the right way up
b.carve(12, 9, 35, 17)                                                          # the heart of the maze
r = b.room(12, 9, 35, 17, mandatory=1, reward="RUNE_VENOM", at=(23, 15))
b.gen(16, 11, r, kind=6); b.gen(31, 11, r, kind=6)
b.enemy("weeper", 14, 15, r); b.enemy("weeper", 33, 15, r)
for x, y in ((19, 10), (28, 10)): b.enemy("crawler", x, y, r)
b.enemy("hound", 13, 10, r); b.enemy("hound", 34, 10, r)
b.gate("ENCOUNTER", 16, 18, 19, 18, need=r); b.gate("ENCOUNTER", 28, 18, 31, 18, need=r)
for x, y in ((23, 11), (24, 11)): b.put(x, y, OBST)
# first event, in the lower maze: the left way closes. Second, in the heart: the right closes and the left reopens.
b.shift(1, 23, 29, shut=[(16, 20, 19, 22)])
b.shift(2, 23, 14, shut=[(28, 20, 31, 22)], part=[(16, 20, 19, 22)])
b.carve(36, 12, 37, 14)                                                         # east chamber
b.pickup("BREAD", 34, 16); b.pickup("BREAD", 13, 16)
b.carve(38, 6, 45, 20)
r = b.room(38, 6, 45, 20, mandatory=1, reward="RUNE_LIGHT", at=(41, 16))
b.gen(42, 8, r, kind=6)
b.enemy("sentinel", 39, 8, r); b.enemy("sentinel", 44, 19, r); b.enemy("weeper", 41, 12, r)
b.enemy("hound", 39, 19, r); b.enemy("hound", 44, 11, r); b.enemy("crawler", 40, 14, r); b.enemy("crawler", 43, 15, r)
b.gate("ENCOUNTER", 36, 12, 36, 14, need=r)
b.carve(10, 12, 11, 14)                                                         # west chamber
b.carve(2, 8, 9, 20)
r = b.room(2, 8, 9, 20)
b.enemy("crawler", 3, 9, r); b.enemy("crawler", 8, 9, r); b.enemy("crawler", 3, 19, r); b.enemy("crawler", 8, 15, r); b.enemy("crawler", 4, 11, r); b.enemy("weeper", 6, 17, r); b.enemy("hound", 5, 13, r)
b.pickup("KEY", 3, 14); b.pickup("SHARD", 8, 19); b.pickup("BREAD", 7, 10)
b.carve(34, 31, 35, 33); b.gate("KEY", 34, 31, 34, 33)                          # locked store east of the lower maze
b.carve(36, 27, 45, 37, TREASURE)
b.pickup("FEAST", 44, 28); b.pickup("TREASURE", 38, 29); b.pickup("TREASURE", 43, 35); b.pickup("RUNE_LIGHT", 40, 32); b.pickup("GOLD", 37, 36)
b.carve(22, 6, 25, 8); b.gate("SEAL", 22, 7, 25, 7, need=3)
b.carve(16, 2, 31, 5); b.put(23, 3, EXIT); b.pickup("FEAST", 24, 5)
for x, y in ((12, 35), (23, 26), (17, 23), (30, 23), (23, 16), (11, 13), (36, 13)): b.socket(x, y)
floors.append(b)

# ---------------------------------------------------------------- the Maw's hall, 20 x 13: a face in the north wall
q = Floor("THE MAW", w=20, h=13, budget=0, boss=6, world=6)
q.carve(1, 3, 18, 11); q.begin(4, 10)
q.carve(7, 3, 12, 4, OBST)
floors.append(q)
