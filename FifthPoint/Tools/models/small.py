"""The small warships, and the ships that are nobody's navy.

Three corvettes, each with a crew of five and one job: the Kestrel shoots down fighters, the Shrike carries torpedoes that are too big for anything
smaller, and the Goshawk stands in the line with the big ships and has the armour and the gun for it. Two frigates, the Otter and the Marten.
And a liner and a tanker, which have never been shot at.
"""
import numpy as np

import parts as P
import wear as W
from capitals import PAINTS, command, mast, name, ship
from parts import body, cham, cut
from shipkit import Paint, Ship, V, spin, unit
from warthog import DARK, GUTS, HULL, LAMPS, PALE, RUST, STEEL, UNDER, WHITE, aerial, ball, battery, dish, engine, turret

KIT = dict(under=UNDER, dressing=GUTS, lamp=LAMPS)
TINT = Paint("12202a", 0.9, 0.08)
# Nobody paints a warship white
SNOW = Paint("dcdfdd", 0.06, 0.36, vary=0.02)
SNOW2 = Paint("c6cbca", 0.08, 0.40, vary=0.02)
SEA = Paint("1d4f74", 0.10, 0.38, vary=0.03)
OCHRE = Paint("b98b2e", 0.08, 0.46, vary=0.04)
TANK = Paint("cfcbbf", 0.10, 0.42, vary=0.03)


def small(seed):
    s = ship(seed, 1, 5)
    s.tile = 12.0
    return s


def fine(size=(4.6, 2.6), **more):
    """Plates for something that five people can run: a couple of metres across, and close together."""
    return {**KIT, **dict(size=size, gap=0.11, height=(0.05, 0.28), greeble=0.05, window=0.03), **more}


def stripe(*places):
    return lambda m, n: RUST if any(a < m[0] < b for a, b in places) else None


def flight_deck(s, x, z, size):
    """Where the five of them sit: two in front, and three behind. It is the only glass on the ship."""
    half = lambda a, low, wide, mid, top: Ship.section(x + a * size, [(wide * size * 0.66, z + top * size), (wide * size * 0.95, z + mid * size), (wide * size, z + low * size)])
    s.plated([half(-9.5, -1, 2.0, 1.0, 1.7), half(-7.5, -1, 3.0, 1.9, 2.7), half(-1.6, -1, 3.0, 2.0, 2.8)], [(1, PALE)], size=(3.0, 1.6), gap=0.08, height=(0.03, 0.14), greeble=0.06, **KIT)
    P.cabin(s, [half(3.4, -0.2, 1.5, 0.3, 0.5), half(2.1, -0.2, 2.2, 1.2, 1.7), half(0.0, -0.2, 2.75, 1.9, 2.65), half(-1.7, -0.2, 2.9, 1.95, 2.7)], DARK, r=0.10 * size, glass=TINT)
    for side in (-1, 1):
        for k in range(3):
            s.block((x - (3.2 + k * 1.5) * size, side * 2.93 * size, z + 1.0 * size), (0.42 * size, 0.06 * size, 0.26 * size), P.WARM)


def lights(s, x, y, z):
    s.block((x, y, z), (0.5, 0.25, 0.25), P.STARBOARD)
    s.block((x, -y, z), (0.5, 0.25, 0.25), P.PORT)


# ---- Corvettes -------------------------------------------------------------------------------------------------------

