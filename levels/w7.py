# World 7, The Dungeonheart (LLD p.11): floor A, an arterial passage and a bone sanctum with a guardian seal
# encounter; floor B, the approach to the final chamber, a last optional treasure cache, a fixed restorative
# shrine (+35 HP) and two sealed altars; then Vhal-Kor. Budgets p.12: authored enemies 24 / 32, generators 3 / 4,
# director 26 / 30. Runes: Void, Light. SPIKE cells are shock lines here: each line beats as one, 1 s of warning,
# 15 damage, and never spans the whole way (p.11: never cover all safe routes).

# ---------------------------------------------------------------- floor A
a = Floor("HEART 7-1", budget=26, pool=(16, 20, 19), world=7)
a.carve(20, 33, 27, 37); a.carve(21, 34, 26, 36, SAFE); a.begin(23, 35)
a.carve(20, 23, 27, 32)                                                         # the arterial passage: two shock lines, a gap in each
r = a.room(20, 24, 27, 32)
a.carve(20, 30, 24, 30, SPIKE); a.carve(23, 26, 27, 26, SPIKE)
for x, y in ((21, 28), (26, 28), (22, 25), (25, 24)): a.enemy("crawler", x, y, r)
a.enemy("hound", 21, 24, r); a.enemy("hound", 26, 25, r)
a.carve(10, 10, 37, 22)                                                         # the bone sanctum: the guardians of the seal
r = a.room(10, 10, 37, 21, mandatory=1, reward="RUNE_VOID", at=(23, 18))
a.gen(23, 12, r, kind=7)
a.enemy("breaker", 18, 15, r); a.enemy("breaker", 29, 15, r)
a.enemy("seraph", 13, 12, r); a.enemy("seraph", 34, 12, r); a.enemy("hound", 23, 16, r)
a.gate("ENCOUNTER", 20, 23, 27, 23, need=r)
for x, y in ((15, 18), (32, 18), (15, 12), (32, 13)): a.put(x, y, OBST)
a.pickup("BREAD", 11, 20); a.pickup("BREAD", 36, 20)
a.carve(8, 14, 9, 16)                                                           # west wing
a.carve(2, 8, 7, 23)
r = a.room(2, 8, 7, 23, mandatory=1, reward="RUNE_LIGHT", at=(4, 17))
a.gen(4, 10, r, kind=6)
for x, y in ((3, 13), (6, 13), (3, 22), (6, 22)): a.enemy("crawler", x, y, r)
a.enemy("hound", 3, 19, r); a.enemy("hound", 6, 19, r); a.enemy("seraph", 5, 15, r)
a.gate("ENCOUNTER", 9, 14, 9, 16, need=r)
a.carve(38, 14, 39, 16)                                                         # east wing: not needed for the seal, holds the key
a.carve(40, 8, 45, 23)
r = a.room(40, 8, 45, 23)
a.gen(43, 10, r, kind=6)
a.enemy("hound", 41, 13, r); a.enemy("hound", 44, 22, r); a.enemy("crawler", 41, 22, r); a.enemy("crawler", 44, 13, r)
a.enemy("seraph", 42, 18, r); a.enemy("breaker", 43, 15, r)
a.pickup("KEY", 41, 20); a.pickup("SHARD", 44, 19)
a.carve(28, 34, 29, 36); a.gate("KEY", 28, 34, 28, 36)                          # locked store east of the door
a.carve(30, 31, 39, 37, TREASURE)
a.pickup("HEART", 37, 34); a.pickup("TREASURE", 32, 32); a.pickup("TREASURE", 38, 36); a.pickup("SHARD", 34, 35); a.pickup("GOLD", 31, 36)
a.carve(22, 7, 25, 9); a.gate("SEAL", 22, 8, 25, 8, need=2)
a.carve(16, 2, 31, 6); a.put(23, 3, EXIT); a.pickup("FEAST", 24, 6)
for x, y in ((23, 31), (12, 15), (35, 15), (23, 20), (20, 13), (27, 13), (23, 9)): a.socket(x, y)
floors.append(a)

