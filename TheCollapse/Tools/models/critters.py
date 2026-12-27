"""Creatures that are puppets: a few stiff parts, each hung on a joint and moved by code.

Everything faces +X with its feet at Z = 0, sculpted at its real size, 100 units to a block. +Y is its right.
Each part is modelled round its own joint; JOINTS has where those are, and Models.ini says the same.
"""
from monsters import *

SHINE = Finish("FFFFFF", 0.2, glow=0.5, amount=0)
EYEWHITE = Finish("FBF6EA", 0.35, glow=0.12, amount=0)
PINK = Finish("F2909A", 0.6, second="D8606E", grain=7, amount=0.5)
CLAW = Finish("F4E6C4", 0.4, second="C8AE80", grain=4, amount=0.5)
GOLDEN = Finish("FFC83C", 0.25, 0.7, second="C08418", grain=6, amount=0.3)
IRON = Finish("6A6C76", 0.45, 0.6, second="3C3C46", grain=6, amount=0.7)

JOINTS = {
    "Mole": {"Body": (0, 0, 0), "Head": (9, 0, 41), "ArmL": (5, -20, 33), "ArmR": (5, 20, 33)},
    "Bats": {"Body": (0, 0, 0), "WingL": (-1, -7, 2), "WingR": (-1, 7, 2)},
    "Mimic": {"Body": (0, 0, 0), "Lid": (-24, 0, 34)},
    "Chest": {"Body": (0, 0, 0), "Lid": (-24, 0, 34)},
    "Snowman": {"Body": (0, 0, 0), "Head": (0, 0, 74), "ArmL": (1, -17, 62), "ArmR": (1, 17, 62)},
    "Penguin": {"Body": (0, 0, 0), "WingL": (1, -18, 34), "WingR": (1, 18, 34), "LegL": (1, -8, 9), "LegR": (1, 8, 9)},
    "Icicle": {"Body": (0, 0, 0), "LegL": (1, -9, 30), "LegR": (1, 9, 30)},
    "Slime": {"Body": (0, 0, 0)},
    "Kettle": {"Body": (0, 0, 0), "Lid": (0, 0, 47), "LegL": (0, -10, 16), "LegR": (0, 10, 16)},
    "Ghost": {"Body": (0, 0, 0), "ArmL": (3, -17, 63), "ArmR": (3, 17, 63)},
}


def slab(points, z, half):
    """A flat shape cut out of a sheet lying down: points are (x, y)."""
    flat = outline(points)

    def f(p):
        d = np.stack([flat(p[:, :2]), np.abs(p[:, 2] - z) - half], -1)
        return np.minimum(d.max(-1), 0) + np.linalg.norm(np.maximum(d, 0), axis=-1)
    return f


def coat(f, where, thick=0.35):
    """A patch of another colour on f."""
    return both(lambda p: f(p) - thick, where)


def sides():
    return (-1, 1)


# ---- Mole --------------------------------------------------------------------------------------------

def mole():
    fur = Finish("6C5C7C", 0.95, second="463A56", grain=7, amount=0.6)
    belly = Finish("A894AE", 0.95, second="86728E", grain=7, amount=0.5)
    yellow = Finish("FFC414", 0.35, second="E09A08", grain=9, amount=0.35)
    parts = {}
    b = Sculpt()
    trunk_ = melt(ball((-3, 0, 23), (25, 25, 23)), ball((3, 0, 38), (17, 18, 15)), 10)
    b.add(trunk_, fur)
    b.add(coat(trunk_, ball((22, 0, 20), (17, 16, 17)), 0.6), belly)
    b.add(path([(-24, 0, 14), (-33, 0, 14), (-39, 0, 20)], [3.4, 2.6, 1.6]), PINK)
    for y in sides():
        b.add(ball((15, y * 13, 3.6), (10, 6.4, 3.8)), PINK)
        for k in (-1, 0, 1):
            b.add(rod((23, y * 13 + 3.6 * k, 3.4), (27.5, y * 13 + 4.4 * k, 2.4), 2.2, 1.0), PINK)
    parts["Body"] = b
    h = Sculpt()
    skull = melt(ball((0, 0, 9), (16, 17, 14.5)), path([(8, 0, 6), (24, 0, 5)], [10.5, 5.0]), 6)
    h.add(skull, fur)
    h.add(ball((29.4, 0, 6.2), (5.2, 5.6, 4.8)), Finish("FF7A90", 0.35, second="E8506A", grain=6, amount=0.3))
    h.add(box((23, 0, -1.6), (1.6, 3.4, 3.4), soft=0.8), WHITE)
    h.add(box((24.4, 0, -2.4), (0.7, 0.4, 3.0)), DARK)
    for y in sides():
        at = V(17.6, y * 6.0, 13.6)
        lean = turn((0, 1, 0), -24)
        h.add(moved(ring((0, 0, 0), 5.2, 1.15, axis=0), at, lean), GOLDEN)
        h.add(moved(disc((0, 0, 0), 5.0, 0.6, axis=0), at, lean), Finish("DDF4FF", 0.1, second="9CD2F0", glow=0.25, grain=9, amount=0.5))
        h.add(moved(disc((0.3, 0.6 * -y, -0.4), 1.8, 0.9, axis=0), at, lean), DARK)
        h.add(rod((17.2, y * 11, 14), (3, y * 17, 13), 0.9), GOLDEN)
        for k in (-1, 1):  # whiskers
            h.add(rod((24, y * 4, 3), (24 + 2 * k, y * 15, 3 + 3.4 * k), 0.75, 0.4), belly)
    h.add(rod((18.6, -1.4, 14.2), (18.6, 1.4, 14.2), 0.9), GOLDEN)
    # The hat is a size for somebody else.
    hat = turn((1, 0, 0), 9) @ turn((0, 1, 0), 4)
    h.add(moved(both(ball((0, 0, 0), (12.4, 11.2, 11.5)), lambda p: -p[:, 2]), (-1, 1.0, 20.5), hat), yellow)
    h.add(moved(ball((2.6, 0, 0.4), (16.4, 13.2, 1.7)), (-1, 1.0, 20.5), hat), yellow)
    h.add(moved(both(ball((0, 0, 0), (13.4, 2.1, 12.8)), lambda p: -p[:, 2]), (-1, 1.0, 20.5), hat), yellow)
    h.add(moved(disc((12.8, 0, 6.4), 4.4, 2.6, axis=0, soft=0.6), (-1, 1.0, 20.5), hat), IRON)
    h.add(moved(ball((15.0, 0, 6.4), (1.9, 3.5, 3.5)), (-1, 1.0, 20.5), hat), LAMP)
    parts["Head"] = h
    for name, y in (("ArmL", -1), ("ArmR", 1)):
        a = Sculpt()
        a.add(path([(0, 0, 0), (6, y * 7, -7), (11, y * 9, -10)], [8.0, 7.0, 6.0]), fur)
        # A spade of a hand, palm outwards.
        lean = turn((0, 0, 1), y * 62) @ turn((0, 1, 0), 12)
        at = (13, y * 13, -9)
        a.add(moved(ball((3, 0, 0), (10.5, 5.6, 11.5)), at, lean), PINK)
        for k in range(5):
            t = np.radians(-64 + 32 * k)
            way = V(np.cos(t), 0, np.sin(t))
            root = V(3, 0, 0) + way * 8
            a.add(moved(rod(root, root + way * 6.5, 3.5, 2.9), at, lean), PINK)
            a.add(moved(rod(root + way * 7.5, root + way * 15 + V(0, -y * 1.5, 0), 2.4, 0.6), at, lean), CLAW)
        parts[name] = a
    return parts


