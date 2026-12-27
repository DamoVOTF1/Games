"""What is softer than rock: packed earth and sand, as blocks to dig through and as what is left on the floor.

The pictures Dirt and Sand hold only crumbs and grains, in grey. The colour of everything is on the model, so that a bone in
the earth can be white, and so are the bigger shapes: clods, layers, ripples, footprints. Both are the same on every kind of
floor. Some of the blocks have something in them that somebody lost.
"""
from kit import *

NORMALS = [V(np.cos(a), np.sin(a), 0) for a in np.radians([0, 60, 120])]
FLAT = np.array([1.0, 1.0, 0.0])


def reach(p):
    """How far out a point is, as a hexagon counts it. The side of a tile is at 60."""
    return np.max([np.abs(p @ n) for n in NORMALS], axis=0)


def clip01(x):
    return np.clip(x, 0, 1)


def ease(x):
    x = clip01(x)
    return x * x * (3 - 2 * x)


def lumps(p, size, seed, share=1.0):
    """Rounded lumps of all sizes, up to 1 high, on share of the places there could be one."""
    near, _, own = cells(p, size, seed)
    big = clip01((own - (1 - share)) / share)
    return np.where(own > 1 - share, (0.45 + 0.55 * big) * np.sqrt(clip01(1 - (near / (size * (0.42 + 0.30 * big))) ** 2)), 0)


def mix(a, b, t):
    return a + (b - a) * t[:, None]


class Soil(Sculpt):
    """A sculpture whose first part paints itself."""

    def __init__(self, body, paint, rough=0.97):
        super().__init__()
        self.paint, self.first = paint, body
        self.add(body, Finish("FFFFFF", rough))

    def finish(self, p):
        out = super().finish(p)
        here = np.argmin(np.stack([f(p) - 0.001 * k for k, (f, _, _) in enumerate(self.parts)]), 0) == 0
        out[here, :3] = self.paint(p[here])
        return out


def heap(height, low=-4.0):
    """Solid up to height, a function of points that only looks at X and Y."""
    def f(p):
        flat = p * FLAT
        h = height(flat)
        dx, dy = (height(flat + V(*e)) - h for e in ((0.8, 0, 0), (0, 0.8, 0)))
        return np.maximum((p[:, 2] - h) / np.sqrt(1 + (dx * dx + dy * dy) / 0.64), low - p[:, 2])
    return f


# ---- What people lose ---------------------------------------------------------------------------

STONE = Finish("9A948C", 0.8, second="57524C", grain=7, amount=0.8)
ROOT = Finish("A98A62", 0.85, second="5E4428", grain=5, amount=0.8)
OLDBONE = Finish("FFF4DC", 0.6, second="C8AE84", grain=6, amount=0.6)
GLASS = Finish("3FA85A", 0.12, second="1C6A34", grain=9, amount=0.6)
LEATHER = Finish("A8754A", 0.6, second="6A4528", grain=7, amount=0.7)
SOLE = Finish("38302A", 0.8, amount=0.3)
SHELL = Finish("FFE6DA", 0.35, second="F0A898", grain=4, amount=0.7)
STAR = Finish("FF8A50", 0.7, second="D8542C", grain=4, amount=0.6)
PAIL = Finish("FF4030", 0.35, second="D82818", amount=0.4)
TOY = Finish("40A8FF", 0.35, second="2078D8", amount=0.4)


def put(s, parts, at, spin=0, lean=0, side=0, size=1.0):
    rot = turn((0, 0, 1), spin) @ turn((0, 1, 0), lean) @ turn((1, 0, 0), side)
    for f, m in parts:
        s.add(moved(f, at, rot, size), m)


def bone():
    ends = [ball((sx * 17, sy * 4.2, 0), (5.4, 5.0, 4.6)) for sx in (-1, 1) for sy in (-1, 1)]
    return [(rod((-15, 0, 0), (15, 0, 0), 3.6), OLDBONE)] + [(e, OLDBONE) for e in ends]


