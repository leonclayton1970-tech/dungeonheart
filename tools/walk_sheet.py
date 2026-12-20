#!/usr/bin/env python3
"""Build art/raw/dh_aldren_walk.png, the Warden's walk sheet, from two ChatGPT sheets.

Play test of the native build, 20 Dec 2026: walking left or right, the front leg went from straight down to forward
and back and never to the rear. The first sheet (dh_aldren_walk_v1.png, prompt 3) drew half a stride twice
in the three side rows: the near leg was in front or under him in all six walk pictures. Prompt 51 (set11.txt) sent
that sheet back to ChatGPT with each walk column's legs spelt out. Its third answer (dh_aldren_walk_v2_chatgpt.png)
has the full stride, near leg behind him in columns 6 and 7, but came back with a magenta cast over the whole man.

Nothing is drawn here. This script:
  1. moves the colours of the new sheet back to those of the first. Columns 1 and 2 (standing) are the same drawing
     in both sheets, so they give pairs of (tinted colour, true colour) pixel for pixel; a smooth colour map is
     fitted to those pairs, refined per small box of colour, and applied to every figure pixel;
  2. keeps row 1 (walking toward the viewer) from the first sheet, whose stride was already right, and takes rows
     2, 3 and 4 (south-west, west, north-west) whole from the regraded new sheet.
Run it again only if one of the two source sheets changes; build_assets.py reads the result.
"""
import os
import numpy as np
from PIL import Image

RAW = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'art', 'raw')
CW, CH = 192, 256

def key_of(a):
    a = a.astype(int); return (a[..., 0] > 180) & (a[..., 2] > 180) & (a[..., 1] < 110)

def figure(im):
    """Figure pixels: everything that is not ground, plus ground-coloured specks of a few pixels inside a figure
    (a gap between his staff and his body is ground and stays ground)."""
    k = key_of(np.asarray(im)); n = np.zeros(k.shape, int)
    for dy in range(-3, 4):
        for dx in range(-3, 4): n += np.roll(np.roll(k, dy, axis=0), dx, axis=1)
    return ~k | (k & (n <= 12))

def feats(x):
    r, g, b = x[..., 0] / 255, x[..., 1] / 255, x[..., 2] / 255
    return np.stack([np.ones_like(r), r, g, b, r*r, g*g, b*b, r*g, r*b, g*b, r*r*r, g*g*g, b*b*b, r*g*b,
                     r*r*g, r*r*b, g*g*r, g*g*b, b*b*r, b*b*g], axis=-1)

def main():
    A = Image.open(os.path.join(RAW, 'dh_aldren_walk_v1.png')).convert('RGB')
    C = Image.open(os.path.join(RAW, 'dh_aldren_walk_v2_chatgpt.png')).convert('RGB')
    assert A.size == C.size == (8 * CW, 4 * CH), (A.size, C.size)
    a = np.asarray(A).astype(np.float64); c = np.asarray(C).astype(np.float64); fa, fc = figure(A), figure(C)
    ga = np.asarray(A.convert('L')).astype(np.float64); gc = np.asarray(C.convert('L')).astype(np.float64)
    X, Y = [], []
    for r in range(4):
        for col in (0, 1):
            y0, x0 = r * CH, col * CW; ys, xs = slice(y0 + 8, y0 + CH - 8), slice(x0 + 8, x0 + CW - 8); best = None
            for dy in range(-4, 5):
                for dx in range(-4, 5):
                    yo, xo = slice(y0 + 8 + dy, y0 + CH - 8 + dy), slice(x0 + 8 + dx, x0 + CW - 8 + dx)
                    m = fc[ys, xs] & fa[yo, xo]
                    e = np.abs(np.gradient(gc[ys, xs])[0] - np.gradient(ga[yo, xo])[0])[m].mean() + (fc[ys, xs] ^ fa[yo, xo]).mean() * 50
                    if best is None or e < best[0]: best = (e, dy, dx)
            _, dy, dx = best; yo, xo = slice(y0 + 8 + dy, y0 + CH - 8 + dy), slice(x0 + 8 + dx, x0 + CW - 8 + dx)
            m = fc[ys, xs] & fa[yo, xo]; X.append(c[ys, xs][m]); Y.append(a[yo, xo][m])
    X = np.concatenate(X); Y = np.concatenate(Y); F = feats(X); W = np.ones(len(X))
    for _ in range(4):                                # pairs that do not line up lose their say
        coef, *_ = np.linalg.lstsq(F * W[:, None], Y * W[:, None], rcond=None)
        res = np.abs(F @ coef - Y).sum(axis=1); W = 1.0 / (1.0 + (res / 30.0) ** 2)
    N = 32; q = np.clip((X / 256 * N).astype(int), 0, N - 1); idx = (q[:, 0] * N + q[:, 1]) * N + q[:, 2]
    R = np.zeros((N * N * N, 3)); Cn = np.zeros(N * N * N)
    np.add.at(R, idx, (Y - F @ coef) * W[:, None]); np.add.at(Cn, idx, W)
    R = R.reshape(N, N, N, 3); Cn = Cn.reshape(N, N, N)
    def box(v):
        for ax in range(3):
            lo = (np.arange(N) > 0).reshape([-1 if i == ax else 1 for i in range(3)] + [1] * (v.ndim - 3))
            hi = (np.arange(N) < N - 1).reshape([-1 if i == ax else 1 for i in range(3)] + [1] * (v.ndim - 3))
            v = v + np.roll(v, 1, axis=ax) * lo + np.roll(v, -1, axis=ax) * hi
        return v
    corr = box(R) / (box(Cn)[..., None] + 12.0)
    px = c[fc]; qq = np.clip((px / 256 * N).astype(int), 0, N - 1)
    g = c.copy(); g[fc] = np.clip(feats(px) @ coef + corr[qq[:, 0], qq[:, 1], qq[:, 2]], 0, 255)
    g = g.astype(np.uint8); g[~fc] = (255, 0, 255)
    # a regraded pixel must not land on the ground colour, or the cutter would punch a hole in him
    k = key_of(g) & fc; g[k] = np.minimum(g[k], (176, 255, 255)).astype(np.uint8)
    out = g.copy(); out[0:CH] = np.asarray(A)[0:CH]
    Image.fromarray(out).save(os.path.join(RAW, 'dh_aldren_walk.png'))
    print('pairs %d, colour error left %.1f of 765' % (len(X), np.median(res)))
    print('figure colour: first sheet %s, new sheet %s, regraded %s' % (a[fa].mean(axis=0).round(0), c[fc].mean(axis=0).round(0), g[fc].mean(axis=0).round(0)))

if __name__ == '__main__':
    main()
