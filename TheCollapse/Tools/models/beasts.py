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


# ---- What lives behind the walls. All on the wolf's joints, which are too high and too narrow for most of them, so what
# hangs from a joint is often a little way off it. ----------------------------------------------------------------------

GLINT = Finish("FFFFFF", 0.2, glow=0.35, amount=0)


def coat(f, where, thick=0.35):
    """A patch of another colour on f."""
    return both(lambda p: f(p) - thick, where)


def lids(h, at, r, finish, tilt, low=0.25):
    """A heavy eyelid over each eye. tilt above 0 is cross, and below 0 is sorry for itself."""
    for y in (-1, 1):
        lid = lambda p, y=y: np.maximum(ball((at[0], y * at[1], at[2]), r + 0.7)(p), low * r + tilt * (p[:, 1] * y - at[1]) - (p[:, 2] - at[2]))
        h.add(lid, finish)


def fleece(f, size, deep, seed):
    """Tight curls: a round lump for every lock."""
    return roughened(f, lambda p: deep * ((cells(p, size, seed)[0] / size) ** 2 * 1.7 - 0.5), deep)


def flock(ram):
    wool = Finish("7E766A", 1.0, second="40382E", grain=9, amount=0.9) if ram else Finish("F6F0E2", 1.0, second="C9BEA8", grain=7, amount=0.55)
    skin = Finish("3A302C", 0.85, second="1C1614", grain=6) if ram else Finish("5A4C4A", 0.8, second="3E3230", grain=7)
    pink = Finish("E09A94", 0.8, amount=0.2)
    parts = {}
    b = Sculpt()
    body = melt(ball((0, 0, 41), (35, 28.5, 25) if not ram else (37, 24, 23)), ball((17, 0, 46), (21, 21, 19)) if ram else ball((12, 0, 44), (24, 22, 20)), 8)
    b.add(fleece(melt(body, ball((29, 0, 53), (14, 14, 14)), 8), 11, 5.4, 4), wool)
    if ram:
        # Things he has walked through.
        for k, (x, y, z) in enumerate(((-18, 20, 30), (6, -22, 28), (22, 14, 30), (-28, -12, 36))):
            b.add(rough(ball((x, y, z), (6, 5, 5)), 4, 1.4, k), Finish("4A3418", 1.0, second="22160A", grain=4), 1)
        for a, c in (((-14, 12, 60), (-4, 20, 64)), ((-22, -8, 58), (-30, -14, 66))):
            b.add(rod(a, c, 1.0, 0.5), Finish("7A8A3A", 0.9, amount=0.4))
    parts["Body"] = (b, (0, 0, 0))
    h = Sculpt()
    # The face hangs lower than the joint.
    long = path([(-2, 0, 0), (9, 0, -4), (17, 0, -10)], [9.5, 8.4, 6.0])
    h.add(melt(long, ball((3, 0, 0), (10, 9.5, 10)), 3), skin)
    h.add(ball((21.4, 0, -11), (3.2, 4.6, 3.2)), pink if not ram else DARK, 1)
    for y in (-1, 1):
        h.add(ball((24.2, y * 1.9, -10), 0.9), DARK)
    if ram:
        h.add(fleece(ball((-3, 0, 9), (10, 10.5, 7)), 7, 3.4, 2), wool)
        horn = Finish("E2CC9C", 0.5, second="A08050", grain=4, amount=0.8)
        for y in (-1, 1):
            # Round once and a half, and out sideways as they go.
            line, thick = [], []
            for t in np.linspace(0, 1, 30):
                a = np.radians(62 + 490 * t)
                r = 19.5 * (1 - 0.45 * t)
                line.append((-9 + r * np.cos(a), y * (10 + 23 * t ** 0.8), -5 + r * np.sin(a)))
                thick.append(7.2 * (1 - t) ** 0.6 * (1.0 + 0.07 * (-1) ** len(line)) + 0.7)
            h.add(path(line, thick), horn)
            h.add(ball((10.2, y * 6.2, 2.0), 4.4), Finish("F4E8C0", 0.3, glow=0.25, amount=0))
            h.add(ball((13.7, y * 6.6, 1.0), 1.7), DARK)
            # The eyebrows do most of the talking.
            h.add(rough(path([(16.4, y * 0.8, 2.8), (14.0, y * 6.0, 7.2), (9, y * 12.4, 12.4)], [2.4, 3.2, 1.2]), 2, 0.6, 3), Finish("D8CCB0", 1.0, second="A8987A", amount=0.4))
        lids(h, (10.2, 6.2, 2.0), 4.4, skin, 0.55, 0.3)
    else:
        h.add(fleece(melt(ball((-1, 0, 9), (10.5, 11.5, 8)), ball((5, 0, 12), (6.5, 7, 5.5)), 4), 7.5, 4, 2), wool)
        for y in (-1, 1):
            # Ears straight out, and eyes that do not agree about where to look.
            h.add(lambda p, y=y: np.maximum(path([(-1, y * 8, 2), (-2, y * 17, 1), (-2, y * 24, -4)], [3.2, 5.0, 2.2])(p), np.abs(p[:, 0] + 1.6) - 1.7), skin)
            h.add(ball((0.6, y * 17, 0.4), (0.9, 5.2, 2.6)), pink)
            h.add(ball((9.6, y * 6.8, 2.8), 4.7), WHITE)
            at = V(13.0, y * 7.4, 4.2) if y > 0 else V(12.6, y * 9.4, 0.8)
            h.add(ball(at, 1.9), DARK)
        # Tongue out, a bit to one side.
        h.add(lambda p: np.maximum(path([(18, 2.2, -14.5), (22, 3.0, -18), (22.6, 3.4, -23)], [2.6, 2.6, 2.2])(p), np.abs((p[:, 0] - 18) * 0.6 + (p[:, 2] + 15) * 0.5) - 3), Finish("F07A8A", 0.5, amount=0.1))
    parts["Head"] = (h, (42, 0, 61))
    t = Sculpt()
    t.add(fleece(path([(2, 0, -2), (-6, 0, -4), (-9, 0, -12)], [5.5, 5.4, 4.4]), 7, 3.0, 5), wool)
    parts["Tail"] = (t, (-34, 0, 44))
    thick = 1.35 if ram else 1.0
    for name, back in (("Front", 0), ("Back", 1)):
        u = Sculpt()
        u.add(fleece(ball((0, 2.5, -7), (8.4 * thick, 7 * thick, 9)), 7, 2.6, 6 + back), wool)
        u.add(rod((0, 2.5, -8), (3 - 4 * back, 2.5, -19), 4.0 * thick, 3.3 * thick), skin)
        parts[name + "Upper"] = (u, (22 if not back else -23, 8.5, 34))
        l = Sculpt()
        l.add(rod((0, 2.5, 0.5), (0, 2.5, -11), 3.3 * thick, 2.8 * thick), skin)
        l.add(cut(rod((0.6, 2.5, -10), (1.6, 2.5, -13.6), 3.4 * thick, 4.2 * thick), box((6, 2.5, -14), (6, 0.6, 5))), DARK)
        parts[name + "Lower"] = (l, (25 if not back else -24, 8.5, 15.5))
    return parts


