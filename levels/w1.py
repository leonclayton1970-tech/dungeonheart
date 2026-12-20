# World 1, The Forgotten Keep (LLD p.11): floor A teaches, floor B tests, then the Gatewarden.
# Budgets p.12: authored enemies 12 / 18, generators 1 / 2, director 12 / 16.

# ---------------------------------------------------------------- floor A: ruined entrance, shrine, guardroom
a = Floor("KEEP 1-1", budget=12, pool=(1, 4))
a.carve(2, 32, 8, 37); a.carve(3, 33, 7, 37, SAFE); a.begin(5, 35)             # safe entry, 5 x 5
a.carve(9, 34, 13, 36)
a.carve(14, 29, 25, 37)                                                         # ruined entrance hall
r = a.room(14, 29, 25, 37)
a.enemy("runner", 22, 31, r); a.enemy("runner", 23, 35, r); a.enemy("runner", 19, 30, r)
a.pickup("BREAD", 24, 36); a.put(16, 30, OBST); a.put(17, 30, OBST); a.put(24, 30, OBST)
a.carve(18, 24, 20, 28)
a.carve(14, 15, 25, 23)                                                         # the shrine: Ash waits here
a.put(19, 18, SHRINE); a.put(20, 18, SHRINE); a.pickup("STONE", 19, 20)
a.carve(17, 16, 22, 22, SAFE); a.put(19, 18, SHRINE); a.put(20, 18, SHRINE)
a.carve(9, 18, 13, 20)                                                          # west: side room with the pulse shard and the key
a.carve(2, 14, 8, 24)
r = a.room(2, 14, 8, 24)
a.enemy("rat", 4, 16, r); a.enemy("rat", 6, 22, r)
a.pickup("SHARD", 3, 15); a.pickup("KEY", 3, 23)
for x, y in ((5, 18), (5, 19), (5, 20), (6, 19), (4, 19)): a.put(x, y, SPIKE)
a.carve(26, 18, 30, 20)                                                         # east: the guardroom, encounter A
a.carve(31, 13, 44, 24)
r = a.room(31, 13, 44, 24, mandatory=1, reward="RUNE_EMBER", at=(37, 19))
a.gen(40, 15, r)
a.enemy("runner", 36, 15, r); a.enemy("runner", 42, 22, r); a.enemy("runner", 35, 22, r)
a.enemy("archer", 43, 18, r); a.enemy("archer", 39, 23, r)
a.gate("ENCOUNTER", 30, 18, 30, 20, need=r)
a.put(33, 14, OBST); a.put(33, 23, OBST)
a.carve(37, 26, 39, 27); a.carve(37, 25, 39, 25, SECRET)                        # cracked wall south of the guardroom
a.carve(33, 28, 43, 36, TREASURE)                                               # the vault behind it
a.pickup("TREASURE", 35, 30); a.pickup("TREASURE", 41, 30); a.pickup("TREASURE", 38, 34); a.pickup("FEAST", 38, 31)
a.carve(18, 10, 20, 14)                                                         # north hall
a.carve(10, 3, 28, 9)
r = a.room(10, 3, 28, 9)
a.enemy("runner", 13, 5, r); a.enemy("runner", 25, 4, r)
a.put(15, 4, OBST); a.put(23, 8, OBST)
a.carve(8, 5, 9, 7); a.gate("KEY", 9, 5, 9, 7)                                  # locked store room
a.carve(2, 3, 7, 9, TREASURE)
a.pickup("FEAST", 3, 4); a.pickup("TREASURE", 3, 8); a.pickup("GOLD", 5, 6); a.pickup("GOLD", 6, 4)
a.carve(29, 5, 33, 7); a.gate("SEAL", 31, 5, 31, 7, need=1)                     # seal gate
a.carve(34, 3, 44, 9); a.put(42, 6, EXIT); a.pickup("BREAD", 36, 4)
for x, y in ((19, 26), (11, 35), (28, 19), (19, 12), (12, 19), (22, 6), (16, 33)): a.socket(x, y)
floors.append(a)

