"""Two things that never fire a shot: the UTA Owl, who looks at things for a living, and Kronos Yard, where everybody else was built.

What turns on the Owl is in models of its own (OwlRing, OwlBar and OwlDrum), each turning about its own Z, and World/SpaceWorld.cpp says where they go.
"""
import numpy as np

import parts as P
import wear as W
from capitals import command, name
from parts import cut
from shipkit import Paint, Ship, V, spin, unit
from warthog import DARK, GUTS, HULL, LAMPS, PALE, STEEL, UNDER, WHITE, aerial, ball, engine, turret

CERAMIC = Paint("d6d8d4", 0.10, 0.40, vary=0.02)
CERAMIC2 = Paint("bfc4c3", 0.14, 0.42, vary=0.02)
TEAL = Paint("1f7f86", 0.12, 0.40, vary=0.03)
INK = Paint("20282c", 0.40, 0.42, vary=0.04)
BLUE = Paint("6fc7ff", 0, 0.4, 0.75)
LENS = Paint("123a5c", 0.9, 0.05, 0.03)
KIT = dict(under=UNDER, dressing=GUTS, lamp=LAMPS)


def egg(x, wide, top, low, z=0.0):
    half = [(0.40, top), (0.86, top * 0.56), (1.0, 0.03 * (top + low)), (0.86, low * 0.56), (0.40, low)]
    return Ship.section(x, [(a * wide, z + b) for a, b in half])


def dish(s, at, way, r, paint=CERAMIC, deep=0.26):
    """A round one, with a cage in front of it and a light at the middle of the cage."""
    at, way = V(*at), unit(V(*way))
    n = 7
    curve = [(deep * r * (k / n) ** 2, r * k / n) for k in range(n + 1)]
    s.turned(at, way, [(a, b) for a, b in reversed(curve)], INK, sides=40)
    s.turned(at - way * r * 0.03, way, [(a, b) for a, b in curve] + [(deep * r + 0.05 * r, r * 1.02), (deep * r + 0.05 * r, r)], paint, sides=40)
    side = unit(np.cross(way, V(0, 0, 1) if abs(way[2]) < 0.9 else V(1, 0, 0)))
    up = np.cross(side, way)
    tip = at + way * r * 0.80
    for k in range(3):
        a = 2 * np.pi * k / 3 + 0.5
        s.tube([at + way * deep * r * 0.9 + (side * np.cos(a) + up * np.sin(a)) * r * 0.94, tip], r * 0.018, STEEL, sides=6)
    P.capsule(s, tip, way, r * 0.09, r * 0.26, INK, sides=14)
    s.turned(tip + way * r * 0.10, way, [(0, r * 0.05), (r * 0.05, 0)], BLUE, sides=12)
    s.turned(at - way * r * 0.24, way, [(0, r * 0.20), (r * 0.22, r * 0.30)], STEEL, sides=20)