def bottle():
    side = [(9.5, 0), (10, 2), (10, 24), (8.5, 28), (4.2, 34), (3.6, 44), (4.8, 44.5), (4.8, 48), (0, 48), (0, 0)]
    return [(spun(side), GLASS), (disc((0, 0, 13), 10.5, 7), Finish("F4E8C8", 0.8, second="B89C68", grain=5)), (disc((0, 0, 50), 3.1, 3.4), Finish("D0A468", 0.9))]


def boot():
    leg = melt(rod((0, 0, 8), (0, 0, 30), 8.5, 10), rod((0, 0, 7), (19, 0, 5), 8.4, 7), 5)
    return [(cut(leg, rod((0, 0, 26), (0, 0, 46), 7.4, 8)), LEATHER), (box((9, 0, -2.6), (19.5, 8.6, 2.6), soft=2), SOLE), (box((-3, 0, -5), (6.5, 7.8, 3.4), soft=1), SOLE),
            (ring((0, 0, 30.5), 9.6, 1.9), LEATHER), *[(rod((8.5 + k * 4.2, -5, 15.6 - k * 1.7), (8.5 + k * 4.2, 5, 15.6 - k * 1.7), 1.2), OLDBONE) for k in range(3)]]


def scallop():
    def f(p):
        a, r = np.arctan2(p[:, 1], p[:, 0]), np.hypot(p[:, 0], p[:, 1])
        out = 13 * np.sqrt(clip01(np.cos(a * 0.72))) + 0.9 * np.cos(a * 11)
        top = 5.0 * np.sqrt(clip01(1 - (r / 14.5) ** 2)) + 0.8 * np.cos(a * 11) * clip01(r / 8)
        return np.maximum(r - out, np.maximum(p[:, 2] - top, -3 - p[:, 2])) * 0.6
    return [(f, SHELL), (box((-1, 0, 1), (2.6, 5.5, 2), soft=1), SHELL)]


def starfish():
    return [(path([(0, 0, 1.5), (7 * np.cos(a), 7 * np.sin(a), 1.4), (15 * np.cos(a + 0.15), 15 * np.sin(a + 0.15), 0.4)], [5.2, 3.9, 1.7]), STAR) for a in np.radians(range(0, 360, 72))]


def bucket():
    return [(spun(vessel([(8, 0), (12, 20)], 1.4)), PAIL), (ring((0, 0, 20), 12.2, 1.4), PAIL), (disc((0, 0, 17), 10.8, 2.5), Finish("E8D2A4", 0.95)),
            (path([(12 * np.cos(a), 12 * np.sin(a) * 0.35, 20 + 13 * np.sin(a)) for a in np.linspace(0, np.pi, 9)], [0.95] * 9), OLDBONE)]


def castle():
    """What came out of the bucket."""
    wall = Finish("F0DDBC", 0.95, second="C4A880", grain=7, amount=0.6)
    top = [(box((9 * np.cos(a), 9 * np.sin(a), 21), (2.6, 3.0, 3.6), turn((0, 0, 1), np.degrees(a)), soft=0.8), wall) for a in np.radians(range(0, 360, 60))]
    return [(rough(spun([(0, -4), (14.5, -4), (11.5, 19), (0, 19)], soft=0.6), 5, 0.5), wall), *top, (rod((0, 0, 18), (0, 0, 40), 0.9), ROOT), (box((5.6, 0, 35.5), (5.4, 0.9, 4.2), soft=0.3), PAIL)]


def spade():
    return [(rod((0, 0, 2), (0, 0, 26), 1.9), TOY), (rod((0, -5, 27), (0, 5, 27), 2.1), TOY), (box((0, 0, -5), (1.5, 6.2, 8), soft=1.2), TOY)]


# ---- Earth ----------------------------------------------------------------------------------------

DAMP, EARTH, DRY, CLAY, CRUST = (hexcol(c) for c in ("4C3C2E", "705A44", "907A60", "9A8264", "3E3026"))


