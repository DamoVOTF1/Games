"""Everything beside the track. X is along it where that matters, and things that face the track face -Y in the game."""
import math
import random

from kit import MAIN, SECOND, Model, paint

CONCRETE = (0.66, 0.65, 0.62)
STEEL = (0.70, 0.72, 0.74)
DARK = (0.10, 0.11, 0.13)
WOOD = (0.52, 0.38, 0.25)
GLASS = (0.10, 0.17, 0.22)
CLOTHES = [(0.86, 0.20, 0.20), (0.95, 0.93, 0.88), (0.18, 0.36, 0.72), (0.96, 0.74, 0.18), (0.15, 0.16, 0.20), (0.25, 0.60, 0.45), (0.90, 0.48, 0.20), (0.55, 0.62, 0.70), (0.80, 0.45, 0.60)]
SKIN = [(0.93, 0.76, 0.64), (0.78, 0.57, 0.42), (0.50, 0.33, 0.23), (0.36, 0.23, 0.16)]


def person(m, dice, x, y, z, seated=True):
    top = dice.choice(CLOTHES)
    m.box((x, y, z + 0.30), (0.30, 0.42, 0.55), top, taper=(0.75, 0.85), rough=0.9)
    if seated:
        m.box((x, y + 0.26, z + 0.10), (0.30, 0.36, 0.16), dice.choice(CLOTHES[2:5]), rough=0.9)
    m.ball((x, y, z + 0.70), (0.12, 0.12, 0.14), dice.choice(SKIN), detail=1, rough=0.8)
    m.ball((x, y - 0.02, z + 0.76), (0.13, 0.13, 0.10), dice.choice([(0.12, 0.08, 0.05), (0.35, 0.22, 0.12), top, (0.92, 0.92, 0.90)]), detail=1, rough=0.8)


# In Blender's directions left is +Y, so "away from the track" is -Y in here and +Y in the game.

def walls():
    m = Model("Wall_Armco")
    m.box((0, -0.07, 0.60), (2.02, 0.05, 0.28), (0.80, 0.82, 0.84), bevel=0.02, metal=0.6, rough=0.4)
    m.box((0, -0.07, 0.28), (2.02, 0.05, 0.28), (0.80, 0.82, 0.84), bevel=0.02, metal=0.6, rough=0.4)
    m.box((0, -0.10, 0.77), (2.02, 0.16, 0.05), MAIN, rough=0.5)
    m.box((0.0, -0.17, 0.38), (0.12, 0.12, 0.76), DARK)
    m.save()
    m = Model("Wall_Tyres")
    for i in range(4):
        for row in range(2):
            c = MAIN if row == 0 else (0.07, 0.07, 0.08)
            for up in range(3):
                x, y, z = -0.75 + i * 0.5, -0.27 - row * 0.50, 0.12 + up * 0.235
                m.spun([(0.13, -0.10), (0.24, -0.11), (0.262, 0.0), (0.24, 0.11), (0.13, 0.10), (0.13, -0.10)], c, sides=12, axis="Z", at=(x, y, z), rough=0.8)
    m.save()
    m = Model("Wall_Concrete")
    m.box((0, -0.17, 0.45), (2.01, 0.34, 0.90), CONCRETE, taper=(1.0, 0.62), rough=0.85)
    m.box((0, -0.17, 0.92), (2.01, 0.23, 0.05), MAIN, rough=0.6)
    m.save()