def kestrel():
    """64 metres, and it is there for the fighters. Six twin guns on short arms, so that there is nowhere round it that fewer than three can reach."""
    s = small(91)
    hull = [body(-27, (2.4, 3.8), (4.6, 2.5), (5.3, 0.9, -1.0), (4.4, -2.9), (2.2, -4.0), 0.5, 0.6), body(-21, (2.8, 4.5), (5.2, 3.0), (6.0, 1.0, -1.1), (5.0, -3.4), (2.5, -4.6), 0.5, 0.7), body(4, (2.6, 4.2), (4.8, 2.8), (5.6, 1.0, -1.1), (4.6, -3.2), (2.3, -4.3), 0.5, 0.7),
            body(20, (1.9, 2.7), (3.5, 1.8), (4.2, 0.7, -0.8), (3.3, -2.3), (1.7, -3.1), 0.4, 0.5), body(29, (1.0, 1.0), (1.9, 0.7), (2.4, 0.3, -0.5), (1.9, -1.3), (1.0, -1.8), 0.3, 0.3)]
    s.plated(cut(hull, (-16, -14, 11, 12.2)), PAINTS, stripe=stripe((-16, -14), (11, 12.2)), **fine())
    flight_deck(s, 16.5, 2.6, 0.92)
    # What it sees them with, out in front where nothing is in the way
    s.turned((28.6, 0, -0.4), (1, 0, 0), [(0, 1.5), (1.6, 1.3), (3.0, 0.8), (3.4, 0)], [PALE, TINT, TINT], sides=28)
    s.turned((-6.5, 0, 4.2), (0, 0, 1), [(0, 2.6), (1.0, 2.6), (1.2, 2.2), (2.6, 1.7), (3.3, 0.8), (3.5, 0)], [STEEL, DARK, PALE, PALE, PALE], sides=32)
    start, solid = len(s.quads), len(s.solid)
    for x, y, z, up in ((8.0, 9.8, 3.2, 1), (8.0, 9.8, -3.6, -1), (-11.0, 10.8, 0.0, 1)):
        P.fairing(s, (x - 0.6, 4.2, z * 0.45), (x - 0.6, y - 1.0, z), (2.3, 1.9), HULL, 0.34)
        s.plated([cham(x + a, b, c, 0.5, y=y, z=z) for a, b, c in ((-4.4, 1.0, 0.9), (-3.0, 1.7, 1.25), (2.2, 1.7, 1.25), (3.6, 1.2, 0.9))], [(3, PALE), (1, HULL)], **fine((2.6, 1.5), height=(0.03, 0.14), window=0))
        turret(s, (x - 0.5, y, z + 1.2 * up), (0, 0.1, up), (1, 0.15, 0), 0.40)
        s.block((x - 0.5, y + 1.72, z), (1.2, 0.06, 0.18), P.AMBER)
    # Engines in pods, close in
    s.plated([cham(x, w, h, w * 0.4, y=7.6, z=0.0) for x, w, h in ((-31, 2.5, 2.6), (-27, 3.0, 3.1), (-18, 2.6, 2.7), (-15, 1.5, 1.6))], PAINTS, **fine((3.2, 2.0), window=0, greeble=0.10))
    engine(s, (-30.8, 7.6, 0), 2.5, 5.0)
    for x, z in ((21, 1.2), (-24, 3.4)):
        P.jets(s, (x, 3.6 if x > 0 else 4.4, z), (0, 1, 0.5), 2.0, GUTS[1])
    lights(s, -20, 10.6, 0.3)
    s.mirrored(start, solid)
    engine(s, (-26.8, 0, 0), 3.0, 5.4)
    turret(s, (2.5, 0, 4.3), (0, 0, 1), (1, 0, 0), 0.40)
    turret(s, (-3.0, 0, -4.4), (0, 0, -1), (1, 0, 0), 0.40)
    aerial(s, (-16, 0, 4.4), (-0.1, 0, 1), 7)
    for side in (1, -1):
        s.lettering("KESTREL", (-0.5, side * 5.72, -0.1), (side, 0, 0), (0, 0, 1), 1.25, WHITE, lift=0.10)
    W.soot(s, 0.35)
    W.campaign(s, 91, 0.6, 0.45, under=UNDER)
    return s


