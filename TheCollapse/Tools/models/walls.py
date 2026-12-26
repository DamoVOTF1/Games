"""Walls that somebody built: brick, rune-stone and iron-bound stone, and the door that goes in the last of them.

These are laid brick by brick, not sculpted, so every edge is straight and the triangles go where they can be seen.
Unlike the rock, they have their own colours: they are drawn like the things, not with a texture.
"""
from world import *

SIDE = np.tan(np.radians(30))  # half the width of a side, for every unit from the middle


def clipped(points, tags, way, far, tag):
    """What is left of a shape where p @ way <= far. Every edge keeps its tag, and the new one gets its own."""
    way = np.array(way, float)
    out, kept = [], []
    for i, a in enumerate(points):
        b = points[(i + 1) % len(points)]
        da, db = a @ way - far, b @ way - far
        if da <= 0:
            out.append(a), kept.append(tags[i])
            if db > 0:
                out.append(a + (b - a) * da / (da - db)), kept.append(tag)
        elif db <= 0:
            out.append(a + (b - a) * da / (da - db)), kept.append(tags[i])
    return out, kept


class Masonry:
    """Flat faces, each with a colour of its own."""

    def __init__(self, seed=0):
        self.rng = np.random.default_rng(seed)
        self.v, self.look = [], []

    def face(self, points, finish, shade=1.0, second=0.0):
        """A flat, bulging shape, given going round it as seen from outside. second is how much of its other colour it has."""
        colour = (finish.colour * (1 - second) + finish.second * second) * shade
        row = np.array([*np.clip(colour, 0, 1), finish.glow, finish.metal, finish.rough])
        for i in range(1, len(points) - 1):
            self.v += [points[0], points[i], points[i + 1]]
            self.look += [row] * 3

    def slab(self, frame, points, tags, low, high, finish, second=0.0, shade=1.0):
        """A brick with its edges taken off. tags are how far each edge is drawn in at the top. None is an edge that carries
        on round a corner of the hexagon."""
        at, u, w, n = frame
        flat = np.array(points)
        area = sum(a[0] * b[1] - a[1] * b[0] for a, b in zip(flat, np.roll(flat, -1, 0))) / 2
        if len(flat) < 3 or area < 9:
            return
        lines = []
        for i, tag in enumerate(tags):
            a, b = flat[i], flat[(i + 1) % len(flat)]
            e = b - a
            e = e / max(np.linalg.norm(e), 1e-9)
            inward = V(-e[1], e[0])
            lines.append((inward, inward @ a + (-(high - low) * SIDE if tag is None else tag)))
        top = []
        for i in range(len(lines)):
            (m, c), (k, d) = lines[i - 1], lines[i]
            grid = np.array([m, k])
            top.append(np.linalg.solve(grid, [c, d]) if abs(np.linalg.det(grid)) > 0.05 else flat[i])
        put = lambda q, h: at + u * q[0] + w * q[1] + n * h
        self.face([put(q, high) for q in top], finish, shade, second)
        for i, tag in enumerate(tags):
            if tag is not None:
                j = (i + 1) % len(flat)
                # The upper edges catch the light, and the lower ones are dirty.
                lit = shade * (1.18 if -(lines[i][0] @ V(w[2], 1) if n[2] < 0.5 else 1) > 0 else 0.9)
                self.face([put(flat[i], low), put(flat[j], low), put(top[j], high), put(top[i], high)], finish, lit, second)

    def bar(self, frame, a, b, half, low, high, finish, edge=1.0, ends=None, **more):
        """A straight strip from a to b."""
        a, b = V(*a), V(*b)
        way = (b - a) / np.linalg.norm(b - a)
        side = V(-way[1], way[0]) * half
        self.slab(frame, [a - side, b - side, b + side, a + side], [edge, ends if ends is not None else edge, edge, ends if ends is not None else edge], low, high, finish, **more)

    def round(self, frame, at, r, low, high, finish, sides=6, draw=None, **more):
        self.slab(frame, [V(at[0] + r * np.cos(a), at[1] + r * np.sin(a)) for a in np.arange(sides) * 2 * np.pi / sides], [r * 0.45 if draw is None else draw] * sides, low, high, finish, **more)

    def mark(self, frame, lines, h, glow, wide=2.0):
        """Something carved, with light in it: a dark groove, and the light down the middle of it. h is how high the stone is."""
        at, u, w, n = frame
        for half, up, finish in ((wide * 1.75, 0.25, GROOVE), (wide, 0.5, glow)):
            for line in lines:
                line = [V(*q) for q in line]
                for a, b in zip(line, line[1:]):
                    way = (b - a) / np.linalg.norm(b - a) * half * 0.8
                    side = V(-way[1], way[0]) * 1.25
                    self.face([at + u * q[0] + w * q[1] + n * (h + up) for q in (a - way - side, b + way - side, b + way + side, a - way + side)], finish)

    def mesh(self):
        v = np.array(self.v)
        f = np.arange(len(v)).reshape(-1, 3)
        n = np.cross(v[1::3] - v[::3], v[2::3] - v[::3])
        good = np.linalg.norm(n, axis=-1) > 1e-6
        n = np.repeat(n / np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-9), 3, 0)
        keep = np.repeat(good, 3)
        v, n, look = v[keep], n[keep], np.array(self.look)[keep]
        # Corners that are the same in every way are only kept once.
        _, first, back = np.unique(np.round(np.concatenate([v * 100, n * 90, look * 400], -1)).astype(np.int64), axis=0, return_index=True, return_inverse=True)
        return Mesh(v[first], n[first], look[first], back.reshape(-1, 3))


