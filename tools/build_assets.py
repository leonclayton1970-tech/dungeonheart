#!/usr/bin/env python3
"""Turn the art sheets into PlayStation texture pages and a frame table.

Every page is 256 texels wide, up to 256 tall, 8 bits a texel with its own 256-colour table (psx-spx, "GPU
Texture Bitmaps"). Output, all under build/:
  pages.bin      every page back to back: 512-byte CLUT then 256*h bytes, described by pages_tab
  assets.h       frame ids (enum), page ids, animation bases
  assets_tab.c   frame table and page table

Sheets that have not arrived yet are replaced by flat stand-ins so the game always builds; stand-ins are
listed on stdout and in build/standins.txt.
"""
import os, sys, json
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cut

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
RAW = os.path.join(ROOT, 'art', 'raw')
# DH_SCALE=3 cuts every picture three times finer for the native build (960 x 720): same sheets, same frame names,
# written to build/native as plain 16-bit pictures instead of PlayStation pages (at 320 x 240 on a modern
# screen the pictures looked coarse).
S = int(os.environ.get('DH_SCALE', '3'))       # 3 is the game as published; 1 packs PlayStation pages, kept for the record
OUT = os.path.join(ROOT, 'build') if S == 1 else os.path.join(ROOT, 'build', 'native')
os.makedirs(OUT, exist_ok=True)

class Page:
    def __init__(self, name, glow=False, slot=None):
        self.name, self.glow, self.slot = name, glow, slot        # slot: first VRAM slot; pages that share one are swapped
        self.frames = []           # (frame name, rgba, ox, oy)
    def add(self, name, rgba, ox, oy):
        self.frames.append((name, rgba, ox, oy))

pages, order, standins = {}, [], []
def page(name, glow=False, slot=None):
    if name not in pages:
        pages[name] = Page(name, glow, slot); order.append(name)
    return pages[name]

def opn(f):
    """Open a raw sheet. ChatGPT returns square sheets at 1254 x 1254 when asked for 1024: bring them to 1024."""
    im = Image.open(os.path.join(RAW, f))
    if im.size[0] == im.size[1] and im.size[0] != 1024:
        im = im.convert('RGB').resize((1024, 1024), Image.LANCZOS)
    return im

def norm_sheet(f, rows, ch, ground):
    """A copy of the sheet in build/norm, square sheets brought to 1024 and, when rows is given, each row of
    pictures moved so it sits in the middle of its grid row (ChatGPT drifts off the row pitch it was asked for)."""
    im = opn(f).convert('RGB')
    out = os.path.join(ROOT, 'build', 'norm'); os.makedirs(out, exist_ok=True); path = os.path.join(out, f)
    if rows:
        a = np.asarray(im).astype(int)
        if ground == 'magenta': fg = ~((a[..., 0] > 180) & (a[..., 2] > 180) & (a[..., 1] < 110))
        else: fg = a.max(axis=2) > 40
        prof = fg.sum(axis=1) >= 3
        bands, start = [], None
        for y, on in enumerate(list(prof) + [False]):
            if on and start is None: start = y
            elif not on and start is not None:
                if bands and start - bands[-1][1] < 8: bands[-1][1] = y
                else: bands.append([start, y])
                start = None
        bands = [b for b in bands if b[1] - b[0] >= 12]
        if len(bands) == rows:
            canvas = np.zeros_like(np.asarray(im)); canvas[...] = (255, 0, 255) if ground == 'magenta' else (0, 0, 0)
            src = np.asarray(im)
            for r, (y0, y1) in enumerate(bands):
                h = min(y1 - y0, ch); top = r * ch + (ch - h) // 2
                canvas[top:top + h] = src[y0:y0 + h]
            im = Image.fromarray(canvas)
        else:
            print('  note: %s has %d picture rows, expected %d; left on its own grid' % (f, len(bands), rows))
    im.save(path)
    return path

def have(f):
    return os.path.exists(os.path.join(RAW, f))

def standin(w, h, rgb):
    a = np.zeros((h, w, 4), np.uint8); a[..., :3] = rgb; a[..., 3] = 255
    a[0, :, :3] = a[-1, :, :3] = a[:, 0, :3] = a[:, -1, :3] = (255, 255, 255)
    return a

# Play test, 20 Dec 2026: the characters looked too big for the floor, which made the rooms feel small.
# The Warden was drawn 34 px tall on 16 px tiles (LLD p.7 asks for 27 to 31 visible). CHAR_SCALE
# shrinks the Warden and the 21 regular enemies; bosses, nests, pickups and effects keep their size. At 0.7 he
# stands 24 px, a square and a half; 0.47 is one square, where the faces are lost. DH_CHAR_SCALE overrides it.
CHAR_SCALE = float(os.environ.get('DH_CHAR_SCALE', '0.7'))
# Play test of the native build, 20 Dec 2026: the bones left by a kill still had the old, larger size, so every
# picture on every level was checked. Every picture was laid beside the
# Warden and its own monster at true size. What the Warden or a regular enemy throws, leaves or rises from shrinks
# with them (it had kept the size cut for the old, larger figures):
#   FX rows 0 to 6   the Warden's and Ash's bolts and the burst where a shot lands (a burst was wider than a skeleton)
#   FY row 0         enemy arrows and bolts (an arrow was longer than its archer is tall)
#   FY row 1         the green fire a monster rises from (it stood taller than the monster)
#   FY row 2         the burst of bones every kill throws
#   FY row 5         the flare where a shield turns a shot
#   G02 row 1, 6 7   the Crypt's corpse marker, taken to 0.55: at 0.7 it was still 25 px wide beside a 13 px skeleton
#   RT cells 6 7     the mound a Root Stalker travels as
#   FB FD TS TV HB   fireballs, teeth and heart bolts; WF row 1, the water bolt and its splash
# What keeps its size, because play is worked out in pixels and these show where something is: nests (they block
# three squares), pickups (one square), bosses and their pieces, ground hazards (drawn to the circle that hurts),
# the warning ring, the pulse ring, explosions of nests and barrels.
def with_chars(prefix, r, c):
    """The factor a picture outside the character sheets is cut at: CHAR_SCALE if it goes with them, 1 if not."""
    if prefix == 'G02' and r == 1 and c in (6, 7): return 0.55 * CHAR_SCALE / 0.7
    if (prefix == 'FX' and r <= 6) or (prefix == 'FY' and r in (0, 1, 2, 5)) or (prefix == 'RT' and c in (6, 7)) or (prefix == 'WF' and r == 1) \
       or prefix in ('FB', 'FD', 'TS', 'TV', 'HB'): return CHAR_SCALE
    return 1.0