def plants():
    greens = [(0.27, 0.44, 0.16), (0.34, 0.50, 0.18), (0.22, 0.38, 0.17)]
    for k in range(3):
        dice = random.Random(40 + k)
        m = Model("Tree_%d" % k)
        m.tube((0, 0, 0), (0.05, 0.03, 2.4), 0.20, (0.33, 0.25, 0.17), end=0.12, rough=0.95)
        m.ball((0, 0, 3.3), (1.55, 1.50, 1.35), paint(greens[k], 0.80), detail=2, rough_up=0.10, seed=k, rough=0.95, sharp=180)
        for i in range(9):
            a = 2 * math.pi * i / 9 + dice.uniform(-0.3, 0.3)
            r = dice.uniform(0.95, 1.45)
            s = dice.uniform(0.62, 0.95)
            m.ball((r * math.cos(a), r * math.sin(a), dice.uniform(2.7, 3.9)), (s, s, s * 0.85), paint(greens[k], dice.uniform(0.80, 1.12)), detail=2, rough_up=0.13, seed=i * 7 + k, rough=0.95, sharp=180)
        for i in range(4):
            a = dice.uniform(0, 6.28)
            s = dice.uniform(0.55, 0.80)
            m.ball((0.55 * math.cos(a), 0.55 * math.sin(a), dice.uniform(4.2, 4.8)), (s, s, s * 0.8), paint(greens[k], dice.uniform(1.12, 1.30)), detail=2, rough_up=0.13, seed=i * 11 + k, rough=0.95, sharp=180)
        m.save()
    m = Model("Pine")
    m.tube((0, 0, 0), (0, 0, 1.4), 0.17, (0.30, 0.22, 0.16), rough=0.95)
    dice = random.Random(3)
    for i in range(5):
        z, r = 0.9 + i * 1.05, 1.55 - i * 0.28
        points = 14
        ring = [(r * (1.0 if j % 2 else 0.74) * dice.uniform(0.92, 1.06) * math.cos(2 * math.pi * j / points + i), r * (1.0 if j % 2 else 0.74) * math.sin(2 * math.pi * j / points + i), z + dice.uniform(-0.05, 0.05)) for j in range(points)]
        tip = [(p[0] * 0.05, p[1] * 0.05, z + 1.65) for p in ring]
        m.loft([ring, tip], paint((0.17, 0.33, 0.20), 0.85 + i * 0.10), rough=0.95)
    m.save()
    m = Model("Bush")
    for i in range(5):
        a = 2 * math.pi * i / 5
        m.ball((0.42 * math.cos(a), 0.42 * math.sin(a), 0.32), (0.46, 0.46, 0.40), paint((0.32, 0.47, 0.19), 0.85 + 0.09 * i), detail=1, rough_up=0.12, seed=i, rough=0.95, sharp=180)
    m.ball((0, 0, 0.50), (0.42, 0.42, 0.34), (0.40, 0.55, 0.22), detail=1, rough_up=0.12, seed=9, rough=0.95, sharp=180)
    m.save()
    m = Model("Palm")
    dice = random.Random(8)
    spots = [(0, 0, 0), (0.10, 0.03, 1.3), (0.28, 0.06, 2.7), (0.55, 0.08, 4.1)]
    for a, b in zip(spots, spots[1:]):
        m.tube(a, b, 0.16, (0.50, 0.40, 0.29), end=0.13, rough=0.95)
    for i in range(11):
        a = 2 * math.pi * i / 11 + dice.uniform(-0.12, 0.12)
        long = dice.uniform(1.75, 2.25)
        rows = []
        for k in range(6):
            t = k / 5
            r, z = long * t, 4.15 + 0.55 * math.sin(t * 2.2) - 1.35 * t * t
            w = 0.30 * math.sin(math.pi * min(1.0, 0.12 + t * 0.95)) + 0.02
            cx, cy = 0.55 + r * math.cos(a), 0.08 + r * math.sin(a)
            px, py = -math.sin(a) * w, math.cos(a) * w
            rows.append([(cx - px, cy - py, z - w * 0.45), (cx, cy, z), (cx + px, cy + py, z - w * 0.45)])
        m.loft(rows, paint((0.36, 0.52, 0.20), dice.uniform(0.8, 1.15)), closed=False, caps=False, rough=0.8)
        m.loft([[(p[0], p[1], p[2] - 0.012) for p in reversed(r)] for r in rows], paint((0.30, 0.42, 0.18), 0.8), closed=False, caps=False, rough=0.8)
    m.save()
    m = Model("Rock")
    m.ball((0, 0, 0.18), (0.75, 0.55, 0.42), (0.56, 0.54, 0.50), detail=2, rough_up=0.12, seed=5, rough=0.95, sharp=20)
    m.save()