def mole_hill():
    earth = Finish("64422A", 1.0, second="38220F", grain=6, amount=0.9)
    fresh = Finish("8A5E3A", 1.0, second="50331C", grain=5, amount=0.8)
    s = Sculpt()
    heap = lambda p: (np.linalg.norm(p[:, :2] / V(1.06, 0.98), axis=-1) - 34 * np.clip(1 - np.clip(p[:, 2], -3, 30) / 23, 0, 1) ** 0.95) * 0.52
    heap = both(heap, lambda p: np.maximum(p[:, 2] - 20, -p[:, 2] - 2))
    s.add(rough(chiselled(heap, 8, 3.0, 2), 5, 1.4, 1), earth)
    rng = np.random.default_rng(5)
    for k in range(46):
        a, t = rng.uniform(0, 2 * np.pi), rng.uniform(0.02, 1.0)
        r = 38 * t ** 0.55
        z = 21 * (1 - r / 34)
        size = rng.uniform(1.6, 3.2) + 2.0 * (k % 7 == 0)
        s.add(chiselled(ball((r * np.cos(a), r * np.sin(a), max(z, 1.5)), (size, size * 0.9, size * 0.8)), 4, 1.6, k), earth if k % 3 else fresh)
    for x, y, z, r in ((15, -11, 9, 3.0), (-15, 16, 7, 2.6), (6, 25, 5, 2.4)):
        s.add(chiselled(ball((x, y, z), (r, r * 1.2, r * 0.8)), 4, 0.8, 4), Finish("B4AEA4", 0.8, second="7E786E", grain=4))
    s.add(path(curve([(8, 7, 14), (11, 9, 21), (15, 9, 23), (18, 12, 19)], 9), [1.7] * 9), PINK)
    return s


# ---- Bats --------------------------------------------------------------------------------------------

def bats():
    fur = Finish("A03C64", 0.9, second="6E2244", grain=4, amount=0.6)
    skin = Finish("F07A6A", 0.7, second="C04A4C", grain=5, amount=0.5)
    parts = {}
    b = Sculpt()
    b.add(ball((0, 0, 0), (9.5, 9.5, 9.5)), fur)
    for y in sides():
        ear = lambda p, y=y: np.maximum(path([(0, y * 5.5, 6), (-1, y * 11.5, 17)], [4.8, 0.8])(p), np.abs(p[:, 0] + 0.2) - 1.5)
        b.add(ear, fur)
        b.add(lambda p, y=y: np.maximum(path([(1.6, y * 6.4, 8), (0.8, y * 10.2, 14.6)], [2.7, 0.5])(p), np.abs(p[:, 0] - 1.2) - 0.9), skin)
        b.add(ball((6.6, y * 3.7, 3.0), (3.2, 3.6, 3.6)), Finish("FFE95A", 0.3, glow=0.7, amount=0))
        b.add(ball((9.4, y * 3.0, 3.4), 1.5), DARK)
        b.add(path([(10.0, y * 0.6, 5.0), (6.0, y * 7.6, 8.8)], [1.3, 1.1]), Finish("30101E", 0.9, amount=0))
        b.add(rod((8.2, y * 2.1, -3.0), (9.0, y * 2.1, -7.6), 1.15, 0.2), WHITE)
        b.add(rod((1, y * 3, -8), (2.5, y * 3.4, -11.6), 1.0, 0.6), skin)
    b.add(ball((9.2, 0, -0.6), (1.8, 2.2, 1.5)), skin)
    b.add(ball((7.8, 0, -3.4), (1.6, 3.8, 1.3)), Finish("3A0A14", 0.7, amount=0))
    parts["Body"] = b
    for name, y in (("WingL", -1), ("WingR", 1)):
        w = Sculpt()
        tips = [(-11, 6.5), (-11.5, 16), (-6, 25)]
        shape = [(3, 0), (6, 8), (8, 14), (4, 22), (-6, 25), (-5.6, 18.5), (-11.5, 16), (-6.8, 10.5), (-11, 6.5), (-5, 0)]
        w.add(slab([(a, y * c) for a, c in shape], 0.4, 0.7), skin)
        w.add(path([(1, 0, 0.6), (5.5, y * 7, 1.6), (7.5, y * 14, 1.6)], [1.7, 1.4, 1.2]), fur)
        for x, c in tips:
            w.add(rod((7.5, y * 14, 1.3), (x, y * c, 0.6), 1.15, 0.6), fur)
        parts[name] = w
    return parts


# ---- Mimic -------------------------------------------------------------------------------------------

OAK = Finish("9C6230", 0.75, second="5E3516", grain=5, amount=0.7)
OAK2 = Finish("B27638", 0.75, second="73431C", grain=5, amount=0.7)
GUM = Finish("B42C3C", 0.35, second="6E1220", grain=5, amount=0.6)
FANG = Finish("FFF4D4", 0.35, second="E0C890", grain=5, amount=0.4)


