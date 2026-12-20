#!/usr/bin/env python3
"""Sheet cutting helpers: key out the ground, find each cell's figure, scale to game size with a hard edge.

ChatGPT sheets are high-resolution pictures drawn to look like pixel art. The game is 320 x 240, so each cell is
reduced by area averaging and its alpha is thresholded, which keeps silhouettes crisp (LLD p.17: no halo).
"""
import numpy as np
from PIL import Image

def key_mask(rgb, ground='magenta'):
    """True where the pixel is figure, False where it is ground."""
    a = rgb.astype(int)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    if ground == 'magenta':
        return ~((r > 150) & (b > 150) & (g < 110) & (abs(r - b) < 90))
    return (r + g + b) > 60                                   # black ground

def despill(rgb, mask):
    """Edge pixels that picked up magenta are pulled toward their green-less neighbours."""
    a = rgb.astype(int)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    spill = mask & (r > g + 60) & (b > g + 60)
    out = rgb.copy()
    out[spill, 0] = (a[spill, 0] * 0.55).astype(np.uint8)
    out[spill, 2] = (a[spill, 2] * 0.45).astype(np.uint8)
    return out

def cells(path, cols, rows, cw, ch, ground='magenta', x0=0, y0=0):
    """Yield (row, col, rgba array) for each grid cell."""
    im = np.asarray(Image.open(path).convert('RGB'))
    for r in range(rows):
        for c in range(cols):
            cell = im[y0 + r * ch:y0 + (r + 1) * ch, x0 + c * cw:x0 + (c + 1) * cw]
            m = key_mask(cell, ground)
            if ground == 'magenta':
                cell = despill(cell, m)
            yield r, c, np.dstack((cell, (m * 255).astype(np.uint8)))

def bbox(rgba):
    ys, xs = np.nonzero(rgba[..., 3] > 0)
    if len(xs) == 0:
        return None
    return xs.min(), ys.min(), xs.max() + 1, ys.max() + 1

def shrink(rgba, scale, thresh=0.5):
    """Area-average an RGBA cell by scale (premultiplied), then harden alpha."""
    h, w = rgba.shape[:2]
    nw, nh = max(1, round(w * scale)), max(1, round(h * scale))
    f = rgba.astype(np.float32) / 255.0
    pre = np.dstack((f[..., :3] * f[..., 3:4], f[..., 3]))
    how = Image.BOX if scale <= 1 else Image.BICUBIC          # enlarging happens only in the native build, for the largest bosses
    chans = [np.asarray(Image.fromarray(pre[..., i], mode='F').resize((nw, nh), how)) for i in range(4)]
    al = chans[3]
    rgb = np.dstack(chans[:3]) / np.maximum(al[..., None], 1e-4)
    out = np.zeros((nh, nw, 4), np.uint8)
    out[..., :3] = np.clip(rgb * 255, 0, 255)
    out[..., 3] = (al >= thresh) * 255
    return out

def place(rgba, w, h, ax, ay, fx, fy):
    """Paste rgba on a w x h cell so that its point (fx, fy) lands on the anchor (ax, ay); clipped."""
    out = np.zeros((h, w, 4), np.uint8)
    sh, sw = rgba.shape[:2]
    dx, dy = int(round(ax - fx)), int(round(ay - fy))
    x0, y0 = max(0, dx), max(0, dy)
    x1, y1 = min(w, dx + sw), min(h, dy + sh)
    if x1 > x0 and y1 > y0:
        out[y0:y1, x0:x1] = rgba[y0 - dy:y1 - dy, x0 - dx:x1 - dx]
    return out

if __name__ == '__main__':
    import sys
    path, cols, rows, cw, ch = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])
    g = sys.argv[6] if len(sys.argv) > 6 else 'magenta'
    for r, c, cell in cells(path, cols, rows, cw, ch, g):
        print(r, c, bbox(cell))
