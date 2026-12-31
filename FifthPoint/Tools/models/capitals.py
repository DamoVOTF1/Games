"""The rest of the fleet that is too big to land anywhere: a light cruiser, a destroyer and a dreadnought.

They share the Warthog's guns, engines and paint, and get bigger the way hers does not: windows, hatches and handrails stay the size
they are on every ship, so the more of them there are, the larger it must be.
"""
import numpy as np

import parts as P
import wear as W
from parts import body, cut
from shipkit import Ship, V, unit
from warthog import DARK, GUTS, HULL, LAMPS, PALE, RUST, STEEL, UNDER, WHITE, aerial, ball, battery, dish, engine, turret

# Close to each other, because from this far off a patchwork looks small
PLAIN = P.Paint("90989b", 0.18, 0.52, vary=0.035)
SHADE = P.Paint("828a8e", 0.20, 0.53, vary=0.035)
LIGHT = P.Paint("9da4a5", 0.16, 0.51, vary=0.03)
PAINTS = [(3, SHADE), (6, PLAIN), (2, LIGHT)]
KIT = dict(under=UNDER, dressing=GUTS, lamp=LAMPS)


def ship(seed, rows=3, bits=9):
    s = Ship(seed)
    s.most_rows, s.most_bits = rows, bits
    return s


def bands(*places):
    """Stripes of orange between pairs of places along the hull."""
    return lambda m, n: RUST if any(a < m[0] < b for a, b in places) else None


def boat(s, sections, stripes, size, height, gap, window, **more):
    s.plated(cut(sections, [x for pair in stripes for x in pair]), PAINTS, size=size, height=height, gap=gap, window=window, greeble=0.035, stripe=bands(*stripes), bands={3: 0.35, 4: 0.9, 5: 0.35}, **KIT, **more)


def box(s, x0, x1, wide, low, high, c, paints=PAINTS, y=0.0, **more):
    s.plated([[p + V(0, y, 0) for p in P.cham(x, wide, (high - low) / 2, c, z=(low + high) / 2)] for x in (x0, x1)], paints, **{**KIT, **more})


def name(s, text, at, side, tall, wide, along=(1, 0, 0)):
    way = unit(V(*along)) * side
    up = V(0, 0, 1)
    out = unit(np.cross(up, way))
    s.block(at, (wide, tall * 0.10, tall * 0.68), DARK, np.stack([way, out, up], 1))
    s.lettering(text, V(*at) + out * tall * 0.10, way, up, tall, WHITE, lift=0.12)


def command(s, x, z, size, kit):
    """A bridge like the Warthog's: wider at the top, with glass all the way round. x is its front."""
    m = lambda a: a * size
    tier = lambda d, rows: Ship.section(x + m(d), [(m(a), z + m(b)) for a, b in rows])
    s.plated([tier(-68, [(12, 24), (18, 19), (17, 0)]), tier(-58, [(15, 30), (23, 24), (20, 0)]), tier(-16, [(15, 31), (24, 25), (20, 0)]), tier(0, [(11, 27), (18, 23), (15, 0)])], [(3, PALE), (1, HULL)], size=(7, 4.5), gap=0.2, height=(0.08, 0.5), window=0.4, greeble=0.08, **kit)
    for h, grow, paint in ((20.6, 0.8, P.WARM), (15.4, -0.4, LAMPS[2])):
        P.windows(s, [(x - m(54), -m(22.4 + grow)), (x - m(16), -m(23.4 + grow)), (x + m(0.6 + grow), -m(17)), (x + m(0.6 + grow), m(17)), (x - m(16), m(23.4 + grow)), (x - m(54), m(22.4 + grow))], z + m(h), paint, tall=2.3 * max(1, size * 0.8), depth=0.5 * size)
    for side in (-1, 1):
        s.block((x - m(32), side * m(32), z + m(14)), (m(5.5), m(11), m(2.2)), HULL, taper=(0.9, 1.0))
        s.block((x - m(32), side * m(44), z + m(15)), (m(6.5), m(4), m(4)), PALE, taper=(0.85, 0.85))
        dish(s, (x - m(92), side * m(20), z + m(8)), (0.4, side * 0.7, 0.6), m(8))
    s.wallbox((x - m(32), 0, z + m(14)), (m(36), m(48), m(16)))


