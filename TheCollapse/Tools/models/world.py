"""The cave itself: blocks, floor tiles, ore, gates, and the clutter along the walls.

A tile is a hexagon 120 from flat side to flat side, with a flat side towards +X. Blocks stand 100
tall on the floor. Their colours are only shading: the rock pattern itself comes from the textures.
"""
from beasts import *

SHADE = Finish("FFFFFF", 0.9, second="C4C4C4", grain=30, amount=0.6)
NORMALS = [V(np.cos(a), np.sin(a), 0) for a in np.radians([0, 60, 120])]


def hexagon(half, low, high, soft=0.0):
    def f(p):
        flat = np.max([np.abs(p @ n) for n in NORMALS], axis=0) - half
        return smax(flat, np.maximum(p[:, 2] - high, low - p[:, 2]), soft)
    return f


def stone_block(seed):
    """Rock split into a few big lumps that have settled at different heights."""
    s = Sculpt()

    def f(p):
        a, b, own = cells(p * np.array([1, 1, 0.8]), 46, seed)
        body = hexagon(59.5, -4, 100 - 13 * 0.5)(p)
        body = np.maximum(body, p[:, 2] - (100 - 15 * own))
        chips = 4.5 * (cells(p, 17, seed + 5)[0] / 17 - 0.35)
        groove = np.minimum(3.4 - (b - a), body + 9)
        return np.maximum(body + chips, groove) * 0.8
    return s.add(f, SHADE)


def ice_block(seed):
    """Clean slabs, with a few crystals breaking out of the top."""
    s = Sculpt()
    rng = np.random.default_rng(seed)

    def f(p):
        a, b, own = cells(p, 62, seed)
        body = np.maximum(hexagon(59.5, -4, 100)(p), p[:, 2] - (98 - 9 * own))
        return (body + 7.0 * (cells(p, 40, seed + 3)[0] / 40 - 0.4)) * 0.8
    s.add(f, SHADE)
    for _ in range(4):
        a, r = rng.uniform(0, 6.28), rng.uniform(8, 36)
        s.add(crystal((r * np.cos(a), r * np.sin(a), 78), (0.7 * np.cos(a), 0.7 * np.sin(a), 1), rng.uniform(22, 30), rng.uniform(6, 11)), SHADE)
    return s


def lava_block(seed):
    """Basalt columns, like organ pipes, with heat showing deep between them."""
    s = Sculpt()
    rng = np.random.default_rng(seed)
    pitch = 27.0
    spots = [V((c + 0.5 * (r % 2)) * pitch, r * pitch * 0.866, 0) for r in range(-3, 4) for c in range(-3, 4)]
    tall = [100 - 11 * rng.random() ** 1.4 for _ in spots]
    lean = [rng.uniform(-0.10, 0.10, 2) for _ in spots]

    def f(p):
        best = np.full(len(p), 1e9)
        for at, h, l in zip(spots, tall, lean):
            q = p - at
            flat = np.max([np.abs(q @ n) for n in NORMALS], axis=0) - pitch * 0.47
            top = p[:, 2] - h - q[:, 0] * l[0] - q[:, 1] * l[1]
            best = np.minimum(best, smax(flat, top, 2.0))
        inside = hexagon(60, -4, 110)(p)
        return np.maximum(best + 1.0 * noise(p, 9, seed), inside) * 0.8
    s.add(f, SHADE)
    s.add(hexagon(56, -4, 56), Finish("FF5A14", 0.6, glow=0.5, second="7A1604", grain=14, amount=1.0))
    return s


def dirt_block(seed):
    """A heap of clods, with stones and roots sticking out of it."""
    s = Sculpt()
    rng = np.random.default_rng(seed)

    def f(p):
        _, _, own = cells(p, 34, seed)
        near = cells(p, 21, seed + 2)[0]
        body = smax(hexagon(60.5, -4, 200)(p), p[:, 2] - (86 + 9 * noise(p * np.array([1, 1, 0]), 46, seed) + 5 * own), 14)
        return (body + 6.5 * (near / 21) ** 2 - 3 + 1.4 * noise(p, 6, seed + 4)) * 0.75
    s.add(f, Finish("FFFFFF", 0.95, second="A8A8A8", grain=16, amount=0.8))
    stone = Finish("B8B4AE", 0.8, second="6E6A64", grain=12, amount=0.6)
    for _ in range(9):
        a = rng.uniform(0, 6.28)
        if rng.random() < 0.6:
            s.add(ball((57 * np.cos(a), 57 * np.sin(a), rng.uniform(14, 74)), rng.uniform(4, 8.5)), stone, 1)
        else:
            r = rng.uniform(6, 44)
            s.add(ball((r * np.cos(a), r * np.sin(a), 86), rng.uniform(5, 9)), stone, 1)
    return s


