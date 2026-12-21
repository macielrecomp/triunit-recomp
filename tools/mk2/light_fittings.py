"""The light fittings of the MK2's Tower (sconces, candles on corbels) and Living Forest (lanterns): this project's own drawing, no ROM
data. Small solids (surfaces of revolution, bars along curves, plates) go into a depth buffer at SS x, are lit by their own flames and
averaged down to the game's pixels: one stamp an object, placed on whole pixels. Writes native/mk2/mk2_art_lights.hpp.
    python -B tools/mk2/light_fittings.py [--check]        needs numpy and scipy; a build does not run it"""
import sys
from functools import lru_cache
from pathlib import Path
import numpy as np, scipy.ndimage as nd
from scipy.cluster.vq import kmeans2
SS = 8; TILT = .24
IRON, WAX, STONE, WICK, BARK, PANE, BRASS = range(7)
V = np.array([0, -TILT, 1.]) / np.hypot(1, TILT)
def st(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def bez(*p, n=40):
    p = [np.array(q, float) for q in p]; t = np.linspace(0, 1, n)[:, None]
    while len(p) > 1: p = [p[i] * (1 - t) + p[i + 1] * t for i in range(len(p) - 1)]
    return p[0]
def spiral(c, r0, r1, a0, turns, z, n=60):
    t = np.linspace(0, 1, n); r = r0 + (r1 - r0) * t; a = a0 + turns * 2 * np.pi * t; return np.stack([c[0] + r * np.cos(a), c[1] + r * np.sin(a), np.full(n, z, float)], 1)
class Solid:
    """x right, y down, z to the viewer; one unit is a native pixel times `s`. (ox, oy): where the origin falls in the stamp."""
    def __init__(o, w, h, ox, oy, seed=1, s=1.):
        o.w, o.h, o.ox, o.oy, o.s = int(w), int(h), ox, oy, s; o.r = np.random.default_rng(seed); o.seed = seed; o.b = []; o.fl = []
    def put(o, P, N, mat, a=0., g=0.):
        P = P.reshape(-1, 3) * o.s; N = N.reshape(-1, 3); n = len(P); o.b.append((P, N, np.full(n, mat), np.broadcast_to(np.asarray(a, float), n) if np.ndim(a) == 0 else a.reshape(-1), np.broadcast_to(np.asarray(g, float), n) if np.ndim(g) == 0 else g.reshape(-1)))
    def rev(o, cx, cz, prof, mat, disp=None, top=None, g=0., arc=(0, 2 * np.pi)):
        """prof: (r, y) from the top's middle outwards and down."""
        p = np.array(prof, float); d = np.hypot(*np.diff(p, axis=0).T); k = 1.6 * SS * o.s; q = np.concatenate([np.linspace(p[i], p[i + 1], max(2, int(d[i] * k)), endpoint=False) for i in range(len(d))]); t = np.gradient(q, axis=0); t = nd.gaussian_filter1d(t, 1.2, axis=0); t /= np.linalg.norm(t, axis=1, keepdims=True) + 1e-9
        n = max(24, int(2 * np.pi * p[:, 0].max() * k)); th = np.linspace(*arc, n, endpoint=False); R = q[:, :1] + (disp(th[None], q[:, 1:]) if disp else 0) * (q[:, :1] > .05); c, s = np.cos(th)[None], np.sin(th)[None]; y = np.broadcast_to(q[:, 1:], R.shape if disp else (len(q), n)); R = np.broadcast_to(R, y.shape)
        P = np.stack([cx + R * c, y, cz + R * s], -1); nr = t[:, 1:] * np.ones_like(th)[None]; ny = -t[:, :1] * np.ones_like(th)[None]
        if disp: dR = np.gradient(R, th, axis=1) / np.maximum(R, .2); N = np.stack([nr * c + dR * s, ny - np.gradient(R, axis=0) * .0, nr * s - dR * c], -1)
        else: N = np.stack([nr * c, ny, nr * s], -1)
        N = N / (np.linalg.norm(N, axis=-1, keepdims=True) + 1e-9); o.put(P, N, mat, (y - (p[0, 1] if top is None else top)) * o.s, g)
    def tube(o, pts, rad, mat, square=0., g=0., twist=0., a=0.):
        pts = np.asarray(pts, float); d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))]; k = 1.7 * SS * o.s; m = max(6, int(d[-1] * k)); t = np.linspace(0, d[-1], m); C = np.stack([np.interp(t, d, pts[:, i]) for i in range(3)], 1); r = np.interp(t, np.linspace(0, d[-1], len(np.atleast_1d(rad))), np.atleast_1d(rad))
        T = np.gradient(C, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True) + 1e-9; ref = np.array([0, 0, 1.]); U = np.cross(T, ref); bad = np.linalg.norm(U, axis=1) < .2; U[bad] = np.cross(T[bad], [0, 1., 0]); U /= np.linalg.norm(U, axis=1, keepdims=True) + 1e-9; W = np.cross(T, U)
        n = max(14, int(2 * np.pi * r.max() * k)); f = np.linspace(0, 2 * np.pi, n, endpoint=False)[None] + (t * twist)[:, None]; f0 = np.linspace(0, 2 * np.pi, n, endpoint=False)[None]; e = 1 / np.maximum(np.abs(np.cos(f0)), np.abs(np.sin(f0))); q = r[:, None] * (1 + square * (e - 1)); cu, sv = np.cos(f), np.sin(f)
        P = C[:, None] + q[..., None] * (cu[..., None] * U[:, None] + sv[..., None] * W[:, None]); sh = np.sign(np.cos(f0)) * np.abs(np.cos(f0)) ** (1 + 5 * square), np.sign(np.sin(f0)) * np.abs(np.sin(f0)) ** (1 + 5 * square); ct, stw = np.cos(t * twist)[:, None], np.sin(t * twist)[:, None]; cu, sv = sh[0] * ct - sh[1] * stw, sh[0] * stw + sh[1] * ct
        N = cu[..., None] * U[:, None] + sv[..., None] * W[:, None]; N /= np.linalg.norm(N, axis=-1, keepdims=True) + 1e-9; o.put(P, N, mat, a, g)
    def ball(o, c, r, mat): a = np.linspace(0, np.pi, 12); o.rev(c[0], c[2], np.stack([np.sin(a) * r, c[1] - np.cos(a) * r], 1), mat)
    def patch(o, a, b, c, d, mat, centre, u=(0, 1), g=0.):
        """a b over c d (corners), its normal away from `centre`."""
        a, b, c, d = (np.array(q, float) for q in (a, b, c, d)); k = 1.6 * SS * o.s; nu = max(3, int(max(np.linalg.norm(b - a), np.linalg.norm(d - c)) * k)); nv = max(3, int(max(np.linalg.norm(c - a), np.linalg.norm(d - b)) * k)); U, W = np.meshgrid(np.linspace(0, 1, nu), np.linspace(0, 1, nv)); U, W = U[..., None], W[..., None]
        P = (a * (1 - U) + b * U) * (1 - W) + (c * (1 - U) + d * U) * W; N = np.cross(b - a + d - c, c - a + d - b); N = N / (np.linalg.norm(N) + 1e-9); mid = (a + b + c + d) / 4
        if N @ (mid - np.array(centre, float)) < 0: N = -N
        o.put(P, np.broadcast_to(N, P.shape), mat, U[..., 0], W[..., 0] + g)
    def loft(o, rows, mat, z0=0., yaw=0., ngon=None, cx=0., cz=0., g=0.):
        """rows: (y, half width, depth), a corbel out of the wall; with ngon: (y, radius), a many-sided body."""
        if ngon:
            an = yaw + np.arange(ngon) * 2 * np.pi / ngon
            for (y0, r0), (y1, r1) in zip(rows, rows[1:]):
                for i in range(ngon): f = lambda y, r, q: (cx + r * np.cos(an[q % ngon]), y, cz + r * np.sin(an[q % ngon])); o.patch(f(y0, r0, i), f(y0, r0, i + 1), f(y1, r1, i), f(y1, r1, i + 1), mat, (cx, (y0 + y1) / 2 - (.01 + 40 * (y0 == y1)) * (1 if r1 >= r0 else -1) * -1 if y0 == y1 else (y0 + y1) / 2, cz))
            return
        for (y0, w0, d0), (y1, w1, d1) in zip(rows, rows[1:]):
            c = (cx, (y0 + y1) / 2 + (30 if (d1 > d0 or w1 > w0) else -30) * (y0 == y1), 0); o.patch((cx - w0, y0, d0), (cx + w0, y0, d0), (cx - w1, y1, d1), (cx + w1, y1, d1), mat, c, g=g)
            for q in (-1, 1): o.patch((cx + q * w0, y0, z0), (cx + q * w0, y0, d0), (cx + q * w1, y1, z0), (cx + q * w1, y1, d1), mat, (cx, (y0 + y1) / 2, d0 / 2), g=g)
    def xy(o, p): p = np.asarray(p, float) * o.s; return (p[..., 0] + o.ox), (p[..., 1] + TILT * p[..., 2] + o.oy)
    def resolve(o):
        P, N, M, A, G_ = (np.concatenate([q[i] for q in o.b]) for i in range(5)); W, H = o.w * SS, o.h * SS; x = ((P[:, 0] + o.ox) * SS).astype(int); y = ((P[:, 1] + TILT * P[:, 2] + o.oy) * SS).astype(int); z = P[:, 2] - TILT * P[:, 1] * .0; k = (x >= 0) & (x < W) & (y >= 0) & (y < H); i = y[k] * W + x[k]; q = np.argsort(z[k], kind='stable'); i = i[q]
        own = np.full(W * H, -1); own[i] = np.nonzero(k)[0][q]; own = own.reshape(H, W); near = own.copy()
        for ax, sg in ((0, 1), (1, 1)):                                 # pinholes between samples
            hole = (near < 0) & (np.roll(near, 1, ax) >= 0) & (np.roll(near, -1, ax) >= 0); near = np.where(hole, np.roll(near, 1, ax), near)
        o.hit = near >= 0; j = np.where(o.hit, near, 0); o.P = P[j]; o.N = N[j]; o.M = np.where(o.hit, M[j], -1); o.A = A[j]; o.G = G_[j]; o.W, o.H = W, H; return o
    def tex(o, sig, k, sy=None):
        r = np.random.default_rng(o.seed * 101 + k); a = nd.gaussian_filter(r.normal(size=(o.H, o.W)), (sy or sig) * SS, mode='wrap'); return a / a.std()
    def shade(o, lights, amb=(.010, .010, .011), fills=()):
        """lights: (x, y, z, power, tint) in stamp units. Radiance per sample."""
        h = o.hit; bump = o.tex(.34, 1) * .30 + o.tex(.75, 2) * .22; gx, gy = nd.sobel(bump, 1) / 8 * SS * .42, nd.sobel(bump, 0) / 8 * SS * .42; rough = np.where(o.M == WAX, .10, np.where(o.M == STONE, 1.05, np.where(o.M == BARK, 1.5, .55))); N = o.N.copy(); N[..., 0] -= gx * rough; N[..., 1] -= gy * rough; N /= np.linalg.norm(N, axis=-1, keepdims=True) + 1e-9
        z = np.where(h, o.P[..., 2], 0); zf = nd.gaussian_filter(z, 1.3 * SS) / np.maximum(nd.gaussian_filter(h * 1., 1.3 * SS), .05); ao = np.clip(1 - .22 * np.maximum(zf - z, 0) / o.s, .22, 1)
        rust = st(.75, 2.1, o.tex(1.1, 3) + .45 * o.tex(.3, 4) + (1 - ao) * 1.6)[..., None]; ch = o.tex(.5, 5)[..., None]
        alb = np.zeros((o.H, o.W, 3)); F0 = np.zeros((o.H, o.W, 3)); ex = np.full((o.H, o.W), 20.); m = lambda q: (o.M == q)[..., None]
        alb = np.where(m(IRON), (1 - rust) * .026 + rust * np.array([.092, .042, .018]), alb); F0 = np.where(m(IRON), (1 - rust) * np.array([.52, .49, .46]) * (1 + .22 * ch) + rust * .06, F0); ex = np.where(o.M == IRON, 26 - 18 * rust[..., 0], ex)
        alb = np.where(m(BRASS), np.array([.16, .095, .028]) * (1 + .2 * ch), alb); F0 = np.where(m(BRASS), np.array([.62, .42, .17]), F0)
        alb = np.where(m(STONE), np.array([.150, .123, .097]) * np.clip(1 + .15 * o.tex(.40, 6) + .16 * o.tex(2.2, 7), .4, 1.6)[..., None], alb); F0 = np.where(m(STONE), .012, F0); ex = np.where(o.M == STONE, 8, ex)
        alb = np.where(m(BARK), np.array([.20, .145, .098]) * np.clip(1 + .5 * o.tex(.35, 8, 1.0), .2, 2)[..., None], alb); alb = np.where(m(WAX), np.array([.60, .46, .28]) * (1 + .05 * ch), alb); F0 = np.where(m(WAX), .035, F0); ex = np.where(o.M == WAX, 30, ex); alb = np.where(m(WICK), .012, alb)
        ao = ao * np.where(o.M == STONE, .22 + .78 * st(-.05, .75, o.G), 1)     # a moulding in the shade of the one above
        up = np.clip(.5 - .5 * N[..., 1], 0, 1); c = alb * np.array(amb) * (.5 + up)[..., None] * ao[..., None]
        for x, y, zz, p, tint in lights:
            L = np.array([x, y, zz]) - o.P; d2 = (L ** 2).sum(-1); L = L / np.sqrt(d2 + 1e-6)[..., None]; nl = (N * L).sum(-1); wrap = np.where(o.M == WAX, np.clip((nl + .45) / 1.45, 0, 1), np.clip(nl, 0, 1)); E = p / (d2 + 7) * np.where((o.M == IRON) | (o.M == BRASS), 4.2, np.where(o.M == STONE, 4.5, np.where(o.M == BARK, 4.0, .50))); Hh = L + V; Hh /= np.linalg.norm(Hh, axis=-1, keepdims=True) + 1e-9
            sp = np.clip((N * Hh).sum(-1), 0, 1) ** ex * (ex + 6) / 25 * np.clip(nl * 3, 0, 1); c = c + (E * ao)[..., None] * np.array(tint) * (alb * wrap[..., None] + F0 * sp[..., None])
        for d, p, tint in fills:                                        # far, soft light: the room, the other lamps
            d = np.array(d, float) / np.linalg.norm(d); nl = np.clip((N @ d + .15) / 1.15, 0, 1); Hh = d + V; Hh /= np.linalg.norm(Hh); sp = np.clip(N @ Hh, 0, 1) ** (ex * .5) * (ex * .5 + 6) / 25; c = c + p * ao[..., None] * np.array(tint) * (alb * nl[..., None] + F0 * sp[..., None])
        # wax lets its own flame through: brightest under the flame, amber and then dull further down
        g = o.G * np.exp(-np.maximum(o.A, 0) / 3.1); g2 = o.G * np.exp(-np.maximum(o.A, 0) / 9.); edge = .72 + .28 * np.clip(N[..., 2], 0, 1); return c + (m(WAX) * (edge * (.35 + .65 * ao))[..., None]) * (g[..., None] * np.array([.95, .43, .12]) + g2[..., None] * np.array([.13, .042, .008]))
