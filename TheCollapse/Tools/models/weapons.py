"""Weapons, held at the origin with the business end up Z and the edge facing X."""
from kit import *

WOOD = Finish("6B4526", 0.85, second="2E1B0E", grain=5)
DARKWOOD = Finish("3A2517", 0.8, second="160D07", grain=5)
LEATHER = Finish("5A3A24", 0.75, second="2A180D", grain=3)
IRON = Finish("8D9299", 0.42, 0.85, second="4A4038", grain=7, amount=0.6)
STEEL = Finish("C3CAD3", 0.28, 0.95, second="7C848E", grain=9)
BLACK = Finish("33343C", 0.38, 0.9, second="15151A", grain=8)
GOLD = Finish("E2A83A", 0.3, 0.95, second="8A5A14", grain=6)
BONE = Finish("CFC3A2", 0.7, second="857450", grain=5)
STRING = Finish("D8CDB0", 0.9, amount=0.1)


def grip(s, low, high, r, wrap=LEATHER):
    """Leather wound round a handle."""
    n = int((high - low) / 3.4)
    for i in range(n):
        z = low + (i + 0.5) * (high - low) / n
        s.add(ring((0, 0, z), r, 1.5, axis=2), wrap)


def blade(points, half, edge_soft=0.0):
    """A flat blade in the XZ plane. points is its outline as (x, z), going round."""
    pts = np.array(points, float)

    def flat(p):
        q = p[:, [0, 2]]
        d = np.full(len(p), 1e9)
        inside = np.zeros(len(p), bool)
        for i in range(len(pts)):
            a, b = pts[i], pts[(i + 1) % len(pts)]
            e = b - a
            w = q - a
            t = np.clip((w @ e) / (e @ e), 0, 1)
            d = np.minimum(d, np.linalg.norm(w - t[:, None] * e, axis=-1))
            hit = ((a[1] > q[:, 1]) != (b[1] > q[:, 1])) & (q[:, 0] < (b[0] - a[0]) * (q[:, 1] - a[1]) / (b[1] - a[1] + 1e-12) + a[0])
            inside ^= hit
        return np.where(inside, -d, d)

    def f(p):
        edge = flat(p)
        # Thick in the middle, thin at the edge.
        thick = np.minimum(half, 0.35 + 0.42 * np.maximum(-edge, 0))
        return np.maximum(edge, np.abs(p[:, 1]) - thick) * 0.8
    return f


def pickaxe():
    s = Sculpt()
    s.add(rough(path([(0, 0, -34), (0.8, 0, 5), (-0.6, 0, 40), (0, 0, 74)], [3.1, 2.5, 2.4, 2.9]), 9, 0.5, 1), WOOD)
    grip(s, -18, 8, 2.4)
    head = [(-40, 0, 53), (-31, 0, 62), (-16, 0, 69), (0, 0, 71), (16, 0, 69), (31, 0, 62), (40, 0, 53)]
    s.add(chiselled(path(head, [0.6, 2.9, 4.4, 5.6, 4.4, 3.2, 2.0]), 7, 1.4, 2), IRON)
    s.add(box((0, 0, 70), (6.4, 5.6, 6.2), soft=1.2), IRON)
    s.add(ring((0, 0, 62), 3.2, 1.4), BLACK)
    return s, (-46, -10, -40), (46, 10, 82)


def mace():
    s = Sculpt()
    s.add(rod((0, 0, -20), (0, 0, 52), 2.4, 2.8), DARKWOOD)
    grip(s, -16, 10, 2.6)
    s.add(ball((0, 0, -21), 4.0), IRON)
    s.add(ball((0, 0, 58), 8.0), IRON)
    for i in range(6):
        a = i * 2 * np.pi / 6
        d = V(np.cos(a), np.sin(a), 0)
        rot = turn((0, 0, 1), np.degrees(a))
        s.add(moved(blade([(3, -11), (10, -11), (15.5, -3), (15.5, 3), (10, 11), (3, 11)], 1.5), (0, 0, 58), rot), STEEL)
    s.add(rod((0, 0, 66), (0, 0, 76), 3.2, 0.6), STEEL)
    s.add(ring((0, 0, 45), 3.6, 1.6), IRON)
    return s, (-18, -18, -28), (18, 18, 80)