def stand():
    m = Model("Stand")
    dice = random.Random(21)
    # Rows go up away from the track, which is on the +Y side in here
    for row in range(5):
        y, z = 1.55 - row * 0.80, 0.55 + row * 0.48
        m.box((0, y, z / 2), (10.0, 0.80, z), paint(CONCRETE, 0.92), rough=0.9)
        m.box((0, y - 0.18, z + 0.05), (9.8, 0.34, 0.10), MAIN, rough=0.5)
        for i in range(21):
            if dice.random() < 0.80:
                person(m, dice, -4.75 + i * 0.475 + dice.uniform(-0.05, 0.05), y - 0.18, z + 0.10)
    m.box((0, 2.02, 0.65), (10.0, 0.06, 0.55), SECOND, rough=0.5)
    m.box((0, -2.13, 1.75), (10.0, 0.10, 3.50), SECOND, rough=0.6)
    for x in (-4.95, 4.95):
        m.tube((x, 2.0, 0.9), (x, -2.1, 3.4), 0.035, STEEL, metal=0.7)
    m.save()


def buildings():
    m = Model("Pits")
    dice = random.Random(4)
    m.box((0, 0, 1.85), (34, 6.4, 3.7), (0.88, 0.88, 0.86), rough=0.7)
    m.box((0, 0.5, 3.80), (34.6, 7.6, 0.22), (0.80, 0.81, 0.82), rough=0.6)
    m.box((0, 4.18, 3.78), (34.6, 0.22, 0.42), MAIN, rough=0.4)
    for i in range(10):
        x = -15.3 + i * 3.4
        m.box((x, 3.18, 1.35), (2.8, 0.12, 2.5), DARK, rough=0.5)
    # On the roof: a terrace with guests, sun panels, and boxes that hum
    m.box((-7, 1.6, 3.95), (17, 4.2, 0.10), (0.62, 0.47, 0.33), rough=0.8)
    for i in range(34):
        person(m, dice, dice.uniform(-15, 1), dice.uniform(0.0, 3.4), 4.0, seated=False)
    for i in range(4):
        for j in range(2):
            m.box((5.0 + i * 2.6, -1.2 + j * 2.3, 4.15), (2.3, 1.9, 0.07), (0.07, 0.11, 0.24), lean=0.18, rough=0.15, metal=0.3)
    for x in (-13, -9.5, -4):
        m.box((x, -1.9, 4.3), (1.5, 1.2, 0.8), (0.74, 0.75, 0.76), bevel=0.05, rough=0.6)
        m.tube((x, -1.9, 4.70), (x, -1.9, 4.74), 0.42, DARK, sides=16)
    m.save()

    m = Model("Gantry")
    for y in (-1, 1):
        for x in (-0.28, 0.28):
            m.tube((x, y * 6.6, 0), (x, y * 6.6, 5.6), 0.07, DARK, sides=6)
        m.box((0, y * 6.6, 0.25), (1.1, 1.1, 0.5), MAIN, bevel=0.05)
    for x in (-0.28, 0.28):
        m.tube((x, -6.7, 5.6), (x, 6.7, 5.6), 0.06, DARK, sides=6)
        m.tube((x, -6.7, 5.1), (x, 6.7, 5.1), 0.06, DARK, sides=6)
    for i in range(20):
        y = -6.6 + i * 0.66
        m.tube((-0.28 if i % 2 else 0.28, y, 5.6), (0.28 if i % 2 else -0.28, y + 0.66, 5.6), 0.03, DARK, sides=5)
    m.box((-0.42, 0, 5.35), (0.08, 8.0, 0.95), MAIN)
    m.save()

    m = Model("Tower")
    m.box((0, 0, 3.6), (3.4, 3.4, 7.2), (0.86, 0.86, 0.85), rough=0.7)
    m.box((0, 0, 8.3), (4.4, 4.4, 2.0), GLASS, rough=0.08, metal=0.2, taper=(1.08, 1.08))
    m.box((0, 0, 9.45), (5.2, 5.2, 0.32), MAIN, bevel=0.06)
    m.box((0.6, 0.4, 9.9), (1.4, 1.4, 0.7), STEEL, bevel=0.04)
    m.tube((-1.4, -1.4, 9.5), (-1.4, -1.4, 12.5), 0.05, STEEL)
    m.save()

    m = Model("Warehouse")
    m.box((0, 0, 2.6), (15.6, 8.6, 5.2), paint(MAIN, 0.92), rough=0.8)
    for i in range(4):
        x = -5.85 + i * 3.9
        saw = lambda y: [(x - 1.95, y, 5.2), (x + 1.95, y, 5.2), (x + 1.95, y, 5.35), (x - 1.75, y, 7.0), (x - 1.95, y, 7.0)]
        m.loft([saw(-4.4), saw(4.4)], paint((0.60, 0.61, 0.62), 0.95 + 0.05 * (i % 2)), rough=0.55, metal=0.4, sharp=20)
        for y in (-2.6, 0, 2.6):
            m.box((x + 0.05, y, 6.23), (1.9, 1.7, 0.06), (0.35, 0.48, 0.55), tip=0.418, rough=0.12)
    for x in (-4, 4):
        m.box((x, 4.32, 1.9), (3.6, 0.1, 3.6), DARK, rough=0.6)
    m.save()


