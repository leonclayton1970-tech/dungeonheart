# World 2, The Hollow Crypts (LLD p.11): floor A is long tomb aisles with archer lanes, a Spirit Gate and the first
# Wraith; floor B is the ossuary chapel, where priests raise the skeletons, with a hidden way behind a sarcophagus;
# then the Ossuary King. Budgets p.12: authored enemies 16 / 22, generators 2 / 2, director 16 / 20. Runes: Ice, Light.
# SPIKE cells are drawn as spectral floor runes in this world (0.8 s tell, 12 damage).

# ---------------------------------------------------------------- floor A: the tomb aisles
a = Floor("CRYPT 2-1", budget=16, pool=(1, 5), world=2)
a.carve(2, 32, 8, 37); a.carve(3, 33, 7, 37, SAFE); a.begin(5, 35)             # safe entry
a.carve(9, 34, 12, 36)
a.carve(13, 30, 40, 37)                                                         # the long aisle: tombs break the archers' lanes
r = a.room(13, 30, 40, 37)
a.enemy("archer", 38, 32, r); a.enemy("archer", 38, 36, r); a.enemy("runner", 24, 33, r); a.enemy("runner", 31, 35, r)
a.enemy("wraith", 34, 33, r)                                                    # the first Wraith
for x, y in ((18, 32), (18, 35), (24, 31), (24, 36), (30, 32), (30, 35), (35, 34)): a.put(x, y, OBST)
a.pickup("BREAD", 39, 34)
a.carve(13, 29, 17, 29, SECRET)                                                 # cracked wall on the aisle's north side
a.carve(12, 25, 18, 28, TREASURE)
a.pickup("TREASURE", 13, 26); a.pickup("TREASURE", 17, 26); a.pickup("FEAST", 15, 27)
a.carve(38, 24, 40, 29)
a.carve(34, 10, 44, 23)                                                         # the east aisle: the Spirit Gate
r = a.room(34, 10, 44, 23, mandatory=1, reward="RUNE_ICE", at=(39, 18))
a.gen(39, 12, r, kind=2)
a.enemy("wraith", 36, 14, r); a.enemy("wraith", 42, 20, r); a.enemy("runner", 36, 21, r); a.enemy("archer", 43, 12, r)
a.gate("ENCOUNTER", 38, 24, 40, 24, need=r); a.gate("ENCOUNTER", 33, 15, 33, 17, need=r)
a.put(36, 17, OBST); a.put(42, 16, OBST)
a.carve(28, 15, 33, 17)                                                         # rune corridor
for x, y in ((30, 15), (31, 17)): a.put(x, y, SPIKE)
a.carve(16, 12, 27, 22)                                                         # the central crypt
r = a.room(16, 12, 27, 22, mandatory=1, at=(21, 18))
a.gen(21, 14, r)
a.enemy("runner", 18, 20, r); a.enemy("runner", 25, 20, r); a.enemy("archer", 25, 13, r)
a.gate("ENCOUNTER", 28, 15, 28, 17, need=r); a.gate("ENCOUNTER", 15, 16, 15, 18, need=r)
a.gate("ENCOUNTER", 20, 23, 22, 23, need=r); a.gate("ENCOUNTER", 20, 11, 22, 11, need=r)
for x, y in ((18, 16), (24, 16), (18, 19), (24, 19)): a.put(x, y, OBST)
a.carve(20, 23, 22, 29)                                                         # south link back to the long aisle
a.carve(10, 16, 15, 18)
a.carve(2, 12, 9, 22)                                                           # west tomb: key and pulse shard
r = a.room(2, 12, 9, 22)
a.enemy("wraith", 4, 14, r); a.enemy("runner", 7, 20, r)
a.pickup("KEY", 3, 21); a.pickup("SHARD", 3, 13)
for x, y in ((5, 16), (6, 17), (5, 18)): a.put(x, y, SPIKE)
a.carve(20, 8, 22, 11)
a.carve(10, 2, 30, 7)                                                           # north hall
r = a.room(10, 2, 30, 7)
a.enemy("archer", 12, 3, r); a.enemy("runner", 27, 6, r)
a.put(16, 4, OBST); a.put(25, 5, OBST)
a.carve(8, 4, 9, 6); a.gate("KEY", 9, 4, 9, 6)                                  # locked vault
a.carve(2, 2, 7, 8, TREASURE)
a.pickup("RUNE_LIGHT", 4, 5); a.pickup("TREASURE", 3, 3); a.pickup("TREASURE", 3, 7); a.pickup("GOLD", 6, 4)
a.carve(31, 4, 35, 6); a.gate("SEAL", 33, 4, 33, 6, need=2)                     # seal gate
a.carve(36, 2, 45, 8); a.put(43, 5, EXIT); a.pickup("FEAST", 38, 3)
for x, y in ((10, 35), (21, 26), (39, 27), (30, 16), (12, 17), (21, 9), (26, 34)): a.socket(x, y)
floors.append(a)