def frost_edge():
    ice = Finish("BFF0FF", 0.15, 0.2, second="5FB8E8", grain=10, glow=0.0)
    core = Finish("7FE4FF", 0.2, glow=0.9, amount=0.0)
    s = Sculpt()
    s.add(rod((0, 0, -13), (0, 0, 9), 2.2), DARKWOOD)
    grip(s, -11, 8, 2.2, Finish("27405C", 0.8))
    s.add(chiselled(ball((0, 0, -16), 4.4), 4, 1.2, 3), ice)
    s.add(blade([(-15, 14), (-13, 9), (-3, 8), (3, 8), (13, 9), (15, 14), (5, 13), (-5, 13)], 3.0), STEEL)
    s.add(chiselled(blade([(-5.6, 11), (5.6, 11), (6.8, 40), (5.2, 72), (0, 102), (-5.6, 74), (-6.4, 42)], 2.6), 11, 1.3, 5), ice)
    s.add(blade([(-1.1, 14), (1.1, 14), (1.1, 80), (0, 88), (-1.1, 80)], 3.4), core)
    for x, z, a in ((7, 24, -34), (-7, 34, 32), (6.5, 50, -28)):
        s.add(moved(chiselled(rod((0, 0, 0), (0, 0, 13), 2.6, 0.3), 5, 0.6, 4), (x * 0.7, 0, z), turn((0, 1, 0), -a)), ice)
    return s, (-19, -8, -24), (19, 8, 106)


def axe_blade(side, scale=1.0):
    pts = [(3, 62), (12, 66), (24, 82), (35, 88), (39, 74), (40, 62), (37, 48), (30, 36), (22, 48), (12, 56), (3, 58)]
    pts = [(side * x * scale, 62 + (z - 62) * scale) for x, z in pts]
    return blade(pts, 3.2)


def gravemaker():
    rune = Finish("B06CFF", 0.3, glow=1.0, amount=0.0)
    s = Sculpt()
    s.add(rough(rod((0, 0, -40), (0, 0, 76), 2.7, 3.0), 8, 0.5, 4), DARKWOOD)
    grip(s, -14, 12, 2.7, Finish("41304E", 0.8))
    s.add(axe_blade(1), BLACK)
    s.add(both(axe_blade(1), lambda p: 31 - np.hypot(p[:, 0] - 0, p[:, 2] - 62)), STEEL)
    # A spike of bone behind, and a skull where they meet.
    s.add(path([(-3, 0, 62), (-14, 0, 65), (-24, 0, 74)], [4.4, 3.2, 0.5]), BONE)
    s.add(ball((0, 0, 64), (6.4, 6.6, 7.4)), BONE)
    s.add(ball((0, 0, 57), (4.4, 5.0, 4.4)), BONE)
    for y in (-1, 1):
        s.add(ball((2.6, y * 5.6, 65), 2.0), rune)
        s.add(ball((-2.6, y * 5.6, 65), 2.0), rune)
        for z in (52, 60, 68, 76):
            s.add(box((20 + (z == 60) * 3 + (z == 68) * 2, y * 2.6, z), (3.6, 0.9, 0.8), turn((0, 1, 0), 24 * (1 if z % 16 else -1))), rune)
    s.add(rod((0, 0, 72), (0, 0, 88), 2.8, 0.4), BLACK)
    s.add(ball((0, 0, -42), 4.2), BONE)
    return s, (-28, -10, -48), (43, 10, 92)