def sheep():
    return flock(False)


def ram():
    return flock(True)


FUR = Finish("F2E6D0", 0.95, second="CDB48E", grain=9, amount=0.55)
TAN = Finish("B27A44", 0.95, second="8A5A30", grain=7, amount=0.5)
PATCH = Finish("8E5630", 0.95, second="5E3418", grain=6, amount=0.7)
COLLAR = Finish("D8261E", 0.6, second="A01410", grain=9, amount=0.3)


def collared(h, at, r, big, seed=0):
    """The same red collar on both of them. It fitted her once."""
    lean = turn((0, 1, 0), 38)
    h.add(moved(lambda p: np.maximum(np.abs(np.hypot(p[:, 0], p[:, 1]) - r) - 1.6 * big, np.abs(p[:, 2]) - 2.9 * big), at, lean), COLLAR)
    tag = V(*at) + lean @ V(r + 1.8 * big, 0, -5.0 * big)
    h.add(moved(disc((0, 0, 0), 5.2 * big, 1.1 * big, axis=0, soft=0.5), tag, turn((0, 1, 0), 14)), Finish("FFCE4A", 0.25, 0.8, glow=0.0, second="C88A1C", amount=0.2))


def puppy():
    parts = {}
    b = Sculpt()
    trunk_ = melt(melt(ball((10, 0, 37), (19, 15, 15)), ball((-16, 0, 35), (20, 16, 15.5)), 9), path([(16, 0, 42), (32, 0, 52)], [12, 9.5]), 7)
    b.add(trunk_, FUR)
    b.add(ball((-4, 0, 26), (20, 12, 9)), FUR, 6)  # full of dinner
    b.add(coat(trunk_, ball((-16, 7, 50), (13, 14, 14))), TAN)
    parts["Body"] = (b, (0, 0, 0))
    h = Sculpt()
    skull_ = melt(ball((1, 0, 9), (20, 21, 19)), ball((17, 0, 1.5), (10.5, 11.5, 8.5)), 7)
    h.add(skull_, FUR)
    h.add(coat(skull_, ball((13, 13, 15), (13, 11, 14)), 0.45), TAN)
    h.add(ball((27.4, 0, 5.6), (3.2, 4.2, 2.9)), DARK)
    h.add(ball((29.4, 1.3, 7.2), 0.9), GLINT)
    for y in (-1, 1):
        # Eyes far too big, wet, and looking up at you.
        eye = ball((15.6, y * 9.6, 10.2), (6.2, 7.0, 7.8))
        h.add(eye, Finish("2A1408", 0.12, second="140A04", grain=20, amount=0.4))
        h.add(coat(eye, ball((21.0, y * 9.6 + 2.0, 13.6), 2.8), 0.3), GLINT)
        h.add(coat(eye, ball((21.4, y * 9.6 - 2.2, 7.4), 1.6), 0.3), GLINT)
        h.add(path([(17.4, y * 5.6, 21.2), (14.0, y * 13.0, 19.4)], [1.7, 1.2]), PATCH)  # worried
        ear = lambda p, y=y: smax(path([(-3, y * 10, 25), (-2, y * 20, 17), (0, y * 25, 5), (1, y * 24, -7)], [5, 7.0, 9.4, 8.0])(p), shell(ball((0, 0, 3), (23, 24.5, 25)), 1.9)(p), 1.5)
        h.add(ear, PATCH, 1.0)
        h.add(path([(27, 0, 1.2), (24.6, y * 4.0, -2.6), (20.4, y * 7.4, -2.0)], [0.8, 0.8, 0.5]), DARK)
    h.add(lambda p: np.maximum(path([(23, 0, -4), (27.4, 0, -7), (28.0, 0, -12)], [3.2, 3.6, 3.0])(p), np.abs((p[:, 0] - 23) * 0.75 + (p[:, 2] + 4) * 0.6) - 2.8), Finish("F0808C", 0.4, amount=0.1))
    collared(h, (-5, 0, -9), 12.5, 1.25)
    parts["Head"] = (h, (42, 0, 61))
    t = Sculpt()
    t.add(path([(2, 0, -2), (-6, 0, 5), (-9, 0, 16), (-5, 0, 24)], [4.6, 4.2, 3.6, 1.8]), FUR)
    parts["Tail"] = (t, (-34, 0, 44))
    for name, back in (("Front", 0), ("Back", 1)):
        u = Sculpt()
        u.add(path([(0, 1.5, 0), (3 - 4 * back, 1.5, -19)], [8.0 + back, 5.6]), FUR)
        parts[name + "Upper"] = (u, (22 if not back else -23, 8.5, 34))
        l = Sculpt()
        l.add(rod((0, 1.5, 1), (0, 1.5, -11), 5.4, 5.0), FUR)
        l.add(ball((3.2, 1.5, -11.4), (7.8, 6.8, 4.6)), FUR, 2)  # paws he has not grown into
        for y in (-1.6, 1.6):
            l.add(rod((9.6, 1.5 + y, -9.4), (10.6, 1.5 + y, -12.4), 0.6), Finish("A08860", 0.9, amount=0.2))
        parts[name + "Lower"] = (l, (25 if not back else -24, 8.5, 15.5))
    return parts