def mast(s, x, z, tall):
    s.block((x, 0, z + tall * 0.12), (tall * 0.09, tall * 0.06, tall * 0.14), DARK, taper=(0.6, 0.6))
    s.tube([(x, 0, z + tall * 0.2), (x - tall * 0.05, 0, z + tall)], [tall * 0.022, tall * 0.008], STEEL, sides=8)
    for h, w in ((0.42, 0.20), (0.58, 0.15), (0.74, 0.10)):
        s.block((x - tall * 0.02, 0, z + tall * h), (tall * 0.008, tall * w, tall * 0.008), STEEL)
        for y in (-1, 1):
            s.block((x - tall * 0.02, y * tall * w, z + tall * (h + 0.02)), (tall * 0.007, tall * 0.007, tall * 0.025), PALE)
    s.block((x + tall * 0.03, 0, z + tall * 0.33), (tall * 0.012, tall * 0.13, tall * 0.055), DARK)
    s.block((x - tall * 0.05, 0, z + tall), (0.7, 0.7, 0.7), P.PORT)


def big_gun(s, at, up, way, size, barrels=3):
    battery(s, at, up, way, barrels, size)
    a = V(*at) + unit(V(*up)) * 6.5 * size
    s.wallbox(a, V(17, 15, 8) * size)


def domes(s, places, r):
    for x, y, z in places:
        s.turned((x, y, z), (0, 0, 1), [(-r * 0.4, r), (r * 0.4, r), (r * 0.9, r * 0.8), (r * 1.25, r * 0.4), (r * 1.35, 0)], PALE, sides=26)


# ---- Light cruiser ---------------------------------------------------------------------------------------------------

