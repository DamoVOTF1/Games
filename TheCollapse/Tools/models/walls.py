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


# ---- What makes a house of it: windows, front doors and a roof ------------------------------------------------

PAINT = Finish("E8E2D2", 0.6, second="B8B09C", amount=0)
WARM = Finish("FFC860", 0.3, glow=0.75, amount=0)
CURTAIN = [Finish("B83A3A", 0.95, second="6E1C1C", amount=0), Finish("4A78B0", 0.95, second="284468", amount=0), Finish("6A9A4A", 0.95, second="3A5C28", amount=0)]
PETAL = [Finish("E84A6A", 0.7, amount=0), Finish("F0C83A", 0.7, amount=0), Finish("E8E4F4", 0.7, amount=0)]
LEAF = Finish("4A8A3A", 0.9, second="2C5A22", amount=0)
ARCANE = Finish("7FE0FF", 0.3, glow=0.8, amount=0)


def window(m, k, out, frame_=PAINT, light=WARM, curtain=None, box_=False, bars=None):
    """A window in the middle of side k, with somebody at home."""
    side = SIDES[k]
    m.slab(side, [V(-19, 34), V(19, 34), V(19, 84), V(-19, 84)], [1.2] * 4, out - 1, out + 2.2, frame_, 0.1)
    for x in (-8, 8):
        for z in (47.5, 70.5):
            m.slab(side, [V(x - 6.6, z - 9.6), V(x + 6.6, z - 9.6), V(x + 6.6, z + 9.6), V(x - 6.6, z + 9.6)], [0.0] * 4, out + 2.0, out + 2.6, light)
    if curtain:
        for s in (-1, 1):
            m.slab(side, *clipped([V(-15, 38), V(15, 38), V(15, 80), V(-15, 80)], [0.4] * 4, (-s, -0.18), -7.0 - 0.18 * 59, 0.4), out + 2.4, out + 3.4, curtain, 0.15)
    if bars:
        for x in (-10, 0, 10):
            m.bar(side, (x, 34), (x, 84), 1.6, out + 2, out + 5.5, bars)
    m.slab(side, [V(-23, 29), V(23, 29), V(23, 35), V(-23, 35)], [0.8] * 4, out - 1, out + 6.5, frame_, 0.3)
    if box_:
        m.slab(side, [V(-20, 20), V(20, 20), V(20, 30), V(-20, 30)], [0.8] * 4, out - 1, out + 9, OAK, 0.3)
        for i, x in enumerate((-15, -5, 5, 15)):
            m.round((side[0] + side[3] * 5, *side[1:]), (x, 33), 5.5, out, out + 4.0, LEAF, 6, second=m.rng.uniform(0, 0.8))
            m.round((side[0] + side[3] * 5, *side[1:]), (x + 1, 35), 3.2, out + 3.5, out + 6.0, PETAL[(i + k) % 3], 6)


def front_door(m, k, out, wood, trim, knob):
    """A front door, painted, with a number nobody delivers to."""
    side = SIDES[k]
    m.slab(side, [V(-24, 0), V(24, 0), V(24, 93), V(-24, 93)], [1.4] * 4, out - 1, out + 2.6, trim, 0.1)
    m.slab(side, [V(-18, 0), V(18, 0), V(18, 87), V(-18, 87)], [0.8] * 4, out + 1, out + 3.6, wood)
    for x in (-8.4, 8.4):
        for a, b in ((8, 36), (42, 60)):
            m.slab(side, [V(x - 6.4, a), V(x + 6.4, a), V(x + 6.4, b), V(x - 6.4, b)], [1.2] * 4, out + 3.4, out + 4.8, wood, 0.5)
    m.slab(side, [V(-13, 66), V(13, 66), V(13, 81), V(-13, 81)], [0.6] * 4, out + 3.4, out + 4.2, knob if knob.glow else WARM)
    m.round(side, (13, 40), 2.6, out + 3.4, out + 8.0, BRASS, 6)
    m.slab(side, [V(-27, -1), V(27, -1), V(27, 5), V(-27, 5)], [0.8] * 4, out - 1, out + 11, DARKSTONE, 0.1)


