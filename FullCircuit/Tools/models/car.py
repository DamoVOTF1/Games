"""The racing car, in the pieces that move by themselves. Everything is measured from the middle of the weight, on the ground.

The axles have to agree with Cars.ini: Wheelbase, WheelsApart and FrontShare.
"""
from kit import MAIN, SECOND, Model, egg, pan, paint, shifted

FRONT, REAR, SIDE, RADIUS = 1.662, -1.388, 0.81, 0.31
CARBON = (0.045, 0.048, 0.055)
STEEL = (0.62, 0.64, 0.67)


def body():
    m = Model("Car_Body")
    gloss = dict(rough=0.22)
    # The tub, from the tip of the nose to the gearbox
    m.loft([egg(2.43, 0.055, 0.035, 0.225, 2.2), egg(2.24, 0.115, 0.060, 0.245), egg(1.80, 0.165, 0.100, 0.290), egg(1.35, 0.205, 0.140, 0.345), egg(0.90, 0.255, 0.180, 0.370),
            egg(0.55, 0.300, 0.205, 0.375), egg(0.10, 0.330, 0.215, 0.370), egg(-0.30, 0.335, 0.225, 0.375), egg(-0.80, 0.290, 0.225, 0.370), egg(-1.30, 0.200, 0.180, 0.340),
            egg(-1.75, 0.120, 0.110, 0.300), egg(-1.98, 0.080, 0.070, 0.290)], MAIN, **gloss)
    # A stripe down the nose, sitting just proud of it
    top = lambda x, w, z: [(x, w, z), (x, w * 0.4, z + 0.012), (x, -w * 0.4, z + 0.012), (x, -w, z)]
    m.loft([top(2.30, 0.035, 0.268), top(2.10, 0.052, 0.306), top(1.80, 0.065, 0.386), top(1.35, 0.080, 0.480), top(0.92, 0.095, 0.545)], SECOND, closed=False, caps=False, **gloss)
    # Engine cover and the scoop above the driver's head
    m.loft([egg(-0.36, 0.125, 0.150, 0.690, 2.4), egg(-0.46, 0.150, 0.200, 0.670, 2.4), egg(-0.80, 0.135, 0.200, 0.610, 2.2), egg(-1.20, 0.085, 0.160, 0.530, 2.0), egg(-1.65, 0.030, 0.100, 0.430, 2.0)], MAIN, **gloss)
    m.loft([egg(-0.345, 0.090, 0.105, 0.705, 2.4), egg(-0.40, 0.085, 0.100, 0.705, 2.4)], (0.01, 0.01, 0.012), rough=0.9)
    m.loft([top(-0.47, 0.030, 0.868), top(-0.80, 0.030, 0.808), top(-1.20, 0.022, 0.688), top(-1.62, 0.012, 0.530)], SECOND, closed=False, caps=False, **gloss)
    # Side pods
    for s in (1, -1):
        pod = lambda x, w, h, y, z: shifted(egg(x, w, h, z, 3.4), y * s)
        m.loft([pod(0.52, 0.150, 0.130, 0.470, 0.330), pod(0.42, 0.205, 0.165, 0.475, 0.325), pod(0.05, 0.225, 0.170, 0.465, 0.315), pod(-0.50, 0.200, 0.150, 0.430, 0.290),
                pod(-0.95, 0.130, 0.110, 0.340, 0.260), pod(-1.25, 0.060, 0.070, 0.250, 0.240)], MAIN, **gloss)
        m.loft([pod(0.530, 0.115, 0.095, 0.475, 0.335), pod(0.50, 0.110, 0.090, 0.475, 0.335)], (0.012, 0.012, 0.015), rough=0.9)
        # A slash of the second colour across the top of each
        m.loft([[(x + 0.21 - d, y * s, z + 0.006) for y, z in ((0.300, 0.452), (0.40, 0.488), (0.50, 0.488), (0.60, 0.462), (0.645, 0.420))] for x, d in ((0.05, 0.10), (-0.14, 0.10))], SECOND, closed=False, caps=False, **gloss)
        # Mirrors
        m.box((0.50, 0.50 * s, 0.600), (0.07, 0.15, 0.065), SECOND, bevel=0.015, **gloss)
        m.tube((0.50, 0.30 * s, 0.52), (0.50, 0.46 * s, 0.59), 0.010, CARBON)
        # Arms out to the wheels, and what turns them
        for x, base in ((FRONT, 0.17), (REAR, 0.16)):
            for dx in (0.26, -0.22):
                m.tube((x + dx, base * s, 0.40), (x, (SIDE - 0.14) * s, 0.40), 0.014, CARBON, sides=6)
                m.tube((x + dx, base * s, 0.21), (x, (SIDE - 0.14) * s, 0.20), 0.014, CARBON, sides=6)
            m.tube((x, base * s, 0.44), (x, (SIDE - 0.16) * s, 0.24), 0.012, STEEL, sides=6, metal=0.8, rough=0.35)
        m.tube((REAR, 0.10 * s, 0.31), (REAR, (SIDE - 0.10) * s, 0.31), 0.024, STEEL, metal=0.8, rough=0.35)
        m.tube((-1.05, 0.13 * s, 0.38), (-1.92, 0.15 * s, 0.33), 0.034, (0.55, 0.42, 0.30), sides=10, metal=0.9, rough=0.4)
    # The floor, wide between the wheels and narrow by them, with a diffuser at the back
    floor = [(1.05, 0.22), (0.85, 0.60), (0.55, 0.76), (-0.75, 0.76), (-0.98, 0.52), (-1.72, 0.47), (-2.02, 0.47)]
    m.plate([(x, y, 0.075) for x, y in floor] + [(x, -y, 0.075) for x, y in reversed(floor)], 0.035, CARBON, rough=0.45)
    for y in (-0.30, -0.10, 0.10, 0.30):
        m.box((-1.92, y, 0.13), (0.30, 0.012, 0.10), CARBON, rough=0.45)
    # Where the driver sits: a dark hole with padding round it, and a hoop over the top
    m.loft([pan(0.10, 0.44, 0.225, 0.555), pan(0.10, 0.425, 0.215, 0.606), pan(0.10, 0.385, 0.180, 0.602), pan(0.10, 0.375, 0.165, 0.50)], (0.022, 0.022, 0.027), rough=0.85)
    m.box((0.36, 0, 0.605), (0.05, 0.24, 0.05), (0.02, 0.02, 0.02), bevel=0.012, rough=0.6)
    hoop = [(0.62, 0.0, 0.565), (0.60, 0.0, 0.76), (0.42, 0.19, 0.80), (0.10, 0.245, 0.80), (-0.22, 0.20, 0.76), (-0.36, 0.14, 0.66)]
    for s in (1, -1):
        for a, b in zip(hoop, hoop[1:]):
            if a[1] == 0 and b[1] == 0 and s < 0:
                continue
            m.tube((a[0], a[1] * s, a[2]), (b[0], b[1] * s, b[2]), 0.024, CARBON, sides=8, rough=0.35)
    # Gearbox and the light on the back
    m.box((-2.02, 0, 0.31), (0.20, 0.13, 0.14), CARBON, bevel=0.02)
    m.box((-2.125, 0, 0.33), (0.02, 0.08, 0.08), (0.30, 0.01, 0.01), bevel=0.006, rough=0.3)
    m.save()


