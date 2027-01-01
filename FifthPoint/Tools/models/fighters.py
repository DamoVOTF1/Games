"""The small ships of the 53rd Crows: the Ulysses, the Odysseus, and the Hermes that takes the officers about.

One smooth shell each, with the engines, the guns and whatever else it carries in pods along it. There is nothing out here to fly through, so they have
no wings, no fins and nothing that breathes in. What sticks out is what they turn with.
"""
import numpy as np

import parts as P
import wear as W
from shipkit import Paint, Ship, V, spin, unit

ASH = Paint("a9aeae", 0.22, 0.40, vary=0.025)
SMOKE = Paint("7d8587", 0.28, 0.42, vary=0.03)
NIGHT = Paint("2b3237", 0.42, 0.40, vary=0.04)
PEARL = Paint("d9d8d0", 0.10, 0.34, vary=0.02)
CARBON = Paint("15191c", 0.45, 0.42)
STEEL = Paint("8a9093", 0.9, 0.28)
TINT = Paint("0c2027", 0.92, 0.05, 0.004)
BLUE = Paint("6fc7ff", 0, 0.4, 0.75)
WHITE = Paint("f0ede2", 0.05, 0.6)
RED = Paint("ff3a22", 0, 0.4, 0.9)


def lens(x, wide, top, low, y=0.0, z=0.0):
    """A cross-section with a soft edge along each side, from the top down."""
    half = [(0.42, top), (0.90, top * 0.50), (1.0, 0.02 * (top + low)), (0.86, low * 0.55), (0.42, low)]
    right = [V(x, y + a * wide, z + b) for a, b in half]
    left = [V(x, y - a * wide, z + b) for a, b in reversed(half)]
    return right + left


def glass(x, low, wide, mid, top):
    return Ship.section(x, [(wide * 0.50, top), (wide * 0.93, mid), (wide, low)])


def shell(s, sections, paint, size, **more):
    s.plated(sections, paint, CARBON, size=size, gap=0.028, height=(0.008, 0.035), greeble=more.pop("greeble", 0.03), dressing=P.GUTS, solid=False, round=0.47, **more)


def two_tone(band=None, top=ASH, low=NIGHT):
    """Pale above and dark below, and bands of the wing's orange wherever band says."""
    return lambda m, n: P.ORANGE if band is not None and band(m) else (low if n[2] < -0.35 else None)


def drive(s, at, r, long, halo=P.EMBER):
    """An engine: a smooth shroud with a dark ring round a throat that glows."""
    x, y, z = at
    s.turned((x, y, z), (-1, 0, 0), [(-0.05, r * 0.96), (0.0, r * 1.02), (long * 0.55, r * 0.98), (long, r * 0.86), (long, r * 0.76), (long * 0.60, r * 0.70), (long * 0.25, r * 0.52)],
             [CARBON, NIGHT, STEEL, CARBON, CARBON, halo], sides=32)
    s.turned((x - long * 0.55, y, z), (-1, 0, 0), [(0, r * 0.70), (0.0, r * 0.56), (0.0, r * 0.30), (0.02, 0)], [P.EMBER, P.AMBER, P.SHINE], sides=32)
    for k in range(8):
        a = k * np.pi / 4
        s.block((x - long * 0.60, y + np.cos(a) * r * 0.45, z + np.sin(a) * r * 0.45), (0.03, r * 0.27, 0.02 * r + 0.012), CARBON, np.stack([V(1, 0, 0), V(0, np.cos(a), np.sin(a)), V(0, -np.sin(a), np.cos(a))], 1))
    s.turned((x - long * 0.80, y, z), (-1, 0, 0), [(0, r * 0.945), (0, r * 0.965), (0.05 * long, r * 0.955), (0.05 * long, r * 0.93)], P.AMBER, sides=32)


def cannon(s, at, long, r):
    """A laser: a square-shouldered barrel with a red lens at the end."""
    x, y, z = at
    s.turned((x, y, z), (1, 0, 0), [(-0.1, r * 1.9), (long * 0.30, r * 1.8), (long * 0.33, r * 1.15), (long * 0.80, r * 1.05), (long * 0.80, r * 1.55), (long, r * 1.45), (long, r * 0.95), (long * 0.94, r * 0.6)],
             [NIGHT, NIGHT, STEEL, CARBON, NIGHT, CARBON, CARBON], sides=16)
    s.turned((x + long * 0.94, y, z), (1, 0, 0), [(0, r * 0.62), (0.02, 0)], RED, sides=12)