def flame(o, x, y, h, w, lean=0., p=1.):
    """Radiance and cover of one flame, its foot at (x, y) of the stamp: dark blue foot, amber skin, white-gold heart."""
    yy, xx = (np.mgrid[0:o.h * SS, 0:o.w * SS] + .5) / SS; t = (y - yy) / h; q = np.clip(t, 0, 1); xc = x + lean * q ** 1.7 * h; wid = w * 1.95 * (q + .012) ** .50 * (1 - q) ** .82; d = np.abs(xx - xc) / np.maximum(wid, 1e-3); on = (t > 0) & (t < 1)
    skin = on * st(1.05, .72, d); mid = on * st(.92, .35, d) * st(.02, .20, t) * st(1., .70, t); heart = on * st(.66, .10, d) * st(.10, .30, t) * st(.80, .46, t); foot = on * st(.9, .3, d) * st(.24, .06, t)
    c = skin[..., None] * np.array([1.25, .36, .035]) * (.6 + .6 * q)[..., None] + mid[..., None] * np.array([1.6, .95, .17]) + heart[..., None] * np.array([1.5, 1.7, 1.05]) + foot[..., None] * np.array([-.5, -.05, .30]); return np.maximum(c, 0) * p, np.clip(skin * (.35 + .65 * st(.0, .25, t)), 0, 1)