def sand_block(seed):
    """Wind-blown, or it would be if there were any wind: a low dune with ripples running over it."""
    s = Sculpt()
    a = 0.6 + 0.9 * seed

    def f(p):
        flat = p * np.array([1, 1, 0])
        far = np.max([np.abs(p @ n) for n in NORMALS], axis=0) / 60
        along = p[:, 0] * np.cos(a) + p[:, 1] * np.sin(a) + 7 * noise(flat, 40, seed)
        top = 84 - 15 * far ** 3 + 5 * noise(flat, 60, seed + 1) + 1.7 * np.sin(along * 0.52)
        # The sides have run, a little further out the lower they are.
        side = hexagon(60.5, -4, 200)(p) + 1.6 * np.sin(p[:, 2] * 0.35 + 3 * noise(p, 30, seed)) * np.clip(1 - p[:, 2] / 90, 0, 1)
        return smax(side, p[:, 2] - top, 20) * 0.8
    return s.add(f, Finish("FFFFFF", 0.95, second="D2D2D2", grain=30, amount=0.5))


class Obsidian(Sculpt):
    """Volcanic glass, broken the way glass breaks: in shallow scoops that meet in sharp edges. The edges are ground a
    little flat, and only they are pale, so the block is black but for a thin line round each facet."""
    EDGE = 1.2
    GLASS, PALE = hexcol("1D1C20"), hexcol("B0A9C0")

    def __init__(self, seed):
        super().__init__()
        rng = np.random.default_rng(seed)
        self.flats = [(V(np.cos(a), np.sin(a), 0), 59.5) for a in np.radians(range(0, 360, 60))]
        # Three or four great facets make the top, highest a little off the middle.
        spin = rng.uniform(0, 6.28)
        for k in range(4):
            a, lean = spin + k * 1.571 + rng.uniform(-0.3, 0.3), rng.uniform(0.12, 0.34)
            way = V(np.cos(a) * lean, np.sin(a) * lean, 1)
            way /= np.linalg.norm(way)
            self.flats.append((way, way @ V(rng.uniform(-6, 6), rng.uniform(-6, 6), 101)))
        # Scoops: great balls that only just reach in.
        self.scoops = []
        for k in range(15):
            a = spin + k * 2.4 + rng.uniform(-0.3, 0.3)
            up = (0.0, 0.45, 1.0)[k % 3] + rng.uniform(-0.1, 0.25)
            way = V(np.cos(a) * np.cos(up), np.sin(a) * np.cos(up), np.sin(up))
            on = V(59 * np.cos(a), 59 * np.sin(a), 45 + 30 * (k % 2)) if k % 3 == 0 else V(46 * np.cos(a), 46 * np.sin(a), 80) if k % 3 == 1 else V(22 * np.cos(a), 22 * np.sin(a), 94)
            r = rng.uniform(48, 80)
            self.scoops.append((on + way * (r - rng.uniform(4, 8)), r))
        self.add(self.shape, SHADE)

    def sides(self, p):
        """How far each face of it is, and which way it looks."""
        far = [p @ n - d for n, d in self.flats]
        way = [np.broadcast_to(n, p.shape) for n, _ in self.flats]
        for at, r in self.scoops:
            off = np.linalg.norm(p - at, axis=-1)
            far.append(r - off)
            way.append((at - p) / off[:, None])
        far, way = np.stack(far), np.stack(way)
        order = np.argsort(-far, axis=0)[:2]
        a, b = (np.take_along_axis(far, order[k][None], 0)[0] for k in (0, 1))
        m, n = (np.take_along_axis(way, order[k][None, :, None], 0)[0] for k in (0, 1))
        return a, b, np.clip((m * n).sum(-1), -1, 1)

    def shape(self, p):
        a, b, along = self.sides(p)
        # Taken off where two faces meet: as wide on a blunt edge as on a sharp one.
        size = np.sqrt(np.maximum(2 + 2 * along, 1e-3))
        ground = (a + b) / size + self.EDGE * np.sqrt(np.clip(1 - along, 0, 2) / 2)
        return np.maximum(np.where(along > 0.985, a, np.maximum(a, ground)), -4 - p[:, 2]) * 0.8

    def finish(self, p):
        a, b, along = self.sides(p)
        size = np.sqrt(np.maximum(2 + 2 * along, 1e-3))
        ground = (a + b) / size + self.EDGE * np.sqrt(np.clip(1 - along, 0, 2) / 2)
        edge = (ground > a + 0.02) & (along <= 0.985)
        out = np.zeros((len(p), 6))
        out[:, :3] = np.where(edge[:, None], self.PALE, self.GLASS * (1 + 0.35 * noise(p, 30, 4))[:, None])
        out[:, 5] = np.where(edge, 0.3, 0.15)
        return out


