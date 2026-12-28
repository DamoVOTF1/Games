"""Everything beside the track. Centimetres, standing on the ground at 0 unless it says otherwise."""
import numpy as np

import hard
from kit import V, Finish, Mesh, Sculpt, ball, box, chiselled, cut, disc, melt, ring, rod, rough, smax, turn, noise

F = Finish
MAIN = F("F4F4F4", rough=0.5, tint=1.0, amount=0)
SECOND = F("F4F4F4", rough=0.5, tint=0.5, amount=0)
WHITE = F("EFEDE6", rough=0.6)
DARK = F("24272B", rough=0.7)
STEEL = F("9DA3A8", rough=0.45, metal=0.7)
WOOD = F("7A5B3C", rough=0.9)
GLASS = F("16303D", rough=0.1, metal=0.5)
rng = np.random.default_rng(8)


# ---- Plants. The fourth channel is how much the wind moves them ------------------------------------------------------

def leafy(colour, move, r=0.9):
    return F(colour, rough=r, tint=move)


def pine(seed, tall, tiers, wide):
    r = np.random.default_rng(seed)
    parts = [hard.tube([(0, 0, -30), (r.uniform(-8, 8), r.uniform(-8, 8), tall * 0.5), (0, 0, tall * 0.96)], [tall * 0.021, tall * 0.014, 2], leafy("5A4332", 0.0), 7)]
    sides = 11
    for k in range(tiers):
        u = k / (tiers - 1)
        low = tall * (0.14 + 0.74 * u)
        reach = wide * (1 - u) ** 0.8 + 24
        height = tall * 0.24 * (1 - 0.45 * u)
        a = np.arange(sides * 2) / (sides * 2) * 2 * np.pi + r.uniform(0, 6)
        out = np.where(np.arange(sides * 2) % 2, 0.62, 1.0) * reach * r.uniform(0.86, 1.1, sides * 2)
        rim = np.stack([np.cos(a) * out, np.sin(a) * out, low - np.where(np.arange(sides * 2) % 2, -0.02, 0.05) * tall * r.uniform(0.6, 1.2, sides * 2)], -1)
        top = V(0, 0, low + height)
        v = np.concatenate([rim, [top], [V(0, 0, low + height * 0.22)]])
        n = sides * 2
        f = [(i, (i + 1) % n, n) for i in range(n)] + [((i + 1) % n, i, n + 1) for i in range(n)]
        shade = ("2E5A3A", "376A41", "2A5238", "437A48")[k % 4]
        parts.append(hard._made(v, f, leafy(shade, 0.1 + 0.5 * u), 60))
    m = Mesh.join(parts).shade(0, reach=wide * 1.2, rays=48)
    # Sunlit tips
    far = np.clip(np.hypot(m.v[:, 0], m.v[:, 1]) / wide, 0, 1)[:, None]
    m.look[:, :3] = np.clip(m.look[:, :3] * (0.75 + 0.9 * far), 0, 1)
    return m


def palm(seed):
    r = np.random.default_rng(seed)
    lean = r.uniform(60, 130)
    line = [(lean * t * t, 0, 760 * t) for t in np.linspace(0, 1, 8)]
    parts = [hard.tube([(0, 0, -30)] + line, [30, 24, 19, 17, 16, 15, 15, 14, 16], leafy("8A7356", 0.0), 8)]
    top = V(*line[-1])
    for k in range(13):
        a = k / 13 * 2 * np.pi + r.uniform(-0.2, 0.2)
        way = V(np.cos(a), np.sin(a), 0)
        side = V(-np.sin(a), np.cos(a), 0)
        lift = r.uniform(0.15, 0.75)
        long = r.uniform(290, 370)
        t = np.linspace(0, 1, 7)
        mid = [top + way * long * x * (1 - 0.18 * x) + V(0, 0, long * (lift * x - (0.55 + lift) * x * x)) for x in t]
        wide = 52 * np.sin(np.pi * np.clip(t * 0.92 + 0.08, 0, 1)) ** 0.7
        v, f = [], []
        for i, p in enumerate(mid):
            v += [p - side * wide[i] - V(0, 0, wide[i] * 0.55), p, p + side * wide[i] - V(0, 0, wide[i] * 0.55)]
        for i in range(6):
            b = i * 3
            f += [(b, b + 3, b + 1), (b + 1, b + 3, b + 4), (b + 1, b + 4, b + 2), (b + 2, b + 4, b + 5)]
        for flip in (False, True):
            m = hard._made(v, [t_[::-1] for t_ in f] if flip else f, leafy(("5E9447", "6FA24C", "4E8440")[k % 3], 1.0), 70)
            m.look[:, 3] = np.clip(np.linalg.norm(m.v - top, axis=-1) / long, 0, 1)
            parts.append(m)
    for k in range(4):
        parts.append(hard.lathe([(0, -11), (9, -6), (11, 0), (8, 8), (0, 11)], leafy("6B4A2C", 0.0), 7, top + V(16 * np.cos(k * 1.6), 16 * np.sin(k * 1.6), -14)))
    return Mesh.join(parts).shade(0, reach=200, rays=32)


