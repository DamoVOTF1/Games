"""What stands beside Copper Canyon and Frost Hollow. Metres; X is along, Y is to the left and Z is up."""
import math
import random

from kit import MAIN, SECOND, Model, egg

STEEL = (0.52, 0.54, 0.57)
DARK = (0.10, 0.10, 0.11)
RUST = (0.56, 0.27, 0.15)
SNOW = (0.93, 0.95, 0.98)
WOOD = (0.42, 0.27, 0.17)
GLASS = (0.98, 0.80, 0.42)


# ---- The canyon

def cactus():
    m = Model("Cactus")
    green, rib = (0.27, 0.44, 0.22), dict(rough=0.9, sides=10)
    m.tube((0, 0, 0), (0, 0, 2.7), 0.24, green, end=0.21, **rib)
    m.ball((0, 0, 2.7), (0.21, 0.21, 0.20), green, detail=2, rough=0.9)
    for s, low, tall in ((1, 1.05, 0.95), (-1, 1.45, 0.70)):
        m.tube((0, 0.15 * s, low), (0, 0.62 * s, low + 0.12), 0.14, green, **rib)
        m.ball((0, 0.62 * s, low + 0.12), (0.15, 0.15, 0.15), green, detail=2, rough=0.9)
        m.tube((0, 0.62 * s, low + 0.12), (0, 0.64 * s, low + 0.12 + tall), 0.145, green, end=0.13, **rib)
        m.ball((0, 0.64 * s, low + 0.12 + tall), (0.13, 0.13, 0.13), green, detail=2, rough=0.9)
    m.ball((0.02, 0.0, 2.90), (0.08, 0.08, 0.05), (0.90, 0.35, 0.45), detail=1)
    m.save()


def scrub():
    m = Model("Scrub")
    dice = random.Random(5)
    for k in range(16):
        a, out, up = dice.uniform(0, 2 * math.pi), dice.uniform(0.35, 0.65), dice.uniform(0.35, 0.75)
        m.tube((0, 0, 0.02), (out * math.cos(a), out * math.sin(a), up), 0.035, (0.60 + dice.uniform(-0.05, 0.05), 0.55, 0.30), end=0.004, sides=4, rough=0.95)
    for k in range(5):
        a = dice.uniform(0, 2 * math.pi)
        m.ball((0.25 * math.cos(a), 0.25 * math.sin(a), 0.32), (0.24, 0.24, 0.20), (0.50, 0.50, 0.27), detail=1, rough_up=0.15, seed=k, rough=0.95)
    m.save()


def slab(name, seed, layers, colours, wide, cap=None):
    """A stack of worn rock: each layer a bit smaller and off to one side."""
    m = Model(name)
    dice = random.Random(seed)
    z, x, y = -1.0, 0.0, 0.0
    for k in range(layers):
        tall = dice.uniform(0.75, 1.35) + (1.0 if k == 0 else 0)
        r = wide * (1 - 0.75 * (k / layers) ** 1.5)
        n = 11
        low, high = [], []
        for i in range(n):
            a = 2 * math.pi * i / n
            q = r * dice.uniform(0.84, 1.10)
            low.append((x + q * 1.05 * math.cos(a), y + q * 0.85 * math.sin(a), z))
            high.append((x + q * 0.97 * math.cos(a), y + q * 0.78 * math.sin(a), z + tall))
        m.loft([low, high], colours[k % len(colours)], rough=0.95, sharp=20)
        z += tall * 0.97
        x += dice.uniform(-0.12, 0.12) * wide
        y += dice.uniform(-0.10, 0.10) * wide
    if cap:
        m.ball((x, y, z - 0.05), (r * 1.02, r * 0.86, 0.34), cap, detail=3, rough_up=0.03, seed=seed, rough=0.7)
    m.save()


