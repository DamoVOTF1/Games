"""UTA Warthog: a cruiser 800 metres long.

Torpedo tubes in the bow, a round beam cannon under it that covers what is ahead and below, big gun turrets fore and aft, a stepped
bridge tower, four engines inside the stern, and one small launch bay in the starboard side with both of her fighter wings in it.

She has been fighting for fifteen years, and nobody has had the time or the money to make her look as if she had not.
"""
import numpy as np

import wear as W
from shipkit import Paint, Ship, V, spin, unit

HULL = Paint("8f979a", 0.18, 0.52, vary=0.07)
DARK = Paint("666e74", 0.25, 0.55, vary=0.08)
PALE = Paint("aeb4b3", 0.12, 0.50, vary=0.05)
UNDER = Paint("2c3030", 0.45, 0.70, vary=0.05)
GUTS = [Paint("33383a", 0.6, 0.5), Paint("50544f", 0.6, 0.45), Paint("6d6656", 0.55, 0.5), Paint("2a2c2e", 0.7, 0.4)]
RUST = Paint("c8561a", 0.05, 0.55, vary=0.08)
BEAM = Paint("7fe8ff", 0, 0.4, 1.0)
BEAMDIM = Paint("2f9fc0", 0, 0.4, 0.35)
WHITE = Paint("f0ede2", 0.05, 0.60, vary=0.0)
STEEL = Paint("7f8588", 0.85, 0.33)
BLACK = Paint("0e1012", 0.3, 0.6)
LAMPS = [Paint("ffd9a0", 0, 0.4, 1.0), Paint("fff0d8", 0, 0.4, 1.0), Paint("cfe6ff", 0, 0.4, 0.9)]
EMBER = Paint("ff7a2a", 0, 0.5, 0.55)
HEAT = Paint("5a1c0a", 0.3, 0.5, 0.03)
AMBER = Paint("ffa030", 0, 0.5, 1.0)
RED = Paint("ff2a18", 0, 0.5, 1.0)
GREEN = Paint("30ff70", 0, 0.5, 1.0)
COOL = Paint("d8ecff", 0, 0.4, 1.0)
SHINE = Paint("ffcf8a", 0, 0.5, 1.0)
PAINTS = [(5, HULL), (3, DARK), (1.6, PALE)]

LOW, HIGH = -14.0, 17.0           # floor and ceiling of the launch bay
BACK, FRONT = -62.0, 52.0         # its ends
DEEP, SKIN = -44.0, 100.0         # its back wall, and the inside of the hull with the door in it
MID, WIDE = -5.0, 31.0            # the middle of the door, and half its width
SILL, LINTEL = -12.0, 13.0


def body(x, top, shoulder, side, belly, keel):
    """Half a cross-section, from the top down. Each of them is (y, z), but side is (y, top, bottom). There is a trench along it."""
    y, a, b = side
    return Ship.section(x, [top, shoulder, (y, a), (y, 6.0), (y - 7, 4.5), (y - 7, -5.0), (y, -6.5), (y - 1, b), belly, keel])


def cut(sections, places):
    """The same hull with more cross-sections in it, for paint to stop at."""
    out = list(sections)
    for x in places:
        for k in range(len(out) - 1):
            a, b = out[k][0][0], out[k + 1][0][0]
            if a < x < b:
                t = (x - a) / (b - a)
                out.insert(k + 1, [p + (q - p) * t for p, q in zip(out[k], out[k + 1])])
                break
    return out


def stripe(mid, n):
    x = mid[0]
    if 262 < x < 276 or -214 < x < -200:
        return RUST
    return None


def octagon(at, way, r, up=(0, 0, 1), squash=1.0, sides=8):
    way = unit(way)
    side = unit(np.cross(way, V(*up)))
    top = np.cross(side, way)
    a = (np.arange(sides) + 0.5) / sides * 2 * np.pi
    return [V(*at) + r * (np.cos(k) * side * squash + np.sin(k) * top) for k in a]


def engine(s, at, r, long):
    """A nozzle looking backwards, with the fire inside."""
    x, y, z = at
    ribs = [(0, r * 0.98), (long * 0.16, r * 1.06), (long * 0.22, r * 0.96), (long * 0.5, r * 0.90), (long * 0.54, r * 0.99), (long * 0.62, r * 0.99), (long * 0.66, r * 0.86), (long, r * 0.80),
            (long * 1.0, r * 0.74), (long * 0.7, r * 0.70), (long * 0.34, r * 0.44)]
    s.turned(at, (-1, 0, 0), ribs, [STEEL, STEEL, DARK, DARK, RUST, RUST, DARK, STEEL, BLACK, EMBER], sides=36)
    s.turned((x - long * 0.34, y, z), (-1, 0, 0), [(0, r * 0.46), (0.6, r * 0.30), (0.9, 0)], SHINE, sides=24)
    for k in range(12):
        a = k / 12 * 2 * np.pi
        o = V(0, np.cos(a), np.sin(a))
        s.block(V(x - long * 0.36, y, z) + o * r * 0.99, (long * 0.3, r * 0.035, r * 0.07), GUTS[k % 4], np.stack([V(1, 0, 0), np.cross(o, V(1, 0, 0)), o], 1))


def turret(s, at, up, way, size=1.0):
    """Two long barrels on a drum."""
    up, way = unit(V(*up)), V(*way)
    way = unit(way - up * (way @ up))
    rot = np.stack([way, np.cross(up, way), up], 1)
    at = V(*at)
    s.turned(at, up, [(-1, 5.4 * size), (1.2 * size, 5.4 * size), (1.6 * size, 4.6 * size), (1.6 * size, 0)], DARK, sides=20)
    s.block(at + up * 3.1 * size, (4.6 * size, 3.7 * size, 1.7 * size), HULL, rot, taper=(0.62, 0.72), shift=(-0.7 * size, 0))
    s.block(at + up * 4.9 * size - way * 1.4 * size, (1.2 * size, 1.4 * size, 0.4 * size), GUTS[0], rot)
    for side in (-1, 1):
        o = at + up * 3.0 * size + rot[:, 1] * side * 1.6 * size
        s.tube([o + way * 2 * size, o + way * 7 * size, o + way * 7.05 * size, o + way * 14 * size], [0.75 * size, 0.7 * size, 0.42 * size, 0.38 * size], STEEL, sides=10)
        s.tube([o + way * 12.6 * size, o + way * 14.4 * size], 0.62 * size, BLACK, sides=10)