def mimic():
    band = Finish("585A68", 0.4, 0.6, second="30303A", grain=6, amount=0.6)
    parts = {}
    # The box: planks lying along it, from Z = 2 to 34.
    b = Sculpt()
    dark = Finish("160A08", 0.9, amount=0)
    hole = box((0, 0, 24), (19.5, 32.5, 18))
    b.add(cut(box((0, 0, 17), (22.6, 35.6, 15.6), soft=1), hole), dark)
    for k in range(3):
        b.add(cut(box((0, 0, 7.2 + 10.6 * k), (24, 37, 4.95), soft=0.9), hole), (OAK, OAK2, OAK)[k])
    for y in (-24, 24):
        b.add(cut(box((0, y, 17.2), (25.2, 3.6, 16.6), soft=0.6), hole), band)
        for z in (6, 17, 28):
            for x in sides():
                b.add(ball((x * 25.2, y, z), 1.5), GOLDEN)
    for x in sides():
        for y in sides():
            b.add(box((x * 21.6, y * 34.6, 4.0), (4.4, 4.4, 4.0), soft=0.8), band)
    # Rim, lock, and two handles.
    b.add(cut(box((0, 0, 32.6), (25, 38, 1.5), soft=0.5), hole), band)
    b.add(box((25.4, 0, 26), (1.8, 6.4, 7.0), soft=0.8), GOLDEN)
    b.add(disc((27.2, 0, 27.4), 1.9, 0.5, axis=0), DARK)
    b.add(box((27.2, 0, 24.4), (0.5, 0.9, 3.0)), DARK)
    for y in sides():
        b.add(moved(ring((0, 0, 0), 5.4, 1.2, axis=1), (0, y * 38.6, 17)), band)
        b.add(box((0, y * 37.6, 22.4), (3.2, 1.6, 1.8), soft=0.4), band)
    b.outside = len(b.parts)  # Chest takes everything up to here
    # Inside. Nothing here comes above the inside of the lid, or shows when that is shut.
    b.add(cut(box((0, 0, 24), (20.4, 33.4, 8.4), soft=0.6), box((0, 0, 30), (16.4, 29.4, 20), soft=5)), GUM)
    b.add(box((0, 0, 9), (20, 33, 3)), Finish("3E0A14", 0.7, second="1E0408", amount=0.5))
    for k in range(7):
        y = -27 + 9 * k
        b.add(rod((17.0, y, 30), (16.0, y, 44 if k in (0, 6) else 39.5), 3.4, 0.4), FANG)
    for x in (-9, 1, 10):
        for y in sides():
            b.add(rod((x, y * 30.4, 30), (x, y * 29, 39), 3.0, 0.4), FANG)
    tongue = curve([(-13, 0, 14), (-10, -2, 27), (-4, -3, 38), (5, 0, 42), (11, 4, 35), (12, 7, 25)], 15)
    wide = [5.0 + 3.0 * np.sin(np.pi * min(1, k / 11)) for k in range(15)]
    wide[-2:] = [6.0, 3.6]
    lick = lambda p: path([V(*q) * V(1, 0.5, 1) for q in tongue], [w * 0.5 for w in wide])(p * V(1, 0.5, 1))
    b.add(lick, Finish("F0586E", 0.3, second="C83450", grain=7, amount=0.5))
    parts["Body"] = b
    # The lid, a barrel split longways. Its hinge is at the origin.
    l = Sculpt()
    cx = 24.0
    arch = lambda r, up=1.0: (lambda p: (np.hypot((p[:, 0] - cx), (p[:, 2]) / up) - r) * 0.92)
    above = lambda z: (lambda p: z - p[:, 2])
    ends = lambda half: (lambda p: np.abs(p[:, 1]) - half)
    under = both(both(arch(19.5, 0.86), ends(32.5)), lambda p: -40 - p[:, 2])

    def barrel(r, half, low):
        solid = both(both(arch(r, 0.88), ends(half)), above(low))
        return cut(solid, under)
    l.add(barrel(22.6, 35.6, 0.5), dark)
    for k in range(5):
        lo, hi = np.radians(36 * k + 1.6), np.radians(36 * k + 34.4)
        edge = lambda p, lo=lo, hi=hi: np.maximum(np.sin(lo) * (p[:, 0] - cx) - np.cos(lo) * p[:, 2], -np.sin(hi) * (p[:, 0] - cx) + np.cos(hi) * p[:, 2])
        l.add(both(barrel(24.0, 37, 0.4), edge), OAK if k % 2 else OAK2)
    for y in (-24, 24):
        l.add(both(barrel(25.3, 80, 0.3), lambda p, y=y: np.abs(p[:, 1] - y) - 3.6), band)
        for a in (24, 90, 156):
            l.add(ball((cx + 25.3 * np.cos(np.radians(a)), y, 22.4 * np.sin(np.radians(a))), 1.5), GOLDEN)
    l.add(cut(box((cx, 0, 1.6), (25, 38, 1.4), soft=0.5), box((cx, 0, 0), (19.5, 32.5, 18))), band)
    l.add(box((cx + 25.8, 0, 2.6), (1.6, 4.0, 5.0), soft=0.7), GOLDEN)
    l.outside = len(l.parts)
    # The roof of its mouth, teeth, and what is looking at you out of it.
    l.add(cut(both(both(arch(20.4, 0.88), ends(33.4)), above(1.0)), both(arch(16.8, 0.86), ends(29.6))), GUM)
    for k in range(6):
        y = -22.5 + 9 * k
        l.add(rod((cx + 18.0, y, 3), (cx + 16.4, y, -9.5 if k in (0, 5) else -6), 3.4, 0.4), FANG)
    for x in (-7, 4):
        for y in sides():
            l.add(rod((cx + x, y * 30.6, 3), (cx + x, y * 29, -6), 3.0, 0.4), FANG)
    for y in sides():
        at = V(cx - 1, y * 13.5, 9.5)
        l.add(ball(at, (8.4, 8.4, 7.6)), Finish("FFE24A", 0.3, second="FFB41E", glow=0.8, grain=9, amount=0.5))
        l.add(ball(at + V(1.4, -y * 1.4, -6.4), (4.6, 1.7, 1.9)), DARK)
        # Cross. Open, the front edge of the lid is the top of its face.
        brow = [at + V(9.8, y * 8.0, -3.4), at + V(4.8, -y * 8.2, -5.8)]
        l.add(rod(*brow, 2.7, 2.4), GUM)
    parts["Lid"] = l
    return parts


# ---- Chest -------------------------------------------------------------------------------------------

VELVET = Finish("7A1426", 0.95, second="42060F", grain=7, amount=0.6)
PLANK = Finish("8A5428", 0.8, second="54300F", grain=5, amount=0.7)
COIN = Finish("FFC83C", 0.3, 0.7, glow=0.35, second="D8921C", grain=5, amount=0.4)


def facing(rows, spot, finish):
    """A sheet through rows of points, with its good side towards spot."""
    wide, v = len(rows[0]), np.array(rows, float).reshape(-1, 3)
    f = []
    for i in range(len(rows) - 1):
        for k in range(wide - 1):
            a = i * wide + k
            f += [(a, a + 1, a + wide + 1), (a, a + wide + 1, a + wide)]
    f = np.array(f)
    a, b, c = (v[f[:, i]] for i in range(3))
    away = (np.cross(b - a, c - a) * (V(*spot) - a)).sum(-1) < 0
    f[away] = f[away][:, ::-1]
    # Rows that close up meet themselves, so that the light runs on round them.
    v, back = np.unique(v.round(4), axis=0, return_inverse=True)
    return Mesh.build(v, back.reshape(-1)[f], plain(finish), ao=False)


def plain(finish):
    return Sculpt().add(ball((0, 0, 0), 1), finish).finish


def coin(at, lean, way, r=3.1, half=0.45):
    """A coin with no underside, because nobody will see it."""
    round_ = np.radians(np.arange(8) * 45.0)
    top = np.stack([r * np.cos(round_), r * np.sin(round_), np.full(8, half)], -1)
    v = np.concatenate([top, top * V(1, 1, -1)])
    f = [(0, k, k + 1) for k in range(1, 7)]
    for k in range(8):
        o = (k + 1) % 8
        f += [(k, k + 8, o + 8), (k, o + 8, o)]
    a = np.radians(way)
    return Mesh.build(v @ turn((-np.sin(a), np.cos(a), 0), lean).T + V(*at), np.array(f), plain(COIN), ao=False)


def backing():
    """Something dark behind the planks of both chests. The wood behind them is thinned out into holes, and the mimic's
    eyes shone through the cracks when it was shut."""
    dark = Finish("160A08", 0.9, amount=0)
    x, y, low, high = 21.6, 34.6, 3.0, 32.0
    walls = [((x, -y), (x, y)), ((-x, -y), (-x, y)), ((-x, y), (x, y)), ((-x, -y), (x, -y))]
    out = {"Body": [facing([[(*a, z), (*b, z)] for z in (low, high)], (a[0] * 5 + b[0] * 5, a[1] * 5 + b[1] * 5, 17), dark) for a, b in walls]}
    round_ = np.radians(np.linspace(0, 180, 8))
    bow = lambda y: [(24 + 21.8 * np.cos(a), y, 1 + 21.8 * 0.88 * np.sin(a) * 0.97) for a in round_]
    out["Lid"] = []
    for k in range(7):
        middle = (round_[k] + round_[k + 1]) / 2
        out["Lid"].append(facing([bow(-y)[k:k + 2], bow(y)[k:k + 2]], (24 + 90 * np.cos(middle), 0, 90 * np.sin(middle)), dark))
    for side in sides():
        out["Lid"].append(facing([bow(side * y)[:4], bow(side * y)[:3:-1]], (24, side * 90, 10), dark))
    for part, sheets in out.items():
        out[part] = Mesh.join(sheets)
        out[part].look[:, :3] *= 0.4
    return out