def digger():
    m = Model("Digger")
    for s in (1, -1):
        m.box((0, 1.15 * s, 0.50), (3.9, 0.62, 0.95), DARK, bevel=0.22, rough=0.8)
        for k in range(5):
            m.tube((-1.4 + k * 0.7, 1.12 * s, 0.42), (-1.4 + k * 0.7, 1.50 * s, 0.42), 0.27, STEEL, sides=12, metal=0.5)
    m.box((0, 0, 0.95), (2.3, 1.8, 0.35), DARK)
    m.box((-0.45, 0, 1.75), (3.5, 2.5, 1.20), MAIN, bevel=0.10, rough=0.45)
    m.box((-1.75, 0, 1.65), (0.75, 2.6, 1.05), SECOND, bevel=0.10, rough=0.5)
    m.box((0.75, 0.70, 2.65), (1.35, 1.0, 1.55), MAIN, bevel=0.07, rough=0.45, taper=(0.86, 0.92))
    m.box((0.78, 0.70, 2.78), (1.40, 1.04, 0.85), (0.06, 0.09, 0.12), rough=0.1, taper=(0.90, 0.95))
    boom = [(0.9, -0.35, 2.1), (3.3, -0.35, 4.9), (5.6, -0.35, 4.3), (6.1, -0.35, 1.6)]
    for (a, b), w in zip(zip(boom, boom[1:]), (0.46, 0.40, 0.34)):
        m.tube(a, b, w * 0.62, MAIN, end=w * 0.5, sides=6, rough=0.45)
    m.tube((1.6, -0.35, 2.3), (2.6, -0.35, 4.0), 0.10, STEEL, metal=0.9, rough=0.25)
    m.tube((3.6, -0.35, 5.2), (5.4, -0.35, 4.7), 0.09, STEEL, metal=0.9, rough=0.25)
    m.box((6.0, -0.35, 1.05), (0.95, 1.25, 0.95), STEEL, bevel=0.10, tip=0.35, metal=0.5, rough=0.6)
    for k in range(4):
        m.box((6.42, -0.80 + k * 0.30, 0.55), (0.30, 0.10, 0.10), DARK, tip=0.6)
    m.save()


def dumper():
    m = Model("Dumper")
    for x in (2.0, -1.7):
        for s in (1, -1):
            m.spun([(0.45, -0.42), (0.95, -0.42), (1.05, -0.28), (1.05, 0.28), (0.95, 0.42), (0.45, 0.42), (0.45, -0.42)], (0.07, 0.07, 0.075), sides=20, at=(x, 1.45 * s, 1.05), rough=0.9)
            m.tube((x, 1.05 * s, 1.05), (x, 1.80 * s, 1.05), 0.46, MAIN, sides=14)
    m.box((0.2, 0, 1.45), (6.4, 1.7, 0.55), DARK)
    m.box((2.55, 0, 2.15), (1.9, 3.1, 1.15), MAIN, bevel=0.10, rough=0.45)
    m.box((2.05, 0.70, 3.15), (1.25, 1.45, 1.10), MAIN, bevel=0.08, rough=0.45)
    m.box((2.10, 0.70, 3.25), (1.30, 1.49, 0.60), (0.06, 0.09, 0.12), rough=0.1)
    tub = lambda x, z, w: [(x, -w, z), (x, w, z)]
    m.loft([[(1.35, -1.75, 3.9), (1.35, 1.75, 3.9), (1.1, 1.3, 2.0), (1.1, -1.3, 2.0)], [(-3.5, -1.85, 3.5), (-3.5, 1.85, 3.5), (-2.9, 1.35, 1.9), (-2.9, -1.35, 1.9)]], SECOND, rough=0.55, sharp=20)
    m.box((2.2, 0, 3.98), (2.0, 3.4, 0.12), SECOND)
    m.ball((-0.9, 0, 3.55), (2.1, 1.45, 0.85), (0.62, 0.32, 0.19), detail=3, rough_up=0.07, seed=3, rough=0.95)
    m.save()


def headframe():
    """Over the old shaft: a tower with a wheel on top."""
    m = Model("Headframe")
    for x in (-1.7, 1.7):
        for y in (-1.7, 1.7):
            m.tube((x, y, 0), (x * 0.45, y * 0.45, 9.2), 0.15, RUST, sides=6, metal=0.4, rough=0.7)
    for k in range(5):
        z0, z1 = k * 1.84, (k + 1) * 1.84
        f0, f1 = 1.7 * (1 - 0.55 * z0 / 9.2), 1.7 * (1 - 0.55 * z1 / 9.2)
        for (ax, ay), (bx, by) in (((-1, -1), (1, -1)), ((1, -1), (1, 1)), ((1, 1), (-1, 1)), ((-1, 1), (-1, -1))):
            m.tube((ax * f0, ay * f0, z0), (bx * f1, by * f1, z1), 0.06, RUST, sides=5, metal=0.4, rough=0.7)
            m.tube((ax * f1, ay * f1, z1), (bx * f1, by * f1, z1), 0.07, RUST, sides=5, metal=0.4, rough=0.7)
    m.box((0, 0, 9.3), (2.2, 2.2, 0.16), WOOD)
    points = [(1.15 * math.cos(a), 0, 10.6 + 1.15 * math.sin(a)) for a in [2 * math.pi * k / 18 for k in range(19)]]
    for a, b in zip(points, points[1:]):
        m.tube(a, b, 0.09, STEEL, sides=6, metal=0.7, rough=0.5)
    for k in range(6):
        a = math.pi * k / 6
        m.tube((1.1 * math.cos(a), 0, 10.6 + 1.1 * math.sin(a)), (-1.1 * math.cos(a), 0, 10.6 - 1.1 * math.sin(a)), 0.04, STEEL, sides=5, metal=0.7)
    m.tube((1.0, 0, 9.9), (6.4, 0, 0.4), 0.12, RUST, sides=6, metal=0.4)
    m.box((5.9, 0, 1.3), (3.0, 3.4, 2.6), MAIN, rough=0.8)
    m.loft([[(4.2, y, 2.5), (5.9, y, 3.6), (7.6, y, 2.5)] for y in (-1.95, 1.95)], SECOND, rough=0.7)
    m.save()