def vehicles():
    m = Model("Truck")
    m.box((-1.6, 0, 2.15), (9.4, 2.5, 2.9), MAIN, bevel=0.06, rough=0.3)
    m.box((-1.6, 0, 3.62), (9.0, 0.7, 0.05), SECOND, rough=0.3)
    m.box((4.75, 0, 1.75), (2.3, 2.4, 2.7), SECOND, bevel=0.14, rough=0.25, taper=(0.86, 0.95))
    m.box((5.55, 0, 2.30), (0.62, 2.05, 0.95), GLASS, tip=0.18, rough=0.08)
    m.box((-0.5, 0, 0.62), (11.4, 1.7, 0.3), DARK)
    for x in (-5.2, -4.1, -3.0, 2.8, 4.9):
        for y in (-1.05, 1.05):
            m.tube((x, y - 0.17, 0.5), (x, y + 0.17, 0.5), 0.5, (0.05, 0.05, 0.05), sides=16, rough=0.9)
    m.save()
    m = Model("Parked")
    m.box((0, 0, 0.55), (4.2, 1.78, 0.62), MAIN, bevel=0.16, rough=0.2)
    m.box((-0.25, 0, 1.03), (2.35, 1.56, 0.58), GLASS, bevel=0.10, taper=(0.70, 0.86), rough=0.08)
    m.box((-0.28, 0, 1.325), (1.45, 1.25, 0.05), MAIN, bevel=0.02, rough=0.2)
    for x in (-1.32, 1.30):
        for y in (-0.82, 0.82):
            m.tube((x, y - 0.1, 0.32), (x, y + 0.1, 0.32), 0.32, (0.05, 0.05, 0.05), sides=14, rough=0.9)
    m.save()


