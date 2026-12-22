#!/usr/bin/env python3
"""All pictures of Lunar Tilt, drawn in code.   python3 tools/gen_art.py [preview folder]

bg<n>           sky of each place, 16 px wider than the screen (it slides along a little)
tex<n>          64x64 rock, repeated over the ground
ship0-2, ship_s the lander at 12 angles, for zoom 2 (4 in a row) and zoom 1
things, _s      astronauts, base, tank, crate, meteor, for zoom 2 and zoom 1
carrier         the ship to land on        logo   the title"""
import os, sys
import numpy as np
from PIL import Image
from art import Canvas
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = ROOT + '/resources/images/'
PRE = sys.argv[1] if len(sys.argv) > 1 else None
K, W3 = (0, 0, 0), (3, 3, 3)
def h(s): return tuple(int(c) for c in s)              # '012' -> (0, 1, 2)
def ramp(s): return [h(x) for x in s.split()]

def noise(rng, X, Y, sx, sy, tile=None):               # smooth random field, about 0..1
    n = tile or 64; g = rng.random((n, n)); x, y = X / sx, Y / sy
    xi, yi = np.floor(x).astype(int), np.floor(y).astype(int); fx, fy = x - xi, y - yi
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy); G = lambda a, b: g[b % n, a % n]
    return (G(xi, yi) * (1 - fx) + G(xi + 1, yi) * fx) * (1 - fy) + (G(xi, yi + 1) * (1 - fx) + G(xi + 1, yi + 1) * fx) * fy
def fbm(rng, X, Y, sx, sy, o=4):
    v, a, t = 0, 1, 0
    for i in range(o): v = v + a * noise(rng, X, Y, sx / 2 ** i, sy / 2 ** i); t += a; a *= .55
    return np.clip((v / t - .5) * 1.7 + .5, 0, 1)

def star_field(c, rng, n, cols, y1=1.0):
    for _ in range(n):
        x, y, k = int(rng.integers(c.w)), int(rng.integers(int(c.h * y1))), rng.random()
        c.put((c.X == x) & (c.Y == y), cols[0] if k < .6 else cols[1])
        if k > .93:
            c.put(((abs(c.X - x) <= 2) & (c.Y == y)) | ((abs(c.Y - y) <= 2) & (c.X == x)), cols[0]); c.put((abs(c.X - x) + abs(c.Y - y)) <= 1, cols[1]); c.put((c.X == x) & (c.Y == y), W3)

def globe(c, cx, cy, r, light, tex, ramps, amb=.02):
    """ramps: one list of colours (dark to bright) per band of tex; tex(nx, ny, nz) gives 0..len-1"""
    nx, ny = (c.X - cx) / r, (c.Y - cy) / r; q = nx * nx + ny * ny; ball = q <= 1; nz = np.sqrt(np.clip(1 - q, 0, 1))
    l = np.array(light, float); l /= np.linalg.norm(l); lam = np.clip(nx * l[0] + ny * l[1] + nz * l[2], 0, 1); v = np.clip(amb + lam * 1.08, 0, 1)
    t = tex(nx, ny, nz); 
    for i, cols in enumerate(ramps): c.shade(v, *cols, mask=ball & (t == i))
    return ball, v

def ridge(rng, X, base, amp, waves=(70, 31, 13, 6)):   # height of a mountain line per column
    y, a = 0, 1
    for wv in waves:
        k = rng.random(200); i = np.floor(X / wv).astype(int); f = X / wv - i; y = y + a * (k[i % 200] * (1 - f) + k[(i + 1) % 200] * f - .5); a *= .5
    return base - y * amp

def mountains(c, rng, base, amp, lit, mid, dark, edge, waves=(70, 31, 13, 6), fade=None):
    top = ridge(rng, c.X, base, amp, waves); m = c.Y >= top; d = c.Y - top
    # faces: light from the left, folds that run down from the tops
    u = c.X + d * .55 * np.sign(noise(rng, c.X, c.Y * 0, 34, 1) - .5); slope = np.roll(top, -2, 1) - np.roll(top, 2, 1)
    f = noise(rng, u, d, 17, 60) + .5 * noise(rng, u, d, 7, 30); g = np.roll(f, -1, 1) - np.roll(f, 1, 1)
    v = np.clip(.5 - g * 5 - slope * .05 - d / 260, 0, 1)
    c.shade(v, dark, mid, lit, mask=m); c.put(m & (d < 1.3) & (slope < 1.0), edge)
    if fade: c.mix(m, np.clip((d - 14) / 60, 0, 1), fade)