TOP = (V(0, 0, 0), V(1, 0, 0), V(0, 1, 0), V(0, 0, 1))
SIDES = [(V(0, 0, 0), V(-np.sin(a), np.cos(a), 0), V(0, 0, 1), V(np.cos(a), np.sin(a), 0)) for a in np.radians(range(0, 360, 60))]
GROOVE = Finish("3A3450", 0.9, amount=0)


def six(half):
    """The corners of a hexagon as wide as that from the middle to its sides."""
    r = half / np.cos(np.radians(30))
    return [V(r * np.cos(a), r * np.sin(a)) for a in np.radians(range(30, 390, 60))]


def core(m, half, high, finish):
    """What the bricks are stuck to."""
    c = six(half)
    m.face([V(*q, high) for q in c], finish)
    for k in range(6):
        a, b = c[k - 1], c[k]
        m.face([V(*a, -2), V(*b, -2), V(*b, high), V(*a, high)], finish)


def course(m, k, low, high, joints, lay, inside, edge=1.6, gap=1.0):
    """One row of bricks on side k. lay(points, tags, which) lays each. They go on round the corners."""
    c = inside * SIDE
    cuts = [-c, *joints, c]
    for i, (a, b) in enumerate(zip(cuts, cuts[1:])):
        first, last = i == 0, i == len(cuts) - 2
        a, b = a + (0 if first else gap), b - (0 if last else gap)
        # The brick that goes round the corner is the last on one side and the first on the next.
        which = (k + 1) % 6 if last else k if first else 10 + i + 5 * k
        lay([V(a, low + gap), V(b, low + gap), V(b, high - gap), V(a, high - gap)], [edge, None if last else edge, edge, None if first else edge], which)


# ---- Old brick: comes down if you are strong enough -----------------------------------------------------

BRICK = Finish("A24A34", 0.92, second="6A3024", amount=0)
BRICKPALE = Finish("B47050", 0.92, second="845040", amount=0)
MORTAR = Finish("8E8270", 1.0, amount=0)
HOLE = Finish("120C0A", 1.0, amount=0)