def owl():
    """360 metres. An eye at the front, a clean white hull behind it, and something looking in every other direction as well."""
    s = Ship(88, tile=14.0, round=0.46, bend=14.0)
    s.most_rows, s.most_bits = 3, 7
    white = [(6, CERAMIC), (2, CERAMIC2)]
    stripes = [(-104, -92), (24, 32)]
    paint = lambda m, n: TEAL if any(a < m[0] < b for a, b in stripes) else (INK if n[2] < -0.72 else None)
    hull = [egg(-172, 27, 23, -21), egg(-150, 34, 29, -26), egg(-60, 37, 32, -28), egg(28, 32, 27, -24), egg(62, 20, 18, -16)]
    s.plated(cut(hull, [x for p in stripes for x in p]), white, size=(15, 7.5), gap=0.22, height=(0.06, 0.28), window=0.30, greeble=0.03, stripe=paint,
             trim=((1, 0.55, 0.7, BLUE, -140, 30), (3, 0.5, 0.5, BLUE, -140, 30)), last=False, **KIT)
    # The neck, with the ring that goes round it, and then the eye
    s.turned((58, 0, 1), (1, 0, 0), [(0, 19), (10, 16.5), (52, 15.5), (58, 21), (66, 34), (74, 41), (82, 43), (90, 42), (96, 39.5)], [INK, CERAMIC, INK, CERAMIC, CERAMIC, TEAL, CERAMIC, CERAMIC2], sides=64)
    s.turned((154, 0, 1), (-1, 0, 0), [(0, 39.5), (0, 37.5), (4, 36), (15, 23), (19, 10), (20, 0)], [STEEL, INK, LENS, LENS, LENS], sides=64)
    for r, glow in ((37.0, BLUE), (24.5, BLUE)):
        s.turned((154 - (3.2 if r > 30 else 13.4), 0, 1), (1, 0, 0), [(0, r), (0.5, r - 0.2), (0.5, r - 1.3), (0, r - 1.5)], glow, sides=64)
    for k in range(24):
        a = k * np.pi / 12
        o = V(0, np.cos(a), np.sin(a))
        s.block(V(141, 0, 1) + o * 43.2, (3.4, 1.4, 0.7), INK if k % 3 else P.AMBER, np.stack([V(1, 0, 0), V(0, -np.sin(a), np.cos(a)), o], 1))
    P.capsule(s, (143, 0, 1), (1, 0, 0), 4.2, 26, INK, sides=24)
    s.turned((155.5, 0, 1), (1, 0, 0), [(0, 2.6), (1.2, 0)], P.COOL, sides=20)
    # Rails for the ring to run on
    for x in (74, 96):
        s.turned((x, 0, 1), (1, 0, 0), [(-1.2, 16.5), (-1.2, 18.4), (1.2, 18.4), (1.2, 16.5)], STEEL, sides=48)
    # Where they live and work, in three smooth steps, with the bridge on the front of it
    P.tower(s, [(-120, -8, 24, 29, 39, 6), (-104, -26, 18, 38, 47, 5)], [(4, CERAMIC), (1, CERAMIC2)], dict(KIT, window=0.65, greeble=0.02, gap=0.2, height=(0.05, 0.2)), (12, 5))
    command(s, -18, 39, 0.55, KIT)
    s.turned((-66, 0, 46), (0, 0, 1), [(0, 7.5), (3, 7.0), (3.5, 4.2), (19, 3.6), (19, 5.6), (21, 5.6), (21, 0)], [INK, CERAMIC, INK, CERAMIC, STEEL, STEEL], sides=36)       # the bar turns on this
    s.turned((-96, 0, -26), (0, 0, -1), [(0, 13), (4, 12), (5, 8), (9, 8), (9, 0)], [CERAMIC, INK, STEEL, STEEL], sides=40)      # and the drum under this
    s.wallbox((130, 0, 1), (26, 40, 40))
    s.wallbox((82, 0, 1), (24, 18, 18))
    s.wallbox((-64, 0, 42), (54, 22, 8))
    start, solid = len(s.quads), len(s.solid)
    # A telescope along each side, as long as a frigate, with its lid open
    for x0, x1, y, z, r in ((-40, 52, 52, 10, 8.0), (-128, -58, 50, -9, 6.2)):
        s.turned((x0, y, z), (1, 0, 0), [(0, 0), (0, r * 0.72), (5, r * 0.98), (9, r), (x1 - x0 - 12, r), (x1 - x0 - 12, r * 1.07), (x1 - x0 - 3, r * 1.07), (x1 - x0, r * 0.98), (x1 - x0, r * 0.86), (x1 - x0 - 6, r * 0.80), (x1 - x0 - 7, 0)],
                 [INK, INK, CERAMIC, CERAMIC, TEAL, TEAL, INK, INK, INK, LENS], sides=48)
        s.turned((x1 - 0.6, y, z), (1, 0, 0), [(0, r * 0.985), (0.7, r * 0.97), (0.7, r * 0.93)], BLUE, sides=48)
        for t in (0.25, 0.7):
            P.fairing(s, (x0 + (x1 - x0) * t, 32, z * 0.4), (x0 + (x1 - x0) * t, y - r * 0.7, z), (9, 6), INK, 0.24)
        s.wallbox(((x0 + x1) / 2, y, z), ((x1 - x0) / 2, r, r))
    for at, way, r in (((-140, 22, 30), (-0.4, 0.5, 1), 9.5), ((-150, 24, -23), (-0.4, 0.5, -1), 8.0), ((6, 22, 29), (0.4, 0.6, 1), 7.0), ((10, 22, -24), (0.3, 0.6, -1), 9.0)):
        s.tube([V(*at) - unit(V(*way)) * 7, V(*at) - unit(V(*way)) * r * 0.2], 1.3, STEEL, sides=12)
        dish(s, at, way, r)
    ball(s, (40, 29, 14), (0, 0.6, 0.8), (0.7, 1, 0.3))
    ball(s, (-120, 34, 18), (0, 0.6, 0.8), (-0.3, 1, 0.3))
    # A door for the shuttle, with its light on
    s.block((-34, 37.4, -13), (11, 1.2, 6.5), INK)
    s.block((-34, 38.4, -13), (9.4, 0.4, 5.0), Paint("ffe2b8", 0, 0.5, 0.55))
    for q in (-1, 1):
        s.block((-34 + q * 10.4, 38.6, -13), (0.5, 0.5, 6.0), BLUE)
    engine(s, (-170, 15, 1), 11, 26)
    s.mirrored(start, solid)
    engine(s, (-170, 0, -9), 8, 22)
    s.armour([V(-172, y, z) for y, z in ((-22, 18), (22, 18), (18, -17), (-18, -17))], V(-1, 0, 0), [(1, INK), (1, UNDER)], (6, 6), 0.3, (0.1, 0.8), 0.4, GUTS)
    for side in (1, -1):
        s.lettering("OWL", (-84, side * 39.0, 2.0), (side, 0, 0), (0, 0, 1), 11, INK, lift=0.5)
        s.lettering("UTA", (4, side * 35.2, 1.5), (side, 0, 0), (0, 0, 1), 7, INK, lift=0.5)
    for x, y, tall in ((-112, 6, 20), (-30, -9, 13)):
        aerial(s, (x, y, 45), (0, 0, 1), tall)
    s.block((-164, 0, 24), (0.8, 0.8, 0.6), P.COOL)
    W.corners(s, (44, -156), 4.6, ways=((1, 0.42), (1, -0.42)), paint=CERAMIC2)
    W.corners(s, (44, -156), 4.6, ways=((0.42, 1), (0.42, -1)), paint=CERAMIC2)
    W.soot(s, 0.25)
    return s