def shrike():
    """82 metres, and most of it is torpedo. Eight of them, each as long as a fighter, in two boxes with a ship between them."""
    s = small(92)
    hull = [body(-34, (2.6, 4.6), (4.8, 3.1), (5.4, 1.0, -1.2), (4.6, -3.4), (2.4, -4.8), 0.5, 0.6), body(-26, (3.0, 5.4), (5.4, 3.6), (6.2, 1.1, -1.3), (5.2, -4.0), (2.8, -5.6), 0.5, 0.7), body(10, (2.8, 5.0), (5.0, 3.4), (5.8, 1.1, -1.2), (4.8, -3.8), (2.6, -5.2), 0.5, 0.7),
            body(30, (2.2, 3.2), (3.9, 2.2), (4.6, 0.8, -0.9), (3.7, -2.7), (2.0, -3.7), 0.4, 0.5), body(41, (1.3, 1.3), (2.3, 0.9), (2.9, 0.4, -0.6), (2.3, -1.6), (1.2, -2.2), 0.3, 0.3)]
    s.plated(cut(hull, (-20, -17.5, 20, 21.4)), PAINTS, stripe=stripe((-20, -17.5), (20, 21.4)), **fine((5.0, 2.8)))
    flight_deck(s, 27.5, 3.0, 1.0)
    s.turned((40.5, 0, -0.5), (1, 0, 0), [(0, 1.7), (1.2, 1.5), (2.0, 0.9), (2.2, 0)], [PALE, TINT, TINT], sides=28)
    start, solid = len(s.quads), len(s.solid)
    # The boxes: tubes in front, and the doors they are loaded through behind
    yy, size = 14.2, 0.46
    s.plated(cut([cham(x, w, h, c, y=yy, z=-0.6) for x, w, h, c in ((-24, 5.0, 5.0, 1.6), (-20, 6.8, 7.0, 1.8), (19, 7.0, 7.2, 1.6), (21.5, 6.9, 7.1, 1.5))], (8.0, 10.2)), PAINTS, stripe=stripe((8.0, 10.2)), **fine((6.0, 3.4), gap=0.14, height=(0.08, 0.36), window=0, greeble=0.03))
    P.tubes(s, (20.4, yy, -0.6), (1, 0, 0), 2, 2, size)
    for z in (-3.4, 2.4):
        for k in range(4):
            s.block((-14 + k * 7.0, yy + 7.05, z), (2.9, 0.14, 1.9), DARK)
            s.block((-14 + k * 7.0, yy + 7.20, z), (2.5, 0.05, 1.5), PALE)
            s.block((-11.6 + k * 7.0, yy + 7.24, z), (0.16, 0.05, 1.3), RUST)
    for x in (-13, 9):
        P.fairing(s, (x, 4.6, 0.4), (x, yy - 6.4, 0.0), (5.4, 6.2), HULL, 0.42)
        s.tube([(x + 3.8, 4.8, 2.2), (x + 4.2, yy - 6.4, 1.8)], 0.34, STEEL, sides=8)
    for z in (1, -1):
        ball(s, (-4, yy + 1, -0.6 + 7.0 * z), (0, 0, z), (1, 0.3, 0))
        ball(s, (-17, yy - 2, -0.6 + 6.8 * z), (0, 0, z), (-1, 0.5, 0))
    engine(s, (-23.6, yy, -0.6), 3.6, 7.0)
    P.jets(s, (33, 3.9, 0.9), (0, 1, 0.3), 2.2, GUTS[1])
    P.jets(s, (-25, yy + 4.6, 3.4), (0, 1, 0.5), 2.2, GUTS[1])
    lights(s, -8, yy + 7.25, 6.2)
    s.mirrored(start, solid)
    for y in (-2.9, 2.9):
        engine(s, (-33.8, y, 0), 2.7, 6.0)
    turret(s, (4, 0, 5.1), (0, 0, 1), (1, 0, 0), 0.46)
    turret(s, (-14, 0, 5.4), (0, 0, 1), (-1, 0, 0), 0.46)
    turret(s, (2, 0, -5.3), (0, 0, -1), (1, 0, 0), 0.46)
    dish(s, (-24, 0, 7.6), (0.6, 0, 0.8), 2.4)
    aerial(s, (-29, 1.2, 4.8), (-0.1, 0, 1), 9)
    for side in (1, -1):
        s.lettering("SHRIKE", (2.5, side * (yy + 7.28), -0.55), (side, 0, 0), (0, 0, 1), 1.5, WHITE, lift=0.10)
    W.soot(s, 0.35)
    W.campaign(s, 92, 0.7, 0.45, under=UNDER)
    return s