def tents():
    m = Model("Marquee")
    for x in (-2.4, 2.4):
        for y in (-2.4, 2.4):
            m.tube((x, y, 0), (x, y, 2.3), 0.05, STEEL)
    rows = [[(s * 2.55 * k, t * 2.55 * k, 2.3 + z) for s, t in ((1, 1), (-1, 1), (-1, -1), (1, -1))] for k, z in ((1.0, -0.35), (1.0, 0.0), (0.55, 0.42), (0.22, 1.05), (0.02, 1.75))]
    m.loft(rows[:2], SECOND, caps=False, rough=0.8)
    m.loft(rows[1:], MAIN, caps=False, rough=0.8, sharp=30)
    m.save()
    m = Model("Tent")
    m.loft([[(x, -1.0, 0), (x, 0, 1.25), (x, 1.0, 0)] for x in (-1.3, 1.3)], MAIN, rough=0.85, sharp=20)
    m.box((0, 0, 1.24), (2.7, 0.10, 0.06), SECOND, rough=0.8)
    m.save()
    m = Model("Umbrella")
    m.tube((0, 0, 0), (0, 0, 2.3), 0.035, STEEL)
    for k in range(8):
        a, b = 2 * math.pi * k / 8, 2 * math.pi * (k + 1) / 8
        m.loft([[(0, 0, 2.55), (1.35 * math.cos(a), 1.35 * math.sin(a), 2.05), (1.35 * math.cos(b), 1.35 * math.sin(b), 2.05)], [(0, 0, 2.52), (1.35 * math.cos(a), 1.35 * math.sin(a), 2.02), (1.35 * math.cos(b), 1.35 * math.sin(b), 2.02)]],
               MAIN if k % 2 else SECOND, rough=0.8, sharp=10)
    m.tube((0, 0, 0.0), (0, 0, 0.72), 0.05, DARK)
    m.tube((0, 0, 0.72), (0, 0, 0.76), 0.55, (0.90, 0.88, 0.84), sides=16)
    m.save()