def aerial(s, at, up, tall, paint=STEEL):
    at, up = V(*at), unit(V(*up))
    s.tube([at, at + up * tall * 0.45, at + up * tall * 0.46, at + up * tall], [tall * 0.02 + 0.12, tall * 0.014 + 0.1, 0.12, 0.06], paint, sides=6)
    for k in (0.5, 0.62, 0.74):
        s.block(at + up * tall * k, (tall * 0.05, 0.06, 0.06), paint)


def dish(s, at, way, r):
    at, way = V(*at), unit(V(*way))
    s.turned(at, way, [(0, 0), (r * 0.10, r * 0.45), (r * 0.34, r), (r * 0.38, r), (r * 0.16, r * 0.45), (r * 0.08, 0)], PALE, sides=24)
    s.tube([at, at + way * r * 0.75], [r * 0.05, r * 0.02], STEEL, sides=6)
    s.tube([at - way * r * 0.5, at], r * 0.14, GUTS[0], sides=8)


def battery(s, at, up, way, barrels=3, size=1.0, lost=()):
    """A big gun turret: an armoured house on a drum, with barrels as long as a street."""
    up, way = unit(V(*up)), V(*way)
    way = unit(way - up * (way @ up))
    rot = np.stack([way, np.cross(up, way), up], 1)
    at = V(*at)
    p = lambda x, y, z: at + rot @ (V(x, y, z) * size)
    s.turned(at, up, [(-5 * size, 15 * size), (2.0 * size, 15 * size), (2.8 * size, 13.6 * size), (2.8 * size, 0)], [DARK, STEEL, DARK], sides=36)
    ring = lambda x, wide, low, high: [p(x, wide * 0.72, high), p(x, wide, low + (high - low) * 0.45), p(x, wide * 0.94, low), p(x, -wide * 0.94, low), p(x, -wide, low + (high - low) * 0.45), p(x, -wide * 0.72, high)]
    s.plated([ring(-15, 9.5, 3, 9.0), ring(-10, 13.5, 3, 11.5), ring(6, 13.0, 3, 11.2), ring(16.5, 10.0, 3, 6.6)], [(3, HULL), (1, PALE)], UNDER, size=(7 * size, 5 * size), gap=0.2, height=(0.1, 0.5), greeble=0.05, dressing=GUTS)
    s.block(p(-3, 0, 12.2), V(4, 3.4, 1.0) * size, GUTS[0], rot, taper=(0.8, 0.8))
    for side in (-1, 1):
        s.block(p(1.5, side * 9.0, 12.0), V(1.4, 1.6, 1.0) * size, DARK, rot)
        s.block(p(2.95, side * 9.0, 12.1), V(0.1, 1.1, 0.4) * size, AMBER, rot)
    for k in range(barrels):
        y = (k - (barrels - 1) / 2) * 5.6
        s.block(p(13.5, y, 6.6), V(3.4, 1.9, 1.9) * size, GUTS[3], rot, taper=(0.8, 0.9))
        if k in lost:
            # Shot off, and not yet replaced
            s.tube([p(14, y, 6.8), p(24, y, 7.1), p(24.2, y, 7.1), p(28.5, y, 7.3)], [1.7 * size, 1.5 * size, 1.15 * size, 1.2 * size], STEEL, sides=14)
            for j in range(7):
                a = j / 7 * 2 * np.pi
                s.block(p(28.8, y + np.cos(a) * 1.05, 7.3 + np.sin(a) * 1.05), V(0.9, 0.42, 0.10) * size, GUTS[3], rot @ spin((1, 0, 0), np.degrees(a) + 90) @ spin((0, 1, 0), 20 + 22 * (j % 3)))
            s.burns.append((p(28, y, 7.3), None, 7.0 * size, 0.85, 4.0))
            continue
        s.tube([p(14, y, 6.8), p(24, y, 7.1), p(24.2, y, 7.1), p(46, y, 7.8), p(46.2, y, 7.8), p(49, y, 7.9)], [1.7 * size, 1.5 * size, 1.15 * size, 0.95 * size, 1.4 * size, 1.4 * size], STEEL, sides=14)
        s.turned(p(49.02, y, 7.9), way, [(0, 0.9 * size), (0.02, 0)], BLACK, sides=14)
        s.turned(p(33, y, 7.35), way, [(-0.8 * size, 1.1 * size), (-0.8 * size, 1.35 * size), (0.8 * size, 1.35 * size), (0.8 * size, 1.1 * size)], RUST, sides=14)


def ball(s, at, up, way):
    """Point defence: a small dome with two thin barrels."""
    up, way = unit(V(*up)), V(*way)
    way = unit(way - up * (way @ up))
    side = np.cross(up, way)
    at = V(*at)
    s.turned(at, up, [(-1, 2.6), (0.5, 2.6), (0.6, 2.1), (1.6, 1.9), (2.5, 1.2), (2.9, 0)], [DARK, STEEL, PALE, PALE, PALE], sides=16)
    for k in (-0.5, 0.5):
        s.tube([at + up * 1.6 + side * k + way * 1.2, at + up * 2.4 + side * k + way * 6.2], [0.26, 0.17], STEEL, sides=6)