def surface(mesh, seed, count, low=30, spread=0.0):
    """Points along winding veins on the top and upper sides of a block, with the way out at each."""
    rng = np.random.default_rng(seed)
    a, b, c = (mesh.v[mesh.f[:, k]] for k in range(3))
    nor = np.cross(b - a, c - a)
    area = np.linalg.norm(nor, axis=-1)
    pick = rng.choice(len(area), 9000, p=area / area.sum())
    u, w = rng.random((2, 9000, 1))
    u, w = np.where(u + w > 1, 1 - u, u), np.where(u + w > 1, 1 - w, w)
    p = a[pick] * (1 - u - w) + b[pick] * u + c[pick] * w
    n = nor[pick] / area[pick][:, None]
    good = (np.abs(noise(p, 38, seed)) < 0.13) & (p[:, 2] > low) & (n[:, 2] > -0.2)
    p, n = p[good], n[good]
    out = []
    for k in range(len(p)):
        if all(np.linalg.norm(p[k] - q) > spread for q, _ in out):
            out.append((p[k], n[k]))
        if len(out) >= count:
            break
    return out


def gold_on(mesh, seed):
    gold = Finish("FFB828", 0.28, 0.9, second="B86E0C", grain=6, glow=0.0)
    s = Sculpt()
    rng = np.random.default_rng(seed)
    for p, n in surface(mesh, seed, 44, 22, 7.5):
        r = rng.uniform(4.5, 10.0)
        s.add(ball(p - n * r * 0.25, (r, r * rng.uniform(0.7, 1), r * rng.uniform(0.7, 1))), gold)
    s.parts = [(chiselled(f, 7, 2.2, k), m, 0) for k, (f, m, _) in enumerate(s.parts)]
    return s


def gems_on(mesh, seed):
    gem = Finish("C04CFF", 0.12, 0.1, second="7A20D8", grain=8, glow=0.55)
    s = Sculpt()
    rng = np.random.default_rng(seed + 50)
    for p, n in surface(mesh, seed + 7, 6, 35, 24):
        for _ in range(4):
            way = n + rng.normal(size=3) * 0.42
            s.add(crystal(p - n * 4 + rng.normal(size=3) * 2.5, way, rng.uniform(14, 27), rng.uniform(2.8, 4.6)), gem)
    return s


def paving(theme, seed):
    """A floor tile 10 thick, its top at 0."""
    s = Sculpt()
    size, groove = {"Stone": (44, 2.6), "Ice": (70, 1.0), "Lava": (34, 1.7)}[theme]

    def f(p):
        flat = p * np.array([1, 1, 0.0])
        a, b, own = cells(flat, size, seed)
        body = np.maximum(hexagon(60, -10, 0)(p), p[:, 2] + (0.3 + 3.2 * own if theme != "Ice" else 0.8 * own))
        return np.maximum(body + 0.7 * noise(p, 16, seed), np.minimum(groove - (b - a), body + 3.0)) * 0.8
    s.add(f, SHADE)
    if theme == "Lava":
        s.add(hexagon(60, -10, -4.6), Finish("FF6A1C", 0.6, glow=0.6, second="3A0A02", grain=40, amount=1.0))
    return s


# ---- Clutter. It lies along the walls and gets in nobody's way. ------------------------------