def ulysses(open_=False):
    """The multi-role fighter. Everything it has is in two pods, close in on either side of the pilot."""
    s = Ship(4, tile=5.0)
    s.open = open_
    pale = [(5, ASH), (2, SMOKE)]
    shell(s, [lens(-4.7, 0.78, 0.62, -0.62), lens(-3.4, 1.08, 0.90, -0.84), lens(0.2, 1.16, 1.00, -0.88), lens(2.4, 1.02, 0.80, -0.82), lens(4.2, 0.74, 0.42, -0.70, z=-0.05), lens(5.4, 0.40, 0.14, -0.46, z=-0.14)],
          pale, (2.2, 1.0), stripe=two_tone(lambda m: -3.05 < m[0] < -2.55), trim=((1, 0.80, 0.045, BLUE, -4.2, 1.6),))
    # The nose: what it sees with
    s.turned((5.36, 0, -0.30), (1, 0, 0), [(0, 0.30), (0.22, 0.24), (0.36, 0.13), (0.40, 0)], [CARBON, TINT, TINT], sides=24)
    s.turned((5.40, 0, -0.30), (1, 0, 0), [(0.0, 0.31), (0.05, 0.315), (0.09, 0.295)], BLUE, sides=24)
    # Somebody sitting in it
    P.cabin(s, [glass(4.62, 0.10, 0.50, 0.16, 0.24), glass(3.90, 0.30, 0.68, 0.62, 0.92), glass(2.75, 0.44, 0.76, 0.84, 1.26), glass(1.45, 0.52, 0.72, 0.82, 1.20), glass(0.55, 0.62, 0.54, 0.76, 0.98)], CARBON, r=0.035, glass=TINT)
    shell(s, [glass(0.62, 0.50, 0.58, 0.78, 1.02), glass(-1.2, 0.40, 0.52, 0.80, 1.10), glass(-3.6, 0.30, 0.34, 0.60, 0.86)], [(1, SMOKE)], (1.8, 0.8), greeble=0)
    # The end of the hull between the engines
    s.turned((-4.66, 0, 0), (-1, 0, 0), [(0, 0.52), (0.16, 0.46), (0.16, 0.30), (0.04, 0.26), (0.04, 0)], [NIGHT, CARBON, CARBON, P.EMBER], sides=24)
    start = len(s.quads)
    y0 = 1.68
    # A pod on each side: the engine at the back, two lasers at the front, and ten missiles underneath
    pod = lambda x, w, h, z=0.0: lens(x, w, h, -h, y=y0, z=z)
    shell(s, [pod(-5.1, 0.60, 0.60), pod(-4.2, 0.70, 0.70), pod(0.6, 0.66, 0.66), pod(2.2, 0.50, 0.46), pod(2.9, 0.34, 0.30)], pale, (2.4, 0.9), stripe=two_tone(lambda m: 0.55 < m[0] < 1.05), greeble=0.05, trim=((1, 0.92, 0.05, BLUE, -4.0, 0.3),))
    drive(s, (-5.1, y0, 0), 0.60, 1.15)
    for z in (0.15, -0.15):
        cannon(s, (2.7, y0, z), 2.0, 0.062)
    P.fairing(s, (-2.6, 0.86, 0.10), (-2.6, y0 - 0.5, 0.05), (1.5, 1.6), NIGHT, 0.17)
    P.fairing(s, (0.9, 0.86, 0.0), (0.9, y0 - 0.45, 0.0), (0.8, 0.9), NIGHT, 0.17)
    box = lambda x, w, h: P.cham(x, w, h, 0.12, y=y0, z=-0.88)
    shell(s, [box(-1.8, 0.34, 0.20), box(-1.2, 0.46, 0.29), box(1.1, 0.46, 0.29), box(1.35, 0.42, 0.26)], [(1, NIGHT)], (1.6, 0.8), greeble=0)
    for a in range(5):
        for b in range(2):
            at = (1.40, y0 - 0.32 + a * 0.16, -0.95 + b * 0.15)
            s.turned(at, (1, 0, 0), [(0, 0.066), (0.03, 0.066), (0.03, 0.052), (-0.05, 0.05)], [STEEL, STEEL, P.BLACK], sides=12)
            s.turned((at[0] - 0.05, at[1], at[2]), (1, 0, 0), [(0, 0.045), (0.05, 0.02), (0.06, 0)], WHITE, sides=10)
    # Two arms on each side, for turning with
    for up in (1, -1):
        P.outrigger(s, (-3.3, y0 + 0.38, up * 0.40), (-3.55, 2.86, up * 1.92), 1.22, brace=(0.95, 0, 0), paint=ASH)
    P.jets(s, (4.05, 0.86, -0.28), (0, 1, 0.05), 0.80, SMOKE)
    s.block((-4.35, y0 + 0.66, 0.0), (0.16, 0.05, 0.06), P.STARBOARD)
    s.mirrored(start)
    s.block((-4.35, -y0 - 0.665, 0.0), (0.165, 0.055, 0.065), P.PORT)
    for side in (1, -1):
        s.lettering("53", (-1.35, side * (y0 + 0.715), 0.02), (side, 0, 0), (0, 0, 1), 0.42, WHITE, lift=0.03, rows=26)
        # The Crows' mark: a beak and two feathers
        crow = [((-0.62, 0.02), (0.28, 0.20), (0.28, -0.12)), ((0.28, 0.20), (0.62, 0.02), (0.28, -0.06)), ((-0.30, 0.12), (-0.95, 0.34), (0.02, 0.18)), ((-0.36, -0.02), (-1.00, -0.02), (-0.02, -0.10))]
        for three in crow:
            s.tri(*[V(-2.45 + a * 0.42, side * (y0 + 0.745), 0.02 + b * 0.55) for a, b in three], WHITE, out=V(0, side, 0))
    W.soot(s, 0.3)
    for y in (y0, -y0):
        W.burn(s, (-6.1, y, 0), 0.7, 0.6, seed=y)
        W.burn(s, (4.6, y, 0), 0.5, 0.4, seed=y)
    W.campaign(s, 53, 0.13, 0.30)
    return s