def goshawk():
    """108 metres: the smallest thing in the fleet that is meant to stand still and be shot at. One beam cannon, looking out from under the chin, and plates as thick as a door is wide."""
    s = small(93)
    hull = [body(-44, (4.4, 6.6), (8.2, 4.6), (9.4, 1.6, -1.9), (7.8, -5.2), (4.0, -7.2), 0.7, 0.9), body(-36, (5.0, 7.6), (9.2, 5.4), (10.6, 1.8, -2.1), (8.8, -6.0), (4.4, -8.4), 0.7, 1.0), body(6, (4.8, 7.2), (8.8, 5.2), (10.2, 1.8, -2.0), (8.4, -5.8), (4.2, -8.0), 0.7, 1.0),
            body(34, (3.8, 5.2), (7.0, 3.8), (8.2, 1.3, -1.6), (6.6, -4.4), (3.4, -6.0), 0.6, 0.8), body(48, (2.6, 3.0), (4.8, 2.2), (5.8, 0.8, -1.0), (4.6, -2.8), (2.4, -3.8), 0.4, 0.5), body(52, (1.8, 2.0), (3.4, 1.5), (4.2, 0.5, -0.8), (3.4, -2.0), (1.8, -2.8), 0.3, 0.4)]
    s.plated(cut(hull, (-28, -25, 26, 27.6)), PAINTS, stripe=stripe((-28, -25), (26, 27.6)), **fine((6.2, 3.6), gap=0.15, height=(0.08, 0.42), window=0.05))
    # The gun. It looks forwards and down, and swings as far as its collar lets it
    P.emitter(s, (38, 0, -7.0), (0.84, 0, -0.54), 0.30, HULL)
    s.plated([cham(x, w, h, 1.0, z=z) for x, w, h, z in ((8, 3.4, 1.6, -8.6), (14, 5.2, 2.8, -8.8), (30, 5.4, 3.0, -7.6), (35, 4.2, 2.2, -6.4))], PAINTS, **fine((4.4, 2.4), window=0, greeble=0.12))
    flight_deck(s, 24, 4.6, 1.12)
    start, solid = len(s.quads), len(s.solid)
    # Slabs that stand off the hull, in front and amidships
    for x0, x1, o, a, b in ((-34, -6, 12.6, 5.6, -6.2), (-2, 27, 12.0, 5.4, -6.0)):
        slab = [[V(x, y, z) for y, z in ((w - 1.6, h), (w + 0.4, h - 0.8), (w + 1.7, h - 3.2), (w + 1.7, g + 3.0), (w + 0.2, g), (w - 1.8, g))] for x, w, h, g in ((x0, o - 0.7, a - 1.2, b + 1.2), (x0 + 2.5, o, a, b), (x1 - 4, o - (0 if x0 < -10 else 1.0), a, b), (x1, o - (0.6 if x0 < -10 else 3.2), a - 1.6, b + 1.6))]
        s.plated(slab, PAINTS, UNDER, size=(7.5, 4.6), gap=0.16, height=(0.14, 0.55), greeble=0.0, dressing=GUTS, window=0, lamp=LAMPS)
        for x in (x0 + 7, x1 - 9):
            for z in (-3, 3):
                s.tube([(x, 8.6, z * 0.8), (x, o + 0.4, z)], 0.45, STEEL, sides=8)
    turret(s, (-20, 7.2, 6.6), (0, 0.35, 1), (0.6, 1, 0), 0.62)
    turret(s, (31, 6.4, 4.2), (0, 0.35, 1), (1, 0.6, 0), 0.50)
    turret(s, (-16, 7.0, -7.4), (0, 0.35, -1), (0.6, 1, 0), 0.62)
    for x, z in ((8, 1), (-31, 1), (16, -1), (-33, -1)):
        ball(s, (x, 9.4, 5.2 * z), (0, 0.7, z), (0.6, 0.6, 0.3 * z))
    engine(s, (-43.6, 5.4, 1.6), 3.9, 9.0)
    engine(s, (-43.6, 4.2, -5.0), 2.3, 6.4)
    P.jets(s, (43, 6.0, 0.6), (0, 1, 0.2), 2.8, GUTS[1])
    P.jets(s, (-39, 10.0, 0.6), (0, 1, 0.2), 2.8, GUTS[1])
    lights(s, -38, 10.9, 3.0)
    s.mirrored(start, solid)
    engine(s, (-43.6, 0, -1.4), 2.6, 7.0)
    battery(s, (6, 0, 7.6), (0, 0, 1), (1, 0, 0), 2, 0.36)
    battery(s, (-15, 0, 8.0), (0, 0, 1), (1, 0, 0), 2, 0.36)
    battery(s, (-14, 0, -8.6), (0, 0, -1), (1, 0, 0), 2, 0.36)
    P.tubes(s, (51.6, 0, -0.4), (1, 0, 0), 2, 1, 0.24)
    mast(s, -32, 7.4, 13)
    aerial(s, (-38, 2, 7), (-0.1, 0, 1), 10)
    for side in (1, -1):
        s.lettering("GOSHAWK", (-20, side * 14.42, -0.3), (side, 0, 0), (0, 0, 1), 2.3, WHITE, lift=0.62)
    W.corners(s, (40, -38), 1.8, ways=((1, 0.42), (1, -0.42)), paint=PALE)
    W.soot(s, 0.4)
    W.campaign(s, 93, 1.0, 0.6, under=UNDER)
    return s


# ---- Frigates --------------------------------------------------------------------------------------------------------