def bush():
    s = Sculpt()
    r = np.random.default_rng(4)
    for k in range(7):
        a, d = r.uniform(0, 6.28), r.uniform(0, 55)
        s.add(chiselled(ball((np.cos(a) * d, np.sin(a) * d, 34 + r.uniform(-8, 22)), r.uniform(34, 52)), 24, 16, k), leafy(("4C7A3C", "5B8A43", "426E38")[k % 3], 0.35, 0.95))
    return s.mesh((-120, -120, -6), (120, 120, 120), 7, 420, 60, weather=0.3)


def grass(seed, colours, tall, many):
    r = np.random.default_rng(seed)
    parts = []
    for k in range(many):
        a, d = r.uniform(0, 6.28), r.uniform(0, 26)
        base = V(np.cos(a) * d, np.sin(a) * d, -2)
        way = r.uniform(0, 6.28)
        side = V(np.cos(way), np.sin(way), 0) * r.uniform(1.6, 2.8)
        h = tall * r.uniform(0.6, 1.1)
        tip = base + V(np.cos(a) * h * 0.3, np.sin(a) * h * 0.3, h)
        mid = (base + tip) / 2 + V(0, 0, h * 0.10)
        v = [base - side, base + side, mid - side * 0.8, mid + side * 0.8, tip]
        m = hard._made(v + v, [(0, 1, 3), (0, 3, 2), (2, 3, 4), (8, 6, 5), (7, 8, 5), (9, 8, 7)], leafy(colours[k % len(colours)], 1.0), 80)
        up = np.clip(m.v[:, 2] / tall, 0, 1)
        m.look[:, 3] = up ** 1.5
        m.look[:, :3] *= (0.45 + 0.75 * up)[:, None]
        # Lit from above whichever way it faces, or half of it looks black.
        m.n = np.tile(V(0, 0, 1), (len(m.n), 1))
        parts.append(m)
    return Mesh.join(parts)


# ---- Rocks: they take their colour from where they are ------------------------------------------------------------

def rock(seed, size):
    r = np.random.default_rng(seed)
    s = Sculpt()
    s.add(chiselled(ball((0, 0, size[2] * 0.45), (size[0], size[1], size[2] * 0.75)), 70, 46, seed), F("F0F0F0", rough=0.95, tint=1.0, second="A8A29A", grain=30, amount=0.8))
    b = V(*size) * 1.15
    return s.mesh((-b[0], -b[1], -30), (b[0], b[1], b[2] * 1.4), 8, 520, 30, weather=0.5)


def arch():
    """A bridge of rock for the track to go under. It is across Y, and 25 m from foot to foot."""
    s = Sculpt()

    def shape(p):
        q = p.copy()
        # Layers stick out more or less.
        q[:, 0] *= 1 + 0.10 * np.sin(p[:, 2] / 52.0) + 0.05 * np.sin(p[:, 2] / 19.0)
        flat = np.hypot(q[:, 1] / 1.0, np.maximum(q[:, 2], -400) / 0.86) - 1480
        thick = 300 + 130 * np.clip(np.abs(q[:, 1]) / 1400, 0, 1) ** 2
        return np.hypot(np.abs(flat) * 0.9, q[:, 0]) - thick
    s.add(rough(chiselled(shape, 330, 150, 3), 120, 22, 4), F("F0F0F0", rough=0.95, tint=1.0, second="B09A8A", grain=160, amount=0.9))
    m = s.mesh((-620, -2000, -200), (620, 2000, 1800), 42, 5200, 34, weather=0.6)
    band = 0.80 + 0.22 * np.sin(m.v[:, 2] / 52.0 + 0.4 * np.sin(m.v[:, 1] / 300)) + 0.10 * np.sin(m.v[:, 2] / 21.0)
    m.look[:, :3] = np.clip(m.look[:, :3] * band[:, None], 0, 1)
    return m