def finish(o, c, fl):
    """Down to native pixels: colour times cover, cover, flames over the solids."""
    a = o.hit * 1.; c = np.where(o.hit[..., None], c, 0)
    for f, k in fl: c = c * (1 - k[..., None] * .9) + f; a = np.maximum(a, k)
    b = lambda v: v.reshape(o.h, SS, o.w, SS, -1).mean((1, 3)); return b(c), b(a)
def candle(o, x, z, base, r, h, power=1., lit=True, fh=6., thin=False):
    """Hand-made wax: uneven mouth, melted pool, drips with a bead at the end, a bent black wick."""
    R = o.r; top = base - h; n = R.integers(2, 5) if r > 1.4 else R.integers(1, 3); dr = [(R.uniform(0, 2 * np.pi) if i else R.uniform(.9, 2.2), R.uniform(.35, .95) * h * (.9 if i else .75), R.uniform(.20, .34)) for i in range(n)]; ph = R.uniform(0, 6)
    def disp(th, y):
        d = .05 * r * np.sin(2 * th + ph + y * .35) + .03 * r * np.sin(3 * th - y * .6)
        for a, L, w in dr:
            e = np.angle(np.exp(1j * (th - a))); u = y - top; body = np.exp(-(e / (w / max(r, 1) * 2.2)) ** 2); d = d + body * (.26 * st(L, L - .7, u) + .30 * np.exp(-((u - L) / .75) ** 2))
        return d
    o.rev(x, z, [(0, top + .55), (r * .62, top + .50), (r * .90, top - .05), (r * 1.0, top + .30), (r, base)], WAX, disp, top=top, g=power if lit else 0.)
    b = R.uniform(-.35, .35); wk = bez((x, top + .6, z), (x, top - .4, z), (x + b, top - 1.0, z), n=10); o.tube(wk, .17, WICK)
    if lit: o.fl.append((x + b * .6, top - .25, z, fh * R.uniform(.88, 1.14), r, R.uniform(-.09, .09), power))