def spikes(theme, seed):
    m = {"Stone": ROCK, "Ice": ICE, "Lava": BASALT}[theme]
    s = Sculpt()
    rng = np.random.default_rng(seed)
    for k in range(5):
        a, r = rng.uniform(0, 6.28), rng.uniform(0, 17) * (k > 0)
        h = rng.uniform(16, 30) if k else 44
        at = (r * np.cos(a), r * np.sin(a), -2)
        if theme == "Stone":
            s.add(rough(chiselled(rod(at, (at[0] * 1.15, at[1] * 1.15, h), 8 - k * 0.7, 0.8), 9, 2.0, seed + k), 5, 0.6, k), m, 2)
        else:
            s.add(crystal(at, (0.5 * np.cos(a), 0.5 * np.sin(a), 1), h, 7 - k * 0.6, 6 if theme == "Ice" else 4), m)
    return s


def rubble(theme, seed):
    m = {"Stone": ROCK, "Ice": Finish("DCE8F0", 0.8, second="8CA8BC", grain=6), "Lava": BASALT}[theme]
    s = Sculpt()
    rng = np.random.default_rng(seed)
    for k in range(9):
        a, r = rng.uniform(0, 6.28), rng.uniform(4, 25)
        h = rng.uniform(4, 9) * (1.4 - r / 30)
        s.add(chiselled(box((r * np.cos(a), r * np.sin(a), h * 0.6), (h, h * 0.8, h * 0.7), turn(rng.normal(size=3), rng.uniform(0, 90)), soft=1.5), 7, 2.0, seed + k), m)
    return s


def skull(s, at, spin, size=1.0, bone=BONE):
    r = turn((0, 0, 1), spin)

    def put(f, m):
        s.add(moved(f, at, r, size), m)
    put(ball((0, 0, 8), (7.5, 6.6, 7.0)), bone)
    put(box((5, 0, 2.5), (3.6, 4.0, 3.0), soft=1.5), bone)
    for y in (-1, 1):
        put(ball((6.2, y * 2.7, 7.6), 2.1), VOID)
    put(ball((8.0, 0, 4.6), (1.4, 1.0, 1.4)), VOID)


def bones(theme, seed):
    b = {"Stone": BONE, "Ice": Finish("D8E4EA", 0.6, second="8AA4B8", grain=5), "Lava": Finish("5A4C44", 0.8, second="1E1614", grain=4)}[theme]
    s = Sculpt()
    rng = np.random.default_rng(seed)
    skull(s, (0, 0, 0), rng.uniform(0, 360), 1.15, b)
    if seed % 2:
        skull(s, (-15, 9, -1), rng.uniform(0, 360), 0.9, b)
    for k in range(5):
        a, x, y = rng.uniform(0, 6.28), rng.uniform(-20, 20), rng.uniform(-20, 20)
        d = V(np.cos(a), np.sin(a), 0) * rng.uniform(6, 11)
        p, q = V(x, y, 2) - d, V(x, y, 2.6) + d
        s.add(rod(p, q, 1.5), b)
        for e in (p, q):
            s.add(ball(e, 2.3), b)
    if seed % 2 == 0:
        for k in range(4):
            s.add(cut(ring((14 + 0 * k, -12 + k * 5.5, 0), 9 - k * 0.8, 1.1, axis=1), lambda p: p[:, 2] + 1), b)
    return s


def mushrooms(seed):
    stem = Finish("C8BEA8", 0.8, second="7A705C", grain=5)
    cap = Finish("38E0C0", 0.4, glow=0.55, second="0E7A78", grain=5, amount=0.9)
    s = Sculpt()
    rng = np.random.default_rng(seed)
    for k in range(7):
        a, r = rng.uniform(0, 6.28), rng.uniform(3, 19)
        x, y, h = r * np.cos(a), r * np.sin(a), rng.uniform(7, 24)
        c = 3.5 + h * 0.28
        s.add(path([(x, y, -1), (x * 1.06, y * 1.06, h * 0.5), (x * 1.14, y * 1.14, h)], [2.2, 1.5, 1.4]), stem)
        s.add(both(ball((x * 1.14, y * 1.14, h - 1), (c, c, c * 0.72)), lambda p, h=h: h - 1.4 - p[:, 2]), cap)
    return s