def bg_moon(w, hh):
    c = Canvas(w, hh); r = np.random.default_rng(5)
    c.shade(np.clip(c.Y / hh * 1.15 - .1, 0, 1), K, K, h('001'), h('001'), h('102'))
    n = fbm(r, c.X + c.Y * .6, c.Y - c.X * .3, 90, 46); c.mix(c.Y >= 0, np.clip((n - .55) * 2.2, 0, .8), h('101')); c.mix(c.Y >= 0, np.clip((n - .72) * 2.6, 0, .7), h('102'))
    star_field(c, r, 150, [h('112'), h('223')], .75)
    cx, cy, R = w * .74, hh * .26, w * .205
    for g, a in ((1.22, .22), (1.12, .4)): c.mix(c.in_disc(cx, cy, R * g), a, h('012'))
    def tex(nx, ny, nz):
        u, v = np.arctan2(nx, nz + .001) * 60 + 300, np.arcsin(np.clip(ny, -1, 1)) * 60 + 200; rr = np.random.default_rng(8)
        land = fbm(rr, u, v, 34, 26) > .56; cloud = fbm(rr, u + v * .9, v * 2.2, 40, 26) > .60
        return np.where(cloud, 2, np.where(land, 1, 0))
    globe(c, cx, cy, R, (-.62, -.5, .6), tex, [ramp('000 001 002 013 023 023'), ramp('000 001 011 121 121 231'), ramp('000 001 112 223 333 333')])
    c.put(c.in_disc(cx, cy, R) & ~c.in_disc(cx + 1.6, cy + 1.3, R - .4), h('133'))
    mountains(c, r, hh * .66, 62, h('112'), h('101'), h('001'), h('223'), (80, 37, 15, 7), fade=h('001'))
    mountains(c, r, hh * .80, 50, h('222'), h('111'), h('001'), W3, (64, 29, 12, 5), fade=K)
    return c

def bg_mars(w, hh):
    c = Canvas(w, hh); r = np.random.default_rng(21)
    c.shade((c.Y / hh) ** 1.1 * 1.35, h('000'), h('001'), h('101'), h('200'), h('210'), h('310'), h('320'), h('321'))
    star_field(c, r, 60, [h('111'), h('322')], .3)
    n = fbm(r, c.X, c.Y * 3.2, 110, 60); c.mix(c.Y < hh * .62, np.clip((n - .6) * 2.4, 0, .75), h('210')); c.mix((c.Y < hh * .62) & (c.Y > hh * .2), np.clip((n - .74) * 3, 0, .8), h('310'))
    sx, sy = w * .30, hh * .50
    for g, a, co in ((46, .3, '320'), (34, .45, '321'), (27, .5, '332')): c.mix(c.in_disc(sx, sy, g), a, h(co))
    c.disc(sx, sy, 20, h('332')); c.disc(sx, sy, 16, W3)
    def rock(nx, ny, nz):
        t = np.zeros(nx.shape, int)
        for a, b, q in ((-.3, -.2, .28), (.35, .25, .22), (-.1, .5, .16), (.2, -.5, .14)): t[np.hypot(nx - a, ny - b) < q] = 1
        return t
    globe(c, w * .77, hh * .17, 21, (-.7, .5, .5), rock, [ramp('000 100 210 321 332'), ramp('000 100 100 210 321')])
    globe(c, w * .55, hh * .09, 8, (-.7, .5, .5), rock, [ramp('000 100 210 321'), ramp('000 100 100 210')])
    # table mountains with layers
    for base, amp, cols, sd in ((.64, 34, '210 200 100 320', 3), (.79, 46, '200 100 100 310', 4)):
        q = np.random.default_rng(sd); a, b, cc, e = ramp(cols); x = -20
        while x < w + 20:
            ww, top = int(q.integers(34, 78)), hh * base - q.random() * amp; d = c.Y - top; half = ww / 2 + np.minimum(d * .22, 6) + np.maximum(d - 26, 0) * .9 + (noise(q, c.X * 0, c.Y, 1, 4) - .5) * 2
            m = (d >= 0) & (abs(c.X - x - ww / 2) < half); v = .75 - (c.X - x) / ww * .7 + (noise(q, c.X, c.Y, 5, 90) - .5) * .7
            c.shade(v, cc, b, a, mask=m); c.put(m & ((np.floor(d) % 9) < 1) & (d > 2) & (d < 28), cc); c.put(m & (d < 1.5), e); x += ww + int(q.integers(4, 44))
        c.put((c.Y > hh * base + 24) & (c.Y > ridge(q, c.X, hh * base + 34, 12)), b); c.mix(c.Y > hh * base + 40, np.clip((c.Y - hh * base - 40) / 40, 0, 1), cc)
    return c