def house_wall(kind, k):
    """The wall of a house: plain, or with a window, or with a window and flowers. k = 3 has the front door."""
    m = {"Brick": brick_wall, "Rune": rune_wall, "Iron": iron_wall}[kind](min(k, 2) + 1)
    out = {"Brick": 60.2, "Rune": 60.4, "Iron": 59.6}[kind]
    for side in range(6):
        if k == 3 and side > 0 and kind != "Iron":
            continue  # only the one, and it faces +X
        elif k == 3 and kind == "Brick":
            front_door(m, side, out, Finish("2F6A4A", 0.6, second="1A4430", amount=0), PAINT, WARM)
        elif k == 3 and kind == "Rune":
            front_door(m, side, out, Finish("4A3A8A", 0.5, second="2C2258", amount=0), PALESTONE, ARCANE)
            m.mark((SIDES[side][0] + V(0, 0, 40), *SIDES[side][1:]), GLYPHS[0], out + 4.8, VIOLET, 1.5)
        elif k in (1, 2) and kind == "Brick":
            window(m, side, out, curtain=CURTAIN[(k + side) % 3], box_=k == 2)
        elif k == 1 and kind == "Rune":
            window(m, side, out, PALESTONE, ARCANE)
        elif k == 1 and kind == "Iron":
            window(m, side, out + 2.4, BAND, WARM, bars=BAND)
    return m


ROOF = 500.0  # from the middle to the eaves, before the game stretches it to fit
EAVES, PEAK = 104.0, 300.0
CHIMNEY = (190.0, 150.0)
TILES = {
    "Brick": (Finish("B4582E", 0.85, second="7A3418", amount=0), Finish("C87A4A", 0.8, second="8E4A28", amount=0)),
    "Rune": (Finish("5E4C9C", 0.6, second="3A2E6A", amount=0), Finish("8A78C8", 0.5, second="5A4C98", amount=0)),
    "Iron": (Finish("5A626C", 0.7, second="363C44", amount=0), Finish("A0A4AA", 0.45, 0.7, second="70747C", amount=0))}


