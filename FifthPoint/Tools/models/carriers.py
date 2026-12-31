"""The two carriers: a small old one that should have been scrapped twice, and the ship the whole fleet follows."""
import numpy as np

import parts as P
import wear as W
from capitals import KIT, LIGHT, PAINTS, PLAIN, SHADE, big_gun, boat, box, command, domes, mast, name, ship
from parts import body
from shipkit import V
from warthog import DARK, GUTS, HULL, LAMPS, PALE, RUST, STEEL, UNDER, aerial, ball, dish, engine, turret

# Forty years of whatever paint was in the yard
OLD = [(4, P.Paint("8c8872", 0.14, 0.62, vary=0.07)), (3, P.Paint("9b957c", 0.12, 0.60, vary=0.06)), (2, P.Paint("77766a", 0.20, 0.62, vary=0.08)), (1, P.Paint("8a8f90", 0.20, 0.52, vary=0.05)), (0.5, P.Paint("a86a3c", 0.12, 0.66, vary=0.08))]


def pelican():
    """580 metres. A plain keel with a hangar strapped to each side, fuel out in the open, and seven small engines doing the work of two."""
    s = ship(61, 3, 12)
    keel = [body(-246, (16, 26), (28, 20), (33, 9, -10), (27, -24), (14, -29), 4, 5), body(-216, (18, 30), (32, 23), (38, 9, -10), (31, -27), (16, -33), 4, 5), body(150, (18, 30), (32, 23), (38, 9, -10), (31, -27), (16, -33), 4, 5),
            body(262, (14, 23), (25, 17), (30, 8, -9), (24, -20), (12, -25), 4, 5), body(300, (8, 14), (17, 10), (21, 6, -7), (16, -12), (8, -16), 4, 5)]
    boat(s, keel, [(206, 220), (-206, -196)], (10, 6), (0.15, 1.0), 0.32, 0.26)
    P.tubes(s, (302, 0, -1), (1, 0, 0), 1, 2, 0.8)
    start, solid = len(s.quads), len(s.solid)
    # The hangar: open in front to launch from, and the shops behind it
    P.hangar(s, (206, 84, -4), (1, 0, 0), 62, 28, 96, hull=OLD[1][1])
    box(s, -150, 110, 37, -24, 17, 6, OLD, y=84, size=(11, 7), gap=0.34, height=(0.15, 1.3), window=0.16, greeble=0.10, stripe=lambda m, n: RUST if 84 < m[0] < 96 else None)
    box(s, 104, 200, 41, -28, 20, 7, OLD, y=84, size=(11, 7), gap=0.34, height=(0.15, 1.0), window=0.10, greeble=0.06, first=False, last=False, stripe=lambda m, n: RUST if 184 < m[0] else None)
    P.hangar(s, (-176, 84, -4), (-1, 0, 0), 62, 28, 26, hull=OLD[1][1])
    # Frames that hold it on
    for x in (-120, -40, 40, 120):
        for z in (-12, 12):
            s.tube([(x - 5, 30, z), (x - 5, 52, z)], 1.7, STEEL, sides=8)
            s.tube([(x + 5, 30, z), (x + 5, 52, z)], 1.7, STEEL, sides=8)
        s.tube([(x - 5, 32, -12), (x - 5, 50, 12)], 1.0, GUTS[1], sides=6)
        s.tube([(x + 5, 50, -12), (x + 5, 32, 12)], 1.0, GUTS[1], sides=6)
    # Fuel for everybody's fighters, on the roof where a leak goes nowhere
    for x in (-112, -52, 8, 68):
        P.tank(s, (x - 25, 84, 27), (x + 25, 84, 27), 9.0, OLD[1][1], RUST)
        for q in (-13, 13):
            s.block((x + q, 84, 18), (1.6, 10, 1.6), DARK)
    P.tank(s, (-108, 24, 38), (-40, 24, 38), 6.5, PALE, P.YELLOW)
    # A crane over the front of the hangar, and somebody's idea of a lookout post
    s.tube([(122, 112, 20), (122, 112, 34), (172, 100, 40)], 1.5, P.YELLOW, sides=8)
    s.tube([(172, 100, 40), (172, 100, 31)], 0.5, STEEL, sides=6)
    s.block((150, 127, 0), (9, 4.5, 5), PALE, taper=(0.85, 0.8))
    for x, y, z, up in ((170, 60, 20, 1), (96, 112, 18, 1), (-140, 112, 18, 1), (150, 110, -28, -1), (-10, 100, -26, -1), (-140, 110, -25, -1)):
        turret(s, (x, y, z), (0, 0.4, up), (0.6, 1, 0), 1.0)
    for x, y, z, up in ((262, 22, 16, 1), (240, 25, -18, -1), (60, 120, -20, -1), (-60, 121, 8, 1), (-222, 32, 22, 1), (20, 121, 8, 1)):
        ball(s, (x, y, z), (0, 0.6, up), (0.6, 1, 0.3 * up))
    engine(s, (-244, 20, 13), 9.5, 30)
    engine(s, (-244, 20, -14), 9.5, 30)
    engine(s, (-150, 118, -14), 6.0, 22)
    s.mirrored(start, solid)
    engine(s, (-250, 0, 0), 8, 26)
    for side in (1, -1):
        name(s, "PELICAN", (-14, side * 122.2, -4), side, 13, 34)
    big_gun(s, (176, 0, 27), (0, 0, 1), (1, 0, 0), 0.60)
    big_gun(s, (110, 0, -33), (0, 0, -1), (1, 0, 0), 0.60, 2)
    big_gun(s, (-190, 0, 30), (0, 0, 1), (-1, 0, 0), 0.55, 2)
    P.tower(s, [(20, 130, 20, 28, 48, 4), (34, 108, 15, 46, 64, 3)], OLD, dict(KIT, window=0.5, greeble=0.12), (8, 5))
    command(s, 100, 64, 0.60, KIT)
    mast(s, 44, 64, 66)
    mast(s, -20, 30, 40)
    dish(s, (-4, 9, 34), (-0.3, 0.6, 0.8), 8)
    aerial(s, (286, 6, 12), (0.2, 0.2, 1), 18)
    s.block((303, 0, 8), (0.8, 0.8, 0.6), P.COOL)
    W.corners(s, (236, -226), 7, ways=((1, 0.42), (1, -0.42)), paint=PALE)
    W.corners(s, (236, -226), 7, ways=((0.42, 1), (0.42, -1)), paint=PALE)
    W.soot(s, 0.45)
    W.campaign(s, 74, 3.4, 1.0, holes=3, slashes=0, under=UNDER)
    return s