def worldsplitter():
    lava = Finish("FF5A18", 0.4, glow=1.0, second="FFB030", grain=6, amount=0.8)
    stone = Finish("4A3B38", 0.75, 0.3, second="1D1413", grain=8)
    s = Sculpt()
    s.add(rough(rod((0, 0, -46), (0, 0, 84), 3.2, 3.8), 9, 0.7, 6), BLACK)
    grip(s, -16, 14, 3.1, Finish("6A1C12", 0.8))

    def cracks(p):
        a, b, _ = cells(p, 13, 5)
        return (b - a) - 1.3
    for side in (1, -1):
        head = chiselled(axe_blade(side, 1.18), 12, 1.6, 7)
        s.add(cut(head, cracks), stone)
        s.add(lambda p, h=head: h(p) + 0.9, lava)
        edge = both(axe_blade(side, 1.18), lambda p: 38 - np.hypot(p[:, 0], p[:, 2] - 62))
        s.add(edge, Finish("FFD9A0", 0.25, 0.7, glow=0.35, amount=0.0))
    s.add(chiselled(ball((0, 0, 62), (9, 7.5, 12)), 7, 1.8, 3), stone)
    for y in (-1, 1):
        s.add(ball((0, y * 6.6, 62), (4, 2.2, 5)), lava)
    s.add(rod((0, 0, 74), (0, 0, 100), 4.2, 0.4), stone)
    s.add(chiselled(ball((0, 0, -48), 5.4), 5, 1.2, 8), stone)
    return s, (-52, -13, -56), (52, 13, 104)


def bow(limb, tall, curve, thick, seed=0, facets=0.0):
    """A bow held in the middle, string towards -X. Returns its limb shape and where the string is tied."""
    top = [(3.5, 0, 0), (5.5, 0, tall * 0.22), (3 + curve * 0.3, 0, tall * 0.5), (-5 - curve * 0.4, 0, tall * 0.82), (-9 + curve, 0, tall)]
    r = [thick, thick * 1.1, thick * 0.95, thick * 0.7, thick * 0.35]

    def f(p):
        q = p * np.array([1, 0.62, 1])
        q[:, 2] = np.abs(q[:, 2])
        d = path(top, r)(q)
        return d + (facets * (cells(p, 7, seed)[0] / 7 - 0.45) if facets else 0.35 * noise(p, 7, seed))
    # The string meets the limbs where they turn forward again.
    return f, top[3]


def short_bow():
    s = Sculpt()
    f, end = bow(None, 48, 0, 2.6, 1)
    s.add(f, WOOD)
    grip(s, -7, 7, 3.4)
    s.parts = [(p if m is not LEATHER else moved(p, (3.6, 0, 0)), m, b) for p, m, b in s.parts]
    s.add(rod((end[0], 0, -end[2]), (end[0], 0, end[2]), 0.55), STRING)
    return s, (-14, -8, -53), (12, 8, 53)


def hunting_bow():
    horn = Finish("8A6A3E", 0.55, second="3E2A14", grain=6)
    s = Sculpt()
    f, end = bow(None, 60, 5, 3.2, 2)
    s.add(f, horn)
    for z in (-1, 1):
        for k in (18, 34, 46):
            x = 5 if k == 18 else 2.5 if k == 34 else -4
            s.add(ring((x, 0, z * k), 3.4, 1.1, squash=(1, 1.3)), IRON)
        s.add(path([(-4, 0, z * 58), (2, 0, z * 65)], [1.8, 0.4]), BONE)
    n = len(s.parts)
    grip(s, -8, 8, 3.8, Finish("6E2C1C", 0.8))
    s.parts = s.parts[:n] + [(moved(p, (3.6, 0, 0)), m, b) for p, m, b in s.parts[n:]]
    s.add(rod((end[0], 0, -end[2]), (end[0], 0, end[2]), 0.6), STRING)
    return s, (-14, -9, -70), (14, 9, 70)


def long_night():
    night = Finish("2A2140", 0.35, 0.6, second="0E0A1A", grain=9)
    star = Finish("B49CFF", 0.3, glow=1.0, amount=0.0)
    s = Sculpt()
    f, end = bow(None, 68, 8, 3.4, 4, facets=2.2)
    s.add(f, night)
    for z in (-1, 1):
        for k, x in ((16, 5.5), (28, 5), (40, 1), (51, -5)):
            s.add(moved(chiselled(ball((0, 0, 0), (2.4, 3.6, 3.4)), 3, 0.6, 2), (x, 0, z * k)), star)
        s.add(path([(4, 0, z * 22), (14, 0, z * 31), (17, 0, z * 44)], [2.6, 1.9, 0.3]), night)
    s.add(moved(chiselled(ball((0, 0, 0), (4.6, 5.4, 9)), 5, 1, 6), (4, 0, 0)), Finish("4A3A78", 0.5, 0.5))
    s.add(rod((end[0], 0, -end[2]), (end[0], 0, end[2]), 0.6), star)
    return s, (-15, -9, -72), (21, 9, 72)