def roof(kind):
    """Six sides of tiles up to a point, a cap down every corner, and a chimney."""
    m = Masonry(11)
    rng = m.rng
    tile, cap = TILES[kind]
    up = PEAK - EAVES
    long = np.hypot(ROOF, up)
    lean = ROOF / long  # how much of the way in each step up the slope is
    rows = 10
    tall = long / rows
    for k in range(6):
        n, u = SIDES[k][3], SIDES[k][1]
        way = (-n * ROOF + V(0, 0, up)) / long
        frame = (n * ROOF + V(0, 0, EAVES), u, way, np.cross(u, way))
        half = lambda y: (ROOF - y * lean) * SIDE
        # One dark sheet under the lot, so that no light gets through.
        m.face([frame[0] + u * a + way * b - frame[3] * 1.0 for a, b in ((-half(0), 0), (half(0), 0), (0, long))], Finish(["3A1C10", "20183A", "181C20"][("Brick", "Rune", "Iron").index(kind)], 1.0, amount=0))
        for row in range(rows):
            low = row * tall
            wide = 58.0
            count = int(np.ceil(2 * half(low) / wide)) + 1
            for i in range(count):
                a = -0.5 * count * wide + i * wide + (row % 2) * wide * 0.5
                points, tags = [V(a + 1, low - 5), V(a + wide - 1, low - 5), V(a + wide - 1, low + tall), V(a + 1, low + tall)], [2.0, 1.0, 0.0, 1.0]
                for s in (1, -1):
                    if points:
                        points, tags = clipped(points, tags, (s, lean * SIDE), ROOF * SIDE, 0.0)
                if len(points) < 3 or rng.random() < (0.012 if kind == "Brick" else 0.0):
                    continue
                glow = kind == "Rune" and rng.random() < 0.035
                m.slab(frame, points, tags, 0.0, 6.5 + rng.uniform(-1.2, 1.6), VIOLET if glow else tile, rng.uniform(0, 1))
    r = ROOF / np.cos(np.radians(30))
    for k in range(6):
        a = np.radians(60 * k + 30)
        foot, tip = V(r * np.cos(a), r * np.sin(a), EAVES + 2), V(0, 0, PEAK + 4)
        way = tip - foot
        far = np.linalg.norm(way)
        way /= far
        u = V(-np.sin(a), np.cos(a), 0)
        frame = (foot, u, way, np.cross(u, way))
        for i in range(11):
            m.slab(frame, [V(-13, i * far / 11 - 4), V(13, i * far / 11 - 4), V(11, (i + 1) * far / 11), V(-11, (i + 1) * far / 11)], [2.0, 6.0, 0.5, 6.0], 0, 13 + rng.uniform(-1, 1), cap, rng.uniform(0, 1))
    m.round((V(0, 0, 0), V(1, 0, 0), V(0, 1, 0), V(0, 0, 1)), (0, 0), 30, PEAK - 8, PEAK + 18, cap, 6, 14)
    # The chimney, with a pot on it.
    x, y = CHIMNEY
    brick = {"Brick": BRICK, "Rune": PALESTONE, "Iron": DARKSTONE}[kind]
    base, top = 150.0, 310.0
    for low in np.arange(base, top, 16):
        w = 34 + (6 if low + 16 >= top else 0)
        for a in range(4):
            c, s_ = np.cos(a * np.pi / 2), np.sin(a * np.pi / 2)
            face = (V(x, y, 0), V(-s_, c, 0), V(0, 0, 1), V(c, s_, 0))
            split = 0.0 if int((low - base) / 16) % 2 else 12.0
            for p, q in ((-w, split - 0.7), (split + 0.7, w)):
                m.slab(face, [V(p, low + 0.7), V(q, low + 0.7), V(q, low + 15.3), V(p, low + 15.3)], [1.0] * 4, w - 3, w, brick, rng.uniform(0, 1))
    frame = (V(x, y, 0), V(1, 0, 0), V(0, 1, 0), V(0, 0, 1))
    m.slab(frame, [V(-40, -40), V(40, -40), V(40, 40), V(-40, 40)], [3.0] * 4, top - 4, top + 5, brick, 0.4)
    m.round(frame, (0, 0), 20, top, top + 40, Finish("C06A3A", 0.8, second="7A3C1C", amount=0) if kind != "Iron" else BAND, 8, 4)
    m.round(frame, (0, 0), 12, top + 38, top + 41, HOLE, 8, 0)
    parts = [m.mesh().shade(0, rays=64)]
    s = Sculpt()
    if kind == "Brick":
        # Somebody has not paid for the good channels.
        at = V(-150, -240, 205)
        s.add(rod(at + V(0, 0, -45), at, 4.5), STEEL)
        dish = moved(cut(ball((0, 0, 40), 52), ball((0, 0, 48), 53)), at + V(0, 0, 0), turn((1, 0, 0), 62))
        s.add(both(dish, lambda p: 1e9 * 0 + np.linalg.norm(p - at, axis=1) - 60), PAINT)
        s.add(rod(at, at + V(0, -34, 22), 2.6), STEEL)
        s.add(ball(at + V(0, -36, 24), 6.5), DARKSTONE)
        parts.append(s.carve(tuple(at - 64), tuple(at + 64), 3.0, 700))
    return Mesh.join(parts)