def brick_wall(seed):
    m = Masonry(seed)
    rng = m.rng
    inside, top = 55.5, 99.5
    core(m, inside, top, MORTAR)
    rows = 5
    tall = top / rows
    # A crack or two, running down from the top in steps.
    cracks = {}
    for k in rng.choice(6, 3, replace=False):
        x = rng.uniform(-18, 18)
        line = [x]
        for _ in range(rows):
            line.append(np.clip(line[-1] + rng.choice([-1, 1]) * rng.uniform(5, 13), -27, 27))
        cracks[k] = (line, rng.integers(0, 3))
    gone = {(rng.integers(0, 6), rng.integers(1, rows), 11 + rng.integers(0, 1)) for _ in range(4)}
    for row in range(rows):
        shift = (-1) ** row * 0.25 * inside * SIDE
        tones = {}
        for k in range(6):
            def lay(points, tags, which, k=k, row=row):
                out, second, pale = tones.setdefault(which, (58.6 + rng.uniform(-1.4, 1.4), rng.uniform(0, 1), rng.random() < 0.16))
                frame, finish = SIDES[k], BRICKPALE if pale else BRICK
                low, high = row * tall, (row + 1) * tall
                if any(k == a and row == b for a, b, _ in gone) and which >= 10 and None not in tags:
                    m.face([frame[0] + frame[1] * q[0] + frame[2] * q[1] + frame[3] * (inside + 0.2) for q in points], HOLE)
                    # Half of it is still in there.
                    points, tags = clipped(points, tags, (0.9, 0.5 * (-1) ** row), points[0][0] + 7 + points[0][1] * 0.5 * (-1) ** row, 0.6)
                    m.slab(frame, points, tags, inside, inside + 1.2, finish, 1.0, 0.8)
                    return
                points = [q if (None in (tags[i], tags[i - 1])) else q + rng.uniform(-0.7, 0.7, 2) for i, q in enumerate(points)]
                # Corners get knocked off.
                if None not in tags and rng.random() < 0.25:
                    s, t = rng.choice([-1, 1], 2)
                    middle = np.mean(points, 0)
                    points, tags = clipped(points, tags, (s, t), middle @ V(s, t) + rng.uniform(12, 16), 0.8)
                if k in cracks and row >= cracks[k][1]:
                    a, b = cracks[k][0][rows - row], cracks[k][0][rows - row - 1]
                    way = V(tall, -(b - a))
                    way /= np.linalg.norm(way)
                    at = V(a, low) @ way
                    for s in (1, -1):
                        m.slab(frame, *clipped(points, tags, way * s, at * s - 0.9, 0.7), inside, out + 0.5 * s, finish, second)
                else:
                    m.slab(frame, points, tags, inside, out, finish, second)
            half = inside * SIDE
            course(m, k, row * tall, (row + 1) * tall, [-half / 2 + shift, half / 2 + shift], lay, inside)
    # A row on end round the top, and what is inside laid flat.
    lost = set(rng.choice(24, 3, replace=False))
    for k in range(6):
        n, u = SIDES[k][3][:2], SIDES[k][1][:2]
        for i in range(4):
            finish = BRICKPALE if rng.random() < 0.16 else BRICK
            whole = [n * r + u * (r * SIDE * t) for r, t in ((59.6, -1), (59.6, 1), (42, 1), (42, -1))]
            a, b = 59.6 * SIDE * (i / 2 - 1), 59.6 * SIDE * (i / 2 - 0.5)
            points, tags = whole, [1.6, 1.0, 1.0, 1.0]
            points, tags = clipped(points, tags, u, b - (0.9 if i < 3 else -50), 1.2)
            points, tags = clipped(points, tags, -u, -a - (0.9 if i else -50), 1.2)
            for c in (0, 3):  # and a joint at the corners
                if i == c:
                    side = SIDES[(k + (1 if c else -1)) % 6][3][:2]
                    points, tags = clipped(points, tags, side - n, -1.0, 1.2)
            if k * 4 + i in lost:
                points, tags = clipped(points, tags, n, 48 + rng.uniform(0, 5), 1.0)
            m.slab(TOP, points, tags, top - 1.5, top + rng.uniform(2.2, 4.6), finish, rng.uniform(0, 1))
    line = rng.uniform(0, np.pi)
    way = V(np.cos(line), np.sin(line))
    for row in range(-3, 3):
        x = -60 + 14 * (row % 2)
        while x < 50:
            points, tags = [V(x + 0.9, row * 13.6 + 0.9), V(x + 27.1, row * 13.6 + 0.9), V(x + 27.1, row * 13.6 + 12.7), V(x + 0.9, row * 13.6 + 12.7)], [1.3] * 4
            for k in range(6):
                points, tags = clipped(points, tags, SIDES[k][3][:2], 41, 1.3) if points else (points, tags)
            high, second = top + rng.uniform(0.8, 3.4), rng.uniform(0, 1)
            finish = BRICKPALE if rng.random() < 0.16 else BRICK
            bent = 4 * (-1) ** row
            for s in (1, -1):
                if points:
                    m.slab(TOP, *clipped(points, tags, way * s, bent * s - 1.0, 0.8), top - 1, high, finish, second)
            x += 28
    # One or two that came out and were left there.
    for _ in range(2):
        a, spin, r = rng.uniform(0, 6.28), rng.uniform(0, np.pi), rng.uniform(8, 30)
        u = V(np.cos(spin), np.sin(spin), 0)
        frame = (V(r * np.cos(a), r * np.sin(a), 0), u, V(-u[1], u[0], 0), V(0, 0, 1))
        m.slab(frame, [V(-13, -6), V(13, -6), V(12, 6), V(-13, 6)], [0.9] * 4, top + 2, top + 11, BRICK, rng.uniform(0, 1), 1.1)
    return m


