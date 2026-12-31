"""Everything that is not the Warthog: what you fly, who you fly with, the freighter, the shuttle, the station, the buoys, and your cockpit."""
import numpy as np

import parts as P
import wear as W
from parts import cut
from shipkit import Paint, Ship, V, spin, unit

ORANGE = Paint("e06a1c", 0.05, 0.42, vary=0.03)
CREAM = Paint("e4ded0", 0.05, 0.45, vary=0.03)
GREY = Paint("8f958f", 0.25, 0.45, vary=0.05)
SLATE = Paint("565d62", 0.35, 0.45, vary=0.06)
COAL = Paint("23272a", 0.45, 0.5, vary=0.05)
BLACK = Paint("0c0e10", 0.3, 0.55)
STEEL = Paint("8a9093", 0.9, 0.30)
BONE = Paint("ddd4ba", 0.06, 0.5, vary=0.04)
RUST = Paint("b8501c", 0.10, 0.5, vary=0.05)
GLASS = Paint("0b1a22", 0.9, 0.06)
EMBER = Paint("ff7a2a", 0, 0.5, 0.6)
SHINE = Paint("ffcf8a", 0, 0.5, 1.0)
WARM = Paint("ffd9a0", 0, 0.4, 1.0)
COOL = Paint("d4e8ff", 0, 0.4, 1.0)
AMBER = Paint("ffa030", 0, 0.5, 1.0)
RED = Paint("ff2a18", 0, 0.5, 1.0)
GREEN = Paint("30ff70", 0, 0.5, 1.0)
WHITE = Paint("f0ede2", 0.05, 0.6)
GUTS = [Paint("33383a", 0.6, 0.5), Paint("50544f", 0.6, 0.45), Paint("6d6656", 0.55, 0.5), Paint("2a2c2e", 0.7, 0.4)]
LAMPS = [WARM, Paint("fff0d8", 0, 0.4, 1.0), COOL]


def oval(x, wide, tall, z=0.0, y=0.0, power=2.4, sides=24, flat=0.0):
    """A rounded cross-section. flat squashes the bottom."""
    a = (np.arange(sides) + 0.5) / sides * 2 * np.pi
    c, s = np.cos(a), np.sin(a)
    r = (np.abs(c) ** power + np.abs(s) ** power) ** (-1 / power)
    tz = s * r * tall
    tz = np.where(tz < 0, tz * (1 - flat), tz)
    return [V(x, y + c[k] * r[k] * wide, z + tz[k]) for k in range(sides)]


def nozzle(s, at, r, long, sides=24, rib=STEEL):
    x, y, z = at
    s.turned(at, (-1, 0, 0), [(0, r * 1.02), (long * 0.25, r * 1.06), (long * 0.3, r * 0.98), (long, r * 0.84), (long, r * 0.76), (long * 0.2, r * 0.5)], [rib, COAL, STEEL, BLACK, EMBER], sides=sides)
    s.turned((x - long * 0.2, y, z), (-1, 0, 0), [(0, r * 0.52), (0.03, r * 0.3), (0.05, 0)], SHINE, sides=sides)


def chiron():
    """The trainer. Two seats behind flat glass, a tank on each side, a rocket at the back, and a bumper for when it goes wrong."""
    s = Ship(3, tile=5.0)
    body = [(5, P.CREAM), (1, P.GREY)]
    band = lambda m, n: P.ORANGE if 2.0 < m[0] < 2.5 else None
    # The nose: blunt, because there is nothing to push through
    P.armoured(s, [P.cham(4.9, 1.00, 0.62, 0.30, z=-0.28), P.cham(6.3, 0.84, 0.50, 0.26, z=-0.36), P.cham(6.75, 0.62, 0.36, 0.20, z=-0.40)], [(1, P.ORANGE)], greeble=0, first=False)
    s.block((6.80, 0, -0.40), (0.05, 0.44, 0.24), P.COAL)
    for y, r in ((-0.22, 0.15), (0.22, 0.15), (0.0, 0.08)):
        s.turned((6.84, y, -0.36), (1, 0, 0), [(0, r), (0.05, r), (0.05, r * 0.8), (0.02, 0)], [STEEL, STEEL, COOL if y else P.PORT], sides=18)
    # Body
    P.armoured(s, cut([P.cham(-1.7, 1.02, 0.74, 0.32, z=-0.20), P.cham(-0.6, 1.14, 0.80, 0.34, z=-0.22), P.cham(3.8, 1.14, 0.78, 0.34, z=-0.24), P.cham(4.9, 1.00, 0.66, 0.30, z=-0.28)], (2.0, 2.5)), body, greeble=0.05, stripe=band)
    # Two seats, one behind the other, in a frame with flat panes
    half = lambda x, low, wide, mid, top: Ship.section(x, [(wide * 0.58, top), (wide * 0.94, mid), (wide, low)])
    P.cabin(s, [half(5.05, 0.36, 0.78, 0.40, 0.46), half(4.10, 0.46, 0.88, 1.02, 1.40), half(2.35, 0.50, 0.92, 1.12, 1.66), half(0.75, 0.52, 0.92, 1.12, 1.66), half(-0.35, 0.50, 0.80, 0.86, 1.18)], P.ORANGE)
    s.loft([half(-0.35, 0.44, 0.80, 0.86, 1.18), half(-1.15, 0.44, 0.62, 0.62, 0.78)], P.CREAM, solid=False)
    for x in (3.0, 1.35):
        s.block((x - 0.55, 0, 0.92), (0.10, 0.24, 0.40), COAL, taper=(1, 0.8))
        s.block((x - 0.50, 0, 1.38), (0.09, 0.14, 0.12), P.SLATE)
    # Frame, tanks and rocket
    P.truss(s, -4.7, -1.6, 0.62, 0.50, 3, 0.055, z=-0.12)
    s.tube([(-4.7, 0, -0.12), (-1.6, 0, -0.12)], 0.24, GUTS[2], sides=12)
    P.armoured(s, [P.cham(-5.6, 0.86, 0.74, 0.30, z=-0.10), P.cham(-4.5, 0.94, 0.82, 0.32, z=-0.10)], [(2, P.GREY), (1, P.SLATE)], greeble=0.25)
    P.bell(s, (-5.6, 0, -0.10), 0.80, 1.55)
    start = len(s.quads)
    P.tank(s, (-4.5, 1.62, -0.10), (0.2, 1.62, -0.10), 0.56, P.CREAM, P.ORANGE)
    for x in (-3.4, -1.0):
        s.block((x, 1.02, -0.10), (0.12, 0.34, 0.10), STEEL)
        s.tube([(x, 0.62, 0.38), (x, 1.40, 0.30)], 0.035, STEEL, sides=6)
    s.tube([(0.2, 1.62, -0.10), (0.6, 1.50, -0.10), (0.9, 1.16, -0.16)], 0.06, STEEL, sides=8)
    P.rail(s, [(4.4, 1.08, -0.02), (3.0, 1.18, -0.02)], (0, 0.13, 0))
    P.ladder(s, (0.35, 1.19, -0.74), (0, 0, 1), (1, 0, 0), 4)
    s.block((1.35, 1.16, -0.30), (0.42, 0.03, 0.22), P.SLATE)
    s.lettering("07", (1.35, 1.19, -0.30), (1, 0, 0), (0, 0, 1), 0.36, WHITE, lift=0.02, rows=24)
    s.block((-3.2, 2.24, 0.30), (0.12, 0.08, 0.08), GREEN)
    s.mirrored(start)
    s.block((-3.2, -2.24, 0.30), (0.13, 0.09, 0.09), P.PORT)
    # The number reads the right way round on this side as well
    s.block((1.35, -1.17, -0.30), (0.42, 0.045, 0.22), P.SLATE)
    s.lettering("07", (1.35, -1.215, -0.30), (-1, 0, 0), (0, 0, 1), 0.36, WHITE, lift=0.02, rows=24)
    # The bumper: straight bars, with the turning jets at the corners. It stands on its two ends
    corner = {q: V(-3.0, np.cos(np.radians(q)) * 2.75, -0.05 + np.sin(np.radians(q)) * 2.55) for q in (-48, 12, 62, 118, 168, 228)}
    ring = [corner[q] for q in (-48, 12, 62, 118, 168, 228)]
    for a, b in zip(ring, ring[1:]):
        s.tube([a, b], 0.13, P.ORANGE, sides=10)
        s.tube([a + V(0.5, 0, 0), b + V(0.5, 0, 0)], 0.05, STEEL, sides=8)
        for t in (0.25, 0.5, 0.75):
            s.tube([a + (b - a) * t, a + (b - a) * t + V(0.5, 0, 0)], 0.035, STEEL, sides=6)
    for q in (12, 62, 118, 168):
        o = unit(corner[q] - V(-3.0, 0, -0.05))
        P.jets(s, corner[q] + o * 0.10 + V(0.22, 0, 0), o, 1.25, P.CREAM)
    for q in (62, 118, -48, 228):
        o = corner[q] - V(-3.0, 0, -0.05)
        for x in (-3.9, -2.2):
            s.tube([V(x, np.sign(o[1]) * 0.62, -0.12 + np.sign(o[2]) * 0.50), corner[q]], 0.05, STEEL, sides=8)
    for q in (-48, 228):
        s.block(corner[q] - V(-0.1, 0, 0.10), (0.55, 0.24, 0.08), COAL)
    # And a leg at the front
    s.tube([(4.2, 0, -0.9), (4.5, 0, -1.95)], 0.08, STEEL, sides=8)
    s.tube([(3.4, 0, -0.95), (4.4, 0, -1.6)], 0.05, STEEL, sides=8)
    s.block((4.55, 0, -2.02), (0.50, 0.26, 0.06), COAL)
    # Jets in the chin, to push against the ones on the bumper
    for y in (1, -1):
        P.jets(s, (5.5, y * 0.92, -0.36), (0, y, -0.25), 0.8, P.GREY)
    # Aerials and somewhere to clip a line
    s.tube([(-1.2, 0.35, 0.75), (-1.5, 0.35, 1.75)], [0.03, 0.012], STEEL, sides=6)
    s.block((-4.9, 0, 0.78), (0.16, 0.10, 0.10), AMBER)
    W.soot(s)
    W.burn(s, (-6.4, 0, -0.1), 1.3, 0.75)
    W.campaign(s, 107, 0.16, 0.55)
    return s