def lining():
    """What an honest chest has where the mimic has its mouth: the cloth, and how much room it takes up in the wood. It is
    laid straight on in a few big sheets, which thinning out would only crumple."""
    # Velvet from the rim down the walls, round a roll of padding and over the floor.
    def loop(x, y, z):
        across, along = np.linspace(-1, 1, 4), np.linspace(-1, 1, 4)
        return [(x, y * k, z) for k in along] + [(-x * k, y, z) for k in across[1:]] + [(-x, -y * k, z) for k in along[1:]] + [(x * k, -y, z) for k in across[1:]]
    body = facing([loop(*at) for at in ((20.4, 33.4, 33.6), (17.6, 30.6, 33.6), (17.4, 30.4, 17), (14.2, 27.2, 12.6), (8, 15, 12), (0, 0, 12))], (0, 0, 60), VELVET)
    # The lid: a vault of velvet with two wooden ribs across it.
    cx, half = 24.0, 30.4
    round_ = np.radians(np.linspace(0, 180, 8))
    bow = lambda r, y, up=0.86: [(cx + r * np.cos(a), y, max(r * up * np.sin(a), 1.0)) for a in round_]
    inside = (cx, 0, -30)
    lid = [facing([bow(17.6, y) for y in np.linspace(-half, half, 3)], inside, VELVET)]
    for y in sides():
        lid.append(facing([bow(17.6, y * half), [(x, y * half, 1.0) for x, _, _ in bow(17.6, 0)]], inside, VELVET))
    lid.append(facing([[(cx + x * r, y * r2, 1.0) for x, y in ((1, 1), (-1, 1), (-1, -1), (1, -1), (1, 1))] for r, r2 in ((20.4, 33.4), (17.6, half))], inside, VELVET))
    # The ribs run out into the velvet at both ends.
    rib = lambda y: [bow(17.8, y)[0], *bow(16.2, y)[1:-1], bow(17.8, y)[-1]]
    for y in (-12, 12):
        lid.append(facing([rib(y - 1.8), rib(y + 1.8)], inside, PLANK))
        for side in sides():
            lid.append(facing([rib(y + side * 1.8), bow(17.8, y + side * 1.8)], (cx, y + side * 90, 5), PLANK))
    arch = lambda r, up: (lambda p: np.maximum((np.hypot(p[:, 0] - cx, p[:, 2] / up) - r) * 0.92, 1.0 - p[:, 2]))
    return {"Body": (body, cut(box((0, 0, 19.3), (20.4, 33.4, 14.3)), box((0, 0, 31), (17.4, 30.4, 19)))),
            "Lid": (Mesh.join(lid), cut(both(arch(20.4, 0.88), lambda p: np.abs(p[:, 1]) - 33.4), both(arch(17.6, 0.86), lambda p: np.abs(p[:, 1]) - half)))}


# Where, how far each leans and which way. Most lie towards the back, which is what the camera sees over the front.
COINS = [((-9, -9, 12.5), 0, 0), ((-4.5, -5, 12.9), 14, 215), ((-8, -3, 12.5), 0, 20), ((-1, -11, 12.5), 0, 10), ((-5, -9.5, 13.5), 9, 60),
         ((-12, 8, 12.5), 0, 0), ((-7, 11, 12.9), 13, 160), ((2, 3, 12.5), 0, 30), ((-10, -20, 12.5), 0, 15), ((-13.5, 21, 14.3), 48, 0),
         ((-2, 22, 12.5), 0, 25), ((4, -19, 12.5), 0, 0)]


def chest():
    """The same chest with nobody in it. Its outside is the mimic's own triangles, not another go at them, because two
    goes would come out a little different and give the mimic away. If the mimic changes, make this again."""
    build, budget, fine = CRITTERS["Mimic"]
    parts, linings = build(), lining()
    for part, s in parts.items():
        kinds = lambda some: {tuple(np.round([m.glow, m.metal, m.rough], 3)) for _, m, _ in some}
        outside, (cloth, room) = s.parts[:s.outside], linings[part]
        # A finish is known by how it shines. The pupils are as dark as the lock, but the lid has no lock.
        assert not kinds(outside) & kinds(s.parts[s.outside:]), part
        whole = sculpted(s, budget[part], fine)
        shine = np.round(whole.look[whole.f[:, 0], 3:], 3)
        keep = np.array([tuple(k) in kinds(outside) for k in shine])
        pieces = [showing(whole, keep, room), backing()[part], cloth.shade(0, rays=96)]
        if part == "Body":
            pieces += [coin(*c) for c in COINS]
        yield part, Mesh.join(pieces)


def showing(m, keep, other):
    """Those triangles of m that are wanted and not buried in something else."""
    a, b, c = (m.v[m.f[:, i]] for i in range(3))
    spots = np.concatenate([a, b, c, (a + b) / 2, (b + c) / 2, (c + a) / 2, (a + b + c) / 3])
    f = m.f[keep & (other(spots).reshape(7, -1).max(0) > -0.1)]
    used, back = np.unique(f, return_inverse=True)
    return Mesh(m.v[used], m.n[used], m.look[used], back.reshape(-1, 3))


# ---- Snowman -----------------------------------------------------------------------------------------

SNOW = Finish("EEF6FF", 0.85, second="B8D2EE", grain=14, amount=0.5)
COAL = Finish("16161C", 0.6, second="2E2E38", grain=3, amount=0.4)
TWIG = Finish("7A4E28", 0.9, second="4A2C14", grain=3, amount=0.7)


