"""Monsters with no hands: the wolf in parts for its joints, and worms made of six segments.

Everything faces +X. A wolf is sculpted 62 tall, a grub 45, the Broodmother 160 and her young 28.
Each part is centred on the joint it turns round; CollapseCharacterModel.cpp lists the same joints.
"""
from monsters import *

EYE_RED = Finish("FF3A20", 0.3, glow=1.0, amount=0)
EYE_ICE = Finish("7FE8FF", 0.3, glow=1.0, amount=0)


def wolf():
    fur = Finish("A8B4C0", 0.95, second="4A5868", grain=4, amount=0.95)
    dark = Finish("5C6A7A", 0.95, second="28323E", grain=4, amount=0.9)
    parts = {}
    b = Sculpt()
    b.add(ball((16, 0, 40), (21, 13.5, 16)), fur)
    b.add(ball((-20, 0, 39), (17, 10.5, 12.5)), fur, 9)
    b.add(ball((-2, 0, 40), (22, 10, 12)), fur, 6)
    b.add(path([(24, 0, 46), (37, 0, 55)], [12, 9.5]), fur, 6)
    # A mane of frozen spikes down its back.
    rng = np.random.default_rng(2)
    for k in range(13):
        x = 36 - k * 4.8
        z = np.interp(x, [-24, 0, 20, 36], [49, 50, 55, 62])
        for y in (-3.4, 0, 3.4):
            b.add(crystal((x, y, z - 3), (-0.75, y * 0.09, 0.8), 15 - 0.6 * k + 5 * rng.random(), 2.0, 4), ICE if (k + int(y)) % 3 else dark)
    b.parts = [(rough(f, 4, 0.7, 3) if m is fur else f, m, bl) for f, m, bl in b.parts]
    parts["Body"] = (b, (0, 0, 0))
    h = Sculpt()
    h.add(ball((3, 0, 2), (11, 9.5, 9)), fur)
    h.add(path([(9, 0, 0), (22, 0, -2.5)], [6.6, 4.2]), fur, 3)
    h.add(ball((24.5, 0, -0.5), (2.6, 2.9, 2.2)), DARK)
    h.add(path([(6, 0, -5), (19, 0, -8.5)], [4.4, 2.6]), dark, 1)
    for y in (-1, 1):
        h.add(lambda p, y=y: np.maximum(path([(-2, y * 5.5, 7), (-5, y * 7.5, 19)], [4.6, 0.5])(p), np.abs((p[:, 0] + 3.5) + 0.2 * (p[:, 2] - 7)) - 2.4), dark)
        h.add(ball((11.2, y * 5.0, 4.0), (2.4, 1.6, 1.8)), EYE_ICE)
        h.add(path([(7, y * 5.8, 6.6), (14, y * 4.4, 5.0)], [2.0, 1.2]), dark, 1)
        for x, l in ((20.5, 5.5), (16.5, 3.6), (13, 3.0)):
            h.add(path([(x, y * 3.2, -4), (x, y * 3.0, -4 - l)], [1.2, 0.25]), BONE)
        for k in range(3):
            h.add(crystal((-4 - 2 * k, y * (7 + k), 0 - 3 * k), (-0.9, y * 0.6, 0.1), 11, 2.2, 4), ICE)
    h.parts = [(rough(f, 4, 0.5, 4) if m is fur else f, m, bl) for f, m, bl in h.parts]
    parts["Head"] = (h, (42, 0, 61))
    t = Sculpt()
    t.add(rough(path([(0, 0, 0), (-14, 0, 3), (-28, 0, -1), (-38, 0, -8)], [4.4, 6.0, 5.4, 0.8]), 3.6, 1.0, 5), fur)
    t.add(crystal((-26, 0, 3), (-1, 0, 0.5), 14, 2.4, 4), ICE)
    parts["Tail"] = (t, (-34, 0, 44))
    # Legs in two halves, bending at the knee.
    for name, thick, back in (("Front", 1.0, 0), ("Back", 1.2, 1)):
        u = Sculpt()
        u.add(path([(0, 0, 1), (-2 + 5 * back, 0, -9), (3 - 8 * back + 4 * back, 0, -19)], [7.0 * thick, 6.0 * thick, 3.8]), fur)
        parts[name + "Upper"] = (u, (22 if not back else -23, 8.5, 34))
        l = Sculpt()
        l.add(path([(0, 0, 0), (-2.0 - 3 * back, 0, -7), (0, 0, -13)], [3.9, 2.9, 2.6]), dark)
        l.add(ball((2.8, 0, -13.0), (5.6, 4.2, 2.6)), dark, 1.5)
        for y in (-2.2, 0, 2.2):
            l.add(path([(6.5, y, -13), (10, y * 1.15, -14.6)], [1.3, 0.25]), BONE)
        parts[name + "Lower"] = (l, (25 if not back else -24, 8.5, 15.5))
    return parts


WORM_JOINTS = [(27, 19), (11, 18), (-5, 17), (-20, 15), (-34, 12), (-46, 9)]