def bg_ice(w, hh):
    c = Canvas(w, hh); r = np.random.default_rng(31)
    c.shade(c.Y / hh * 1.2, K, h('001'), h('001'), h('002'), h('012'), h('013'))
    star_field(c, r, 130, [h('112'), h('233')], .6)
    # curtains of light
    for y0, x0, co, sd in ((.40, 0, '021', 1), (.30, 9, '022', 5)):
        q = np.random.default_rng(sd); line = hh * y0 + np.sin(c.X / 27 + x0) * 11 + np.sin(c.X / 11 + x0) * 4; up = line - c.Y; ray = noise(q, c.X, c.Y * 0, 4, 1)
        c.mix((up > 0) & (up < 58), np.clip(.75 - up / (34 + 40 * ray), 0, .75), h(co)); c.mix((up > 0) & (up < 5), .5, h('132'))
    cx, cy, R = w * .30, hh * .24, w * .19
    X, Y = c.X - cx, c.Y - cy; t = -.34; u, v = X * np.cos(t) + Y * np.sin(t), -X * np.sin(t) + Y * np.cos(t); q = np.hypot(u, v / .27) / R
    def ring(m):
        for a, b, co, am in ((1.32, 1.52, '212', .8), (1.52, 1.80, '323', 1), (1.80, 1.86, '101', .7), (1.88, 2.08, '213', .9), (2.12, 2.2, '112', .6)): c.mix(m & (q >= a) & (q < b), am, h(co))
    ring(v < 0)
    def bands(nx, ny, nz):
        a = -nx * np.sin(t) + ny * np.cos(t); k = np.sin(a * 13 + np.sin(nx * 5) * .35) + .6 * np.sin(a * 29); return np.where(k > .55, 2, np.where(k > -.35, 1, 0))
    b, lit = globe(c, cx, cy, R, (.55, -.45, .65), bands, [ramp('000 101 202 212 313'), ramp('000 101 203 313 323'), ramp('000 101 213 323 333')])
    c.mix(b & (v > 0) & (q > 1.1) & (q < 1.5), .6, h('101')); ring(v >= 0)
    c.put(c.in_disc(w * .80, hh * .14, 7), h('223')); c.put(c.in_disc(w * .80 - 2.4, hh * .14 + 1.5, 6.4), h('012'))
    # spires of ice
    for base, amp, cols, sd, n in ((.70, 58, '023 013 002 133', 6, 17), (.82, 52, '133 023 012 333', 9, 13)):
        q = np.random.default_rng(sd); a, b_, cc, e = ramp(cols)
        c.put(c.Y > ridge(q, c.X, hh * base + 16, 18), cc)
        for i in range(n):
            x = (i + q.random() * .8) * w / n; ht = 18 + q.random() * amp; ww = 5 + ht * .16; foot = hh * base + 26; lean = (q.random() - .5) * 16; top = foot - ht
            L, M, Rr = [(x - ww, foot), (x + lean, top), (x + lean * .3 + 1, foot)], None, [(x + lean, top), (x + ww, foot), (x + lean * .3 + 1, foot)]
            c.poly(L, a); c.poly(Rr, b_); c.mix(c.in_poly(L + []) & (c.Y > foot - ht * .45), .5, b_); c.mix(c.in_poly(Rr) & (c.Y > foot - ht * .5), .55, cc); c.line(x + lean, top, x + lean * .3 + 1, foot, 1, e)
        c.mix(c.Y > hh * base + 20, np.clip((c.Y - hh * base - 20) / 26, 0, 1), cc)
    return c

def bg_rock(w, hh):
    c = Canvas(w, hh); r = np.random.default_rng(44); c.shade(c.Y * 0, K, K)
    n = fbm(r, c.X * .8 + c.Y * .5, c.Y - c.X * .5, 80, 60, 5); m = fbm(r, c.X, c.Y, 60, 60, 5); band = np.exp(-(((c.Y - hh * .42) + (c.X - w / 2) * .55) / (hh * .30)) ** 2)
    v = np.clip(n * .90 * band + .10 * band, 0, 1)
    c.shade(v, K, K, h('100'), h('101'), h('201'), h('302'), h('312'), h('322')); c.mix(m > .62, np.clip(v * 1.2 - .25, 0, .7), h('102')); c.mix(m < .33, np.clip(band * .8, 0, .75), K)
    c.mix((m > .4) & (m < .47), np.clip(v - .42, 0, .6), h('320'))
    star_field(c, r, 240, [h('112'), h('322')]); 
    # bright sun with a flare
    sx, sy = w * .80, hh * .20; d = np.hypot(c.X - sx, c.Y - sy)
    c.mix(d < 40, np.clip(.8 - d / 44, 0, .7), h('320')); c.mix((np.minimum(abs(c.X - sx), abs(c.Y - sy)) < 1) & (d < 46), np.clip(1.1 - d / 46, 0, 1), h('332')); c.disc(sx, sy, 11, h('332')); c.disc(sx, sy, 8, W3)
    # drifting rocks, lit from the sun
    for i in range(15):
        near = i > 9; x, y = r.random() * w, hh * (.12 + r.random() * .78); R = (9 + r.random() * 12) if near else 2.5 + r.random() * 5
        a = np.arctan2(c.Y - y, c.X - x); q = np.random.default_rng(100 + i); f = sum(q.random() * .16 * np.sin(a * k + q.random() * 6) for k in (2, 3, 5)); dd = np.hypot(c.X - x, (c.Y - y) * 1.2) / (R * (1 + f)); b = dd < 1
        lx, ly = sx - x, sy - y; l = np.hypot(lx, ly) + 1; s = ((c.X - x) * lx + (c.Y - y) * ly) / (l * R); s = s + (noise(q, c.X, c.Y, 4, 4) - .5) * .7
        c.shade(np.clip(.42 + s * .62, 0, 1), K, h('100'), h('110') if not near else h('100'), h('210'), h('321'), mask=b)
    return c