# ---------------------------------------------------------------- floor B: the approach
b = Floor("HEART 7-2", budget=30, pool=(16, 20, 19), world=7)
b.carve(2, 33, 9, 37); b.carve(3, 34, 8, 36, SAFE); b.begin(5, 35)
b.carve(10, 34, 13, 36); b.pickup("BREAD", 8, 34)
b.carve(14, 26, 33, 38)                                                         # the outer hall: shock lines across it
r = b.room(14, 26, 33, 38)
b.gen(30, 28, r, kind=6)
b.carve(18, 32, 26, 32, SPIKE); b.carve(21, 29, 29, 29, SPIKE)
for x, y in ((16, 28), (19, 27), (24, 27), (27, 36), (31, 35), (22, 36)): b.enemy("crawler", x, y, r)
b.enemy("hound", 28, 31, r); b.enemy("hound", 17, 30, r); b.enemy("seraph", 32, 31, r); b.enemy("seraph", 20, 37, r)
b.pickup("BREAD", 32, 37)
b.carve(22, 22, 25, 25)
b.carve(10, 12, 37, 21)                                                         # the inner hall
r = b.room(10, 12, 37, 21)
b.gen(23, 14, r, kind=6)
b.enemy("breaker", 17, 16, r); b.enemy("breaker", 30, 16, r)
b.enemy("seraph", 12, 13, r); b.enemy("seraph", 35, 13, r); b.enemy("hound", 13, 20, r); b.enemy("hound", 34, 20, r)
for x, y in ((16, 19), (31, 19)): b.put(x, y, OBST)
b.pickup("BREAD", 23, 20)
b.carve(8, 15, 9, 17)                                                           # west altar
b.carve(2, 8, 7, 24)
r = b.room(2, 8, 7, 24, mandatory=1, reward="RUNE_VOID", at=(4, 18))
b.gen(4, 10, r, kind=7)
for x, y in ((3, 13), (6, 13), (3, 23), (6, 23)): b.enemy("crawler", x, y, r)
b.enemy("hound", 3, 20, r); b.enemy("hound", 6, 20, r); b.enemy("seraph", 5, 15, r); b.enemy("breaker", 4, 22, r)
b.gate("ENCOUNTER", 9, 15, 9, 17, need=r)
b.pickup("KEY", 6, 9)
b.carve(38, 15, 39, 17)                                                         # east altar
b.carve(40, 8, 45, 24)
r = b.room(40, 8, 45, 24, mandatory=1, reward="RUNE_LIGHT", at=(43, 18))
b.gen(43, 10, r, kind=7)
for x, y in ((41, 13), (44, 13), (41, 23), (44, 23)): b.enemy("crawler", x, y, r)
b.enemy("hound", 41, 20, r); b.enemy("hound", 44, 20, r); b.enemy("seraph", 42, 15, r); b.enemy("breaker", 43, 22, r)
b.gate("ENCOUNTER", 38, 15, 38, 17, need=r)
b.carve(34, 31, 35, 33); b.gate("KEY", 34, 31, 34, 33)                          # the last treasure cache
b.carve(36, 27, 45, 37, TREASURE)
b.pickup("FEAST", 44, 28); b.pickup("TREASURE", 38, 29); b.pickup("TREASURE", 43, 35); b.pickup("HEART", 40, 32); b.pickup("GOLD", 37, 36)
b.carve(22, 7, 25, 11); b.gate("SEAL", 22, 9, 25, 9, need=2)                    # the sealed way, and the shrine beside it
b.put(26, 11, SHRINE)
b.carve(16, 2, 31, 6); b.put(23, 3, EXIT); b.pickup("FEAST", 24, 6)
for x, y in ((12, 35), (23, 27), (23, 24), (12, 16), (35, 16), (23, 18), (23, 10)): b.socket(x, y)
floors.append(b)

# ---------------------------------------------------------------- the heart's chamber, 20 x 13
q = Floor("DUNGEONHEART", w=20, h=13, budget=0, boss=7, world=7)
q.carve(1, 3, 18, 11); q.begin(4, 10)
q.carve(7, 3, 12, 4, OBST)
floors.append(q)
