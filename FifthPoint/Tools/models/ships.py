"""Everything that is not the Wharthog: what you fly, who you fly with, the freighter, the shuttle, the station, the buoys, and your cockpit."""
import numpy as np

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


def fledgling():
    """The trainer. A round, friendly body, two seats, and a hoop round the back with the jets that turn it. Nothing here flies in air."""
    s = Ship(3, tile=5.0)
    skin = dict(smooth=0.6, solid=False)
    x = lambda *rows: [oval(*r) for r in rows]
    s.loft(x((7.4, 0.10, 0.09, -0.12), (7.1, 0.34, 0.28, -0.11), (6.4, 0.62, 0.52, -0.08), (5.4, 0.86, 0.74, -0.04)), ORANGE, first=False, last=False, **skin)
    s.loft(x((5.4, 0.86, 0.74, -0.04), (4.0, 1.05, 0.94, 0.0), (2.0, 1.22, 1.12, 0.02), (0.0, 1.30, 1.22, 0.05), (-2.0, 1.26, 1.18, 0.08)), CREAM, first=False, last=False, **skin)
    s.loft(x((-2.0, 1.26, 1.18, 0.08), (-2.7, 1.22, 1.14, 0.09)), ORANGE, first=False, last=False, **skin)
    s.loft(x((-2.7, 1.22, 1.14, 0.09), (-4.2, 1.10, 1.02, 0.10), (-5.4, 0.98, 0.92, 0.10)), CREAM, first=False, **skin)
    nozzle(s, (-5.4, 0, 0.10), 0.86, 1.5, 32)
    # The canopy, with a bar between the two seats
    dome = [(4.6, 0.10, 0.10, 0.62), (4.2, 0.42, 0.50, 0.66), (3.4, 0.62, 0.86, 0.72), (2.2, 0.72, 1.06, 0.78), (0.9, 0.72, 1.06, 0.80), (-0.2, 0.60, 0.84, 0.82), (-1.4, 0.30, 0.40, 0.86), (-1.9, 0.08, 0.10, 0.9)]
    s.loft([oval(*d, power=2.0) for d in dome], GLASS, **skin)
    for a in (3.35, 1.5, -0.35):
        rows = np.array(dome)[::-1]
        w, h, z = (float(np.interp(a, rows[:, 0], rows[:, k])) for k in (1, 2, 3))
        s.loft([oval(a + d, w + 0.025, h + 0.025, z, power=2.0) for d in (-0.07, 0.07)], ORANGE, **skin)
    # A chin with the landing light and sensors
    s.block((4.9, 0, -0.82), (0.9, 0.34, 0.22), COAL, taper=(1.3, 1.3))
    s.block((5.72, 0, -0.84), (0.06, 0.22, 0.12), COOL)
    # The hoop, open at the bottom so that it can stand on its two ends
    arc = [V(-3.3, np.cos(q) * 3.3, 0.1 + np.sin(q) * 3.3) for q in np.radians(np.linspace(-47, 227, 45))]
    s.tube(arc, 0.17, ORANGE, sides=12, up=(1, 0, 0))
    s.tube([p + V(0.42, 0, 0) for p in arc], 0.06, STEEL, sides=8, up=(1, 0, 0))
    for q in (-20, 35, 90, 145, 200):
        o = V(0, np.cos(np.radians(q)), np.sin(np.radians(q)))
        w = np.cross(o, V(1, 0, 0))
        rot = np.stack([V(1, 0, 0), w, o], 1)
        # A strut in to the body, and a block of four small jets
        s.block(V(-3.3, 0, 0.1) + o * 2.15, (0.34, 0.09, 1.05), GREY, rot, taper=(0.75, 1.0))
        s.block(V(-3.1, 0, 0.1) + o * 3.36, (0.52, 0.34, 0.26), CREAM, rot, taper=(0.85, 0.85))
        for x, y in ((0.62, 0), (-0.62, 0)):
            s.turned(V(-3.1 + x * 0.78, 0, 0.1) + o * 3.36, (np.sign(x), 0, 0), [(0, 0.09), (0.26, 0.15), (0.26, 0.12), (0.05, 0.05)], [STEEL, STEEL, BLACK], sides=12)
        for y in (-1, 1):
            s.turned(V(-3.1, 0, 0.1) + o * 3.36 + w * y * 0.30, w * y, [(0, 0.08), (0.18, 0.13), (0.18, 0.10), (0.04, 0.04)], [STEEL, STEEL, BLACK], sides=12)
    # Something to land on at the front
    s.block((3.6, 0, -1.45), (0.10, 0.10, 0.75), STEEL, spin((0, 1, 0), -12))
    s.block((3.75, 0, -2.22), (0.55, 0.22, 0.07), COAL)
    start = len(s.quads)
    s.block((-3.2, 3.3 * np.cos(np.radians(47)), 0.1 - 3.3 * np.sin(np.radians(47)) - 0.05), (0.5, 0.26, 0.10), COAL)
    s.block((-2.6, 3.32, 0.3), (0.14, 0.10, 0.10), GREEN)
    # Cheek intakes, each with a small manoeuvring jet
    s.loft([[V(a, y, z) for y, z in ((1.0, 0.36), (1.0 + w, 0.30), (1.04 + w, -0.42), (1.0, -0.62))] for a, w in ((2.1, 0.34), (1.6, 0.52), (-1.4, 0.44), (-2.6, 0.10))], GREY, smooth=0.8, solid=False)
    s.quad(V(2.12, 1.02, 0.30), V(2.12, 1.30, 0.25), V(2.12, 1.32, -0.36), V(2.12, 1.02, -0.52), BLACK, out=V(1, 0, 0))
    for k in range(4):
        s.block((3.0 + k * 0.17, 1.10 - k * 0.012, -0.42), (0.05, 0.05, 0.13), COAL)
    s.mirrored(start)
    s.block((-2.6, -3.32, 0.3), (0.15, 0.11, 0.11), RED)
    # Slats and lids on the back
    for k in range(6):
        s.block((-2.95 - k * 0.24, 0, 1.17 - k * 0.018), (0.07, 0.42, 0.06), COAL, spin((0, 1, 0), 28))
    for side in (1, -1):
        s.lettering("07", (0.1, side * 1.53, -0.06), (side, 0, 0), (0, 0, 1), 0.46, ORANGE, lift=0.03, rows=30)
    return s