def otter():
    """236 metres. The fleet's ears: a long thin escort with a big flat array on each side, and a deck at the back for two fighters or a boat."""
    s = ship(94, 2, 8)
    hull = [body(-104, (9, 14), (17, 10), (20, 4, -4.5), (17, -11), (8, -14.5), 1.6, 2.2), body(-84, (10, 16), (19, 12), (22, 4, -5), (19, -12.5), (9, -16.5), 1.6, 2.2), body(-30, (9, 15), (17, 11), (20, 4, -5), (17, -12), (8, -15.5), 1.6, 2.2),
            body(36, (8, 13), (15, 9.5), (18, 4, -4.5), (15, -10.5), (7, -14), 1.5, 2.0), body(86, (5.5, 8.5), (10.5, 6), (13, 3, -3.5), (10.5, -7), (5, -9.5), 1.2, 1.5), body(112, (3, 4.5), (6, 3), (8, 1.4, -2), (6, -4), (3, -5.5), 0.8, 0.9)]
    s.plated(cut(hull, (-70, -64, 62, 66)), PAINTS, size=(7.5, 4.6), gap=0.22, height=(0.12, 0.65), window=0.26, greeble=0.04, stripe=stripe((-70, -64), (62, 66)), bands={4: 0.5}, **KIT)
    start, solid = len(s.quads), len(s.solid)
    # An array on each side, held out on three arms. It is flat, a street long, and full of small squares
    for x in (-34, 0, 34):
        P.fairing(s, (x, 16, 3), (x, 33, 5), (6.0, 4.4), HULL, 0.30)
    face = [[V(x, y, z) for y, z in ((34, 5 + t), (37.4, 5 + t * 0.86), (38.8, 5), (37.4, 5 - t * 0.86), (34, 5 - t), (32.6, 5))] for x, t in ((-56, 8.0), (-50, 11.5), (48, 11.5), (56, 7.0))]
    s.plated(face, [(4, PALE), (1, HULL)], UNDER, size=(8, 4), gap=0.18, height=(0.1, 0.3), greeble=0.0, dressing=GUTS, window=0, lamp=LAMPS)
    for a in range(20):
        for q, turn in ((1, 1), (-1, -1)):
            lean = np.degrees(np.arctan2(1.9, 9.9)) * turn
            s.block((-45.6 + a * 4.8, 38.35, 5 + q * 5.0), (1.9, 0.22, 3.6), TINT, spin((1, 0, 0), lean))
            s.block((-45.6 + a * 4.8, 38.50, 5 + q * 5.0), (1.5, 0.10, 0.10), Paint("49b8ff", 0, 0.4, 0.5), spin((1, 0, 0), lean))
    for x, y, z, up in ((72, 10, 7.4, 1), (-46, 15.5, 12.8, 1), (50, 13, -10, -1), (-60, 16, -13.5, -1)):
        turret(s, (x, y, z), (0, 0.45, up), (0.6, 1, 0), 0.72)
    for x, z in ((90, 1), (20, 1), (-78, 1), (70, -1), (0, -1), (-90, -1)):
        w = float(np.interp(x, (-104, -84, 36, 86, 112), (18, 20, 16.5, 11.5, 7)))
        ball(s, (x, w, 8.0 * z * (0.6 if x > 60 else 1.1)), (0, 0.7, z), (0.6, 0.6, 0.3 * z))
    engine(s, (-103.6, 11, 1.5), 7.4, 18)
    lights(s, -6, 39.2, 5)
    P.jets(s, (100, 9.4, 0.5), (0, 1, 0), 4.5, GUTS[1])
    P.jets(s, (-96, 20, 0.5), (0, 1, 0), 4.5, GUTS[1])
    s.mirrored(start, solid)
    engine(s, (-103.6, 0, -6.5), 6.2, 15)
    battery(s, (58, 0, 10.8), (0, 0, 1), (1, 0, 0), 2, 0.46)
    battery(s, (34, 0, 13.2), (0, 0, 1), (1, 0, 0), 2, 0.46)
    battery(s, (40, 0, -14.4), (0, 0, -1), (1, 0, 0), 2, 0.46)
    P.tubes(s, (111, 0, -0.6), (1, 0, 0), 2, 1, 0.42)
    # The house, and then the deck at the back
    P.tower(s, [(-44, 18, 12.5, 13, 21, 2.5), (-34, 8, 9, 20.5, 27, 2)], [(3, HULL), (2, PALE)], dict(KIT, window=0.45, greeble=0.06, height=(0.08, 0.4), gap=0.15), (5, 3.2))
    command(s, 8, 27, 0.40, KIT)
    s.turned((-26, 0, 27), (0, 0, 1), [(0, 6.2), (1.2, 6.2), (1.6, 5.0), (4.6, 5.6), (8.2, 4.4), (10.2, 2.2), (10.8, 0)], [STEEL, DARK, PALE, PALE, PALE, PALE], sides=40)
    mast(s, -12, 27, 26)
    P.hangar(s, (-46, 0, 18.4), (-1, 0, 0), 17, 7.5, 15, hull=PALE)
    s.block((-69, 0, 16.2), (21, 13, 0.5), DARK)
    for k in range(9):
        for side in (-1, 1):
            s.block((-50 - k * 4.7, side * 12.3, 16.85), (0.6, 0.25, 0.14), P.AMBER if k % 2 else P.COOL)
    for side in (-1, 1):
        s.block((-69, side * 3.4, 16.78), (18, 0.16, 0.05), P.YELLOW)
        name(s, "OTTER", (80, side * 14.4, 0), side, 4.2, 10)
    W.corners(s, (92, -94), 3.6, ways=((1, 0.42), (1, -0.42)), paint=PALE)
    W.soot(s, 0.4)
    W.campaign(s, 94, 1.9, 0.6, holes=1, under=UNDER)
    return s