def stoat():
    """460 metres. A bow with the bridge on it, an engine room, and a frame between them with whatever the job needs clamped to it."""
    s = ship(41, 3, 11)
    fore = [body(66, (22, 30), (41, 22), (48, 9, -10), (39, -25), (18, -31), 4, 5), body(130, (22, 31), (41, 23), (49, 9, -10), (39, -25), (18, -31), 4, 5),
            body(196, (17, 24), (32, 17), (38, 8, -9), (29, -20), (14, -25), 4, 5), body(222, (12, 17), (24, 12), (29, 7, -8), (22, -15), (11, -19), 4, 5)]
    boat(s, fore, [(148, 158)], (9, 5.5), (0.15, 0.8), 0.28, 0.32)
    aft = [body(-196, (25, 27), (43, 20), (50, 9, -10), (42, -25), (20, -30), 4, 5), body(-170, (27, 30), (46, 22), (53, 9, -10), (44, -27), (21, -33), 4, 5), body(-94, (24, 28), (42, 21), (48, 9, -10), (40, -25), (19, -30), 4, 5)]
    boat(s, aft, [(-124, -114)], (9, 5.5), (0.15, 0.8), 0.28, 0.24)
    P.tubes(s, (224, 0, 1), (1, 0, 0), 2, 1, 0.9)
    P.emitter(s, (172, 0, -24), (0.72, 0, -0.69), 0.55, HULL)
    # The frame
    s.plated([P.cham(x, 11, 11, 4) for x in (-96, 68)], [(2, DARK), (1, HULL)], size=(8, 5), window=0.12, greeble=0.35, first=False, last=False, **KIT)
    P.truss(s, -96, 68, 17, 17, 9, 0.9)
    # What is clamped to it: two of everything, one on each side, and guns above and below
    start, solid = len(s.quads), len(s.solid)
    for x, kind in ((-66, "stores"), (-14, "torpedoes"), (38, "guns")):
        box(s, x - 22, x + 22, 13, -14, 14, 4, y=35, size=(8, 5), window=0.10 if kind != "stores" else 0.0, greeble=0.12, height=(0.1, 0.6), stripe=lambda m, n, x=x: RUST if x + 13 < m[0] < x + 18 else None)
        for q in (-13, 13):
            s.block((x + q, 20, 0), (2.4, 5, 3.4), P.YELLOW)
            s.block((x + q, 35, 15), (2.0, 11, 1.2), STEEL)
            s.block((x + q, 35, -15), (2.0, 11, 1.2), STEEL)
        if kind == "torpedoes":
            P.tubes(s, (x + 23, 35, 0), (1, 0, 0), 1, 2, 0.85)
        if kind == "guns":
            turret(s, (x, 35, 14), (0, 0, 1), (1, 0.3, 0), 1.5)
            turret(s, (x, 35, -14), (0, 0, -1), (1, 0.3, 0), 1.5)
        if kind == "stores":
            for z in (20, -20):
                P.tank(s, (x - 18, 35, z), (x + 18, 35, z), 5.0, PALE, RUST)
    turret(s, (100, 33, 28), (0, 0.4, 1), (1, 0.4, 0), 1.1)
    turret(s, (-140, 36, 27), (0, 0.4, 1), (-0.4, 1, 0), 1.1)
    turret(s, (-140, 34, -30), (0, 0.4, -1), (-0.4, 1, 0), 1.1)
    for x, y, z, up in ((190, 25, 21, 1), (150, 34, 24, 1), (70, 34, 26, 1), (-104, 34, 25, 1), (-186, 37, 23, 1), (150, 32, -23, -1), (84, 34, -28, -1), (-176, 38, -28, -1)):
        ball(s, (x, y, z), (0, 0.5, up), (0.6, 1, 0.3 * up))
    engine(s, (-194, 29, -2), 15, 36)
    s.mirrored(start, solid)
    engine(s, (-194, 0, -2), 13, 32)
    for side in (1, -1):
        name(s, "STOAT", (102, side * 48.6, -0.5), side, 10, 22)
        for x, number in ((-66, "4"), (-14, "5"), (38, "6")):
            s.block((x - 5, side * 48.2, 0), (7, 0.9, 9), DARK)
            s.lettering(number, (x - 5, side * 49.1, 0), (side, 0, 0), (0, 0, 1), 13, WHITE, lift=0.12)
    big_gun(s, (168, 0, 28), (0, 0, 1), (1, 0, 0), 0.62)
    big_gun(s, (-150, 0, 30), (0, 0, 1), (-1, 0, 0), 0.62)
    big_gun(s, (-14, 0, 17), (0, 0, 1), (1, 0, 0), 0.55, 2)
    big_gun(s, (-14, 0, -17), (0, 0, -1), (1, 0, 0), 0.55, 2)
    P.tower(s, [(70, 134, 21, 27, 41, 4)], [(3, HULL), (2, PALE)], dict(KIT, window=0.5, greeble=0.1), (7, 4))
    command(s, 128, 41, 0.62, KIT)
    mast(s, 80, 42, 46)
    aerial(s, (206, 10, 21), (0.2, 0.2, 1), 14)
    s.block((226, 0, 9), (0.8, 0.8, 0.6), P.COOL)
    W.corners(s, (186, -178), 7, ways=((1, 0.42), (1, -0.42)), paint=PALE)
    W.corners(s, (186, -178), 7, ways=((0.42, 1), (0.42, -1)), paint=PALE)
    W.soot(s, 0.45)
    W.campaign(s, 71, 3.2, 0.7, holes=3, slashes=1, under=UNDER)
    return s


# ---- Destroyer -------------------------------------------------------------------------------------------------------