def launch_bay(s):
    """One small door in the starboard side, and a deck behind it that goes most of the way across the ship."""
    long, wide = (FRONT - BACK) / 2, (SKIN - DEEP) / 2
    mid, inner = (BACK + FRONT) / 2, (DEEP + SKIN) / 2
    flat = lambda z, out, paint: s.quad(V(BACK, DEEP, z), V(FRONT, DEEP, z), V(FRONT, SKIN + 8, z), V(BACK, SKIN + 8, z), paint, out=V(0, 0, out))
    flat(LOW + 0.05, 1, Paint("3a3d3f", 0.3, 0.42, detail=0.6))
    # ---- Armour either side of the door, and the frame round it
    for x0, x1 in ((BACK, MID - WIDE), (MID + WIDE, FRONT)):
        for y, way in ((106.5, 1), (SKIN, -1)):
            s.armour((V(x0, y, HIGH + 1), V(x1, y, HIGH + 1), V(x1, y, LOW - 1), V(x0, y, LOW - 1)), V(0, way, 0), [(3, HULL), (1, DARK)], (12, 8), 0.35, (0.15, 0.8), 0.06, GUTS, 0.3 if way > 0 else 0.1, LAMPS)
        s.quad(V(x0, 106.4, HIGH + 1), V(x1, 106.4, HIGH + 1), V(x1, 106.4, LOW - 1), V(x0, 106.4, LOW - 1), UNDER, out=V(0, 1, 0))
        s.quad(V(x0, SKIN + 0.1, HIGH + 1), V(x1, SKIN + 0.1, HIGH + 1), V(x1, SKIN + 0.1, LOW - 1), V(x0, SKIN + 0.1, LOW - 1), UNDER, out=V(0, -1, 0))
        s.wallbox(((x0 + x1) / 2, 103.2, 1.5), ((x1 - x0) / 2, 3.4, 17))
    for z, up in ((LINTEL + 2.6, 1), (SILL - 1.4, -1)):
        s.block((MID, 105.5, z), (WIDE + 5, 6.5, 2.6 if up > 0 else 1.4), PALE)
        s.block((MID, 112.4, z), (WIDE + 3, 0.6, 1.0), RUST)
        s.wallbox((MID, 105.5, z), (WIDE + 5, 6.5, 2.6 if up > 0 else 1.4))
        for k in range(17):
            s.block((MID - WIDE + 2 + k * (2 * WIDE - 4) / 16, 111.0, z - up * (2.7 if up > 0 else 1.5)), (1.0, 0.5, 0.12), AMBER if up < 0 else COOL)
    for side in (-1, 1):
        x = MID + side * (WIDE + 2.4)
        s.block((x, 105.5, 0.5), (2.4, 6.5, 14.4), PALE)
        s.block((x, 112.4, 0.5), (1.4, 0.6, 12), RUST)
        s.wallbox((x, 105.5, 0.5), (2.4, 6.5, 14.4))
        for k in range(6):
            s.block((MID + side * (WIDE - 0.1), 111.0, SILL + 2.4 + k * 4.0), (0.12, 0.5, 0.9), AMBER)
        # Blast doors, run back along the hull outside
        s.block((MID + side * (WIDE + 14.5), 108.6, 0.5), (8.6, 1.3, 12.2), DARK)
        for k in range(5):
            s.block((MID + side * (WIDE + 14.5), 110.0, -9.5 + k * 5), (8.4, 0.3, 0.5), GUTS[1])
    # Arms that hold the lights you line up on
    for side in (-1, 1):
        s.tube([(MID + side * (WIDE + 5), 110, -15), (MID + side * (WIDE + 5), 134, -17)], [0.8, 0.5], STEEL, sides=8)
        for k in range(5):
            s.block((MID + side * (WIDE + 5), 114 + k * 4.6, -14.9 - k * 0.4), (0.7, 0.5, 0.35), RED if k % 2 else COOL)
    # ---- Marks on the floor
    line, pale = Paint("d8a02c", 0, 0.6), Paint("c9cbc6", 0, 0.6)

    def mark(x0, x1, y0, y1, paint, z=0.09):
        s.quad(V(x0, y0, LOW + z), V(x1, y0, LOW + z), V(x1, y1, LOW + z), V(x0, y1, LOW + z), paint, out=V(0, 0, 1))
    for k in range(40):
        a, b = k / 40 * 2 * np.pi, (k + 0.62) / 40 * 2 * np.pi
        c = V(MID, 74, LOW + 0.1)
        s.quad(*[c + V(np.cos(q), np.sin(q), 0) * r for q, r in ((a, 13.2), (b, 13.2), (b, 14.2), (a, 14.2))], line, out=V(0, 0, 1))
    mark(MID - 0.35, MID + 0.35, 64, 84, line)
    mark(MID - 7, MID + 7, 73.65, 74.35, line, 0.1)
    for side in (-1, 1):
        mark(MID + side * 17 - 0.3, MID + side * 17 + 0.3, 56, SKIN + 4, pale)
        for k in range(9):
            s.block((MID + side * 18.2, 60 + k * 5, LOW + 0.1), (0.25, 0.9, 0.1), LAMPS[2])
    # Two wings, six abreast, one behind the other
    for y in (10, 38):
        for x in (-52, -36, -20, 10, 26, 42):
            for a in (-1, 1):
                mark(x + a * 7.0 - 0.15, x + a * 7.0 + 0.15, y - 10, y + 11, pale)
                s.block((x + a * 0.75, y - 1, LOW + 0.55), (0.18, 2.6, 0.55), RUST, taper=(0.7, 0.9))
            s.block((x, y - 1, LOW + 0.2), (1.1, 3.0, 0.2), GUTS[1])
    # ---- Walls
    s.armour((V(BACK, DEEP, HIGH), V(FRONT, DEEP, HIGH), V(FRONT, DEEP, LOW), V(BACK, DEEP, LOW)), V(0, 1, 0), [(1, DARK), (1, HULL)], (9, 7), 0.3, (0.1, 0.5), 0.12, GUTS)
    for x, way in ((BACK + 0.05, 1), (FRONT - 0.05, -1)):
        s.armour((V(x, DEEP, HIGH), V(x, SKIN, HIGH), V(x, SKIN, LOW), V(x, DEEP, LOW)), V(way, 0, 0), [(1, DARK), (1, HULL)], (9, 9), 0.3, (0.1, 0.5), 0.2, GUTS, 0.12, LAMPS)
    s.wallbox((mid, DEEP - 6, 1.5), (long, 6, 15.5))
    # A control room looking over it all, doors, and pipes
    s.block((mid, DEEP + 3, HIGH - 8), (24, 3.4, 3.2), HULL, taper=(1, 0.8))
    for k in range(20):
        s.block((mid - 21.5 + k * 2.26, DEEP + 6.0, HIGH - 7.9), (0.9, 0.4, 1.3), LAMPS[k % 2])
    for x in (-46, 36):
        s.block((x, DEEP + 0.8, LOW + 5), (6.4, 0.8, 5), Paint("8a6a22", 0.2, 0.6))
        s.block((x, DEEP + 1.4, LOW + 11), (5.4, 0.3, 0.25), AMBER)
    for z in (18.0, 20.0, 21.6):
        s.tube([(BACK + 1, DEEP + 1.6, LOW + z), (FRONT - 1, DEEP + 1.6, LOW + z)], 0.45, GUTS[int(z) % 4], sides=8, caps=False)
    # ---- Ceiling: girders, lights, and a crane on rails
    for k in range(8):
        x = BACK + 8 + k * 14
        s.block((x, inner, HIGH - 0.9), (0.9, wide, 0.9), DARK)
        for y in range(-34, 98, 14):
            s.block((x + 7 if k < 7 else x + 3, y, HIGH - 0.4), (3.4, 0.5, 0.12), COOL)
    for y in (-20, 58):
        s.block((mid, y, HIGH - 2.2), (long - 1, 0.5, 0.5), Paint("8a6a22", 0.2, 0.6))
    s.block((34, 19, HIGH - 3.1), (1.4, 40, 0.8), Paint("a87a1e", 0.2, 0.6))
    s.tube([(34, 24, HIGH - 4), (34, 24, HIGH - 8)], 0.12, STEEL, sides=6)
    s.block((34, 24, HIGH - 8.6), (0.9, 0.9, 0.6), RUST)
    # ---- Clutter, so that there is something your own size
    rng = np.random.default_rng(8)
    for k in range(90):
        x, y = (rng.uniform(BACK + 3, FRONT - 3), rng.uniform(DEEP + 7, DEEP + 32)) if k < 60 else (rng.choice([-1, 1]) * rng.uniform(38, 52) + mid, rng.uniform(58, 92))
        h = rng.uniform(0.4, 1.4)
        s.block((x, y, LOW + h), (rng.uniform(0.5, 1.7), rng.uniform(0.5, 1.3), h), [RUST, PALE, GUTS[2], GUTS[1]][rng.integers(4)], spin((0, 0, 1), rng.uniform(-8, 8)))