def ulysses():
    """The interceptor: two long rockets, one over the other, and somebody sitting between them at the front. From ahead there is
    hardly anything to aim at."""
    s = Ship(4, tile=5.0)
    hull = [(4, P.SLATE), (2, P.GREY)]
    band = lambda m, n: P.ORANGE if 0.35 < m[0] < 0.95 else None
    # The rockets
    for up in (1, -1):
        z = up * 1.42
        P.armoured(s, cut([P.cham(-4.6, 0.74, 0.60, 0.26, z=z), P.cham(-3.8, 0.86, 0.72, 0.30, z=z), P.cham(0.9, 0.86, 0.72, 0.30, z=z), P.cham(1.9, 0.66, 0.50, 0.24, z=z - up * 0.12)], (0.35, 0.95)), hull, greeble=0.10, stripe=band)
        P.bell(s, (-4.6, 0, z), 0.78, 1.9)
        s.block((1.93, 0, z - up * 0.12), (0.05, 0.42, 0.28), COAL)
        for y in (-0.2, 0.2):
            s.turned((1.97, y, z - up * 0.12), (1, 0, 0), [(0, 0.12), (0.05, 0.12), (0.05, 0.09), (0.02, 0)], [STEEL, STEEL, BLACK], sides=14)
        for x in (-4.0, 1.2):
            P.jets(s, (x, 0, z + up * 0.78), (0, 0, up), 0.95)
        # Pipes along the outside
        for y in (-0.45, 0.45):
            s.tube([(-3.7, y, z + up * 0.78), (0.6, y, z + up * 0.78)], 0.055, GUTS[2], sides=8)
    # What is between them: a frame, with the works showing
    P.truss(s, -4.2, 1.2, 0.50, 0.66, 5, 0.05)
    P.tank(s, (-4.0, 0, 0), (0.4, 0, 0), 0.46, P.CREAM, P.ORANGE)
    # The pilot
    P.armoured(s, [P.cham(0.8, 0.82, 0.72, 0.28, z=-0.06), P.cham(2.6, 0.92, 0.70, 0.30, z=-0.10), P.cham(4.6, 0.76, 0.46, 0.24, z=-0.30), P.cham(5.2, 0.54, 0.30, 0.18, z=-0.40)], hull, greeble=0.05)
    half = lambda x, low, wide, mid, top: Ship.section(x, [(wide * 0.52, top), (wide * 0.92, mid), (wide, low)])
    P.cabin(s, [half(4.75, 0.10, 0.60, 0.14, 0.20), half(3.95, 0.30, 0.72, 0.62, 0.92), half(2.70, 0.44, 0.76, 0.80, 1.14), half(1.70, 0.48, 0.70, 0.78, 1.04)], COAL, r=0.05)
    s.loft([half(1.70, 0.40, 0.70, 0.78, 1.04), half(0.9, 0.40, 0.60, 0.62, 0.72)], P.SLATE, solid=False)
    s.block((2.35, 0, 0.62), (0.10, 0.24, 0.34), COAL, taper=(1, 0.8))
    s.block((5.24, 0, -0.40), (0.05, 0.34, 0.18), COAL)
    s.turned((5.27, 0, -0.40), (1, 0, 0), [(0, 0.13), (0.06, 0.13), (0.06, 0.10), (0.02, 0)], [STEEL, STEEL, P.BEAMDIM], sides=16)
    start = len(s.quads)
    # A gun on each side, close in, with its magazine behind it
    P.armoured(s, [P.cham(-1.4, 0.24, 0.36, 0.10, y=1.20, z=0.0), P.cham(2.2, 0.24, 0.34, 0.10, y=1.20, z=0.0)], [(1, P.GREY)], size=(1.0, 0.6), greeble=0.12)
    P.gun(s, (2.2, 1.20, 0.0), 3.1, 0.085, 0.15)
    for x in (-0.8, 1.4):
        s.block((x, 0.86, 0), (0.16, 0.16, 0.12), STEEL)
    # Flat radiators, edge on to whoever you are chasing
    for k in range(6):
        s.block((-4.1 + k * 0.42, 1.02, 0), (0.16, 0.045, 0.60), COAL, spin((0, 0, 1), 16))
    s.tube([(-4.35, 1.02, 0.62), (-1.75, 1.02, 0.62)], 0.04, STEEL, sides=6)
    s.tube([(-4.35, 1.02, -0.62), (-1.75, 1.02, -0.62)], 0.04, STEEL, sides=6)
    P.rail(s, [(3.9, 0.84, -0.2), (2.9, 0.93, -0.2)], (0, 0.12, 0))
    s.block((-4.2, 0.80, 1.42), (0.14, 0.09, 0.09), GREEN)
    # Four arms, as far out as the hangar door allows: there is nothing out here to bank on, so this is what it turns with
    for up in (1, -1):
        P.outrigger(s, (-2.6, 0.62, up * 1.72), (-2.9, 2.75, up * 2.55), 1.35)
    P.jets(s, (4.1, 0.80, -0.30), (0, 1, 0.1), 0.85)
    # Missiles, two each side, clamped to a rail under the guns
    s.block((0.1, 1.30, -0.52), (1.5, 0.09, 0.07), STEEL)
    for y, z in ((1.12, -0.80), (1.52, -0.80)):
        s.turned((-1.4, y, z), (1, 0, 0), [(0, 0.10), (0.05, 0.15), (2.4, 0.15), (2.5, 0.13), (2.8, 0.13), (3.05, 0.08), (3.15, 0)], [COAL, WHITE, STEEL, Paint("2f8fd0", 0.1, 0.4), COAL, COAL], sides=14)
        for x in (-0.7, 0.8):
            s.block((x, y, z + 0.17), (0.10, 0.17, 0.08), COAL)
    s.mirrored(start)
    s.block((-4.2, -0.80, 1.42), (0.15, 0.10, 0.10), P.PORT)
    for side in (1, -1):
        s.block((-1.4, side * 0.87, 1.42), (0.62, 0.03, 0.26), COAL)
        s.lettering("53", (-1.4, side * 0.90, 1.42), (side, 0, 0), (0, 0, 1), 0.40, WHITE, lift=0.012, rows=24)
        # The Crows' mark on the lower rocket: a beak and two feathers
        crow = [((-0.62, 0.02), (0.28, 0.20), (0.28, -0.12)), ((0.28, 0.20), (0.62, 0.02), (0.28, -0.06)), ((-0.30, 0.12), (-0.95, 0.34), (0.02, 0.18)), ((-0.36, -0.02), (-1.00, -0.02), (-0.02, -0.10))]
        for three in crow:
            s.tri(*[V(-1.2 + a * 0.9, side * 0.874, -1.42 + b * 0.9) for a, b in three], WHITE, out=V(0, side, 0))
    W.soot(s)
    for z in (1.42, -1.42):
        W.burn(s, (-5.0, 0, z), 1.3, 0.8, seed=z)
    for y in (1.2, -1.2):
        W.burn(s, (4.6, y, 0), 0.8, 0.6, seed=y)
    W.campaign(s, 53, 0.17, 0.8)
    return s