def mother():
    """The same dog, some years on."""
    fur = Finish("DCCBAE", 0.95, second="93805E", grain=6, amount=0.8)
    grey, scar = Finish("C4C0B8", 0.95, second="96928A", grain=4), Finish("D8857C", 0.6, second="B05C54", grain=4)
    parts = {}
    b = Sculpt()
    trunk_ = melt(melt(ball((15, 0, 41), (21, 14.5, 17)), ball((-20, 0, 40), (17, 12, 14)), 9), melt(ball((-3, 0, 40), (22, 10.5, 12.5)), path([(22, 0, 48), (38, 0, 58)], [12.5, 10]), 6), 6)
    b.add(rough(trunk_, 5, 0.7, 3), fur)
    b.add(coat(rough(trunk_, 5, 0.7, 3), ball((-14, 7, 54), (15, 14, 14))), TAN)
    for x in (-12, -4, 4):  # she has fed all of them
        for y in (-1, 1):
            b.add(ball((x, y * 4.6, 28), (4.2, 3.8, 4.4)), Finish("DDA898", 0.8, amount=0.3), 2)
    for k in range(3):  # three claws' worth, a long time ago
        b.add(laid(trunk_, [(2 + 7 * k, 10, 54), (5 + 7 * k, 15, 45), (5 + 7 * k, 15, 34)], 1.4), scar)
    b.add(laid(trunk_, [(-28, -8, 52), (-16, -13, 46), (-4, -12, 42)], 1.4), scar)
    parts["Body"] = (b, (0, 0, 0))
    h = Sculpt()
    skull_ = melt(ball((2, 0, 4), (13.5, 12.5, 12)), path([(10, 0, 0), (25, 0, -3.5)], [8.6, 6.0]), 5)
    h.add(rough(skull_, 4, 0.5, 4), fur)
    h.add(coat(rough(skull_, 4, 0.5, 4), ball((6, 9, 9), (11, 8, 10)), 0.45), TAN)
    h.add(coat(rough(skull_, 4, 0.5, 4), lambda p: 18 + 0.25 * np.abs(p[:, 2] + 3) - p[:, 0], 0.5), grey)
    h.add(ball((30.6, 0, -0.6), (2.8, 3.6, 2.5)), DARK)
    h.add(path([(7, 0, -7), (22, 0, -9.5)], [5.0, 3.4]), grey, 2)
    for y in (-1, 1):
        # Tired out, and still going to have to do this.
        eye = ball((11.6, y * 7.0, 5.4), (4.2, 4.6, 4.8))
        h.add(eye, Finish("2A1408", 0.12, amount=0.2))
        h.add(coat(eye, ball((15.6, y * 7.0 + 1.4, 6.0), 1.5), 0.25), GLINT)
        h.add(laid(skull_, [(17, y * 4, 1.0), (15, y * 8, -0.6), (11, y * 11, 1.4)], 1.1), Finish("6A5444", 0.9, amount=0.3), 0.5)
        ear = lambda p, y=y: smax(path([(-5, y * 7, 15), (-3, y * 13, 10), (-2, y * 16, 1), (-1, y * 16, -9)], [3.4, 5.0, 6.8, 5.4])(p), shell(ball((-1, 0, -1), (16, 16, 17.5)), 1.5)(p), 1.2)
        # A bite out of one of them.
        h.add(cut(ear, ball((5, y * 16, -6), 5.4)) if y < 0 else ear, PATCH, 0.8)
        # Heavy lids, sloping away outwards.
        h.add(lambda p, y=y: np.maximum(ball((11.6, y * 7.0, 5.4), (4.8, 5.2, 5.4))(p), 2.6 - 0.35 * (p[:, 1] * y - 7.0) - (p[:, 2] - 5.4)), TAN if y > 0 else fur)
    h.add(laid(skull_, [(4, -6, 18), (12, -9.5, 11), (15, -9, 0), (15, -7, -6)], 1.3), scar)
    h.add(laid(skull_, [(17, 4, 4), (21, 0, 5), (23, -4, 3)], 1.0), scar)
    collared(h, (-6, 0, -8), 11.6, 1.05)
    parts["Head"] = (h, (42, 0, 61))
    t = Sculpt()
    t.add(rough(path([(2, 0, -1), (-10, 0, -6), (-17, 0, -17), (-21, 0, -23)], [4.6, 4.4, 3.4, 1.4]), 4, 0.6, 5), fur)
    parts["Tail"] = (t, (-34, 0, 44))
    for name, thick, back in (("Front", 1.0, 0), ("Back", 1.2, 1)):
        u = Sculpt()
        u.add(path([(0, 0, 1), (-2 + 5 * back, 0, -9), (3 - 4 * back, 0, -19)], [7.4 * thick, 6.2 * thick, 4.2]), fur)
        parts[name + "Upper"] = (u, (22 if not back else -23, 8.5, 34))
        l = Sculpt()
        l.add(path([(0, 0, 0.5), (-1.6 - 2 * back, 0, -7), (0, 0, -12)], [4.4, 3.7, 3.6]), fur)
        l.add(ball((2.8, 0, -12.4), (6.4, 5.0, 3.2)), grey, 1.5)
        for y in (-1.6, 1.6):
            l.add(rod((7.8, y, -11), (8.8, y, -13.6), 0.6), DARK)
        parts[name + "Lower"] = (l, (25 if not back else -24, 8.5, 15.5))
    return parts