def dragonspine():
    fire = Finish("FF8A20", 0.35, glow=1.0, second="FFD060", grain=5, amount=0.7)
    red = Finish("7A1E14", 0.5, 0.2, second="2E0A08", grain=7)
    s = Sculpt()
    f, end = bow(None, 70, 10, 3.6, 6, facets=1.6)
    s.add(f, red)
    for z in (-1, 1):
        # The spine: a row of spikes that shrink towards the tips.
        for k in range(7):
            t = (k + 1) / 8.0
            x = np.interp(t, [0, 0.22, 0.5, 0.82, 1], [3.5, 5.5, 6, -9, 1])
            h = 13 * (1 - 0.6 * t)
            s.add(path([(x + 1, 0, z * 70 * t), (x + h, 0, z * (70 * t + 5))], [2.6 * (1 - 0.5 * t), 0.3]), BONE)
            s.add(ball((x - 1.4, 0, z * (70 * t - 4)), (1.6, 3.0, 2.0)), fire)
    # A dragon's skull round the grip.
    s.add(ball((6, 0, 9), (7, 6, 6)), BONE)
    s.add(path([(9, 0, 9), (19, 0, 5)], [4.4, 2.2]), BONE)
    for y in (-1, 1):
        s.add(ball((9.5, y * 4.4, 11), 1.9), fire)
        s.add(path([(3, y * 4, 13), (-5, y * 8, 20), (-8, y * 7, 27)], [2.0, 1.4, 0.3]), BONE)
    s.add(rod((end[0], 0, -end[2]), (end[0], 0, end[2]), 0.7), fire)
    return s, (-15, -12, -78), (28, 12, 78)


def staff_pole(s, wood, seed, low=-62, high=66, r=2.6):
    s.add(rough(path([(0, 0, low), (1.2, 0.6, low * 0.5), (-0.8, -0.8, 0), (0.9, 0.7, high * 0.5), (0, 0, high)], [r, r * 0.9, r * 0.95, r, r * 1.25]), 7, 0.7, seed), wood)


def oak_staff():
    glow = Finish("7FB8FF", 0.3, glow=0.9, amount=0.0)
    s = Sculpt()
    staff_pole(s, WOOD, 3)
    grip(s, -8, 10, 2.7)
    for a in (0, 120, 240):
        c, d = np.cos(np.radians(a)), np.sin(np.radians(a))
        s.add(path([(0, 0, 62), (9 * c, 9 * d, 71), (9.5 * c, 9.5 * d, 82), (3 * c, 3 * d, 91)], [2.8, 2.1, 1.7, 0.6]), WOOD, 1.0)
    s.add(ball((0, 0, 78), 6.2), glow)
    return s, (-15, -15, -66), (15, 15, 96)


def ember_staff():
    coal = Finish("FF6A1C", 0.5, glow=1.0, second="FFC040", grain=4, amount=0.9)
    s = Sculpt()
    staff_pole(s, Finish("2B1C16", 0.85, second="0C0706"), 5)
    grip(s, -8, 10, 2.7, Finish("7A2A14", 0.8))
    # An iron basket of coals.
    for a in range(6):
        c, d = np.cos(a * np.pi / 3), np.sin(a * np.pi / 3)
        s.add(path([(3 * c, 3 * d, 62), (11 * c, 11 * d, 70), (11.5 * c, 11.5 * d, 84), (8 * c, 8 * d, 94)], [1.6, 1.5, 1.4, 0.4]), IRON)
    for z in (70, 84):
        s.add(ring((0, 0, z), 11.2, 1.3), IRON)
    s.add(chiselled(ball((0, 0, 77), (8.4, 8.4, 8.8)), 6, 2.0, 4), coal)
    return s, (-15, -15, -66), (15, 15, 98)