def griffin():
    """The light bomber: a wide cab for two, a frame with a torpedo clamped to each corner of it, and two rockets."""
    s = Ship(22, tile=6.0)
    hull = [(4, P.OLIVE), (2, P.GREY)]
    band = lambda m, n: P.ORANGE if 5.0 < m[0] < 5.6 or -7.6 < m[0] < -7.1 else None
    P.armoured(s, cut([P.cham(3.9, 1.60, 1.20, 0.46, z=-0.10), P.cham(6.2, 1.85, 1.30, 0.50, z=-0.10), P.cham(8.3, 1.65, 0.95, 0.42, z=-0.40), P.cham(9.2, 1.25, 0.62, 0.34, z=-0.62)], (5.0, 5.6)), hull, size=(1.8, 1.1), stripe=band)
    half = lambda x, low, wide, mid, top: Ship.section(x, [(wide * 0.66, top), (wide * 0.95, mid), (wide, low)])
    P.cabin(s, [half(8.95, 0.00, 1.15, 0.05, 0.12), half(7.90, 0.42, 1.42, 1.02, 1.42), half(6.30, 0.95, 1.55, 1.42, 1.86), half(5.35, 1.00, 1.45, 1.36, 1.74)], P.ORANGE, r=0.055)
    s.loft([half(5.35, 0.9, 1.45, 1.36, 1.74), half(4.4, 0.9, 1.15, 1.10, 1.30)], P.OLIVE, solid=False)
    s.tube([(8.95, 0, 0.12), (7.90, 0, 1.42), (6.30, 0, 1.86), (5.35, 0, 1.74)], 0.05, P.ORANGE, sides=6)
    for y in (-0.62, 0.62):
        s.block((6.3, y, 1.10), (0.12, 0.28, 0.46), COAL, taper=(1, 0.8))
    s.block((9.24, 0, -0.62), (0.05, 0.86, 0.34), COAL)
    for y in (-0.5, 0.5):
        s.turned((9.28, y, -0.62), (1, 0, 0), [(0, 0.22), (0.06, 0.22), (0.06, 0.17), (0.02, 0)], [STEEL, STEEL, COOL], sides=18)
    P.gun(s, (8.6, 0.0, -1.18), 2.3, 0.09, 0.0)
    # Frame and tank
    P.truss(s, -5.2, 4.0, 0.85, 0.80, 6, 0.075)
    P.tank(s, (-5.0, 0, 0), (3.6, 0, 0), 0.68, P.CREAM, P.ORANGE)
    # A roof and a floor of armour over the torpedoes
    for up in (1, -1):
        P.armoured(s, [[V(x, y, up * (1.72 + t)) for y, t in ((-2.35, 0.0), (-1.9, 0.16), (1.9, 0.16), (2.35, 0.0), (2.35, -0.08), (-2.35, -0.08))] for x in (-4.4, 3.2)], hull, size=(1.7, 1.0), greeble=0.10)
        for x in (-3.6, -0.6, 2.4):
            s.block((x, 0, up * 1.24), (0.12, 0.9, 0.44), STEEL, taper=(1, 1))
    start = len(s.quads)
    for z in (0.86, -0.86):
        P.torpedo(s, (-0.4, 1.80, z), 8.2, 0.50)
        for x in (-2.9, -0.2, 2.0):
            s.turned((x, 1.80, z), (1, 0, 0), [(-0.12, 0.50), (-0.12, 0.60), (0.12, 0.60), (0.12, 0.50)], P.YELLOW, sides=20)
            s.block((x, 1.12, z), (0.10, 0.30, 0.10), STEEL)
    P.bell(s, (-8.3, 1.05, 0), 0.86, 2.0)
    for up in (1, -1):
        P.outrigger(s, (-6.4, 1.75, up * 0.85), (-6.6, 3.45, up * 2.35), 1.8)
        P.jets(s, (4.7, 1.72, up * 0.72), (0, 1, up * 0.5), 1.2)
    P.ladder(s, (4.4, 1.68, -0.9), (0, 0, 1), (1, 0, 0), 5)
    P.rail(s, [(7.8, 1.76, -0.1), (6.3, 1.90, -0.1)], (0, 0.14, 0))
    s.block((-7.3, 2.0, 0.0), (0.16, 0.10, 0.10), GREEN)
    s.mirrored(start)
    s.block((-7.3, -2.0, 0.0), (0.17, 0.11, 0.11), P.PORT)
    P.armoured(s, cut([P.cham(-8.3, 1.80, 1.05, 0.44), P.cham(-7.5, 1.95, 1.20, 0.48), P.cham(-5.1, 1.75, 1.10, 0.44)], (-7.6, -7.1)), hull, size=(1.6, 1.0), greeble=0.18, stripe=band)
    # A turret behind the cab
    s.turned((3.1, 0, 1.86), (0, 0, 1), [(-0.1, 0.62), (0.18, 0.62), (0.22, 0.54), (0.56, 0.46), (0.76, 0.2), (0.80, 0)], [STEEL, STEEL, P.OLIVE, P.OLIVE, P.OLIVE], sides=22)
    for y in (-0.17, 0.17):
        s.tube([(2.9, y, 2.24), (1.3, y, 2.44)], [0.06, 0.045], STEEL, sides=8)
    for side in (1, -1):
        s.lettering("B-4", (-6.3, side * 1.88, 0.0), (side, 0, 0), (0, 0, 1), 0.80, WHITE, lift=0.09, rows=26)
    W.soot(s)
    W.burn(s, (-8.6, -1, 0), 1.7, 0.8, (-8.6, 1, 0))
    W.campaign(s, 204, 0.24, 0.7)
    return s