def bg_cave(w, hh):
    c = Canvas(w, hh); r = np.random.default_rng(57)
    d = np.hypot((c.X - w * .55) / w, (c.Y - hh * .45) / hh * .9); c.shade(np.clip(1.0 - d * 1.75, 0, 1), K, h('001'), h('101'), h('102'), h('012'), h('022'))
    n = fbm(r, c.X, c.Y, 40, 26); c.mix(n > .6, .5, h('001'))
    for i in range(3):                                    # light from cracks in the roof
        x = w * (.25 + i * .27); m = abs(c.X - x - c.Y * .16) < 5 + c.Y * (.05 + .02 * i); c.mix(m, np.clip(.36 - c.Y / hh * .4, 0, .4), h('123'))
    def pillars(sd, n, cols, w0, reach):
        q = np.random.default_rng(sd); a, b, dk, e = ramp(cols)
        for i in range(n):
            x = (i + q.random()) * w / n; top = q.random() < .5; L = hh * (reach * .55 + q.random() * reach); ww = w0 + q.random() * w0; y = c.Y if top else hh - 1 - c.Y
            half = ww * np.clip(1 - y / L, 0, 1) ** .75 + (noise(q, c.X * 0, c.Y, 1, 5) - .5) * 2.4; m = (y < L) & (abs(c.X - x) < half); s = .5 - (c.X - x) / (2 * half + .01)
            c.shade(s, dk, b, a, mask=m); c.put(m & (s > .88), e); c.put(m & (np.floor(y + noise(q, c.X, c.Y * 0, 5, 1) * 5) % 11 < 1), dk)
    pillars(3, 13, '102 101 001 112', 7, .42)
    def crystal(x, y, L, a, ww, cols):
        lo, mi, hi = ramp(cols); dx, dy = np.sin(a), -np.cos(a); px, py = -dy, dx
        P = lambda u, v: (x + dx * u + px * v, y + dy * u + py * v)
        c.poly([P(0, -ww), P(L * .8, -ww), P(L, 0), P(0, 0)], hi); c.poly([P(0, 0), P(L, 0), P(L * .8, ww), P(0, ww)], mi); c.mix(c.in_poly([P(0, -ww), P(L * .4, -ww), P(L * .4, ww), P(0, ww)]), .5, lo); c.line(*P(L * .1, 0), *P(L, 0), 1, W3)
    q = np.random.default_rng(12)
    for gx, gy, up, cols in ((.16, .80, 1, '102 203 313'), (.84, .74, 1, '012 022 133'), (.60, .13, -1, '102 203 313'), (.06, .22, -1, '012 022 133'), (.46, .90, 1, '012 022 133'), (.93, .12, -1, '102 203 313')):
        gx, gy = gx * w, gy * hh; glow = np.hypot(c.X - gx, c.Y - gy + up * 14); c.mix(glow < 44, np.clip(.62 - glow / 60, 0, .6), h('102') if cols[0] == '1' else h('012'))
        for i in range(6): a = (i - 2.5) * .33 + q.random() * .2; crystal(gx + (i - 2.5) * 4, gy, 18 + q.random() * 26 * (1 - abs(i - 2.5) / 4), a if up > 0 else np.pi - a, 2.2 + q.random() * 2.4, cols)
    pillars(8, 8, '101 001 000 102', 10, .30)
    return c

# ---- ground -----------------------------------------------------------------------------------------
def texture(i):
    c = Canvas(64, 64); r = np.random.default_rng(70 + i); f = lambda sx, sy: noise(r, c.X, c.Y, sx, sy, 0) if False else tiled(r, c, sx, sy)
    if i == 0:                                            # grey dust with craters
        c.shade(f(16, 16) * .6 + f(8, 8) * .4, h('111'), h('111'), h('112'), h('222'))
        for x, y, q in ((14, 14, 8), (44, 26, 11), (20, 46, 6), (54, 54, 7), (34, 6, 4), (6, 32, 4), (36, 52, 3), (58, 8, 3)): ring_(c, x, y, q, h('001'), h('111'), h('223'))
    if i == 1:                                            # red layers
        b = f(16, 8); v = ((c.Y + b * 9) % 16) / 16; c.shade(v, h('310'), h('200'), h('200'), h('100')); c.put(np.floor(c.Y + b * 9) % 16 == 0, h('320')); c.mix(f(8, 8) > .66, .6, h('100')); c.mix(f(4, 4) > .8, 1, h('210'))
    if i == 2:                                            # ice with cracks
        c.shade(f(16, 32) * .7 + f(8, 8) * .3, h('012'), h('013'), h('023'), h('123')); cells(c, r, 13, h('233'), h('012'))
    if i == 3:                                            # brown rock with gold
        c.shade(f(16, 16) * .5 + f(8, 8) * .5, h('100'), h('110'), h('110'), h('210')); cells(c, r, 11, h('210'), h('000')); 
        for _ in range(16): x, y = int(r.integers(64)), int(r.integers(64)); c.put((abs(c.X - x) + abs(c.Y - y)) <= 1, h('320')); c.put((c.X == x) & (c.Y == y), h('332'))
    if i == 4:                                            # violet rock with crystals
        c.shade(f(16, 16) * .6 + f(8, 8) * .4, h('001'), h('101'), h('101'), h('102')); cells(c, r, 12, h('102'), h('000'))
        for _ in range(9): x, y = int(r.integers(5, 59)), int(r.integers(8, 60)); c.poly([(x - 2, y), (x, y - 6), (x + 2, y), (x, y + 2)], h('022')); c.poly([(x - 2, y), (x, y - 6), (x, y + 2)], h('133'))
    return c