def vent(seed):
    s = Sculpt()
    s.add(cut(chiselled(rod((0, 0, -4), (0, 0, 11), 21, 11), 9, 3.0, seed), ball((0, 0, 15), (7.5, 7.5, 9))), BASALT)
    s.add(ball((0, 0, 3), (8.5, 8.5, 5.5)), MAGMA)
    for k in range(4):
        a = k * 1.7 + seed
        s.add(path([(9 * np.cos(a), 9 * np.sin(a), 8), (17 * np.cos(a + 0.2), 17 * np.sin(a + 0.2), 2.6), (26 * np.cos(a), 26 * np.sin(a), 0.4)], [2.0, 2.0, 1.0]), MAGMA)
    return s


def frost_flowers(seed):
    s = Sculpt()
    rng = np.random.default_rng(seed)
    for k in range(9):
        a, r = rng.uniform(0, 6.28), rng.uniform(2, 18)
        s.add(crystal((r * np.cos(a), r * np.sin(a), -1), (0.6 * np.cos(a), 0.6 * np.sin(a), 1), rng.uniform(9, 24), rng.uniform(1.8, 3.6)), Finish("6AC8FF", 0.15, glow=0.45, second="2A6ACC", grain=6, amount=0.8))
    return s


def timber(seed):
    """Something the miners before you left behind."""
    s = Sculpt()
    if seed % 2:
        s.add(box((0, 0, 11), (13, 11, 11), turn((0, 0, 1), 12), soft=0.8), DARKWOOD)
        for z in (3, 11, 19):
            s.add(box((0, 0, z), (13.8, 11.8, 2.6), turn((0, 0, 1), 12), soft=0.6), WOOD)
        for x in (-1, 1):
            for y in (-1, 1):
                q = turn((0, 0, 1), 12) @ V(x * 13, y * 11, 11)
                s.add(box(q, (1.8, 1.8, 12), turn((0, 0, 1), 12), soft=0.5), IRON)
    else:
        def barrel(p):
            r = 10.5 + 2.4 * (1 - ((p[:, 2] - 14) / 14) ** 2)
            return np.maximum(np.hypot(p[:, 0], p[:, 1]) - r, np.abs(p[:, 2] - 14) - 14) * 0.9
        s.add(cut(barrel, lambda p: np.abs((np.arctan2(p[:, 1], p[:, 0]) * 14 / (2 * np.pi)) % 1 - 0.5) * 4 - 0.35 + np.where(np.abs(p[:, 2] - 14) > 13, 9, 0)), WOOD)
        for z in (6, 22):
            s.add(ring((0, 0, z), 12.0, 1.2), IRON)
        s.add(chiselled(box((20, 6, 2), (12, 2.2, 1.6), turn((0, 0, 1), 30), soft=0.4), 6, 0.6, 1), WOOD)
    return s


# ---- Gates -------------------------------------------------------------------------------------

def exit_arch():
    """A rune-carved arch. Its opening faces the diagonal the camera looks along."""
    rune = Finish("35F0A0", 0.3, glow=1.0, amount=0)
    old = Finish("6A6C66", 0.9, second="34362F", grain=9, amount=0.8)
    s = Sculpt()
    for x in (-1, 1):
        for k in range(4):
            s.add(chiselled(box((x * 43, 0, 14 + k * 27), (12.5 - k * 0.6, 14 - k * 0.6, 13.0), turn((0, 0, 1), 4 * (-1) ** k), soft=2), 12, 1.8, k + (x > 0) * 9), old)
        s.add(chiselled(box((x * 43, 0, 3), (17, 18, 7), soft=2), 9, 1.5, 4), old)
        for k in range(3):
            z = 27 + k * 27
            for t in (-35, 35):
                s.add(box((x * 43, 14.2, z + t * 0.09), (3.6, 1.0, 0.9), turn((0, 1, 0), t)), rune)
                s.add(box((x * 43, -14.2, z + t * 0.09), (3.6, 1.0, 0.9), turn((0, 1, 0), t)), rune)
    for k in range(7):
        a = np.radians(k * 30)
        s.add(chiselled(box((45 * np.cos(a), 0, 112 + 34 * np.sin(a)), (11.5, 14, 12.5), turn((0, 1, 0), 90 - np.degrees(a)), soft=2), 10, 1.8, 20 + k), old)
    s.add(chiselled(box((0, 0, 150), (11, 16.5, 15), soft=2), 9, 1.5, 31), old)
    for y in (-1, 1):
        s.add(crystal((0, y * 14, 150), (0, y, 0), 6, 6.0), rune)
    for x in (-1, 1):
        s.add(rough(ball((x * 40, 6, 138), (12, 11, 5)), 4, 2, 3), MOSS)
    return s