def shed():
    m = Model("Shed")
    m.box((0, 0, 1.7), (8.4, 5.0, 3.4), MAIN, rough=0.85)
    m.loft([[(-4.5, -2.8, 3.3), (-4.5, 0, 4.9), (-4.5, 2.8, 3.3)], [(4.5, -2.8, 3.3), (4.5, 0, 4.9), (4.5, 2.8, 3.3)]], SECOND, rough=0.6, sharp=20)
    for k in range(9):
        for s in (1, -1):
            m.tube((-4.4 + k * 1.1, 2.82 * s, 3.34), (-4.4 + k * 1.1, 0, 4.95), 0.035, SECOND, sides=4)
    m.box((-1.5, -2.52, 1.4), (2.6, 0.06, 2.8), (0.20, 0.17, 0.15))
    m.box((2.4, -2.52, 1.9), (1.3, 0.06, 0.9), (0.10, 0.13, 0.16), rough=0.2)
    m.save()


# ---- The snow

def snowpine():
    for i, (tall, tiers) in enumerate(((7.2, 5), (5.4, 4))):
        m = Model("SnowPine_%d" % i)
        dice = random.Random(i)
        m.tube((0, 0, 0), (0, 0, tall * 0.35), 0.17, (0.30, 0.21, 0.15), rough=0.95)
        for k in range(tiers):
            t = k / tiers
            z, r, h = tall * (0.16 + 0.70 * t), 1.62 * (1 - 0.80 * t) * (tall / 7.2) ** 0.5, tall * 0.30
            n = 12
            skirt = [(r * (1.0 if j % 2 else 0.80) * math.cos(2 * math.pi * j / n + k), r * (1.0 if j % 2 else 0.80) * math.sin(2 * math.pi * j / n + k), z - 0.16 * (j % 2)) for j in range(n)]
            m.loft([skirt, [(0.02 * math.cos(2 * math.pi * j / n), 0.02 * math.sin(2 * math.pi * j / n), z + h) for j in range(n)]], (0.10, 0.25, 0.19), rough=0.95, sharp=25)
            # Snow lies on the upper part of each
            lift = 0.05
            cap = [(p[0] * 0.80, p[1] * 0.80, z + (h - 0) * 0.20 + lift - 0.10 * (j % 2)) for j, p in enumerate(skirt)]
            m.loft([cap, [(0.03 * math.cos(2 * math.pi * j / n), 0.03 * math.sin(2 * math.pi * j / n), z + h + lift) for j in range(n)]], SNOW, rough=0.7, sharp=25)
        m.save()