def torpedo_body(s, at, size=1.0, live=True):
    """Twelve metres of it: a blunt seeker, a long warhead, and a drive that burns blue."""
    x, y, z = at
    k = size
    white, dark = PEARL, NIGHT
    r = 0.72 * k
    p = lambda a, b: (a * k, b * r)
    s.turned((x, y, z), (1, 0, 0), [p(-5.2, 0.80), p(-4.9, 0.96), p(-3.4, 1.0), p(-3.4, 1.05), p(-3.1, 1.05), p(-3.1, 1.0), p(1.2, 1.0), p(1.2, 1.04), p(1.9, 1.04), p(1.9, 1.0), p(4.2, 1.0), p(5.0, 0.88), p(5.55, 0.62), p(5.8, 0.30), p(5.84, 0)],
             [dark, dark, dark, P.ORANGE, P.ORANGE, white, white, P.RED, P.RED, white, dark, dark, TINT, TINT], sides=32)
    s.turned((x, y, z), (1, 0, 0), [p(4.55, 0.955), p(4.55, 0.985), p(4.70, 0.965), p(4.70, 0.93)], RED, sides=32)
    s.turned((x - 5.2 * k, y, z), (-1, 0, 0), [(0, r * 0.78), (0.75 * k, r * 0.92), (0.75 * k, r * 0.82), (0.2 * k, r * 0.55)], [STEEL, P.CARBON if hasattr(P, "CARBON") else CARBON, BLUE], sides=32)
    s.turned((x - 5.4 * k, y, z), (-1, 0, 0), [(0, r * 0.56), (0.05 * k, r * 0.3), (0.08 * k, 0)], Paint("cfeaff", 0, 0.4, 1.0), sides=24)
    for q in range(4):
        a = q * np.pi / 2 + np.pi / 4
        o = V(0, np.cos(a), np.sin(a))
        # A rail along each quarter, and four small jets that keep it straight
        P.capsule(s, V(x - 0.9 * k, y, z) + o * r * 1.04, (1, 0, 0), 0.075 * k, 3.6 * k, dark, sides=10)
        P.capsule(s, V(x + 3.3 * k, y, z) + o * r * 1.03, (1, 0, 0), 0.11 * k, 0.7 * k, STEEL, sides=10)
    if live:
        for q in (1, -1):
            s.lettering("EXERCISE", (x + 0.0 * k - 1.0 * k, y + q * r * 1.0, z), (q, 0, 0), (0, 0, 1), 0.52 * k, P.RED, lift=0.06 * k, rows=22)


def torpedo():
    s = Ship(77, tile=6.0)
    torpedo_body(s, (0, 0, 0))
    W.soot(s, 0.3)
    return s