def shrike():
    """The line fighter. A narrow body with a long gun held out on each side, clear of the cockpit."""
    s = Ship(4, tile=5.0)
    skin = dict(smooth=0.6, solid=False)
    x = lambda *rows, power=2.8: [oval(*r, power=power) for r in rows]
    s.loft(x((6.2, 0.06, 0.05, -0.18), (5.8, 0.28, 0.20, -0.17), (4.4, 0.62, 0.44, -0.10), (2.6, 0.92, 0.70, 0.0), (0.4, 1.18, 0.90, 0.05), (-2.4, 1.30, 0.98, 0.06), (-5.0, 1.12, 0.86, 0.06)), SLATE, **skin)
    s.loft(x((3.1, 0.852, 0.652, -0.02), (2.5, 0.955, 0.735, 0.0)), RUST, first=False, last=False, **skin)
    dome = [(4.2, 0.06, 0.06, 0.32), (3.7, 0.34, 0.34, 0.36), (2.8, 0.50, 0.62, 0.44), (1.7, 0.54, 0.74, 0.52), (0.5, 0.42, 0.56, 0.62), (-0.6, 0.16, 0.24, 0.76)]
    s.loft([oval(*d, power=2.0) for d in dome], GLASS, **skin)
    for a in (2.75, 0.9):
        rows = np.array(dome)[::-1]
        w, h, z = (float(np.interp(a, rows[:, 0], rows[:, k])) for k in (1, 2, 3))
        s.loft([oval(a + d, w + 0.025, h + 0.025, z, power=2.0) for d in (-0.06, 0.06)], COAL, **skin)
    # An intake on its back
    s.loft([[V(a, y, z) for y, z in ((-w, 0.7), (-w * 0.8, h), (w * 0.8, h), (w, 0.7))] for a, w, h in ((-0.7, 0.42, 1.36), (-2.4, 0.56, 1.52), (-4.6, 0.30, 1.10))], GREY, smooth=0.8, solid=False)
    s.quad(V(-0.68, -0.36, 0.86), V(-0.68, 0.36, 0.86), V(-0.68, 0.28, 1.28), V(-0.68, -0.28, 1.28), BLACK, out=V(1, 0, 0))
    start = len(s.quads)
    # Arms: plain boxes, because all they have to do is hold something
    for x, half in ((-0.4, 0.42), (-2.9, 0.42)):
        s.loft([[V(x + a * half * w, y, z + t * 0.26 * w) for a, t in ((1, 1), (1, -1), (-1, -1), (-1, 1))] for y, z, w in ((0.8, 0.05, 1.25), (4.2, -0.85, 0.9))], SLATE, solid=False)
    for k in range(3):
        s.tube([(-2.6 + k * 0.85, 1.0, 0.0), (-2.6 + k * 0.85, 4.2, -0.85)], 0.07, STEEL, sides=6, caps=False)
    s.block((-1.65, 2.6, -0.34), (0.75, 0.55, 0.20), COAL, spin((1, 0, 0), -15))
    # Gun booms
    ring = lambda x, r: [V(x, 4.6 + np.cos(q) * r, -0.95 + np.sin(q) * r) for q in (np.arange(8) + 0.5) / 8 * 2 * np.pi]
    s.loft([ring(x, r) for x, r in ((-4.0, 0.34), (-3.5, 0.52), (1.3, 0.52), (2.0, 0.40))], SLATE, solid=False)
    s.loft([ring(x, r) for x, r in ((0.35, 0.535), (0.75, 0.535))], RUST, first=False, last=False, solid=False)
    # Two short barrels, one over the other, in a square collar
    s.block((2.25, 4.6, -0.95), (0.42, 0.30, 0.46), COAL, taper=(1.0, 0.85))
    for z in (-0.20, 0.20):
        s.tube([(2.5, 4.6, -0.95 + z), (4.5, 4.6, -0.95 + z)], [0.14, 0.12], STEEL, sides=12)
        s.block((3.3, 4.6, -0.95 + z), (0.30, 0.17, 0.17), GREY)
        s.turned((4.4, 4.6, -0.95 + z), (1, 0, 0), [(0, 0.12), (0.03, 0.17), (0.34, 0.17), (0.34, 0.10), (0.1, 0.07)], [COAL, COAL, STEEL, BLACK], sides=14)
    for k in range(4):
        s.block((-3.2 + k * 0.9, 5.05, -0.60), (0.32, 0.10, 0.10), GUTS[k % 4], spin((1, 0, 0), -45))
    # Small jets at the back of each boom, and the engine
    s.turned((-4.0, 4.6, -0.95), (-1, 0, 0), [(0, 0.16), (0.3, 0.24), (0.3, 0.19), (0.05, 0.08)], [STEEL, STEEL, BLACK], sides=14)
    nozzle(s, (-4.95, 0.66, 0.05), 0.56, 1.7)
    s.block((-2.4, 5.08, -0.95), (0.18, 0.07, 0.07), GREEN)
    for k in range(5):
        s.block((-3.2 - k * 0.22, 1.05, 0.62), (0.06, 0.05, 0.16), COAL, spin((1, 0, 0), -35))
    s.mirrored(start)
    s.block((-2.4, -5.08, -0.95), (0.19, 0.08, 0.08), RED)
    return s