def snowman():
    parts = {}
    b = Sculpt()
    b.add(rough(melt(ball((0, 0, 22), (28, 29, 25)), ball((0, 0, 56), (20, 21, 19.5)), 3), 9, 1.4, 2), SNOW)
    b.add(rough(ball((0, 0, 0), (33, 33, 5)), 7, 1.6, 3), SNOW)
    for x, z in ((20.2, 62), (19.6, 50), (26.6, 32)):
        b.add(chiselled(ball((x - 0.6, 0.6, z), 3.5), 3, 0.8, int(z)), COAL)
    b.parts = [(both(f, lambda p: -p[:, 2]), m, blend) for f, m, blend in b.parts]
    parts["Body"] = b
    h = Sculpt()
    head = ball((0, 0, 14), (17, 17.5, 16))
    # A smile that goes on for a while after you would expect it to have stopped.
    r = lambda a, z: V(17.4 * np.cos(a), 17.9 * np.sin(a), z)
    line = [r(np.radians(a), 6.4 + 11.0 * (abs(a) / 82) ** 2.0) * V(*(2 * [np.sqrt(max(0.1, 1 - ((6.4 + 11.0 * (abs(a) / 82) ** 2.0 - 14) / 16.6) ** 2))]), 1) for a in np.linspace(-82, 82, 17)]
    fat = [0.7 + 2.9 * np.cos(np.radians(a * 1.06)) ** 0.7 if abs(a) < 82 else 0.8 for a in np.linspace(-82, 82, 17)]
    grin = path(line, fat)
    h.add(rough(head, 9, 0.8, 5), SNOW)
    h.add(both(grin, lambda p: head(p) - 0.9), Finish("120A12", 0.8, amount=0))
    teeth = both(both(grin, lambda p: np.abs(((np.degrees(np.arctan2(p[:, 1], p[:, 0])) / 11.5) % 1) - 0.5) * 3.4 - 1.35), lambda p: head(p) - 1.7)
    middle = np.array(line)

    def level(p):
        z = np.interp(np.degrees(np.arctan2(p[:, 1], p[:, 0])), np.linspace(-82, 82, 17), middle[:, 2])
        return z - p[:, 2] + 0.2
    h.add(both(teeth, level), Finish("FFF6D8", 0.4, second="F0DCA0", grain=6, amount=0.3))
    for y in sides():
        h.add(chiselled(ball((14.0, y * 6.6, 19.6), (3.2, 3.5, 3.7)), 3, 0.7, 2 + y), COAL)
        h.add(ball((16.6, y * 6.2 - 0.6, 20.8), 0.95), SHINE)
    h.add(lambda p: path([(15, 0, 14.6), (24, 0.6, 14.4), (36, -0.8, 11.6)], [3.6, 2.8, 0.5])(p) + 0.25 * np.sin(p[:, 0] * 1.9), Finish("FF7A1A", 0.7, second="D8540A", grain=4, amount=0.5))
    lean = turn((1, 0, 0), -10) @ turn((0, 1, 0), -7)
    at = (-2, -1.5, 27)
    orange = Finish("FF5A14", 0.45, second="E0440C", grain=9, amount=0.3)
    white = Finish("FAFAFA", 0.3, glow=0.12, amount=0)
    h.add(moved(box((0, 0, 0), (14, 14, 1.6), soft=0.8), at, lean), orange)
    h.add(moved(spun([(0, 0), (10, 0), (2.8, 25), (0, 25)]), at, lean), orange)
    h.add(moved(spun([(0, 7), (8.6, 7), (6.5, 14.4), (0, 14.4)]), at, lean), white)
    parts["Head"] = h
    for name, y in (("ArmL", -1), ("ArmR", 1)):
        a = Sculpt()
        # Up on one side and out on the other: he is very pleased to see you.
        up = 1.0 if y > 0 else 0.35
        elbow, wrist = V(5, y * 17, 3 + 5 * up), V(13, y * 29, 7 + 17 * up)
        a.add(path([(0, 0, 0), elbow, wrist], [2.8, 2.3, 1.8]), TWIG)
        a.add(rod(elbow, elbow + V(-4, y * 6, 5), 1.4, 0.7), TWIG)
        for q in ((5, 8, 2), (0, 7, 8), (8, 2, 7), (-2, 9, 0)):
            a.add(rod(wrist, wrist + V(q[0], y * q[1], q[2]), 1.5, 0.8), TWIG)
        parts[name] = a
    return parts


# ---- Penguin -----------------------------------------------------------------------------------------

def penguin():
    black = Finish("3C4C78", 0.7, second="26304E", grain=9, amount=0.5)
    white = Finish("FAF8F0", 0.8, second="D8DCE4", grain=9, amount=0.4)
    beak = Finish("FFA018", 0.45, second="F07808", grain=6, amount=0.4)
    brow = Finish("FFE23A", 0.8, second="F0B010", grain=3, amount=0.4)
    wool = Finish("E0263A", 0.95, second="A8142A", grain=3, amount=0.5)
    parts = {}
    b = Sculpt()
    egg_ = melt(ball((0, 0, 24), (20, 20.5, 19)), ball((1, 0, 42), (14.5, 15, 13)), 8)
    b.add(egg_, black)
    b.add(coat(egg_, ball((21, 0, 20), (16, 15.5, 15.5)), 0.6), white)
    for y in sides():
        b.add(coat(egg_, ball((13, y * 6.8, 45.0), (10, 7.4, 8.6)), 0.7), white)
        b.add(ball((12.4, y * 6.0, 47.0), (3.6, 3.4, 3.9)), DARK)
        b.add(ball((15.2, y * 5.6, 49.2), 1.05), SHINE)
        # Most of what he has to say is in these.
        b.add(path([(14.8, y * 1.2, 49.4), (9.6, y * 8.0, 54.6), (3.0, y * 14.0, 57.0), (-4, y * 19, 57.0)], [1.9, 2.4, 1.8, 0.6]), brow)
    b.add(lambda p: np.maximum(path([(13, 0, 40.4), (24.5, 0, 38.6)], [4.4, 1.2])(p), np.abs(p[:, 2] - 39.8) - 3.0), beak)
    b.add(moved(ring((0, 0, 0), 15.2, 3.4, squash=(1, 1.03)), (0.6, 0, 33.4), turn((0, 1, 0), 5)), wool)
    b.add(box((17.6, 9.4, 25), (1.5, 3.6, 8.5), turn((1, 0, 0), -12) @ turn((0, 1, 0), -8), soft=1.0), wool)
    b.add(path([(-18, 0, 12), (-25, 0, 8)], [6.0, 1.5]), black)
    parts["Body"] = b
    for name, y in (("WingL", -1), ("WingR", 1)):
        w = Sculpt()
        w.add(lambda p, y=y: np.maximum(path([(0, 0, 0), (0, y * 5.5, -11), (1, y * 9, -21)], [5.8, 5.8, 3.0])(p), np.abs((p[:, 1] * y - 0.44 * -p[:, 2]) * 0.9) - 2.0), black)
        parts[name] = w
    for name in ("LegL", "LegR"):
        l = Sculpt()
        l.add(rod((0, 0, 1), (0, 0, -6), 3.2, 2.8), beak)
        l.add(slab([(-5, -3), (-5, 3), (11, 7), (13.5, 3.6), (11.5, 2.4), (14.5, 0), (11.5, -2.4), (13.5, -3.6), (11, -7)], -7.3, 1.6), beak)
        parts[name] = l
    return parts


# ---- Icicle ------------------------------------------------------------------------------------------