def hydra():
    """The heavy bomber: a freighter's idea of a warship. Eight torpedoes in an open cage, four rockets, and guns to look after them."""
    s = Ship(23, tile=8.0)
    hull = [(4, P.OLIVE), (2, P.GREY), (1, P.SLATE)]
    band = lambda m, n: P.ORANGE if 11.2 < m[0] < 12.2 or -13.2 < m[0] < -12.4 else None
    # Cab: two decks, with the pilots above and the aimer below
    P.armoured(s, cut([P.cham(9.6, 3.0, 2.5, 0.8), P.cham(12.6, 3.2, 2.7, 0.9), P.cham(15.6, 2.8, 2.1, 0.8, z=-0.4), P.cham(16.8, 2.1, 1.5, 0.6, z=-0.7)], (11.2, 12.2)), hull, size=(2.3, 1.4), gap=0.05, height=(0.02, 0.10), stripe=band)
    half = lambda x, low, wide, mid, top: Ship.section(x, [(wide * 0.72, top), (wide * 0.96, mid), (wide, low)])
    P.cabin(s, [half(16.1, 0.9, 1.9, 0.96, 1.05), half(15.0, 1.5, 2.2, 2.2, 2.6), half(13.2, 2.2, 2.4, 2.9, 3.3), half(12.2, 2.3, 2.3, 2.8, 3.1)], P.ORANGE, r=0.07)
    s.loft([half(12.2, 2.0, 2.3, 2.8, 3.1), half(11.0, 2.2, 1.9, 2.4, 2.7)], P.OLIVE, solid=False)
    for y in (-0.75, 0.75):
        s.tube([(16.1, y, 1.05), (15.0, y * 1.05, 2.6), (13.2, y * 1.1, 3.3), (12.2, y * 1.05, 3.1)], 0.055, P.ORANGE, sides=6)
        s.block((13.4, y * 1.3, 2.6), (0.14, 0.32, 0.52), COAL, taper=(1, 0.8))
    for k in range(-2, 3):
        s.block((16.86 - abs(k) * 0.02, k * 0.66, -0.62), (0.06, 0.26, 0.40), P.WARM)
        s.block((16.84, k * 0.66, -1.26), (0.08, 0.30, 0.08), COAL)
    # The cage: four girders and a frame every few metres
    P.truss(s, -9.2, 9.8, 3.1, 2.7, 6, 0.17)
    s.tube([(-9.2, 0, 0), (9.8, 0, 0)], 0.42, GUTS[2], sides=14)
    for y in (-2.05, -0.72, 0.72, 2.05):
        for z in (1.35, -1.35):
            P.torpedo(s, (0.4, y, z), 13.0, 0.60)
            for x in (-3.4, 2.6):
                s.turned((x, y, z), (1, 0, 0), [(-0.18, 0.60), (-0.18, 0.72), (0.18, 0.72), (0.18, 0.60)], P.YELLOW, sides=20)
    for x in (-3.4, 2.6):
        for z in (0.68, 2.02, -0.68, -2.02):
            s.block((x, 0, z), (0.12, 2.9, 0.09), STEEL)
    # Armour on top of the cage and along its sides, with gaps where the ground crew get in
    P.armoured(s, [[V(x, y, z) for y, z in ((-3.3, 2.8), (-2.7, 3.2), (2.7, 3.2), (3.3, 2.8), (3.3, 2.7), (-3.3, 2.7))] for x in (-9.0, 9.6)], hull, size=(2.6, 1.6), gap=0.05, height=(0.02, 0.12), greeble=0.08)
    start = len(s.quads)
    for x0, x1 in ((-8.6, -3.2), (-1.6, 3.6), (5.2, 9.2)):
        P.armoured(s, [[V(x, y, z) for y, z in ((3.25, 1.7), (3.45, 1.5), (3.45, -1.5), (3.25, -1.7), (3.2, -1.7), (3.2, 1.7))] for x in (x0, x1)], hull, size=(2.0, 1.3), gap=0.05, height=(0.02, 0.10), greeble=0.05)
        for z in (2.2, -2.2):
            s.tube([(x0 + 0.5, 3.2, z * 0.77), (x0 + 0.5, 3.1, z * 1.2)], 0.06, STEEL, sides=6)
    P.ladder(s, (4.4, 3.2, -2.4), (0, 0, 1), (1, 0, 0), 14)
    P.tank(s, (-14.6, 4.2, 0), (-8.4, 4.2, 0), 1.05, P.CREAM, P.ORANGE)
    for x in (-13.2, -10.0):
        s.block((x, 3.3, 0), (0.22, 0.7, 0.2), STEEL)
    for z in (1.35, -1.35):
        P.bell(s, (-15.2, 1.45, z), 1.22, 3.0)
    for up in (1, -1):
        P.outrigger(s, (-11.6, 2.8, up * 2.5), (-11.8, 5.2, up * 4.6), 2.6)
        P.jets(s, (13.3, 3.05, up * 1.9), (0, 1, up * 0.5), 2.0)
    P.rail(s, [(15.4, 2.9, 0.2), (13.0, 3.24, 0.2)], (0, 0.2, 0), r=0.035)
    s.block((-9.2, 5.3, 0.0), (0.24, 0.14, 0.14), GREEN)
    s.mirrored(start)
    s.block((-9.2, -5.3, 0.0), (0.25, 0.15, 0.15), P.PORT)
    P.armoured(s, cut([P.cham(-15.2, 3.0, 2.8, 0.9), P.cham(-14.2, 3.2, 3.0, 0.9), P.cham(-9.1, 3.1, 2.8, 0.9)], (-13.2, -12.4)), hull, size=(2.2, 1.4), gap=0.05, height=(0.02, 0.12), greeble=0.2, stripe=band)
    for up in (1, -1):
        z = up * (3.35 if up > 0 else 2.95)
        x = 8.2 if up > 0 else -10.6
        s.turned((x, 0, z), (0, 0, up), [(-0.3, 1.0), (0.24, 1.0), (0.3, 0.88), (0.84, 0.74), (1.12, 0.34), (1.18, 0)], [STEEL, STEEL, P.OLIVE, P.OLIVE, P.OLIVE], sides=26)
        for y in (-0.28, 0.28):
            s.tube([(x + 0.3 * up, y, z + up * 0.56), (x + 3.2 * up, y, z + up * 0.80)], [0.10, 0.07], STEEL, sides=10)
    for side in (1, -1):
        s.lettering("H-2", (1.0, side * 3.46, 0.0), (side, 0, 0), (0, 0, 1), 1.7, WHITE, lift=0.13, rows=30)
    s.block((-9.6, 0, 3.1), (0.3, 0.2, 0.2), AMBER)
    W.soot(s)
    W.burn(s, (-15.4, -2, 0), 3.0, 0.8, (-15.4, 2, 0))
    W.campaign(s, 302, 0.36, 0.8)
    return s


