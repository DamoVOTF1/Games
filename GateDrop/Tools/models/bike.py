"""The bikes and the people on them. Everything is in centimetres.

The bike stands with its wheels on the ground and the middle of its wheelbase at 0. Parts that move have a middle of their own,
which Source/GateDrop/Riders/Pose.cpp knows about: change one and change the other.
"""
import numpy as np

import hard
from kit import V, Finish, Sculpt, ball, both, box, curve, cut, disc, melt, mirror, moved, outline, path, ring, rod, smax, turn

MAIN = lambda **k: Finish("F4F4F4", rough=0.34, tint=1.0, second="DADADA", grain=30, amount=0.35, **k)
SECOND = lambda **k: Finish("F4F4F4", rough=0.38, tint=0.5, second="DADADA", grain=30, amount=0.35, **k)
WHITE = Finish("F2F1EC", rough=0.4, second="CFCBC0", grain=20)
BLACK = Finish("17181A", rough=0.55, second="0E0F10", grain=14)
RUBBER = Finish("1B1A19", rough=0.92, second="3A2C22", grain=7, amount=0.7)
STEEL = Finish("8E9296", rough=0.36, metal=0.85, second="5C5F63", grain=10)
ALLOY = Finish("B9BDC2", rough=0.42, metal=0.8, second="7E8287", grain=16)
CASE = Finish("4B4E52", rough=0.5, metal=0.6, second="303236", grain=9)
TITAN = Finish("A79A8A", rough=0.3, metal=0.9, second="6F6A78", grain=12)
GOLD = Finish("C99A3E", rough=0.3, metal=0.85, second="8F6B2A", grain=20)

PIVOT = V(-12, 0, 42)
CLAMP = V(48.5, 0, 93.5)
REAR = V(-70, 0, 33.5)
FRONT = V(78, 0, 35.5)


def plate(points, middle, thick, soft=1.0):
    """Flat plastic, cut out as drawn from the side and bent outwards by middle(x, z)."""
    shape = outline(points)
    return lambda p: smax(shape(p[:, [0, 2]]) - soft, np.abs(p[:, 1] - middle(p[:, 0], p[:, 2])) - thick, 0.8)


