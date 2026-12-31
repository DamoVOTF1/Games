"""What years do to a ship: burns, holes, plates that came off something else, and everything that was mended in a hurry.

All of it works on a ship that is already built. It finds the hull by looking for it from outside, so nothing here has to be told where
the surface is, only which way to look from.
"""
import numpy as np

import parts as P
from shipkit import Paint, V, spin, unit

GUTS = [Paint("33383a", 0.6, 0.5), Paint("50544f", 0.6, 0.45), Paint("6d6656", 0.55, 0.5), Paint("1b1c1d", 0.7, 0.5)]
SOOT = Paint("17120f", 0.25, 0.92, vary=0.05)
WELD = Paint("a7a49b", 0.85, 0.38, vary=0.12)
# Plates out of the stores, and out of other ships: primer, bare steel, somebody else's paint
SPARES = [Paint("7a4a34", 0.10, 0.72, vary=0.10), Paint("9aa0a2", 0.80, 0.36, vary=0.06), Paint("b9b09a", 0.10, 0.58, vary=0.05), Paint("56604f", 0.12, 0.62, vary=0.06), Paint("4d555b", 0.3, 0.5, vary=0.06), Paint("8c6a2c", 0.12, 0.6, vary=0.06)]


class Skin:
    """The outside of a ship, for finding places on. Made once, and again after anything big has changed."""

    def __init__(self, s):
        q = np.array(s.quads, float)
        self.a = np.concatenate([q[:, 0], q[:, 0]])
        self.b = np.concatenate([q[:, 1], q[:, 2]])
        self.c = np.concatenate([q[:, 2], q[:, 3]])
        n = np.array(s.norms, float).mean(1)
        self.n = np.concatenate([n, n])
        look = np.array(s.look)
        glass = (look[:, 5] < 0.10) | (look[:, 3] > 0.02)
        self.clear = np.concatenate([glass, glass])      # windows and lamps, which are kept clean
        self.window = False                              # whether the last thing found was one

    def hit(self, start, way):
        """The first thing in that direction: where, and which way it faces. None if there is nothing."""
        start, way = V(*start), unit(V(*way))
        e1, e2 = self.b - self.a, self.c - self.a
        h = np.cross(way, e2)
        d = (e1 * h).sum(1)
        good = np.abs(d) > 1e-9
        f = np.where(good, 1 / np.where(good, d, 1), 0)
        s = start - self.a
        u = f * (s * h).sum(1)
        q = np.cross(s, e1)
        v = f * (q @ way)
        t = f * (e2 * q).sum(1)
        ok = good & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 1e-3)
        if not ok.any():
            return None
        k = np.where(ok)[0][np.argmin(t[ok])]
        n = unit(self.n[k])
        self.window = bool(self.clear[k])
        return start + way * t[k], n if n @ way < 0 else -n


def corners(s, xs, size, skin=None, middle=0.0, ways=((1, 0.8), (1, -0.8)), far=2000.0, paint=P.GREY):
    """A block of jets on each corner, at each of these places along the ship: what it needs to turn and slide any way there is."""
    skin = skin or Skin(s)
    for x in xs:
        for y, z in ways:
            for side in (1, -1):
                out = unit(V(0, y * side, z))
                found = skin.hit(V(x, 0, middle) + out * far, -out)
                if found:
                    P.jets(s, found[0] + found[1] * 0.14 * size, unit(found[1] + out * 0.6), size, paint)


def near(s, at, r, facing=None):
    """Which quads have anything to do with somewhere, as a mask."""
    q = np.array(s.quads, float)
    mid = q.mean(1)
    big = np.linalg.norm(q - mid[:, None], axis=-1).max(1)
    ok = np.linalg.norm(mid - at, axis=1) < r + big
    if facing is not None:
        ok &= np.array(s.norms, float).mean(1) @ facing > 0.25
    return ok