# ---- What the flagship launches --------------------------------------------------------------------------------------

def corvette(s, at, way=1):
    """130 metres. Small enough to be carried, and big enough to be sent on its own."""
    x, y, z = at
    m = lambda a: x + way * a
    rows, bits = s.most_rows, s.most_bits
    s.most_rows, s.most_bits = 1, 4
    kit = dict(under=UNDER, dressing=GUTS, lamp=LAMPS)
    s.plated([P.cham(m(a), w, h, c, y=y, z=z) for a, w, h, c in ((-52, 13, 10, 4), (-44, 15, 11.5, 4), (12, 15, 11.5, 4), (44, 10, 8, 3), (58, 5, 4.5, 2))][::way], [(3, PLAIN), (1, HULL)], size=(12, 8), gap=0.3, height=(0.15, 0.8), window=0.12, greeble=0.05, stripe=lambda q, n: RUST if 20 < way * (q[0] - x) < 26 else None, **kit)
    s.block((m(-8), y, z + 14.5), (13, 6.5, 4), PALE, taper=(0.8, 0.8))
    s.block((m(3), y, z + 17), (3, 6.6, 0.9), P.WARM)
    for side in (-1, 1):
        s.plated([P.cham(m(a), 4.5, 6, 2, y=y + side * 20, z=z - 2) for a in (-46, 4)][::way], [(2, SHADE), (1, HULL)], size=(12, 8), gap=0.3, height=(0.1, 0.6), greeble=0.04, **kit)
        s.turned((m(-46), y + side * 20, z - 2), (-way, 0, 0), [(0, 3.4), (4, 3.9), (4, 3.4), (1, 2.6), (1, 0)], [STEEL, STEEL, P.BLACK, P.EMBER], sides=16)
        turret(s, (m(26), y + side * 7, z + 10), (0, 0, 1), (way, 0, 0), 0.55)
    s.turned((m(-52), y, z), (-way, 0, 0), [(0, 6.5), (6, 7.4), (6, 6.6), (1.5, 5), (1.5, 0)], [STEEL, STEEL, P.BLACK, P.EMBER], sides=20)
    s.most_rows, s.most_bits = rows, bits


# ---- Flagship --------------------------------------------------------------------------------------------------------