def icicle():
    ice = Finish("8CD2FF", 0.1, 0.1, second="3E94E0", grain=13, amount=0.8)
    pale = Finish("CBEFFF", 0.12, 0.1, second="7CC4F4", grain=8, amount=0.7)
    parts = {}
    b = Sculpt()

    # Widest at the brow, so that its face looks up at whoever stands over it.
    def thick(z):
        return np.interp(z, [0, 10, 26, 42, 56, 65, 77, 90], [0.4, 2.2, 5.8, 10.0, 14.8, 16.8, 12.5, 6.0])

    def spike(p):
        # Eight flat sides that do not quite agree.
        a = np.arctan2(p[:, 1], p[:, 0])
        k = np.pi / 4
        flat = np.cos((a + k / 2) % k - k / 2) * np.hypot(p[:, 0], p[:, 1])
        return np.maximum((flat - thick(p[:, 2]) - 0.9 * np.sin(p[:, 2] * 0.30 + 1.1 * np.sin(a))) * 0.88, np.maximum(p[:, 2] - 82, -p[:, 2]))
    b.add(spike, ice)
    # Where it broke off the ceiling, and smaller ones that came with it.
    for x, y, z, way, long, wide in ((-2, 0, 72, (-0.05, 0, 1), 24, 7.0), (-7, 8, 66, (-0.3, 0.42, 1), 25, 5.4), (-7, -8, 68, (-0.3, -0.36, 1), 20, 5.6), (-12, 0, 62, (-0.62, 0.1, 1), 20, 5.4)):
        b.add(crystal((x, y, z), way, long, wide, 5), pale)
    for a, r, top, low, wide in ((82, 15.0, 64, 36, 4.6), (125, 15.0, 64, 22, 5.2), (172, 15.0, 62, 38, 4.8), (218, 15.0, 64, 18, 5.4), (278, 15.0, 64, 40, 4.6)):
        a = np.radians(a)
        b.add(rod((r * np.cos(a), r * np.sin(a), top), (r * 0.92 * np.cos(a), r * 0.92 * np.sin(a), low), wide, 0.6), ice)
    ink = Finish("0E2A4C", 0.4, amount=0)
    for y in sides():
        b.add(ball((14.6, y * 6.8, 64.5), (4.8, 5.4, 5.8)), EYEWHITE)
        b.add(ball((18.4, y * 5.4, 65.2), (1.7, 2.1, 2.6)), ink)
        b.add(path([(20.6, y * 1.2, 66.0), (17.0, y * 7.4, 71.6), (11.6, y * 13.4, 73.0)], [2.0, 2.4, 1.3]), Finish("3C86C8", 0.3, second="2A62A0", grain=6, amount=0.5))
    b.add(path([(11.6, -6.2, 49.4), (14.6, -2.6, 53.4), (14.6, 2.6, 53.4), (11.6, 6.2, 49.4)], [1.2, 1.7, 1.7, 1.2]), ink)
    b.add(crystal((17, 0, 59.6), (1, 0, -0.35), 9, 2.6, 5), pale)
    parts["Body"] = b
    # Tucked up at its sides. Let down, and on the floor, by turning them back 110 degrees.
    fold = turn((0, 1, 0), -110)
    for name, y in (("LegL", -1), ("LegR", 1)):
        l = Sculpt()
        l.add(moved(path([(0, 0, 0), (2.5, y * 2.5, -11), (0, y * 3.0, -23)], [4.8, 4.2, 3.6]), rot=fold), ice)
        l.add(moved(both(ball((4, y * 3.0, -27), (9.0, 5.8, 6.4)), lambda p: -30 - p[:, 2]), rot=fold), Finish("3C86C8", 0.3, second="2A62A0", grain=6, amount=0.5))
        parts[name] = l
    return parts


# ---- Slime -------------------------------------------------------------------------------------------

def slime():
    jelly = Finish("E8400E", 0.12, second="B01E08", glow=0.22, grain=15, amount=0.8)
    hot = Finish("FFC040", 0.3, second="FF8A1A", glow=1.0, grain=6, amount=0.7)
    s = Sculpt()

    def dome(p):
        a = np.arctan2(p[:, 1], p[:, 0])
        z = np.clip(p[:, 2], 0, 70)
        r = np.interp(z, [0, 5, 14, 26, 38, 48, 55, 59, 60], [40, 40, 37, 34.5, 30, 23.5, 16, 7, 0.5]) + 2.6 * np.sin(a * 5 + 0.7) * np.clip(1 - z / 26, 0, 1) + 1.4 * np.sin(a * 3 + z * 0.12)
        return np.maximum((np.hypot(p[:, 0], p[:, 1]) - r) * 0.75, np.maximum(-p[:, 2], p[:, 2] - 59.6))
    dome = melt(dome, ball((30, 20, 0), (14, 12, 8)), 6)
    dome = both(melt(dome, ball((-18, -32, 0), (14, 13, 9)), 6), lambda p: -p[:, 2])
    away = lambda p: np.minimum(ball((30, -11, 38), 15)(p), ball((29, 14, 30), 12)(p))

    def split(p):
        q = np.array(dome(p), float)
        near = np.abs(q) < 9
        if near.any():
            a, c, _ = cells(p[near] + 1.5 * noise(p[near], 9, 3)[:, None], 25, 6)
            deep = np.clip(2.3 - (c - a), 0, 9)
            q[near] = q[near] + np.where(away(p[near]) < 0, 0, np.minimum(deep, 2.0))
        return q
    s.add(split, jelly)
    s.add(lambda p: dome(p) + 1.3, hot)
    # Two eyes that have come adrift from each other.
    for (x, y, z), r, (dx, dy, dz) in (((25, -11, 39), 9.6, (0.86, 0.22, 0.42)), ((29.5, 13, 29), 7.0, (0.9, -0.2, 0.36))):
        way = V(dx, dy, dz) / np.linalg.norm((dx, dy, dz))
        s.add(ball((x, y, z), r), EYEWHITE)
        s.add(ball(V(x, y, z) + way * r * 0.74, r * 0.42), DARK)
        s.add(ball(V(x, y, z) + way * r * 1.08 + V(0, -1.0, 1.4), r * 0.13), SHINE)
    # An old boot, going in or coming out, and what somebody hoped to do about it.
    leather = Finish("6A4426", 0.7, second="38200E", grain=5, amount=0.7)
    lean = turn((0, 0, 1), 150) @ turn((0, 1, 0), 28)
    at = (-7, 15, 47)
    boot = melt(path([(0, 0, 0), (0, 0, 20)], [7.4, 7.0]), path([(1, 0, 21), (14, 0, 23)], [7.0, 6.4]), 3)
    s.add(moved(boot, at, lean), leather)
    s.add(moved(both(melt(ball((-1, 0, 26), (8.4, 8, 8)), ball((14, 0, 26), (9.4, 8.2, 8)), 6), lambda p: np.abs(p[:, 2] - 29.4) - 1.8), at, lean), Finish("1C1412", 0.8, amount=0))
    steel = Finish("DDE2EC", 0.25, 0.5, second="A4AABA", grain=8, amount=0.3)
    lean = turn((1, 0, 0), 38) @ turn((0, 1, 0), -14)
    at = (-4, -20, 40)
    s.add(moved(rod((0, 0, -6), (0, 0, 18), 1.7), at, lean), steel)
    s.add(moved(box((0, 0, 20), (1.2, 5.4, 2.4), soft=0.8), at, lean), steel)
    for y in (-4.4, -1.5, 1.5, 4.4):
        s.add(moved(rod((0, y, 20), (0.8, y, 33), 1.05, 0.8), at, lean), steel)
    for x, y, z, r in ((14, -30, 20, 3.4), (33, 0, 14, 4.2), (4, 33, 19, 3.6), (-24, 14, 28, 3.6), (12, 3, 55, 3.4)):
        s.add(ball((x, y, z), r), hot)
    return {"Body": s}


# ---- Kettle ------------------------------------------------------------------------------------------