def odysseus():
    """The light bomber: a crew of two, two torpedoes as long as a fighter, and engines to be somewhere else with."""
    s = Ship(22, tile=6.0)
    pale = [(5, SMOKE), (2, ASH)]
    band = lambda m: 1.2 < m[0] < 2.0 or -8.6 < m[0] < -8.0
    shell(s, [lens(-10.0, 1.55, 0.95, -0.80), lens(-8.2, 2.15, 1.30, -1.05), lens(-1.0, 2.35, 1.42, -1.10), lens(4.5, 2.05, 1.30, -1.12), lens(8.2, 1.50, 0.92, -1.08, z=-0.05), lens(10.8, 0.95, 0.42, -0.74, z=-0.16), lens(11.8, 0.50, 0.10, -0.42, z=-0.22)],
          pale, (2.8, 1.4), stripe=two_tone(band), greeble=0.05, trim=((1, 0.85, 0.08, BLUE, -9.0, 5.0),))
    s.turned((11.7, 0, -0.38), (1, 0, 0), [(0, 0.40), (0.30, 0.32), (0.50, 0.16), (0.55, 0)], [CARBON, TINT, TINT], sides=28)
    s.turned((11.74, 0, -0.38), (1, 0, 0), [(0, 0.41), (0.07, 0.415), (0.12, 0.39)], BLUE, sides=28)
    P.cabin(s, [glass(10.4, 0.14, 0.74, 0.22, 0.32), glass(9.3, 0.50, 1.06, 0.92, 1.30), glass(7.6, 0.80, 1.20, 1.28, 1.84), glass(5.7, 1.02, 1.12, 1.32, 1.84), glass(4.4, 1.12, 0.86, 1.26, 1.56)], CARBON, r=0.05, glass=TINT)
    shell(s, [glass(4.5, 0.95, 0.92, 1.28, 1.62), glass(1.0, 0.85, 0.86, 1.34, 1.80), glass(-5.5, 0.70, 0.60, 1.14, 1.56)], [(1, ASH)], (2.4, 1.0), greeble=0)
    # A turret behind them
    s.turned((-1.2, 0, 1.66), (0, 0, 1), [(-0.1, 0.70), (0.12, 0.72), (0.30, 0.64), (0.52, 0.42), (0.62, 0)], [NIGHT, SMOKE, SMOKE, SMOKE], sides=28)
    for y in (-0.18, 0.18):
        s.tube([(-1.6, y, 2.0), (-3.4, y, 2.16)], [0.075, 0.05], STEEL, sides=10)
    start = len(s.quads)
    # A torpedo under each shoulder, held by two arms and half inside a cradle
    ty, tz = 3.05, -0.55
    torpedo_body(s, (0.6, ty, tz), live=False)
    for x in (-2.6, 2.6):
        P.fairing(s, (x, 1.95, 0.15), (x, ty - 0.55, tz + 0.18), (1.15, 0.85), NIGHT, 0.20)
        s.turned((x, ty, tz), (1, 0, 0), [(-0.22, 0.73), (-0.18, 0.86), (0.18, 0.86), (0.22, 0.73)], NIGHT, sides=28)
    # Engines
    ey = 1.75
    pod = lambda x, w, h: lens(x, w, h, -h, y=ey, z=0.52)
    shell(s, [pod(-10.6, 0.82, 0.82), pod(-9.4, 0.98, 0.96), pod(-6.2, 0.92, 0.88), pod(-4.4, 0.52, 0.44)], pale, (2.2, 1.1), stripe=two_tone(lambda m: -9.9 < m[0] < -9.4), greeble=0.05)
    drive(s, (-10.6, ey, 0.52), 0.84, 1.55)
    for up in (1, -1):
        P.outrigger(s, (-7.6, 2.05, up * 0.30 + 0.1), (-8.0, 4.35, up * 2.25), 1.9, brace=(1.5, 0, 0), paint=ASH)
    P.jets(s, (7.7, 1.72, -0.10), (0, 1, 0.0), 1.35, SMOKE)
    s.block((-6.3, ey + 0.95, 0.52), (0.24, 0.06, 0.07), P.STARBOARD)
    s.mirrored(start)
    s.block((-6.3, -ey - 0.955, 0.52), (0.245, 0.065, 0.075), P.PORT)
    cannon(s, (9.6, 0, -0.98), 2.6, 0.09)
    for side in (1, -1):
        s.lettering("B-4", (-3.4, side * 2.40, -0.02), (side, 0, 0), (0, 0, 1), 0.50, WHITE, lift=0.03, rows=26)
    W.soot(s, 0.3)
    W.burn(s, (-12.0, -1.75, 0.5), 1.0, 0.6, (-12.0, 1.75, 0.5))
    W.campaign(s, 204, 0.2, 0.45)
    return s