# ---- Rune-stone: only magic opens it ---------------------------------------------------------------------

PALESTONE = Finish("A49DBC", 0.55, second="837AA2", amount=0)
SEAM = Finish("4A4462", 0.9, amount=0)
VIOLET = Finish("A468FF", 0.3, glow=0.8, amount=0)
CYAN = Finish("58E4FF", 0.3, glow=0.8, amount=0)


def ringed(r, count, start=0.0, turn_=360.0):
    """Points round a circle."""
    return [(r * np.cos(a), r * np.sin(a)) for a in np.radians(np.linspace(start, start + turn_, count + 1))]


# Nobody's alphabet, and no sign that ever stood for anything: an eye, a snail, an egg-timer and a thing with a lid.
GLYPHS = [
    [ringed(5.5, 6, 30), [(-17, 0), (-8, 11), (8, 11), (17, 0), (8, -11), (-8, -11), (-17, 0)], [(0, 15), (0, 20)]],
    [[(-15, -15), (15, -15), (15, 11), (-10, 11), (-10, -5), (5, -5), (5, 2)], [(-15, 18), (-3, 18)]],
    [[(-13, 17), (13, 17), (-13, -17), (13, -17), (-13, 17)], [(-3, -11), (3, -11)], [(-19, 6), (-19, -6)], [(19, 6), (19, -6)]],
    [[(0, 19), (0, -19)], ringed(9, 6, 0), [(-17, 13), (-17, -13)], [(17, 13), (17, -13)]],
]


def rune_wall(seed):
    m = Masonry(seed)
    rng = m.rng
    inside, top, out = 57.5, 100.5, 59.8
    core(m, inside, top, SEAM)
    for low, high, joints in ((0, 25, [0]), (25, 74, [-23.5, 23.5]), (74, top, [0])):
        tones = {}
        for k in range(6):
            def lay(points, tags, which, k=k):
                m.slab(SIDES[k], points, tags, inside, out, PALESTONE, tones.setdefault(which, rng.uniform(0, 0.8)))
            course(m, k, low, high, joints, lay, inside, edge=1.3, gap=0.6)
    for k in range(6):
        at, u, w, n = SIDES[k]
        m.mark((at + V(0, 0, 49.5), u, w, n), GLYPHS[(k + seed) % 4], out, CYAN if (k + seed) % 2 else VIOLET, 1.6)
    up = top + 3.5
    for k in range(6):
        n, u = SIDES[k][3][:2], SIDES[k][1][:2]
        points = [n * r + u * (r * SIDE * t) for r, t in ((59.8, -1), (59.8, 1), (40.6, 1), (40.6, -1))]
        tags = [1.3] * 4
        for side in (1, -1):
            points, tags = clipped(points, tags, SIDES[(k + side) % 6][3][:2] - n, -0.7, 1.0)
        m.slab(TOP, points, tags, top - 1, up, PALESTONE, rng.uniform(0, 0.8))
        # Little marks round the edge.
        frame = (V(*(n * 50), 0), V(*u, 0), V(*-n, 0), V(0, 0, 1))
        m.mark(frame, [[[(-12, 0), (12, 0)]], [[(-13, 0), (-5, 0)], [(5, 0), (13, 0)]], [[(-12, 3), (0, -3), (12, 3)]]][(k + seed) % 3], up, VIOLET, 1.4)
    m.slab(TOP, six(39.8), [1.3] * 6, top - 1, up, PALESTONE, 0.1)
    m.mark(TOP, [ringed(33, 12, 15)], up, VIOLET, 1.7)
    spin = np.radians(60 * seed + 30)
    m.mark((TOP[0], V(np.cos(spin), np.sin(spin), 0), V(-np.sin(spin), np.cos(spin), 0), TOP[3]), GLYPHS[seed % 4], up, CYAN, 2.3)
    return m