def kettle():
    enamel = Finish("2E9AA0", 0.25, 0.1, second="1A6470", grain=16, amount=0.5)
    chipped = Finish("30343A", 0.7, second="1A1A1E", grain=4, amount=0.6)
    wood = Finish("2A1A14", 0.6, second="4E3222", grain=5, amount=0.5)
    red = Finish("FF5A1C", 0.5, second="FF2A08", glow=1.0, grain=9, amount=0.7)
    parts = {}
    b = Sculpt()
    pot = spun([(0, 15), (20, 15), (23, 17), (25, 23), (24.6, 30), (21, 39), (15.5, 45), (13, 47), (0, 47)], soft=0.6)
    dent = ball((-8, 30, 33), 12)
    b.add(cut(rough(pot, 14, 0.6, 3), dent, 2), enamel)
    b.add(spun([(0, 12), (19, 12), (24.5, 15.5), (25.4, 18.4), (0, 18.4)], soft=0.4), red)
    b.add(ring((0, 0, 46.8), 13.6, 1.5), chipped)
    for x, y, z, r in ((8, 22.6, 24, 3.6), (-17, -15, 34, 3.8), (18, -15.6, 25, 2.6)):
        b.add(coat(cut(rough(pot, 14, 0.6, 3), dent, 2), chiselled(ball((x, y, z), r), 3, 1.2, 2), 0.3), chipped)
    # Its nose, with the whistle on the end.
    b.add(path(curve([(18, 0, 27), (30, 0, 28), (36, 0, 36), (41, 0, 45)], 9), np.linspace(7.4, 4.0, 9)), enamel)
    tip = turn((0, 1, 0), 28)
    b.add(moved(disc((0, 0, 0), 5.4, 2.2, soft=0.5), (41.6, 0, 46.4), tip), GOLDEN)
    b.add(moved(disc((0, 0, 2.4), 2.4, 0.6), (41.6, 0, 46.4), tip), DARK)
    for y in sides():
        eye = ball((20.2, y * 11.0, 34.6), (6.8, 6.8, 7.2))
        b.add(eye, Finish("FFF2B8", 0.3, second="FFE070", glow=0.35, grain=9, amount=0.4))
        b.add(ball((25.4, y * 9.2, 36.6), (2.0, 2.3, 2.9)), DARK)
        # The ends of the handle come down over them.
        b.add(path([(25.0, y * 3.4, 39.0), (19.0, y * 10.6, 43.6), (11.0, y * 18.0, 45.6)], [2.4, 2.7, 2.2]), chipped)
        b.add(path(curve([(11.0, y * 18.0, 45.6), (-1, y * 20.4, 53), (-7, y * 14, 63)], 7), [2.0] * 7), IRON)
    b.add(path(curve([(-7, -14.5, 62.4), (-7.5, -7, 65.6), (-7.5, 7, 65.6), (-7, 14.5, 62.4)], 9), [3.0, 3.6, 4.0, 4.0, 4.0, 4.0, 4.0, 3.6, 3.0]), wood)
    parts["Body"] = b
    l = Sculpt()
    l.add(spun([(0, 0), (13, 0), (12.4, 1.8), (6, 4.6), (0, 5.4)], soft=0.5), enamel)
    l.add(ring((0, 0, 0.8), 13.0, 1.2), chipped)
    l.add(rod((0, 0, 5), (0, 0, 7.2), 1.8), wood)
    l.add(ball((0, 0, 9.4), (3.8, 3.8, 3.0)), wood)
    parts["Lid"] = l
    for name in ("LegL", "LegR"):
        g = Sculpt()
        g.add(path([(0, 0, 0), (1.5, 0, -6), (0, 0, -11)], [3.4, 3.0, 2.8]), chipped)
        g.add(both(ball((3.4, 0, -13), (8.8, 5.6, 6.0)), lambda p: -16 - p[:, 2]), chipped)
        g.add(ball((9.4, 0, -12.6), (3.4, 4.6, 3.2)), IRON)
        parts[name] = g
    return parts


# ---- Ghost -------------------------------------------------------------------------------------------

SHEET = Finish("CBEBDD", 0.95, second="8CC6B8", grain=18, amount=0.5, glow=0.2)


def folds(p, low, high, count, deep, seed=0.0):
    """How far a hanging cloth goes in and out at each point: more, the lower down."""
    a = np.arctan2(p[:, 1], p[:, 0])
    t = np.clip((high - p[:, 2]) / (high - low), 0, 1)
    return deep * t ** 1.3 * (np.sin(a * count + seed + 0.5 * np.sin(a * 2)) + 0.4 * np.sin(a * (count * 2 - 3) + 1.3))


def ghost():
    parts = {}
    b = Sculpt()

    def cloth(p):
        z = np.clip(p[:, 2], 0, 110)
        r = np.interp(z, [8, 20, 40, 60, 72, 80, 88, 96, 101, 104, 105], [31, 28.5, 24.5, 21, 18.6, 17.4, 17.2, 14.0, 9.6, 5.0, 1.0])
        a = np.arctan2(p[:, 1], p[:, 0])
        hem = 14 + 5.5 * np.sin(a * 7 + 0.6) * np.sin(a * 3 + 1.9) + 4.0 * np.abs(((a / (2 * np.pi) * 11) % 1) - 0.5)
        # He trails a bit.
        x = p[:, 0] + 7 * np.clip((40 - z) / 40, 0, 1) ** 2
        return np.maximum((np.hypot(x, p[:, 1]) - r - folds(p, 10, 82, 8, 3.4)) * 0.7, np.maximum(p[:, 2] - 105, hem - p[:, 2]) * 0.8)
    hollow = lambda p: cloth(p) + 1.9
    b.add(cloth, SHEET)
    b.add(both(hollow, lambda p: 5 - p[:, 2]), Finish("10141E", 1.0, amount=0))
    black = Finish("06060C", 1.0, amount=0)
    for y in sides():
        b.add(both(ball((16, y * 6.9, 89.5), (7, 4.4, 6.4)), lambda p: cloth(p) - 0.6), black)
        # Reading glasses, a long way down.
        lens = moved(both(disc((0, 0, 0), 6.6, 0.8, axis=0), lambda p: p[:, 2] - 1.2), (20.6, y * 7.6, 79.8), turn((0, 1, 0), -14))
        b.add(lens, Finish("BCE8FF", 0.08, second="8CCCF4", glow=0.3, amount=0.3))
        rim = moved(both(ring((0, 0, 0), 6.6, 1.15, axis=0), lambda p: p[:, 2] - 1.6), (20.6, y * 7.6, 79.8), turn((0, 1, 0), -14))
        b.add(rim, GOLDEN)
        b.add(rod((20.8, y * 1.0, 81), (20.8, y * 14.2, 81), 1.05), GOLDEN)
        b.add(rod((20.6, y * 14, 81), (4, y * 18.6, 85), 0.95), GOLDEN)
    b.add(both(ball((18, 0, 71.6), (6, 2.6, 3.2)), lambda p: cloth(p) - 0.6), black)
    # The chain goes round him once, from one shoulder to the other hip.
    links = []
    for t in np.linspace(0, 2 * np.pi, 27)[:-1]:
        way = V(np.cos(t), np.sin(t), 0)
        z = 49 - 13 * np.sin(t)
        r = np.linspace(10, 40, 121)
        d = cloth(np.stack([way[0] * r, way[1] * r, np.full_like(r, z)], -1))
        links.append((V(way[0] * (r[d < 0].max() + 1.6), way[1] * (r[d < 0].max() + 1.6), z), t))
    for k, (at, t) in enumerate(links):
        ahead = links[(k + 1) % len(links)][0] - links[k - 1][0]
        ahead /= np.linalg.norm(ahead)
        out = V(np.cos(t), np.sin(t), 0)
        out = out - ahead * (out @ ahead)
        out /= np.linalg.norm(out)
        side = np.cross(ahead, out)
        frame = np.stack([ahead, side, out], -1) if k % 2 else np.stack([ahead, -out, side], -1)
        b.add(moved(ring((0, 0, 0), 2.7, 1.15, squash=(1.5, 1)), at, frame), IRON)
    front = links[0][0]
    b.add(box(front + V(2.4, 0, -8.5), (2.4, 6.0, 5.2), soft=1.0), GOLDEN)
    b.add(ring(front + V(2.4, 0, -3.6), 3.6, 1.2, axis=0), IRON)
    b.add(disc(front + V(4.9, 0, -7.6), 1.6, 0.5, axis=0), DARK)
    b.add(box(front + V(4.9, 0, -10), (0.5, 0.7, 2.0)), DARK)
    # And the charger he came back for.
    at = links[24][0]
    plug = Finish("26262E", 0.35, second="3A3A46", amount=0.4)
    wire = curve([at, at + V(4.5, -2.5, -9), at + V(2.5, 1.5, -16), at + V(5.5, -2.0, -21)], 9)
    b.add(path(wire, [1.3] * 9), plug)
    end = wire[-1]
    b.add(box(end + V(0, 0, -5), (4.0, 5.2, 5.4), soft=1.0), plug)
    for y in (-2, 2):
        b.add(box(end + V(0, y * 1.2, -11.8), (0.9, 1.1, 3.0)), GOLDEN)
    parts["Body"] = b
    for name, y in (("ArmL", -1), ("ArmR", 1)):
        a = Sculpt()

        def sleeve(p, y=y):
            arm = path([(-3, 0, 0), (9, y * 9, 1), (21, y * 14, 4)], [8.0, 6.6, 5.6])(p)
            # What hangs down from it.
            drop = np.interp(p[:, 0], [-2, 8, 20, 26], [23, 19, 9, 5]) + 2.4 * np.sin(p[:, 0] * 0.85)
            mid = np.interp(p[:, 0], [-3, 9, 21], [0, 9, 14]) * y
            hang = np.maximum(np.maximum(np.abs(p[:, 1] - mid - 1.0 * np.sin(p[:, 0] * 0.5)) - 3.6, p[:, 2] - 3), np.maximum(-drop - p[:, 2], np.abs(p[:, 0] - 9) - 13.5))
            return melt(lambda q: arm, lambda q: hang, 4)(p) * 0.8
        a.add(sleeve, SHEET)
        parts[name] = a
    return parts