# ---- By the track -------------------------------------------------------------------------------------------------

def bale():
    s = Sculpt()
    s.add(box((0, 0, 36), (36, 74, 36), soft=9), MAIN)
    for y in (-38, 38):
        s.add(box((0, y, 36), (37.2, 3, 37.2), soft=2), WHITE)
    return s.carve((-42, -80, -4), (42, 80, 78), 3, 420, weather=0.1)


def tyres():
    s = Sculpt()
    for k in range(4):
        s.add(ring((rng.uniform(-3, 3), rng.uniform(-3, 3), 11 + 21 * k), 24, 10.5), SECOND if k == 3 else F("1D1D1E", rough=0.95, second="3A332C", grain=12))
    return s.mesh((-42, -42, -2), (42, 42, 90), 3.4, 900, 50)


def person(kind):
    """Cheap, because there are thousands of them."""
    leg, skin, hair = SECOND, F(("C98F6B", "8C5A3C", "E0B08E")[kind % 3], rough=0.7), F(("2B1D14", "5A3A1E", "111111")[kind % 3], rough=0.9)
    p = [hard.box((0, -9, 40), (8, 7, 41), leg), hard.box((0, 9, 40), (8, 7, 41), leg)]
    p.append(hard.box((0, 0, 110), (11, 21, 31), MAIN, taper=(0.9, 1.08)))
    p.append(hard.lathe([(0, 143), (7, 145), (10, 156), (8, 167), (0, 171)], skin, 6))
    p.append(hard.lathe([(10.5, 159), (10.8, 165), (6, 174), (0, 175)], MAIN if kind == 2 else hair, 6))
    if kind == 0:
        arms = [((0, -24, 136), (18, -30, 112), (30, -10, 118)), ((0, 24, 136), (18, 30, 112), (30, 10, 118))]
    elif kind == 1:
        arms = [((0, -24, 136), (4, -40, 158), (6, -34, 190)), ((0, 24, 136), (4, 40, 158), (6, 34, 190))]
    else:
        arms = [((0, -24, 136), (4, -40, 160), (8, -30, 192)), ((0, 24, 136), (3, 30, 108), (12, 28, 84))]
    for a in arms:
        p += [hard.tube(a[:2], 5.5, MAIN, 4), hard.tube(a[1:], [5, 4.5], skin, 4)]
    return Mesh.join(p).shade(0, reach=60, rays=24)


def stand():
    """12 m of grandstand. People look along X. Rows are where Source/GateDrop/Scenery/Layout.cpp puts them."""
    p = []
    for k in range(8):
        x, z = -95 * k, 120 + 52 * k
        p.append(hard.box((x - 47, 0, z - 6), (48, 600, 6), F("AEB4B8", rough=0.7)))
        p.append(hard.box((x - 88, 0, z + 20), (5, 600, 20), MAIN if k % 2 else SECOND))
    for y in (-590, -200, 200, 590):
        p.append(hard.tube([(0, y, 0), (0, y, 114)], 7, STEEL, 6))
        p.append(hard.tube([(-380, y, 0), (-380, y, 310)], 7, STEEL, 6))
        p.append(hard.tube([(-750, y, 0), (-750, y, 1010)], 11, STEEL, 6))
        p.append(hard.tube([(0, y, 110), (-750, y, 480)], 6, STEEL, 6))
        p.append(hard.tube([(0, y, 10), (-380, y, 300)], 4, STEEL, 5))
        p.append(hard.tube([(-750, y, 960), (60, y, 1050)], 9, STEEL, 6))
        p.append(hard.tube([(-750, y, 760), (-330, y, 1000)], 6, STEEL, 5))
    p.append(hard.box((6, 0, 175), (4, 600, 52), MAIN))
    roof = turn((0, 1, 0), -6.3)
    p.append(hard.box((-340, 0, 1026), (430, 600, 7), WHITE, roof))
    p.append(hard.box((86, 0, 1056), (6, 600, 24), MAIN))
    return Mesh.join(p).shade(0, reach=500, rays=40)