def add_grid(pg, prefix, f, cols, rows, cw, ch, scale, anchor='feet', ground='magenta', names=None,
             only=None, fallback=(24, 32, (200, 60, 60)), thresh=0.5, x0=0, y0=0, regrid=False):
    """Cut a grid sheet. Frames are named prefix_r_c (or names[(r, c)]). anchor 'feet': the origin is the bottom
    centre of the cell's figure baseline (cell centre x, lowest figure row of the whole row of cells);
    'centre': the origin is the cell centre."""
    if prefix.startswith('HERO') or (len(prefix) == 3 and prefix[0] == 'E' and prefix[1:].isdigit()): scale = scale * CHAR_SCALE
    scale = scale0 = scale * S
    if not have(f):
        standins.append(f)
        fw, fh, col = fallback
        for r in range(rows):
            for c in range(cols):
                if only and (r, c) not in only: continue
                n = names.get((r, c)) if names else '%s_%d_%d' % (prefix, r, c)
                if n: pg.add(n, standin(fw, fh, col), fw // 2, fh - 2 if anchor == 'feet' else fh // 2)
        return
    got = {(r, c): cell for r, c, cell in cut.cells(norm_sheet(f, rows, ch, ground) if regrid else norm_sheet(f, 0, ch, ground), cols, rows, cw, ch, ground, x0, y0)}
    for r in range(rows):
        base = 0
        for c in range(cols):
            b = cut.bbox(got[(r, c)])
            if b: base = max(base, b[3])
        for c in range(cols):
            if only and (r, c) not in only: continue
            n = names.get((r, c)) if names else '%s_%d_%d' % (prefix, r, c)
            if not n: continue
            cell = got[(r, c)]
            b = cut.bbox(cell)
            if not b:
                pg.add(n, np.zeros((1, 1, 4), np.uint8), 0, 0); continue
            scale = scale0 * with_chars(prefix, r, c)
            small = cut.shrink(cell, scale, thresh)
            sb = cut.bbox(small)
            if not sb:
                pg.add(n, np.zeros((1, 1, 4), np.uint8), 0, 0); continue
            crop = small[sb[1]:sb[3], sb[0]:sb[2]]
            ax = cw * scale / 2.0
            ay = base * scale if anchor == 'feet' else ch * scale / 2.0
            pg.add(n, crop, int(round(ax - sb[0])), int(round(ay - sb[1])))

# ---- Reading the room (play test, 19 Dec 2026: the contrast between the floor and the wall was too low).
# ChatGPT drew each world's floor and walls from one stone, as its prompt asked, so they came back within a few
# points of each other in brightness. The sheets are kept and graded here: floors go darker and calmer, wall
# faces lighter and a little off the floor's hue, and the wall tops next to a room become a lit cap with a pale
# rim on every edge that meets floor (tiles 64 to 95, picked in src/map.c). Figures are mean brightness, 0 to 255.
#        floor, face, cap,  floor tint,          wall tint
GRADE = {1: (55, 114, 88, (0.95, 0.98, 1.06), (1.08, 1.00, 0.88)),
         2: (80, 168, 128, (0.90, 0.96, 1.12), (1.05, 1.02, 0.95)),
         3: (40, 100, 78, (1.00, 1.00, 1.00), (1.00, 1.00, 1.00)),
         4: (82, 165, 128, (0.92, 1.00, 1.02), (1.05, 1.00, 0.90)),
         5: (40, 98, 76, (1.00, 1.00, 1.00), (1.10, 1.00, 0.85)),
         6: (27, 88, 68, (1.00, 1.00, 1.00), (1.00, 0.97, 0.97)),
         7: (20, 80, 62, (1.00, 1.00, 1.00), (1.10, 0.96, 0.85))}
LEAVE = {4: (60, 61, 62, 63), 5: (46, 47, 60, 61, 62, 63), 6: (60, 61), 7: (60, 61)}     # water, lava, belts, warning tiles

def lum(a): return a[..., 0] * 0.299 + a[..., 1] * 0.587 + a[..., 2] * 0.114

def to_target(ref, target, tint):
    """A curve that brings the mean brightness of ref to target and leans it toward tint. Darkening is a plain
    gain; lightening is a gamma, which lifts shadows more than highlights so trim and torches do not burn out."""
    m = lum(ref).mean()
    t = np.array(tint, float)
    if target <= m:
        g = target / max(m, 1e-3)
        return lambda a: np.clip(a * g * t, 0, 255)
    lo, hi = 0.15, 1.0
    for _ in range(30):
        g = (lo + hi) / 2
        if lum(np.clip(255.0 * (ref / 255.0) ** g * t, 0, 255)).mean() > target: lo = g
        else: hi = g
    return lambda a: np.clip(255.0 * (a / 255.0) ** g * t, 0, 255)

def calm(a, contrast, sat):
    """Pull a tile toward its own mean colour (less contrast) and toward grey (less colour)."""
    mu = a.reshape(-1, 3).mean(axis=0)
    a = mu + (a - mu) * contrast
    l = lum(a)[..., None]
    return np.clip(l + (a - l) * sat, 0, 255)

obst_missing = []
def add_tiles(pg, prefix, f, cols, rows, cw, ch, size=16, fallback=None, world=1):
    size = size * S
    if not have(f):
        standins.append(f)
        rng = np.random.RandomState(7)
        for r in range(rows + 4):
            for c in range(cols):
                base = fallback(min(r, rows - 1) if r < rows else 3, c) if fallback else (70, 70, 80)
                a = np.zeros((size, size, 4), np.uint8)
                a[..., :3] = np.clip(np.array(base)[None, None, :] + rng.randint(-8, 8, (size, size, 1)), 0, 255)
                a[..., 3] = 255
                a[0, :, :3] = a[0, :, :3] * 0.7; a[:, 0, :3] = a[:, 0, :3] * 0.7
                pg.add('%s_%d_%d' % (prefix, r, c), a, 0, 0)
        return
    im = opn(f).convert('RGB')
    T = {}
    for r in range(rows):
        for c in range(cols):
            T[r * 8 + c] = np.asarray(im.crop((c * cw, r * ch, (c + 1) * cw, (r + 1) * ch)).resize((size, size), Image.BOX)).astype(float)
    ft, wt, ct, ftint, wtint = GRADE[world]
    floor_ref = np.concatenate([T[i] for i in range(8)])
    face_ref = np.concatenate([T[i] for i in (8, 9, 10, 16, 17, 18)])
    fcurve = to_target(floor_ref, ft, ftint)
    wcurve = to_target(face_ref, wt, wtint)
    ccurve = to_target(T[24], ct, wtint)
    # how floor-like a pixel is, from the spread of the plain floor tiles' colours: 1 inside it, 0 well outside
    fp = floor_ref.reshape(-1, 3); mu = fp.mean(axis=0); inv = np.linalg.inv(np.cov(fp.T) + np.eye(3) * 4.0)
    def floorish(a):
        d = a - mu; m = np.sqrt(np.einsum('...i,ij,...j->...', d, inv, d))
        return np.clip((4.0 - m) / 1.5, 0, 1)[..., None]
    leave = LEAVE.get(world, ())
    out = {}
    for i, a in T.items():
        r = i // 8
        if i in leave or i in (24, 25, 26, 27, 28, 29, 30, 31): b = a          # the dark wall interior is tinted by the game
        elif r in (0, 7): b = calm(fcurve(a), 0.8, 0.85)
        elif r in (1, 2) or 32 <= i <= 37:
            b = wcurve(a)
            if r == 2: b[-2 * S:] *= 0.55; b[-3 * S:-2 * S] *= 0.8                             # a dark foot where the wall meets the floor
        else:                                                                   # stairs, runes, hazards, obstacles: only their floor goes dark
            w = floorish(a) * (0.5 if 40 <= i <= 43 else 1.0)                 # traps and plates stay a shade lighter than the floor: seen as plates
            b = a * (1 - w) + calm(fcurve(a), 0.8, 0.85) * w
        out[i] = b
    # Obstacles: ChatGPT's cut-outs (art/prompts/set10.txt) set on this world's floor with a dark line round them and
    # a shadow to the lower right, in place of the first sheets' obstacles, which were drawn on floor-coloured ground.
    of, orow = ('dh_obstacles_a.png', world - 1) if world <= 4 else ('dh_obstacles_b.png', world - 5)
    if have(of):
        for r, c, cell in cut.cells(os.path.join(RAW, of), 8, 1, 192, 256, y0=orow * 256):
            bb = cut.bbox(cell)
            if not bb: continue
            crop = cell[bb[1]:bb[3], bb[0]:bb[2]]
            small = cut.shrink(crop, min(14.0 * S / crop.shape[1], 14.0 * S / crop.shape[0]), 0.5)
            sb = cut.bbox(small)
            if not sb: continue
            small = small[sb[1]:sb[3], sb[0]:sb[2]]; h, w = small.shape[:2]
            al = np.zeros((size + 2 * S, size + 2 * S), bool); x0 = S + (size - w) // 2; y0 = S + size - S - h
            al[y0:y0 + h, x0:x0 + w] = small[..., 3] > 0
            edge = al.copy()
            for _ in range(S):                                                  # a dark line S pixels thick
                e = edge.copy()
                e[1:, :] |= edge[:-1, :]; e[:-1, :] |= edge[1:, :]; e[:, 1:] |= edge[:, :-1]; e[:, :-1] |= edge[:, 1:]
                edge = e
            solid = al | edge
            shade = np.zeros_like(al)
            for dy in range(1, S + 1):                                          # shadow to the lower right
                for dx in range(dy, 2 * dy + 1): shade[dy:, dx:] |= solid[:-dy, :-dx]
            al, edge, shade = al[S:-S, S:-S], edge[S:-S, S:-S], shade[S:-S, S:-S]
            b = out[0].copy()
            b[shade] *= 0.5
            b[edge] = (12, 9, 14)
            rgb = np.zeros((size, size, 3)); rgb[y0 - S:y0 - S + h, x0 - S:x0 - S + w] = small[..., :3]
            b[al] = rgb[al]
            out[48 + c] = b
    elif world not in obst_missing:
        obst_missing.append(world)
    # wall caps: tile 64 + bits, bit 0 floor to the west, 1 east, 2 north, 3 north-west corner only, 4 north-east corner only
    cap = ccurve(T[24]); face = wcurve(face_ref)
    hi = np.percentile(face.reshape(-1, 3), 92, axis=0)
    rim = np.clip(hi * 1.25 + 18, 0, 255); rim2 = rim * 0.55 + cap.reshape(-1, 3).mean(axis=0) * 0.45
    for bits in range(32):
        b = cap.copy()
        if bits & 1: b[:, S:2 * S] = rim2; b[:, :S] = rim
        if bits & 2: b[:, -2 * S:-S] = rim2; b[:, -S:] = rim
        if bits & 4: b[S:2 * S, :] = rim2; b[:S, :] = rim
        if bits & 4 and bits & 1: b[S:2 * S, S:2 * S] = rim2; b[S:2 * S, :S] = rim; b[:S, S:2 * S] = rim
        if bits & 4 and bits & 2: b[S:2 * S, -2 * S:-S] = rim2; b[S:2 * S, -S:] = rim; b[:S, -2 * S:-S] = rim
        if bits & 8 and not bits & 5: b[:2 * S, :2 * S] = rim2; b[:S, :S] = rim
        if bits & 16 and not bits & 6: b[:2 * S, -2 * S:] = rim2; b[:S, -S:] = rim
        out[64 + bits] = b
    proof = Image.new('RGB', (8 * size, 12 * size))                           # the graded sheet, to look at: build/norm/tiles_wN.png
    for i in sorted(out):
        a = np.dstack((np.clip(out[i], 0, 255).astype(np.uint8), np.full((size, size), 255, np.uint8)))
        pg.add('%s_%d_%d' % (prefix, i // 8, i % 8), a, 0, 0)
        proof.paste(Image.fromarray(a[..., :3]), ((i % 8) * size, (i // 8) * size))
    os.makedirs(os.path.join(ROOT, 'build', 'norm'), exist_ok=True)
    proof.resize((8 * size * 4 // S, 12 * size * 4 // S), Image.NEAREST).save(os.path.join(ROOT, 'build', 'norm', ('tiles_w%d.png' if S == 1 else 'tiles_w%d_native.png') % world))

# ----------------------------------------------------------------------------------------------- content
HS = 40.0 / 256.0                      # hero: 256-pixel cells become 40 (LLD p.7: 32 x 40 cell)
hero = page('HERO', slot=0)
add_grid(hero, 'HERO_W', 'dh_aldren_walk.png', 8, 4, 192, 256, HS, fallback=(20, 34, (200, 120, 40)))
add_grid(hero, 'HERO_A', 'dh_aldren_actions.png', 8, 4, 192, 256, HS, fallback=(20, 34, (220, 150, 60)))

ES = 30.0 / 192.0                      # regular enemies: 192-pixel cells become 30
en1 = page('EN1', slot=1)
for key, f, col in (('E01', 'dh_e01_bone_runner.png', (220, 220, 200)), ('E02', 'dh_e02_crypt_archer.png', (160, 60, 60)),
                    ('E03', 'dh_e03_iron_revenant.png', (60, 60, 70))):
    add_grid(en1, key, f, 8, 5, 192, 192, ES, fallback=(20, 26, col))
add_grid(en1, 'E04', 'dh_e04_rat_g01_ossuary.png', 8, 3, 192, 192, 22.0 / 192.0, fallback=(14, 10, (120, 120, 120)))
# y0 was 384 until 19 Dec 2026: that cut the rat's third row, so the live Ossuary was a giant rat's back and the
# destroyed one was the intact pot of skulls (seen in play as a large sprite left after a kill)
add_grid(en1, 'G01', 'dh_e04_rat_g01_ossuary.png', 8, 2, 192, 192, 48.0 / 192.0, y0=576, fallback=(40, 36, (200, 200, 160)))

tiles = page('TILES', slot=3)
def tile_fallback(r, c):
    return [(72, 74, 86), (96, 96, 110), (80, 80, 94), (40, 40, 50), (120, 90, 40), (110, 60, 60), (100, 80, 50), (76, 70, 80)][r]
add_tiles(tiles, 'T', 'dh_tiles_w1.png', 8, 8, 128, 128, fallback=tile_fallback, world=1)

ui = page('UI', slot=4)
add_grid(ui, 'PK', 'dh_pickups.png', 8, 4, 128, 128, 16.0 / 128.0 * 1.15, anchor='centre', regrid=True, fallback=(12, 12, (240, 200, 60)))

fx = page('FX', glow=True, slot=5)
add_grid(fx, 'FX', 'dh_fx.png', 8, 8, 128, 128, 24.0 / 128.0, anchor='centre', ground='black', fallback=(8, 8, (255, 200, 80)), thresh=0.12, regrid=True)
add_grid(fx, 'FY', 'dh_fx2.png', 8, 8, 128, 128, 32.0 / 128.0, anchor='centre', ground='black', fallback=(10, 10, (120, 255, 120)), thresh=0.12, regrid=True)

boss = page('BOSS', slot=6)
add_grid(boss, 'B01', 'dh_b01_gatewarden.png', 6, 4, 256, 256, 80.0 / 256.0, fallback=(56, 70, (150, 110, 70)))

# ---- World 2, The Hollow Crypts (LLD p.8 to p.13): its tiles take the tile slot, its boss the boss slots,
# its creatures borrow the boss slots on the scrolling floors (no boss there), and the King's skulls and bone wall
# take the tenth slot. EN2 is marked glow so the Wraith can be drawn see-through.
tiles2 = page('TILES2', slot=3)
def tile2_fallback(r, c):
    return [(90, 92, 110), (120, 120, 140), (100, 100, 120), (30, 30, 60), (100, 110, 120), (60, 110, 110), (110, 110, 120), (60, 60, 100)][r]
add_tiles(tiles2, 'U', 'dh_tiles_w2.png', 8, 8, 128, 128, fallback=tile2_fallback, world=2)
en2 = page('EN2', glow=True, slot=6)
add_grid(en2, 'E05', 'dh_e05_wraith.png', 8, 5, 192, 192, ES, fallback=(20, 28, (60, 200, 200)))
add_grid(en2, 'E06', 'dh_e06_ossuary_priest.png', 8, 5, 192, 192, ES, fallback=(20, 28, (150, 60, 200)))
add_grid(en2, 'G02', 'dh_w2_pieces.png', 8, 2, 192, 192, 48.0 / 180.0, fallback=(40, 44, (60, 180, 180)))
b2p = page('B2P', slot=9)
add_grid(b2p, 'SK', 'dh_w2_pieces.png', 8, 1, 192, 192, 22.0 / 110.0, y0=384, fallback=(14, 14, (230, 230, 255)))
add_grid(b2p, 'BW', 'dh_w2_pieces.png', 8, 1, 192, 192, 36.0 / 150.0, y0=576, fallback=(34, 34, (230, 230, 210)))
boss2 = page('BOSS2', slot=6)
add_grid(boss2, 'B02', 'dh_b02_ossuary_king.png', 6, 4, 256, 256, 84.0 / 256.0, fallback=(56, 76, (150, 80, 200)))

# ---- World 3, The Fungal Kingdom (LLD p.9 to p.13). Sporelings, roots and mounds are wanted on the boss floor
# too, so they take the tenth slot; the Spitter, Stalker and Spore Nest borrow the boss slots between bosses.
tiles3 = page('TILES3', slot=3)
def tile3_fallback(r, c):
    return [(70, 80, 50), (90, 80, 60), (80, 70, 50), (40, 50, 30), (110, 90, 50), (150, 140, 40), (110, 80, 120), (90, 70, 110)][r]
add_tiles(tiles3, 'V', 'dh_tiles_w3.png', 8, 8, 128, 128, fallback=tile3_fallback, world=3)
w3p = page('W3P', slot=9)
add_grid(w3p, 'E07', 'dh_e07_sporeling.png', 8, 5, 192, 192, 24.0 / 150.0, fallback=(14, 14, (240, 140, 40)))
add_grid(w3p, 'RT', 'dh_w3_pieces.png', 8, 1, 192, 192, 30.0 / 170.0, y0=384, fallback=(14, 28, (110, 80, 40)))
en3 = page('EN3', slot=6)
add_grid(en3, 'E08', 'dh_e08_mycelial_spitter.png', 8, 5, 192, 192, ES, fallback=(20, 26, (80, 170, 60)))
add_grid(en3, 'E09', 'dh_e09_root_stalker.png', 8, 5, 192, 192, 36.0 / 192.0, fallback=(22, 32, (100, 70, 40)))
add_grid(en3, 'G03', 'dh_w3_pieces.png', 8, 2, 192, 192, 48.0 / 180.0, fallback=(40, 40, (150, 150, 60)))
boss3 = page('BOSS3', slot=6)
add_grid(boss3, 'B03', 'dh_b03_mycelial_queen.png', 6, 4, 256, 256, 88.0 / 256.0, fallback=(70, 80, (150, 90, 170)))

# ---- World 4, The Drowned Temple (LLD p.9 to p.13). The temple uses none of the keep's four creatures, so the
# Drowned Knight, Siren and Tide Idol take their two slots; the eel, the water effects, the tide plate and the
# sweep wave are wanted on the boss floor too, so they take the tenth; the Wraith comes back on the crypt's page.
tiles4 = page('TILES4', slot=3)
def tile4_fallback(r, c):
    if r == 7 and c >= 4: return (40, 150, 170) if c < 6 else (20, 40, 90)
    return [(170, 150, 110), (150, 130, 100), (140, 120, 90), (30, 40, 70), (110, 120, 90), (60, 150, 160), (150, 130, 110), (80, 110, 170)][r]
add_tiles(tiles4, 'W', 'dh_tiles_w4.png', 8, 8, 128, 128, fallback=tile4_fallback, world=4)
w4p = page('W4P', slot=9)
add_grid(w4p, 'E12', 'dh_e12_abyssal_eel.png', 8, 3, 192, 192, 30.0 / 170.0, fallback=(26, 12, (60, 90, 220)))
add_grid(w4p, 'WF', 'dh_e12_abyssal_eel.png', 8, 2, 192, 192, 30.0 / 150.0, anchor='centre', y0=576, fallback=(16, 16, (120, 220, 230)))
add_grid(w4p, 'SW', 'dh_w4_pieces.png', 8, 1, 192, 192, 18.0 / 150.0, anchor='centre', y0=384, fallback=(14, 14, (90, 160, 200)))
add_grid(w4p, 'WV', 'dh_w4_pieces.png', 4, 1, 192, 192, 48.0 / 180.0, anchor='centre', y0=576, fallback=(44, 14, (230, 240, 250)))
en4 = page('EN4', slot=1)
add_grid(en4, 'E10', 'dh_e10_drowned_knight.png', 8, 5, 192, 192, ES, fallback=(20, 28, (60, 140, 140)))
add_grid(en4, 'E11', 'dh_e11_siren.png', 8, 5, 192, 192, ES, fallback=(18, 28, (170, 230, 220)))
add_grid(en4, 'G04', 'dh_w4_pieces.png', 8, 2, 192, 192, 48.0 / 180.0, fallback=(40, 40, (60, 90, 170)))
boss4 = page('BOSS4', slot=6)
add_grid(boss4, 'B04', 'dh_b04_drowned_leviathan.png', 6, 4, 256, 256, 72.0 / 256.0, fallback=(60, 60, (40, 90, 130)))

def quarter_turn(src, x0, y0, n, cw, ch, out):
    """A shot drawn flying right, turned to fly down as well (the console draws sprites mirrored, never rotated).
    Cuts n cells from one row of src and writes them, each turned a quarter clockwise, as art/raw/<out>."""
    if not have(src): return
    im = Image.open(os.path.join(RAW, src)).convert('RGB')
    sheet = Image.new('RGB', (n * cw, ch), (255, 0, 255))
    for i in range(n): sheet.paste(im.crop((x0 + i * cw, y0, x0 + (i + 1) * cw, y0 + ch)).rotate(-90), (i * cw, 0))
    sheet.save(os.path.join(RAW, out))

# ---- World 5, The Infernal Forge (LLD p.9 to p.14). The Revenant comes back, so the keep's creatures stay where
# they are; the Golem, Witch and Forge Gate borrow the boss slots between bosses; the Imp, the flame pillar, the
# fireball and the lava burst are wanted on the boss floor too, so they take the tenth.
tiles5 = page('TILES5', slot=3)
def tile5_fallback(r, c):
    if r == 5 and c >= 6: return (250, 130, 20)
    if r == 7 and c >= 4: return (90, 90, 40) if c < 6 else (70, 70, 110)
    return [(70, 60, 60), (60, 50, 50), (55, 45, 45), (25, 20, 20), (110, 80, 50), (160, 80, 30), (120, 100, 80), (150, 100, 50)][r]
add_tiles(tiles5, 'X', 'dh_tiles_w5.png', 8, 8, 128, 128, fallback=tile5_fallback, world=5)
w5p = page('W5P', slot=9)
add_grid(w5p, 'E13', 'dh_e13_forge_imp.png', 8, 5, 192, 192, 26.0 / 150.0, fallback=(14, 18, (220, 60, 40)))
add_grid(w5p, 'FP', 'dh_w5_pieces.png', 6, 1, 192, 192, 30.0 / 170.0, y0=384, fallback=(14, 28, (250, 150, 40)))
add_grid(w5p, 'FB', 'dh_w5_pieces.png', 8, 1, 192, 192, 0.2, anchor='centre', y0=576, fallback=(10, 10, (255, 180, 60)))
quarter_turn('dh_w5_pieces.png', 0, 576, 4, 192, 192, 'derived_w5_fireball_down.png')
add_grid(w5p, 'FD', 'derived_w5_fireball_down.png', 4, 1, 192, 192, 0.2, anchor='centre', fallback=(10, 10, (255, 180, 60)))
add_grid(w5p, 'LB', 'dh_w5_pieces.png', 6, 1, 192, 192, 30.0 / 150.0, y0=768, fallback=(24, 16, (255, 120, 20)))
en5 = page('EN5', slot=6)
add_grid(en5, 'E14', 'dh_e14_molten_golem.png', 8, 5, 192, 192, 44.0 / 192.0, fallback=(34, 40, (60, 40, 40)))
add_grid(en5, 'E15', 'dh_e15_cinder_witch.png', 8, 5, 192, 192, ES, fallback=(18, 28, (90, 80, 80)))
add_grid(en5, 'G05', 'dh_w5_pieces.png', 8, 2, 192, 192, 48.0 / 180.0, fallback=(40, 40, (120, 70, 40)))
boss5 = page('BOSS5', slot=6)
add_grid(boss5, 'B05', 'dh_b05_furnace_tyrant.png', 6, 4, 256, 256, 88.0 / 256.0, fallback=(70, 84, (160, 70, 30)))

# ---- World 6, The Living Labyrinth (LLD p.10 to p.14). The Weeper, the acid, the tooth and the tendril are wanted
# on the Maw's floor as well, so they take the tenth slot; Crawler, Hound, Sentinel and Vein Node borrow the boss slots.
tiles6 = page('TILES6', slot=3)
def tile6_fallback(r, c):
    if r == 7 and c >= 4: return (150, 60, 70) if c < 6 else (120, 110, 100)
    return [(80, 50, 60), (70, 40, 50), (60, 35, 45), (30, 15, 25), (110, 80, 80), (90, 120, 50), (130, 110, 100), (140, 90, 90)][r]
add_tiles(tiles6, 'Y', 'dh_tiles_w6.png', 8, 8, 128, 128, fallback=tile6_fallback, world=6)
w6p = page('W6P', slot=9)
add_grid(w6p, 'E18', 'dh_e18_flesh_weeper.png', 8, 5, 192, 192, 36.0 / 165.0, fallback=(22, 28, (150, 110, 100)))
add_grid(w6p, 'AC', 'dh_w6_pieces.png', 6, 1, 192, 192, 28.0 / 150.0, anchor='centre', y0=576, fallback=(24, 16, (120, 200, 60)))
add_grid(w6p, 'TS', 'dh_w6_pieces.png', 2, 1, 192, 192, 0.2, anchor='centre', x0=1152, y0=576, fallback=(8, 8, (240, 230, 200)))
quarter_turn('dh_w6_pieces.png', 1152, 576, 2, 192, 192, 'derived_w6_tooth_down.png')
add_grid(w6p, 'TV', 'derived_w6_tooth_down.png', 2, 1, 192, 192, 0.2, anchor='centre', fallback=(8, 8, (240, 230, 200)))
add_grid(w6p, 'TD', 'dh_w6_pieces.png', 6, 1, 192, 192, 32.0 / 170.0, y0=768, fallback=(16, 30, (170, 60, 80)))
en6 = page('EN6', slot=6)
add_grid(en6, 'E16', 'dh_e16_vein_crawler.png', 8, 5, 192, 192, 30.0 / 170.0, fallback=(22, 12, (190, 50, 60)))
add_grid(en6, 'E20', 'dh_e20_blood_hound.png', 8, 5, 192, 192, 36.0 / 170.0, fallback=(26, 18, (130, 30, 40)))
add_grid(en6, 'E17', 'dh_w6_pieces.png', 8, 1, 192, 192, 44.0 / 180.0, y0=384, fallback=(36, 36, (220, 210, 190)))
add_grid(en6, 'G06', 'dh_w6_pieces.png', 8, 2, 192, 192, 48.0 / 180.0, fallback=(40, 40, (150, 40, 70)))
# The two last bosses are too big for the three boss slots: rows 1 and 2 of each sheet go there, rows 3 and 4 where
# the keep's creatures sit (slots 1 and 2), which those floors never use.
TOP = {(r, c) for r in (0, 1) for c in range(6)}
BOTTOM = {(2, c) for c in range(6)} | {(3, 1), (3, 4)}                         # two frames of the death are kept, three dropped: there is room for eight
boss6 = page('BOSS6', slot=6)
add_grid(boss6, 'B06', 'dh_b06_maw_of_vhal_kor.png', 6, 4, 256, 256, 116.0 / 250.0, only=TOP, fallback=(110, 70, (150, 50, 70)))
boss6b = page('BOSS6B', slot=1)
add_grid(boss6b, 'B06', 'dh_b06_maw_of_vhal_kor.png', 6, 4, 256, 256, 116.0 / 250.0, only=BOTTOM, fallback=(110, 70, (150, 50, 70)))

# ---- World 7, The Dungeonheart (LLD p.10 to p.14). Crawler, Hound and Vein Node come back on the labyrinth's page.
tiles7 = page('TILES7', slot=3)
def tile7_fallback(r, c):
    return [(70, 30, 40), (60, 25, 35), (50, 20, 30), (25, 10, 15), (110, 80, 80), (200, 220, 240), (130, 110, 100), (120, 60, 70)][r]
add_tiles(tiles7, 'Z', 'dh_tiles_w7.png', 8, 8, 128, 128, fallback=tile7_fallback, world=7)
w7p = page('W7P', slot=9)
add_grid(w7p, 'E19', 'dh_e19_heart_seraph.png', 8, 5, 192, 192, 36.0 / 170.0, fallback=(28, 28, (230, 220, 200)))
add_grid(w7p, 'HB', 'dh_w7_pieces.png', 2, 1, 192, 192, 0.2, anchor='centre', x0=1152, y0=192, fallback=(8, 8, (255, 90, 90)))
en7 = page('EN7', slot=1)                                                       # where the keep's creatures sit: World 7 has none of them
add_grid(en7, 'E21', 'dh_e21_sealbreaker.png', 8, 5, 192, 192, 44.0 / 175.0, fallback=(30, 36, (220, 210, 190)))
add_grid(en7, 'G07', 'dh_w7_pieces.png', 8, 2, 192, 192, 48.0 / 180.0, only={(0, c) for c in range(8)} | {(1, c) for c in range(6)}, fallback=(40, 40, (220, 200, 190)))
boss7 = page('BOSS7', slot=6)
add_grid(boss7, 'B07', 'dh_b07_vhal_kor.png', 6, 4, 256, 256, 112.0 / 250.0, only=TOP, fallback=(108, 96, (180, 30, 50)))
boss7b = page('BOSS7B', slot=1)
add_grid(boss7b, 'B07', 'dh_b07_vhal_kor.png', 6, 4, 256, 256, 112.0 / 250.0, only=BOTTOM, fallback=(108, 96, (180, 30, 50)))
# arteries and shock bursts are seen only in his arena, so they ride with him and leave the Seraph's page to the Seraph
add_grid(boss7b, 'AR', 'dh_w7_pieces.png', 6, 1, 192, 192, 30.0 / 170.0, y0=384, fallback=(16, 26, (200, 40, 60)))
add_grid(boss7b, 'SL', 'dh_w7_pieces.png', 6, 1, 192, 192, 30.0 / 170.0, y0=576, fallback=(16, 26, (240, 240, 255)))

# title picture: 320 x 240 in six 160 x 80 strips over two pages
if have('dh_title.png'):
    tp = np.asarray(Image.open(os.path.join(RAW, 'dh_title.png')).convert('RGB').resize((320 * S, 240 * S), Image.LANCZOS))
else:
    tp = np.zeros((240 * S, 320 * S, 3), np.uint8); tp[...] = (16, 12, 20); standins.append('dh_title.png')
for side, name in ((0, 'TITLE_A'), (1, 'TITLE_B')):
    pgt = page(name, slot=6 + side)
    for k in range(3):
        a = np.zeros((80 * S, 160 * S, 4), np.uint8); a[..., :3] = tp[k * 80 * S:(k + 1) * 80 * S, side * 160 * S:(side + 1) * 160 * S]; a[..., 3] = 255
        pgt.frames.append(('TITLE_%d_%d' % (side, k), a, 0, 0))

# font: the 5x7 face from AIRA's own library, drawn on 8x8 cells in white
sys.path.insert(0, os.path.expanduser('~/aira/tools'))
try:
    import airalib
    FONT = airalib.FONT
except Exception:
    FONT = {}
font = page('UI', slot=4)
CHARS = " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ"
for i, chx in enumerate(CHARS):
    a = np.zeros((8, 8, 4), np.uint8)
    g = FONT.get(chx)
    if g:
        for y, row in enumerate(g[:8]):
            bits = row if isinstance(row, str) else format(row, '05b')
            for x, b in enumerate(bits[:8]):
                if b not in ('0', '.', ' '):
                    a[y, x] = (255, 255, 255, 255)
    else:
        if chx != ' ': a[1:7, 1:6] = (255, 255, 255, 255)
    font.frames.append(('CH_%d' % i, np.repeat(np.repeat(a, S, axis=0), S, axis=1), 0, 0))

# ------------------------------------------------------------------------------------------------ native output
def write_native():
    """build/native: art.bin (every frame as 16-bit 5-6-5, 0 = see-through, back to back by page), assets.h with the
    same frame and page names as the PlayStation build, assets_tab.c with where each frame lies. The core maps
    art.bin from the file the menu hands it (dungeonheart.dh) and checks its stamp against the one compiled in."""
    import zlib, struct
    blob, rows, enum, prow = bytearray(), [], [], []
    for pi, name in enumerate(order):
        pg = pages[name]; start = len(blob)
        for fname, rgba, ox, oy in pg.frames:
            h, w = rgba.shape[:2]
            r, g, b = (rgba[..., k].astype(np.uint16) for k in range(3))
            v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
            v[v == 0] = 0x0020                                  # true black is kept for see-through
            v[rgba[..., 3] == 0] = 0
            enum.append(fname); rows.append((len(blob) // 2, w, h, ox, oy, pi, 1 if pg.glow else 0))
            blob += v.astype('<u2').tobytes()
        prow.append((name, start, len(blob) - start))
        print('%-7s %3d frames, %5.1f MB' % (name, len(pg.frames), (len(blob) - start) / 1e6))
    stamp = zlib.crc32(bytes(blob)) & 0xFFFFFFFF
    with open(os.path.join(OUT, 'art.bin'), 'wb') as f:
        f.write(b'DHART01\0' + struct.pack('<II', stamp, len(blob))); f.write(blob)
    with open(os.path.join(OUT, 'assets.h'), 'w') as f:
        f.write('// generated by tools/build_assets.py with DH_SCALE=%d\n#ifndef ASSETS_H\n#define ASSETS_H\n' % S)
        f.write('enum {\n' + ''.join('  F_%s,\n' % n for n in enum) + '  F_COUNT\n};\n')
        f.write('#define PAGE_COUNT %d\n#define ART_SCALE %d\n' % (len(prow), S))
        for i, (name, a, n) in enumerate(prow): f.write('#define PAGE_%s %d\n#define PAGES_%s 1\n' % (name, i, name))
        f.write('typedef struct { unsigned int off; unsigned short w, h; short ox, oy; unsigned char page, glow; } Frame;   // off in 16-bit words\n')
        f.write('extern const Frame frames[F_COUNT];\nextern const unsigned int page_start[PAGE_COUNT], page_bytes[PAGE_COUNT], art_stamp, art_bytes;\n#endif\n')
    with open(os.path.join(OUT, 'assets_tab.c'), 'w') as f:
        f.write('#include "assets.h"\nconst Frame frames[F_COUNT] = {\n' + ''.join('  {%d,%d,%d,%d,%d,%d,%d},\n' % r for r in rows) + '};\n')
        f.write('const unsigned int page_start[PAGE_COUNT] = {%s};\n' % ','.join(str(p[1]) for p in prow))
        f.write('const unsigned int page_bytes[PAGE_COUNT] = {%s};\n' % ','.join(str(p[2]) for p in prow))
        f.write('const unsigned int art_stamp = 0x%08Xu, art_bytes = %d;\n' % (stamp, len(blob)))
    open(os.path.join(OUT, 'standins.txt'), 'w').write('\n'.join(sorted(set(standins))) + '\n')
    print('native art: %d frames, %.1f MB, stamp %08X, stand-ins: %s' % (len(rows), len(blob) / 1e6, stamp, sorted(set(standins))))
if S != 1:
    write_native(); sys.exit(0)

# ------------------------------------------------------------------------------------------------ packing
def pack(pg):
    """Shelf-pack frames into 256-wide sheets; returns list of (sheet index, x, y) and sheet heights."""
    items = sorted(range(len(pg.frames)), key=lambda i: -pg.frames[i][1].shape[0])
    pos, sheets = {}, [[1, 1, 0]]            # each sheet: [cursor x, shelf y, shelf height]; 1-texel gutters
    for i in items:
        h, w = pg.frames[i][1].shape[:2]
        s = sheets[-1]
        if s[0] + w > 255:
            s[1] += s[2] + 1; s[0] = 1; s[2] = 0
        if s[1] + h > 255:
            sheets.append([1, 1, 0]); s = sheets[-1]
        pos[i] = (len(sheets) - 1, s[0], s[1])
        s[0] += w + 1; s[2] = max(s[2], h)
    return pos, len(sheets)

def lz4_best(raw):
    """The same LZ4 block format, packed by the lz4 library's high-compression search when it is installed
    (https://python-lz4.readthedocs.io/en/stable/lz4.block.html); the greedy packer below is the fallback."""
    try:
        import lz4.block
        return lz4.block.compress(raw, mode='high_compression', compression=12, store_size=False)
    except ImportError:
        return lz4_block(raw)

def lz4_block(src):
    """Greedy LZ4 block compressor (the format gfx.c unpacks): hash of four bytes to the last place seen."""
    n, out, table, i, lit0 = len(src), bytearray(), {}, 0, 0
    def emit(lit, mlen, off):
        ll, ml = len(lit), mlen - 4 if mlen else 0
        out.append((min(ll, 15) << 4) | (min(ml, 15) if mlen else 0))
        if ll >= 15:
            r = ll - 15
            while r >= 255: out.append(255); r -= 255
            out.append(r)
        out.extend(lit)
        if mlen:
            out.extend(off.to_bytes(2, 'little'))
            if ml >= 15:
                r = ml - 15
                while r >= 255: out.append(255); r -= 255
                out.append(r)
    while i < n - 12:
        key = src[i:i + 4]; j = table.get(key); table[key] = i
        if j is not None and i - j <= 65535:
            m = 4
            while i + m < n - 5 and src[j + m] == src[i + m]: m += 1
            emit(src[lit0:i], m, i - j)
            i += m; lit0 = i
        else: i += 1
    emit(src[lit0:], 0, 0)
    return bytes(out)

def psx15(rgb):
    r, g, b = (int(v) >> 3 for v in rgb)
    return r | (g << 5) | (b << 10)

frame_rows, page_rows, blob, raw_total = [], [], bytearray(), 0
enum = []
slot = 0
for name in order:
    pg = pages[name]
    pos, nsheets = pack(pg)
    # one palette for the whole logical page so its sheets share a CLUT
    px = np.concatenate([f[1][f[1][..., 3] > 0][:, :3] for f in pg.frames if (f[1][..., 3] > 0).any()] or [np.zeros((1, 3), np.uint8)])
    strip = Image.fromarray(px.reshape(1, -1, 3), 'RGB')
    q = strip.quantize(255, method=Image.MEDIANCUT, dither=Image.NONE)
    pal = np.array(q.getpalette()[:255 * 3], np.uint8).reshape(-1, 3)
    clut = [0] * 256
    for i, c in enumerate(pal):
        v = psx15(c) or 0x0421
        clut[i + 1] = v | (0x8000 if pg.glow else 0)
    sheets = [np.zeros((256, 256), np.uint8) for _ in range(nsheets)]
    palimg = Image.new('P', (1, 1)); palimg.putpalette(list(pal.flatten()) + [0] * (768 - len(pal) * 3))
    first_slot = slot
    for i, (fname, rgba, ox, oy) in enumerate(pg.frames):
        s, x, y = pos[i]
        h, w = rgba.shape[:2]
        idx = np.asarray(Image.fromarray(rgba[..., :3], 'RGB').quantize(palette=palimg, dither=Image.NONE)).astype(np.uint8) + 1
        idx[rgba[..., 3] == 0] = 0
        sheets[s][y:y + h, x:x + w] = idx
        enum.append(fname)
        frame_rows.append((first_slot + s, x, y, w, h, ox, oy))
    for s in range(nsheets):
        used = 256
        page_rows.append((name, s, len(blob), used))
        raw = b''.join(int(v).to_bytes(2, 'little') for v in clut) + sheets[s].tobytes()      # 512 + 65536 bytes
        blob += lz4_best(raw)
        if os.environ.get('MEASURE'):
            import zlib
            zc = zlib.compressobj(9, zlib.DEFLATED, -15); zs = len(zc.compress(raw) + zc.flush())
            print('MEASURE %s %d lz4 %d deflate %d' % (name, s, len(lz4_block(raw)), zs))
        raw_total += len(raw)
        Image.fromarray(sheets[s], 'P').save(os.path.join(OUT, 'page_%s_%d.png' % (name, s))) if False else None
    print('%-7s %3d frames, %d sheet(s), pages %d..%d, VRAM slots %d..%d' % (name, len(pg.frames), nsheets, first_slot, first_slot + nsheets - 1, pg.slot, pg.slot + nsheets - 1))
    assert pg.slot + nsheets <= 10, name + ' runs past the tenth VRAM slot'
    pg.n = nsheets
    slot += nsheets

os.makedirs(OUT, exist_ok=True)
open(os.path.join(OUT, 'pages.bin'), 'wb').write(blob)
with open(os.path.join(OUT, 'assets.h'), 'w') as f:
    f.write('// generated by tools/build_assets.py\n#ifndef ASSETS_H\n#define ASSETS_H\n')
    f.write('enum {\n' + ''.join('  F_%s,\n' % n for n in enum) + '  F_COUNT\n};\n')
    f.write('#define PAGE_COUNT %d\n' % len(page_rows))
    seen = {}
    for i, (name, s, off, h) in enumerate(page_rows):
        if name not in seen:
            seen[name] = i; f.write('#define PAGE_%s %d\n#define PAGES_%s %d\n' % (name, i, name, pages[name].n))
            limit = {'BOSS6': 3, 'BOSS6B': 2, 'BOSS7': 3, 'BOSS7B': 2, 'EN6': 2, 'EN7': 2, 'EN5': 3, 'W5P': 1, 'W6P': 1, 'W7P': 1, 'W4P': 1}.get(name)
            if limit and pages[name].n > limit: sys.exit('page group %s needs %d slots and has %d: shrink its sprites' % (name, pages[name].n, limit))
    f.write('typedef struct { unsigned char page, u, v, w, h; signed char ox, oy; } Frame;\n')
    f.write('extern const Frame frames[F_COUNT];\nextern const unsigned int page_off[PAGE_COUNT];\nextern const unsigned char page_glow[PAGE_COUNT], page_slot[PAGE_COUNT];\n')
    f.write('extern const unsigned char pages_bin[];\n#endif\n')
with open(os.path.join(OUT, 'assets_tab.c'), 'w') as f:
    f.write('#include "assets.h"\nconst Frame frames[F_COUNT] = {\n')
    for r in frame_rows:
        f.write('  {%d,%d,%d,%d,%d,%d,%d},\n' % tuple(max(-128, min(255, v)) for v in r))
    f.write('};\nconst unsigned int page_off[PAGE_COUNT] = {%s};\n' % ','.join(str(p[2]) for p in page_rows))
    f.write('const unsigned char page_glow[PAGE_COUNT] = {%s};\n' % ','.join('1' if pages[p[0]].glow else '0' for p in page_rows))
    f.write('const unsigned char page_slot[PAGE_COUNT] = {%s};\n' % ','.join(str(pages[p[0]].slot + p[1]) for p in page_rows))
with open(os.path.join(OUT, 'assets_bin.s'), 'w') as f:
    f.write('    .section .rodata\n    .global pages_bin\n    .balign 4\npages_bin:\n    .incbin "build/pages.bin"\n')
open(os.path.join(OUT, 'standins.txt'), 'w').write('\n'.join(sorted(set(standins))) + '\n')
if obst_missing: print('no obstacle cut-outs yet for worlds', obst_missing, '(first sheets used)')
print('pages:', len(page_rows), 'bytes:', len(blob), 'packed from', raw_total, 'stand-ins:', sorted(set(standins)))