def tiled(r, c, sx, sy):
    nx, ny = 64 // sx, 64 // sy; g = r.random((ny, nx)); x, y = c.X / sx, c.Y / sy; xi, yi = x.astype(int), y.astype(int); fx, fy = x - xi, y - yi; G = lambda a, b: g[b % ny, a % nx]
    return (G(xi, yi) * (1 - fx) + G(xi + 1, yi) * fx) * (1 - fy) + (G(xi, yi + 1) * (1 - fx) + G(xi + 1, yi + 1) * fx) * fy
def ring_(c, x, y, q, dark, mid, lit):
    dx, dy = (c.X - x + 32) % 64 - 32, ((c.Y - y + 32) % 64 - 32) * 1.5; d = np.hypot(dx, dy); c.put(d < q, mid); c.put((d < q) & (dx + dy < -q * .25), dark); c.put((d >= q - .2) & (d < q + 1.3) & (dx + dy > 0), lit); c.put((d >= q) & (d < q + 1.2) & (dx + dy < -q * .8), lit)
def cells(c, r, n, lit, dark):                            # cracks between blocks, lit on one side
    pts = r.random((n, 2)) * 64; D = [np.hypot((c.X - x + 32) % 64 - 32, (c.Y - y + 32) % 64 - 32) for x, y in pts]; o = np.argmin(D, 0)
    c.put(np.roll(o, 1, 0) != o, lit); c.put((np.roll(o, -1, 0) != o) | (np.roll(o, -1, 1) != o), dark)

# ---- the lander: the same drawing at any size and angle -----------------------------------------------
ANGLES = [0, 4, 8, 12, 17, 23, 30, 38, 47, 57, 69, 82]
def local(c, cx, cy, s, a=0):                             # from here on c.X, c.Y are units of the thing itself
    X, Y = (c.X - cx) / s, (c.Y - cy) / s; ca, sa = np.cos(a), np.sin(a); c.SY = Y; c.SX = X; c.X, c.Y = X * ca + Y * sa, -X * sa + Y * ca
def lander(s, a):
    n = 26 * s; c = Canvas(n, n, clear=True); local(c, n / 2 - .5, n / 2 - .5, s, np.radians(a)); up = -c.SY / 12; p = c.in_poly
    m = p([(-2.6, 7), (2.6, 7), (4.6, 11.6), (-4.6, 11.6)]); c.shade(.5 + c.X / 9, h('001'), h('112'), h('223'), mask=m); c.put(m & (c.Y > 10.6), h('223'))
    m = p([(-10.6, .4), (-8.6, -1.8), (8.6, -1.8), (10.6, .4), (10.6, 5), (7.8, 8), (-7.8, 8), (-10.6, 5)])         # gold foil
    fold = np.sin(c.X * 1.9 + np.sin(c.Y * 1.3) * 1.4) * .5; c.shade(.58 + up * .55 + fold * .5, h('100'), h('210'), h('320'), h('320'), h('332'), mask=m)
    c.put(m & (abs(c.Y - 1) < .5), h('210')); c.put(m & (abs(abs(c.X) - 4.6) < .5) & (c.Y > 1), h('210')); c.put(m & (abs(c.X) < 2.6) & (c.Y > 2.4) & (c.Y < 6), h('112')); c.put(m & (abs(c.X) < 2.6) & ((c.Y * 1.0 % 1.6) < .7) & (c.Y > 2.4) & (c.Y < 6), h('223'))
    for x in (-9.2, 9.2):                                                                                      # steering jets
        m = (abs(c.X - x) < 1.7) & (abs(c.Y + 5) < 2); c.put(m, h('300')); c.put(m & (c.Y < -5.6), h('322'))
    m = ((c.X / 8.2) ** 2 + ((c.Y + 6) / 6.4) ** 2 <= 1) & (c.Y < -1); c.shade(.52 + (-c.SY - 5.5 * np.cos(np.radians(a))) / 11, h('111'), h('112'), h('223'), W3, W3, mask=m); c.put(m & (c.Y > -2.2), h('300'))
    c.put((abs(c.X) < 3) & (c.Y > -12.3) & (c.Y < -11.2), h('223'))
    m = (c.X / 5.4) ** 2 + ((c.Y + 6.4) / 3.7) ** 2 <= 1; c.put(m, h('001')); w = (c.X / 4.6) ** 2 + ((c.Y + 6.4) / 2.9) ** 2 <= 1; c.shade(.55 + (-c.Y - 6.4) / 6, h('012'), h('013'), h('023'), h('133'), mask=w)
    c.put(w & (((c.X + 2.2) / 1.3) ** 2 + ((c.Y + 7.4) / .9) ** 2 <= 1), W3); c.outline(K)
    return c