def tender():
    """A shuttle that carries people and parts. Twenty-two metres, and proud of being a box."""
    s = Ship(6, tile=8.0)
    skin = dict(smooth=0.8, solid=False)
    half = lambda w, h, z: [(w * 0.62, z + h), (w, z + h * 0.45), (w, z - h * 0.6), (w * 0.7, z - h)]
    s.loft([Ship.section(x, half(w, h, z)) for x, w, h, z in ((11.0, 1.1, 0.7, -0.6), (9.6, 2.1, 1.6, -0.3), (7.0, 2.7, 2.4, 0.0))], CREAM, first=True, last=False, **skin)
    s.plated([Ship.section(x, half(w, h, z)) for x, w, h, z in ((7.0, 2.7, 2.4, 0), (-6.0, 2.9, 2.5, 0), (-8.6, 2.3, 2.0, 0))], [(3, CREAM), (1, GREY)], COAL, size=(3, 2), gap=0.07, height=(0.02, 0.10), greeble=0.12, dressing=GUTS, solid=False,
             stripe=lambda m, n: ORANGE if -3.4 < m[0] < -1.6 else None, first=False)
    for k in range(-2, 3):
        s.block((9.05 - abs(k) * 0.12, k * 0.72, 1.36 - abs(k) * 0.02), (0.10, 0.30, 0.40), COOL, spin((0, 1, 0), 56))
    start = len(s.quads)
    for k in range(6):
        s.block((4.6 - k * 1.3, 2.83, 0.6), (0.34, 0.12, 0.24), WARM)
    s.loft([[V(a, 3.9 + o * w, -0.9 + t * w) for o, t in ((0.5, 1), (1, 0.5), (1, -0.5), (0.5, -1), (-0.5, -1), (-1, -0.5), (-1, 0.5), (-0.5, 1))] for a, w in ((-1.5, 0.5), (-2.2, 0.95), (-7.6, 1.1), (-8.8, 0.85))], GREY, smooth=0.8, solid=False)
    s.block((-5, 3.0, -0.6), (1.7, 0.6, 0.4), COAL)
    nozzle(s, (-8.8, 3.9, -0.9), 0.8, 1.6)
    s.block((3, 1.9, -2.7), (1.6, 0.22, 0.3), COAL)
    s.mirrored(start)
    s.block((3.0, 2.96, 1.2), (0.14, 0.10, 0.10), GREEN)
    s.block((3.0, -2.96, 1.2), (0.14, 0.10, 0.10), RED)
    s.block((-6.4, 0, 2.7), (0.2, 0.2, 0.14), AMBER)
    return s