def owl_ring():
    """Goes round the neck. Three long arms of scanners, and they never stop."""
    s = Ship(89, tile=10.0)
    s.turned((0, 0, 0), (0, 0, 1), [(-7, 52), (-6, 57), (-2, 58.5), (2, 58.5), (6, 57), (7, 52), (4, 50), (-4, 50), (-7, 52)], [CERAMIC, CERAMIC, TEAL, CERAMIC, CERAMIC, INK, INK, INK], sides=96)
    s.turned((0, 0, 0), (0, 0, 1), [(-0.6, 58.6), (-0.4, 58.9), (0.4, 58.9), (0.6, 58.6)], BLUE, sides=96)
    s.turned((0, 0, 0), (0, 0, 1), [(-6, 18.6), (-6, 23), (6, 23), (6, 18.6), (-6, 18.6)], [INK, CERAMIC, INK, INK], sides=64)
    for k in range(3):
        a = 2 * np.pi * k / 3
        o, w = V(np.cos(a), np.sin(a), 0), V(-np.sin(a), np.cos(a), 0)
        P.fairing(s, o * 22, o * 51, (6.0, 4.2), CERAMIC2, 0.45, along=(0, 0, 1))
        rot = np.stack([w, V(0, 0, 1), o], 1)
        for q in (-1, 1):
            s.block(o * 61 + w * q * 13, (9.5, 5.6, 1.2), INK, rot, taper=(0.94, 0.9))
            for i in range(5):
                s.block(o * 62.4 + w * (q * 13 + (i - 2) * 3.6), (1.3, 4.4, 0.25), LENS if i % 2 else TEAL, rot)
        dish(s, o * 62, o, 7.5)
    return s


def owl_bar():
    """On top of the mast: a long bar with a face on each side of it."""
    s = Ship(90, tile=8.0)
    P.capsule(s, (0, 0, 3.0), (0, 1, 0), 2.1, 62, CERAMIC2, sides=24)
    s.turned((0, 0, -1.0), (0, 0, 1), [(0, 4.6), (2.0, 4.4), (6.0, 3.4), (7.2, 0)], [INK, CERAMIC, CERAMIC], sides=32)
    for q in (-1, 1):
        for k in range(4):
            y = q * (6.6 + k * 6.6)
            s.block((2.2, y, 3.0), (0.5, 3.0, 5.4 - k * 0.7), INK, taper=(1, 0.94))
            for i in range(4):
                s.block((2.85, y, 3.0 + (i - 1.5) * 2.2), (0.15, 2.5, 0.75 - k * 0.05), LENS if (i + k) % 2 else TEAL)
        s.turned((0, q * 31, 3.0), (0, q, 0), [(-0.4, 1.5), (0.5, 1.1), (0.9, 0)], BLUE, sides=16)
    s.block((-2.6, 0, 3.0), (0.6, 16, 1.6), INK)
    return s