def blade(m, x, z, half, chord, lift, colour, thick=0.020, sweep=0.0, drop=0.0, **look):
    """A wing: a thin curved plank from side to side, higher at the back by lift."""
    rings = []
    for k in range(9):
        t = k / 4 - 1
        y = half * t
        back = sweep * abs(t)
        low = drop * abs(t) ** 2
        front, rear = x + chord / 2 - back, x - chord / 2 - back * 0.4
        mid = (front + rear) / 2
        rings.append([(front, y, z + low), (mid, y, z + lift * 0.32 + thick + low), (rear, y, z + lift + low), (rear, y, z + lift - 0.006 + low), (mid, y, z + lift * 0.32 + low), (front, y, z - 0.008 + low)])
    m.loft(rings, colour, sharp=50, **look)


def front_wing():
    m = Model("Car_FrontWing")
    look = dict(rough=0.25)
    blade(m, 2.35, 0.095, 0.93, 0.26, 0.025, CARBON, sweep=0.16, **look)
    blade(m, 2.17, 0.125, 0.93, 0.15, 0.050, SECOND, sweep=0.12, **look)
    blade(m, 2.05, 0.170, 0.90, 0.11, 0.055, MAIN, sweep=0.09, **look)
    for s in (1, -1):
        m.box((2.17, 0.945 * s, 0.165), (0.40, 0.018, 0.19), SECOND, bevel=0.005, taper=(0.8, 1.0), **look)
        m.tube((2.29, 0.070 * s, 0.23), (2.29, 0.10 * s, 0.11), 0.018, CARBON, sides=6)
    m.save()


