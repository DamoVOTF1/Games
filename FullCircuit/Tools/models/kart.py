"""The kart, in the pieces that move or break. Everything is measured from the middle of the weight, on the ground, at the size it is
in the game, which is about one and a half times life.

The axles have to agree with Karts.ini: Wheelbase, WheelsApart, FrontShare and WheelRadius.
"""
import math

from kit import MAIN, SECOND, Model, egg, paint, pan

FRONT, REAR, SIDE, RADIUS = 0.946, -0.714, 0.81, 0.215
STEEL = (0.60, 0.62, 0.65)
DARK = (0.055, 0.058, 0.065)
BLACK = (0.025, 0.025, 0.028)
GLOSS = dict(rough=0.25)


def frame():
    m = Model("Kart_Frame")
    tube = dict(metal=0.75, rough=0.35, sides=8)
    # Two long rails, and what joins them
    for s in (1, -1):
        rail = [(1.12, 0.20 * s, 0.13), (0.72, 0.30 * s, 0.13), (0.10, 0.44 * s, 0.13), (-0.50, 0.42 * s, 0.13), (-1.05, 0.40 * s, 0.16)]
        for a, b in zip(rail, rail[1:]):
            m.tube(a, b, 0.028, STEEL, **tube)
        m.tube((0.946, 0.30 * s, 0.17), (0.946, (SIDE - 0.10) * s, 0.20), 0.024, STEEL, **tube)
        m.tube((0.80, 0.10 * s, 0.24), (0.90, (SIDE - 0.13) * s, 0.21), 0.012, STEEL, **tube)
        m.tube((-0.714, 0.40 * s, 0.14), (-0.714, 0.40 * s, 0.215), 0.045, DARK, sides=8)
        # Pedals
        m.box((1.02, 0.17 * s, 0.27), (0.03, 0.08, 0.17), STEEL, tip=-0.35, metal=0.7, rough=0.4)
    for x, y in ((1.12, 0.20), (0.40, 0.38), (-0.35, 0.42), (-1.05, 0.40)):
        m.tube((x, -y, 0.13), (x, y, 0.13), 0.026, STEEL, **tube)
    m.plate([(1.10, 0.20, 0.10), (0.70, 0.29, 0.10), (0.12, 0.42, 0.10), (0.12, -0.42, 0.10), (0.70, -0.29, 0.10), (1.10, -0.20, 0.10)], 0.018, (0.30, 0.31, 0.33), metal=0.4, rough=0.5)
    # The axle and its disc
    m.tube((-0.714, -0.74, 0.215), (-0.714, 0.74, 0.215), 0.034, STEEL, metal=0.9, rough=0.25, sides=12)
    m.tube((-0.714, 0.18, 0.215), (-0.714, 0.21, 0.215), 0.14, (0.35, 0.35, 0.37), metal=0.8, rough=0.35, sides=20)
    # Seat
    m.loft([pan(-0.30, 0.30, 0.27, 0.13, 3.0), pan(-0.31, 0.34, 0.33, 0.26, 3.0), pan(-0.36, 0.33, 0.35, 0.44, 3.0), pan(-0.36, 0.305, 0.325, 0.445, 3.0), pan(-0.31, 0.31, 0.30, 0.28, 3.0), pan(-0.30, 0.25, 0.23, 0.17, 3.0)], BLACK, rough=0.45, sharp=60)
    m.box((-0.62, 0, 0.55), (0.06, 0.56, 0.42), BLACK, bevel=0.025, tip=-0.30, rough=0.45)
    # Engine on the right, with its fins, pipe and silencer; the radiator on the left
    m.box((-0.50, -0.55, 0.27), (0.30, 0.22, 0.24), (0.42, 0.43, 0.45), bevel=0.03, metal=0.8, rough=0.4)
    for i in range(6):
        m.box((-0.46, -0.55, 0.40 + i * 0.026), (0.21, 0.22, 0.011), (0.55, 0.56, 0.58), metal=0.8, rough=0.35)
    m.box((-0.46, -0.55, 0.565), (0.10, 0.10, 0.03), (0.75, 0.12, 0.10))
    m.tube((-0.60, -0.55, 0.38), (-0.86, -0.50, 0.40), 0.045, (0.50, 0.38, 0.28), metal=0.9, rough=0.35, sides=12)
    m.tube((-0.86, -0.50, 0.40), (-1.04, -0.22, 0.40), 0.070, (0.45, 0.45, 0.47), metal=0.9, rough=0.35, sides=12)
    m.box((-0.38, 0.56, 0.36), (0.10, 0.22, 0.40), (0.50, 0.52, 0.55), metal=0.6, rough=0.45, tip=0.15)
    m.box((-0.325, 0.56, 0.37), (0.01, 0.18, 0.34), DARK, tip=0.15)
    # The tank between the legs, and what holds the steering wheel up
    m.box((0.46, 0, 0.19), (0.30, 0.20, 0.17), (0.86, 0.84, 0.78), bevel=0.03, rough=0.5)
    m.tube((0.70, 0, 0.14), (0.26, 0, 0.56), 0.020, STEEL, **tube)
    m.save()