def iris():
    """The shuttle: a cab, a frame, and whatever has been clamped into the frame that day. Today it is a cabin with twelve seats in it."""
    s = Ship(6, tile=6.0)
    hull = [(4, P.CREAM), (2, P.GREY)]
    band = lambda m, n: P.ORANGE if 5.3 < m[0] < 6.0 or -3.6 < m[0] < -2.6 else None
    half = lambda x, low, wide, mid, top: Ship.section(x, [(wide * 0.68, top), (wide * 0.96, mid), (wide, low)])
    # The cab, with a big flat window and a second one by the pilots' feet, for landing on things
    P.armoured(s, cut([P.cham(4.6, 2.15, 1.75, 0.55), P.cham(6.4, 2.25, 1.80, 0.60), P.cham(8.6, 1.95, 1.35, 0.55, z=-0.35), P.cham(9.7, 1.45, 0.90, 0.42, z=-0.65)], (5.3, 6.0)), hull, size=(1.9, 1.2), gap=0.045, height=(0.015, 0.08), stripe=band)
    P.cabin(s, [half(9.35, 0.25, 1.30, 0.30, 0.42), half(8.40, 0.80, 1.65, 1.35, 1.75), half(6.90, 1.40, 1.85, 1.90, 2.30), half(6.05, 1.50, 1.75, 1.85, 2.15)], P.ORANGE, r=0.055)
    s.loft([half(6.05, 1.4, 1.75, 1.85, 2.15), half(5.1, 1.4, 1.45, 1.60, 1.80)], P.CREAM, solid=False)
    s.tube([(9.35, 0, 0.42), (8.40, 0, 1.75), (6.90, 0, 2.30), (6.05, 0, 2.15)], 0.05, P.ORANGE, sides=6)
    for y in (-0.75, 0.75):
        s.block((7.0, y, 1.55), (0.12, 0.30, 0.46), COAL, taper=(1, 0.8))
        s.block((9.72, y * 0.8, -1.05), (0.05, 0.42, 0.24), GLASS)
        s.turned((9.76, y * 1.35, -0.55), (1, 0, 0), [(0, 0.17), (0.06, 0.17), (0.06, 0.13), (0.02, 0)], [STEEL, STEEL, COOL], sides=16)
    # The frame, and the cabin in it
    P.truss(s, -7.4, 4.6, 1.45, 1.55, 7, 0.10)
    P.armoured(s, cut([P.cham(-5.0, 2.45, 1.95, 0.60), P.cham(3.9, 2.45, 1.95, 0.60)], (-3.6, -2.6)), [(4, P.CREAM), (1, P.GREY)], size=(2.2, 1.3), gap=0.05, height=(0.02, 0.09), greeble=0.03, stripe=band)
    for x in (-5.12, 4.02):
        s.block((x, 0, 0), (0.12, 2.2, 1.7), COAL)
    for x in (-4.4, -0.55, 3.3):       # what holds it there
        for a, b in ((P.cham(x - 0.14, 2.56, 2.06, 0.62), P.cham(x + 0.14, 2.56, 2.06, 0.62)),):
            s.loft([a, b], P.YELLOW, solid=False)
    start = len(s.quads)
    for k in range(6):
        s.block((2.7 - k * 0.98 - (0.5 if k > 2 else 0), 2.56, 0.55), (0.30, 0.05, 0.36), COAL)
        s.block((2.7 - k * 0.98 - (0.5 if k > 2 else 0), 2.60, 0.55), (0.22, 0.04, 0.27), WARM)
    P.rail(s, [(3.2, 2.52, -0.35), (-4.2, 2.52, -0.35)], (0, 0.15, 0))
    # A tank each side of the engines, and a leg with a foot under each corner
    P.tank(s, (-9.4, 2.6, 0.55), (-5.6, 2.6, 0.55), 0.80, P.CREAM, P.ORANGE)
    for x in (-8.4, -6.5):
        s.block((x, 1.75, 0.55), (0.14, 0.5, 0.12), STEEL)
    for x in (3.4, -6.2):
        s.tube([(x, 1.5, -1.6), (x - 0.2, 2.35, -2.7)], 0.09, STEEL, sides=8)
        s.tube([(x - 1.0, 1.45, -1.6), (x - 0.25, 2.25, -2.55)], 0.05, STEEL, sides=8)
        s.block((x - 0.2, 2.40, -2.78), (0.45, 0.34, 0.07), COAL)
    P.outrigger(s, (-8.0, 1.75, 1.35), (-8.2, 3.35, 2.75), 1.9)
    P.outrigger(s, (-8.0, 1.75, -1.0), (-8.2, 3.35, -2.15), 1.9)
    for up in (1, -1):
        P.jets(s, (4.95, 2.10, up * 1.30), (0, 1, up * 0.6), 1.3)
    P.bell(s, (-8.6, 1.05, -0.45), 0.85, 1.75)
    P.ladder(s, (4.35, 2.18, -1.7), (0, 0, 1), (1, 0, 0), 9)
    s.block((3.0, 2.72, 1.35), (0.14, 0.10, 0.10), GREEN)
    s.mirrored(start)
    s.block((3.0, -2.72, 1.35), (0.15, 0.11, 0.11), P.PORT)
    P.armoured(s, [P.cham(-8.6, 1.95, 1.45, 0.50, z=-0.1), P.cham(-7.8, 2.05, 1.60, 0.52, z=-0.1), P.cham(-5.4, 1.80, 1.50, 0.48)], hull, size=(1.6, 1.0), gap=0.045, height=(0.015, 0.09), greeble=0.22)
    # Something to dock with, on top
    s.turned((0.9, 0, 1.95), (0, 0, 1), [(-0.1, 0.95), (0.35, 0.95), (0.42, 0.85), (0.42, 0.70), (0.10, 0.66), (0.10, 0)], [STEEL, STEEL, P.ORANGE, STEEL, COAL], sides=28)
    for k in range(6):
        a = k / 6 * 2 * np.pi
        s.block((0.9 + np.cos(a) * 0.80, np.sin(a) * 0.80, 2.42), (0.09, 0.09, 0.09), COAL)
    s.tube([(-6.6, 0.4, 1.4), (-6.9, 0.4, 3.1)], [0.05, 0.02], STEEL, sides=6)
    s.block((-6.4, 0, 1.62), (0.2, 0.2, 0.14), AMBER)
    for side in (1, -1):
        s.block((-1.35, side * 2.60, -1.02), (1.25, 0.03, 0.36), P.SLATE)
        s.lettering("IRIS", (-1.35, side * 2.64, -1.02), (side, 0, 0), (0, 0, 1), 0.62, WHITE, lift=0.02, rows=26)
    W.soot(s)
    W.burn(s, (-8.9, -1, -0.45), 1.8, 0.75, (-8.9, 1, -0.45))
    W.campaign(s, 6, 0.24, 0.6)
    return s