def dish(o, x, y, z, r):
    """Drip pan with a rolled lip, the cup over it, the drop under it."""
    o.rev(x, z, [(0, y), (r * .75, y + .1), (r * .96, y - .45), (r * 1.10, y - .35), (r * 1.06, y + .15), (r * .62, y + .85), (r * .30, y + 1.2), (r * .34, y + 1.7), (r * .16, y + 2.3), (0, y + 2.7)], IRON)
def bake(o, warm=(1., .56, .22), lp=9., amb=(.012, .011, .011), fills=(((-.7, -.45, .75), .50, (1, .56, .25)), ((.85, -.1, .5), .15, (1, .56, .25)), ((0, -1, .45), .40, (1, .6, .3)))):
    o.resolve(); sx = o.s; L = [(x * sx, (y - fh * .5) * sx, (z + .3) * sx, lp * p * sx * sx, warm) for x, y, z, fh, r, le, p in o.fl]; c = o.shade(L, amb, fills); fl = []; out = []
    for x, y, z, fh, r, le, p in o.fl: X, Y = o.xy((x, y, z)); fl.append(flame(o, X, Y, fh * sx, (.80 + .16 * min(r, 3)) * sx, le, p)); out.append((X - o.ox, Y - o.oy - fh * .45 * sx, z * sx, p, r * sx))
    c, a = finish(o, c, fl); return dict(c=c, a=a, ox=o.ox, oy=o.oy, fl=out)

@lru_cache(None)
def sconce(seed, arms=5):
    """A forged wall branch: riveted plate, twisted stem, scrolled arms, pans, candles. Origin: the plate's middle, on the wall."""
    o = Solid(58, 66, 29, 33, seed); R = o.r
    o.loft([(-15, .3, .5), (-13, 1.5, .9), (-11, 3.0, 1.1), (-8.5, 1.9, 1.1), (-5, 2.8, 1.2), (4, 2.8, 1.2), (8, 1.9, 1.1), (11, 3.1, 1.1), (13.5, 1.5, .9), (16.5, .2, .5)], IRON)
    for y in (-10.8, -3.6, 10.8): o.ball((0, y, 1.3), .85, IRON)
    o.tube(bez((0, 4, 1), (0, 6, 7), (0, 9, 9), (0, 3, 10)), [1.15, 1.0], IRON, square=.6); o.ball((0, 7.2, 8.0), 1.75, IRON); spots = [(0, -5.5, 10)]; o.tube([(0, 4, 10), (0, -3, 10)], .95, IRON, square=1., twist=1.1)
    if arms == 5:
        for q in (-1, 1):
            o.tube(bez((q * .8, 7.4, 8), (q * 6, 15.5, 8), (q * 15.5, 15, 8), (q * 17, 4.5, 8)), [1.05, .82, .72], IRON, square=.35); o.tube(spiral((q * 11.2, 14.8), 3.1, .5, np.pi / 2 if q < 0 else np.pi / 2, .0 + 1.25 * q, 8.2), [.62, .42], IRON); o.tube(bez((q * .8, 6.4, 9), (q * 4, 11, 10.5), (q * 9.3, 10, 11), (q * 9, 1.2, 11)), [.95, .70], IRON, square=.35)
            o.tube(spiral((q * 4.4, 10.8), 2.0, .4, -np.pi / 2, -1.2 * q, 10.6), [.55, .38], IRON); spots += [(q * 17, 3.2, 8), (q * 9, 0, 11)]
    else:
        for q in (-1, 1):
            o.tube(bez((q * .8, 7.4, 8), (q * 5, 14.5, 9), (q * 12, 13, 9), (q * 12.2, 3.6, 9)), [1.10, .80], IRON, square=.35); o.tube(spiral((q * 7.4, 12.6), 2.8, .45, np.pi / 2, 1.3 * q, 9.2), [.62, .42], IRON); o.tube(bez((q * 1, 3.2, 9), (q * 4, 1.5, 9.5), (q * 8, 4.5, 9.3), (q * 11.4, 5.6, 9)), .52, IRON); spots.append((q * 12.2, 2.4, 9))
    for i, (x, y, z) in enumerate(spots):
        r = R.uniform(1.10, 1.32) if arms == 5 else R.uniform(1.45, 1.75); pr = 2.5 if arms == 5 else 3.0; dish(o, x, y, z, pr); o.rev(x, z, [(r * .8, y - 1.5), (r * 1.28, y - 1.5), (r * 1.18, y - .2), (r * 1.5, y)], IRON); hh = R.uniform(4.2, 8.6) + (1.3 if i == 0 else 0); candle(o, x, z, y - .4, r, hh, R.uniform(.88, 1.08), fh=R.uniform(5.4, 6.4))
        for _ in range(2): a = R.uniform(.3, 2.8); o.tube([(x + np.cos(a) * r * 1.2, y - 1.4, z + np.sin(a) * r * 1.2), (x + np.cos(a) * pr, y - .3, z + np.sin(a) * pr), (x + np.cos(a) * pr * 1.05, y + R.uniform(.6, 1.8), z + np.sin(a) * pr * 1.05)], [.34, .30, .36], WAX, a=5., g=.35)
    d = bake(o); d['pan'] = [(3.0 if arms != 5 else 2.5, None)] * len(d['fl']); return d