def rear_wing():
    m = Model("Car_RearWing")
    look = dict(rough=0.25)
    blade(m, -2.12, 0.770, 0.58, 0.32, 0.060, SECOND, thick=0.024, **look)
    blade(m, -2.31, 0.850, 0.58, 0.13, 0.060, MAIN, thick=0.014, **look)
    blade(m, -2.10, 0.420, 0.56, 0.18, 0.030, CARBON, **look)
    for s in (1, -1):
        m.box((-2.15, 0.59 * s, 0.655), (0.46, 0.020, 0.56), SECOND, bevel=0.006, taper=(0.92, 1.0), **look)
    m.box((-2.05, 0, 0.56), (0.12, 0.026, 0.42), CARBON, tip=0.15)
    m.save()


def wheel(name, width):
    m = Model(name)
    h = width / 2
    rubber = (0.030, 0.030, 0.034)
    m.spun([(0.205, -h * 0.90), (0.285, -h), (0.304, -h * 0.90), (RADIUS, -h * 0.55), (RADIUS, h * 0.55), (0.304, h * 0.90), (0.285, h), (0.205, h * 0.90), (0.200, 0.0), (0.205, -h * 0.90)], rubber, sides=32, sharp=40, rough=0.88)
    # A coloured band on the wall, and marks across the tread that show it turning from above
    for s in (1, -1):
        m.spun([(0.232, h * 0.965 * s), (0.232, h * 0.99 * s), (0.262, h * 1.002 * s), (0.262, h * 0.975 * s), (0.232, h * 0.965 * s)], SECOND, sides=32, rough=0.6)
    import math
    for k in range(3):
        a = 2 * math.pi * k / 3
        for wide in (-0.5, 0.5):
            m.box((RADIUS * 0.997 * math.cos(a), h * wide, RADIUS * 0.997 * math.sin(a)), (0.010, h * 0.62, 0.075), (0.20, 0.20, 0.21), tip=-a, rough=0.8)
    # Rim and spokes, on both faces
    m.spun([(0.198, -h * 0.85), (0.205, -h * 0.90), (0.205, h * 0.90), (0.198, h * 0.85), (0.198, -h * 0.85)], STEEL, sides=32, metal=0.9, rough=0.3)
    m.tube((0, -h * 0.7, 0), (0, h * 0.7, 0), 0.045, (0.12, 0.12, 0.13), sides=14, metal=0.8, rough=0.4)
    for k in range(7):
        a = 2 * math.pi * k / 7
        for s in (1, -1):
            m.box((0.12 * math.cos(a), h * 0.62 * s, 0.12 * math.sin(a)), (0.165, 0.030, 0.034), (0.30, 0.31, 0.33), tip=-a, metal=0.85, rough=0.32)
    m.save()


def helmet():
    """Turns by itself, so it is measured from the driver's neck."""
    m = Model("Car_Helmet")
    m.ball((0.0, 0, 0.115), (0.150, 0.122, 0.135), SECOND, detail=3, rough=0.18)
    m.loft([egg(0.030, 0.127, 0.040, 0.125, 2.0), egg(0.120, 0.090, 0.040, 0.125, 2.0), egg(0.156, 0.030, 0.032, 0.122, 2.0)], (0.02, 0.03, 0.05), rough=0.08)
    m.box((-0.02, 0, 0.247), (0.21, 0.055, 0.018), MAIN, bevel=0.006, rough=0.2)
    m.box((-0.03, 0, -0.02), (0.20, 0.36, 0.13), MAIN, bevel=0.05, taper=(0.7, 0.75), rough=0.7)
    for s in (1, -1):
        m.tube((0.02, 0.17 * s, -0.03), (0.33, 0.10 * s, 0.00), 0.042, MAIN, end=0.034, rough=0.7)
    m.save()


def glow():
    """The brake light, bright enough to be seen from the sky."""
    m = Model("Car_Light")
    m.box((-2.145, 0, 0.33), (0.03, 0.11, 0.10), (1.0, 1.0, 1.0), bevel=0.008)
    m.box((-2.40, 0, 0.905), (0.03, 0.70, 0.02), (1.0, 1.0, 1.0))
    m.save()


def make():
    body()
    front_wing()
    rear_wing()
    wheel("Car_WheelFront", 0.29)
    wheel("Car_WheelRear", 0.37)
    helmet()
    glow()