def sheet(cells_, cols, cw, ch):
    rows = (len(cells_) + cols - 1) // cols; o = Canvas(cols * cw, rows * ch, clear=True)
    for i, c in enumerate(cells_): o.paste(c, i % cols * cw, i // cols * ch)
    return o

# ---- things: (0, 0) is the middle of the bottom ------------------------------------------------------
def astronaut(s, pose, suit):
    c = Canvas(10 * s, 12 * s, clear=True); up = 1 if pose == 3 else 0; local(c, 5 * s - .5, 11.4 * s - .5 - up * .4 * s, s)
    lt, dk = (W3, h('122')) if not suit else (h('320'), h('210'))
    if pose in (1, 2): legs = [(-1, -3, -2.6, 0), (1, -3, 1.8, -.8)] if pose == 1 else [(-1, -3, -.4, -.9), (1, -3, 1.4, 0)]
    elif pose == 3: legs = [(-1, -3, -2.6, -1), (1, -3, 2.6, -1)]
    else: legs = [(-1, -3, -1.3, 0), (1, -3, 1.3, 0)]
    c.put((abs(c.X + 2.2) < 1.3) & (c.Y > -6) & (c.Y < -2.4), h('111'))
    for x0, y0, x1, y1 in legs: c.line(x0, y0, x1, y1, 1.7, dk); c.put(((c.X - x1 - .3) ** 2 + (c.Y - y1 + .2) ** 2) < .9, h('300') if not suit else h('111'))
    c.put((abs(c.X) < 2) & (c.Y > -5.6) & (c.Y < -2), lt); c.put((abs(c.X - .3) < .7) & (abs(c.Y + 3.6) < .6), h('023') if not suit else W3)
    arms = {0: [(-2, -4.8, -2.8, -2.8), (2, -4.8, 2.8, -2.8)], 1: [(-2, -4.8, -3, -3.2), (2, -4.8, 3.4, -4)], 2: [(-2, -4.8, -3.2, -4), (2, -4.8, 2.6, -3)], 3: [(-2, -4.8, -4, -7), (2, -4.8, 4, -7)], 4: [(-2, -4.8, -2.8, -2.8), (2, -4.8, 4, -7)]}[pose]
    for q in arms: c.line(*q, 1.4, lt)
    c.put(c.in_disc(0, -7.6, 3), lt); c.put(c.in_disc(.5, -7.4, 2.15, 1.75), h('013') if not suit else h('001')); c.put(c.in_disc(-.2, -8, .8, .6), h('133')); c.outline(K); return c
def crate(s):
    c = Canvas(10 * s, 10 * s, clear=True); local(c, 5 * s - .5, 9 * s - .5, s); m = (abs(c.X) < 4) & (c.Y > -7) & (c.Y < .1); c.put(m, h('320')); st = m & (c.Y > -4.6) & (c.Y < -2.2); c.put(st, K); c.put(st & ((c.X + c.Y + 20) % 3 < 1.5), h('330'))
    c.put(m & (c.Y < -6.2), h('332')); c.put(m & (c.X > 3), h('210')); c.put(m & (c.Y > -.8), h('210')); c.put((abs(abs(c.X) - .9) < .6) & (c.Y <= -7) & (c.Y > -8.4) | (abs(c.X) < 1.4) & (abs(c.Y + 8.2) < .5), h('223')); c.outline(K); return c
def meteor(s):
    c = Canvas(12 * s, 12 * s, clear=True); local(c, 6 * s - .5, 6 * s - .5, s); a = np.arctan2(c.Y, c.X); R = 4.7 + .5 * np.sin(a * 3 + 1) + .35 * np.sin(a * 5); d = np.hypot(c.X, c.Y) / R; m = d < 1
    c.shade(.45 + (c.Y * .8 + c.X * .2) / 8, h('100'), h('200'), h('310'), h('320'), h('332'), mask=m)
    for x, y, q in ((-1.6, -1, 1.2), (1.6, -2, .9), (1.4, 1.2, 1)): c.put(((c.X - x) ** 2 + (c.Y - y) ** 2) < q * q, h('100'))
    c.outline(h('310') if s > 1 else h('200')); return c
def dome(s):
    c = Canvas(32 * s, 22 * s, clear=True); local(c, 16 * s - .5, 21 * s - .5, s); m = ((c.X / 13) ** 2 + ((c.Y + 4) / 14) ** 2 <= 1) & (c.Y < -4); d = c.X / 13
    c.shade(.45 - d * .45 - (c.Y + 10) / 26, h('012'), h('013'), h('023'), h('133'), mask=m)
    for x, y, q in ((-6, -5, 3), (-2, -5.5, 3.6), (3, -5, 3), (7, -5, 2.6)): c.put(m & (((c.X - x) ** 2 + (c.Y - y) ** 2) < q * q), h('021') if x in (-6, 3) else h('121'))
    c.put(m & (abs(((c.X / np.sqrt(np.clip(1 - ((c.Y + 4) / 14) ** 2, .01, 1)) + 13) % 8.67) - 4.3) < .5), h('223')); c.put(m & (abs(c.Y + 10.5) < .5), h('223')); c.put(m & (((c.X + 6) / 1.5) ** 2 + ((c.Y + 12.5) / 2.4) ** 2 < 1), W3)
    b = (abs(c.X) < 14.6) & (c.Y >= -4.4) & (c.Y < .1); c.shade(.7 + c.Y / 8, h('111'), h('222'), W3, mask=b); c.put(b & (abs(c.Y + 2) < 1) & ((c.X + 40) % 4 < 2.2), h('330')); c.put((abs(c.X) < 2.6) & (c.Y > -7) & (c.Y < .1), h('111')); c.put((abs(c.X) < 1.7) & (c.Y > -6) & (c.Y < .1), h('310')); c.outline(K); return c
def dish(s):
    c = Canvas(14 * s, 22 * s, clear=True); local(c, 7 * s - .5, 21 * s - .5, s)
    for q in ((-3, 0, 0, -11), (3, 0, 0, -11), (-2, -4, 2, -4)): c.line(*q, 1, h('223'))
    u, v = (c.X + 0) * .8 - (c.Y + 13) * .6, (c.X) * .6 + (c.Y + 13) * .8; m = ((u / 6) ** 2 + (v / 5.4) ** 2 <= 1) & (v > 0) if False else ((c.X * .72 + (c.Y + 13) * .70) ** 2 / 6 + (c.X * .70 - (c.Y + 13) * .72) ** 2 / 34 <= 1)
    c.shade(.5 + (c.X * .7 - (c.Y + 13) * .7) / 14, h('112'), h('223'), W3, mask=m); c.line(0, -13, 3.6, -17, 1, h('300')); c.put(c.in_disc(3.8, -17.2, 1.1), h('300')); c.outline(K); return c
def tank(s):
    c = Canvas(14 * s, 22 * s, clear=True); local(c, 7 * s - .5, 21 * s - .5, s)
    for x in (-4, 4): c.line(x, -3, x, 0, 1.3, h('222'))
    y = np.clip(c.Y, -14.5, -6); m = np.hypot(c.X, c.Y - y) < 5.2; c.shade(.62 - c.X / 11, h('100'), h('200'), h('310'), h('322'), mask=m); c.put(m & (abs(c.Y + 10.4) < 3.4), W3); c.put(m & (abs(c.Y + 10.4) < 3.4) & (c.X > 2.6), h('223'))
    c.put(((c.X ** 2 + (c.Y + 9.4) ** 2) < 3.6) | c.in_poly([(-1.7, -10), (0, -13.4), (1.7, -10)]), h('013')); c.outline(K); return c
THINGS = [(astronaut, [(p, u) for u in (0, 1) for p in range(5)])]
def things(s):
    o = Canvas(60 * s, 46 * s, clear=True)
    for u in (0, 1):
        for p in range(5): o.paste(astronaut(s, p, u), p * 10 * s, u * 12 * s)
    o.paste(crate(s), 50 * s, 0); o.paste(meteor(s), 48 * s, 11 * s); o.paste(dome(s), 0, 24 * s); o.paste(dish(s), 32 * s, 24 * s); o.paste(tank(s), 46 * s, 24 * s); return o
def carrier():                                            # 80 x 26 units at zoom 2; the deck is at y = 8 units
    s = 2; c = Canvas(88 * s, 30 * s, clear=True); local(c, 44 * s - .5, 8 * s - .5, s)
    hull = [(-32, 0), (32, 0), (40, 3), (43, 7), (36, 12), (16, 17), (-22, 17), (-36, 11), (-40, 4)]; m = c.in_poly(hull); c.shade(.95 - (c.Y) / 17, h('001'), h('111'), h('112'), h('223'), W3, mask=m)
    c.put(m & (abs(c.Y - 5) < .6), h('111')); c.put(m & (abs(c.Y - 11) < .5), h('001')); c.put(m & (abs(c.Y - 8) < 1) & ((c.X + 50) % 5 < 2.6) & (abs(c.X) < 30), h('330')); c.put(m & (c.Y > 2) & (c.Y < 3.4) & (abs(c.X) < 34), h('300'))
    c.put(c.in_poly([(34, 4), (41, 6), (35, 8.6)]), h('023')); c.put(c.in_poly([(-22, 13), (-16, 13), (-12, 20), (-26, 20)]), h('112')); c.put(c.in_poly([(8, 13), (14, 13), (18, 20), (4, 20)]), h('112')); c.put((c.Y > 18.6) & (c.Y < 20) & c.a, h('023'))
    c.put(c.in_poly([(-38, 3), (-42, -6), (-37, -6), (-30, 1)]), h('300')); c.line(-40, -6, -40, 3, 1, h('112'))
    for x in (-44, ): c.put(c.in_poly([(-39, 3), (-43, 2), (-43, 10), (-37, 10)]), h('112'))
    c.outline(K); return c

# ---- title --------------------------------------------------------------------------------------------
GL = {'L': [[(0, 0), (0, 10), (6, 10)]], 'U': [[(0, 0), (0, 7), (1, 9.2), (3.5, 10), (6, 9.2), (7, 7), (7, 0)]], 'N': [[(0, 10), (0, 0), (7, 10), (7, 0)]], 'A': [[(0, 10), (3.8, 0), (7.6, 10)], [(1.6, 6.8), (6, 6.8)]],
      'R': [[(0, 10), (0, 0), (4.6, 0), (6.4, 1.2), (6.4, 4), (4.6, 5.4), (0, 5.4)], [(3, 5.4), (7, 10)]], 'T': [[(0, 0), (8, 0)], [(4, 0), (4, 10)]], 'I': [[(0, 0), (0, 10)]]}
def word(c, text, x, y, k, gap, turn=0, slant=0):         # distance of every pixel to the strokes
    d = np.full(c.X.shape, 99.); ca, sa = np.cos(turn), np.sin(turn); x0, y0 = x, y
    for ch in text:
        for st in GL[ch]:
            P = [((x + a * k - b * k * slant), y + b * k) for a, b in st]; P = [(x0 + (a - x0) * ca - (b - y0) * sa, y0 + (a - x0) * sa + (b - y0) * ca) for a, b in P]
            for p, q in zip(P, P[1:]): d = np.minimum(d, c.dist(*p, *q))
        x += max(a for st in GL[ch] for a, b in st) * k + gap
    return d
def logo():
    c = Canvas(180, 92, clear=True); d = word(c, 'LUNAR', 21, 12, 2.85, 13.2, 0, .18)
    c.put(d < 8.4, h('001')); c.put(d < 7.2, h('013')); c.put(d < 6, K); f = (c.Y - 7) / 38; m = d < 5
    c.shade(np.where(f < .52, f / .52, 0), h('013'), h('023'), h('133'), W3, W3, mask=m & (f < .52)); c.shade((f - .52) / .48, h('101'), h('202'), h('312'), h('332'), mask=m & (f >= .52)); c.put(m & (abs(f - .52) < .015), K); c.put(m & (d > 4) & (c.Y < 28), W3)
    d = word(c, 'TILT', 44, 61, 2.35, 15.5, -.10, .1)
    c.put(d < 7, h('100')); c.put(d < 6, h('200')); c.put(d < 4.8, h('310')); c.put(d < 3.4, h('320')); c.put(d < 1.6, h('332')); c.put(d < .8, W3)
    return c

def raw(c, name, keep=()):
    """16 colours, then two pixels per byte. The watch reads these straight into a buffer it never gives
    back: unpacking a PNG takes more than twice the room, and that is not always free in one piece."""
    p = f'{OUT}{name}.png'; c.save(p, keep=keep); im = Image.open(p); ix = np.array(im); os.unlink(p)
    n = int(ix.max()) + 1; t = np.array((im.getpalette() + [0] * 48)[:48]).reshape(16, 3) // 85; pal = [0xC0 | r << 4 | g << 2 | b if i < n else 0 for i, (r, g, b) in enumerate(t.tolist())]
    if 'transparency' in im.info: pal[0] = 0
    open(f'{OUT}{name}.bin', 'wb').write(bytes(pal) + (ix[:, ::2] << 4 | ix[:, 1::2]).astype(np.uint8).tobytes())

def main():
    os.makedirs(OUT, exist_ok=True); keep = [K, W3]
    for i, f in enumerate((bg_moon, bg_mars, bg_ice, bg_rock, bg_cave)):
        for plat, w, hh in (('emery', 216, 228), ('gabbro', 276, 260)):
            c = f(w, hh); u = {tuple(x) for x in c.im.reshape(-1, 3)}
            u2, n = np.unique(c.im.reshape(-1, 3), axis=0, return_counts=True); k = u2[np.argsort(-n)[:16]]; c.im = k[np.argmin(((c.im[..., None, :] - k) ** 2).sum(-1), -1)]     # the 16 most used
            if len(u) > 16: print(f.__name__, plat, len(u), 'colours, lost', [''.join(map(str, u2[j])) for j in np.argsort(-n)[16:]])
            if PRE: c.preview(f'{PRE}/bg{i}_{plat}.png', 1)
            raw(c, f'bg{i}~{plat}')
        t = texture(i); raw(t, f'tex{i}')
        if PRE: t.preview(f'{PRE}/tex{i}.png', 3)
    for s, nm in ((2, ''), (1, '_s')):
        a = sheet([lander(s, a) for a in ANGLES], 4, 26 * s, 26 * s); b = things(s); b.save(f'{OUT}things{nm}.png', keep=keep)
        if s == 1: a.save(f'{OUT}ship_s.png', keep=keep)
        else:
            for j in range(3): sheet([lander(s, a) for a in ANGLES[j * 4:j * 4 + 4]], 4, 52, 52).save(f'{OUT}ship{j}.png', keep=keep)
        if PRE: a.preview(f'{PRE}/ship{nm}.png', 4 * (3 - s)); b.preview(f'{PRE}/things{nm}.png', 6 // s)
    for f in (carrier, logo):
        c = f()
        raw(c, f.__name__, keep)
        if PRE: c.preview(f'{PRE}/{f.__name__}.png', 3)
main()