def split(s, which, size):
    """Cuts quads into pieces no bigger than size, so that part of one can be burnt or gone."""
    quads, norms, look = [], [], []
    for i in range(len(s.quads)):
        if not which[i]:
            quads.append(s.quads[i]), norms.append(s.norms[i]), look.append(s.look[i])
            continue
        a, b, c, d = s.quads[i]
        na, nb, nc, nd = s.norms[i]
        if np.array_equal(c, d):
            quads.append(s.quads[i]), norms.append(s.norms[i]), look.append(s.look[i])
            continue
        nu = int(np.clip(np.ceil(max(np.linalg.norm(b - a), np.linalg.norm(c - d)) / size), 1, 24))
        nv = int(np.clip(np.ceil(max(np.linalg.norm(d - a), np.linalg.norm(c - b)) / size), 1, 24))
        p = lambda u, v: (a * (1 - u) + b * u) * (1 - v) + (d * (1 - u) + c * u) * v
        n = lambda u, v: unit((na * (1 - u) + nb * u) * (1 - v) + (nd * (1 - u) + nc * u) * v)
        for j in range(nu):
            for k in range(nv):
                uv = ((j / nu, k / nv), ((j + 1) / nu, k / nv), ((j + 1) / nu, (k + 1) / nv), (j / nu, (k + 1) / nv))
                quads.append(tuple(p(*e) for e in uv)), norms.append(tuple(n(*e) for e in uv)), look.append(s.look[i])
    s.quads, s.norms, s.look = quads, norms, look


def frame(out, along=(1, 0, 0)):
    out = unit(out)
    side = V(*along) - out * (V(*along) @ out)
    side = unit(side) if np.linalg.norm(side) > 0.1 else unit(np.cross(out, V(0, 0, 1)))
    return np.stack([side, np.cross(out, side), out], 1)


def wound(s, skin, rng, start, way, r, stretch=1.0, under=None, fine=1.5):
    """Something went in here. The armour is gone, its edge is torn and bent outwards, and what was behind it is burnt."""
    found = skin.hit(start, way)
    if not found:
        return
    at, out = found
    rot = frame(out)
    split(s, near(s, at, r * 1.5 * max(1, stretch), out), fine)
    q = np.array(s.quads, float)
    mid = q.mean(1)
    flat = (mid - at) @ rot
    angle = np.arctan2(flat[:, 1], flat[:, 0] / stretch)
    ripple = 1 + sum(rng.uniform(0.05, 0.16) * np.sin(angle * k + rng.uniform(0, 6.28)) for k in (2, 3, 5, 9, 13))
    away = np.hypot(flat[:, 0] / stretch, flat[:, 1]) / (r * ripple)
    look = np.array(s.look)
    skinned = under is None or np.abs(look[:, :3] - under.colour).max(1) > 0.02
    skinned = np.abs(look[:, :3] - under.colour).max(1) > 0.012 if under is not None else np.ones(len(look), bool)
    facing = np.array(s.norms, float).mean(1) @ out > 0.25
    gone = (away < 1) & (np.abs(flat[:, 2]) < 2.4 + r * 0.12) & skinned & (facing | (np.linalg.norm(q[:, 0] - q[:, 2], axis=1) < fine * 2.5))
    keep = ~gone
    s.quads = [x for x, k in zip(s.quads, keep) if k]
    s.norms = [x for x, k in zip(s.norms, keep) if k]
    s.look = [x for x, k in zip(s.look, keep) if k]
    put = lambda u, v, w: at + rot @ V(u * stretch, v, w)
    # Ribs and stringers, some of them bent out of the way
    step = max(1.6, r / 3.2)
    for k in np.arange(-r + step / 2, r, step):
        half = np.sqrt(max(r * r - k * k, 0.01)) * 0.96
        bend = rng.uniform(-0.25, 0.9) * (rng.random() < 0.5)
        s.tube([put(k, -half, -0.5), put(k + rng.uniform(-0.3, 0.3), 0, -0.4 + bend), put(k, half, -0.5)], 0.16 + 0.02 * r, GUTS[k.astype(int) % 3 if hasattr(k, "astype") else 0], sides=5, caps=False)
    for k in np.arange(-r * 0.7, r * 0.8, step * 1.7):
        half = np.sqrt(max(r * r - k * k, 0.01)) * 0.9
        s.block(put(0, k, -0.75), (half * stretch, 0.16, 0.30), GUTS[3], rot)
    for _ in range(int(5 + r * 1.2)):
        u, v = rng.uniform(-0.72, 0.72, 2) * r
        s.block(put(u, v, -0.4), rng.uniform(0.25, 0.9, 3) * V(1.4, 1, 0.6), GUTS[rng.integers(4)], rot @ spin(rng.normal(size=3), rng.uniform(0, 50)))
    # Pipes that end in the air
    for _ in range(2 + int(r / 5)):
        u, v = rng.uniform(-0.6, 0.6, 2) * r
        s.tube([put(u, v, -0.8), put(u + 0.6, v, 0.2), put(u + rng.uniform(0.8, 2.4), v + rng.uniform(-1, 1), rng.uniform(0.2, 1.4))], rng.uniform(0.08, 0.2), GUTS[rng.integers(3)], sides=6)
    # The edge, peeled back
    count = int(9 + r * 1.6)
    for k in range(count):
        a = (k + rng.uniform(-0.3, 0.3)) / count * 2 * np.pi
        o = V(np.cos(a), np.sin(a), 0)
        lift, long = rng.uniform(15, 75), rng.uniform(0.35, 1.0) * min(3.2, 0.5 + r * 0.16)
        t = np.stack([o, np.cross(V(0, 0, 1), o), V(0, 0, 1)], 1) @ spin((0, 1, 0), -lift + 180)
        p = put(np.cos(a) * r * 1.02, np.sin(a) * r * 1.02, 0.25)
        s.block(p + rot @ (t @ V(-long * 0.6, 0, 0)) * -1 * 0.0 + rot @ V(0, 0, long * 0.35), (long, np.pi * r / count * rng.uniform(0.5, 1.1), 0.09), SOOT if k % 3 else GUTS[1], rot @ t, taper=(0.7, 0.6))
    s.burns.append((at, None, r * 2.5 * max(1, stretch * 0.8), 0.97, rng.uniform(0, 100)))