def dirt_block(seed, lost=None):
    """Earth that has been trodden down for a long time and is coming apart now: clods, layers, stones and roots, with
    crumbs that have come off it lying round the foot."""
    rng = np.random.default_rng(100 + seed)

    def bend(p):
        return p + 5.0 * np.stack([noise(p, 19, seed + 20 + k) for k in range(3)], -1)

    def roof(p):
        flat = p * FLAT
        # The rim has gone in places.
        gone = clip01(noise(flat, 34, seed + 6) * 1.6 + 0.35) * ease((reach(flat) - 34) / 24)
        return 92 + 5 * noise(flat, 44, seed) - 17 * gone

    def body(p):
        q = bend(p)
        low = clip01(1 - p[:, 2] / 26) ** 2
        layer = 1.7 * noise(np.stack([p[:, 0] * 0.12, p[:, 1] * 0.12, p[:, 2] + 3 * noise(p, 40, seed)], -1), 8, seed + 3)
        side = reach(p) - (56.5 + 2.5 * noise(p, 34, seed + 2) + layer + 9.0 * low)
        d = smax(side, p[:, 2] - roof(p), 9)
        d = d - 6.5 * lumps(q, 36, seed + 4, 0.8) - 3.4 * lumps(q, 20, seed + 5, 0.6) + 3.4
        return np.maximum(d * 0.66, -4 - p[:, 2])

    def paint(p):
        deep = p[:, 2] + 6 * noise(p, 36, seed) 
        c = mix(np.broadcast_to(EARTH, p.shape), DAMP, clip01(0.5 + 0.9 * noise(p, 30, seed + 11)) * 0.8)
        # Layers down the side: a pale one of clay, and a dark crust under the top.
        c = mix(c, CLAY, 0.75 * ease(1 - np.abs(deep - 44) / 9))
        c = mix(c, CRUST, 0.55 * ease(1 - np.abs(deep - 72) / 11))
        c = mix(c, CLAY, 0.45 * ease(1 - np.abs(deep - 17) / 5))
        return mix(c, DRY, lumps(bend(p), 20, seed + 5, 0.6) * 0.4)

    s = Soil(body, paint)
    for k in range(9):  # stones, on the edge where they show
        a, r = rng.uniform(0, 6.28), rng.uniform(3.4, 7.5)
        out = rng.uniform(15, 50) if k < 4 else 57
        at = V(out * np.cos(a), out * np.sin(a), 0)
        at[2] = roof(at[None])[0] + 0.5 if k < 4 else rng.uniform(16, 70)
        s.add(chiselled(ball(at, (r * 1.25, r, r * 0.85)), 8, 2.0, seed + k), STONE)
    for k in range(3):  # roots: over the rim and down the side
        a = rng.uniform(0, 6.28)
        way, off = V(np.cos(a), np.sin(a), 0), V(-np.sin(a), np.cos(a), 0)
        bow = rng.uniform(-14, 14, 4)
        top = roof((way * 40)[None])[0]
        spots = [way * 18 + off * bow[0] + V(0, 0, top - 1), way * 40 + off * bow[1] + V(0, 0, top + 2.5), way * 57 + off * bow[2] + V(0, 0, top - 8),
                 way * 62.5 + off * bow[3] + V(0, 0, top - rng.uniform(24, 36)), way * 61 + off * (bow[3] * 1.6) + V(0, 0, top - rng.uniform(42, 60))]
        s.add(path(curve(spots, 12), np.linspace(rng.uniform(1.8, 2.7), 0.8, 12)), ROOT)
    crumbs = Finish("8A6848", 0.97, second="4E3828", grain=9, amount=0.9)
    for k in range(9):
        a, r = rng.uniform(0, 6.28), rng.uniform(2.0, 5.2)
        out = rng.uniform(60, 68)
        s.add(chiselled(ball((out * np.cos(a), out * np.sin(a), r * 0.3), r), 6, 1.4, seed + 40 + k), crumbs)
    top = lambda x, y: roof(V(x, y, 0)[None])[0]
    if lost == "bone":
        put(s, bone(), (8, -14, top(8, -14) + 7), 35, -24, 10, 1.15)
    elif lost == "bottle":
        put(s, bottle(), (-8, 10, top(-8, 10) - 11), 70, 38, 0, 0.92)
    elif lost == "boot":
        put(s, boot(), (-10, 12, top(-10, 12) + 3), 305, 8, 76, 1.25)
    return s