@lru_cache(None)
def shelf(seed, n=8, half=17):
    """A stone corbel out of the wall with church candles on it. Origin: the slab's top, on the wall."""
    D = 11; o = Solid(half * 2 + 16, 60, half + 8, 34, seed); R = o.r
    o.loft([(0, half, 0), (0, half, D), (.5, half + .3, D + .3), (2.8, half + .3, D + .3), (3.3, half - .2, D - .2)], STONE, g=1.)
    o.loft([(3.3, half - 1.6, D - 1.6), (5.0, half - 1.9, D - 1.8), (6.4, half - 3.4, D - 3.2)], STONE); o.loft([(6.4, half - 5.0, D - 4.6), (8.6, half - 5.6, D - 5.0)], STONE)
    for q in (-.52, .52): o.loft([(8.6, 2.6, D - 5.6), (10.5, 2.5, D - 6.2), (12.6, 2.0, 2.6), (13.6, 1.3, .8)], STONE, cx=q * half, g=.3)
    o.loft([(8.6, half - 7.2, 1.6), (10.6, half - 8.4, .8)], STONE)
    for _ in range(3): x, z = R.uniform(-half + 4, half - 4), R.uniform(5, 9); q = R.uniform(1.6, 3.4); o.rev(x, z, [(0, -.35), (q * .8, -.28), (q, 0)], WAX, lambda th, y, p=R.uniform(0, 6): .35 * np.sin(3 * th + p), g=.10, top=-2)
    xs = np.linspace(-half + 3.2, half - 3.2, n) + R.uniform(-.7, .7, n); order = R.permutation(n); tall = 1 - np.abs(xs) / (half + 4)
    for i in range(n):
        fat = (i + seed) % 3 == 0; r = R.uniform(2.0, 2.7) if fat else R.uniform(1.15, 1.7); h = (R.uniform(4.5, 9.5) if fat else R.uniform(7, 15.5)) * (.62 + .62 * tall[i]); z = R.uniform(2.6, 4.6) if not fat else R.uniform(6.4, 8.2); out = (i == (seed * 5) % n) and n > 6
        candle(o, xs[i], z, 0, r, h * (.55 if out else 1), 0. if out else R.uniform(.85, 1.1), lit=not out, fh=R.uniform(5.2, 6.6)); q = r * R.uniform(1.35, 1.7); o.rev(xs[i], z, [(r, -.7), (q * .92, -.25), (q, 0)], WAX, lambda th, y, p=R.uniform(0, 6): .22 * np.sin(4 * th + p), g=.12, top=-4)
    for _ in range(5): x = R.uniform(-half + 2, half - 2); L = R.uniform(1.6, 5.2); o.tube([(x, -.1, D - 1.6), (x, .0, D + .1), (x + R.uniform(-.2, .2), L, D + .15 - .22 * max(0, L - 2.6))], [.55, .48, .36, .52], WAX, g=.22, a=3.)
    d = bake(o, lp=8.); d['shelf'] = (half, D); return d

