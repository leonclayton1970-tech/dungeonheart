#!/usr/bin/env python3
"""Acceptance checks from the design's p.20 list that a machine can run. Build first, then: python3 harness/tests.py"""
import sys, os, struct, math, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from host import Host, symbols, PAD
DIRS = {'U': (0, -1), 'D': (0, 1), 'L': (-1, 0), 'R': (1, 0)}
COMBOS = ['U', 'D', 'L', 'R', 'UL', 'UR', 'DL', 'DR']
def vec(keys): return (sum(DIRS[k][0] for k in keys), sum(DIRS[k][1] for k in keys))
def sgn(v): return (v > 0) - (v < 0)

def boot():
    m = Host(); sym = symbols()
    def press(keys, n=4): m.held[0] = {PAD[k] for k in keys}; m.run(n); m.held[0] = set(); m.run(8)
    m.run(40); press('X'); m.run(12); press('X'); m.run(24); press('X'); m.run(30)
    assert m.peeks32(sym['state']) == 3, 'did not reach play'
    return m, sym

def pos(m, sym): return struct.unpack('<ii', m.peek(sym['pl'], 8))
def shots(m, sym):
    raw = m.peek(sym['shots'], 96 * 28); out = []
    for i in range(96):
        if raw[i * 28]: out.append(struct.unpack_from('<hh', raw, i * 28 + 12))
    return out

def t01():
    m, sym = boot(); bad = []
    home = pos(m, sym)
    for mv in COMBOS:
        for aim in COMBOS:
            m.poke(sym['pl'], struct.pack('<ii', *home)); m.poke(sym['shots'], bytes(96 * 28)); m.run(1)
            p0 = pos(m, sym)
            m.held[0] = {PAD[k] for k in mv}; m.held[1] = {PAD[k] for k in aim}; m.run(14)
            p1 = pos(m, sym); sh = shots(m, sym)
            m.held[0] = set(); m.held[1] = set(); m.run(14)
            want_m, want_a = vec(mv), vec(aim)
            got_m = (sgn(p1[0] - p0[0]), sgn(p1[1] - p0[1]))
            if got_m != want_m: bad.append('move %s gave %s' % (mv, got_m))
            if not sh or any((sgn(vx), sgn(vy)) != want_a for vx, vy in sh): bad.append('aim %s while moving %s gave %s' % (aim, mv, sh[:2]))
    return 'T01 input: 64 move and aim pairs', bad

def t02():
    m, sym = boot(); bad = []; home = pos(m, sym); d = {}
    for mv in ('R', 'D', 'DR', 'UL'):
        m.poke(sym['pl'], struct.pack('<ii', *home)); m.run(1); p0 = pos(m, sym)
        m.held[0] = {PAD[k] for k in mv}; m.run(20); m.held[0] = set(); p1 = pos(m, sym); m.run(2)
        d[mv] = math.hypot(p1[0] - p0[0], p1[1] - p0[1]) / 256
    if max(d.values()) - min(d.values()) > 1.0: bad.append('speeds differ: %s' % d)
    # walk into the west wall for 3 s: must stop at it, not pass or stick
    m.held[0] = {PAD['L']}; m.run(180); p = pos(m, sym); m.held[0] = {PAD['R']}; m.run(30); q = pos(m, sym); m.held[0] = set()
    if m.peek(sym['cell'] + ((p[1] >> 12) * 48 + (p[0] >> 12)), 1)[0] in (1, 4, 5, 8, 9): bad.append('inside a wall at %s' % (p,))
    if q[0] <= p[0]: bad.append('stuck to the wall')
    return 'T02 physics: equal speeds %.1f px in 20 frames, wall stop and release' % d['R'], bad

def t05():
    runs = [subprocess.run([sys.executable, 'harness/bot.py', '--seed', '7', '--frames', '6000'], capture_output=True, text=True).stdout.strip().splitlines()[-1] for _ in range(2)]
    return 'T05 director: same seed and inputs, same trace', ([] if runs[0] == runs[1] else ['runs differ:\n  %s\n  %s' % tuple(runs)])

def t06():
    out = subprocess.run([sys.executable, 'tools/levels.py'], capture_output=True, text=True)
    return 'T06 progression: every floor finishable without keys (level checker)', ([] if out.returncode == 0 else [out.stdout])

fails = 0
for t in (t01, t02, t05, t06):
    name, bad = t()
    print(('PASS  ' if not bad else 'FAIL  ') + name)
    for b in bad[:6]: print('      ' + b)
    fails += bool(bad)
sys.exit(fails)