def atlas():
    """A freighter: a cab, a long spine hung with containers, and engines a long way behind."""
    s = Ship(11, tile=12.0)
    rng = np.random.default_rng(4)
    hull = Paint("8c8f93", 0.25, 0.55, vary=0.08)
    dark = Paint("5b6066", 0.3, 0.55, vary=0.08)
    kit = dict(under=COAL, gap=0.2, height=(0.08, 0.45), dressing=GUTS, lamp=LAMPS)
    yellow = Paint("c79a2a", 0.05, 0.55)
    # Cab
    s.plated([Ship.section(x, h) for x, h in ((84, [(9, 10), (13, 5), (13, -7), (8, -11)]), (104, [(10, 13), (14, 7), (14, -7), (9, -12)]), (118, [(8, 10), (12, 5), (11, -7), (7, -10)]), (124, [(5, 4), (8, 1), (7, -6), (5, -8)]))], [(3, hull), (1, dark)], size=(7, 4), window=0.35, greeble=0.1,
             stripe=lambda m, n: yellow if 91 < m[0] < 95 else None, **kit)
    for k in range(-5, 6):
        s.block((121.6 - abs(k) * 0.16, k * 1.3, 6.8 - abs(k) * 0.05), (0.3, 0.52, 0.85), WARM, spin((0, 1, 0), 42))
    # Spine
    for y in (-3, 3):
        for z in (-3, 3):
            s.tube([(-80, y, z), (86, y, z)], 0.55, STEEL, sides=8, caps=False)
    for k in range(24):
        x = -80 + k * 7
        for a, b in (((x, -3, -3), (x + 7, -3, 3)), ((x, 3, 3), (x + 7, 3, -3)), ((x, -3, 3), (x + 7, 3, 3)), ((x, 3, -3), (x + 7, -3, -3))):
            s.tube([a, b], 0.26, GUTS[1], sides=6, caps=False)
    s.wallbox((3, 0, 0), (83, 4, 4))
    # Containers, sixteen metres long
    paints = [Paint(c, 0.05, 0.6, vary=0.08) for c in ("a34a22", "2f6470", "c0a25a", "6b7078", "8b8d86", "3e4f44", "b5b0a2")]
    for k in range(8):
        x = -66 + k * 18.2
        s.block((x, 0, 0), (0.9, 12, 1.0), dark)
        s.block((x, 0, 0), (0.9, 1.0, 12), dark)
        for y, z in ((9, 5.6), (9, -5.6), (-9, 5.6), (-9, -5.6), (0, 11), (0, -11)):
            if rng.random() < 0.10:
                continue
            p = paints[rng.integers(len(paints))].dyed(rng.uniform(0.8, 1.1))
            s.block((x + 9, y, z), (7.9, 4.0, 4.0), p)
            s.wallbox((x + 9, y, z), (7.9, 4.0, 4.0))
            for r in range(9):
                for side in (-1, 1):
                    s.block((x + 9 - 7 + r * 1.75, y + side * 4.05, z), (0.35, 0.16, 3.7), p.dyed(0.86))
                    s.block((x + 9 - 7 + r * 1.75, y, z + side * 4.05), (0.35, 3.7, 0.16), p.dyed(0.86))
            for a in (-1, 1):
                for b in (-1, 1):
                    s.block((x + 9, y + a * 3.95, z + b * 3.95), (8.0, 0.28, 0.28), COAL)
    # Engines
    s.plated([Ship.section(x, h) for x, h in ((-108, [(9, 9), (14, 5), (14, -6), (9, -9)]), (-84, [(8, 10), (13, 5), (13, -6), (8, -10)]), (-78, [(5, 6), (8, 3), (8, -4), (5, -6)]))], [(3, hull), (2, dark)], size=(7, 4), window=0.06, greeble=0.25,
             stripe=lambda m, n: yellow if -90 < m[0] < -86 else None, **kit)
    for y in (-8, 8):
        nozzle(s, (-108, y, 0), 5.6, 10, 28)
    for y, z, p in ((14.6, 0, GREEN), (-14.6, 0, RED)):
        s.block((108, y, z), (0.5, 0.4, 0.4), p)
    s.block((-96, 0, 10.8), (0.5, 0.5, 0.6), AMBER)
    s.tube([(100, 3, 12), (100, 3, 24)], [0.3, 0.1], STEEL, sides=6)
    for side in (1, -1):
        s.block((104, side * 14.5, -1), (8, 0.35, 2.6), dark)
        s.lettering("ATLAS", (104, side * 14.85, -1), (side, 0, 0), (0, 0, 1), 3.6, WHITE, lift=0.05)
    W.corners(s, (99, -96), 5.5)
    W.soot(s)
    W.burn(s, (-110, -8, 0), 9, 0.8, (-110, 8, 0))
    W.campaign(s, 11, 1.1, 0.9, under=COAL)
    return s