WARM = (1., .52, .19)
@lru_cache(None)
def lantern(seed, kind, s, side, off, chain=2, arm='iron', w=0):
    """An iron lantern on its own hook or bough, all one stamp. Origin: the trunk's edge at the hook's row; `side` +1 hangs to the right.
    kind: 4 square with horn panes, 6 six-sided with old glass, 0 round with wire guards."""
    Wd, Hg = int(2 * (off + 16 * s) + 12), int((22 + chain * 3.2 + 40) * s) + 16; oy = int(15 * s) + 8; o = Solid(Wd, Hg, Wd // 2, oy, seed, s); R = o.r; X = side * off / s; Zl = 0.
    # what holds it: spiked plate and bracket driven into the trunk, or a dead bough of the same tree
    if arm == 'iron':
        r0 = -side * 2.6; o.loft([(-3.6, .3, .8), (-2.4, 1.5, 1.2), (3, 1.4, 1.4), (9, 1.3, 1.2), (11.5, .3, .8)], IRON, cx=r0)
        for y in (-1.2, 7.6): o.ball((r0, y, 1.4), .75, IRON)
        o.tube(bez((r0, 0, 1), (r0 + side * 2, -1.6, 1), (X * .7, -2.2, .5), (X + side * 1.2, -1.2, 0)), [1.0, .72], IRON, square=.7); o.tube(spiral((X + side * 1.0, -2.9), 1.7, .4, np.pi / 2, -1.15 * side, 0), [.62, .4], IRON)
        o.tube(bez((r0, 8, 1), (r0 + side * 3.4, 7.5, .8), (X * .62, 4.0, .5), (X * .70, -1.8, .3)), [.80, .58], IRON, square=.4); o.tube(spiral((r0 + side * 3.8, 3.2), 1.7, .3, np.pi / 2, 1.2 * side, .7), [.45, .3], IRON); hook = -1.1
    else:
        p = [(-side * 5, 4.5, -1), (side * 1, 1.8, 0), (X * .45, .6, .6), (X * .72, -2.4, .3), (X * 1.0, -1.4, 0), (X + side * 5.5, -4.6, -.6)]; q = np.concatenate([np.linspace(a, b, 8, endpoint=False) for a, b in zip(np.array(p, float), np.array(p[1:], float))] + [np.array([p[-1]], float)]); q = nd.gaussian_filter1d(q, 2.2, axis=0, mode='nearest'); q[:, 1] += .25 * np.sin(np.arange(len(q)) * .9 + seed)
        o.tube(q, [3.1, 2.3, 1.8, 1.5, 1.15, .40], BARK); j = int(len(q) * .5); o.tube(bez(q[j], q[j] + (side * 1.5, -3.2, .5), q[j] + (side * 4.2, -5.2, .6)), [.95, .25], BARK); j = int(len(q) * .3); o.tube(bez(q[j], q[j] + (side * .5, 2.2, .8), q[j] + (side * 1.6, 3.6, 1)), [.8, .2], BARK)
        i = np.argmin(np.abs(q[:, 0] - X)); hook = q[i, 1] + .6; a = np.linspace(0, 2 * np.pi, 26); o.tube(np.stack([X + .30 * np.sin(2 * a), q[i, 1] + .15 + 1.75 * np.cos(a), q[i, 2] + 1.75 * np.sin(a)], 1), .42, IRON)
        hook += .9
    y = hook
    for k in range(chain):                                              # links, face on and edge on by turns
        a = np.linspace(0, 2 * np.pi, 22); u = .95 if k % 2 == 0 else .22; o.tube(np.stack([X + u * np.cos(a), y + 1.75 + 1.75 * np.sin(a), (.95 - u) * np.cos(a)], 1), .36, IRON); y += 2.75
    a = np.linspace(0, 2 * np.pi, 26); o.tube(np.stack([X + 1.75 * np.cos(a), y + 1.9 + 1.9 * np.sin(a), .5 * np.cos(a)], 1), .46, IRON); y += 3.5; T = y      # the ring, then the cap
    n = kind or 14; yaw = {4: .52, 6: .26, 0: 0.}[kind] + R.uniform(-.10, .10); A = {4: 5.9, 6: 5.3, 0: 4.7}[kind]; hb = {4: 11.5, 6: 12.5, 0: 11.}[kind]
    o.rev(X, 0, [(0, T), (.9, T), (1.5, T + .7), (1.35, T + 1.4), (1.35, T + 2.3)], IRON); roof = [(T + 2.0, 1.6), (T + 3.2, A * .52), (T + 5.0, A * .92), (T + 6.0, A * 1.24), (T + 6.7, A * 1.22)]; o.loft(roof, IRON, ngon=n, yaw=yaw, cx=X)
    t0, t1 = T + 6.6, T + 6.6 + hb; o.loft([(t0, A * 1.02), (t0 + 1.0, A * 1.02)], IRON, ngon=n, yaw=yaw, cx=X); o.loft([(t1 - .9, A * 1.02), (t1, A * 1.10), (t1, A * 1.26), (t1 + 1.1, A * 1.26), (t1 + 1.5, A * .95), (t1 + 2.4, A * .55), (t1 + 2.4, .1)], IRON, ngon=n, yaw=yaw, cx=X); o.rev(X, 0, [(.9, t1 + 2.3), (1.05, t1 + 3.0), (.45, t1 + 3.9), (0, t1 + 4.2)], IRON)
    an = yaw + np.arange(n) * 2 * np.pi / n; cor = lambda i, r, yy: (X + r * np.cos(an[i % n]), yy, r * np.sin(an[i % n]))
    for i in range(n):
        if kind: o.tube([cor(i, A * .99, t0), cor(i, A * .99, t1)], .74 if kind == 4 else .56, IRON, square=.5, g=2.)
        o.patch(cor(i, A * .93, t0 + .8), cor(i + 1, A * .93, t0 + .8), cor(i, A * .93, t1 - .6), cor(i + 1, A * .93, t1 - .6), PANE, (X, (t0 + t1) / 2, 0))
        if kind == 4: m = lambda yy, w=.5: tuple((np.array(cor(i, A * .97, yy)) + np.array(cor(i + 1, A * .97, yy))) / 2); o.tube([m(t0 + .5), m(t1 - .5)], .34, IRON, g=2.)
    if not kind:
        for v in (.30, .68): a = np.linspace(0, 2 * np.pi, 40); o.tube(np.stack([X + A * 1.06 * np.cos(a), np.full(40, t0 + hb * v), A * 1.06 * np.sin(a)], 1), .36, IRON, g=2.)
        for f in (.5, 1.57, 2.64): o.tube([(X + A * 1.06 * np.cos(f), t0, A * 1.06 * np.sin(f)), (X + A * 1.06 * np.cos(f), t1, A * 1.06 * np.sin(f))], .42, IRON, g=2.)
    o.resolve(); ch = R.uniform(3.2, 4.6); cr = 1.55; fh = 6.0; fy = t1 - .8 - ch; Lx, Ly = o.xy((X, fy - fh * .45, 0)); lw = 30 * s * s
    # iron by the light that leaves the panes: the trunk's side, the sill, the eave's underside, the chain
    c = o.shade([(X * s, (fy - 2) * s, 7.5 * s, lw, WARM), (X * s - side * 8 * s, (fy - 1) * s, 4 * s, lw * .8, WARM), (X * s + side * 9 * s, (fy - 1) * s, 5 * s, lw * .45, WARM)], (.020, .021, .024), (((-side * .8, .25, .6), .24, (1, .55, .22)), ((side * .55, -.75, .5), .09, (.80, .84, .95))))
    roofed = (o.P[..., 1] > T * s) & (o.P[..., 1] < (T + 6.9) * s) & (np.abs(o.P[..., 0] - X * s) < A * 1.4 * s); c = c * np.where((o.M == IRON) & (o.G > 1.5), .20, np.where(roofed, .55, 1))[..., None]     # the bars stand against their own light
    yy, xx = (np.mgrid[0:o.h * SS, 0:o.w * SS] + .5) / SS; dx, dy = (xx - Lx) / s, (yy - Ly) / s; pane = o.M == PANE; f, k = flame(o, *o.xy((X, fy, 0)), fh * s, 1.22 * s, R.uniform(-.05, .05))
    horn = 1.0 if kind == 4 else .50 if kind == 0 else .42              # horn spreads the light, glass shows the flame
    dirt = np.clip(.98 + .16 * o.tex(.55, 21) + .13 * o.tex(1.5, 22), .35, 1.35) * (1 - .10 * (o.tex(.16, 23, 1.3) > 1.2)); u, v = o.A, o.G; frame = st(0, .20, u) * st(1, .80, u) * st(-.02, .18, v) * st(1.04, .86, v); soot = 1 - .62 * st(.42, .0, v)
    r2 = dx ** 2 + (dy * .72) ** 2; glow = np.exp(-r2 / 7.) * (.35 + .45 * horn) + np.exp(-r2 / 30.) * .34 + .050; g = (glow * dirt * soot * (.30 + .70 * frame))[..., None]; amber = np.array([1.25, .43, .070]) * (1 - np.exp(-r2 / 9.))[..., None] + np.array([1.7, .92, .24]) * np.exp(-r2 / 9.)[..., None]
    body = (np.abs(dx) < cr * (1 + .10 * np.sin(dy * 1.9 + seed))) & (dy > fh * .45 - .2) & (dy < fh * .45 + ch); wax = body[..., None] * (np.array([1.0, .46, .13]) * np.exp(-(dy - fh * .45).clip(0) / 2.6)[..., None] + np.array([.16, .06, .015])) * (1 - .45 * (dx / cr).clip(-1, 1) ** 2)[..., None]
    see = 1 - .55 * horn; pc = g * amber * (.55 + .55 * horn) + see * (f * .95 + wax * (.8 if horn < 1 else .6)) * np.clip(dirt, .5, 1.1)[..., None]; pc = np.where(((k > .5) | body)[..., None], pc, pc + 0); c = np.where(pane[..., None], pc, c)
    a = o.hit * 1.; b = lambda q: q.reshape(o.h, SS, o.w, SS, -1).mean((1, 3)); ii = st(2.2, .3, np.where(pane, 9, nd.distance_transform_edt(~pane) / SS / s)); c = np.where(o.hit[..., None], c + ((o.M == IRON) * ii * .030 * np.exp(-r2 / 60.))[..., None] * np.array(WARM), 0)      # the thin edge of light where bar meets pane
    return dict(c=b(c), a=b(a), ox=o.ox, oy=o.oy, lamp=(Lx - o.ox, Ly - o.oy), cap=((t0 - fy + fh * .45) * s, A * 1.24 * s), sill=((t1 - fy + fh * .45) * s, A * 1.26 * s), box=((X * s, t0 * s, t1 * s, A * s)))

# The Tower's, by the window's middle: column, row, what.
FIT = [(-466, 163, lambda: shelf(31, 7, 15)), (-397, 97, lambda: sconce(23, 3)), (-334, 163, lambda: shelf(27, 8)), (-271, 97, lambda: sconce(21, 3)), (-208, 163, lambda: shelf(12, 8)), (-118, 106, lambda: sconce(3)), (-84, 163, lambda: shelf(9, 7, 14)),
       (84, 163, lambda: shelf(4, 7, 14)), (118, 106, lambda: sconce(8)), (208, 163, lambda: shelf(17, 9)), (271, 97, lambda: sconce(5, 3)), (334, 163, lambda: shelf(7, 7)), (397, 97, lambda: sconce(14, 3)), (466, 163, lambda: shelf(19, 8, 15))]
# The Forest's: (layer, the trunk's edges in the central camera, the side it hangs on, distance to that edge, the hook's row, scale, panes,
# holder, links, seed, light). A lantern goes only where its own trunk is seen when it is; the first, of the farthest plane, is not hung.
LAMP = [(2, 27, 42, 1, 6, 126, .52, 4, 'iron', 1, 41, .45), (4, 422, 443, 1, 8, 104, .68, 0, 'iron', 2, 43, .65), (4, 571, 592, -1, 9, 88, .74, 6, 'wood', 2, 44, .95), (6, 120, 147, -1, 12, 88, .88, 6, 'iron', 3, 45, 1.05), (8, 228, 263, 1, 13, 88, .97, 0, 'wood', 2, 47, 1.05),
        (12, 181, 235, -1, 14, 102, 1.16, 4, 'wood', 2, 48, 1.5), (12, 492, 547, -1, 13, 72, 1.10, 6, 'iron', 2, 46, 1.1), (12, 492, 547, 1, 14, 76, 1.12, 4, 'wood', 3, 52, 1.2), (15, 254, 321, 1, 17, 82, 1.42, 6, 'iron', 2, 49, 1.5), (15, 542, 609, -1, 15, 96, 1.38, 4, 'iron', 2, 50, 1.55), (15, 771, 838, -1, 16, 70, 1.42, 4, 'iron', 3, 51, 1.6),
        (12, -68, -14, -1, 14, 84, 1.14, 0, 'wood', 3, 55, 1.25), (15, -301, -234, -1, 16, 92, 1.40, 0, 'wood', 2, 53, 1.5), (15, -43, 24, -1, 16, 78, 1.36, 6, 'iron', 3, 54, 1.55)]
OUT = Path(__file__).resolve().parents[2] / 'native/mk2/mk2_art_lights.hpp'; tips = []; plain = flame
def flame(o, x, y, h, w, lean=0., p=1.):
    c, k = plain(o, x, y, h, w, lean, p); yy = (np.mgrid[0:o.h * SS, 0:o.w * SS][0] + .5) / SS; q = np.clip((y - yy) / h, 0, 1); tips.append((k * (1 + 2.99 * q), k)); return c, k
def stamp(make):
    """Cropped; the last plane: 0 no flame, 1 to 3 its foot to its tip."""
    tips.clear(); d = make(); h, w = d['a'].shape[:2]; lv = np.zeros((h, w)); b = lambda v: v.reshape(h, SS, w, SS).mean((1, 3))
    for t, k in tips: kk = b(k); lv = np.where(kk > .15, np.maximum(lv, np.clip(np.floor(b(t) / np.maximum(kk, 1e-6)), 1, 3)), lv)
    a = d['a'][..., 0]; on = a > 1 / 126; y = np.flatnonzero(on.any(1)); x = np.flatnonzero(on.any(0)); s = np.s_[y[0]:y[-1] + 1, x[0]:x[-1] + 1]; return d, d['c'][s], a[s], lv[s].astype(int), d['ox'] - x[0], d['oy'] - y[0]
wall = [(wx, y, stamp(m)) for wx, y, m in FIT]
trees = [(l, stamp(lambda l=l: lantern(l[10], l[7], l[6], l[3], l[4], l[9], l[8]))) for l in LAMP]
allc = np.concatenate([(s[1] / np.maximum(s[2], 1e-3)[..., None])[s[2] > 1 / 126] for s in [w[2] for w in wall] + [t[1] for t in trees]]); f = lambda c: np.clip(c, 0, 4) ** .4
pal, _ = kmeans2(f(allc), 256, seed=5, minit='++', iter=30); pal = pal[np.argsort(pal.sum(1))]; err = 0
def body(s):
    global err
    c, a, lv = s[1:4]; u = f(c / np.maximum(a, 1e-3)[..., None]); d = ((u[:, :, None] - pal) ** 2).sum(-1); i = d.argmin(-1); k = np.round(a * 63).astype(int); err = max(err, float(np.sqrt(d.min(-1)[k > 0]).mean())); out = []; run = 0
    for ii, kk, ll in zip(i.ravel(), k.ravel(), lv.ravel()):            # a pixel: cover and flame, then colour; 0 and a count: nothing there
        if kk: out += ([0, run] if run else []) + [kk | ll << 6, ii]; run = 0
        else:
            run += 1
            if run == 255: out += [0, 255]; run = 0
    return out
L = ['#pragma once', '#include <cstdint>', "// The light fittings of the Tower (wall sconces, candles on corbels) and of the Living Forest (lanterns): this project's own", '// drawing, small solids modelled and lit by a script, nothing from the ROM. A stamp row by row: a cover (1 to 63, plus 64 x how high', '// up a flame, 1 to 3) and its colour in kInk; 0 and a count skip pixels.', 'namespace mk2art {', 'struct Flame { float x, y, z, power; };', 'struct Stamp { int16_t width, height, left, top; uint16_t data, size, flame, flames; float half, drop; };   // left, top: from its origin; half: a shelf\'s; drop: a pan\'s reach']
data = []; stamps = []; fl = []; F = lambda v: f'{v:.3f}'.rstrip('0').rstrip('.') or '0'
def add(d, s, half, drop, lamps):
    b = body(s); stamps.append((s[1].shape[1], s[1].shape[0], -s[4], -s[5], len(data), len(b), len(fl), len(lamps), half, drop)); data.extend(b); fl.extend(lamps); return len(stamps) - 1
W = [(wx, y, add(s[0], s, s[0].get('shelf', (0, 0))[0], 0 if 'shelf' in s[0] else 1, [q[:4] for q in s[0]['fl'] if q[3] > 0])) for wx, y, s in wall]; R = []
for l, s in trees: d = s[0]; R.append((l[0], l[1], l[2], l[3], l[5], add(d, s, 0, 0, [(*d['lamp'], 0, l[11])]), d['cap'][0] / d['cap'][1], d['sill'][0] / d['sill'][1]))
assert len(data) < 65536 * 4, len(data)
wrap = lambda v, n: [', '.join(v[i:i + n]) + ',' for i in range(0, len(v), n)]
L[7] = L[7].replace('uint16_t data, size,', 'uint32_t data, size; uint16_t')
L += ['inline constexpr float kInk[256][3] = {'] + wrap(['{%s}' % ', '.join(F(c) + 'f' if '.' in F(c) else F(c) for c in p ** 2.5) for p in pal], 8) + ['};', 'inline constexpr Flame kFlames[] = {'] + wrap(['{%s}' % ', '.join(F(c) + ('f' if '.' in F(c) else '') for c in q) for q in fl], 6) + ['};']
L += ['inline constexpr Stamp kStamps[] = {'] + wrap(['{%s}' % ', '.join(str(v) if isinstance(v, int) else F(v) + ('f' if '.' in F(v) else '') for v in s) for s in stamps], 4) + ['};']
HOME = {2: (0, 0, 0), 4: (1, .1855, 22), 6: (2, .407, 28), 8: (3, .555, 36), 12: (4, .703, 55), 15: (5, 1., 68)}   # a layer's depth, its pace against the camera, its trunks' width
HOMES = {4: (93, 239, 367, 505, 654), 6: (66, 301, 470, 662, 781), 8: (43, 247, 475, 774), 12: (244, 494, 805), 15: (143, 401, 698, 986, 1215)}
LANTERNS = ['struct Lantern { uint8_t layer; int8_t side; uint8_t stamp; int16_t home, y; float cap, sill; };   // on the Forest\'s trunks, the far ones first: the trunk (by its left edge, Frame::shift) and the side it hangs on, the hook\'s row', 'inline constexpr Lantern kLanterns[] = {']
for L0, x0, x1, side, y, s, cap, sill in sorted(R, key=lambda r: r[0]):
    if L0 == 2: continue                                                # the farthest plane jumps 65 columns at a time in the arcade: a lantern there would jump too
    d, pace, _ = HOME[L0]; at = x0 + pace * 444; home = min(HOMES[L0], key=lambda h: abs(h - at)); assert abs(home - at) < 3, (L0, x0, at, home); LANTERNS.append(f'    {{{d}, {side}, {s}, {home}, {y}, {F(-float(cap))}f, {F(float(sill))}f}},')
LANTERNS.append('};')
L += ['struct Fitting { int16_t x, y; uint8_t stamp; };   // on the Tower\'s wall: columns from the window\'s middle, row', 'inline constexpr Fitting kFittings[] = {'] + wrap(['{%d, %d, %d}' % w for w in W], 8) + ['};', *LANTERNS, 'inline constexpr uint8_t kStampData[] = {'] + wrap([str(v) for v in data], 40) + ['};', '}  // namespace mk2art']
text = '\n'.join(L) + '\n'; print(len(stamps), 'stamps', len(data), 'bytes; colour error', round(err, 4), 'flames', len(fl))
if '--check' in sys.argv: sys.exit('mk2_art_lights.hpp is not what this script writes' if OUT.read_text('utf-8') != text else 0)
OUT.write_text(text, 'utf-8', newline='\n')