BEAMAT, BEAMWAY = V(322, 0, -38), unit(V(0.74, 0, -0.67))


def beam_cannon(s):
    """A round emitter in an armoured collar, under the bow. It looks ahead and down, and can only swing a little either way."""
    at, way = BEAMAT, BEAMWAY
    top = unit(np.cross(V(0, 1, 0), way))
    s.turned(at, way, [(-26, 27), (0, 25.5), (5, 23.5), (7.5, 23.5), (7.5, 20.5), (3.0, 18.5)], [HULL, PALE, STEEL, RUST, BLACK], sides=48)
    # Rings going down to the source, each a little deeper than the last
    s.turned(at, way, [(3.0, 18.5), (3.0, 16.0), (0.5, 15.4), (0.5, 12.8), (-2.0, 12.2), (-2.0, 9.0)], [STEEL, BLACK, STEEL, BLACK, DARK], sides=48)
    for x, r in ((3.1, 17.2), (0.6, 14.1), (-1.9, 10.6)):
        s.turned(at, way, [(x, r + 0.35), (x + 0.05, r - 0.35)], BEAMDIM, sides=48)
    # The source: a lens that swings behind the collar
    s.turned(at, way, [(-3.5, 9.4), (-0.6, 8.9), (0.2, 7.6)], STEEL, sides=40)
    s.turned(at, way, [(0.2, 7.6), (1.8, 5.6), (2.7, 3.0), (3.0, 0)], BEAMDIM, sides=40)
    s.turned(at, way, [(2.2, 3.4), (3.1, 2.0), (3.4, 0)], BEAM, sides=32)
    for k in range(12):
        a = (k + 0.5) / 12 * 2 * np.pi
        o = V(0, 1, 0) * np.cos(a) + top * np.sin(a)
        rot = np.stack([way, np.cross(o, way), o], 1)
        s.block(at + o * 21.8 + way * 7.6, (0.9, 3.2, 1.0), DARK if k % 3 else RUST, rot)
        s.block(at + o * 25.6 - way * 5, (4.2, 1.6, 1.4), GUTS[k % 4], rot)
        s.tube([at + o * 12.4 - way * 1.4, at + o * 17.6 + way * 2.4], 0.45, STEEL, sides=6)
    s.bump([[at + way * x + (V(0, 1, 0) * np.cos(a) + top * np.sin(a)) * q for a in np.arange(10) / 10 * 2 * np.pi] for x, q in ((-26, 27), (7, 24))])


def belly(s):
    """A long blister along the keel, with the tanks and the long-range sensors in it."""
    kit = dict(under=UNDER, dressing=GUTS, lamp=LAMPS)
    s.plated([Ship.section(x, h) for x, h in ((-120, [(18, -46), (17, -54), (9, -60)]), (-96, [(25, -46), (24, -64), (13, -71)]), (70, [(25, -46), (24, -65), (13, -72)]), (150, [(20, -44), (18, -58), (9, -64)]), (186, [(13, -42), (11, -50), (5, -54)]))],
             PAINTS, size=(12, 8), window=0.25, greeble=0.14, **kit)
    for k in range(4):
        aerial(s, (-60 + k * 22, 0, -70), (0.15, 0, -1), 11 + 5 * (k % 2))


def torpedoes(s, x):
    """Eight tubes in the bow, four over four, some with their doors open."""
    s.block((x + 3, 0, 1), (4.5, 27, 14), DARK, spin((0, 1, 0), 0), taper=(0.9, 0.98))
    for row, z in enumerate((8.0, -6.0)):
        for k in range(4):
            y = (k - 1.5) * 12.6
            s.turned((x + 6.6, y, z), (1, 0, 0), [(0, 5.4), (2.2, 5.4), (3.0, 4.8), (3.0, 4.1), (-9, 3.8)], [STEEL, RUST, STEEL, BLACK], sides=28)
            if (row, k) in ((0, 1), (0, 2), (1, 0), (1, 3)):
                # A warhead waiting
                s.turned((x - 1.5, y, z), (1, 0, 0), [(-4, 2.9), (4, 2.9), (6.6, 1.9), (7.8, 0)], [PALE, RED if k in (1, 2) else RUST, STEEL], sides=20)
            else:
                s.turned((x + 8.4, y, z), (1, 0, 0), [(0, 4.2), (0.6, 4.0), (0.9, 0)], PALE, sides=20)
            s.block((x + 7.6, y, z + 6.2), (0.5, 1.2, 0.3), AMBER)
    for y in (-26, 26):
        s.block((x + 7.7, y, 1), (0.4, 0.5, 11), RUST)