def harbour():
    m = Model("Container")
    m.box((0, 0, 1.3), (6.05, 2.40, 2.56), MAIN, rough=0.55, metal=0.1)
    for i in range(19):
        m.box((-2.7 + i * 0.30, 0, 2.60), (0.13, 2.16, 0.05), paint(MAIN, 0.86), rough=0.55)
        for y in (-1.21, 1.21):
            m.box((-2.7 + i * 0.30, y, 1.3), (0.13, 0.05, 2.3), paint(MAIN, 0.86), rough=0.55)
    m.save()
    m = Model("Crane")
    for x in (-3.4, 3.4):
        for y in (-3.6, 3.6):
            m.tube((x, y, 0), (x * 0.8, y * 0.85, 13.0), 0.34, MAIN, sides=8, rough=0.4)
        m.tube((x * 0.92, -3.4, 4.2), (x * 0.92, 3.4, 4.2), 0.26, MAIN, sides=8)
        m.tube((x * 0.92, -3.4, 4.2), (x * 0.82, 3.1, 12.5), 0.14, MAIN, sides=6)
    for y in (-3.1, 3.1):
        m.tube((-2.8, y, 13), (2.8, y, 13), 0.26, MAIN, sides=8)
    # The arm goes out over the water, which is +X
    for y in (-0.75, 0.75):
        m.box((3.0, y, 13.6), (21, 0.34, 0.6), MAIN, rough=0.4)
    for i in range(15):
        m.box((-7.0 + i * 1.42, 0, 13.6), (0.14, 1.5, 0.14), paint(MAIN, 0.8))
    m.box((-6.0, 0, 14.4), (3.2, 2.6, 1.8), SECOND, bevel=0.08)
    m.box((6.8, 0, 12.7), (1.5, 1.3, 1.1), GLASS, bevel=0.08, rough=0.1)
    m.tube((0, 0, 13.8), (0, 0, 18.5), 0.20, MAIN)
    m.tube((0, 0, 18.4), (12.4, 0, 13.9), 0.06, DARK, sides=5)
    m.tube((0, 0, 18.4), (-7.0, 0, 14.0), 0.06, DARK, sides=5)
    m.save()

    def hull(m, long, wide, high, colour, deck, sharp_at=0.25):
        rows = []
        for k in range(13):
            t = k / 12
            x = -long / 2 + long * t
            w = wide / 2 * (1 - max(0, (t - sharp_at) / (1 - sharp_at)) ** 2.4) * (0.90 + 0.10 * min(1, t * 6))
            lift = high * (1 + 0.25 * t * t)
            rows.append([(x, w, lift), (x, w * 0.92, lift * 0.4), (x, w * 0.5, -0.35), (x, -w * 0.5, -0.35), (x, -w * 0.92, lift * 0.4), (x, -w, lift)])
        m.loft(rows, colour, rough=0.2, sharp=45)
        inner = [(r[0][0] * 0.96, max(0.01, r[0][1] - 0.14), r[0][2] + 0.01) for r in rows]
        m.loft([[(p[0], p[1], p[2]), (p[0], -p[1], p[2])] for p in inner], deck, closed=False, caps=False, rough=0.7)

    m = Model("Yacht")
    hull(m, 11.5, 3.5, 1.15, (0.95, 0.95, 0.93), WOOD)
    m.box((-0.4, 0, 1.75), (5.0, 2.3, 0.95), (0.96, 0.96, 0.95), bevel=0.18, taper=(0.80, 0.86), rough=0.2)
    m.box((1.25, 0, 1.92), (1.5, 2.05, 0.5), GLASS, bevel=0.05, taper=(0.70, 0.86), rough=0.06)
    m.box((-1.0, 0, 2.42), (2.7, 1.8, 0.42), (0.96, 0.96, 0.95), bevel=0.12, rough=0.2)
    m.box((-1.1, 0, 2.72), (2.0, 1.3, 0.10), MAIN, bevel=0.03, rough=0.7)
    m.box((-4.3, 0, 1.40), (1.6, 2.2, 0.32), MAIN, bevel=0.08, rough=0.8)
    m.save()
    m = Model("Dinghy")
    hull(m, 5.4, 1.9, 0.62, MAIN, (0.90, 0.88, 0.83))
    m.box((-0.2, 0, 0.80), (0.9, 1.0, 0.36), SECOND, bevel=0.06)
    m.box((0.28, 0, 1.02), (0.10, 1.2, 0.40), GLASS, tip=0.4, rough=0.08)
    m.box((-2.55, 0, 0.75), (0.42, 0.42, 0.70), DARK, bevel=0.07)
    m.save()
    m = Model("Pontoon")
    for i in range(20):
        m.box((-4.75 + i * 0.5, 0, 0.0), (0.46, 1.7, 0.10), paint(WOOD, 0.88 + 0.07 * ((i * 7) % 4)), rough=0.9)
    m.box((0, 0, -0.14), (10, 1.4, 0.20), (0.24, 0.20, 0.17))
    for x in (-4.6, 0, 4.6):
        for y in (-0.92, 0.92):
            m.tube((x, y, -1.5), (x, y, 0.75), 0.11, (0.36, 0.28, 0.21), rough=0.95)
    m.save()


def bits():
    """What gets thrown up off the track, and knocked off things."""
    m = Model("LooseTyre")
    m.spun([(0.13, -0.10), (0.24, -0.11), (0.262, 0.0), (0.24, 0.11), (0.13, 0.10), (0.13, -0.10)], MAIN, sides=14, axis="Z", rough=0.8)
    m.save()
    m = Model("Shard")
    m.plate([(0.30, 0.02, 0), (0.10, 0.16, 0), (-0.24, 0.10, 0), (-0.28, -0.09, 0), (0.05, -0.15, 0)], 0.03, MAIN, rough=0.3)
    m.save()
    m = Model("Clod")
    m.ball((0, 0, 0), (0.09, 0.07, 0.06), MAIN, detail=1, rough_up=0.2, seed=3, rough=0.95)
    m.save()


def make():
    for each in (walls, plants, stand, buildings, vehicles, tents, harbour, bits):
        each()