# ---------------------------------------------------------------- floor B: the ossuary chapel
b = Floor("CRYPT 2-2", budget=20, pool=(1, 5, 2), world=2)
b.carve(2, 2, 8, 7); b.carve(3, 3, 7, 7, SAFE); b.begin(5, 5)
b.carve(4, 8, 6, 11)
b.carve(2, 12, 14, 20)                                                          # antechamber: the first priest
r = b.room(2, 12, 14, 20)
b.enemy("runner", 6, 18, r); b.enemy("runner", 10, 14, r); b.enemy("runner", 11, 18, r); b.enemy("priest", 13, 16, r)
b.pickup("BREAD", 3, 19); b.put(8, 15, OBST); b.put(8, 17, OBST)
b.carve(7, 21, 9, 21, SECRET)                                                   # behind the sarcophagus: a hidden way south
b.carve(7, 22, 9, 25, TREASURE); b.pickup("HEART", 8, 23); b.pickup("TREASURE", 8, 24)
b.carve(15, 15, 19, 17)
b.carve(20, 8, 36, 24)                                                          # the chapel, encounter A
r = b.room(20, 8, 36, 24, mandatory=1, reward="RUNE_LIGHT", at=(28, 17))
b.gen(28, 10, r)
b.enemy("priest", 22, 10, r); b.enemy("priest", 34, 22, r)
b.enemy("runner", 23, 21, r); b.enemy("runner", 33, 11, r); b.enemy("runner", 26, 12, r); b.enemy("runner", 30, 22, r)
b.enemy("archer", 35, 9, r); b.enemy("archer", 21, 23, r)
b.gate("ENCOUNTER", 19, 15, 19, 17, need=r); b.gate("ENCOUNTER", 27, 25, 29, 25, need=r)
for x0 in (23, 31):
    for y in (14, 19):
        for x in range(x0, x0 + 3): b.put(x, y, OBST)                           # pews
b.carve(27, 6, 29, 7); b.gate("KEY", 27, 7, 29, 7)                              # the reliquary behind the altar
b.carve(23, 2, 33, 5, TREASURE)
b.pickup("RUNE_ICE", 28, 3); b.pickup("FEAST", 24, 3); b.pickup("GOLD", 32, 3); b.pickup("GOLD", 31, 4)
b.carve(27, 25, 29, 29)
for x, y in ((27, 26), (29, 27)): b.put(x, y, SPIKE)
b.carve(18, 30, 40, 37)                                                         # the crypt hall, encounter B
r = b.room(18, 30, 40, 37, mandatory=1, at=(29, 35))
b.gen(34, 32, r, kind=2)
b.enemy("wraith", 21, 31, r); b.enemy("wraith", 38, 36, r); b.enemy("runner", 24, 36, r); b.enemy("runner", 37, 31, r)
b.enemy("archer", 20, 36, r); b.enemy("priest", 39, 33, r)
b.gate("ENCOUNTER", 27, 29, 29, 29, need=r); b.gate("ENCOUNTER", 17, 33, 17, 35, need=r)
for x, y in ((23, 33), (30, 34), (26, 31)): b.put(x, y, OBST)
b.carve(13, 33, 17, 35)
b.carve(2, 26, 12, 37)                                                          # west tombs: key and pulse shard
r = b.room(2, 27, 12, 37)
b.enemy("wraith", 4, 29, r); b.enemy("wraith", 10, 36, r); b.enemy("archer", 3, 36, r); b.enemy("archer", 11, 28, r)
b.pickup("KEY", 3, 28); b.pickup("SHARD", 11, 36)
b.put(6, 31, OBST); b.put(8, 33, OBST)
b.carve(37, 15, 39, 17); b.gate("SEAL", 38, 15, 38, 17, need=2)                 # seal gate to the stair
b.carve(40, 11, 45, 21); b.put(43, 16, EXIT); b.pickup("FEAST", 41, 12)
for x, y in ((5, 9), (17, 16), (28, 28), (15, 34), (8, 24), (28, 7)): b.socket(x, y)
floors.append(b)

# ---------------------------------------------------------------- the Ossuary King's hall, 20 x 13 (one screen)
k = Floor("THE KING", w=20, h=13, budget=0, boss=2, world=2)
k.carve(1, 3, 18, 11); k.begin(10, 10)
floors.append(k)