def tread(p, at, way, long=9.5, wide=3.9):
    """A boot print: 1 where the sole went in, and a rim of what it pushed up."""
    c, s = np.cos(way), np.sin(way)
    x, y = (p[:, 0] - at[0]) * c + (p[:, 1] - at[1]) * s, -(p[:, 0] - at[0]) * s + (p[:, 1] - at[1]) * c
    ball_, heel = np.hypot((x - 3.6) / (long * 0.66), y / wide), np.hypot((x + 6.6) / (long * 0.38), y / (wide * 0.86))
    r = np.minimum(ball_, heel)
    return ease((1.12 - r) / 0.3), ease(1 - np.abs(r - 1.32) / 0.32)


def lying(seed, spill, rise):
    """The edge of what is left on the floor. It runs out over the tiles next to it, further in some places than others,
    and thins away into their cracks, so the hexagon does not show."""
    def f(flat):
        far = reach(flat)
        end = 63.5 + spill * clip01(0.45 + 0.9 * noise(flat, 21, seed) + 0.5 * noise(flat, 8, seed + 1))
        return rise - (rise + 5.0) * clip01((far - 58) / (end - 58)) ** 2.4
    return f


def spilt(s, rng, stuff, count, size):
    """Bits that got further than the rest."""
    for _ in range(count):
        a, out, r = rng.uniform(0, 6.28), rng.uniform(64, 77), rng.uniform(0.45, 1) * size
        s.add(ball((out * np.cos(a), out * np.sin(a), -0.6), (r * rng.uniform(1, 1.7), r, r * 0.55)), stuff)


def dirt_floor(seed=5):
    rng = np.random.default_rng(seed)
    edge = lying(seed, 15, 0.4)
    steps = [((-20, -17), 0.5), ((-3, 3), 0.7), ((11, 27), 0.55)]

    def height(flat):
        into, rim = (np.max(k, 0) for k in zip(*[tread(flat, at, way) for at, way in steps]))
        q = flat + 4 * np.stack([noise(flat, 15, seed + 30 + k) for k in range(3)], -1) * FLAT
        loose = 3.4 * lumps(q, 20, seed + 2, 0.45) + 2.0 * lumps(q, 11, seed + 3, 0.4)
        return edge(flat) + 1.4 * noise(flat, 27, seed + 4) + loose * (1 - into) * (1 - 0.6 * rim) - 3.4 * into + 2.0 * rim

    def paint(p):
        flat = p * FLAT
        into = np.max([tread(flat, at, way)[0] for at, way in steps], 0)
        c = mix(np.broadcast_to(EARTH, p.shape), DAMP, clip01(0.65 + 0.9 * noise(flat, 26, seed + 11)))
        c = mix(c, DRY, clip01((p[:, 2] - 0.6) / 3) * 0.5)
        c = mix(mix(c, DRY, 0.5 * np.max([tread(flat, at, way)[1] for at, way in steps], 0)), CRUST * 0.7, into)
        return mix(c, CRUST, 0.6 * ease((reach(flat) - 60) / 9))
    s = Soil(heap(height, -10), paint)
    for k in range(7):
        a, out, r = rng.uniform(0, 6.28), rng.uniform(12, 62), rng.uniform(1.8, 4.0)
        s.add(chiselled(ball((out * np.cos(a), out * np.sin(a), r * 0.2 + 0.6), (r * 1.2, r, r * 0.8)), 5, 1.2, seed + k), STONE)
    spilt(s, rng, Finish("5E4A38", 0.97, second="3A2C22", grain=9, amount=0.8), 14, 3.4)
    s.add(path(curve([(-46, 8, -1.0), (-30, 17, 2.2), (-14, 25, 1.4), (-2, 40, -1.2)], 10), np.linspace(1.7, 0.7, 10)), ROOT)
    return s