def owl_drum():
    """Underneath: a drum that goes round the other way, with four eyes in it."""
    s = Ship(91, tile=8.0)
    s.turned((0, 0, 0), (0, 0, -1), [(0, 9), (0, 19), (2, 21), (13, 21), (17, 17), (20, 9), (21, 0)], [INK, CERAMIC, CERAMIC, CERAMIC, INK, LENS], sides=56)
    s.turned((0, 0, -7.4), (0, 0, -1), [(-0.5, 21.05), (-0.4, 21.4), (0.4, 21.4), (0.5, 21.05)], BLUE, sides=56)
    for k in range(4):
        a = np.pi / 2 * k + 0.4
        o = V(np.cos(a), np.sin(a), 0)
        dish(s, o * 21.5 + V(0, 0, -8), unit(o + V(0, 0, -0.35)), 6.6)
    return s


# ---- Kronos Yard ------------------------------------------------------------------------------------------------------

FLOOD = Paint("ffe6c0", 0, 0.4, 1.0)
GIRDER = Paint("7d8385", 0.35, 0.5, vary=0.05)
SAFETY = Paint("c06a24", 0.1, 0.55, vary=0.05)


def beam(s, a, b, r, paint):
    a, b = V(*a), V(*b)
    way = unit(b - a)
    side = unit(np.cross(way, V(0, 0, 1) if abs(way[2]) < 0.9 else V(0, 1, 0)))
    s.block((a + b) / 2, (np.linalg.norm(b - a) / 2, r, r), paint, np.stack([way, side, np.cross(way, side)], 1))


def half_built(s, at, long, wide, done, rng):
    """A hull on the slip: plated as far as it has got, ribs after that, and a long keel for the rest."""
    x0 = at[0] - long / 2
    shape = lambda t: (0.55 + 0.45 * np.sin(np.pi * min(1, t * 1.25 + 0.12)) ** 0.7) * (1 - 0.45 * max(0, t - 0.7) / 0.3)
    ring = lambda t, k=1.0: [V(x0 + long * t, at[1], at[2]) + p * V(1, 1, 1) for p in P.cham(0, wide * shape(t) * k, wide * 0.52 * shape(t) * k, wide * 0.2 * shape(t) * k)]
    s.plated([ring(t) for t in np.linspace(0.0, done, 6)], [(3, HULL), (2, PALE), (2, DARK), (1, Paint("8a5a3c", 0.1, 0.7))], UNDER, size=(80, 46), gap=2.4, height=(0.6, 4), greeble=0.12, dressing=GUTS, window=0.0, solid=False)
    for t in np.linspace(done + 0.03, 0.97, int((1 - done) * 34)):
        r = ring(t, 0.96)
        for a, b in zip(r, r[1:] + r[:1]):
            beam(s, a, b, wide * 0.022, GIRDER)
    ribs = [ring(done, 0.96), ring(0.97, 0.96)]
    for k in range(8):
        beam(s, ribs[0][k], ribs[1][k] if done < 0.9 else ribs[0][k] + V(1, 0, 0), wide * 0.018, GIRDER)
    beam(s, (x0 + long * done, at[1], at[2]), (x0 + long * 0.98, at[1], at[2]), wide * 0.10, GUTS[0])
    # Where they are welding
    for _ in range(14):
        t = done + rng.uniform(-0.05, 0.16)
        r = ring(min(t, 0.96), 1.02)
        k = rng.integers(8)
        s.block(r[k] * 0.5 + r[(k + 1) % 8] * 0.5, (5, 5, 5), P.COOL if rng.random() < 0.6 else P.AMBER)