def bison():
    """1,900 metres. Two hulls side by side, with the launch bays between them where nobody can shoot at the doors."""
    s = ship(43, 3, 9)
    big = dict(size=(36, 21), height=(0.4, 2.0), gap=0.7, window=0.30)
    # The middle: engines at the back, the bays at the front
    core = [body(-842, (150, 92), (240, 66), (268, 26, -30), (222, -78), (120, -100), 15, 20), body(-760, (160, 100), (252, 72), (282, 28, -32), (232, -84), (124, -108), 15, 20),
            body(-420, (150, 104), (226, 78), (252, 28, -32), (208, -86), (110, -112), 15, 20), body(40, (120, 100), (158, 80), (170, 28, -32), (150, -80), (90, -104), 15, 20), body(180, (92, 80), (120, 64), (130, 24, -28), (112, -62), (70, -80), 15, 20)]
    boat(s, core, [(-640, -600)], **big)
    start, solid = len(s.quads), len(s.solid)
    # One hull, and then its mirror
    prong = [body(-470, (40, 104), (76, 78), (92, 26, -30), (74, -84), (36, -108), 14, 18, 214), body(-120, (46, 124), (88, 92), (106, 28, -34), (86, -100), (42, -128), 14, 18, 220),
             body(340, (44, 118), (84, 88), (102, 28, -34), (82, -96), (40, -122), 14, 18, 220), body(700, (34, 92), (66, 68), (80, 24, -28), (64, -76), (32, -96), 14, 18, 212),
             body(880, (24, 62), (46, 46), (57, 20, -22), (46, -52), (23, -64), 14, 18, 204), body(918, (18, 46), (36, 33), (45, 18, -19), (36, -38), (18, -48), 14, 18, 202)]
    boat(s, prong, [(470, 505)], **big)
    # Side armour, standing off the outside
    for x0, x1, wide in ((-60, 280, 328), (380, 640, 306)):
        slab = [[V(x, y, z) for y, z in ((o - 14, a), (o + 6, a - 7), (o + 18, a - 34), (o + 18, b + 30), (o + 4, b), (o - 18, b))] for x, o, a, b in ((x0, wide - 4, 62, -62), (x0 + 24, wide, 72, -70), (x1 - 40, wide - 6, 68, -66), (x1, wide - 22, 50, -50))]
        s.plated(slab, PAINTS, UNDER, size=(34, 20), gap=0.9, height=(0.6, 2.6), greeble=0.03, dressing=GUTS, window=0.10, lamp=LAMPS)
    # Beam cannons: one in each bow, two along each side
    P.emitter(s, (846, 206, 40), (0.80, 0.22, 0.56), 1.15, HULL)
    P.emitter(s, (690, 268, -52), (0.42, 0.72, -0.55), 1.15, HULL)
    P.emitter(s, (-200, 312, -56), (0.10, 0.84, -0.53), 1.25, HULL)
    P.tubes(s, (922, 202, 0), (1, 0, 0), 4, 3, 1.05)
    # Guns
    for x, z, y, way in ((620, 96, 213, 1), (480, 107, 216, 1), (180, 120, 220, 1), (-20, 122, 220, 1)):
        big_gun(s, (x, y, z), (0, 0, 1), (way, 0, 0), 1.45)
    for x, z in ((560, -106), (240, -124), (0, -126)):
        big_gun(s, (x, 216, z), (0, 0, -1), (1, 0, 0), 1.45)
    big_gun(s, (-560, 160, 100), (0, 0, 1), (-1, 0.3, 0), 1.45)
    for x, y, z, up in ((760, 262, 58, 1), (400, 292, 84, 1), (300, 296, 86, 1), (80, 302, 90, 1), (-280, 296, 86, 1), (-380, 292, 82, 1), (-700, 232, 82, 1), (400, 284, -92, -1), (120, 296, -98, -1), (-300, 288, -94, -1), (-620, 220, -90, -1)):
        turret(s, (x, y, z), (0, 0.45, up), (0.5, 1, 0), 2.1)
    for k in range(10):
        x = -430 + k * 125
        ball(s, (x, 312 - max(0, x - 500) * 0.12, 60), (0, 0.8, 0.6), (0.3, 0.4, 1))
    for x, y, tall in ((820, 214, 60), (-820, 200, 80), (420, 250, 44)):
        aerial(s, (x, y, 60), (0, 0.15, 1), tall)
    engine(s, (-838, 78, 30), 40, 108)
    engine(s, (-838, 78, -52), 34, 96)
    engine(s, (-838, 178, -4), 46, 112)
    # Lights to land by, down the inside
    for k in range(20):
        s.block((330 + k * 26, 118 + max(0, k - 14) * 4, 0), (3.2, 1.0, 0.8), P.AMBER if k % 2 else P.COOL)
    s.mirrored(start, solid)
    # The bays: two decks of them, opening forwards between the hulls
    P.hangar(s, (300, 0, 42), (1, 0, 0), 176, 44, 118, hull=PALE)
    P.hangar(s, (300, 0, -34), (1, 0, 0), 176, 44, 118, hull=PALE)
    # What ties the bows together
    for x, z in ((430, 74), (430, -78), (610, 58), (610, -62)):
        for q in (-9, 9):
            s.tube([(x + q, -140, z), (x + q, 140, z)], 4.2, STEEL, sides=12)
        for k in range(12):
            y = -132 + k * 24
            s.tube([(x - 9, y, z), (x + 9, y + 24 if y < 120 else y, z)], 1.4, GUTS[1], sides=6)
        s.wallbox((x, 0, z), (14, 140, 5))
    # Decks up to the bridge
    P.tower(s, [(-720, 60, 118, 90, 140, 16), (-560, -20, 84, 136, 186, 14), (-440, -90, 58, 182, 232, 12)], PAINTS, dict(KIT, window=0.42, greeble=0.05, height=(0.2, 1.4), gap=0.5), (26, 13))
    command(s, -110, 232, 1.55, KIT)
    mast(s, -270, 232, 210)
    mast(s, -500, 186, 130)
    domes(s, [(-620, y, 146) for y in (-60, 60)] + [(-660, 0, 148)], 24)
    for y in (-60, 60):
        big_gun(s, (-10, y, 140), (0, 0, 1), (1, 0, 0), 1.2)
    P.emitter(s, (-560, 0, -108), (0.25, 0, -0.97), 1.3, HULL)
    s.armour([V(-842, y, z) for y, z in ((-230, 66), (230, 66), (212, -78), (-212, -78))], V(-1, 0, 0), [(1, DARK), (1, UNDER)], (26, 20), 0.8, (0.4, 2.6), 0.4, GUTS)
    for side in (1, -1):
        name(s, "BISON", (110, side * 349, 2), side, 44, 78)
        name(s, "UTA", (-690, side * 284, 0), side, 34, 44)
    W.corners(s, (800, -760), 19, ways=((1, 0.42), (1, -0.42)), paint=PALE)
    W.corners(s, (800, -760), 19, ways=((0.42, 1), (0.42, -1)), paint=PALE)
    W.soot(s, 0.45)
    W.campaign(s, 72, 9, 0.8, holes=5, slashes=1, under=UNDER)
    return s