def marten():
    """391 metres. A frigate that hunts: one beam cannon, torpedoes, and two engine blocks as long as the rest of the ship."""
    s = ship(95, 2, 9)
    hull = [body(-120, (12, 20), (23, 15), (27, 5, -6), (22, -16), (11, -21), 2.0, 2.8), body(-80, (14, 24), (26, 18), (31, 6, -7), (26, -19), (13, -25), 2.0, 3.0), body(20, (13, 22), (25, 17), (29, 6, -7), (24, -18), (12, -23), 2.0, 3.0),
            body(110, (10, 16), (19, 12), (23, 4.5, -5.5), (19, -13.5), (9, -18), 1.8, 2.4), body(172, (6, 9), (11, 7), (14, 3, -3.6), (11, -8), (5.5, -11), 1.3, 1.6), body(196, (3.5, 5), (6.5, 3.6), (9, 1.6, -2.2), (7, -4.5), (3.5, -6.5), 0.9, 1.0)]
    s.plated(cut(hull, (-60, -52, 134, 139)), PAINTS, size=(10.5, 6.2), gap=0.28, height=(0.15, 0.85), window=0.28, greeble=0.04, stripe=stripe((-60, -52), (134, 139)), bands={4: 0.6}, **KIT)
    P.emitter(s, (142, 0, -16), (0.82, 0, -0.57), 0.60, HULL)
    s.plated([cham(x, w, h, 2.4, z=z) for x, w, h, z in ((78, 7, 3, -21), (92, 11, 6, -21.5), (126, 11.5, 6.4, -18.5), (136, 9, 5, -16))], PAINTS, size=(8, 5), gap=0.24, height=(0.12, 0.6), greeble=0.12, **KIT)
    start, solid = len(s.quads), len(s.solid)
    # The engine blocks, out on either side and a long way back
    pod = lambda x, w, h: cham(x, w, h, min(w, h) * 0.42, y=52, z=-2)
    s.plated(cut([pod(-164, 11, 12), pod(-150, 14, 15), pod(-60, 14, 15), pod(-14, 11, 11.5), pod(6, 6, 6)], (-34, -28)), PAINTS, size=(10, 6), gap=0.28, height=(0.15, 0.8), window=0.12, greeble=0.05, stripe=stripe((-34, -28)), **KIT)
    for x, r in ((-112, (20, 17)), (-48, (15, 12))):
        P.fairing(s, (x, 24, 0), (x - 4, 42, -2), r, HULL, 0.26)
        for z in (-5, 5):
            s.tube([(x + r[0] * 0.5, 27, z), (x + r[1] * 0.4, 41, z - 2)], 1.0, GUTS[1], sides=8)
    engine(s, (-163, 52, -2), 12.4, 30)
    P.tubes(s, (7, 52, -2), (1, 0, 0), 2, 1, 0.50)
    turret(s, (-30, 52, 11), (0, 0, 1), (1, 0.3, 0), 1.0)
    turret(s, (-96, 52, 13), (0, 0, 1), (-0.3, 1, 0), 1.0)
    turret(s, (-62, 52, -17), (0, 0, -1), (0.4, 1, 0), 1.0)
    turret(s, (120, 16, 12), (0, 0.45, 1), (1, 0.6, 0), 0.9)
    turret(s, (30, 21, -18), (0, 0.45, -1), (1, 0.6, 0), 0.9)
    for x, y, z, up in ((150, 13, 8, 1), (70, 23, 13, 1), (0, 27, 14, 1), (-140, 64, 8, 1), (-20, 62, 6, 1), (100, 20, -12, -1), (-10, 26, -15, -1), (-150, 64, -10, -1)):
        ball(s, (x, y, z), (0, 0.7, up), (0.6, 0.6, 0.3 * up))
    lights(s, -80, 66.6, -2)
    P.jets(s, (176, 14, 0), (0, 1, 0), 7, GUTS[1])
    P.jets(s, (-154, 65, -2), (0, 1, 0), 7, GUTS[1])
    s.mirrored(start, solid)
    for y in (-11, 11):
        engine(s, (-119, y, 0), 9.4, 24)
    battery(s, (92, 0, 17.6), (0, 0, 1), (1, 0, 0), 3, 0.62)
    battery(s, (58, 0, 20.4), (0, 0, 1), (1, 0, 0), 3, 0.62)
    battery(s, (-94, 0, 24), (0, 0, 1), (-1, 0, 0), 3, 0.62)
    battery(s, (40, 0, -23.6), (0, 0, -1), (1, 0, 0), 3, 0.62)
    P.tower(s, [(-74, 34, 17, 21, 33, 3.5), (-60, 16, 12, 32, 42, 3)], [(3, HULL), (2, PALE)], dict(KIT, window=0.46, greeble=0.06, height=(0.1, 0.6), gap=0.2), (7, 4.2))
    command(s, 14, 42, 0.56, KIT)
    mast(s, -42, 42, 42)
    for side in (1, -1):
        dish(s, (-58, side * 7, 44), (0.3, side * 0.7, 0.6), 5)
        name(s, "MARTEN", (-76, side * 67.0, -2), side, 7.0, 21)
    W.corners(s, (150, -106), 5.5, ways=((1, 0.42), (1, -0.42)), paint=PALE)
    W.soot(s, 0.45)
    W.campaign(s, 95, 2.8, 0.7, holes=2, slashes=1, under=UNDER)
    return s


# ---- Nobody's navy ---------------------------------------------------------------------------------------------------

def round_(x, wide, tall, z=0.0, n=20, power=2.5):
    a = (np.arange(n) + 0.5) / n * 2 * np.pi
    c, s = np.sin(a), np.cos(a)
    r = (np.abs(c) ** power + np.abs(s) ** power) ** (-1 / power)
    return [V(x, p * q * wide, z + o * q * tall) for p, o, q in zip(c, s, r)]