# ---- Sand -----------------------------------------------------------------------------------------

PALE, SAND, SHADY = (hexcol(c) for c in ("FFF6E4", "E0CDAC", "A48A68"))


def ripples(seed, way, wide=10.5):
    """Where on a ripple a point is, from 0 in the hollow to 1 on the crest. They wander, and fade out here and there."""
    def f(flat):
        q = flat + 7 * np.stack([noise(flat, 33, seed + k) for k in range(3)], -1) * FLAT + 1.8 * np.stack([noise(flat, 13, seed + 5 + k) for k in range(3)], -1) * FLAT
        t = ((q[:, 0] * np.cos(way) + q[:, 1] * np.sin(way)) / wide) % 1
        # Long on the side the wind comes from, short on the other.
        wave = np.where(t < 0.68, ease(t / 0.68), ease((1 - t) / 0.32))
        return wave, clip01(0.75 + 0.9 * noise(flat, 40, seed + 9))
    return f


def sand_block(seed, lost=None):
    """A heap that is only just standing up. It has run out at the foot, and more in some places than in others."""
    rng = np.random.default_rng(300 + seed)
    wave = ripples(seed, 0.5 + 1.1 * seed)
    peak = V(rng.uniform(-14, 14), rng.uniform(-14, 14), 0)
    fans = [(a + rng.uniform(-0.3, 0.3), rng.uniform(38, 60), rng.uniform(0.9, 1.35)) for a in rng.uniform(0, 6.28) + np.array([0, 1.9, 4.1])]

    def smooth(flat):
        far = 0.85 * reach(flat) + 0.15 * np.linalg.norm(flat, axis=-1)
        top = 90 - 0.0042 * ((flat - peak) ** 2).sum(-1) + 4 * noise(flat, 42, seed + 1)
        # Down the bank: steep where it starts, and flatter towards the foot.
        lip = 54 + 4.0 * noise(flat, 26, seed + 2)
        down = (far - lip) / (69 - lip)
        h = (top + 5) * (1 - clip01(down)) ** 1.1 - 5 - 60 * np.maximum(down - 1, 0)
        for a, high, steep in fans:
            at = V(np.cos(a), np.sin(a), 0) * 46
            r = np.linalg.norm(flat - at, axis=-1)
            h = smax(h, high * (1 - clip01(r * steep / 40)) ** 1.15 - 5 - 60 * np.maximum(r * steep / 40 - 1, 0), 5)
        return h

    def height(flat):
        w, much = wave(flat)
                # Only on top. Nothing lies still long enough on the bank.
        return smooth(flat) + (2.2 * w - 1.0) * much * ease((60 - reach(flat)) / 12) - 1.3 * clip01(noise(flat, 9, seed + 8)) * ease((reach(flat) - 48) / 8)

    def paint(p):
        flat = p * FLAT
        w, much = wave(flat)
        much = much * ease((60 - reach(flat)) / 12)
        c = mix(np.broadcast_to(SAND, p.shape), PALE, clip01(w * much * 1.1 - 0.1) * 0.85)
        c = mix(c, SHADY, (1 - w) * much * 0.42)
        # Damp lower down, where the air has not got to it.
        return mix(c, SHADY, 0.5 * ease(1 - (p[:, 2] + 9 * noise(p, 26, seed)) / 46))

    s = Soil(heap(height), paint)
    grit = Finish("B8AC9C", 0.7, second="6E665C", grain=4, amount=0.8)
    for k in range(6):
        a, out, r = rng.uniform(0, 6.28), rng.uniform(16, 66), rng.uniform(1.8, 3.8)
        at = V(out * np.cos(a), out * np.sin(a), 0)
        s.add(ball(at + V(0, 0, height(at[None])[0] + r * 0.15), (r * 1.3, r, r * 0.8)), grit)
    at = lambda x, y, up: (x, y, smooth(V(x, y, 0)[None])[0] + up)
    if lost == "shell":
        put(s, scallop(), at(6, -10, 3), 130, -28, 0, 1.05)
    elif lost == "star":
        put(s, starfish(), at(-8, 6, 1.6), 20, 8, 5, 1.05)
    elif lost == "bucket":
        put(s, castle(), at(-12, 8, -3), 15, 0, 0, 1.15)
        put(s, bucket(), at(14, -4, 9), -50, 82, 0, 1.15)
        put(s, spade(), at(-14, -24, 6), 120, 12, 14, 1.15)
    return s