def buoy():
    """Marks the way in. Nine metres from top to bottom."""
    s = Ship(8, tile=4.0)
    s.turned((0, 0, 0), (0, 0, 1), [(-1.6, 0.0), (-1.5, 0.7), (-0.9, 1.15), (0.9, 1.15), (1.5, 0.7), (1.6, 0.0)], [GREY, SLATE, ORANGE, SLATE, GREY], sides=12, smooth=False)
    s.tube([(0, 0, 1.5), (0, 0, 4.4)], [0.16, 0.07], STEEL, sides=8)
    s.tube([(0, 0, -1.5), (0, 0, -4.4)], [0.16, 0.07], STEEL, sides=8)
    s.turned((0, 0, 4.4), (0, 0, 1), [(-0.3, 0.0), (-0.2, 0.26), (0.2, 0.26), (0.3, 0.0)], AMBER, sides=10)
    for k in range(3):
        a = k * 2 * np.pi / 3
        o, w = V(np.cos(a), np.sin(a), 0), V(-np.sin(a), np.cos(a), 0)
        rot = np.stack([o, w, V(0, 0, 1)], 1)
        s.tube([o * 1.0, o * 2.0], 0.10, STEEL, sides=6)
        s.block(o * 3.2, (1.3, 0.04, 1.5), Paint("1a2c4a", 0.6, 0.22), rot)
        for q in (-1, 0, 1):
            s.block(o * 3.2 + V(0, 0, q * 1.5), (1.32, 0.07, 0.05), STEEL, rot)
        for q in (-1, 1):
            s.block(o * (3.2 + q * 1.3), (0.05, 0.07, 1.55), STEEL, rot)
        s.block(o * 1.17 + V(0, 0, 0.0), (0.05, 0.22, 0.12), AMBER, rot)
    return s


def station():
    """Point Control: a spindle in the middle of the still water, with a ring that turns round it."""
    s = Ship(13, tile=14.0)
    white = Paint("b9bcb8", 0.12, 0.5, vary=0.06)
    dark = Paint("666c70", 0.3, 0.55, vary=0.07)
    ring = lambda z, r: [V(np.cos(a) * r, np.sin(a) * r, z) for a in (np.arange(12) + 0.5) / 12 * 2 * np.pi]
    kit = dict(under=COAL, gap=0.25, height=(0.1, 0.6), dressing=GUTS, lamp=LAMPS)
    band = lambda m, n: ORANGE if 40 < m[2] < 46 or -44 < m[2] < -40 else None
    s.plated([ring(z, r) for z, r in ((-92, 5), (-84, 12), (-46, 14), (-40, 14), (-18, 10), (18, 10), (40, 15), (46, 15), (70, 17), (80, 11), (86, 6))], [(3, white), (1, dark)], size=(7, 6), window=0.35, greeble=0.14, stripe=band, **kit)
    s.turned((0, 0, 14), (0, 0, 1), [(0, 13.5), (4, 13.5)], STEEL, sides=32)
    s.turned((0, 0, -18), (0, 0, 1), [(0, 13.5), (4, 13.5)], STEEL, sides=32)
    s.tube([(0, 0, 86), (0, 0, 112), (0, 0, 112.5), (0, 0, 136)], [1.4, 0.8, 0.4, 0.15], STEEL, sides=8)
    s.tube([(3, 0, 84), (3, 0, 108)], [0.4, 0.1], STEEL, sides=6)
    s.block((0, 0, 136), (0.6, 0.6, 0.6), RED)
    s.block((0, 0, -93), (1.2, 1.2, 0.6), RED)
    # Docking arms with somewhere to park at the end of each
    for k in range(3):
        a = np.radians(k * 120 + 30)
        o, w = V(np.cos(a), np.sin(a), 0), V(-np.sin(a), np.cos(a), 0)
        rot = np.stack([o, w, V(0, 0, 1)], 1)
        for q in (-1.6, 1.6):
            s.tube([o * 14 + w * q + V(0, 0, 62), o * 44 + w * q + V(0, 0, 62)], 0.7, STEEL, sides=8)
        for q in range(7):
            s.block(o * (17 + q * 4) + V(0, 0, 62), (0.4, 2.0, 0.5), dark, rot)
        s.block(o * 48 + V(0, 0, 62), (5, 6, 4), white, rot, taper=(0.85, 0.85))
        s.wallbox(o * 34 + V(0, 0, 62), (20, 5, 3), rot)
        for q in range(5):
            s.block(o * 53.1 + w * (q - 2) * 2 + V(0, 0, 62.5), (0.1, 0.6, 0.7), AMBER if q in (0, 4) else WARM, rot)
    # Wings that drink the light
    for side in (-1, 1):
        s.tube([(0, side * 11, -62), (0, side * 90, -62)], 1.1, STEEL, sides=8)
        for k in range(5):
            y = side * (28 + k * 13)
            s.block((0, y, -62), (24, 5.7, 0.2), Paint("16284a", 0.65, 0.2, detail=0.5), spin((0, 1, 0), 24))
            for q in (-24, -12, 0, 12, 24):
                s.block(spin((0, 1, 0), 24) @ V(q, 0, 0) + V(0, y, -62), (0.25, 5.8, 0.35), STEEL, spin((0, 1, 0), 24))
        s.wallbox((0, side * 54, -62), (23, 33, 1), spin((0, 1, 0), 24))
    return s