def upright(x, y, half, low, high, m, finish, turned=0.0, edge=1.2, taper=0.0):
    """A square post standing on the floor."""
    for k in range(4):
        a = np.radians(turned + 90 * k)
        n, u = V(np.cos(a), np.sin(a), 0), V(-np.sin(a), np.cos(a), 0)
        m.slab((V(x, y, 0), u, V(0, 0, 1), n), [V(-half, low), V(half, low), V(half - taper, high), V(-half + taper, high)], [edge] * 4, half - 2, half, finish, m.rng.uniform(0, 1))
    m.slab((V(x, y, 0), V(np.cos(np.radians(turned)), np.sin(np.radians(turned)), 0), V(-np.sin(np.radians(turned)), np.cos(np.radians(turned)), 0), V(0, 0, 1)), [V(-half + taper, -half + taper), V(half - taper, -half + taper), V(half - taper, half - taper), V(-half + taper, half - taper)], [edge] * 4, high - 2, high, finish, 0.2)


LOOKS = {  # frame, door, whatever is on it, light
    "Brick": (PAINT, Finish("2F6A4A", 0.6, second="1A4430", amount=0), BRASS, WARM),
    "Rune": (PALESTONE, Finish("4A3A8A", 0.5, second="2C2258", amount=0), ARCANE, ARCANE),
    "Iron": (DARKSTONE, OAK, BAND, WARM)}


def doorway(kind):
    """What is left once the door is open: a frame to walk through, and the door, standing in. The front is +X."""
    m = Masonry(31)
    frame, wood, metal, _ = LOOKS[kind]
    for y in (-37, 37):
        upright(46, y, 6.5, 0, 97, m, frame)
    m.slab((V(46, 0, 0), V(0, 1, 0), V(0, 0, 1), V(1, 0, 0)), [V(-47, 95), V(47, 95), V(47, 106), V(-47, 106)], [1.6] * 4, -7, 8, frame, 0.2)
    m.slab((V(46, 0, 0), V(0, -1, 0), V(0, 0, 1), V(-1, 0, 0)), [V(-47, 95), V(47, 95), V(47, 106), V(-47, 106)], [1.6] * 4, -8, 7, frame, 0.2)
    m.slab((V(46, 0, 0), V(1, 0, 0), V(0, 1, 0), V(0, 0, 1)), [V(-8, -48), V(9, -48), V(9, 48), V(-8, 48)], [1.6] * 4, 104, 108, frame, 0.4)
    m.slab((V(46, 0, 0), V(0, 1, 0), V(1, 0, 0), V(0, 0, -1)), [V(-31, -7), V(31, -7), V(31, 8), V(-31, 8)], [0.5] * 4, -96, -95, frame, 0.8)
    # Hung on the left and swung right back.
    a = np.radians(172)
    way = V(np.cos(a), -np.sin(a), 0)
    out = V(-way[1], way[0], 0)
    hinge = V(41, -31, 0)
    for n in (out, -out):
        face = (hinge, way if n is out else -way, V(0, 0, 1), n)
        s = 1 if n is out else -1
        put = lambda x0, x1, z0, z1: [V(p, z) for p, z in ((min(s * x0, s * x1), z0), (max(s * x0, s * x1), z0), (max(s * x0, s * x1), z1), (min(s * x0, s * x1), z1))]
        m.slab(face, put(1, 60, 2, 93), [1.0] * 4, 0, 2.4, wood)
        for x0, x1 in ((7, 28), (33, 54)):
            for z0, z1 in ((9, 38), (45, 64)):
                m.slab(face, put(x0, x1, z0, z1), [1.2] * 4, 2.2, 3.6, wood, 0.5)
        m.slab(face, put(10, 51, 71, 86), [0.6] * 4, 2.2, 3.0, metal if metal.glow else frame)
        if kind == "Iron":
            for z in (16, 60):
                m.slab(face, put(0, 56, z, z + 8), [1.0] * 4, 2.2, 4.4, BAND, 0.3)
        m.round(face, (s * 52, 42), 3.0, 2.2, 8.0, metal, 6)
    m.slab((hinge, way, out, V(0, 0, 1)), [V(1, -2.4), V(60, -2.4), V(60, 2.4), V(1, 2.4)], [0.3] * 4, 91, 93.4, wood, 0.3)
    m.slab((hinge + way * 60, out, V(0, 0, 1), way), [V(-2.4, 2), V(2.4, 2), V(2.4, 93), V(-2.4, 93)], [0.3] * 4, -0.5, 0.3, wood, 0.3)
    return m.mesh().shade(0, rays=64)