def tower():
    p = []
    for y in (-60, 60):
        for x in (-60, 60):
            p.append(hard.tube([(x, y, 0), (x * 0.45, y * 0.45, 1700)], [8, 5], STEEL, 5))
    z = 0
    while z < 1650:
        a, b = 60 * (1 - 0.55 * z / 1700), 60 * (1 - 0.55 * (z + 170) / 1700)
        for s in (-1, 1):
            p.append(hard.tube([(-a, s * a, z), (b, s * b, z + 170)], 3, STEEL, 4))
            p.append(hard.tube([(s * a, a, z), (s * b, -b, z + 170)], 3, STEEL, 4))
        z += 170
    p.append(hard.box((10, 0, 1790), (14, 230, 95), DARK, turn((0, 1, 0), 24)))
    p.append(hard.box((0, 0, 30), (95, 95, 30), F("8D8A84", rough=0.95)))
    return Mesh.join(p).shade(0, reach=120, rays=32)


def lamps():
    """The lights on a tower, on their own so that they can shine."""
    r = turn((0, 1, 0), 24)
    p = []
    for y in range(6):
        for z in range(3):
            at = V(10, 0, 1790) + r @ V(16, (y - 2.5) * 74, (z - 1) * 60)
            p.append(hard.lathe([(0, 0), (26, 0), (24, 5), (0, 9)], F("FFFFFF", rough=0.3, tint=1.0), 10, at, r @ turn((0, 1, 0), 90)))
    return Mesh.join(p)


def truss(a, b, wide, m, bars, thin=4):
    a, b = V(*a), V(*b)
    way = (b - a) / np.linalg.norm(b - a)
    side = np.cross(way, V(1, 0, 0))
    p, last = [], None
    corner = [V(wide, 0, 0) + side * wide, V(-wide, 0, 0) + side * wide, V(-wide, 0, 0) - side * wide, V(wide, 0, 0) - side * wide]
    p += [hard.tube([a + c, b + c], thin * 1.4, m, 5) for c in corner]
    for k in range(bars):
        s, e = a + (b - a) * k / bars, a + (b - a) * (k + 1) / bars
        for i in range(4):
            p.append(hard.tube([s + corner[(i + k) % 4], e + corner[(i + k + 1) % 4]], thin * 0.7, m, 4))
    return p


def start_gantry():
    """Over the start gate: 58 m across Y."""
    p = []
    for y in (-2850, 2850):
        p += truss((0, y, 0), (0, y, 1000), 45, STEEL, 8)
        p.append(hard.box((0, y, 25), (120, 120, 25), F("8D8A84", rough=0.95)))
    p += truss((0, -2850, 1000), (0, 2850, 1000), 45, STEEL, 40)
    return Mesh.join(p)