def hermes():
    """What the officers go about in: quiet, clean, and with proper seats."""
    s = Ship(61, tile=6.0)
    white = [(6, PEARL), (1, Paint("c9c9c2", 0.12, 0.36, vary=0.02))]
    band = lambda m: -1.1 < m[2] - 0.2 < -0.72 and m[0] < 5.0 or -6.4 < m[0] < -6.0
    shell(s, [lens(-7.6, 1.45, 1.25, -1.10), lens(-6.0, 2.00, 1.70, -1.55), lens(0.5, 2.15, 1.85, -1.65), lens(4.4, 1.90, 1.55, -1.55), lens(7.0, 1.30, 0.85, -1.20, z=-0.15), lens(8.55, 0.56, 0.30, -0.66, z=-0.30)],
          white, (2.8, 1.2), last=False, stripe=lambda m, n: P.ORANGE if band(m) and abs(n[1]) > 0.5 else (NIGHT if n[2] < -0.55 else None), greeble=0, trim=((1, 0.98, 0.07, BLUE, -6.5, 4.0),))
    s.turned((8.5, 0, -0.49), (1, 0, 0), [(0, 0.50), (0.24, 0.40), (0.42, 0.20), (0.48, 0)], [CARBON, TINT, TINT], sides=28)
    s.turned((8.54, 0, -0.49), (1, 0, 0), [(0, 0.51), (0.07, 0.515), (0.12, 0.49)], BLUE, sides=28)
    P.cabin(s, [glass(7.9, 0.00, 0.70, 0.12, 0.26), glass(6.5, 0.45, 1.20, 1.00, 1.42), glass(4.9, 0.85, 1.42, 1.50, 2.02), glass(3.2, 1.10, 1.36, 1.62, 2.10)], CARBON, r=0.05, glass=TINT)
    shell(s, [glass(3.3, 1.0, 1.38, 1.62, 2.12), glass(0.5, 1.0, 1.10, 1.70, 2.20), glass(-5.0, 0.9, 0.70, 1.45, 1.90)], [(1, PEARL)], (2.6, 1.2), greeble=0)
    start = len(s.quads)
    for k in range(5):
        x = 2.2 - k * 1.45
        P.capsule(s, (x, 2.03, 0.42), (1, 0, 0), 0.24, 0.86, CARBON, sides=16)
        s.block((x, 2.24, 0.42), (0.27, 0.05, 0.13), P.WARM)
    ey = 2.55
    pod = lambda x, w, h: lens(x, w, h, -h, y=ey, z=-0.35)
    shell(s, [pod(-7.2, 0.70, 0.70), pod(-6.0, 0.84, 0.82), pod(-2.6, 0.72, 0.68), pod(-1.2, 0.36, 0.30)], white, (2.2, 1.0), stripe=two_tone(lambda m: -6.6 < m[0] < -6.2), greeble=0.04)
    drive(s, (-7.2, ey, -0.35), 0.72, 1.35)
    P.fairing(s, (-4.4, 1.8, -0.15), (-4.4, ey - 0.5, -0.30), (1.7, 1.5), NIGHT, 0.18)
    for up in (1, -1):
        P.outrigger(s, (-5.2, ey + 0.45, up * 0.32 - 0.35), (-5.5, 3.75, up * 2.0 - 0.1), 1.5, brace=(1.1, 0, 0), paint=PEARL)
    P.jets(s, (5.6, 1.72, -0.30), (0, 1, 0), 1.15, PEARL)
    # Two skids to stand on
    for x in (-3.4, 2.8):
        P.fairing(s, (x, 0.95, -1.35), (x, 1.45, -2.55), (0.42, 0.24), NIGHT, 0.35)
    P.capsule(s, (-0.3, 1.45, -2.62), (1, 0, 0), 0.13, 8.4, NIGHT, sides=12)
    s.block((-3.6, ey + 0.80, -0.35), (0.18, 0.05, 0.06), P.STARBOARD)
    s.mirrored(start)
    s.block((-3.6, -ey - 0.805, -0.35), (0.185, 0.055, 0.065), P.PORT)
    for side in (1, -1):
        s.lettering("UTA", (-0.9, side * 2.17, 0.98 - 1.12), (side, 0, 0), (0, 0, 1), 0.42, WHITE, lift=0.04, rows=26)
    W.soot(s, 0.3)
    return s


ALL = {"Ulysses": lambda: ulysses().save("Ulysses", reach=1.8, rays=64), "Odysseus": lambda: odysseus().save("Odysseus", reach=2.4, rays=64),
       "Hermes": lambda: hermes().save("Hermes", reach=2.4, rays=64), "Torpedo": lambda: torpedo().save("Torpedo", reach=1.2, rays=48)}