def dock(s, x, side, long, wide, high, ship, rng):
    """An open cage off one side of the spine, big enough for whatever is in it. ship is how long, how wide and how much of it there is."""
    y0, y1 = side * 210, side * (210 + wide)
    mid = (y0 + y1) / 2
    count = int(long / 230)
    for k in range(count + 1):
        q = x - long / 2 + long * k / count
        corners = [(q, y0, high / 2), (q, y1, high / 2), (q, y1, -high / 2), (q, y0, -high / 2)]
        r = 15 if k in (0, count) else 9
        for a, b in zip(corners[:3], corners[1:]):
            beam(s, a, b, r, SAFETY if k in (0, count) else GIRDER)
        for a in corners[1:3]:
            s.block(V(*a) * V(1, 1, 0.93), (7, 7, 7), FLOOD)
        if k < count:
            n = q + long / count
            for z in (high / 2, -high / 2):
                beam(s, (q, y1, z), (n, y0, z), 5, GIRDER)
                beam(s, (q, y0, z), (n, y1, z), 5, GIRDER)
    for y in (y0, mid, y1):
        for z in (high / 2, -high / 2):
            beam(s, (x - long / 2, y, z), (x + long / 2, y, z), 13 if y != mid else 7, PALE if y != mid else GIRDER)
    # Lights along the edges, and two cranes across the top
    for k in range(int(long / 75)):
        q = x - long / 2 + 38 + k * 75
        for z in (high / 2 + 15, -high / 2 - 15):
            s.block((q, y1, z), (13, 3, 2.5), P.COOL if k % 4 else P.AMBER)
        s.block((q, mid, high / 2 - 12), (16, 5, 3), FLOOD)
    for t in (0.28, 0.66):
        q = x - long / 2 + long * t
        s.block((q, mid, high / 2 - 28), (22, wide / 2 - 20, 14), SAFETY)
        s.block((q, mid + side * wide * 0.15, high / 2 - 58), (28, 34, 24), PALE)
        beam(s, (q, mid + side * wide * 0.15, high / 2 - 70), (q, mid + side * wide * 0.15, high * 0.2), 4, STEEL)
    s.wallbox((x, y1, 0), (long / 2, 16, high / 2))
    s.wallbox((x, mid, high / 2), (long / 2, wide / 2, 16))
    s.wallbox((x, mid, -high / 2), (long / 2, wide / 2, 16))
    half_built(s, (x, mid, -10), *ship, rng)
    for k in (-0.3, 0.05, 0.36):
        for z in (-1, 1):
            beam(s, (x + long * k, mid, z * high / 2), (x + long * k, mid, z * ship[1] * 0.45), 7, SAFETY)


def lit(s, at, wide, tall, way, rng, share=0.55, step=(26, 20)):
    """Rows and rows of windows on something flat, seen from a very long way off."""
    at, way = V(*at), unit(V(*way))
    side = unit(np.cross(V(0, 0, 1), way)) if abs(way[2]) < 0.9 else V(1, 0, 0)
    up = np.cross(way, side)
    for i in range(int(wide / step[0])):
        for j in range(int(tall / step[1])):
            if rng.random() < share * (0.35 + 0.65 * np.sin(i * 0.9 + j * 0.3) ** 2):
                c = at + side * ((i + 0.5) * step[0] - wide / 2) + up * ((j + 0.5) * step[1] - tall / 2)
                w, h = side * step[0] * 0.30, up * step[1] * 0.20
                s.quad(c - w - h, c + w - h, c + w + h, c - w + h, LAMPS[rng.integers(3)].dyed(rng.uniform(0.6, 1.0)), out=way)