def steering():
    m = Model("Kart_Steering")
    r = 0.165
    points = [(0, r * math.cos(a), r * math.sin(a)) for a in [2 * math.pi * k / 20 for k in range(21)]]
    for a, b in zip(points, points[1:]):
        m.tube(a, b, 0.019, BLACK, sides=7, rough=0.7)
    m.box((0, 0, 0), (0.03, 0.10, 0.09), DARK, bevel=0.01)
    m.box((0.005, 0, 0.0), (0.016, 0.30, 0.035), (0.30, 0.31, 0.33), metal=0.6)
    m.box((-0.018, 0, 0.03), (0.006, 0.09, 0.05), (0.10, 0.30, 0.20), rough=0.1)
    m.save()


def nose():
    m = Model("Kart_Nose")
    # A wide lip in front, swept back at the ends, and the panel that stands up in front of the wheel
    rings = []
    for k in range(11):
        t = k / 5 - 1
        y = 0.86 * t
        sweep = 0.27 * abs(t) ** 2.2
        thin = 1 - 0.30 * abs(t) ** 3
        x0, x1 = 1.475 - sweep, 1.10 - sweep * 0.75
        rings.append([(x0, y, 0.12), (x0 - 0.015, y, 0.12 + 0.11 * thin), (x0 - 0.08, y, 0.12 + 0.175 * thin), (x1 + 0.05, y, 0.12 + 0.21 * thin), (x1, y, 0.12 + 0.17 * thin), (x1, y, 0.09), (x0 - 0.05, y, 0.075)])
    m.loft(rings, MAIN, sharp=50, **GLOSS)
    stripe = []
    for k in range(5):
        y = 0.20 * (k / 2 - 1)
        stripe.append([(1.405, y, 0.302), (1.27, y, 0.325), (1.14, y, 0.338)])
    m.loft(stripe, SECOND, closed=False, caps=False, **GLOSS)
    panel = lambda y, inset: [(1.10, y * 0.80, 0.30), (0.98, y, 0.42), (0.80, y * 0.96, 0.58 - inset), (0.62, y * 0.70, 0.66 - inset)]
    m.loft([panel(-0.24, 0.02), panel(-0.12, 0.0), panel(0.0, -0.01), panel(0.12, 0.0), panel(0.24, 0.02)], SECOND, closed=False, caps=False, **GLOSS)
    m.loft([[(p[0] - 0.012, p[1], p[2] - 0.015) for p in panel(y, i)] for y, i in ((0.24, 0.02), (0.12, 0.0), (0.0, -0.01), (-0.12, 0.0), (-0.24, 0.02))], DARK, closed=False, caps=False)
    m.box((0.90, 0, 0.515), (0.17, 0.26, 0.012), MAIN, tip=0.72, rough=0.3)
    for s in (1, -1):
        m.tube((1.05, 0.16 * s, 0.14), (1.30, 0.40 * s, 0.17), 0.022, STEEL, metal=0.7, rough=0.4)
    m.save()