def sand_floor(seed=8):
    edge = lying(seed, 17, 0.6)
    wave = ripples(seed, 0.9, 11.5)
    rng = np.random.default_rng(seed)
    steps = [((-22, -9), 0.1), ((-2, -20), 0.0), ((19, -8), 0.15)]

    def height(flat):
        w, much = wave(flat)
        into, rim = (np.max(k, 0) for k in zip(*[tread(flat, at, way) for at, way in steps]))
        calm = ease((66 - reach(flat)) / 14) * (1 - into) * (1 - 0.7 * rim)
        return edge(flat) + 1.1 * noise(flat, 34, seed + 3) + (2.0 * w - 0.9) * much * calm - 2.4 * into + 1.3 * rim

    def paint(p):
        flat = p * FLAT
        w, much = wave(flat)
        into = np.max([tread(flat, at, way)[0] for at, way in steps], 0)
        calm = ease((66 - reach(flat)) / 14) * (1 - into)
        c = mix(np.broadcast_to(SAND, p.shape), PALE, clip01(w * 1.1 - 0.1) * much * calm * 0.7)
        c = mix(c, SHADY, np.maximum((1 - w) * much * calm * 0.42, 0.5 * into))
        # Thin at the edges, so the dark underneath comes through.
        return mix(c, SHADY * 0.45, 0.8 * ease((reach(flat) - 61) / 10))
    s = Soil(heap(height, -10), paint)
    spilt(s, rng, Finish("F2E2C4", 0.97, second="C4AC88", grain=9, amount=0.6), 12, 4.0)
    for k in range(5):
        a, out, r = rng.uniform(0, 6.28), rng.uniform(16, 60), rng.uniform(1.5, 3.0)
        s.add(ball((out * np.cos(a), out * np.sin(a), 1.4), (r * 1.3, r, r * 0.8)), Finish("A89C8C", 0.7, second="5E564C", grain=4, amount=0.8))
    return s


# What is in each block. The first ones have nothing in them, and there should be a lot more of those about: see DrawCell in
# CollapseWorldModel.cpp.
IN_DIRT = (None, None, None, None, "bone", "bottle", "boot")
IN_SAND = (None, None, None, None, "shell", "bucket", "star")


def bare_bottom(mesh, low):
    """Nobody sees underneath."""
    f = mesh.f[mesh.v[mesh.f][:, :, 2].max(1) > low]
    used, f = np.unique(f, return_inverse=True)
    return Mesh(mesh.v[used], mesh.n[used], mesh.look[used], f.reshape(-1, 3))


def build_all(go=lambda name, mesh: mesh.save(name), only=""):
    room = ((-80, -80, -7), (80, 80, 142))
    for k in range(len(IN_DIRT)):
        if "Dirt" in only or not only:
            go(f"Block_Dirt_{k}", bare_bottom(dirt_block(11 * k + 1, IN_DIRT[k]).mesh(*room, 1.7, 2400, crease=75, weather=0.5), -3.5))
        if "Sand" in only or not only:
            go(f"Block_Sand_{k}", bare_bottom(sand_block(7 * k + 2, IN_SAND[k]).mesh(*room, 1.6, 2250, crease=60, weather=0.25), -3.5))
    low = ((-82, -86, -12), (82, 86, 10))
    if only in ("", "Dirt", "Floor"):
        go("Floor_Dirt", bare_bottom(dirt_floor().mesh(*low, 1.4, 1500, crease=45, weather=0.4), -9.5))
    if only in ("", "Sand", "Floor"):
        go("Floor_Sand", bare_bottom(sand_floor().mesh(*low, 1.4, 1500, crease=60, weather=0.2), -9.5))