def bridge(s):
    """Three steps up from the deck, with the bridge at the top and the masts behind it."""
    kit = dict(under=UNDER, dressing=GUTS, lamp=LAMPS)
    sec = Ship.section
    house = [(3, HULL), (2, PALE), (1, DARK)]
    s.plated([sec(-206, [(22, 50), (30, 46), (34, 34)]), sec(-190, [(28, 62), (37, 57), (42, 34)]), sec(74, [(28, 65), (38, 60), (44, 34)]), sec(104, [(20, 56), (30, 52), (38, 34)])], house, size=(10, 6), window=0.42, greeble=0.12, **kit)
    s.plated([sec(-96, [(16, 76), (23, 72), (26, 58)]), sec(-84, [(20, 86), (27, 81), (30, 58)]), sec(56, [(20, 88), (28, 83), (32, 58)]), sec(76, [(14, 82), (22, 78), (29, 58)])], house, size=(8, 5), window=0.5, greeble=0.12, **kit)
    # The bridge: wider at the top, so that they can see down over the guns
    s.plated([sec(-6, [(12, 108), (18, 103), (17, 84)]), sec(4, [(15, 114), (23, 108), (20, 84)]), sec(46, [(15, 115), (24, 109), (20, 84)]), sec(62, [(11, 111), (18, 107), (15, 84)])], [(3, PALE), (1, HULL)], size=(6, 4), gap=0.2, height=(0.08, 0.4), window=0.25, greeble=0.08, **kit)
    glass = Paint("ffe2b4", 0, 0.3, 1.0)
    # Windows all the way round it, in two rows
    for z, much in ((104.6, glass), (99.4, LAMPS[2])):
        grow = 0.8 if z > 102 else -0.4
        path = [V(8, -22.4 - grow, z), V(46, -23.4 - grow, z), V(62.6 + grow, -17.0, z), V(62.6 + grow, 17.0, z), V(46, 23.4 + grow, z), V(8, 22.4 + grow, z)]
        for a, b in zip(path, path[1:]):
            way = unit(b - a)
            out = unit(np.cross(way, V(0, 0, 1)))
            count = int(np.linalg.norm(b - a) / 2.5)
            rot = np.stack([way, -out, V(0, 0, 1)], 1)
            for k in range(count):
                p = a + (b - a) * (k + 0.5) / count
                s.block(p + out * 0.3, (0.95, 0.5, 1.15), much, rot)
            s.block((a + b) / 2 + V(0, 0, 1.9), (np.linalg.norm(b - a) / 2 + 0.6, 1.3, 0.4), DARK, rot)
            s.block((a + b) / 2 - V(0, 0, 1.7), (np.linalg.norm(b - a) / 2 + 0.4, 1.0, 0.3), DARK, rot)
    # Bridge wings, for docking
    for side in (-1, 1):
        s.block((30, side * 32, 98), (5.5, 11, 2.2), HULL, taper=(0.9, 1.0))
        s.block((30, side * 44, 99), (6.5, 4, 4), PALE, taper=(0.85, 0.85))
        s.wallbox((30, side * 34, 98.5), (6.5, 14, 4))
        for k in range(4):
            s.block((25.5 + k * 3, side * 47.8, 99.6), (1.0, 0.4, 1.0), glass)
        s.block((30, side * 44, 103.4), (0.8, 0.8, 0.5), GREEN if side > 0 else RED)
        dish(s, (-30, side * 20, 92), (0.4, side * 0.7, 0.6), 7)
        for x in (-150, -120):
            s.turned((x, side * 27, 61), (0, 0, 1), [(-2, 7), (3, 7), (6.5, 5.6), (9, 3), (9.9, 0)], PALE, sides=24)
    # The masts
    s.block((-18, 0, 98), (7, 5, 14), DARK, taper=(0.6, 0.6), shift=(-3, 0))
    s.wallbox((-20, 0, 98), (6, 4, 14))
    s.tube([(-21, 0, 110), (-24, 0, 150)], [1.6, 0.6], STEEL, sides=8)
    for z, w in ((120, 13), (129, 9.5), (138, 6)):
        s.block((-22, 0, z), (0.6, w, 0.6), STEEL)
        for y in (-w, w):
            s.block((-22, y, z + 1.6), (0.5, 0.5, 1.6), PALE)
    s.block((-20.6, 0, 115), (0.8, 8.5, 3.6), DARK)          # the big flat radar
    s.block((-19.7, 0, 115), (0.2, 7.9, 3.1), GUTS[1])
    s.block((-24.4, 0, 151), (0.6, 0.6, 0.6), RED)
    aerial(s, (-46, 9, 84), (0, 0.1, 1), 34)
    aerial(s, (-46, -9, 84), (0, -0.1, 1), 28)
    aerial(s, (-70, 0, 84), (-0.1, 0, 1), 40)


