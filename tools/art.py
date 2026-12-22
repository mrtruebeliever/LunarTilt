"""Pixel art helpers for the 64 Pebble colours. Colours are (r, g, b), each 0..3.

    from art import *
    c = Canvas(200, 228); c.shade(c.Y / 228, (0,0,1), (1,0,2), (3,1,2)); c.disc(100, 80, 30, (3,3,0))
    c.save('resources/images/bg.png')                    # at most 16 colours, 4 bits
Draw at 1:1 without smoothing; use dithering for gradients. For sprites start with
Canvas(w, h, clear=True): untouched pixels stay transparent (15 colours left)."""
import numpy as np
from PIL import Image
_B = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]])

class Canvas:
    def __init__(s, w, h, clear=False):
        s.w, s.h = w, h
        s.Y, s.X = np.mgrid[0:h, 0:w].astype(float)
        s.B = (_B[s.Y.astype(int) & 3, s.X.astype(int) & 3] + .5) / 16      # dither threshold 0..1
        s.im = np.zeros((h, w, 3), int); s.a = np.full((h, w), not clear)
    def put(s, mask, c): s.im[mask] = c; s.a[mask] = True
    def mix(s, mask, amount, c): s.put(mask & (s.B < amount), c)            # amount: number or array 0..1
    def shade(s, v, *cols, mask=None):                                       # v 0..1 runs dithered through cols
        i = np.clip(np.floor(np.clip(v, 0, 1) * (len(cols) - 1) + s.B), 0, len(cols) - 1).astype(int)
        m = np.ones_like(s.a) if mask is None else mask; s.im[m] = np.array(cols)[i][m]; s.a[m] = True
    def disc(s, cx, cy, r, c, ry=None): s.put(s.in_disc(cx, cy, r, ry), c)
    def in_disc(s, cx, cy, r, ry=None): return np.hypot((s.X - cx) / r, (s.Y - cy) / (ry or r)) <= 1
    def in_rect(s, x, y, w, h): return (s.X >= x) & (s.X < x + w) & (s.Y >= y) & (s.Y < y + h)
    def rect(s, x, y, w, h, c): s.put(s.in_rect(x, y, w, h), c)
    def in_poly(s, pts):                                                     # any polygon, even-odd
        m = np.zeros_like(s.a)
        for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
            if y0 == y1: continue
            m ^= ((s.Y + .01 >= min(y0, y1)) & (s.Y + .01 < max(y0, y1)) & (s.X < x0 + (s.Y + .01 - y0) * (x1 - x0) / (y1 - y0)))
        return m
    def poly(s, pts, c): s.put(s.in_poly(pts), c)
    def dist(s, x0, y0, x1, y1):                                             # distance to a line, for tubes and glows
        l = (x1 - x0) ** 2 + (y1 - y0) ** 2 or 1; t = np.clip(((s.X - x0) * (x1 - x0) + (s.Y - y0) * (y1 - y0)) / l, 0, 1)
        return np.hypot(s.X - x0 - t * (x1 - x0), s.Y - y0 - t * (y1 - y0))
    def line(s, x0, y0, x1, y1, w, c): s.put(s.dist(x0, y0, x1, y1) <= w / 2, c)
    def outline(s, c, mask=None):                                            # a 1 px rim around a sprite
        a = s.a if mask is None else mask; g = np.zeros_like(a)
        g[1:] |= a[:-1]; g[:-1] |= a[1:]; g[:, 1:] |= a[:, :-1]; g[:, :-1] |= a[:, 1:]; s.put(g & ~a, c)
    def paste(s, o, x, y):
        for j in range(o.h):
            for i in range(o.w):
                if o.a[j, i] and 0 <= y + j < s.h and 0 <= x + i < s.w: s.im[y + j, x + i] = o.im[j, i]; s.a[y + j, x + i] = True
    def rows(s, art, colors, x=0, y=0):                                      # letters to colours, '.' = nothing
        for j, r in enumerate(art):
            for i, ch in enumerate(r):
                if ch in colors and 0 <= y + j < s.h and 0 <= x + i < s.w: s.im[y + j, x + i] = colors[ch]; s.a[y + j, x + i] = True
    def save(s, path, keep=()):
        n = 16 if s.a.all() else 15
        u, inv = np.unique(s.im.reshape(-1, 3), axis=0, return_inverse=True)
        used = np.bincount(inv.ravel(), s.a.ravel(), len(u)); order = sorted((i for i in range(len(u)) if used[i]), key=lambda i: (tuple(u[i]) not in keep, -used[i]))
        k = u[order[:n]]
        if len(order) > n: print(f'{path}: {len(order)} colours, {len(order) - n} merged')
        idx = np.argmin(((u[:, None] - k[None]) ** 2).sum(-1), 1)[inv.ravel()].reshape(s.h, s.w)
        pal = (k * 85).astype(np.uint8).ravel().tolist()
        if n == 15: idx = np.where(s.a, idx + 1, 0); pal = [0, 0, 0] + pal
        p = Image.fromarray(idx.astype(np.uint8), 'P'); p.putpalette(pal + [0] * (768 - len(pal)))
        p.save(path, bits=4, optimize=True, **({'transparency': 0} if n == 15 else {}))
    def preview(s, path, k=2):
        im = np.where(s.a[..., None], s.im * 85, 128).astype(np.uint8); Image.fromarray(im).resize((s.w * k, s.h * k), 0).save(path)