def drover():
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
        s.lettering("DROVER", (104, side * 14.85, -1), (side, 0, 0), (0, 0, 1), 3.6, WHITE, lift=0.05)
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


def cockpit():
    """What the pilot sees of the trainer from the front seat. The eye is at the origin."""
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
    s.loft([oval(x + 0, w, h, z, power=2.2, sides=20) for x, w, h, z in ((1.7, 0.74, 0.40, -0.86), (2.7, 0.58, 0.34, -0.92), (3.6, 0.30, 0.20, -1.0), (4.0, 0.06, 0.05, -1.04))], ORANGE, smooth=0.6, first=False, solid=False)
    s.tube([(3.9, 0, -1.02), (4.9, 0, -1.03)], [0.022, 0.008], STEEL, sides=6)
    return s


ALL = {"Fledgling": lambda: fledgling().save("Fledgling", reach=1.6, rays=64), "Shrike": lambda: shrike().save("Shrike", reach=1.8, rays=64), "Tender": lambda: tender().save("Tender", reach=2.5, rays=48),
       "Drover": lambda: drover().save("Drover", reach=14), "Buoy": lambda: buoy().save("Buoy", reach=1.5), "Station": lambda: station().save("Station", reach=26), "StationRing": lambda: station_ring().save("StationRing", reach=26),
       "Cockpit": lambda: cockpit().save("Cockpit", reach=0.35, rays=64)}