def build():
    s = Ship(17)
    kit = dict(under=UNDER, dressing=GUTS, lamp=LAMPS, stripe=stripe, bands={3: 0.9, 4: 0.95, 5: 0.9})

    # ---- The hull: a flat deck and slanted sides, in two lengths with the launch bay between them
    aft = [body(-352, (52, 42), (74, 31), (84, 15, -19), (64, -42), (30, -50)),
           body(-318, (56, 45), (82, 34), (93, 17, -21), (71, -47), (32, -55)),
           body(-200, (52, 44), (86, 34), (98, 18, -20), (73, -46), (30, -54)),
           body(BACK, (52, 45), (92, 35), (106, 21, -19), (80, -47), (32, -56))]
    fore = [body(FRONT, (52, 45), (94, 35), (108, 21, -19), (80, -47), (32, -56)),
            body(150, (46, 44), (82, 33), (97, 18, -18), (72, -43), (30, -52)),
            body(270, (35, 41), (63, 30), (76, 15, -16), (56, -37), (25, -45)),
            body(366, (24, 34), (42, 24), (50, 10, -13), (38, -27), (18, -33)),
            body(391, (20, 27), (36, 19), (42, 8.5, -11), (32, -22), (15, -26))]
    for side in (1, -1):
        for low, high in (((72, 90, -24), (180, 140, 30)),):
            a, b = V(*low) * V(1, side, 1), V(*high) * V(1, side, 1)
            s.keepout(np.minimum(a, b), np.maximum(a, b))
    s.keepout((-196, -30, 36), (92, 30, 60))          # under the deck house
    for part in (cut(aft, (-214, -200)), cut(fore, (262, 276))):
        s.plated(part, PAINTS, window=0.26, greeble=0.09, size=(13, 7.5), **kit)
    plain = dict(kit, bands=None)
    inner = lambda ks: (lambda i, k, face: k in ks)
    over = [Ship.section(x, h) for x, h in ((BACK, [(52, 45), (92, 35), (106, 21), (105, HIGH)]), (FRONT, [(52, 45), (94, 35), (108, 21), (107, HIGH)]))]
    below = [Ship.section(x, h) for x, h in ((BACK, [(105, LOW), (105, -19), (80, -47), (32, -56)]), (FRONT, [(107, LOW), (107, -19), (80, -47), (32, -56)]))]
    s.plated(over, PAINTS, window=0.24, first=False, last=False, skipface=inner((3,)), **plain)
    s.plated(below, PAINTS, window=0.18, first=False, last=False, skipface=inner((7,)), **plain)
    # The port side of the bay is closed
    port = [[V(x, y, z) for y, z in ((-50, HIGH), (-50, LOW), (-105.5, LOW), (-105.5, -6.5), (-100, -5), (-100, 4.5), (-105.5, 6), (-105.5, HIGH))] for x in (BACK, FRONT)]
    s.plated(port, PAINTS, UNDER, size=(13, 7.5), window=0.3, greeble=0.12, dressing=GUTS, lamp=LAMPS, first=False, last=False, skipface=inner((0, 1, 7)))
    s.masks = []

    torpedoes(s, 391)
    beam_cannon(s)
    belly(s)
    bridge(s)
    launch_bay(s)

    # ---- Big guns, on the middle line
    for x, z, tall in ((156, 44, 14), (230, 42, 0)):
        if tall:
            s.turned((x, 0, z - 2), (0, 0, 1), [(0, 19), (tall - 4, 17)], HULL, sides=36)
        battery(s, (x, 0, z + tall), (0, 0, 1), (1, 0, 0), lost=(2,) if not tall else ())
        s.wallbox((x + 2, 0, z + tall / 2 + 5), (17, 14, 7 + tall / 2))
    battery(s, (-268, 0, 44), (0, 0, 1), (-1, 0, 0))
    s.wallbox((-270, 0, 50), (17, 14, 7))
    battery(s, (-222, 0, -54), (0, 0, -1), (-1, 0, 0), barrels=3, size=0.95)
    s.wallbox((-224, 0, -60), (16, 13, 7))

    # ---- One side, and then its mirror
    start, solid = len(s.quads), len(s.solid)
    # Side armour forward of the bay, with guns on it
    slab = [[V(x, y, z) for y, z in ((o - 6, a), (o + 8, a - 3), (o + 14, a - 14), (o + 14, b + 12), (o + 5, b), (o - 8, b))]
            for x, o, a, b in ((66, 104, 26, -26), (78, 107, 30, -29), (150, 97, 29, -28), (186, 88, 22, -22))]
    s.plated(slab, [(5, HULL), (2, PALE), (1, DARK)], UNDER, size=(18, 11), gap=0.4, height=(0.3, 1.2), greeble=0.03, dressing=GUTS, window=0.05, lamp=LAMPS)
    turret(s, (92, 108, 28.5), (0, 0.15, 1), (1, 0.5, 0), 1.7)
    turret(s, (136, 101, 28.5), (0, 0.15, 1), (1, 0.3, 0), 1.7)
    turret(s, (112, 101, -28.5), (0, 0.15, -1), (1, 0.4, 0), 1.7)
    # Engines: a big one and a smaller one on each side, set back between armoured lips
    engine(s, (-350, 27, -5), 23, 47)
    engine(s, (-350, 66, -3), 14.5, 38)
    for z, up, y1 in ((38, 1, 56), (-49, -1, 38)):
        lip = [[V(x, 0, z + up * 7), V(x, w, z + up * 6), V(x, w + 7, z - up * 5), V(x, w + 3, z - up * 9), V(x, 0, z - up * 4)] for x, w in ((-340, y1), (-376, y1 - 5))]
        s.plated(lip, [(3, HULL), (1, DARK)], UNDER, size=(12, 8), greeble=0.05, dressing=GUTS, stripe=lambda m, n: RUST if m[0] < -366 else None, skipface=lambda i, k, f: k == 4)
    cheek = [[V(x, y - 5, 24), V(x, y + 3, 17), V(x, y + 3, -21), V(x, y - 6, -30), V(x, y - 7, -26), V(x, y - 3, -20), V(x, y - 3, 14), V(x, y - 8, 20)] for x, y in ((-344, 85), (-372, 81))]
    s.plated(cheek, [(3, HULL), (1, DARK)], UNDER, size=(12, 8), greeble=0.05, dressing=GUTS, window=0.1, lamp=LAMPS)
    # Smaller guns along the hull
    for at, up, way, size in (((-110, 74, 40), (0, 0.45, 1), (0.5, 1, 0), 1.3), ((-20, 76, 41), (0, 0.4, 1), (0.8, 0.8, 0), 1.3), ((40, 76, 41), (0, 0.4, 1), (1, 0.5, 0), 1.3), ((200, 72, 37.5), (0, 0.45, 1), (1, 0.3, 0), 1.2), ((-300, 70, 40), (0, 0.4, 1), (-0.6, 1, 0), 1.3),
                              ((20, 74, -49), (0, 0.4, -1), (1, 0.6, 0), 1.3), ((-90, 72, -48), (0, 0.4, -1), (0.4, 1, 0), 1.3), ((210, 60, -43), (0, 0.4, -1), (1, 0.3, 0), 1.2)):
        turret(s, at, up, way, size)
    for x, y, z, up in ((330, 48, 28.5, 1), (290, 58, 31, 1), (160, 80, 33, 1), (8, 90, 36.5, 1), (-46, 92, 36, 1), (-140, 84, 34, 1), (-180, 80, 32, 1), (350, 36, -31, -1), (262, 56, -40, -1), (60, 82, -47, -1), (-50, 82, -47, -1), (-150, 74, -45, -1)):
        ball(s, (x, y, z), (0, 0.5, up), (0.6, 1, 0.3 * up))
    for x, y, z in ((60, 46, 61), (-60, 44, 60), (-180, 40, 58)):
        ball(s, (x, y - 14, z + 2), (0, 0.2, 1), (0.3, 1, 0.2))
    # Lifeboats, each under its own hatch
    for k in range(9):
        s.turned((-190 + k * 13, 47 + k * 0.35, 42.5 + k * 0.2), (0, 0.25, 1), [(-1, 3.6), (0.8, 3.6), (1.4, 3.0), (1.6, 0)], [RUST, PALE, PALE], sides=16)
    aerial(s, (358, 28, 33), (0.2, 0.2, 1), 18)
    aerial(s, (-330, 48, 43), (-0.4, 0.2, 1), 26)
    s.mirrored(start, solid)
    # Engine room bulkhead
    s.armour([V(-352, y, z) for y, z in ((-66, 32), (66, 32), (58, -42), (-58, -42))], V(-1, 0, 0), [(1, DARK), (1, UNDER)], (8, 8), 0.4, (0.2, 1.4), 0.5, GUTS)
    # Anchor point and a light at the very front
    s.block((394, 0, 24), (3, 3, 1.4), RUST)
    s.block((396.5, 0, 25.8), (0.7, 0.7, 0.5), COOL)

    # ---- Names
    for side in (1, -1):
        along = unit(V(-22, 0, 0) * -1 + V(0, -3.0 * side, 0)) * side
        for text, at, wide, tall, way in (("WARTHOG", V(122, side * 115.8, 1), 34, 7.6, along), ("UTA", V(-262, side * 97.5, -1), 18, 8.0, V(side, 0, 0))):
            up = V(0, 0, 1)
            out = unit(np.cross(up, way))
            rot = np.stack([way, -out if False else np.cross(up, way), up], 1)
            s.block(at, (wide, 1.6, tall), DARK, rot)
            s.lettering(text, at + out * 1.6, way, up, tall * 1.45, Paint("cfc8b4", 0.05, 0.7, 0.05), lift=0.12)
    fifteen_years(s)
    return s