def stakes():
    """Iron that comes up through the floor when a boss room shuts."""
    s = Sculpt()
    spots = [(0, 0)] + [(38 * np.cos(a), 38 * np.sin(a)) for a in np.radians(range(0, 360, 60))]
    rng = np.random.default_rng(5)
    for x, y in spots:
        h = 122 + rng.uniform(-8, 10)
        s.add(moved(box((0, 0, h / 2 - 8), (4.4, 4.4, h / 2 + 8), soft=0.6), (x, y, 0), turn((0, 0, 1), rng.uniform(0, 90))), IRON)
        s.add(moved(crystal((0, 0, h - 2), (0, 0, 1), 26, 7.4, 4), (x, y, 0)), IRON)
        s.add(chiselled(ball((x, y, 0), (12, 12, 5)), 6, 2, 2), ROCK)
    for z in (38, 86):
        s.add(lambda p, z=z: np.maximum(np.abs(np.max([np.abs(p @ n) for n in NORMALS], axis=0) - 37) - 2.2, np.abs(p[:, 2] - z) - 3.6), BLACK)
    return s


# ---- Things in the air --------------------------------------------------------------------------

def arrow():
    s = Sculpt()
    s.add(rod((-22, 0, 0), (16, 0, 0), 1.0), WOOD)
    s.add(crystal((15, 0, 0), (1, 0, 0), 11, 3.0, 4), STEEL)
    for a in (90, 210, 330):
        s.add(moved(lambda p: np.maximum(np.abs(p[:, 1]) - 0.5, np.maximum(np.abs(p[:, 0] + 18) - 6, np.maximum(p[:, 2] - 5 - 0.4 * (-14 - p[:, 0]) * 0.5, -p[:, 2]))) * 0.8, (0, 0, 0), turn((1, 0, 0), a)), RED)
    return s


def orb():
    core = Finish("FFFFFF", 0.3, glow=1.0, amount=0)
    s = Sculpt()
    s.add(ball((3, 0, 0), 8), core)
    s.add(rough(path([(0, 0, 0), (-12, 0, 1), (-26, 0, 0)], [7.0, 4.4, 0.6]), 6, 1.2, 3), core)
    return s


def pebble():
    return Sculpt().add(chiselled(ball((0, 0, 0), (8, 6.5, 6.5)), 6, 2.4, 3), ROCK)


def icicle():
    s = Sculpt()
    s.add(crystal((-12, 0, 0), (1, 0, 0), 30, 5.0), ICEGLOW)
    s.add(crystal((-9, 2, 2), (1, 0.4, 0.3), 14, 3.0), ICE)
    s.add(crystal((-9, -2, -1), (1, -0.4, 0.2), 13, 3.0), ICE)
    return s


def cinder():
    s = Sculpt()
    molten(s, ball((0, 0, 0), 9), 7, 1.6, 4)
    s.add(rough(path([(-4, 0, 0), (-15, 0, 1), (-28, 0, 0)], [7.0, 4.6, 0.5]), 6, 1.4, 3), MAGMA)
    return s


def plain():
    """An unbroken tile, for what has not been seen yet and for lava."""
    return Sculpt().add(hexagon(60, 0, 100), Finish("FFFFFF", 0.9, amount=0))


def sheet():
    """A flat square whose finish holds where on a picture each corner is."""
    v = V((-50, -50, 0), (50, -50, 0), (50, 50, 0), (-50, 50, 0))
    look = np.array([(1, 1, 1, 0, 0, 0), (1, 1, 1, 0, 1, 0), (1, 1, 1, 0, 1, 1), (1, 1, 1, 0, 0, 1)], float)
    return Mesh(v, np.tile(V(0, 0, 1), (4, 1)), look, np.array([(0, 1, 2), (0, 2, 3)]))


def chunk():
    return Sculpt().add(chiselled(box((0, 0, 0), (45, 36, 32), turn((1, 1, 0), 20), soft=8), 40, 16, 6), SHADE)