def storm_rod():
    spark = Finish("FFF07A", 0.3, glow=1.0, amount=0.0)
    s = Sculpt()
    s.add(rod((0, 0, -58), (0, 0, 64), 2.2, 2.6), BLACK)
    grip(s, -8, 10, 2.5, Finish("3C4A6A", 0.7))
    for z in (-40, -24, 26, 40, 54):
        s.add(ring((0, 0, z), 3.0, 1.5), GOLD)
    # Two forks with lightning jumping between them.
    for x in (-1, 1):
        s.add(path([(0, 0, 60), (x * 13, 0, 70), (x * 15, 0, 88), (x * 7, 0, 102)], [3.4, 2.6, 2.2, 0.4]), GOLD)
    s.add(path([(-13, 0, 76), (-5, 2, 82), (-3, -1, 75), (5, 1, 84), (6, -1, 76), (13, 0, 82)], [1.1, 1.2, 1.2, 1.2, 1.2, 1.0]), spark)
    s.add(path([(-11, 0, 94), (-4, -2, 89), (0, 1, 96), (5, 0, 89), (11, 0, 93)], [0.9, 1.1, 1.1, 1.1, 0.9]), spark)
    s.add(moved(chiselled(ball((0, 0, 0), (3.6, 3.6, 5)), 4, 0.8, 5), (0, 0, 66)), spark)
    s.add(rod((0, 0, -58), (0, 0, -68), 2.6, 0.4), GOLD)
    return s, (-20, -8, -70), (20, 8, 106)


def dead_sun():
    sun = Finish("FF3A10", 0.4, glow=1.0, second="FF9A30", grain=5, amount=0.8)
    crust = Finish("241614", 0.8, 0.2, second="090505", grain=6)
    s = Sculpt()
    staff_pole(s, BLACK, 8, r=2.8)
    grip(s, -8, 10, 2.9, Finish("5C1010", 0.7))

    def cracks(p):
        a, b, _ = cells(p, 7.5, 11)
        return (b - a) - 1.0
    s.add(ball((0, 0, 82), 11.2), sun)
    s.add(cut(ball((0, 0, 82), 12.4), cracks), crust)
    # Broken rings that hang round it.
    for k, (tilt, r) in enumerate(((24, 18.5), (-38, 21.5))):
        rot = turn((1, 0.4 * (1 - 2 * k), 0), tilt)
        whole = moved(ring((0, 0, 0), r, 1.7), (0, 0, 82), rot)
        s.add(cut(whole, box((8 * (1 - 2 * k), 20, 82), (7, 9, 16))), GOLD)
        for a in range(0, 360, 60):
            c, d = np.cos(np.radians(a)), np.sin(np.radians(a))
            s.add(moved(rod((r * c, r * d, 0), ((r + 6) * c, (r + 6) * d, 0), 1.6, 0.3), (0, 0, 82), rot), GOLD)
    for a in (0, 120, 240):
        c, d = np.cos(np.radians(a)), np.sin(np.radians(a))
        s.add(path([(0, 0, 60), (8 * c, 8 * d, 66), (11 * c, 11 * d, 74)], [3.0, 2.2, 0.6]), BLACK)
    return s, (-31, -31, -66), (31, 31, 112)


WEAPONS = {
    "Pickaxe": pickaxe, "IronMace": mace, "FrostEdge": frost_edge, "Gravemaker": gravemaker, "Worldsplitter": worldsplitter,
    "ShortBow": short_bow, "HuntingBow": hunting_bow, "LongNight": long_night, "Dragonspine": dragonspine,
    "OakStaff": oak_staff, "EmberStaff": ember_staff, "StormRod": storm_rod, "DeadSun": dead_sun}


def make(name, step=0.9, triangles=2600):
    s, low, high = WEAPONS[name]()
    return s.mesh(low, high, step, triangles)