def strip(points, width, thick, bow=0.0):
    """A mudguard: a line drawn from the side, made as wide as width. bow drops the edges."""
    pts = np.array(points, float)
    w = np.broadcast_to(np.array(width, float), len(pts))

    def f(p):
        q = np.stack([p[:, 0], p[:, 2] + bow * (p[:, 1] / w.max()) ** 2], -1)
        best = np.full(len(p), 1e9)
        out = np.full(len(p), 1e9)
        for a, b, wa, wb in zip(pts, pts[1:], w, w[1:]):
            t = np.clip(((q - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
            d = np.linalg.norm(q - a - t[:, None] * (b - a), axis=-1)
            near = d < best
            best = np.where(near, d, best)
            out = np.where(near, np.abs(p[:, 1]) - (wa + (wb - wa) * t), out)
        return smax(best - thick, out, 1.2)
    return f


def body():
    s = Sculpt()
    # Engine
    s.add(melt(box((2, 0, 41), (17, 10, 12), soft=5), box((-12, 0, 48), (9, 9, 9), soft=4), 4), CASE)
    s.add(box((13, 0, 62), (9, 8, 10), turn((0, 1, 0), 9), 1.5), CASE)
    for k in range(4):
        s.add(box((13 + k * 0.6, 0, 56 + 4 * k), (10.5, 9.4, 0.8), turn((0, 1, 0), 9), 0.4), ALLOY)
    s.add(box((16, 0, 76), (9, 8.5, 4.5), turn((0, 1, 0), 9), 2), BLACK)
    s.add(disc((-2, 11.5, 42), 9.5, 3, 1, 1.4), ALLOY)
    s.add(disc((-2, 14, 42), 6, 1.4, 1, 0.6), SECOND())
    s.add(disc((8, -11.5, 40), 8.5, 3, 1, 1.4), ALLOY)
    s.add(both(box((14, 0, 29), (18, 11, 4), soft=2), lambda p: 33 - p[:, 2] - 8, 1), BLACK)
    # Frame
    s.add(mirror(path([(45, 5, 91), (18, 13, 79), (-10, 13, 64), (-14, 12, 40)], [3.4, 3.8, 3.4, 3.2])), ALLOY)
    s.add(path([(46, 0, 84), (31, 0, 50), (22, 0, 32)], [2.8, 2.4, 2.4]), ALLOY)
    s.add(rod((50.5, 0, 98), (43, 0, 80), 4.2), ALLOY)
    s.add(mirror(path([(-10, 7, 70), (-34, 7, 84), (-56, 6, 90)], [1.5, 1.4, 1.2])), ALLOY)
    s.add(mirror(rod((-14, 7, 56), (-48, 6, 86), 1.3)), ALLOY)
    s.add(box((-22, 0, 77), (15, 7, 11), soft=3), BLACK)
    # Shock
    s.add(rod((-15, 0, 48), (-19, 0, 76), 2), STEEL)
    for k in range(6):
        s.add(ring((-15.6 - 0.6 * k, 0, 52 + 3.8 * k), 4.2, 1.0), SECOND())
    # Radiators and shrouds
    s.add(mirror(box((34, 13, 78), (3, 5, 13), turn((0, 1, 0), -14), 1)), BLACK)
    flare = lambda x, z: 12.5 + 7.5 * np.clip((x + 6) / 50, 0, 1) ** 1.3 - 0.0045 * (z - 80) ** 2
    s.add(mirror(plate([(50, 76), (45, 88), (30, 96), (4, 97), (-10, 88), (10, 80), (24, 64), (34, 58), (41, 63)], flare, 1.0)), MAIN())
    s.add(mirror(plate([(44, 74), (38, 83), (14, 88), (20, 80), (32, 65)], lambda x, z: flare(x, z) + 0.8, 0.9)), SECOND())
    # Tank and seat
    s.add(melt(ball((22, 0, 90), (21, 12.5, 9)), rod((34, 0, 92), (44, 0, 90), 5.5), 6), BLACK)
    s.add(disc((26, 0, 99), 3.6, 2, 2, 1), SECOND())
    seat = curve([(28, 0, 99), (10, 0, 95.5), (-14, 0, 93), (-38, 0, 95), (-58, 0, 99)], 10)
    s.add(both(path(seat, [6.2, 7, 7.6, 8, 8.4, 8.8, 9, 8.8, 8, 7]), lambda p: 87.5 - p[:, 2], 3), Finish("202225", rough=0.85, second="2C2F33", grain=5))
    # Side plates and mudguard
    side = lambda x, z: 11.5 + 0.02 * (x + 30) + 0.10 * (88 - z)
    s.add(mirror(plate([(-6, 86), (-30, 90), (-54, 93), (-58, 88), (-42, 76), (-22, 64), (-9, 66)], side, 1.0)), WHITE)
    s.add(strip([(-40, 91), (-62, 95), (-84, 100), (-103, 106)], [9, 9.5, 8.5, 6.5], 1.1, 2.5), MAIN())
    s.add(strip([(-46, 88), (-70, 91), (-86, 96)], [6.5, 6, 4], 1.6, 1), BLACK)
    # Exhaust, on the right
    s.add(path(curve([(20, 6, 71), (33, 9, 66), (34, 13, 48), (22, 16, 33), (0, 17.5, 32), (-16, 16.5, 44), (-28, 15, 66)], 16), [2.3] * 16), TITAN)
    s.add(rod((-29, 15.5, 69), (-72, 16.5, 85), 5.4, 6.0), TITAN)
    s.add(rod((-70, 16.4, 84.3), (-78, 16.6, 87.2), 5.9, 3.8), BLACK)
    s.add(rod((-33, 15.6, 70.5), (-37, 15.7, 72), 6.2), SECOND())
    # Pegs and levers
    s.add(mirror(rod((-11, 12, 37), (-11, 25, 38.5), 1.7)), STEEL)
    s.add(path([(2, 14, 38), (8, 20, 34), (13, 21, 36)], [1, 1, 1]), STEEL)
    s.add(path([(-2, -13, 40), (10, -18, 42), (15, -21, 42)], [1, 1, 1]), STEEL)
    return s.carve((-108, -26, 22), (58, 28, 112), 1.15, 9000, weather=0.15)


def swing():
    s = Sculpt()
    s.add(mirror(path([(0, 7.5, 0), (-26, 9.5, -3), (-60, 8.5, -8.5)], [3.6, 3.4, 2.4])), ALLOY)
    s.add(box((-6, 0, 0), (5, 9, 4), soft=2), ALLOY)
    s.add(rod((-58, -13, -8.5), (-58, 13, -8.5), 1.6), STEEL)
    s.add(disc((-58, -10.5, -8.5), 11.5, 0.6, 1), SECOND())
    chain = lambda y: path([(3, y, 4), (-58, y, 2.6)], [1.1, 1.1])
    s.add(chain(-10.5), CASE)
    s.add(path([(3, -10.5, -4), (-58, -10.5, -19.6)], [1.1, 1.1]), CASE)
    s.add(disc((-58, 8.8, -8.5), 11, 0.5, 1), STEEL)
    s.add(box((-52, 10, -2), (5, 2, 4), soft=1), BLACK)
    return s.carve((-74, -16, -24), (8, 16, 10), 0.9, 1500, weather=0.2)


def wheel(radius, tyre, squash, lumps, sprocket):
    s = Sculpt()
    r = radius - tyre

    def carcass(p):
        out = np.hypot(p[:, 0], p[:, 2]) - r
        return np.hypot(out, p[:, 1] / squash) - tyre * 0.86

    def knobs(p):
        # The same block over and over, going round, in three rows.
        a = np.arctan2(p[:, 2], p[:, 0]) * lumps / (2 * np.pi)
        far = np.hypot(p[:, 0], p[:, 2])
        best = None
        for row, shift in ((-0.62, 0.5), (0.0, 0.0), (0.62, 0.5)):
            u = (a + shift - np.round(a + shift)) * 2 * np.pi / lumps * far
            up = np.cos(row * 1.2) * tyre * 0.86 + r
            q = np.stack([np.abs(u) - np.pi * radius / lumps * 0.52, np.abs(p[:, 1] - row * tyre * squash * 1.05) - tyre * squash * 0.23, np.abs(far - up - 0.4) - 1.7], -1)
            d = np.linalg.norm(np.maximum(q, 0), axis=-1) + np.minimum(q.max(-1), 0)
            best = d if best is None else np.minimum(best, d)
        return best
    s.add(lambda p: np.minimum(carcass(p), knobs(p)), RUBBER)
    rim = lambda p: smax(np.abs(np.hypot(p[:, 0], p[:, 2]) - (r - tyre * 0.72)) - 1.7, np.abs(p[:, 1]) - tyre * squash * 0.62, 0.5)
    s.add(rim, BLACK)
    s.add(disc((0, 0, 0), 4.6, 7, 1, 1), SECOND())
    s.add(disc((0, 0, 0), 2, 9, 1, 0.4), STEEL)
    solid = s.carve((-radius - 2, -10, -radius - 2), (radius + 2, 10, radius + 2), 0.95, 2600, weather=0.1)
    spokes = []
    for k in range(18):
        a = k / 18 * 2 * np.pi
        b = a + (0.35 if k % 2 else -0.35)
        y = 4.5 if k % 4 < 2 else -4.5
        reach = r - tyre * 0.72
        spokes.append(hard.tube([(4 * np.cos(b), y, 4 * np.sin(b)), (reach * np.cos(a), y * 0.2, reach * np.sin(a))], 0.32, STEEL, 3))
    return hard.join(solid, spokes)


def front():
    """Everything the handlebars turn, but for what goes up and down with the wheel. The middle is the steering head."""
    at = lambda *p: tuple(V(*p) - CLAMP)
    s = Sculpt()
    way = (CLAMP - FRONT) / np.linalg.norm(CLAMP - FRONT)
    for y in (-9.5, 9.5):
        top, low = FRONT + way * 72, FRONT + way * 34
        s.add(rod(at(top[0] + 6, y, top[2]), at(low[0] + 6, y, low[2]), 2.6), BLACK)
        s.add(rod(at(low[0] + 6, y, low[2]), at(FRONT[0] + 6 + way[0] * 14, y, FRONT[2] + way[2] * 14), 2.0), GOLD)
    s.add(box(at(51, 0, 99), (5, 13, 1.7), turn((0, 1, 0), 26), 1), ALLOY)
    s.add(box(at(57, 0, 84), (5, 13, 1.9), turn((0, 1, 0), 26), 1), ALLOY)
    bar = curve([(37, -39, 111), (40, -26, 111), (47, -12, 105), (47, 12, 105), (40, 26, 111), (37, 39, 111)], 16)
    s.add(path([at(*p) for p in bar], [1.25] * 16), STEEL)
    s.add(box(at(46.5, 0, 107.5), (3.2, 10, 2.8), soft=1.6), SECOND())
    s.add(mirror(rod(at(38.4, 27, 111), at(37, 40, 111), 1.9)), BLACK)
    s.add(mirror(path([at(42, 25, 111), at(45.5, 31, 110), at(44, 40, 109.5)], [0.8, 0.7, 0.7])), ALLOY)
    s.add(mirror(box(at(48, 33, 111.5), (1.0, 8, 4.4), turn((0, 0, 1), 14), 1)), MAIN())
    # The number goes on this.
    lean = turn((0, 1, 0), -24)
    drawn = outline([(-9.5, 10), (9.5, 10), (11, 3), (7.5, -10), (-7.5, -10), (-11, 3)])

    def board(p):
        q = (p - V(*at(62, 0, 99))) @ lean
        return smax(drawn(q[:, [1, 2]]) - 0.8, np.abs(q[:, 0] + 0.02 * q[:, 1] ** 2) - 0.8, 0.5)
    s.add(board, WHITE)
    s.add(strip([at(50, 0, 80)[::2], at(66, 0, 83.5)[::2], at(88, 0, 82)[::2], at(108, 0, 74)[::2], at(116, 0, 69)[::2]], [6.5, 8.5, 8.6, 7.5, 5], 1.0, 3.5), MAIN())
    return s.carve(at(30, -44, 42), at(120, 44, 118), 1.05, 4200, weather=0.12)


def fork():
    """The bottom of the front end, which moves with the wheel. The middle is the front axle."""
    s = Sculpt()
    way = (CLAMP - FRONT) / np.linalg.norm(CLAMP - FRONT)
    for y in (-9.5, 9.5):
        s.add(rod((2, y, 0), tuple(V(6, y, 0) + way * 24), 3.1, 2.7), CASE)
        shield = plate([(0, -5), (9, -4), (6, 12), (-2, 30), (-8, 28), (-3, 10)], lambda x, z, y=y: y * 1.32 + 0 * x, 0.8)
        s.add(shield, MAIN())
    s.add(rod((0, -13, 0), (0, 13, 0), 1.5), STEEL)
    s.add(disc((0, -7, 0), 13, 0.4, 1), STEEL)
    return s.carve((-16, -16, -16), (14, 16, 36), 0.8, 1300, weather=0.2)


# ---- The rider. Limbs run along X from one joint to the next, with their front towards Z ------------------------------

SKIN = Finish("B07A58", rough=0.6)
GLOVE = Finish("1D1E21", rough=0.7, second="34363B", grain=4)


def torso():
    s = Sculpt()
    s.add(melt(melt(ball((8, 0, 0), (15, 15, 11)), ball((30, 0, 0.5), (19, 18.5, 12.5)), 7), rod((43, -15, -1), (43, 15, -1), 7.5), 6), MAIN())
    s.add(ball((-3, 0, -1), (13, 16.5, 12.5)), SECOND())
    s.add(both(ring((4.5, 0, 0), 14.8, 1.6, 0, (1, 0.76)), lambda p: np.abs(p[:, 0] - 4.5) - 2.2), BLACK)
    # Chest protector, over the jersey
    s.add(both(ball((30, 0, 1), (17, 16, 13.8)), lambda p: 4.0 - p[:, 2], 2), Finish("2A2C30", rough=0.6, second="3B3E44", grain=6))
    s.add(box((32, 0, 14.3), (9, 6, 0.8), soft=0.7), WHITE)
    s.add(rod((48, 0, 1), (55, 0, 3), 6), BLACK)
    # A stripe down each side
    s.add(mirror(ball((22, 17.0, 0), (15, 2.2, 5))), SECOND())
    return s.carve((-18, -25, -16), (57, 25, 18), 1.0, 2600, weather=0.06)


def head():
    """A helmet. X is the way it looks. The middle is the top of the neck."""
    s = Sculpt()
    shell = melt(ball((0, 0, 14), (14.5, 12.4, 13.2)), ball((-3, 0, 9), (12, 11.5, 11)), 5)
    jaw = melt(rod((0, 9.4, 5), (13.2, 5.8, 3.4), 4.9, 4.4), rod((0, -9.4, 5), (13.2, -5.8, 3.4), 4.9, 4.4), 3)
    jaw = melt(jaw, rod((14.4, -4.6, 3.4), (14.4, 4.6, 3.4), 4.2), 3)
    face = box((14, 0, 12.5), (9, 10.2, 6.0), soft=3)
    s.add(cut(melt(shell, jaw, 4), face, 1), Finish("F4F4F4", rough=0.18, tint=1.0, second="E6E6E6", grain=30, amount=0.2))
    s.add(ball((4, 0, 12.5), (10, 10, 9)), BLACK)
    s.add(both(ball((5.5, 0, 12.5), (10.8, 10.8, 7.5)), box((14, 0, 12.5), (9, 9.2, 5.2), soft=3), 1), Finish("0F2A3C", rough=0.05, metal=0.7, second="1C5C74", grain=9))
    band = lambda p: smax(np.abs(shell(p)) - 0.8, np.abs(p[:, 2] - 13) - 2.2, 0.4)
    s.add(both(band, lambda p: p[:, 0] - 6), SECOND())
    # Peak
    s.add(strip([(2, 26.5), (12, 28.2), (22, 27.2), (28, 25.4)], [10.5, 10.5, 9.5, 7.5], 0.8, 3), SECOND())
    # A stripe over the top, and the vents
    s.add(both(lambda p: np.abs(shell(p) - 0.3) - 0.7, lambda p: np.abs(p[:, 1]) - 2.6 - 0.08 * (p[:, 0] + 10)), SECOND())
    s.add(box((18.4, 0, 3.2), (1.0, 3.6, 1.5), soft=0.6), BLACK)
    s.add(mirror(box((11.5, 9.6, 3.6), (2.6, 1, 1.1), turn((0, 0, 1), -16), 0.5)), BLACK)
    return s.carve((-19, -16, -8), (37, 16, 32), 0.75, 3400, weather=0.05)


def upper_arm():
    s = Sculpt()
    s.add(melt(ball((0, 0, 0), (8, 7.4, 7.4)), rod((2, 0, 0), (28, 0, 0), 6.2, 5.1), 3), MAIN())
    s.add(both(rod((2, 0, 0.4), (28, 0, 0.4), 6.3, 5.2), lambda p: np.abs(p[:, 1]) - 2.2), SECOND())
    return s.carve((-9, -9, -9), (35, 9, 9), 0.9, 500, weather=0.05)


def fore_arm():
    s = Sculpt()
    s.add(melt(ball((0, 0, 0), (5.6, 5.4, 5.4)), rod((2, 0, 0), (23, 0, 0), 5.1, 3.9), 2), MAIN())
    s.add(rod((21, 0, 0), (25, 0, 0), 4.3, 4.0), BLACK)
    s.add(melt(ball((29, 0, 0), (5.4, 4.6, 4.2)), ball((31, 0, -3.5), (3.6, 4.6, 3.4)), 2), GLOVE)
    s.add(ball((30, 0, 2.6), (4, 3.4, 2)), SECOND())
    return s.carve((-7, -8, -9), (37, 8, 8), 0.8, 650, weather=0.05)


def thigh():
    s = Sculpt()
    s.add(melt(ball((0, 0, 0), (11, 10, 10.5)), rod((4, 0, 0), (43, 0, 0), 9.6, 6.6), 4), SECOND())
    s.add(both(rod((8, 0, 0.6), (40, 0, 0.6), 9.3, 6.9), lambda p: np.abs(p[:, 1]) - 3.4), MAIN())
    s.add(ball((42, 0, 3.4), (7.5, 6.4, 5.4)), BLACK)
    return s.carve((-13, -12, -12), (52, 12, 12), 1.0, 700, weather=0.05)


def shin():
    s = Sculpt()
    s.add(rod((0, 0, 0), (12, 0, 0), 6.6, 6.4), SECOND())
    s.add(melt(rod((11, 0, 0.5), (40, 0, -0.5), 7.6, 6.0), melt(rod((42, 0, -4), (45, 0, 15), 5.0, 4.4), ball((44, 0, 18), (4.8, 5, 5)), 3), 4), WHITE)
    s.add(both(rod((14, 0, 3), (38, 0, 2.6), 7.1, 5.6), lambda p: 6.0 - p[:, 2] + 0 * p[:, 0], 1), MAIN())
    for x in (17, 24, 31, 38):
        s.add(box((x, 5.6 - 0.05 * (x - 17), 3), (1.1, 2.4, 4), soft=0.8), BLACK)
    s.add(box((49.4, 0, 7), (1.6, 5, 16), soft=1.3), BLACK)
    return s.carve((-8, -11, -12), (53, 11, 26), 0.9, 1000, weather=0.06)


ALL = {
    "Bike_Body": body, "Bike_Swing": swing, "Bike_Front": front, "Bike_Fork": fork,
    "Bike_WheelFront": lambda: wheel(35.5, 4.9, 1.0, 34, False), "Bike_WheelRear": lambda: wheel(33.5, 6.4, 1.05, 30, True),
    "Rider_Torso": torso, "Rider_Head": head, "Rider_UpperArm": upper_arm, "Rider_ForeArm": fore_arm, "Rider_Thigh": thigh, "Rider_Shin": shin,
}