def obsidian(k):
    s = Obsidian(3 + 8 * k)
    v, f = thinned(*contour(s.shape, V(-72, -72, -8), V(72, 72, 116), 1.1), 900)
    f = f[v[f][:, :, 2].max(1) > -3.5]  # nobody sees underneath
    return Mesh.build(v, f, s.finish, 14, weather=0.0)


THEMES = {"Stone": stone_block, "Ice": ice_block, "Lava": lava_block}
VARIANTS = 4
OBSIDIANS = 3
PAVINGS = 3


def soils(go=lambda name, mesh: mesh.save(name)):
    """What is softer than rock, for every kind of floor as well."""
    for k in range(3):
        go(f"Block_Dirt_{k}", dirt_block(3 + 7 * k).mesh((-72, -72, -10), (72, 72, 120), 2.2, 1100, crease=50, weather=0.7))
        go(f"Block_Sand_{k}", sand_block(1 + k).mesh((-72, -72, -10), (72, 72, 120), 2.0, 900, crease=70, weather=0.3))
    lie = lambda deep, size: Sculpt().add(lambda p: np.maximum(hexagon(60, -10, 0)(p), p[:, 2] + 1.6 + deep * noise(p * np.array([1, 1, 0]), size, 9)) * 0.8, SHADE)
    go("Floor_Dirt", lie(1.6, 15).mesh((-64, -72, -13), (64, 72, 3), 1.7, 700, weather=0.5))
    go("Floor_Sand", lie(1.2, 26).mesh((-64, -72, -13), (64, 72, 3), 1.7, 500, weather=0.3))


def build_all(go=lambda name, mesh: mesh.save(name)):
    box_ = ((-72, -72, -10), (72, 72, 130))
    for theme, block in THEMES.items():
        for k in range(VARIANTS):
            m = block(11 + 17 * k).mesh(*box_, 2.6, 900, crease=32, weather=0.7)
            keep = m.n[:, 2] > -0.9
            go(f"Block_{theme}_{k}", m)
            go(f"Gold_{theme}_{k}", gold_on(m, 30 + k).mesh(*box_, 1.5, 1500))
            go(f"Gem_{theme}_{k}", gems_on(m, 60 + k).mesh(*box_, 1.5, 1100, crease=20))
        for k in range(PAVINGS):
            hot = theme == "Lava"
            go(f"Floor_{theme}_{k}", paving(theme, 5 + 9 * k).mesh((-64, -72, -13), (64, 72, 3), 1.2 if hot else 1.7, 1700 if hot else 700, weather=0.5))
        small = ((-34, -34, -5), (34, 34, 58))
        for k in range(2):
            go(f"Prop_{theme}_{k}", spikes(theme, 3 + k).mesh(*small, 1.0, 700))
            go(f"Prop_{theme}_{2 + k}", rubble(theme, 8 + k).mesh(*small, 1.0, 700))
            go(f"Prop_{theme}_{4 + k}", bones(theme, 20 + k).mesh(*small, 0.7, 1700))
            glowing = {"Stone": mushrooms, "Ice": frost_flowers, "Lava": vent}[theme](40 + k)
            go(f"Glow_{theme}_{k}", glowing.mesh(*small, 0.8, 1300))
    # One stone for every kind of floor.
    for k in range(OBSIDIANS):
        go(f"Block_Obsidian_{k}", obsidian(k))
    soils(go)
    for k in range(2):
        go(f"Prop_Timber_{k}", timber(k).mesh((-34, -34, -3), (38, 34, 34), 0.8, 900))
    go("Exit", exit_arch().mesh((-68, -26, -5), (68, 26, 172), 1.4, 5000))
    go("Stakes", stakes().mesh((-60, -60, -8), (60, 60, 164), 1.6, 2400))
    for name, make, reach in (("Arrow", arrow, 30), ("Orb", orb, 30), ("Pebble", pebble, 14), ("Icicle", icicle, 24), ("Cinder", cinder, 32)):
        go("Shot_" + name, make().mesh((-reach, -14, -14), (reach, 14, 14), 0.6, 500))
    go("Plain", plain().mesh((-64, -72, -4), (64, 72, 104), 4, 60, ao=False))
    go("Sheet", sheet())
    go("Chunk", chunk().mesh((-70, -70, -70), (70, 70, 70), 5, 60, weather=0.7))
