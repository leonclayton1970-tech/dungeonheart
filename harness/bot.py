#!/usr/bin/env python3
"""A newcomer bot: plays Dungeonheart through the headless host the way a first-time player might (slow to react,
imperfect aim, explores, backs away from what is close) and reports how far it gets. Used to tune Normal
(the aim: a newcomer should clear World 1 on a first go) and as the acceptance run.
  python3 harness/bot.py [--seed N] [--skill 0.0..1.0] [--frames N] [--difficulty 0|1|2] [--shots DIR] [--start-floor N]"""
import sys, os, argparse, random, collections, struct, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from host import Host, symbols, PAD as BTN
W, H = 48, 40
SOLID = {1, 4, 5, 8, 9, 10, 12}       # 12 is deep water: stops feet, not shots

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--seed', type=int, default=1); ap.add_argument('--skill', type=float, default=0.4)
    ap.add_argument('--frames', type=int, default=40000); ap.add_argument('--difficulty', type=int, default=1)
    ap.add_argument('--shots'); ap.add_argument('--quiet', action='store_true')
    ap.add_argument('--no-continue', action='store_true'); ap.add_argument('--start-floor', type=int, default=0)
    ap.add_argument('--every', type=int, default=600, help='frames between screen grabs on scrolling floors')
    a = ap.parse_args()
    rng = random.Random(a.seed)
    m = Host(); sym = symbols()
    def press(port, keys, n=4): m.held[port] = {BTN[k] for k in keys}; m.run(n); m.held[port] = set(); m.run(6)
    m.run(40 + a.seed % 17)
    if a.start_floor: m.poke32(sym['start_floor'], a.start_floor)
    press(0, 'X')                                               # title
    for _ in range(1 - a.difficulty): press(0, 'U')
    for _ in range(a.difficulty - 1): press(0, 'D')
    m.run(12); press(0, 'X'); m.run(24); press(0, 'X')          # difficulty, how to play
    P = sym['pl']; EN = sym['enemies']; CELL = sym['cell']; PK = sym['pickups']; ES = sym['eshots']; GEN = sym['gens']
    react = int(22 - 14 * a.skill); aim_err = 0.35 * (1 - a.skill)
    seen = set(); goal = None; path = []; replan = 0; aim = None; aim_t = 0; blocked = {}
    log = []; last_floor = -1; deaths = 0; continues = 0; floor_t0 = 0; hp_at = {}
    stuck_pos = None; stuck_t = 0; circle = [1]; tell_t = 0; hold = [0, set()]
    f = 0
    def state(): return m.peeks32(sym['state'])
    while f < a.frames:
        st = state()
        if st == 3:                                              # playing
            fi = m.peeks32(sym['floor_index'])
            if fi != last_floor:
                if last_floor >= 0 and fi > last_floor: log.append('floor %d cleared at %.0f s, hp %d' % (last_floor, (f - floor_t0) / 60, hp_at.get('hp', 0)))
                last_floor = fi; seen = set(); goal = None; path = []; blocked = {}; floor_t0 = f
            raw = m.peek(P, 64); px, py = struct.unpack_from('<ii', raw, 0); hp = struct.unpack_from('<h', raw, 8)[0]
            hp_at['hp'] = hp
            px >>= 8; py >>= 8; tx, ty = px >> 4, py >> 4
            mw, mh = m.peeks32(sym['map_w']), m.peeks32(sym['map_h'])
            cells = m.peek(CELL, W * H)
            solid = lambda x, y: not (0 <= x < mw and 0 <= y < mh) or cells[y * W + x] in SOLID
            block = lambda x, y: not (0 <= x < mw and 0 <= y < mh) or (cells[y * W + x] in SOLID and cells[y * W + x] != 12)
            for yy in range(ty - 5, ty + 6):
                for xx in range(tx - 6, tx + 7): seen.add((xx, yy))
            # enemies and their shots
            er = m.peek(EN, 64 * 32); foes = []; boss_d = None; hidden = []; rings = []
            def los(dx, dy, short=0):                                # can a shot get there: walk the line in 8 px steps
                n = int(max(abs(dx), abs(dy)) // 8) + 1; last = n - short // 8   # a nest stands on solid cells: stop short of it
                return not any(block(int(px + dx * k / n) >> 4, int(py + dy * k / n) >> 4) for k in range(1, max(last, 1)))
            for i in range(64):
                s = er[i * 32]
                if s >= 2 and s != 6:
                    ex, ey = struct.unpack_from('<ii', er, i * 32 + 4); d = ((ex >> 8) - px, (ey >> 8) - py)
                    if er[i * 32 + 1] == 7 and s == 3: rings.append((d[0], d[1], 24))        # a Sporeling about to burst
                    if er[i * 32 + 1] == 21 and s in (3, 4): rings.append((d[0], d[1], 40))  # a Sealbreaker winding up: step out of its reach
                    (foes if los(*d) or math.hypot(*d) < (26 if last_floor >= 12 else 60) else hidden).append(d)     # a monster behind a shut gate is not a target
            if last_floor >= 9:                                       # from the Drowned Temple on a person is expected to step between slow bolts
                sr = m.peek(ES, 64 * 20)
                for i in range(64):
                    if sr[i * 20]:
                        ex, ey = struct.unpack_from('<ii', sr, i * 20 + 4); evx, evy = struct.unpack_from('<hh', sr, i * 20 + 12)
                        for ahead in ((4, 14, 24) if last_floor >= 15 else (4, 14)):          # slow teeth are seen coming from further off
                            d = (((ex + evx * ahead) >> 8) - px, ((ey + evy * ahead) >> 8) + 10 - py)
                            if math.hypot(*d) < 60: rings.append((d[0], d[1], 9))
            if 'zones' in sym:                                        # marked circles on the floor: a person steps out of them
                zr = m.peek(sym['zones'], 32 * 24)
                for i in range(32):
                    if zr[i * 24]:
                        zx, zy = struct.unpack_from('<ii', zr, i * 24 + 16); rings.append(((zx >> 8) - px, (zy >> 8) - py, zr[i * 24 + 1]))
            if m.peeks32(sym['boss_alive']):
                bx, by = m.peeks32(sym['boss_x']), m.peeks32(sym['boss_y']); foes.append(((bx >> 8) - px, (by >> 8) - 20 - py)); boss_d = foes[-1]
            gr = m.peek(GEN, 12 * 24); nests = []
            for i in range(12):
                if gr[i * 24] and not gr[i * 24 + 21]:
                    gx, gy = struct.unpack_from('<ii', gr, i * 24 + 4); d = ((gx >> 8) - px, (gy >> 8) - 14 - py)
                    (foes if los(d[0], d[1], 28) else hidden).append(d)                 # a nest behind a wall is walked to, not shot at
                    if last_floor >= 12: nests.append(d)                                 # and one off the eight firing lines is walked up to
            foes.sort(key=lambda d: d[0] * d[0] + d[1] * d[1])
            near = foes[0] if foes else None
            nd = math.hypot(*near) if near else 999
            # aim: at the nearest thing within 150 px, after a reaction delay, with some error
            fire = set()
            if near and nd < 150:
                if aim is None: aim_t += 1
                if aim is None and aim_t >= react: aim = True
                if aim:
                    ang = math.atan2(near[1], near[0]) + rng.uniform(-aim_err, aim_err)
                    c, s = math.cos(ang), math.sin(ang)
                    if c > 0.38: fire.add('R')
                    if c < -0.38: fire.add('L')
                    if s > 0.38: fire.add('D')
                    if s < -0.38: fire.add('U')
            else: aim = None; aim_t = 0
            # move: back away from what is close, else follow the path to the goal
            move = set()
            crowd = [d for d in foes if math.hypot(*d) < 46]
            danger = [z for z in rings if math.hypot(z[0], z[1]) < z[2] + 12]      # marked circles the Warden stands in or beside
            if boss_d and math.hypot(*boss_d) < 78 and boss_d not in crowd: crowd.append(boss_d)     # anyone keeps clear of an ogre
            bstate = m.peeks32(sym['boss_state']) if boss_d else 0
            if bstate in (3, 7): tell_t += 1
            else: tell_t = 0
            if boss_d and not danger and last_floor != 11:            # the Leviathan is in the water: no circling it
                # the design's counter: keep moving round him. Look one step ahead in each of the eight directions
                # and take the one that ends farthest from him without brushing past him; hold a choice for a
                # moment, as a person does
                bx_, by_ = px + boss_d[0], py + boss_d[1] + 20
                bd = math.hypot(px - bx_, py - by_)
                if os.environ.get('BOSSLOG') and f % 6 == 0: print('f%d me %d,%d boss %d,%d d %.0f st %d hp %d move %s' % (f, px, py, bx_, by_, bd, bstate, hp, ''.join(sorted(move | hold[1]))))
                want_d = 58 if bstate == 5 else 84                # closer while he recovers from a swing
                if last_floor == 20 and abs(bx_ - 160) > 30:           # an artery, not the heart: it is small, so stand square below it
                    gx, gy = bx_ - px, by_ + 50 - py
                    if abs(gx) > 2: move.add('R' if gx > 0 else 'L')
                    if abs(gy) > 4: move.add('D' if gy > 0 else 'U')
                elif hold[0] > 0 and bd > 50: hold[0] -= 1; move |= hold[1]
                else:
                    best = None
                    for keys in ('', 'U', 'D', 'L', 'R', 'UL', 'UR', 'DL', 'DR'):
                        dx_ = ('R' in keys) - ('L' in keys); dy_ = ('D' in keys) - ('U' in keys)
                        n_ = math.hypot(dx_, dy_) or 1
                        qx = min(max(px + dx_ / n_ * 64, 22), 298); qy = min(max(py + dy_ / n_ * 64, 54), 188)
                        mx_, my_ = (px + qx) / 2, (py + qy) / 2
                        dq = math.hypot(qx - bx_, qy - by_); dm = math.hypot(mx_ - bx_, my_ - by_)
                        sc = -abs(dq - want_d) - (60 if dm < 34 and bd >= 52 else 0) - (25 if dq < 46 else 0) + 0.15 * min(qx - 16, 304 - qx, qy - 52, 192 - qy)
                        if bstate in (7, 8) and (abs(qx - bx_) < 20 or abs(qy - (by_ - 6)) < 20): sc -= 40       # off his straight lines
                        if best is None or sc > best[0]: best = (sc, set(keys))
                    hold[0] = 8; hold[1] = best[1]; move |= best[1]
            elif danger and rng.random() < 0.55 + 0.4 * a.skill:
                # step out of the marks: of the eight ways, the one that ends farthest from every circle and is not a wall
                if hold[0] > 0: hold[0] -= 1; move |= hold[1]
                else:
                    best = None
                    for keys in ('U', 'D', 'L', 'R', 'UL', 'UR', 'DL', 'DR'):
                        dx_ = ('R' in keys) - ('L' in keys); dy_ = ('D' in keys) - ('U' in keys); n_ = math.hypot(dx_, dy_)
                        qx, qy = dx_ / n_ * 26, dy_ / n_ * 26
                        if solid(int(px + qx) >> 4, int(py + qy) >> 4) or solid(int(px + qx / 2) >> 4, int(py + qy / 2) >> 4): continue
                        sc = min(math.hypot(z[0] - qx, z[1] - qy) - z[2] for z in rings) - 0.3 * sum(1 for d in foes if math.hypot(d[0] - qx, d[1] - qy) < 30) * 10
                        if best is None or sc > best[0]: best = (sc, set(keys))
                    if best: hold[0] = 6; hold[1] = best[1]; move |= best[1]
            elif crowd and rng.random() < 0.55 + 0.4 * a.skill:
                vx = -sum(d[0] for d in crowd); vy = -sum(d[1] for d in crowd)
                if abs(vx) > 4: move.add('R' if vx > 0 else 'L')
                if abs(vy) > 4: move.add('D' if vy > 0 else 'U')
            else:
                replan -= 1
                if not path or replan <= 0:
                    replan = 45
                    # breadth-first over open tiles to the nearest thing worth walking to
                    prev = {(tx, ty): None}; q = collections.deque([(tx, ty)]); target = None
                    pr = m.peek(PK, 48 * 16); want = set()
                    for i in range(48):
                        if pr[i * 16]:
                            t = pr[i * 16 + 1]; x, y = struct.unpack_from('<ii', pr, i * 16 + 4)
                            if t in (0, 1) and hp > 85: continue
                            want.add((x >> 12, y >> 12))
                    for d in foes + hidden:                          # things to fight that are out of range or out of sight: walk toward them
                        if math.hypot(*d) > 110 or d in hidden or (d in nests and math.hypot(*d) > 50):
                            fx_, fy_ = (px + d[0]) >> 4, (py + d[1]) >> 4; k_ = 2 if d in hidden else 4      # right up to what is behind a wall
                            for yy in range(fy_ - k_, fy_ + k_ + 1):
                                for xx in range(fx_ - k_, fx_ + k_ + 1): want.add((xx, yy))
                    while q:
                        c = q.popleft()
                        if c != (tx, ty) and (c in want or cells[c[1] * W + c[0]] == 3 or (c not in seen and blocked.get(c, 0) < f)):
                            target = c; break
                        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                            n = (c[0] + dx, c[1] + dy)
                            if n in prev or not (0 <= n[0] < mw and 0 <= n[1] < mh): continue
                            k = cells[n[1] * W + n[0]]
                            if k in (1, 5, 8, 9, 10, 12): continue
                            if k == 4:                                   # a closed gate: walk up to it once in a while
                                if blocked.get(n, 0) < f and target is None: prev[n] = c; target = n; q.clear(); break
                                continue
                            if k == 2 and rng.random() < 0.7: continue   # avoids spikes most of the time
                            prev[n] = c; q.append(n)
                    path = []
                    if target:
                        c = target
                        while c and c != (tx, ty): path.append(c); c = prev[c]
                        path.reverse()
                while path and abs(path[0][0] * 16 + 8 - px) < 5 and abs(path[0][1] * 16 + 8 - py) < 5: path.pop(0)
                if path and cells[path[-1][1] * W + path[-1][0]] == 4 and abs(path[-1][0] * 16 + 8 - px) < 18 and abs(path[-1][1] * 16 + 8 - py) < 18:
                    blocked[path[-1]] = f + 900; path = []          # stood at a closed gate and it stayed shut
                if path:
                    gx, gy = path[0][0] * 16 + 8 - px, path[0][1] * 16 + 8 - py
                    if abs(gx) > 2: move.add('R' if gx > 0 else 'L')
                    if abs(gy) > 2: move.add('D' if gy > 0 else 'U')
            if stuck_pos == (px, py): stuck_t += 1
            else: stuck_pos = (px, py); stuck_t = 0
            if stuck_t > 90: path = []; replan = 0; seen.add((tx, ty)); move = {rng.choice('UDLR')}; stuck_t = 60
            b1 = {BTN[k] for k in move}
            # Ash: send it out when a fight starts, call it back when leaving it behind; pulse when swamped
            has_stone = raw[31]
            if rng.random() < 0.01 * (1 + 3 * a.skill) and near and nd < 120: b1.add(BTN['X'])
            if len(crowd) >= 3 and rng.random() < 0.1: b1.add(BTN['O'])
            m.held[0] = b1; m.held[1] = {BTN[k] for k in fire}
        else:
            m.held[0] = set(); m.held[1] = set()
            if st in (4, 7) and f % 30 == 0: m.held[0] = {BTN['X']}
            if st == 5:
                if a.no_continue: log.append('died on floor %d at %.0f s' % (last_floor, (f - floor_t0) / 60)); break
                if f % 30 == 0: m.held[0] = {BTN['X']}; continues += 1; log.append('died on floor %d at %.0f s, continued' % (last_floor, (f - floor_t0) / 60)); last_floor = -2
            if st == 4 and last_floor in (2, 5, 8, 11, 14, 17, 20) and ('boss', last_floor) not in hp_at: hp_at[('boss', last_floor)] = 1; log.append('boss floor took %.0f s, hp %d' % ((f - floor_t0) / 60, hp_at.get('hp', 0)))
            if st == 7: log.append('ALL CLEARED'); break
            if st in (6, 8, 9): break
        m.run(1); f += 1
        if a.shots and (f % a.every == 0 or (last_floor in (2, 5, 8, 11, 14, 17, 20) and f % 45 == 0)): m.shot(os.path.join(a.shots, 'bot%05d.png' % f))
    score = struct.unpack('<I', m.peek(P + 0x24, 4))[0]
    tally = struct.unpack('<32i', m.peek(sym['hurt_tally'], 128))
    print('seed %d skill %.1f: %s | end state %d floor %d frames %d bosshp %d' % (a.seed, a.skill, '; '.join(log), state(), last_floor, f, m.peeks32(sym['boss_hp2'])), 'hits by damage', {d: n for d, n in enumerate(tally) if n})
    if a.shots: m.shot(os.path.join(a.shots, 'bot_end.png'))
    if os.environ.get('BOTDUMP'):                               # what is still alive, for finding a room that will not clear
        er = m.peek(EN, 64 * 32)
        for i in range(64):
            if er[i * 32]:
                ex, ey = struct.unpack_from('<ii', er, i * 32 + 4); hp2, timer, cool = struct.unpack_from('<hhh', er, i * 32 + 12)
                print('  enemy %d state %d type %d flags %d at tile %d,%d hp2 %d timer %d cool %d room %d' % (i, er[i * 32], er[i * 32 + 1], er[i * 32 + 3], ex >> 12, ey >> 12, hp2, timer, cool, er[i * 32 + 24]))
        gr = m.peek(GEN, 12 * 24)
        for i in range(12):
            if gr[i * 24]: gx, gy = struct.unpack_from('<ii', gr, i * 24 + 4); print('  gen %d type %d room %d dead %d at tile %d,%d' % (i, gr[i * 24 + 1], gr[i * 24 + 2], gr[i * 24 + 21], gx >> 12, gy >> 12))
        pr = m.peek(PK, 48 * 16)
        print('  pickups', [(pr[i * 16 + 1], struct.unpack_from('<ii', pr, i * 16 + 4)[0] >> 12, struct.unpack_from('<ii', pr, i * 16 + 4)[1] >> 12) for i in range(48) if pr[i * 16]])
        cl = m.peek(CELL, W * H); mw, mh = m.peeks32(sym['map_w']), m.peeks32(sym['map_h'])
        print('  closed gate cells', [(x, y) for y in range(mh) for x in range(mw) if cl[y * W + x] == 4])
        print('  player at tile', struct.unpack('<ii', m.peek(P, 8))[0] >> 12, struct.unpack('<ii', m.peek(P, 8))[1] >> 12)
main()