# ---- Iron-bound stone, which nothing opens ----------------------------------------------------------------

DARKSTONE = Finish("5C5E66", 0.9, second="3E4048", amount=0)
DARKSEAM = Finish("1C1C20", 1.0, amount=0)
BAND = Finish("A0A4AA", 0.45, 0.7, second="96603C", amount=0)
RIVET = Finish("D0D2D4", 0.35, 0.7, second="B08058", amount=0)


def iron_stone(m, inside=56, out=59, top=99, rows=4):
    core(m, inside, top, DARKSEAM)
    tall = top / rows
    for row in range(rows):
        tones = {}
        for k in range(6):
            def lay(points, tags, which, k=k):
                tone, more = tones.setdefault(which, (m.rng.uniform(0, 1), m.rng.uniform(-0.8, 0.8)))
                m.slab(SIDES[k], points, tags, inside, out + more, DARKSTONE, tone)
            course(m, k, row * tall, (row + 1) * tall, [9.0 * (-1) ** row], lay, inside, edge=2.0, gap=0.9)


def rivets(m, frame, spots, high, r=3.0):
    for at in spots:
        m.round(frame, at, r, high - 0.3, high + 2.2, RIVET, 6, second=m.rng.uniform(0, 0.6))


def iron_wall(seed):
    m = Masonry(seed)
    rng = m.rng
    iron_stone(m)
    rust = lambda: rng.uniform(0, 0.75) ** 1.5
    top = 102.5
    for k in range(6):
        n, u = SIDES[k][3][:2], SIDES[k][1][:2]
        points = [n * r + u * (r * SIDE * t) for r, t in ((59.4, -1), (59.4, 1), (0, 0))]
        whole, tags = clipped(points, [2.0, 1.2, 1.2], -n, -31.5, 1.4)
        inner, more = clipped(points, [2.0, 1.2, 1.2], n, 30, 1.4)
        for side in (1, -1):
            way = SIDES[(k + side) % 6][3][:2] - n
            whole, tags = clipped(whole, tags, way, -1.0, 1.2)
            inner, more = clipped(inner, more, way, -1.0, 1.2)
        m.slab(TOP, whole, tags, 98, top + rng.uniform(-1, 1), DARKSTONE, rng.uniform(0, 1))
        m.slab(TOP, inner, more, 98, top + rng.uniform(-1, 1), DARKSTONE, rng.uniform(0, 1))
        side = SIDES[k]
        for low, high in ((14, 27), (66, 79)):
            c = 58 * SIDE
            m.slab(side, [V(-c, low), V(c, low), V(c, high), V(-c, high)], [1.0, None, 1.0, None], 58, 62, BAND, rust())
            rivets(m, side, [(x, (low + high) / 2) for x in (-25, 25)], 62)
        # Over the edge, and down to the upper band.
        m.slab(side, [V(-7.5, 78), V(7.5, 78), V(7.5, 104), V(-7.5, 104)], [1.0, 1.0, 1.0, 1.0], 58, 62.6, BAND, rust())
        rivets(m, side, [(0, 72.5)], 62.4, 4)
        frame = (V(0, 0, 0), side[3], V(-side[3][1], side[3][0], 0), V(0, 0, 1))
        m.slab(frame, [V(6, -7.5), V(62, -7.5), V(62, 7.5), V(6, 7.5)], [1.0, 1.2, 1.0, 0.0], top - 2, top + 2.6, BAND, rust())
        rivets(m, frame, [(30, 0), (51, 0)], top + 2.6, 3.6)
    m.round(TOP, (0, 0), 19, top, top + 5, BAND, 6, 1.6, second=0.25)
    m.round(TOP, (0, 0), 8, top + 4, top + 11, RIVET, 8, 4.0)
    return m


# ---- The way in: a door with a lock on it that nobody could miss --------------------------------------------

OAK = Finish("9C6636", 0.8, second="6A4020", amount=0)
OAKSEAM = Finish("1E120A", 1.0, amount=0)
BRASS = Finish("FFC43A", 0.25, 0.75, second="D88A1C", grain=9, amount=0.4)
KEYHOLE = Finish("0A0806", 0.9, amount=0)