def yard():
    """Seven kilometres from end to end: a spine, a town in the middle of it, and six cages to build ships in."""
    s = Ship(97, tile=160.0, round=0.40, bend=60.0)
    rng = np.random.default_rng(12)
    paints = [(5, HULL), (2, DARK), (2, PALE)]
    stripe = lambda m, n: SAFETY if any(a < m[0] < a + 70 for a in (-3300, -1700, 1630, 3230)) else None
    box = lambda x, w, h: P.cham(x, w, h, w * 0.35)
    s.plated(cut([box(-3420, 90, 80), box(-3300, 150, 125), box(-700, 175, 140), box(700, 175, 140), box(3300, 150, 125), box(3420, 90, 80)], [-3230, -1700, -1630, 1630, 1700, 3230]), paints, UNDER,
             size=(210, 95), gap=5, height=(2, 9), greeble=0.10, dressing=GUTS, stripe=stripe, trim=((0, 0.6, 11, P.COOL, -3300, 3300), (3, 0.5, 9, P.AMBER, -3300, 3300)))
    for q in (-1, 1):
        for k in range(26):
            x = -3150 + k * 252
            if abs(x) > 640:
                lit(s, (x, q * 186, 0), 200, 120, (0, q, 0), rng, 0.45)
    # The middle: a drum on end, a town on top of it, and a harbour underneath
    s.turned((0, 0, -430), (0, 0, 1), [(0, 160), (60, 330), (150, 470), (420, 520), (470, 520), (560, 500), (640, 400), (700, 330)], [DARK, HULL, HULL, SAFETY, HULL, PALE, DARK], sides=72)
    s.turned((0, 0, 270), (0, 0, 1), [(0, 330), (30, 300), (220, 270), (250, 230), (420, 200), (450, 150), (700, 120), (720, 60), (1040, 34), (1050, 0)], [DARK, HULL, PALE, HULL, DARK, HULL, PALE, STEEL, STEEL], sides=48)
    for z, r, n in ((-240, 492, 90), (-200, 500, 90), (-120, 512, 96), (-60, 520, 96), (100, 508, 96), (330, 300, 54), (370, 294, 54), (410, 290, 54), (450, 282, 54), (560, 224, 40), (600, 218, 40), (640, 212, 40), (780, 146, 26), (830, 140, 26), (880, 136, 26)):
        for k in range(n):
            if rng.random() < 0.72:
                a = 2 * np.pi * (k + 0.5) / n
                o = V(np.cos(a), np.sin(a), 0)
                s.block(V(0, 0, z) + o * (r + 1), (7.5, 3, 5.5), LAMPS[rng.integers(3)].dyed(rng.uniform(0.6, 1)), np.stack([V(-o[1], o[0], 0), o, V(0, 0, 1)], 1))
    s.turned((0, 0, 40), (0, 0, 1), [(-9, 520), (-7, 527), (7, 527), (9, 520)], P.COOL, sides=96)
    # The ring where they live, which would turn if it were not three kilometres round and everybody were not used to it by now
    s.turned((0, 0, 120), (0, 0, 1), [(-70, 1130), (-84, 1190), (-60, 1270), (0, 1296), (60, 1270), (84, 1190), (70, 1130), (0, 1112), (-70, 1130)], [DARK, HULL, PALE, PALE, HULL, DARK, DARK, DARK], sides=120)
    for z in (-26, 0, 26):
        for k in range(230):
            if rng.random() < 0.6:
                a = 2 * np.pi * (k + 0.5) / 230
                o = V(np.cos(a), np.sin(a), 0)
                s.block(V(0, 0, 120 + z) + o * (1297 - abs(z) * 0.42), (9, 3, 6), LAMPS[rng.integers(3)].dyed(rng.uniform(0.55, 1)), np.stack([V(-o[1], o[0], 0), o, V(0, 0, 1)], 1))
    for k in range(6):
        a = np.pi / 3 * k + np.pi / 6
        o = V(np.cos(a), np.sin(a), 0)
        s.tube([o * 480 + V(0, 0, 60), o * 1130 + V(0, 0, 120)], 34, PALE, sides=12)
        for q in range(9):
            s.block(o * (540 + q * 68) + V(0, 0, 66 + q * 6 + 38), (8, 8, 4), P.COOL)
    # Docks: ship is how long it will be, how wide, and how much of it has its skin on
    dock(s, -2330, 1, 1750, 640, 520, (1500, 190, 0.62), rng)
    dock(s, -2330, -1, 1750, 640, 520, (1450, 210, 0.30), rng)
    dock(s, 2330, 1, 1750, 640, 520, (1560, 200, 0.45), rng)
    dock(s, 2330, -1, 1750, 640, 520, (800, 130, 0.88), rng)
    # Tanks at both ends, and arms that ships come in to
    for end in (-1, 1):
        for a in range(6):
            t = a * np.pi / 3
            P.tank(s, (end * 3080 - 90, np.cos(t) * 235, np.sin(t) * 225), (end * 3080 + 210, np.cos(t) * 235, np.sin(t) * 225), 62, [PALE, HULL][a % 2], SAFETY)
        s.turned((end * 3420, 0, 0), (end, 0, 0), [(0, 80), (20, 110), (60, 110), (70, 70), (30, 60), (30, 0)], [DARK, SAFETY, DARK, DARK, P.AMBER], sides=40)
    for x, z in ((-1150, 1), (1150, 1), (-1150, -1), (1150, -1)):
        beam(s, (x, 0, z * 120), (x, 0, z * 720), 26, HULL)
        s.block((x, 0, z * 740), (170, 34, 26), PALE)
        lit(s, (x, 36, z * 740), 320, 40, (0, 1, 0), rng, 0.8)
        lit(s, (x, -36, z * 740), 320, 40, (0, -1, 0), rng, 0.8)
        s.block((x, 0, z * 770), (10, 10, 5), P.PORT)
    for z, r in ((1330, 10), (-450, 14)):
        s.block((0, 0, z), (r, r, r), P.PORT)
    s.wallbox((0, 0, 0), (3420, 170, 140))
    s.wallbox((0, 0, 100), (520, 520, 530))
    return s


# ---- Stand Fast -------------------------------------------------------------------------------------------------------