def halcyon():
    """310 metres. A liner: nine decks of windows, a promenade under glass, and a swimming pool that has to be drained before every jump."""
    s = ship(96, 2, 4)
    white = [(6, SNOW), (2, SNOW2)]
    kit = dict(under=SNOW2, dressing=GUTS, lamp=LAMPS)
    hull = [round_(-128, 15, 14), round_(-112, 22, 20), round_(-70, 27, 23), round_(40, 27, 22), round_(96, 22, 17, -1), round_(130, 14, 10, -3), round_(146, 6, 4, -5)]
    s.plated(cut(hull, (-96, -90)), white, size=(9, 5), gap=0.10, height=(0.04, 0.16), window=0.72, greeble=0.0, stripe=lambda m, n: SEA if -96 < m[0] < -90 or m[2] < -14 else None, **kit)
    # The promenade: one long roof of glass, with the trees under it lit from below
    P.cabin(s, [round_(x, w, h, z, 14, 2.2) for x, w, h, z in ((96, 5, 2, 15), (84, 11, 6, 17), (30, 13, 8, 20), (-40, 13, 8, 20.5), (-58, 9, 4, 20))], SNOW2, r=0.35, glass=Paint("1d3a44", 0.8, 0.10, 0.10))
    for k in range(15):
        s.turned((-34 + k * 8, 0, 26.8 - abs(k - 7) * 0.12), (0, 0, 1), [(0, 1.0), (0.4, 0.8), (0.6, 0)], P.WARM, sides=12)
    # Where the captain stands, and everybody waves
    P.tower(s, [(66, 104, 12, 13, 21, 3)], white, dict(kit, window=0.7, greeble=0.0, height=(0.04, 0.14), gap=0.1), (6, 3.6))
    P.windows(s, [(74, -11), (100, -10), (106, -5), (106, 5), (100, 10), (74, 11)], 18.6, P.WARM, tall=2.2, depth=0.4)
    start, solid = len(s.quads), len(s.solid)
    # Two long galleries at the sides, and the boats under them
    s.plated([cham(x, w, h, 1.8, y=29, z=3) for x, w, h in ((-84, 2, 3), (-76, 4, 6.5), (52, 4, 6.5), (64, 2, 3))], white, size=(8, 4.4), gap=0.10, height=(0.04, 0.14), window=0.85, greeble=0.0, **kit)
    for k in range(8):
        P.capsule(s, (-66 + k * 15, 29.5, -7.4), (1, 0, 0), 2.1, 9.6, OCHRE, sides=18, band=SNOW)
        for q in (-3, 3):
            s.tube([(-66 + k * 15 + q, 28.6, -3.4), (-66 + k * 15 + q, 29.5, -5.6)], 0.25, STEEL, sides=6)
    # Every cabin has one
    skin = [(-128, 15, 14, 0), (-112, 22, 20, 0), (-70, 27, 23, 0), (40, 27, 22, 0), (96, 22, 17, -1), (130, 14, 10, -3)]
    xs, ws, hs, zs = (np.array(c, float) for c in zip(*skin))
    for z in (12.0, 15.4, -10.8):
        for x in np.arange(-98, 100, 3.1):
            if s.rng.random() < 0.08 or (z > 12 and 62 < x):
                continue
            w, h, m = np.interp(x, xs, ws), np.interp(x, xs, hs), np.interp(x, xs, zs)
            up = (z - m) / h
            y = w * max(1e-3, 1 - abs(up) ** 2.5) ** (1 / 2.5)
            out = unit(V(0, (y / w) ** 1.5 / w, np.sign(up) * abs(up) ** 1.5 / h))
            rot = np.stack([V(1, 0, 0), np.cross(out, V(1, 0, 0)), out], 1)
            s.block(V(x, y, z) + out * 0.9, (1.25, 0.95, 0.15), TINT, rot)
            if s.rng.random() < 0.72:
                s.block(V(x, y, z) + out * 1.0, (0.95, 0.68, 0.15), LAMPS[int(s.rng.integers(3))], rot)
    for z in (-0.4, 3.0, 6.4):
        s.block((-12, 33.1, z), (62, 0.22, 1.15), TINT)
        for x in np.arange(-72, 49, 2.6):
            if s.rng.random() < 0.75:
                s.block((x, 33.3, z), (0.95, 0.15, 0.78), LAMPS[int(s.rng.integers(3))])
    for x in (-98, -116):
        P.fairing(s, (x, 16, 0), (x - 4, 37, 0), (8.5, 7), SEA, 0.34)
    s.plated([cham(x, w, h, 3, y=42, z=0) for x, w, h in ((-146, 7, 7), (-134, 9, 9), (-102, 8, 8), (-86, 4, 4))], [(4, SNOW), (1, SEA)], size=(7, 4.4), gap=0.12, height=(0.05, 0.2), window=0, greeble=0.03, **kit)
    engine(s, (-145.6, 42, 0), 7.6, 16)
    lights(s, -110, 51.3, 0)
    P.jets(s, (118, 17, -2), (0, 1, 0), 6, SNOW2)
    P.jets(s, (-120, 51, 0), (0, 1, 0), 6, SNOW2)
    s.mirrored(start, solid)
    for z in (-7, 6):
        engine(s, (-127.6, 0, z), 5.4, 12)
    # A name that wants to be read, for once
    for side in (1, -1):
        way = unit(V(1, -0.09 * side, 0)) * side
        rot = np.stack([way, np.cross(V(0, 0, 1), way), V(0, 0, 1)], 1)
        s.block((82, side * 24.9, 1.6), (15, 0.7, 3.8), SNOW, rot, taper=(0.97, 1))
        s.lettering("HALCYON", V(82, side * 24.9, 1.6) + rot[:, 1] * 0.7, way, V(0, 0, 1), 5.0, SEA, lift=0.12)
    aerial(s, (60, 0, 22), (-0.2, 0, 1), 16, SNOW2)
    return s