# ---- Things that fly ----------------------------------------------------------------------------------

def shot_ticket():
    yellow, ink = Finish("FFD81E", 0.6, second="F0B80A", grain=9, amount=0.25, glow=0.2), Finish("16141A", 0.6, amount=0)
    s = Sculpt()
    s.add(box((0, 0, 0), (13, 8.6, 0.7), soft=0.4), Finish("CDE6F2", 0.08, second="A8CCE0", amount=0.3))
    s.add(box((-0.6, 0, 0.3), (11.4, 7.2, 1.0), soft=0.2), yellow)
    # The black and yellow edge that can be seen from the far end of a street.
    for k in range(8):
        x = -10.4 + 2.8 * k
        for y in (-6.0, 6.0):
            for z in sides():
                s.add(both(box((x, y, 0.3 + z * 1.15), (1.9, 1.2, 0.5), turn((0, 0, 1), 0)), lambda p, x=x: np.abs(p[:, 0] - x - 0.6 * (p[:, 1] % 2.4 - 1.2)) - 0.75), ink)
    for z in sides():
        s.add(box((7.2, 0, 0.3 + z * 1.1), (1.7, 3.8, 0.55)), ink)
        for k, half in enumerate((3.8, 2.6, 3.4)):
            s.add(box((3.4 - 3.0 * k, half - 3.8, 0.3 + z * 1.1), (0.65, half, 0.55)), ink)
        s.add(box((-7.6, 1.4, 0.3 + z * 1.1), (1.5, 2.4, 0.55)), Finish("E02020", 0.6, amount=0))
    s.add(box((12.4, 0, 0.2), (1.0, 8.6, 1.3), soft=0.4), Finish("F2F8FC", 0.15, amount=0.1))
    return s


def shot_snowball():
    s = Sculpt()
    s.add(rough(rough(ball((0, 0, 0), 10.4), 6.5, 1.3, 11), 3.2, 0.7, 2), Finish("F4FAFF", 0.85, second="BCD6F0", grain=6, amount=0.5, glow=0.05))
    return s


# How it is made, how many triangles each part may have, and how fine to look.
CRITTERS = {
    "Mole": (mole, {"Body": 900, "Head": 1700, "Arm": 700}, 0.8),
    "Bats": (bats, {"Body": 400, "Wing": 135}, 0.5),
    "Mimic": (mimic, {"Body": 2350, "Lid": 1950}, 0.7),
    "Snowman": (snowman, {"Body": 900, "Head": 2100, "Arm": 260}, 0.8),
    "Penguin": (penguin, {"Body": 2200, "Wing": 260, "Leg": 200}, 0.7),
    "Icicle": (icicle, {"Body": 2200, "Leg": 330}, 0.8),
    "Slime": (slime, {"Body": 3800}, 1.0),
    "Kettle": (kettle, {"Body": 2500, "Lid": 450, "Leg": 340}, 0.7),
    "Ghost": (ghost, {"Body": 3400, "Arm": 420}, 0.8),
}
ALONE = {"Mole_Hill": (mole_hill, 1700, 0.8), "Shot_Ticket": (shot_ticket, 500, 0.3), "Shot_Snowball": (shot_snowball, 360, 0.6)}
NAMES = [*CRITTERS, "Chest", *ALONE]


def reach(s):
    """The box a part fits in."""
    step = 2.5
    axes = [np.arange(-60, 61, step), np.arange(-60, 61, step), np.arange(-50, 121, step)]
    g = np.stack(np.meshgrid(*axes, indexing="ij"), -1).reshape(-1, 3)
    q = g[np.concatenate([s.field(part) for part in np.array_split(g, 4)]) < step]
    return q.min(0) - 2, q.max(0) + 2


def sculpted(s, count, fine):
    m = s.carve(*reach(s), fine, count, weather=0.35)
    # What shines keeps no shadows of its own, which flattens a sheet or a jelly that only shines a little.
    faint = (m.look[:, 3] > 0) & (m.look[:, 3] < 0.3)
    m.look[faint, :3] *= (0.35 + 0.65 * m.open[faint] ** 1.2)[:, None] if faint.any() else 1
    return m


def make(name):
    if name == "Chest":
        for part, mesh in chest():
            mesh.save(f"{name}_{part}")
        return
    if name in ALONE:
        build, count, fine = ALONE[name]
        sculpted(build(), count, fine).save(name)
        return
    build, budget, fine = CRITTERS[name]
    for part, s in build().items():
        mesh = sculpted(s, budget[part.rstrip("LR") if part not in budget else part], fine)
        if name == "Mimic":
            mesh = Mesh.join([mesh, backing()[part]])
        mesh.save(f"{name}_{part}")


def parts_line(name):
    """What goes in Models.ini."""
    return "Parts=" + ";".join(f"{part}:{x:g},{y:g},{z:g}" for part, (x, y, z) in JOINTS[name].items())