def porch(kind):
    """Outside the front door: a few flagstones, a mat, and a lantern on each side, so that nobody walks past. The front is +X."""
    m = Masonry(47)
    rng = m.rng
    frame, _, metal, light = LOOKS[kind]
    floor = lambda x, y, a: (V(x, y, 0), V(np.cos(a), np.sin(a), 0), V(-np.sin(a), np.cos(a), 0), V(0, 0, 1))
    stone = PALESTONE if kind == "Rune" else DARKSTONE
    m.slab(floor(68, 0, 0), [V(-11, -33), V(11, -33), V(11, 33), V(-11, 33)], [2.0] * 4, -4, 7, stone, 0.3)
    for row, (x, wide) in enumerate(((92, 38), (116, 34), (140, 28), (163, 22))):
        for y0, y1 in ((-wide, rng.uniform(-6, 8)), (None, wide)):
            y0 = last + 2 if y0 is None else y0
            last = y1
            d = lambda: rng.uniform(-2.0, 2.0)
            m.slab(floor(x, 0, rng.uniform(-0.05, 0.05)), [V(-10.5 + d(), y0 + d()), V(10.5 + d(), y0 + d()), V(10.5 + d(), y1 + d()), V(-10.5 + d(), y1 + d())], [1.6] * 4, -4, 2.8 + rng.uniform(-0.6, 0.6), stone, rng.uniform(0, 1))
    mat = Finish({"Brick": "9A5A2A", "Rune": "7A6AC0", "Iron": "6A6A6A"}[kind], 0.95, second="4A2A14", amount=0)
    m.slab(floor(92, 0, 0), [V(-12, -24), V(12, -24), V(12, 24), V(-12, 24)], [0.6] * 4, 2, 5.6, mat, 0.1)
    for y in (-15, -5, 5, 15):
        m.slab(floor(92, 0, 0), [V(-8, y - 2.2), V(8, y - 2.2), V(8, y + 2.2), V(-8, y + 2.2)], [0.4] * 4, 5.4, 6.0, mat, 0.9)
    for y in (-50, 50):
        upright(84, y, 7, -2, 6, m, stone)
        upright(84, y, 3.2, 4, 58, m, metal if kind == "Iron" else OAK)
        upright(84, y, 7.5, 57, 61, m, BAND, edge=0.8)
        upright(84, y, 5.6, 60, 76, m, light, edge=0.2)
        for dx in (-6, 6):
            for dy in (-6, 6):
                upright(84 + dx, y + dy, 1.1, 60, 77, m, BAND, edge=0.2)
        upright(84, y, 9.0, 76, 84, m, BAND, edge=0.6, taper=6.5)
    return m.mesh().shade(0, rays=64)


WALLS = 3


def build_all(go=lambda name, mesh: mesh.save(name)):
    for kind in ("Brick", "Rune", "Iron"):
        for k in range(WALLS):
            go(f"Block_{kind}_{k}", house_wall(kind, k).mesh().shade(0, rays=96))
        if kind != "Iron":
            go(f"Block_{kind}Front", house_wall(kind, 3).mesh().shade(0, rays=96))
        go(f"Doorway_{kind}", doorway(kind))
        go(f"Porch_{kind}", porch(kind))
        go(f"Roof_{kind}", roof(kind))
    go("Block_Door", door())