def lion():
    """3,030 metres. One long hull with the flag bridge on it, and a launch deck out on each side with doors a corvette can use."""
    s = ship(67, 3, 9)
    huge = dict(size=(62, 36), height=(0.8, 3.2), gap=1.1, window=0.34)
    hull = [body(-1420, (120, 176), (206, 132), (244, 44, -48), (204, -138), (98, -186), 24, 32), body(-1320, (136, 198), (228, 150), (270, 46, -52), (226, -156), (110, -210), 24, 32), body(-420, (138, 200), (226, 152), (264, 46, -52), (222, -158), (110, -212), 24, 32),
            body(420, (116, 172), (192, 130), (226, 42, -46), (188, -134), (92, -180), 24, 32), body(1060, (92, 128), (150, 96), (180, 36, -40), (148, -102), (74, -138), 24, 32), body(1380, (56, 78), (98, 58), (120, 28, -30), (96, -62), (46, -84), 24, 32), body(1472, (34, 46), (64, 34), (80, 20, -22), (62, -38), (30, -50), 24, 32)]
    boat(s, hull, [(1120, 1172), (-1180, -1130)], **huge)
    start, solid = len(s.quads), len(s.solid)
    # The launch deck: doors at the front for corvettes, doors down the outside for everything smaller
    P.hangar(s, (1010, 470, 6), (1, 0, 0), 196, 112, 330, hull=PALE)
    deck = [[V(x, y, z) for y, z in P_] for x, P_ in ((x, [(470 + a, b) for a, b in ((-w + c, h), (w - c, h), (w, h - c), (w, -h + c), (w - c, -h), (-w + c, -h), (-w, -h + c), (-w, h - c))]) for x, w, h, c in ((-742, 92, 58, 26), (-650, 116, 74, 30), (560, 122, 80, 30), (660, 134, 92, 32), (940, 132, 91, 32), (1000, 122, 84, 26)))]
    s.plated(deck, PAINTS, UNDER, size=(60, 34), gap=1.1, height=(0.8, 3.0), window=0.24, greeble=0.035, dressing=GUTS, lamp=LAMPS, stripe=lambda m, n: RUST if 470 < m[0] < 520 or 930 < m[0] or -600 < m[0] < -570 else None, last=False)
    for x in (300, 60, -180, -420):
        P.hangar(s, (x, 600, 8), (0, 1, 0), 120, 34, 46, hull=PALE)
    # The arms that carry it. Between them there is room to launch from as well
    for x0, x1 in ((-620, -430), (-60, 130), (430, 590)):
        s.plated([[V(x, y, z) for x, z in ((x0 + 18, h), (x1 - 18, h), (x1, h - 18), (x1, -h + 18), (x1 - 18, -h), (x0 + 18, -h), (x0, -h + 18), (x0, h - 18))] for y, h in ((170, 62), (380, 50))], [(2, SHADE), (1, DARK)], UNDER, size=(46, 26), gap=1.0, height=(0.6, 2.6), window=0.2, greeble=0.10, dressing=GUTS, lamp=LAMPS, first=False, last=False)
        s.wallbox(((x0 + x1) / 2, 280, 0), ((x1 - x0) / 2, 110, 56))
    # Corvettes: one on its way out of the door, one behind it, and one in each gap between the arms
    corvette(s, (950, 470, -22))
    corvette(s, (770, 470, -22))
    for x in (-245, 280):
        corvette(s, (x, 306, 0))
        for q in (-30, 30):
            s.tube([(x + q, 214, -4), (x + q, 284, -4)], 3.6, STEEL, sides=10)
            s.block((x + q, 286, -4), (5, 4, 8), P.YELLOW)
            s.block((x + q, 330, -4), (5, 4, 8), P.YELLOW)
            s.tube([(x + q, 334, -4), (x + q, 356, -4)], 3.6, STEEL, sides=10)
    # Lights to come home by
    for k in range(26):
        s.block((-600 + k * 48, 591, 62), (5, 1.4, 1.2), P.AMBER if k % 2 else P.COOL)
        s.block((-600 + k * 48, 591, -62), (5, 1.4, 1.2), P.AMBER if k % 2 else P.COOL)
    for z in (86, -86):
        for k in range(16):
            s.block((1004, 386 + k * 11, z), (9, 3, 1.4), P.STARBOARD if z > 0 else P.PORT)
    # Armour on the outside of the deck
    for x0, x1 in ((380, 620), (-730, -500)):
        slab = [[V(x, y, z) for y, z in ((o - 26, a), (o + 6, a - 10), (o + 24, a - 36), (o + 24, -a + 34), (o + 4, -a), (o - 28, -a))] for x, o, a in ((x0, 584, 66), (x0 + 30, 592, 76), (x1 - 36, 590, 74), (x1, 578, 60))]
        s.plated(slab, PAINTS, UNDER, size=(52, 30), gap=1.5, height=(1.0, 4.0), greeble=0.02, dressing=GUTS, window=0.08, lamp=LAMPS)
    # Beam cannons, all of them to keep people away and none of them to go looking for a fight
    for x, y, z, way, size in ((1210, 140, -66, (0.62, 0.58, -0.53), 1.7), (-560, 570, -78, (0.05, 0.74, -0.67), 1.8), (-1220, 238, -120, (-0.20, 0.80, -0.56), 1.9)):
        P.emitter(s, (x, y, z), way, size, HULL)
    for x, y, z, way in ((460, 470, 78, 1), (-620, 470, 74, -1), (-1040, 178, 178, -1), (560, 150, 150, 1)):
        big_gun(s, (x, y, z), (0, 0.10, 1), (way, 0.25, 0), 1.7)
    for x, y, z, way in ((400, 470, -78, 1), (-560, 470, -74, -1), (-1000, 176, -186, -1), (760, 126, -150, 1)):
        big_gun(s, (x, y, z), (0, 0.10, -1), (way, 0.25, 0), 1.7)
    for x in (-1340, -1180, -960, -820, 700, 860, 1000, 1200):
        w, h = float(np.interp(x, [-1420, -1320, -420, 420, 1060, 1380], [206, 228, 226, 192, 150, 98])), float(np.interp(x, [-1420, -1320, -420, 420, 1060, 1380], [132, 150, 152, 130, 96, 58]))
        turret(s, (x, w + 4, h - 2), (0, 0.6, 1), (0.4, 1, 0), 2.5)
        turret(s, (x + 30, w - 4, -h - 2), (0, 0.6, -1), (0.4, 1, 0), 2.5)
        ball(s, (x + 60, w + 24, h - 48), (0, 0.9, 0.4), (0.3, 0.3, 1))
    for x in (-700, -300, 180, 340, 640):
        turret(s, (x, 566, 62), (0, 0.6, 1), (0.4, 1, 0), 2.2)
        turret(s, (x + 24, 566, -62), (0, 0.6, -1), (0.4, 1, 0), 2.2)
    for x, y, z, tall in ((960, 400, 90, 60), (-640, 540, 70, 90), (1380, 50, 66, 90), (-1380, 150, 160, 120)):
        aerial(s, (x, y, z), (0, 0.15, 1), tall)
    engine(s, (-1416, 82, 74), 58, 128)
    engine(s, (-1416, 82, -78), 58, 128)
    engine(s, (-1416, 190, -2), 46, 110)
    engine(s, (-738, 470, 0), 44, 110)
    s.mirrored(start, solid)
    P.tubes(s, (1478, 0, 0), (1, 0, 0), 4, 3, 1.8)
    P.emitter(s, (1290, 0, -92), (0.74, 0, -0.67), 2.4, HULL)
    big_gun(s, (1160, 0, 118), (0, 0, 1), (1, 0, 0), 2.0)
    big_gun(s, (880, 0, 150), (0, 0, 1), (1, 0, 0), 2.0)
    big_gun(s, (-1260, 0, 202), (0, 0, 1), (-1, 0, 0), 2.0)
    # The flag bridge, over the captain's, over everything else
    kit = dict(KIT, window=0.46, greeble=0.05, height=(0.3, 2.0), gap=0.7)
    P.tower(s, [(-760, 60, 160, 188, 258, 22), (-690, -20, 122, 252, 322, 20), (-610, -90, 92, 316, 392, 18), (-540, -150, 66, 386, 452, 14)], PAINTS, kit, (40, 18))
    command(s, -24, 322, 1.7, KIT)
    command(s, -150, 452, 2.2, KIT)
    mast(s, -400, 452, 300)
    mast(s, -640, 322, 190)
    P.tower(s, [(330, 520, 84, 158, 206, 16)], PAINTS, kit, (34, 16))
    domes(s, [(-720, y, 262) for y in (-96, 96)] + [(430, y, 210) for y in (-44, 44)] + [(-470, y, 396) for y in (-60, 60)], 32)
    s.armour([V(-1420, y, z) for y, z in ((-212, 122), (212, 122), (200, -134), (-200, -134))], V(-1, 0, 0), [(1, DARK), (1, UNDER)], (44, 32), 1.3, (0.8, 4.0), 0.4, GUTS)
    for side in (1, -1):
        name(s, "LION", (-60, side * 596, -40), side, 40, 70)
        name(s, "UTA", (880, side * 172, 0), side, 44, 60)
    W.corners(s, (1300, -1250), 28, ways=((1, 0.42), (1, -0.42)), paint=PALE)
    W.corners(s, (1300, -1250), 28, ways=((0.42, 1), (0.42, -1)), paint=PALE)
    W.soot(s, 0.45)
    W.campaign(s, 75, 11, 0.3, holes=1, slashes=0, under=UNDER)
    return s


ALL = {"Pelican": lambda: pelican().save("Pelican", reach=40, rays=48), "Lion": lambda: lion().save("Lion", reach=190, rays=36)}