def burn(s, at, r, much=0.85, to=None, seed=0.0):
    """Darkens the paint round somewhere, or along a line."""
    s.burns.append((V(*at), None if to is None else V(*to), r, much, seed))


def slash(s, skin, rng, points, way, wide, under=None):
    """What a beam leaves when it is dragged across armour: a trench with melted edges, right across everything in its way."""
    hits = []
    for a, b in zip(points, points[1:]):
        a, b = V(*a), V(*b)
        n = max(2, int(np.linalg.norm(b - a) / (wide * 1.1)))
        for k in range(n):
            if found := skin.hit(a + (b - a) * k / n, way):
                hits.append(found)
    if len(hits) < 3:
        return
    p = np.array([h[0] for h in hits])
    which = np.zeros(len(s.quads), bool)
    for at, out in hits:
        which |= near(s, at, wide * 1.6, out)
    split(s, which, max(0.8, wide * 0.45))
    q = np.array(s.quads, float)
    mid = q.mean(1)
    from scipy.spatial import cKDTree
    d, i = cKDTree(p).query(mid)
    ends = np.minimum(np.arange(len(p)), np.arange(len(p))[::-1]) / 4.0
    half = wide * 0.5 * np.clip(0.35 + ends[i], 0, 1) * (1 + 0.35 * np.sin(mid[:, 0] * 0.9) * np.sin(mid[:, 0] * 0.37 + 1))
    look = np.array(s.look)
    skinned = np.abs(look[:, :3] - under.colour).max(1) > 0.012 if under is not None else np.ones(len(look), bool)
    gone = (d < np.maximum(half, 0.4)) & skinned & (np.linalg.norm(q[:, 0] - q[:, 2], axis=1) < wide * 2.2)
    s.quads = [x for x, k in zip(s.quads, gone) if not k]
    s.norms = [x for x, k in zip(s.norms, gone) if not k]
    s.look = [x for x, k in zip(s.look, gone) if not k]
    # Metal that ran, and set again
    melt = [Paint("2a211b", 0.75, 0.30, vary=0.15), Paint("5b4a3c", 0.85, 0.28, vary=0.15), Paint("191614", 0.6, 0.4)]
    for k, ((a, na), (b, nb)) in enumerate(zip(hits, hits[1:])):
        if np.linalg.norm(b - a) > wide * 4:
            continue
        rot = frame(na, b - a)
        w = wide * 0.5 * np.clip(0.35 + min(k, len(hits) - k) / 4, 0, 1)
        for side in (-1, 1):
            j = rng.uniform(0.8, 1.25)
            s.tube([a + rot[:, 1] * side * w * j + na * 0.12, (a + b) / 2 + rot[:, 1] * side * w * rng.uniform(0.85, 1.2) + na * rng.uniform(0.1, 0.45), b + rot[:, 1] * side * w * j + nb * 0.12], rng.uniform(0.2, 0.5) * (0.5 + wide * 0.09), melt[rng.integers(3)], sides=6)
    s.burns.append((p[0], p[len(p) // 2], wide * 2.6, 0.97, 7.0))
    s.burns.append((p[len(p) // 2], p[-1], wide * 2.6, 0.97, 9.0))


def patch(s, skin, rng, start, way, long, wide, paint=None, lean=0.0, thick=0.35):
    """A plate over something nobody wants to talk about: laid on the hull, welded round the edge, and bolted. Follows the hull if it bends."""
    middle = skin.hit(start, way)
    if not middle:
        return False
    at, out = middle
    rot = frame(out) @ spin((0, 0, 1), lean)
    spots = {}
    for u in (-1, 0, 1):
        for v in (-1, 1):
            p = skin.hit(at + rot @ V(u * long, v * wide, 0) + out * 30, -out)
            if not p or skin.window or abs((p[0] - at) @ out) > min(2.2, 0.35 * wide) or p[1] @ out < 0.8:
                return False
            spots[u, v] = p[0]
    paint = paint or SPARES[rng.integers(len(SPARES))]
    level = max((p - at) @ out for p in spots.values()) + thick
    top = {k: p + out * (level - (p - at) @ out) for k, p in spots.items()}
    foot = {k: p - out * 0.4 for k, p in spots.items()}
    for u in (-1, 0):
        s.quad(top[u, -1], top[u + 1, -1], top[u + 1, 1], top[u, 1], paint, out=out)
        for v in (-1, 1):
            s.quad(foot[u, v], foot[u + 1, v], top[u + 1, v], top[u, v], paint, out=rot[:, 1] * v)
    for u in (-1, 1):
        s.quad(foot[u, -1], foot[u, 1], top[u, 1], top[u, -1], paint, out=rot[:, 0] * u)
    bead = min(0.09 + 0.012 * long, 0.42 * thick)
    for a, b in (((-1, -1), (1, -1)), ((1, -1), (1, 1)), ((1, 1), (-1, 1)), ((-1, 1), (-1, -1))):
        n = max(3, int(np.linalg.norm(top[a] - top[b]) / 2.2))
        path = [top[a] + (top[b] - top[a]) * k / n - out * rng.uniform(0.02, 0.10) + rot @ V(*rng.uniform(-0.05, 0.05, 2), 0) for k in range(n + 1)]
        s.tube(path, bead * rng.uniform(0.8, 1.2, n + 1), WELD, sides=5, caps=False)
    if long > 3:
        for u in np.linspace(-0.88, 0.88, max(3, int(long / 1.6))):
            for v in (-0.86, 0.86):
                s.block(at + rot @ V(u * long, v * wide, level + 0.05), (0.14, 0.14, 0.08), GUTS[1], rot)
    return True


def pock(s, skin, rng, start, way, r):
    """A hit that did not go through."""
    found = skin.hit(start, way)
    if not found or skin.window:
        return
    at, out = found
    a = rng.uniform(0, 1)
    s.turned(at, out, [(0.02, r * 1.5), (0.10 * r, r * 1.05), (0.16 * r, r * 0.92), (0.05 * r, r * 0.62), (0.03 * r, 0)], [SOOT, GUTS[1], GUTS[3], SOOT], sides=9, smooth=False)
    s.burns.append((at, None, r * (3.6 + a), 0.75, a * 50))


def scatter(s, skin, rng, count, box, way, make):
    """Tries places at random in a flat box outside the ship, looking in, until enough of them have worked."""
    low, high = V(*box[0]), V(*box[1])
    done = 0
    for _ in range(count * 6):
        if done >= count:
            break
        done += make(low + (high - low) * rng.uniform(size=3), V(*way)) is not False


def weather(v, n, look, burns, soot=()):
    """Every corner of a finished ship: what the burns have done to its paint, and dirt in general."""
    look = look.copy()
    dark = np.zeros(len(v))
    wave = lambda p, k, a: np.sin(p[:, 0] * k + a) * np.sin(p[:, 1] * k * 1.31 + a * 1.7) + np.sin(p[:, 2] * k * 1.13 + a * 0.6) * np.sin(p[:, 0] * k * 0.77 + a * 2.1)
    for at, to, r, much, seed in burns:
        reach = r * 1.5
        low, high = np.minimum(at, at if to is None else to) - reach, np.maximum(at, at if to is None else to) + reach
        k = np.where(((v > low) & (v < high)).all(1))[0]
        if not len(k):
            continue
        p = v[k]
        if to is None:
            d = np.linalg.norm((p - at) * V(0.8, 1, 1), axis=1)
        else:
            t = np.clip((p - at) @ (to - at) / max((to - at) @ (to - at), 1e-9), 0, 1)
            d = np.linalg.norm(p - at - t[:, None] * (to - at), axis=1)
        edge = 1 + 0.22 * wave(p, 9 / r, seed) + 0.12 * wave(p, 26 / r, seed + 3)
        dark[k] = np.maximum(dark[k], much * np.clip(1.25 - d / (r * np.maximum(edge, 0.3)), 0, 1) ** 1.3)
    char = np.array([0.012, 0.010, 0.009])
    rust = np.array([0.23, 0.085, 0.030])
    ring = np.clip(dark * 2.2, 0, 1) * np.clip(1.15 - dark * 1.5, 0, 1) * 0.8
    c = look[:, :3]
    c = c * (1 - ring[:, None]) + (c * 0.5 + rust * 0.5) * ring[:, None]
    c = c * (1 - dark[:, None]) + char * dark[:, None]
    look[:, :3] = c
    look[:, 3] = look[:, 3] * (dark < 0.35)
    look[:, 5] = np.clip(look[:, 5] + 0.35 * dark, 0, 1)
    look[:, 4] = look[:, 4] * (1 - 0.6 * dark)
    return look


def named(s, at, spare=0.0):
    """Whether somewhere is on top of a name, which nobody paints over."""
    return any(np.linalg.norm(V(*at) - p) < r + spare for p, r in s.names)


def soot(s, much=0.6):
    """Round every small jet, where it has been blowing on the paint."""
    for _, at, way, size in s.jets:
        s.burns.append((at - way * 0.25 * size, None, size * 0.62, much, size + at[0]))


def campaign(s, seed, big, much, holes=0, slashes=0, under=None, top=True):
    """What a few years in the fleet do. big is how long the ship is, in hundreds of metres or so: everything else goes by it. much is how
    hard the years were, from 0 to 1, holes how many times something got through, and slashes how many times it was a beam."""
    rng = np.random.default_rng(seed)
    p = np.array(s.quads).reshape(-1, 3)
    low, high = np.percentile(p, 3, axis=0), np.percentile(p, 97, axis=0)
    far = np.abs(p).max() * 1.5
    skin = Skin(s)

    def somewhere():
        kind = rng.integers(4)
        at = low + (high - low) * rng.uniform(0.04, 0.96, 3)
        k, sign = (1, 1) if kind == 0 else (1, -1) if kind == 1 else (2, 1) if kind == 2 else (2, -1)
        at[k] = far * sign
        way = V(0, 0, 0)
        way[k] = -sign
        return at, way
    done = 0
    for _ in range(400):
        if done >= int(46 * much):
            break
        at, way = somewhere()
        hit = skin.hit(at, way)
        long, wide = rng.uniform(0.5, 2.1) * big, rng.uniform(0.35, 0.95) * big
        if hit and not named(s, hit[0], long) and patch(s, skin, rng, at, way, long, wide, lean=rng.choice([0, 0, 0, 90, 5, -6]), thick=0.05 * big):
            done += 1
    done = 0
    for _ in range(300):
        if done >= holes:
            break
        at, way = somewhere()
        hit = skin.hit(at, way)
        r = rng.uniform(1.0, 2.2) * big
        if hit and not named(s, hit[0], r * 2) and hit[1] @ -way > 0.7:
            wound(s, skin, rng, at, way, r, rng.uniform(0.9, 1.3), under, fine=max(0.02, r * 0.17))
            done += 1
    skin = Skin(s)
    for _ in range(slashes):
        side = rng.choice([-1, 1])
        x = rng.uniform(low[0] * 0.6, high[0] * 0.3)
        long = rng.uniform(0.18, 0.3) * (high[0] - low[0])
        z = rng.uniform(low[2] * 0.3, high[2] * 0.4)
        lean = rng.uniform(-0.25, 0.25) * long
        slash(s, skin, rng, [(x + long * k / 5, side * far, z + lean * (k / 5 - 0.5)) for k in range(6)], (0, -side, 0), 1.5 * big, under)
    if slashes:
        skin = Skin(s)
    for _ in range(int(26 * much)):
        at, way = somewhere()
        run = rng.uniform(-1, 1, 3) * 1.6 * big * (1 - np.abs(way))
        for k in range(rng.integers(2, 7)):
            spot = at + run * k * 0.5 + rng.normal(size=3) * 0.25 * big * (1 - np.abs(way))
            hit = skin.hit(spot, way)
            if hit and not named(s, hit[0]):
                pock(s, skin, rng, spot, way, rng.uniform(0.07, 0.24) * big)
    for _ in range(int(9 * much)):
        at, way = somewhere()
        if hit := skin.hit(at, way):
            burn(s, hit[0], rng.uniform(2, 6) * big, rng.uniform(0.35, 0.7), seed=rng.uniform(0, 50))