def chalet():
    m = Model("Chalet")
    m.box((0, 0, 0.55), (8.0, 6.4, 1.9), (0.62, 0.60, 0.57), rough=0.9)
    m.box((0, 0, 2.7), (8.0, 6.4, 2.5), WOOD, rough=0.85)
    m.box((0, 0, 4.4), (7.6, 4.0, 1.2), WOOD, rough=0.85, taper=(1.0, 0.45))
    for s in (1, -1):
        roof = lambda y, z, x: [(-x, y * s, z), (x, y * s, z)]
        m.loft([[(-4.9, 4.2 * s, 3.05), (4.9, 4.2 * s, 3.05), (4.9, 4.2 * s, 3.25), (-4.9, 4.2 * s, 3.25)], [(-4.9, 0, 5.75), (4.9, 0, 5.75), (4.9, 0, 5.95), (-4.9, 0, 5.95)]], (0.32, 0.20, 0.13), rough=0.85, sharp=20)
        m.loft([[(-4.95, 4.25 * s, 3.25), (4.95, 4.25 * s, 3.25), (4.85, 4.10 * s, 3.62), (-4.85, 4.10 * s, 3.62)], [(-4.95, 0, 5.95), (4.95, 0, 5.95), (4.85, 0, 6.35), (-4.85, 0, 6.35)]], SNOW, rough=0.7, sharp=30)
        for k in range(4):
            m.box((-2.9 + k * 1.95, 3.23 * s, 2.75), (0.95, 0.06, 1.05), GLASS, rough=0.2)
            for t in (1, -1):
                m.box((-2.9 + k * 1.95 + 0.66 * t, 3.25 * s, 2.75), (0.30, 0.06, 1.15), MAIN)
        m.box((0, 3.75 * s, 1.75), (8.2, 1.0, 0.14), WOOD)
        m.box((0, 4.22 * s, 2.15), (8.2, 0.08, 0.12), SECOND)
        for k in range(12):
            m.box((-4.0 + k * 0.727, 4.22 * s, 1.95), (0.08, 0.06, 0.40), SECOND)
    m.box((2.3, 0.9, 6.3), (0.75, 0.75, 1.5), (0.55, 0.50, 0.46), rough=0.9)
    m.box((2.3, 0.9, 7.12), (0.90, 0.90, 0.18), SNOW, bevel=0.06)
    m.save()


def snowman():
    m = Model("Snowman")
    m.ball((0, 0, 0.55), (0.62, 0.62, 0.58), SNOW, detail=3, rough=0.7)
    m.ball((0, 0, 1.38), (0.45, 0.45, 0.42), SNOW, detail=3, rough=0.7)
    m.ball((0, 0, 1.98), (0.31, 0.31, 0.30), SNOW, detail=3, rough=0.7)
    m.tube((0.27, 0, 1.98), (0.62, 0, 1.94), 0.05, (0.92, 0.45, 0.12), end=0.005)
    for y in (0.10, -0.10):
        m.ball((0.28, y, 2.08), (0.035, 0.035, 0.035), DARK, detail=1)
    m.spun([(0.30, 1.66), (0.38, 1.70), (0.38, 1.78), (0.30, 1.82), (0.30, 1.66)], MAIN, sides=18, axis="Z", rough=0.9)
    m.box((0.32, 0.16, 1.45), (0.07, 0.16, 0.45), MAIN)
    m.tube((0, 0, 2.20), (0, 0, 2.26), 0.36, DARK, sides=16)
    m.tube((0, 0, 2.24), (0, 0, 2.62), 0.23, DARK, sides=16)
    for s in (1, -1):
        m.tube((0, 0.38 * s, 1.48), (0.15, 1.02 * s, 1.82), 0.03, WOOD, sides=5)
    m.save()


def lift():
    """One post of the chair lift, with the chairs that are passing it."""
    m = Model("ChairLift")
    m.tube((0, 0, -1.0), (0, 0, 8.6), 0.26, STEEL, end=0.19, sides=12, metal=0.5, rough=0.5)
    m.box((0, 0, 8.6), (0.35, 5.0, 0.30), MAIN)
    for s in (1, -1):
        m.box((0, 2.35 * s, 8.90), (2.0, 0.16, 0.22), DARK)
        m.tube((-6.0, 2.35 * s, 8.86), (6.0, 2.35 * s, 8.86), 0.035, DARK, sides=5)
        x = 3.0 * s
        m.tube((x, 2.35 * s, 8.86), (x, 2.35 * s, 6.55), 0.045, STEEL, sides=6)
        m.box((x, 2.35 * s, 6.10), (0.55, 1.7, 0.09), MAIN)
        m.box((x - 0.27 * s, 2.35 * s, 6.50), (0.09, 1.7, 0.70), MAIN)
        m.box((x, 2.35 * s, 6.56), (0.06, 1.8, 0.06), STEEL)
    m.box((0, 0, 8.80), (0.45, 5.1, 0.10), SNOW)
    m.save()


def make():
    for each in (cactus, scrub, digger, dumper, headframe, shed, snowpine, chalet, snowman, lift):
        each()
    red = [(0.66, 0.33, 0.20), (0.76, 0.44, 0.27), (0.58, 0.28, 0.17), (0.80, 0.52, 0.34)]
    slab("RedRock_0", 11, 4, red, 2.3)
    slab("RedRock_1", 12, 3, red, 1.5)
    slab("Butte", 13, 9, red, 5.6)
    grey = [(0.44, 0.45, 0.48), (0.52, 0.53, 0.56), (0.39, 0.40, 0.44)]
    slab("SnowRock_0", 21, 3, grey, 1.9, SNOW)
    slab("SnowRock_1", 22, 2, grey, 1.2, SNOW)