def bowser():
    """212 metres. A tanker: five balls of reaction mass in a cage, a cab at one end, and everybody stays well away from it."""
    s = small(97)
    s.tile = 14.0
    kit = fine((6, 3.6), window=0.0, greeble=0.06)
    yellow = [(4, OCHRE), (1, DARK)]
    P.truss(s, -74, 72, 6.0, 6.0, 16, 0.75)
    s.wallbox((0, 0, 0), (74, 7, 7))
    for k in range(5):
        x = -58 + k * 29
        for side in (-1, 1):
            y = side * 19.5
            arc = [(-12.6 * np.cos(a), 12.6 * np.sin(a)) for a in np.linspace(0, np.pi, 17)]
            s.turned((x, y, 0), (1, 0, 0), arc, [TANK if q not in (7, 8) else OCHRE for q in range(16)], sides=40)
            s.bump([[V(x + a, y + b * np.cos(t), b * np.sin(t)) for t in np.arange(10) / 10 * 2 * np.pi] for a, b in ((-12.5, 1.5), (-8, 9.8), (0, 12.6), (8, 9.8), (12.5, 1.5))])
            for a in (-0.9, 0.9):
                s.turned((x, y, 0), (a, 0, 0.45), [(-0.5, 12.65), (-0.5, 13.0), (0.5, 13.0), (0.5, 12.65)], STEEL, sides=44)
            s.tube([(x, side * 6, 0), (x, side * 8.4, 0)], 2.2, STEEL, sides=14)
            s.tube([(x - 6, side * 5.5, 5.5), (x - 6, side * 8, 6.5), (x - 4, side * 12, 11.4)], 0.5, GUTS[1], sides=8)
            s.block((x, y + side * 12.9, 0), (0.6, 0.15, 0.6), P.RED)
    s.plated([cham(x, w, h, 2.4, z=1) for x, w, h in ((70, 9, 7), (76, 11, 9), (92, 10.5, 8.5), (101, 7, 5.5))], yellow, **{**kit, "window": 0.30})
    P.windows(s, [(84, -9), (100, -6.4), (103, -3), (103, 3), (100, 6.4), (84, 9)], 6.6, P.WARM, tall=1.9, depth=0.3)
    s.plated([cham(x, w, h, 3, z=0) for x, w, h in ((-98, 12, 12), (-92, 15, 15), (-78, 14, 14), (-72, 9, 9))], yellow, **{**kit, "greeble": 0.14})
    for y, z in ((-7.4, 5), (7.4, 5), (0, -7)):
        engine(s, (-97.6, y, z), 5.0, 12)
    lights(s, -84, 15.5, 0)
    for side in (1, -1):
        P.jets(s, (97, side * 9.2, 1), (0, side, 0), 4, GUTS[1])
        P.jets(s, (-88, side * 15, 0), (0, side, 0), 4, GUTS[1])
    aerial(s, (88, 4, 9), (0, 0, 1), 12)
    for side in (1, -1):
        s.lettering("BOWSER 4", (86, side * 11.3, -2.2), (side, 0, 0), (0, 0, 1), 2.8, WHITE, lift=0.1)
    W.soot(s, 0.5)
    W.campaign(s, 97, 1.0, 0.7, under=UNDER)
    return s


ALL = {"Kestrel": lambda: kestrel().save("Kestrel", reach=7, rays=56), "Shrike": lambda: shrike().save("Shrike", reach=8, rays=56), "Goshawk": lambda: goshawk().save("Goshawk", reach=10, rays=56),
       "Otter": lambda: otter().save("Otter", reach=20, rays=48), "Marten": lambda: marten().save("Marten", reach=30, rays=48),
       "Halcyon": lambda: halcyon().save("Halcyon", reach=26, rays=48), "Bowser": lambda: bowser().save("Bowser", reach=18, rays=48)}