def pod(name, s):
    m = Model(name)
    long = [(0.66, 0.05, 0.045), (0.60, 0.13, 0.090), (0.40, 0.185, 0.115), (0.0, 0.195, 0.120), (-0.30, 0.185, 0.115), (-0.44, 0.13, 0.095), (-0.47, 0.08, 0.060)]
    rings = [[(p[0], p[1] + (0.795 + 0.01 * i) * s, p[2]) for p in egg(x, w, h, 0.215, 3.6, 18)] for i, (x, w, h) in enumerate(long)]
    m.loft(rings, MAIN, sharp=50, **GLOSS)
    m.box((0.04, 0.80 * s, 0.340), (0.52, 0.20, 0.008), SECOND, **GLOSS)
    for x in (0.36, -0.20):
        m.tube((x, 0.42 * s, 0.14), (x, 0.78 * s, 0.19), 0.020, STEEL, metal=0.7, rough=0.4)
    m.save()


def rear():
    m = Model("Kart_Rear")
    rings = []
    for k in range(9):
        t = k / 4 - 1
        y = 0.94 * t
        fold = 0.10 * abs(t) ** 4
        rings.append([(-1.10 + fold, y, 0.13), (-1.10 + fold, y, 0.36), (-1.18 + fold, y, 0.40), (-1.34 + fold, y, 0.385), (-1.39 + fold, y, 0.32), (-1.39 + fold, y, 0.17), (-1.32 + fold, y, 0.12)])
    m.loft(rings, MAIN, sharp=45, **GLOSS)
    m.box((-1.25, 0, 0.402), (0.12, 0.44, 0.014), SECOND, rough=0.3)
    for s in (1, -1):
        m.box((-1.25, 0.56 * s, 0.405), (0.17, 0.44, 0.035), BLACK, bevel=0.01)
        m.tube((-1.00, 0.36 * s, 0.17), (-1.20, 0.36 * s, 0.22), 0.024, STEEL, metal=0.7, rough=0.4)
    m.save()


def lights():
    """Big enough to be seen from the sky, on top of the back bumper."""
    m = Model("Kart_Light")
    for s in (1, -1):
        m.box((-1.25, 0.56 * s, 0.430), (0.125, 0.39, 0.03), (1.0, 1.0, 1.0), bevel=0.01)
        m.box((-1.398, 0.56 * s, 0.30), (0.012, 0.34, 0.07), (1.0, 1.0, 1.0))
    m.save()


def wheel(name, width):
    m = Model(name)
    h, r = width / 2, RADIUS
    m.spun([(0.135, -h * 0.92), (0.190, -h), (0.208, -h * 0.90), (r, -h * 0.72), (r, h * 0.72), (0.208, h * 0.90), (0.190, h), (0.135, h * 0.92), (0.130, 0.0), (0.135, -h * 0.92)], (0.030, 0.030, 0.034), sides=28, sharp=40, rough=0.85)
    for s in (1, -1):
        m.spun([(0.150, h * 0.975 * s), (0.150, h * 0.995 * s), (0.172, h * 1.003 * s), (0.172, h * 0.985 * s), (0.150, h * 0.975 * s)], (0.92, 0.75, 0.15), sides=28, rough=0.6)
    for k in range(3):
        a = 2 * math.pi * k / 3
        m.box((r * 0.996 * math.cos(a), 0, r * 0.996 * math.sin(a)), (0.008, h * 1.25, 0.05), (0.19, 0.19, 0.20), tip=-a, rough=0.8)
    m.spun([(0.128, -h * 0.80), (0.135, -h * 0.92), (0.135, h * 0.92), (0.128, h * 0.80), (0.128, -h * 0.80)], (0.75, 0.62, 0.30), sides=28, metal=0.9, rough=0.3)
    m.tube((0, -h * 0.8, 0), (0, h * 0.8, 0), 0.040, STEEL, sides=12, metal=0.8, rough=0.4)
    for k in range(3):
        a = 2 * math.pi * k / 3 + 0.5
        for s in (1, -1):
            m.box((0.08 * math.cos(a), h * 0.6 * s, 0.08 * math.sin(a)), (0.12, 0.025, 0.045), (0.72, 0.60, 0.30), tip=-a, metal=0.85, rough=0.32)
    m.save()


def make():
    for each in (frame, steering, nose, rear, lights):
        each()
    pod("Kart_PodLeft", 1)
    pod("Kart_PodRight", -1)
    wheel("Kart_WheelFront", 0.21)
    wheel("Kart_WheelRear", 0.31)