def bruin(daddy):
    fur = Finish("5E3A20", 0.95, second="2C180C", grain=5, amount=0.9) if daddy else Finish("8A5530", 0.95, second="4A2A14", grain=5, amount=0.85)
    tan = Finish("C09868", 0.95, second="8A6840", grain=5) if not daddy else Finish("A89880", 0.95, second="6E604E", grain=4)
    wide = 1.16 if daddy else 1.0
    parts = {}
    b = Sculpt()
    trunk_ = melt(melt(ball((14, 0, 42), (23, 20 * wide, 20)), ball((-19, 0, 40), (21, 19.5 * wide, 19)), 10), melt(ball((12, 0, 56), (14, 11, 10)), path([(24, 0, 50), (38, 0, 57)], [15, 13]), 7), 7)
    if daddy:
        trunk_ = melt(trunk_, ball((-3, 0, 31), (24, 21, 15)), 8)
    b.add(rough(trunk_, 5, 1.3, 3), fur)
    parts["Body"] = (b, (0, 0, 0))
    h = Sculpt()
    h.add(rough(melt(ball((2, 0, 2), (15.5, 16.5, 14.5)), path([(-2, 8, -3), (-2, -8, -3)], [12, 12]), 5), 4, 0.8, 4), fur)
    h.add(melt(path([(12, 0, -2), (22, 0, -4.5)], [8.6, 7.0]), path([(11, 0, -8), (20, 0, -9.5)], [6, 4.6]), 2), tan, 1.5)
    h.add(ball((28.6, 0, -0.6), (3.4, 4.8, 3.2)), DARK)
    h.add(path([(27, 0, -5), (24.4, 4.6, -8.2), (18, 7.4, -7.4)], [0.7, 0.8, 0.5]), DARK)
    h.add(path([(27, 0, -5), (24.4, -4.6, -8.2), (18, -7.4, -7.4)], [0.7, 0.8, 0.5]), DARK)
    for y in (-1, 1):
        h.add(cut(ball((-3, y * 13.4, 14.5), (4.4, 7.0, 7.4)), ball((1.8, y * 13.4, 14.8), (3.0, 4.6, 5.0))), fur)
        h.add(ball((-1.6, y * 13.4, 14.4), (2.4, 4.4, 4.8)), tan)
        h.add(ball((14.6, y * 6.6, 5.0), 2.7), DARK)
        h.add(ball((16.7, y * 6.6 + 0.8, 6.2), 0.9), GLINT)
        h.add(rough(path([(18.0, y * 3.0, 7.4 if daddy else 9.0), (13.8, y * 10.4, 11.4 if daddy else 10.0)], [2.6 if daddy else 1.7, 1.4]), 2, 0.5, 2), tan if daddy else fur)
        if daddy:
            h.add(path([(23, y * 3.0, -9), (24.6, y * 3.6, -13.4)], [1.6, 0.4]), BONE)  # a bottom set that sticks out
    if daddy:
        # Straight out of bed.
        blue, cream = Finish("5E8AD8", 0.95, second="3A5CA4", grain=8, amount=0.5), Finish("F4ECD8", 0.95, second="C8BEA4", grain=5, amount=0.5)
        line = [(-1, 0, 12), (-3, 2, 22), (-9, 8, 31), (-17, 17, 33), (-22, 25, 27), (-23, 29, 17)]
        cap = melt(ball((-1, 0, 12), (14.5, 15.5, 9)), path(line, [14, 11.5, 9, 7, 5, 3.4]), 3)
        cap = both(cap, lambda p: 11.0 + 0.10 * p[:, 0] - p[:, 2] - np.where(p[:, 0] < -14, 60, 0))
        h.add(cap, blue)
        path_ = [V(*q) for q in line]

        def bands(p):
            t = np.stack([np.linalg.norm(p - q, axis=-1) for q in path_], 0)
            i = np.clip(np.sort(t, 0)[0], 0, 40)
            return 3.4 - i if False else np.min([np.abs(((p - (path_[k] + path_[k + 1]) / 2) @ ((path_[k + 1] - path_[k]) / np.linalg.norm(path_[k + 1] - path_[k])))) + 0.0 * i + np.where(np.linalg.norm(p - (path_[k] + path_[k + 1]) / 2, axis=-1) > 14, 9, 0) for k in range(5)], axis=0) - 2.0
        h.add(both(lambda p: cap(p) - 0.45, bands), cream)
        h.add(fleece(moved(ring((0, 0, 0), 14.2, 3.4, squash=(1, 1.06)), (-0.6, 0, 11.4), turn((0, 1, 0), -6)), 4, 1.4, 2), cream)
        h.add(fleece(ball((-23, 30, 12), 6.6), 4, 1.8, 1), cream)
    parts["Head"] = (h, (42, 0, 61))
    t = Sculpt()
    t.add(rough(ball((-5, 0, -1), (6.5, 6, 5.5)), 3, 0.8, 5), fur)
    parts["Tail"] = (t, (-34, 0, 44))
    for name, back in (("Front", 0), ("Back", 1)):
        out = 4.5 * wide
        u = Sculpt()
        u.add(rough(path([(0, out - 2, 1), (3 - 4 * back, out, -19)], [12.4 * wide, 8.6 * wide]), 5, 0.8, 6), fur)
        parts[name + "Upper"] = (u, (22 if not back else -23, 8.5, 34))
        l = Sculpt()
        l.add(rough(rod((0, out, 1), (0, out, -9), 8.4 * wide, 7.4 * wide), 5, 0.6, 7), fur)
        l.add(ball((4.2, out, -9.6), (10.6, 8.4, 6.0)), fur, 2)
        for y in (-1.5, -0.5, 0.5, 1.5):
            l.add(path([(11.6, out + y * 4, -9.4), (16.0, out + y * 4.4, -11), (18.4, out + y * 4.4, -14.4)], [1.7, 1.4, 0.3]), BONE)
        parts[name + "Lower"] = (l, (25 if not back else -24, 8.5, 15.5))
    return parts