def padlock(triangles):
    """Lying on its back, 40 across, with its shackle towards +Y."""
    s = Sculpt()
    s.add(box((0, -7, 8), (20, 16, 8), soft=3.5), BRASS)
    s.add(both(ring((0, 9, 8), 12.5, 4.2, squash=(1, 1.25)), lambda p: 7 - p[:, 1]), STEEL)
    s.add(disc((0, -4, 16), 4.6, 1.0), KEYHOLE)
    s.add(box((0, -11, 16), (2.2, 6, 1.0)), KEYHOLE)
    return s.carve((-24, -26, -2), (24, 32, 19), 0.8, triangles, weather=0.3)


def door():
    m = Masonry(7)
    rng = m.rng
    inside, top = 55.5, 98
    core(m, inside, top, OAKSEAM)
    c = inside * SIDE
    plain_ = BAND
    for k in range(6):
        side = SIDES[k]
        for i in range(4):
            a, b = -24 + 12 * i, -12 + 12 * i
            m.slab(side, [V(a + 0.5, 2), V(b - 0.5, 2), V(b - 0.5, 95), V(a + 0.5, 95)], [1.2] * 4, inside, 58 + rng.uniform(-0.5, 0.5), OAK, rng.uniform(0, 1))
        for s in (-1, 1):  # iron round the corners
            q = [V(24, 0), V(c, 0), V(c, 100), V(24, 100)]
            tags = [0.5, None, 0.5, 1.0]
            if s < 0:
                q, tags = [V(-c, 0), V(-24, 0), V(-24, 100), V(-c, 100)], [0.5, 1.0, 0.5, None]
            m.slab(side, q, tags, inside, 60.5, plain_, 0.15)
        for low, high in ((12, 22), (76, 86)):
            m.slab(side, [V(-25, low), V(25, low), V(25, high), V(-25, high)], [1.0] * 4, 57, 60.6, plain_, 0.3)
            rivets(m, side, [(-15, (low + high) / 2), (15, (low + high) / 2)], 60.6, 2.8)
        n, u = side[3][:2], side[1][:2]
        whole, tags = clipped([n * r + u * (r * SIDE * t) for r, t in ((60.5, -1), (60.5, 1), (0, 0))], [1.4, 0, 0], -n, -48, 1.2)
        m.slab(TOP, whole, tags, 97, 104, plain_, 0.15)
        rivets(m, (V(*(n * 54.5), 0), V(*u, 0), V(*-n, 0), V(0, 0, 1)), [(-18, 0), (18, 0)], 104, 3.0)
    for i in range(-4, 4):
        points, tags = [V(-60, i * 12 + 0.6), V(60, i * 12 + 0.6), V(60, i * 12 + 11.4), V(-60, i * 12 + 11.4)], [1.2] * 4
        for k in range(6):
            points, tags = clipped(points, tags, SIDES[k][3][:2], 48.5, 1.2) if points else (points, tags)
        m.slab(TOP, points, tags, top - 1, 101.5 + rng.uniform(-0.5, 0.5), OAK, rng.uniform(0, 1))
    m.bar(TOP, (0, -49), (0, 49), 6.5, 100, 104.5, plain_, second=0.3)
    m.bar(TOP, (-49, 0), (49, 0), 6.5, 100, 104.4, plain_, second=0.3)
    parts = [m.mesh().shade(0, rays=96)]
    # The biggest one is on top, for anybody looking down.
    parts.append(padlock(420).moved((2, -4, 103), turn((0, 0, 1), 0), 1.45))
    small = padlock(170)
    for k in range(6):
        at, u, w, n = SIDES[k]
        parts.append(small.moved(n * 57 + V(0, 0, 49), np.stack([u, w, n], -1), 0.85))
    return Mesh.join(parts)


WALLS = 3


def build_all(go=lambda name, mesh: mesh.save(name)):
    for kind, make in (("Brick", brick_wall), ("Rune", rune_wall), ("Iron", iron_wall)):
        for k in range(WALLS):
            go(f"Block_{kind}_{k}", make(k + 1).mesh().shade(0, rays=96))
    go("Block_Door", door())