# ---------------------------------------------------------------- floor B: barracks, revenant, split corridors
b = Floor("KEEP 1-2", budget=16, pool=(1, 4, 2))
b.carve(2, 2, 8, 7); b.carve(3, 3, 7, 7, SAFE); b.begin(5, 5)
b.carve(4, 8, 6, 11)
b.carve(2, 12, 15, 22)                                                          # barracks, encounter A
r = b.room(2, 12, 15, 22, mandatory=1, reward="BREAD", at=(8, 17))
b.gen(12, 14, r)
b.enemy("runner", 4, 20, r); b.enemy("runner", 13, 20, r); b.enemy("runner", 3, 14, r); b.enemy("runner", 9, 21, r)
b.enemy("rat", 7, 13, r); b.enemy("rat", 14, 17, r)
b.gate("ENCOUNTER", 4, 11, 6, 11, need=r); b.gate("ENCOUNTER", 16, 16, 16, 18, need=r)
for x, y in ((4, 16), (4, 18), (10, 16), (10, 18)): b.put(x, y, OBST)
b.carve(16, 16, 20, 18)
b.carve(21, 12, 28, 22)                                                         # junction: the first revenant
r = b.room(21, 12, 28, 22, reward="RUNE_STORM", at=(24, 17))
b.enemy("revenant", 25, 17, r); b.enemy("runner", 22, 13, r); b.enemy("runner", 27, 21, r)
b.carve(23, 8, 25, 11); b.carve(23, 23, 25, 26)                                 # split corridors, spiked
for x, y in ((23, 9), (25, 10), (24, 24), (23, 25)): b.put(x, y, SPIKE)
b.carve(16, 2, 33, 7)                                                           # north armoury: shard and key
r = b.room(16, 2, 33, 7)
b.enemy("archer", 18, 3, r); b.enemy("archer", 31, 6, r); b.enemy("rat", 20, 6, r); b.enemy("rat", 29, 3, r)
b.pickup("SHARD", 32, 3); b.pickup("KEY", 17, 6)
b.put(22, 4, OBST); b.put(27, 5, OBST)
b.carve(34, 4, 35, 6); b.gate("KEY", 34, 4, 34, 6)                              # locked room
b.carve(36, 2, 45, 7, TREASURE)
b.pickup("FEAST", 44, 3); b.pickup("RUNE_EMBER", 40, 4); b.pickup("GOLD", 38, 6); b.pickup("GOLD", 43, 6)
b.carve(16, 27, 33, 37)                                                         # lower hall, encounter B
r = b.room(16, 27, 33, 37, mandatory=1, at=(24, 32))
b.gen(28, 29, r)
b.enemy("revenant", 24, 34, r); b.enemy("archer", 18, 28, r); b.enemy("archer", 32, 36, r)
b.enemy("runner", 19, 36, r); b.enemy("runner", 31, 31, r)
b.gate("ENCOUNTER", 23, 26, 25, 26, need=r)
for x, y in ((20, 31), (20, 33), (29, 34)): b.put(x, y, OBST)
b.carve(34, 31, 35, 33); b.carve(34, 31, 34, 33, SECRET)                        # cracked wall east of the lower hall
b.carve(36, 27, 45, 37, TREASURE)
b.pickup("TREASURE", 38, 29); b.pickup("TREASURE", 43, 35); b.pickup("HEART", 41, 32); b.pickup("TREASURE", 43, 29)
b.carve(29, 16, 33, 18); b.gate("SEAL", 31, 16, 31, 18, need=2)                 # seal gate to the stair
b.carve(34, 12, 45, 22); b.put(43, 17, EXIT); b.pickup("FEAST", 36, 14)
for x, y in ((18, 17), (24, 10), (24, 24), (5, 9), (26, 4), (22, 30), (27, 14)): b.socket(x, y)
floors.append(b)

# ---------------------------------------------------------------- the Gatewarden's arena, 20 x 13 (one screen)
g = Floor("GATEWARDEN", w=20, h=13, budget=0, boss=1)
g.carve(1, 3, 18, 11); g.begin(10, 10)
# kept clear: the Gatewarden walks straight at the Warden and would snag on anything standing in the room
floors.append(g)