def arch_inflated():
    """An inflatable arch across the track, 21 m wide inside."""
    a = np.linspace(0, 1, 26)
    line = []
    for t in a:
        # Straight legs and a flat top, with fat round corners.
        ang = np.pi * (1 - t)
        c, s = np.cos(ang), np.sin(ang)
        k = (abs(c) ** 4.2 + abs(s) ** 4.2) ** (-1 / 4.2)
        line.append((0, 1180 * c * k, 860 * s * k))
    line[0], line[-1] = (0, -1180, -20), (0, 1180, -20)
    p = []
    for i in range(25):
        p.append(hard.tube([line[i], line[i + 1]], 118, (MAIN, SECOND)[(i // 2) % 2], 16))
    for i in range(1, 25):
        p.append(hard.lathe([(0, -118), (60, -101), (100, -62), (118, 0), (100, 62), (60, 101), (0, 118)], (MAIN, SECOND)[(i // 2) % 2], 14, line[i]))
    m = Mesh.join(p)
    return m.shade(0, reach=300, rays=32)


def gate():
    """One place on the start line. It falls backwards, towards the riders, about 0."""
    p = [hard.tube([(0, -50, 0), (0, -50, 62), (0, 50, 62), (0, 50, 0)], 2.4, MAIN, 6)]
    p += [hard.tube([(0, y, 0), (0, y, 62)], 1.6, STEEL, 5) for y in (-25, 0, 25)]
    return Mesh.join(p)


def flag():
    """A tall feather banner. The cloth takes the wind."""
    pole = hard.tube([(0, 0, 0), (0, 0, 330), (0, 12, 420), (0, 46, 468), (0, 84, 470)], [3, 2.4, 2, 1.6, 1.4], F("DDDDDD", rough=0.5, tint=0.0), 5)
    v, f = [], []
    n = 12
    for i in range(n + 1):
        t = i / n
        z = 70 + 392 * t
        near = 2 if z < 330 else 2 + (z - 330) ** 1.6 / 58
        far = 88 if t < 0.94 else 80
        for y in (near, (near * 2 + far) / 3, (near + far * 2) / 3, far):
            v.append((0, y, z - 10 * (y - near) / 88))
    for i in range(n):
        for k in range(3):
            a = i * 4 + k
            f += [(a, a + 1, a + 5), (a, a + 5, a + 4)]
    cloth = [hard._made(v, [t[::-1] for t in f] if back else f, F("FFFFFF", rough=0.8, tint=1.0), 80) for back in (False, True)]
    for c in cloth:
        c.look[:, 3] = 0.25 + 0.75 * np.clip(c.v[:, 1] / 88, 0, 1)
        c.look[(c.v[:, 2] > 235) & (c.v[:, 2] < 300), :3] = 1.0
        c.look[(c.v[:, 2] < 235) | (c.v[:, 2] > 300), :3] *= 0.92
    return Mesh.join([pole] + cloth)


def truck():
    p = [hard.box((-150, 0, 235), (520, 125, 145), MAIN), hard.box((-150, 0, 100), (520, 60, 12), DARK)]
    p.append(hard.box((-150, 0, 180), (521, 126, 16), SECOND))
    p += [hard.box((480, 0, 190), (95, 122, 130), SECOND, taper=(0.86, 0.95)), hard.box((560, 0, 236), (22, 104, 44), GLASS), hard.box((585, 0, 90), (14, 124, 34), DARK)]
    for x in (-560, -440, 330, 520):
        for y in (-104, 104):
            p.append(hard.lathe([(0, -16), (34, -16), (50, -12), (50, 12), (34, 16), (0, 16)], DARK, 14, (x, y, 50), turn((1, 0, 0), 90)))
            p.append(hard.lathe([(0, -17.5), (22, -17.5), (22, 17.5), (0, 17.5)], STEEL, 10, (x, y, 50), turn((1, 0, 0), 90)))
    return Mesh.join(p).shade(0, reach=300, rays=32)


def tent():
    p = [hard.tube([(x, y, 0), (x, y, 240)], 5, STEEL, 5) for x in (-290, 290) for y in (-290, 290)]
    v = [(-300, -300, 240), (300, -300, 240), (300, 300, 240), (-300, 300, 240), (0, 0, 430)]
    drop = [(x, y, 200) for x, y, _ in v[:4]]
    for i in range(4):
        j = (i + 1) % 4
        p.append(hard.sheet([v[i], v[j], v[4]], MAIN if i % 2 else SECOND))
        p.append(hard.sheet([drop[i], drop[j], v[j], v[i]], MAIN))
    return Mesh.join(p).shade(0, reach=300, rays=32)


def bus():
    yellow = F("E9A91C", rough=0.45, second="B97F12", grain=60, amount=0.3)
    p = [hard.box((0, 0, 170), (520, 122, 105), yellow, taper=(1, 0.94)), hard.box((0, 0, 282), (505, 104, 9), WHITE)]
    p.append(hard.box((560, 0, 120), (60, 112, 52), yellow, taper=(0.9, 0.95)))
    p.append(hard.box((618, 0, 118), (5, 74, 34), DARK))
    for y in (-1, 1):
        for k in range(9):
            p.append(hard.box((-440 + k * 104, y * 117, 214), (42, 3, 34), GLASS))
        for z in (110, 156):
            p.append(hard.box((0, y * 121, z), (518, 2, 5), DARK))
        for x in (-330, 440):
            p.append(hard.lathe([(0, -18), (34, -18), (52, -13), (52, 13), (34, 18), (0, 18)], DARK, 16, (x, y * 100, 52), turn((1, 0, 0), 90)))
            p.append(hard.lathe([(0, -20), (20, -20), (20, 20), (0, 20)], WHITE, 10, (x, y * 100, 52), turn((1, 0, 0), 90)))
        p.append(hard.lathe([(0, 0), (16, 0), (14, 6), (0, 8)], WHITE, 10, (622, y * 88, 122), turn((0, 1, 0), 90)))
    p.append(hard.box((517, 0, 222), (6, 100, 36), GLASS))
    return Mesh.join(p).shade(0.1, reach=260, rays=40)


# ---- Further off --------------------------------------------------------------------------------------------------

def balloon():
    prof = [(38, 330), (120, 430), (300, 620), (520, 860), (720, 1130), (850, 1420), (890, 1700), (840, 1960), (700, 2190), (480, 2350), (230, 2440), (0, 2465)]
    kinds = (MAIN, SECOND, WHITE)

    def paint(k, i):
        gore = k // 2
        return WHITE if i in (5, 6) and gore % 2 else kinds[(gore + (i > 6)) % 3 if gore % 2 else 0]
    p = [hard.lathe(prof, MAIN, 32, crease=60, paint=paint)]
    p.append(hard.lathe([(30, 335), (112, 432)], DARK, 16))
    for a in range(4):
        x, y = 48 * np.cos(a * np.pi / 2 + 0.78), 48 * np.sin(a * np.pi / 2 + 0.78)
        p.append(hard.tube([(x, y, 105), (x * 2.4, y * 2.4, 440)], 2, DARK, 4))
    p.append(hard.box((0, 0, 55), (56, 56, 52), F("8A6238", rough=0.95)))
    p.append(hard.box((0, 0, 108), (60, 60, 5), DARK))
    return Mesh.join(p).shade(0, reach=400, rays=24)


def lighthouse():
    red = F("C8402F", rough=0.6)
    r = lambda z: 330 - 130 * (z / 2100) ** 0.8
    p = []
    zs = np.linspace(0, 2100, 8)
    for k in range(7):
        p.append(hard.lathe([(r(zs[k]), zs[k]), (r(zs[k + 1]), zs[k + 1])], red if k % 2 else WHITE, 28))
    p.append(hard.lathe([(200, 2090), (300, 2150), (300, 2180), (0, 2180)], DARK, 28))
    p.append(hard.tube([(295 * np.cos(a), 295 * np.sin(a), 2270) for a in np.arange(20) / 20 * 6.2832], 5, WHITE, 4, True))
    p += [hard.tube([(295 * np.cos(a), 295 * np.sin(a), 2180), (295 * np.cos(a), 295 * np.sin(a), 2270)], 4, WHITE, 4) for a in np.arange(20) / 20 * 6.2832]
    p.append(hard.lathe([(150, 2180), (150, 2400)], GLASS, 12))
    p.append(hard.lathe([(190, 2400), (150, 2460), (60, 2560), (14, 2600), (14, 2680), (0, 2690)], red, 20))
    p.append(hard.lathe([(470, -300), (460, 0), (400, 60), (320, 64)], F("9A958A", rough=0.95), 24))
    # The keeper's house
    p += [hard.box((-650, 0, 150), (300, 210, 170), WHITE), hard.box((-650, 0, -90), (330, 240, 80), F("9A958A", rough=0.95))]
    for s in (-1, 1):
        p.append(hard.sheet([(-980, s * 250, 300), (-320, s * 250, 300), (-320, 0, 480), (-980, 0, 480)], red))
        p.append(hard.sheet([(-650 + s * 300, -210, 318), (-650 + s * 300, 210, 318), (-650 + s * 300, 0, 470)], WHITE))
    for x in (-800, -650, -500):
        p.append(hard.box((x, 211, 190), (36, 4, 48), GLASS))
    return Mesh.join(p).shade(0, reach=500, rays=40)


def fair_wheel():
    """Turns about Y at 0. 30 m across."""
    p = []
    n = 24
    a = np.arange(n * 2) / (n * 2) * 2 * np.pi
    for y in (-110, 110):
        for r, t in ((1500, 11), (1290, 7)):
            p.append(hard.tube([(r * np.cos(b), y, r * np.sin(b)) for b in a], t, WHITE, 5, True))
        for k in range(n):
            b, c = a[k * 2], a[(k * 2 + 2) % (n * 2)]
            p.append(hard.tube([(60 * np.cos(b), y, 60 * np.sin(b)), (1500 * np.cos(b), y, 1500 * np.sin(b))], 5, MAIN if k % 2 else SECOND, 4))
            p.append(hard.tube([(1290 * np.cos(b), y, 1290 * np.sin(b)), (1500 * np.cos(c), y, 1500 * np.sin(c))], 4, WHITE, 4))
    for k in range(n):
        b = a[k * 2]
        p.append(hard.tube([(1500 * np.cos(b), -110, 1500 * np.sin(b)), (1500 * np.cos(b), 110, 1500 * np.sin(b))], 6, WHITE, 4))
    p.append(hard.lathe([(0, -170), (75, -170), (75, 170), (0, 170)], DARK, 16, rot=turn((1, 0, 0), 90)))
    return Mesh.join(p)


def fair_bulbs():
    p = []
    for y in (-118, 118):
        for k in range(72):
            b = k / 72 * 2 * np.pi
            p.append(hard.box((1500 * np.cos(b), y, 1500 * np.sin(b)), (13, 13, 13), F("FFFFFF", rough=0.4, tint=1.0)))
        for k in range(24):
            b = k / 24 * 2 * np.pi
            for r in range(300, 1300, 220):
                p.append(hard.box((r * np.cos(b), y, r * np.sin(b)), (9, 9, 9), F("FFFFFF", rough=0.4, tint=1.0)))
    return Mesh.join(p)


def fair_frame():
    p = []
    for y in (-190, 190):
        for x in (-760, 760):
            p.append(hard.tube([(x, y * 1.6, 0), (0, y, 1720)], [30, 20], MAIN, 8))
        p.append(hard.tube([(-400, y * 1.3, 810), (400, y * 1.3, 810)], 14, WHITE, 6))
    p.append(hard.box((0, 0, 40), (900, 420, 40), F("8D8A84", rough=0.95)))
    return Mesh.join(p).shade(0, reach=500, rays=24)


def fair_cabin():
    """Hangs from 0."""
    p = [hard.lathe([(0, -250), (90, -244), (112, -200), (112, -150)], MAIN, 14), hard.lathe([(122, -64), (100, -40), (30, -16), (0, -12)], SECOND, 14), hard.tube([(0, 0, 4), (0, 0, -20)], 7, DARK, 6)]
    p += [hard.tube([(104 * np.cos(a), 104 * np.sin(a), -152), (104 * np.cos(a), 104 * np.sin(a), -60)], 5, WHITE, 4) for a in np.arange(6) / 6 * 6.2832]
    return Mesh.join(p).shade(0, reach=120, rays=24)


def boat():
    s = Sculpt()
    s.add(cut(ball((0, 0, 60), (420, 120, 95)), box((0, 0, 170), (600, 300, 92)), 4), WHITE)
    hull = s.mesh((-440, -140, -60), (440, 140, 100), 14, 500, 40)
    p = [hull, hard.tube([(40, 0, 60), (40, 0, 1050)], [9, 5], F("DDDDDD", rough=0.5), 6), hard.tube([(40, 0, 130), (-360, 0, 125)], 6, WOOD, 5)]
    p.append(hard.sheet([(30, 0, 150), (-350, 24, 145), (-140, 50, 560), (30, 0, 1020)], MAIN))
    p.append(hard.sheet([(395, 0, 90), (60, 34, 160), (55, 0, 900)], SECOND))
    return Mesh.join(p)


def copter():
    s = Sculpt()
    s.add(melt(ball((60, 0, 0), (170, 78, 82)), rod((-40, 0, 20), (-430, 0, 48), 34, 12), 40), MAIN)
    s.add(both_(ball((78, 0, 6), (166, 76, 78)), lambda p: 60 - p[:, 0]), GLASS)
    s.add(box((-430, 0, 95), (34, 4, 62), soft=3), SECOND)
    s.add(box((-400, 0, 48), (22, 70, 4), soft=2), SECOND)
    s.add(box((10, 0, 92), (70, 32, 20), soft=12), DARK)
    m = s.carve((-480, -90, -90), (250, 90, 170), 7, 1500)
    p = [m]
    for y in (-68, 68):
        p.append(hard.tube([(-90, y, -118), (150, y, -118), (190, y, -100)], 5, DARK, 5))
        p += [hard.tube([(x, y * 0.6, -60), (x, y, -116)], 4, DARK, 4) for x in (-40, 90)]
    p.append(hard.tube([(10, 0, 100), (10, 0, 142)], 8, DARK, 6))
    return Mesh.join(p)


def both_(f, g):
    return lambda p: smax(f(p), g(p), 1)


def rotor():
    return Mesh.join([hard.box((0, 0, 0), (420, 14, 2), DARK), hard.box((0, 0, 0), (14, 420, 2), DARK)])


def clod():
    s = Sculpt()
    s.add(chiselled(ball((0, 0, 0), 5), 5, 3, 2), F("F0F0F0", rough=1.0, tint=1.0, second="B0A090", grain=3))
    return s.mesh((-7, -7, -7), (7, 7, 7), 1.2, 40, 20)


# ---- Things with a picture on. Their texture coordinates are real ones, in place of metal and roughness ---------------

def pictured(points, across, down, look=(1, 1, 1)):
    """points(u, v) gives a place, with v from the top. Seen from both sides."""
    v, uv, f = [], [], []
    for j in range(down + 1):
        for i in range(across + 1):
            v.append(points(i / across, j / down))
            uv.append((i / across, j / down))
    for j in range(down):
        for i in range(across):
            a = j * (across + 1) + i
            f += [(a, a + 1, a + across + 2), (a, a + across + 2, a + across + 1)]
    v, uv, f = np.array(v, float), np.array(uv, float), np.array(f)
    n = np.zeros_like(v)
    for k in range(3):
        np.add.at(n, f[:, k], np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]]))
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    if n[:, 0].mean() < 0:
        n, f = -n, f[:, ::-1]
    look = np.concatenate([np.tile(V(*look), (len(v), 1)), np.zeros((len(v), 1)), uv], -1)
    return Mesh(v, n, look, f)


# X comes out of a sign and Z is up, so its left as you look at it is towards +Y.
SIGNS = {
    "Sign_Small": lambda: pictured(lambda u, v: (0, 9 - 18 * u, 8 - 16 * v), 1, 1),
    "Sign_Back": lambda: pictured(lambda u, v: (13.9 * np.sqrt(max(0.0, 1 - ((u - 0.5) * 26 / 19.5) ** 2 - ((v - 0.5) * 24 / 24) ** 2)) + 0.2, 13 - 26 * u, 12 - 24 * v), 8, 6),
    "Sign_Board": lambda: pictured(lambda u, v: (0, 150 - 300 * u, 95 - 90 * v), 1, 1),
    "Sign_Wide": lambda: pictured(lambda u, v: (0, 50 - 100 * u, 25 - 50 * v), 1, 1),
    "Sheet": lambda: pictured(lambda u, v: (0, 50 - 100 * u, 50 - 100 * v), 1, 1),
}

ALL = {
    "Pine_0": lambda: pine(1, 1150, 7, 250), "Pine_1": lambda: pine(2, 860, 6, 215), "Pine_2": lambda: pine(5, 1450, 8, 270), "Palm_0": lambda: palm(3), "Palm_1": lambda: palm(9), "Bush": bush,
    "Grass_0": lambda: grass(1, ("7FA044", "93B04E", "6C9040"), 46, 15), "Grass_1": lambda: grass(2, ("B9A65A", "CDBB70", "A3904C"), 62, 13),
    "Rock_0": lambda: rock(1, (120, 90, 80)), "Rock_1": lambda: rock(2, (95, 130, 130)), "Rock_2": lambda: rock(6, (170, 120, 95)), "RockArch": arch,
    "Bale": bale, "Tyres": tyres, "Person_0": lambda: person(0), "Person_1": lambda: person(1), "Person_2": lambda: person(2), "Stand": stand, "Tower": tower, "TowerLamps": lamps,
    "StartGantry": start_gantry, "Arch": arch_inflated, "Gate": gate, "Flag": flag, "Truck": truck, "Tent": tent, "Bus": bus, "Balloon": balloon, "Lighthouse": lighthouse,
    "FairWheel": fair_wheel, "FairBulbs": fair_bulbs, "FairFrame": fair_frame, "FairCabin": fair_cabin, "Boat": boat, "Copter": copter, "Rotor": rotor, "Clod": clod, **SIGNS,
}