def stand_fast():
    """Where the 5th Fleet lives: a fortress on end, five kilometres tall, with two wheels round it and eight piers that the big ships lie alongside."""
    s = Ship(131, tile=140.0, round=0.40, bend=50.0)
    rng = np.random.default_rng(77)
    up = V(0, 0, 1)

    def lamps(z, r, n, share=0.7, size=(8, 3, 6)):
        for k in range(n):
            if rng.random() < share * (0.55 + 0.45 * np.sin(k * 0.37 + z * 0.01)):
                a = 2 * np.pi * (k + 0.5) / n
                o = V(np.cos(a), np.sin(a), 0)
                s.block(up * z + o * r, size, LAMPS[rng.integers(3)].dyed(rng.uniform(0.55, 1)), np.stack([V(-o[1], o[0], 0), o, up], 1))
    # The keep: eight sides, armoured, stepping in towards both ends
    def ring(z, r, twist=0.0):
        return [V(r * np.cos(a), r * np.sin(a), z) for a in np.linspace(0, 2 * np.pi, 9)[:-1] + np.pi / 8 + twist]
    tiers = [(-2300, 120, -1900, 260), (-1900, 330, -1320, 430), (-1320, 300, -820, 300), (-820, 520, -240, 620), (-240, 560, 420, 560), (420, 640, 900, 520), (900, 400, 1500, 360), (1500, 430, 1760, 330), (1760, 220, 2250, 150)]
    paints = [(5, HULL), (2, DARK), (2, PALE)]
    for k, (z0, r0, z1, r1) in enumerate(tiers):
        a, b = ring(z0, r0), ring(z1, r1)
        for i in range(8):
            j = (i + 1) % 8
            out = unit((a[i] + a[j] + b[i] + b[j]) / 4 * V(1, 1, 0))
            s.quad(a[i], a[j], b[j], b[i], UNDER, out=out)
            s.armour((a[i], a[j], b[j], b[i]), out, paints, (150, 74), 4, (2, 9), 0.08, GUTS, 0.0, None, (lambda m, n, z0=z0, z1=z1: SAFETY if k in (3, 5) and abs(m[2] - z0 - 40) < 22 else None))
            s.wall(a[i], a[j], b[j], b[i], out)
        for z, pts, way in ((z0, a, -up), (z1, b, up)):
            for i in range(1, 7):
                s.tri(pts[0], pts[i], pts[i + 1], DARK, out=way)
        rows = max(2, int((z1 - z0) / 62))
        for q in range(rows):
            t = (q + 0.5) / rows
            r = (r0 + (r1 - r0) * t) * np.cos(np.pi / 8)
            for i in range(8):
                o = V(np.cos(2 * np.pi * i / 8), np.sin(2 * np.pi * i / 8), 0)
                side = V(-o[1], o[0], 0)
                wide = r * 2 * np.tan(np.pi / 8) - 30
                for c in range(int(wide / 24)):
                    if rng.random() < 0.62 * (0.35 + 0.65 * np.sin(c * 0.5 + q * 1.3 + i) ** 2):
                        s.block(up * (z0 + (z1 - z0) * t) + o * (r + 9) + side * ((c + 0.5) * 24 - wide / 2), (7, 3, 4.5), LAMPS[rng.integers(3)].dyed(rng.uniform(0.55, 1)), np.stack([side, o, up], 1))
    # A band of light where the piers start, and another under the crown
    for z, r in ((-262, 640), (436, 655), (1490, 445)):
        s.turned((0, 0, z), (0, 0, 1), [(-8, r - 30), (-6, r), (6, r), (8, r - 30)], P.COOL, sides=8)
    # Two wheels that people live in
    for z, r, w, h in ((180, 1520, 92, 74), (-1060, 1060, 76, 62)):
        s.turned((0, 0, z), (0, 0, 1), [(-h, r - w * 0.4), (-h * 0.72, r + w * 0.5), (0, r + w), (h * 0.72, r + w * 0.5), (h, r - w * 0.4), (h * 0.8, r - w), (-h * 0.8, r - w), (-h, r - w * 0.4)], [HULL, PALE, PALE, HULL, DARK, DARK, DARK], sides=128)
        for q in (-0.5, -0.25, 0.0, 0.25, 0.5):
            lamps(z + q * h, r + w * (1 - abs(q) * 0.72) + 2, int(r / 6), 0.62, (8, 3, 5))
        for k in range(8):
            a = np.pi / 4 * k
            o = V(np.cos(a), np.sin(a), 0)
            s.tube([o * 300 + up * z, o * (r - w) + up * z], 30, PALE, sides=12)
            s.turned(o * (r * 0.55) + up * z, o, [(-60, 30), (-50, 52), (50, 52), (60, 30)], HULL, sides=16)
            for q in range(int((r - 700) / 70)):
                s.block(o * (680 + q * 70) + up * (z + 32), (7, 7, 3), P.COOL)
    # The piers: four at one level and four at another, each long enough for a destroyer
    for k in range(8):
        a = np.pi / 4 * k + np.pi / 8
        o, side = V(np.cos(a), np.sin(a), 0), V(-np.sin(a), np.cos(a), 0)
        z = -560 if k % 2 else 660
        rot = np.stack([o, side, up], 1)
        far = 2350 if k % 2 else 2050
        for w, t in ((58, -44), (-58, -44), (58, 44), (-58, 44)):
            s.block(o * (far + 500) / 2 + side * w + up * (z + t), ((far - 500) / 2, 11, 11), HULL, rot)
        for q in range(int((far - 560) / 120)):
            x = 560 + q * 120
            for w in (-58, 58):
                beam(s, o * x + side * w + up * (z - 44), o * (x + 120) + side * w + up * (z + 44), 5, GIRDER)
            beam(s, o * x + side * 58 + up * (z + 44), o * (x + 120) - side * 58 + up * (z + 44), 5, GIRDER)
            s.block(o * (x + 60) + side * 72 + up * z, (15, 3, 3), P.COOL if q % 3 else P.AMBER, rot)
            s.block(o * (x + 60) - side * 72 + up * z, (15, 3, 3), P.COOL if q % 3 else P.AMBER, rot)
        s.block(o * (far + 500) / 2 + up * z, ((far - 500) / 2, 34, 26), PALE, rot)
        for x in (far * 0.52, far * 0.82):
            # A clamp to hold a ship by, and the offices over it
            s.block(o * x + up * z, (90, 190, 24), SAFETY, rot)
            s.block(o * x + side * 190 + up * z, (110, 26, 60), DARK, rot)
            s.block(o * x - side * 190 + up * z, (110, 26, 60), DARK, rot)
            s.block(o * x + up * (z + 84), (70, 52, 46), HULL, rot, taper=(0.8, 0.8))
            for w in (-1, 1):
                for c in range(9):
                    for h in (62, 78, 94):
                        if rng.random() < 0.7:
                            s.block(o * (x - 52 + c * 13) + side * w * (51 - (h - 84) * 0.1) + up * (z + h), (4, 3, 3), LAMPS[rng.integers(3)], rot)
        s.turned(o * far + up * z, o, [(0, 70), (40, 96), (110, 96), (130, 60), (130, 0)], [DARK, SAFETY, HULL, DARK], sides=24)
        s.block(o * (far + 134) + up * z, (9, 9, 9), P.PORT if k % 2 else P.STARBOARD)
        s.wallbox(o * (far + 500) / 2 + up * z, ((far - 500) / 2, 80, 60), rot)
    # Guns, because it is the front line, and a crown of aerials
    for k in range(8):
        a = np.pi / 4 * k
        o = V(np.cos(a), np.sin(a), 0)
        for z, r, size in ((905, 440, 62), (-1330, 395, 50)):
            q = o * r + up * z
            way = 1 if z > 0 else -1
            s.turned(q, up * way, [(-10, size), (size * 0.5, size), (size * 0.9, size * 0.75), (size * 1.05, 0)], [DARK, HULL, PALE], sides=20)
            for w in (-0.35, 0.35):
                side = V(-o[1], o[0], 0)
                s.tube([q + side * w * size + up * way * size * 0.55 + o * size * 0.6, q + side * w * size + up * way * size * 0.75 + o * size * 2.8], [size * 0.13, size * 0.10], STEEL, sides=10)
    for k in range(5):
        a = 2 * np.pi * k / 5
        x, y = 90 * np.cos(a), 90 * np.sin(a)
        tall = (760, 420, 560, 340, 480)[k]
        s.tube([(x, y, 2240), (x * 0.7, y * 0.7, 2240 + tall)], [13, 4], STEEL, sides=8)
        s.block((x * 0.7, y * 0.7, 2240 + tall), (8, 8, 8), P.PORT)
    for a in (0.4, 2.5, 4.6):
        dish(s, (300 * np.cos(a), 300 * np.sin(a), 1790), (np.cos(a), np.sin(a), 0.5), 130)
    for k in range(6):
        a = np.pi / 3 * k
        P.tank(s, (230 * np.cos(a), 230 * np.sin(a), -2360), (230 * np.cos(a), 230 * np.sin(a), -1960), 84, [PALE, HULL][k % 2], SAFETY)
    return s


ALL = {"StandFast": lambda: stand_fast().save("StandFast", reach=420, rays=36), "Owl": lambda: owl().save("Owl", reach=26, rays=48), "OwlRing": lambda: owl_ring().save("OwlRing", reach=14, rays=40), "OwlBar": lambda: owl_bar().save("OwlBar", reach=8, rays=40),
       "OwlDrum": lambda: owl_drum().save("OwlDrum", reach=8, rays=40), "Yard": lambda: yard().save("Yard", reach=260, rays=36)}