def station_ring():
    s = Ship(14, tile=14.0)
    white = Paint("c4c6c0", 0.1, 0.5, vary=0.05)
    dark = Paint("6b7174", 0.3, 0.55, vary=0.07)
    n = 40
    kit = dict(under=COAL, gap=0.25, height=(0.1, 0.5), dressing=GUTS, lamp=LAMPS)
    shape = [(-7, -6), (-5, -8), (5, -8), (7, -6), (7, 6), (5, 8), (-5, 8), (-7, 6)]
    rings = []
    for k in range(n + 1):
        a = k / n * 2 * np.pi
        rings.append([V(np.cos(a) * (66 + r), np.sin(a) * (66 + r), z) for r, z in shape])
    for k in range(n):
        s.plated(rings[k:k + 2], [(3, white), (1, dark)], size=(8, 5), window=0.5, greeble=0.07, first=False, last=False, stripe=(lambda m, n_: ORANGE) if k % 10 == 0 else None, **kit)
    for k in range(4):
        a = k * np.pi / 2
        o, w = V(np.cos(a), np.sin(a), 0), V(-np.sin(a), np.cos(a), 0)
        s.tube([o * 12, o * 60], 2.4, white, sides=12, smooth=True)
        for r in range(5):
            s.turned(o * (17 + r * 9), o, [(0, 3.0), (1.4, 3.0)], dark, sides=12)
    s.turned((0, 0, -5), (0, 0, 1), [(0, 11), (0, 13), (10, 13), (10, 11)], [dark, STEEL, dark], sides=32)
    return s


def cockpit(fighter=False):
    """What the pilot sees of the trainer from the front seat, or of the interceptor from its only one. The eye is at the origin."""
    s = Ship(21, tile=2.0)
    pad = Paint("25282a", 0.0, 0.85, vary=0.02)
    trim = Paint("3d4244", 0.4, 0.5, vary=0.03)
    frame = Paint("33383b", 0.35, 0.45, vary=0.02)
    amber, teal = Paint("c06a18", 0, 0.4, 0.10), Paint("2f8f98", 0, 0.4, 0.10)
    # Bars of the canopy: a hoop in front, one overhead, and a rail along each side
    hoop = lambda x, w, h, z, r, p, a0=-12, a1=192: s.tube([(x + 0.10 * np.sin(np.radians(a)), np.cos(np.radians(a)) * w, z + np.sin(np.radians(a)) * h) for a in np.linspace(a0, a1, 30)], r, p, sides=8, squash=(1.5, 0.7))
    hoop(1.02, 0.86, 0.68, -0.20, 0.013, frame)
    hoop(0.10, 0.95, 0.84, -0.14, 0.018, frame)
    for side in (-1, 1):
        s.tube([(2.6, side * 0.30, -0.80), (1.75, side * 0.60, -0.50), (1.02, side * 0.86, -0.27), (0.1, side * 0.95, -0.22), (-0.8, side * 0.93, -0.18)], 0.022, frame, sides=8, squash=(1.0, 1.2))
        s.tube([(1.07, side * 0.44, 0.385), (1.62, side * 0.28, -0.04), (2.05, side * 0.14, -0.50), (2.3, side * 0.10, -0.78)], 0.008, frame, sides=8)
        # Side consoles
        s.block((0.35, side * 0.62, -0.58), (0.75, 0.17, 0.14), pad, taper=(0.98, 0.8))
        for k in range(5):
            s.block((0.75 - k * 0.12, side * 0.60, -0.435), (0.022, 0.03, 0.012), (amber, teal, trim, trim, teal)[k])
        s.block((0.30, side * 0.73, -0.37), (0.9, 0.05, 0.05), trim)
    # The dash, leaning away, with a hood over the top of it
    s.block((0.98, 0, -0.70), (0.16, 0.60, 0.26), pad, spin((0, 1, 0), -14), taper=(0.9, 0.96))
    s.block((1.02, 0, -0.415), (0.24, 0.50, 0.022), pad, spin((0, 1, 0), 5), taper=(0.9, 0.8))
    face = spin((0, 1, 0), -14)
    for y, w, p in ((-0.34, 0.12, teal), (0.0, 0.16, amber), (0.34, 0.12, teal)):
        at = V(0.80, y, -0.64)
        s.block(at, (0.012, w + 0.018, 0.118), trim, face)
        s.block(at + face @ V(-0.013, 0, 0), (0.003, w, 0.10), BLACK, face)
        for k in range(5):
            long = w * (0.35 + 0.5 * abs(np.sin(k * 2.1 + y * 9)))
            s.block(at + face @ V(-0.017, -w * 0.86 + long, 0.072 - k * 0.034), (0.002, long, 0.006), p, face)
        s.block(at + face @ V(-0.017, w * 0.72, 0.0), (0.002, 0.012, 0.075), p, face)
    for k in range(9):
        s.block(V(0.815, -0.40 + k * 0.10, -0.495), (0.012, 0.018, 0.010), (amber, trim, trim)[k % 3], face)
    # The nose, seen over the dash
    if not fighter:
        P.armoured(s, [P.cham(1.9, 1.00, 0.62, 0.30, z=-1.46), P.cham(3.3, 0.84, 0.50, 0.26, z=-1.54), P.cham(3.75, 0.62, 0.36, 0.20, z=-1.58)], [(1, P.ORANGE)], greeble=0, first=False)
        return s
    P.armoured(s, [P.cham(1.6, 0.86, 0.60, 0.26, z=-1.36), P.cham(2.5, 0.66, 0.42, 0.22, z=-1.46), P.cham(3.0, 0.50, 0.30, 0.17, z=-1.52)], [(3, P.SLATE), (1, P.GREY)], greeble=0, first=False)
    for side in (-1, 1):
        # The guns, one over the other, out past the nose on each side
        P.gun(s, (0.9, side * 1.18, -0.86), 3.0, 0.075, 0.13)
        s.block((0.6, side * 1.18, -0.86), (0.5, 0.16, 0.26), P.GREY)
        # And something to say whose it is
        s.block((0.86, side * 0.52, -0.40), (0.05, 0.05, 0.004), P.ORANGE)
    return s


ALL = {"Chiron": lambda: chiron().save("Chiron", reach=1.6, rays=64), "Ulysses": lambda: ulysses().save("Ulysses", reach=1.8, rays=64), "Griffin": lambda: griffin().save("Griffin", reach=2.4, rays=64), "Hydra": lambda: hydra().save("Hydra", reach=3.5, rays=64),
       "Iris": lambda: iris().save("Iris", reach=2.5, rays=48),
       "Atlas": lambda: atlas().save("Atlas", reach=14), "Buoy": lambda: buoy().save("Buoy", reach=1.5), "Station": lambda: station().save("Station", reach=26), "StationRing": lambda: station_ring().save("StationRing", reach=26),
       "Cockpit": lambda: cockpit().save("Cockpit", reach=0.35, rays=64), "CockpitUlysses": lambda: cockpit(True).save("CockpitUlysses", reach=0.35, rays=64)}