def fifteen_years(s):
    rng = np.random.default_rng(53)
    # ---- What she turns with: eight blocks of jets, one for each corner
    W.corners(s, (336, -306), 11, ways=((1, 0.42), (1, -0.42)), paint=PALE)
    W.corners(s, (300, -330), 11, ways=((0.42, 1), (0.42, -1)), paint=PALE)

    # ---- A side turret that is not there any more, and what they put over the hole
    gone = V(-20, -76, 41)
    q = np.array(s.quads)
    mid = q.mean(1) - gone
    top = unit(V(0, -0.4, 1))
    up = mid @ top
    lost = (np.linalg.norm(mid - up[:, None] * top, axis=1) < 21) & (up > 0.9) & (up < 14) & (np.linalg.norm(q[:, 0] - q[:, 2], axis=1) < 9)
    s.quads, s.norms, s.look = ([x for x, k in zip(a, lost) if not k] for a in (s.quads, s.norms, s.look))
    s.turned(gone, top, [(-1, 7.6), (1.5, 7.4), (1.8, 6.9), (1.8, 0)], [W.WELD, W.SPARES[0], W.SPARES[0]], sides=16, smooth=False)
    for k in range(16):
        a = k / 16 * 2 * np.pi
        e, f = unit(np.cross(top, V(1, 0, 0))), V(1, 0, 0)
        s.block(gone + top * 1.95 + (e * np.cos(a) + f * np.sin(a)) * 6.3, (0.3, 0.3, 0.2), GUTS[1])

    skin = W.Skin(s)
    port, star, down, up_ = (0, 1, 0), (0, -1, 0), (0, 0, -1), (0, 0, 1)
    # ---- Patches first, so that what came later went through some of them
    shapes = lambda: (rng.uniform(2.6, 10.5), rng.uniform(1.6, 4.6))
    lay = lambda a, b: W.patch(s, skin, rng, a, b, *shapes(), lean=rng.choice([0, 0, 0, 90, 4, -6]), thick=rng.uniform(0.3, 0.7))
    clear = lambda p: not (84 < p[0] < 162 or -284 < p[0] < -240 or 198 < p[0] < 260)      # her name and her marks stay where they can be read
    side = lambda y: (lambda a, b: clear(a) and lay(a, b))
    W.scatter(s, skin, rng, 26, ((-320, -300, -40), (380, -300, 40)), port, side(-1))
    W.scatter(s, skin, rng, 20, ((-320, 300, -40), (380, 300, 40)), star, lambda a, b: not -75 < a[0] < 66 and clear(a) and lay(a, b))
    W.scatter(s, skin, rng, 20, ((-320, -80, 300), (380, 80, 300)), down, lay)
    W.scatter(s, skin, rng, 14, ((-300, -70, -300), (360, 70, -300)), up_, lay)

    # ---- The one she is known for: a beam across the whole of the port side, at the battle that nobody else came back from
    W.slash(s, W.Skin(s), rng, [(-190, -300, 43), (-150, -300, 30), (-90, -300, 12), (-30, -300, -8), (24, -300, -28), (52, -300, -44)], port, 13, UNDER)
    # And one down the starboard bow, from whoever was on the other side that day
    W.slash(s, skin, rng, [(276, 300, 40), (300, 300, 26), (326, 300, 8), (350, 300, -10), (372, 300, -24)], star, 9, UNDER)
    W.slash(s, skin, rng, [(196, -40, 300), (262, 22, 300), (300, 44, 300)], down, 3.6, UNDER)
    # ---- Holes. Whoever did these had guns as well
    for start, way, r, long in (((318, -300, 4), port, 11, 1.25), ((-196, -300, -14), port, 8, 1.0), ((334, 300, 3), star, 8.5, 1.3), ((-160, 300, -32), (0, -1, 0.35), 13, 1.2), ((-306, 300, 12), star, 9, 1.2), ((-128, 300, 12), star, 10, 1.3), ((176, 90, 300), down, 8, 1.2), ((214, 300, -26), (0, -1, 0.3), 6.5, 1.0),
                                ((-118, 58, 300), down, 9.5, 1.1), ((322, -14, 300), down, 6.5, 1.0), ((-290, -40, 300), down, 7.5, 1.2), ((236, -34, -300), up_, 9, 1.2), ((-20, 60, -300), up_, 11, 1.0)):
        W.wound(s, skin, rng, start, way, r, long, UNDER, fine=max(1.2, r * 0.16))
    skin = W.Skin(s)
    # ---- Small ones, in bursts, the way they come out of a gun
    for _ in range(34):
        kind = rng.integers(4)
        x, u = rng.uniform(-320, 380), rng.uniform(-1, 1)
        start, way = (((x, -300, u * 32), port), ((x, 300, u * 32), star), ((x, u * 70, 300), down), ((x, u * 60, -300), up_))[kind]
        if (kind == 1 and -80 < x < 70) or (kind < 2 and not clear((x, 0, 0))):
            continue
        run = rng.uniform(-1, 1, 3) * V(9, 0 if kind < 2 else 6, 6 if kind < 2 else 0)
        for k in range(rng.integers(3, 9)):
            W.pock(s, skin, rng, V(*start) + run * k * 0.55 + rng.normal(size=3) * V(1.4, 0 if kind < 2 else 1.4, 1.4 if kind < 2 else 0), way, rng.uniform(0.45, 1.5))
    # ---- Fires, and the marks of her own guns
    for at, r, much in (((-34, -96, 32), 30, 0.75), ((60, 98, 24), 20, 0.55), ((-140, 100, 14), 44, 0.8), ((-300, 90, 20), 30, 0.7), ((186, 90, 30), 26, 0.7), ((-96, 60, 44), 30, 0.7), ((-260, 60, 44), 24, 0.6), ((150, -70, 36), 20, 0.6), ((-90, -80, -44), 26, 0.65), ((300, 50, 20), 18, 0.5), ((40, 20, 88), 12, 0.55), ((-60, -26, 84), 15, 0.7)):
        W.burn(s, at, r, much, seed=at[0])
    W.burn(s, (404, -20, 1), 26, 0.62, (404, 20, 1), 3)
    W.burn(s, BEAMAT + BEAMWAY * 5, 30, 0.72, seed=5)
    for z in (30, -36):
        W.burn(s, (-374, -64, z), 26, 0.72, (-374, 64, z), 8)
    for x, z in ((206, 60), (282, 46), (-318, 47)):
        W.burn(s, (x, 0, z), 17, 0.6, seed=x)
    for x in (MID - WIDE - 6, MID + WIDE + 6):
        W.burn(s, (x, 112, 0), 9, 0.4, seed=x)

    # ---- A cable that was only ever going to be there for a week, round the outside of the worst of it
    for z0, wave, r in ((30.5, 1.2, 0.34), (29.2, 0.9, 0.26)):
        path = []
        for k in range(40):
            found = skin.hit((-236 + k * 7.6, -300, z0 - 3 + wave * np.sin(k * 0.9)), port)
            if found:
                path.append(found[0] + found[1] * (0.4 + r))
        path = [a for a, b in zip(path, path[1:]) if np.linalg.norm(a - b) < 11]
        if len(path) > 4:
            s.tube(path, r, GUTS[3], sides=6)
            for p in path[::3]:
                s.block(p, (0.35, 0.5, r * 2.2), W.WELD)

    # ---- What she has done about it. One mark for each: small craft in rows, and ships at the end
    mark = Paint("d9d2bd", 0.05, 0.7)
    for side in (1, -1):
        way = V(0, -side, 0)
        for row in range(3):
            for k in range(17 if row < 2 else 9):
                found = skin.hit((256 - k * 3.1, side * 300, 14.0 - row * 2.7), way)
                if found and found[1] @ -way > 0.8:
                    p, out = found
                    rot = W.frame(out)
                    for lean in (-1, 1):
                        s.quad(*[p + out * 0.12 + rot[:, 0] * a + rot[:, 1] * b * np.sign(rot[2, 1]) for a, b in ((lean * 0.05, 1.0), (lean * 1.0, -0.9), (lean * 0.45, -0.9), (lean * 0.05, 0.1))], mark, out=out)
        for k in range(5):
            found = skin.hit((252 - k * 9.5, side * 300, -10.5), way)
            if found and found[1] @ -way > 0.8:
                p, out = found
                rot = W.frame(out)
                f = np.sign(rot[2, 1])
                hull = ((-3.6, -0.5), (3.2, -0.5), (4.0, 0.1), (2.6, 0.5), (-3.2, 0.5))
                for a, b in zip(hull[1:], hull[2:]):
                    s.tri(*[p + out * 0.13 + rot[:, 0] * u + rot[:, 1] * v * f for u, v in (hull[0], a, b)], mark, out=out)
                s.quad(*[p + out * 0.13 + rot[:, 0] * u + rot[:, 1] * v * f for u, v in ((-1.4, 0.5), (0.6, 0.5), (0.2, 1.3), (-1.2, 1.3))], mark, out=out)
    # ---- Whose ship she is, over the door
    found = skin.hit((MID, 300, 24.5), star)
    if found:
        p, out = found
        up = unit(V(0, 0, 1) - out * out[2])
        s.lettering("53RD CROWS", p + out * 0.5, V(1, 0, 0), up, 5.2, Paint("d9d2bd", 0.05, 0.7, 0.10), lift=0.35)


ALL = {"Warthog": lambda: build().save("Warthog", reach=70, rays=48)}