def bear():
    return bruin(False)


def daddy_bear():
    return bruin(True)


def egg():
    """Laid by the Broodmother. Leathery, veined, and something in it is awake."""
    skin = Finish("9A6E78", 0.35, second="5A2C3C", grain=7, amount=0.9)
    vein = Finish("FF3A60", 0.3, glow=0.7, amount=0)
    q = Sculpt()
    q.add(rough(ball((0, 0, 44), (34, 34, 46)), 8, 1.6, 3), skin)
    q.add(rough(ball((0, 0, 6), (42, 40, 10)), 6, 2.2, 5), Finish("3A1A28", 0.6, second="1A0A12", grain=5), 4)
    for k in range(6):
        a = k * np.pi / 3 + 0.3
        turn_ = lambda z, b: ((33.2 * np.sqrt(max(0.0, 1 - ((z - 44) / 46.5) ** 2)) + 1.0) * np.cos(b), (33.2 * np.sqrt(max(0.0, 1 - ((z - 44) / 46.5) ** 2)) + 1.0) * np.sin(b), z)
        q.add(path([turn_(14, a), turn_(34, a + 0.25), turn_(54, a - 0.05), turn_(74, a + 0.3)], [2.6, 2.0, 1.6, 0.5]), vein)
    return {"0": (q, (0, 0, 0))}


BEASTS = {"Egg": (egg, 1.0), "Wolf": (wolf, 1.0), "Grub": (grub, 1.0), "Broodmother": (broodmother, 1.6), "Hatchling": (hatchling, 0.6),
          "Sheep": (sheep, 1.0), "Ram": (ram, 1.0), "Puppy": (puppy, 1.0), "Mother": (mother, 1.0), "Bear": (bear, 1.0), "DaddyBear": (daddy_bear, 1.0)}
# Whose faces matter more than most.
HEADS = {"Sheep": 1900, "Ram": 2500, "Puppy": 2300, "Mother": 2300, "Bear": 1900, "DaddyBear": 2500}


def build(name):
    """Each part's mesh, and where its joint goes."""
    make, budget = BEASTS[name]
    out = {}
    for part, (s, at) in make().items():
        low, high = bounds(s, "", None)
        fine = {"Body": 1.1, "Head": 0.7}.get(part, 0.8)
        count = 2600 if part == "Body" else HEADS.get(name, 1100) if part == "Head" else 900 if name in HEADS else 1100
        out[part] = (s.mesh(low, high, fine, int(count * budget), weather=0.4), at)
    return out