# ---- Dreadnought -----------------------------------------------------------------------------------------------------

def mammoth():
    """3,200 metres. Three fortresses one behind the other, joined by open frames wide enough to berth a light cruiser in."""
    s = ship(47, 3, 9)
    huge = dict(size=(66, 38), height=(0.8, 3.4), gap=1.1, window=0.34)
    bow = [body(470, (150, 214), (236, 160), (276, 46, -52), (230, -158), (110, -214), 26, 34), body(560, (156, 226), (250, 168), (292, 48, -54), (244, -168), (118, -228), 26, 34),
           body(1080, (126, 178), (204, 132), (240, 42, -46), (198, -134), (96, -182), 26, 34), body(1430, (82, 112), (136, 82), (164, 34, -36), (134, -86), (64, -116), 26, 34), body(1572, (56, 70), (98, 52), (120, 28, -30), (98, -56), (46, -74), 26, 34)]
    boat(s, bow, [(1000, 1056)], **huge)
    middle = [body(-560, (184, 246), (296, 184), (344, 52, -58), (288, -190), (138, -262), 28, 38), body(-470, (196, 262), (316, 196), (366, 54, -60), (306, -204), (146, -280), 28, 38),
              body(140, (196, 262), (316, 196), (366, 54, -60), (306, -204), (146, -280), 28, 38), body(230, (184, 246), (296, 184), (344, 52, -58), (288, -190), (138, -262), 28, 38)]
    boat(s, middle, [(-190, -130)], **huge)
    stern = [body(-1500, (150, 196), (252, 146), (298, 46, -50), (252, -160), (122, -220), 26, 34), body(-1410, (164, 214), (274, 160), (324, 48, -54), (274, -174), (132, -240), 26, 34),
             body(-900, (164, 222), (272, 166), (322, 48, -54), (272, -176), (132, -246), 26, 34), body(-800, (152, 206), (252, 154), (298, 46, -50), (252, -164), (122, -228), 26, 34)]
    boat(s, stern, [(-1200, -1145)], **huge)
    # The frames between them
    for x0, x1 in ((226, 474), (-804, -556)):
        s.plated([P.cham(x, 88, 104, 34) for x in (x0, x1)], [(2, DARK), (1, HULL)], size=(38, 22), gap=0.9, height=(0.4, 2.2), window=0.2, greeble=0.25, first=False, last=False, **KIT)
        P.truss(s, x0, x1, 176, 150, 5, 7.0)
        for side in (-1, 1):
            # Arms that hold whoever is berthed there
            for x in (x0 + 62, x1 - 62):
                s.tube([(x, side * 88, 0), (x, side * 250, 0)], 9, STEEL, sides=14)
                s.block((x, side * 262, 0), (15, 12, 26), P.YELLOW, taper=(0.8, 0.8))
                s.wallbox((x, side * 180, 0), (12, 90, 26))
                for q in range(6):
                    s.block((x + 9.6, side * (108 + q * 24), 0), (0.6, 4, 1.4), P.AMBER)
    start, solid = len(s.quads), len(s.solid)
    # Belts of armour
    for x0, x1, o, a, b in ((580, 960, 284, 104, -104), (1090, 1380, 214, 78, -78), (-450, -60, 380, 124, -124), (-40, 130, 380, 124, -124), (-1390, -940, 336, 110, -110)):
        slab = [[V(x, y, z) for y, z in ((w - 30, h), (w + 6, h - 14), (w + 30, h - 58), (w + 30, g + 54), (w + 4, g), (w - 34, g))] for x, w, h, g in ((x0, o - 10, a - 18, b + 18), (x0 + 40, o, a, b), (x1 - 50, o - (0 if x0 < 500 else 28), a, b), (x1, o - (12 if x0 < 500 else 48), a - 22, b + 20))]
        s.plated(slab, PAINTS, UNDER, size=(58, 34), gap=1.7, height=(1.2, 4.6), greeble=0.02, dressing=GUTS, window=0.10, lamp=LAMPS)
    # Broadside: beam cannons under the armour, and one looking down from each quarter
    for x, y, z, way, size in ((1030, 214, -120, (0.35, 0.78, -0.52), 1.9), (520, 262, -132, (0.12, 0.84, -0.53), 2.1), (180, 330, -150, (0.10, 0.85, -0.52), 2.3), (-510, 330, -150, (-0.05, 0.85, -0.52), 2.3), (-860, 290, -136, (-0.12, 0.84, -0.53), 2.1)):
        P.emitter(s, (x, y, z), way, size, HULL)
    for x, y, z, way in ((900, 132, 196, 1), (1200, 92, 156, 1)):
        big_gun(s, (x, y, z), (0, 0.10, 1), (way, 0, 0), 1.9)
    for x, y, z, way in ((60, 250, 226, 1), (-390, 250, 226, -1), (-1000, 214, 194, -1), (-1330, 210, 188, -1)):
        big_gun(s, (x, y, z), (0, 0.42, 1), (way, 0.35, 0), 1.9)
    for x, y, z, way in ((840, 140, -206, 1), (80, 214, -242, 1), (-420, 214, -242, -1), (-1120, 200, -210, -1)):
        big_gun(s, (x, y, z), (0, 0.42, -1), (way, 0.35, 0), 1.9)
    for x in range(-1460, 1500, 150):
        w = float(np.interp(x, [-1500, -1410, -900, -800, -560, -470, 140, 230, 470, 560, 1080, 1430, 1572], [252, 274, 272, 252, 0, 316, 316, 0, 236, 250, 204, 136, 98]))
        h = float(np.interp(x, [-1500, -1410, -900, -800, -560, -470, 140, 230, 470, 560, 1080, 1430, 1572], [146, 160, 166, 154, 0, 196, 196, 0, 160, 168, 132, 82, 52]))
        if w > 90 and not -800 < x < -480 and not 150 < x < 470:
            turret(s, (x, w + 4, h - 2), (0, 0.6, 1), (0.4, 1, 0), 2.7)
            turret(s, (x + 40, w - 4, -h + 2), (0, 0.6, -1), (0.4, 1, 0), 2.7)
            for q in (0,):
                ball(s, (x + 75, w + 26, h - 48), (0, 0.9, 0.4), (0.3, 0.3, 1))
    P.hangar(s, (-250, 420, 14), (0, 1, 0), 190, 46, 70, hull=PALE)
    P.hangar(s, (-250, 420, -58), (0, 1, 0), 190, 46, 70, hull=PALE)
    for y, z, r, long in ((86, 78, 66, 136), (86, -88, 66, 136), (222, -6, 60, 126), (222, 100, 28, 80), (222, -112, 28, 80)):
        engine(s, (-1496, y, z), r, long)
    for x, y, z, tall in ((1500, 60, 84, 90), (1180, 150, 140, 70), (-1440, 180, 180, 120), (-880, 190, 190, 90)):
        aerial(s, (x, y, z), (0, 0.15, 1), tall)
    s.mirrored(start, solid)
    P.tubes(s, (1580, 0, 0), (1, 0, 0), 7, 4, 2.1)
    P.emitter(s, (1370, 0, -124), (0.74, 0, -0.67), 3.0, HULL)
    big_gun(s, (1320, 0, 134), (0, 0, 1), (1, 0, 0), 2.5)
    for x, z, high in ((1120, 176, 26), (760, 206, 40)):
        s.turned((x, 0, z - 8), (0, 0, 1), [(0, 48), (high, 43)], HULL, sides=44)
        big_gun(s, (x, 0, z + high), (0, 0, 1), (1, 0, 0), 2.5)
    big_gun(s, (-1370, 0, 214), (0, 0, 1), (-1, 0, 0), 2.5)
    big_gun(s, (1000, 0, -188), (0, 0, -1), (1, 0, 0), 2.5)
    big_gun(s, (-1300, 0, -240), (0, 0, -1), (-1, 0, 0), 2.5)
    # The citadel
    paints = PAINTS
    P.tower(s, [(-540, 210, 176, 244, 318, 24), (-470, 130, 132, 312, 392, 20), (-400, 50, 94, 386, 466, 18), (-330, -30, 66, 460, 528, 14)], paints, dict(KIT, window=0.42, greeble=0.05, height=(0.3, 2.0), gap=0.7), (42, 19))
    command(s, -50, 528, 2.2, KIT)
    mast(s, -300, 528, 330)
    P.tower(s, [(-1180, -930, 104, 206, 268, 18), (-1130, -980, 66, 262, 318, 14)], paints, dict(KIT, window=0.40, greeble=0.06, height=(0.3, 1.8), gap=0.6), (34, 16))
    command(s, -1000, 318, 1.4, KIT)
    mast(s, -1120, 318, 170)
    domes(s, [(-440, y, 400) for y in (-84, 84)] + [(160, y, 326) for y in (-120, 120)] + [(-1240, y, 218) for y in (-90, 90)], 36)
    P.tower(s, [(520, 700, 96, 210, 262, 18)], paints, dict(KIT, window=0.40, greeble=0.06, height=(0.3, 1.8), gap=0.6), (34, 16))
    s.armour([V(-1500, y, z) for y, z in ((-262, 140), (262, 140), (246, -160), (-246, -160))], V(-1, 0, 0), [(1, DARK), (1, UNDER)], (46, 34), 1.4, (0.8, 4.0), 0.4, GUTS)
    for side in (1, -1):
        name(s, "MAMMOTH", (750, side * 326, 2), side, 64, 178)
        name(s, "UTA", (-1160, side * 370, 0), side, 66, 84)
    W.corners(s, (1380, -1330), 30, ways=((1, 0.42), (1, -0.42)), paint=PALE)
    W.corners(s, (1380, -1330), 30, ways=((0.42, 1), (0.42, -1)), paint=PALE)
    W.soot(s, 0.45)
    W.campaign(s, 73, 13, 0.6, holes=4, slashes=1, under=UNDER)
    return s


ALL = {"Stoat": lambda: stoat().save("Stoat", reach=36, rays=48), "Bison": lambda: bison().save("Bison", reach=130, rays=40), "Mammoth": lambda: mammoth().save("Mammoth", reach=210, rays=36)}