def worm(shell_, flesh, eye, plates=1.0, sacs=0, spikes=True, seed=0):
    """Six segments, head first, with their joints at WORM_JOINTS in a body 45 tall."""
    parts = {}
    sizes = [1.0, 1.05, 1.0, 0.86, 0.68, 0.48]
    rng = np.random.default_rng(seed)
    for k, ((x, z), s) in enumerate(zip(WORM_JOINTS, sizes)):
        q = Sculpt()
        r = 17.5 * s
        q.add(rough(ball((0, 0, 0), (12.5 * s, r * 1.05, r)), 6, 0.6, k), flesh)
        # Overlapping plates on its back.
        plate = both(shell(ball((-1.5, 0, 0.8), (13.5 * s, r * 1.16, r * 1.13)), 1.5 * plates), lambda p, r=r: r * 0.25 - p[:, 2])
        q.add(chiselled(plate, 8, 0.8, k), shell_)
        if spikes and k > 0:
            for y in (-0.62, 0, 0.62):
                q.add(path([(-3 * s, y * r, r * np.sqrt(1 - y * y) * 1.08), (-11 * s, y * r * 1.35, r * np.sqrt(1 - y * y) * 1.55)], [3.0 * s, 0.3]), shell_)
        for y in (-1, 1):
            if 0 < k < 5:
                q.add(path([(1, y * r * 0.8, -r * 0.45), (3, y * r * 1.42, -r * 0.30), (4, y * r * 1.6, -z + 0.5)], [2.5 * s, 1.9 * s, 0.4]), BLACK)
        for _ in range(sacs if 0 < k < 5 else 0):
            a, b = rng.uniform(-0.9, 0.9), rng.uniform(-0.4, 0.6)
            at = V(b * 9, np.sin(a) * r * 1.0, np.cos(a) * r * 1.05)
            q.add(ball(at, rng.uniform(3.2, 5.6)), Finish("E8A060", 0.25, glow=0.35, second="B04830", grain=3, amount=0.9))
        if k == 0:
            q.add(ball((8, 0, 0), (9, 12, 12)), shell_, 2)
            for y in (-1, 1):
                q.add(path([(12, y * 9, -5), (23, y * 12, -7), (30, y * 4, -9)], [3.6, 2.8, 0.4]), BONE)
                q.add(path([(12, y * 4, -8), (20, y * 5, -11), (23, y * 1.4, -11)], [2.0, 1.5, 0.3]), BONE)
                for ex, ey, ez, er in ((14.5, 5.4, 4.8, 2.7), (12.0, 9.0, 3.0, 1.8), (11.5, 5.0, 9.4, 1.7)):
                    q.add(ball((ex, y * ey, ez), er), eye)
                q.add(path([(9, y * 5, 11), (17, y * 10, 18), (27, y * 13, 19)], [1.4, 1.0, 0.3]), BLACK)
            q.add(ball((15.5, 0, -6), (3.6, 5.5, 4)), VOID)
        if k == 5:
            q.add(path([(-6, 0, 1), (-16, 0, 4), (-22, 0, 12)], [4.6, 2.8, 0.4]), BLACK)
        parts[str(k)] = (q, (x, 0, z))
    return parts


def jaw(way):
    """Half of a mouth much too big for a grub, up (1) or down (-1). It hinges at the middle of the head, and opens out of nowhere."""
    q = Sculpt()
    gum = Finish("A02830", 0.3, second="4A0C12", grain=4, amount=0.8)
    arch = [np.radians(a) for a in np.linspace(-78, 78, 13)]
    at = lambda a, out=0.0, up=0.0: (6 + (15 + out) * np.cos(a), (15 + out) * np.sin(a), way * (2.5 + up))
    q.add(rough(path([at(a) for a in arch], [3.2] * len(arch)), 3, 0.5, 5), gum)
    q.add(both(ball((6, 0, way * 5.5), (16, 15, 6)), lambda p: 1.0 - way * p[:, 2]), VOID)
    for k, a in enumerate(np.radians(np.linspace(-70, 70, 8))):
        # The long ones are at the front corners, and none are quite straight.
        long = (17.0 if k in (2, 5) else 12.5 if k in (3, 4) else 10.0) * (1.0 if way > 0 else 0.85)
        lean = 0.10 * np.sin(5.0 * k + way)
        q.add(path([at(a, 0.4, 0), at(a + lean * 0.5, 2.6, -long * 0.5), at(a + lean, 1.2, -long)], [3.0, 2.1, 0.25]), BONE)
    return q


def grub():
    parts = worm(Finish("6A4A30", 0.45, second="241408", grain=5, amount=0.8), Finish("BFA078", 0.6, second="7A5A3C", grain=5), EYE_RED)
    parts["upper"], parts["lower"] = (jaw(1), (27, 0, 19)), (jaw(-1), (27, 0, 19))
    return parts


def broodmother():
    return worm(Finish("4A2A3C", 0.35, second="180A14", grain=6, amount=0.8), Finish("9A6E78", 0.5, second="4E2C38", grain=5), Finish("FF3A60", 0.3, glow=1.0, amount=0), 1.2, 7, seed=3)


def hatchling():
    return worm(Finish("8A5A5E", 0.5, second="3E2028", grain=5), Finish("D8A8A0", 0.5, second="9A6060", grain=5), Finish("FF3A60", 0.3, glow=1.0, amount=0), 0.8, 0, spikes=False)


BEASTS = {"Wolf": (wolf, 1.0), "Grub": (grub, 1.0), "Broodmother": (broodmother, 1.6), "Hatchling": (hatchling, 0.6)}


def build(name):
    """Each part's mesh, and where its joint goes."""
    make, budget = BEASTS[name]
    out = {}
    for part, (s, at) in make().items():
        low, high = bounds(s, "", None)
        fine = {"Body": 1.1, "Head": 0.7}.get(part, 0.8)
        out[part] = (s.mesh(low, high, fine, int((2600 if part == "Body" else 1100) * budget), weather=0.4), at)
    return out
