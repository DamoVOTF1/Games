"""More to find: weapons, hats, rings, and what hangs round a neck. The same rules as in stuff.py."""
from stuff import *

STRAW = Finish("E0B458", 0.9, second="A87A2A", grain=4)
SKIN = Finish("E8AE88", 0.65, second="C07E5C")
CREAM = Finish("F0E6CC", 0.8, second="C8B890")
SHINY = Finish("C9CED6", 0.3, 0.7, second="8E96A2", grain=9)
RUBBER = Finish("B02C24", 0.5, second="701410", grain=9)
DROP = lit("6FC4FF", 0.6)


def star(r, x=0.0, z=0.0, points=5, inner=0.43):
    """The outline of a star, for blade or printed."""
    n = points * 2
    return [(x + np.sin(k * 2 * np.pi / n) * r * (1 if k % 2 == 0 else inner), z + np.cos(k * 2 * np.pi / n) * r * (1 if k % 2 == 0 else inner)) for k in range(n)]


def printed(shape, flat, out=0.4):
    """Something drawn on the front of a shape. flat is what it looks like from there."""
    return lambda p: np.maximum(np.maximum(shape(p) - out, flat(p[:, [0, 2]])), -p[:, 1])


def spot(x, z, r):
    return lambda q: np.hypot(q[:, 0] - x, q[:, 1] - z) - r


def slab(points, y, half, soft=0.0):
    """Cut out of card: points as (x, z), lying at y."""
    flat = outline(points)
    return lambda p: smax(flat(p[:, [0, 2]]), np.abs(p[:, 1] - y) - half, soft)


def corkscrew(shape, pitch, share=0.5, out=0.35, starts=1):
    """A stripe that goes round and round something upright."""
    def f(p):
        a = np.arctan2(p[:, 1], p[:, 0]) / (2 * np.pi) * starts + p[:, 2] / pitch
        return np.maximum(shape(p) - out, (np.abs(a % 1 - 0.5) - share / 2) * pitch * 0.7)
    return f


def between(shape, low, high, out=0.4):
    """A band of another colour round something upright."""
    return lambda p: np.maximum(shape(p) - out, np.maximum(low - p[:, 2], p[:, 2] - high))


def towards(way):
    """Turns Z to point that way."""
    z = V(*way) / np.linalg.norm(way)
    x = np.cross((0, 1, 0), z)
    x /= np.linalg.norm(x)
    return np.stack([x, np.cross(z, x), z], -1)


def drops(s, places, r=1.8):
    for x, y, z in places:
        s.add(ball((x, y, z), (r, r, r * 1.4)), DROP)


# ---- Up close ------------------------------------------------------------------------------------

def plunger(s):
    """It has a ring on. That is commitment."""
    shaft(s, -28, 48, 2.6, Finish("C89A5C", 0.7, second="8E6430", grain=6))
    s.add(spun([(0, 38), (4.4, 38), (6, 43), (12.6, 46.6), (16.6, 53), (17, 65), (19, 67), (18.4, 69.4), (15.4, 69.4), (14.4, 64), (13, 54), (8, 49.6), (0, 48)], soft=0.4), RUBBER)
    s.add(ring((0, 0, 47), 13.4, 1.3), RUBBER, 1.0)
    s.add(ball((0, 0, -28), 3.4), Finish("C89A5C", 0.7, second="8E6430", grain=6))
    lean = turn((1, 0, 0), -16)
    s.add(moved(ring((0, 0, 0), 5.6, 1.9), (0, 0, 26), lean), GOLD)
    s.add(moved(lambda p: (np.abs(p).sum(-1) - 6.4) / 1.8, (0, 10.6, 23), lean), lit("DFF6FF", 0.55))


def garden_gnome(s):
    """Held by the legs. His arms are folded and he has something to say."""
    blue = Finish("2F62B8", 0.45, second="1A3A78", grain=9)
    red, white = Finish("D0302A", 0.4, second="8E1814", grain=9), Finish("F2EEE4", 0.7, second="BDB6A6", grain=4)
    for x in (-1, 1):
        s.add(rod((x * 2.4, 0, -18), (x * 2.6, 0, 8), 2.9), Finish("5E4630", 0.7, second="38281A"))
        s.add(ball((x * 3.8, 3, -20), (4.2, 7, 4)), INK)
    coat = spun([(0, 5), (11, 5), (13, 11), (12, 22), (8, 35), (0, 36)], soft=0.6)
    s.add(coat, blue)
    s.add(between(coat, 11, 16, 0.8), INK)
    s.add(box((0, 13, 13.5), (3.4, 1.4, 3.2), soft=0.5), GOLD)
    for x in (-1, 1):
        s.add(path([(x * 8, 0, 32), (x * 13.6, 4, 24), (-x * 2, 13.4, 23 + x)], [4.4, 4.2, 3.2]), blue)
        s.add(ball((-x * 4.6, 14.0, 23 + x), 3.2), SKIN)
        s.add(ball((x * 3.4, 8.2, 47), (1.5, 1.2, 1.9)), INK)
        s.add(rod((x * 1.4, 9.4, 49.2), (x * 6.6, 7.6, 52.4), 1.5), white)
    s.add(ball((0, 0, 45), 9.4), SKIN)
    s.add(rough(path([(0, 5, 41), (0, 9.6, 33), (0, 11.4, 25)], [8.0, 6.2, 1.4]), 4, 0.8, 3), white)
    s.add(ball((0, 10.6, 44), 3.4), Finish("E08070", 0.5, second="C05A4C"))
    s.add(path([(0, -0.6, 52), (0, -1.4, 62), (0, -3, 74), (2, -7, 86)], [10.4, 7.4, 4.0, 1.0]), red)
    s.add(ring((0, -0.4, 51), 9.2, 2.0), red)


def oval(y, z, a, b):
    return lambda p: (np.hypot((p[:, 1] - y) / a, (p[:, 2] - z) / b) - 1) * min(a, b)


def tennis_racket(s):
    """With the ball that was in."""
    frame = Finish("2E6AD0", 0.3, second="183C80", grain=20)
    shaft(s, -26, 12, 2.4, INK)
    grip(s, -24, 8, 2.4, Finish("E8E4DA", 0.9, second="A8A294"))
    s.add(disc((0, 0, -26), 3.8, 1.6, soft=0.6), INK)
    inside = oval(0, 57, 17, 23)
    s.add(lambda p: np.maximum(np.minimum(np.abs((p[:, 1] + 2.4) % 4.8 - 2.4), np.abs((p[:, 2] + 2.4) % 4.8 - 2.4)) - 0.62, np.maximum(np.abs(p[:, 0]) - 0.7, inside(p))), Finish("F4F2E8", 0.5, amount=0.1))
    s.add(path([(0, 17 * np.sin(a), 57 - 23 * np.cos(a)) for a in np.linspace(0, 2 * np.pi, 27)], [2.1] * 27), frame)
    for y in (-1, 1):
        s.add(path([(0, 0, 8), (0, y * 3, 20), (0, y * 10, 38)], [2.3, 2.0, 2.0]), frame)
    for a in (0.75, 2.4, 3.9, 5.5):
        s.add(ball((0, 17 * np.sin(a), 57 - 23 * np.cos(a)), (2.6, 3.2, 3.2)), WHITE)
    fluff = Finish("CFEA3A", 0.95, second="9AB81C", grain=2)
    s.add(ball((-1.4, 4, 62), 7.4), fluff)
    s.add(both(ring((-1.4, 4, 69), 6.4, 0.9, axis=1), lambda p: ball((-1.4, 4, 62), 7.8)(p)), WHITE)
    s.add(both(ring((-1.4, 4, 55), 6.4, 0.9, axis=1), lambda p: ball((-1.4, 4, 62), 7.8)(p)), WHITE)


def rolling_pin(s):
    beech = Finish("DDB67C", 0.6, second="A87C44", grain=9)
    for a, b in ((-24, 12), (64, 82)):
        s.add(path([(0, 0, a), (0, 0, (a + b) / 2), (0, 0, b)], [2.8, 3.4, 2.4]), RED)
    s.add(disc((0, 0, 38), 8.6, 27, soft=1.6), beech)
    # Somebody was in the middle of something.
    dough = Finish("F6E8C4", 0.9, second="DCC48E", grain=4)
    s.add(rough(both(disc((0, 0, 40), 10.4, 11), lambda p: -4 - p[:, 1] - p[:, 0] * 0.4), 5, 0.7, 3), dough)
    s.add(rough(path([(9.4, 2, 34), (13, 5, 30), (14, 7, 24)], [2.4, 2.6, 1.6]), 4, 0.5, 5), dough, 1.5)
    for x, z in ((-5, 18), (3, 22), (-2, 58)):
        s.add(both(disc((0, 0, 38), 8.9, 27), ball((x, 8, z), (4.4, 5, 3.4))), Finish("FAF8F2", 1.0))


def spade(s):
    """It has a spade on it, so that there can be no argument."""
    shaft(s, -24, 44, 2.5, Finish("B88850", 0.7, second="7E5628", grain=6))
    s.add(path([(0, 0, -20), (0, -7, -28), (0, -7, -37), (0, 7, -37), (0, 7, -28), (0, 0, -20)], [2.6, 2.4, 2.4, 2.4, 2.4, 2.6]), RED)
    flat = outline([(-13, 38), (13, 38), (14, 62), (11, 76), (0, 82), (-11, 76), (-14, 62)])
    s.add(lambda p: smax(flat(p[:, [1, 2]]), np.abs(p[:, 0] + 0.012 * p[:, 1] ** 2) - 1.4, 0.6), SHINY)
    s.add(rod((0, 0, 32), (0, 0, 52), 3.8, 1.8), SHINY)
    for y in (-1, 1):
        s.add(rod((0, y * 5, 38), (0, y * 13, 38), 1.8), SHINY)
    pip = [(0, 11), (4.6, 4.6), (8.4, 0.4), (8.6, -3.4), (6, -5.8), (3, -5.2), (1.2, -3.4), (3.4, -10), (-3.4, -10), (-1.2, -3.4), (-3, -5.2), (-6, -5.8), (-8.6, -3.4), (-8.4, 0.4), (-4.6, 4.6)]
    mark = outline([(y, 62 + z) for y, z in pip])
    s.add(lambda p: np.maximum(mark(p[:, [1, 2]]), np.abs(p[:, 0] + 0.012 * p[:, 1] ** 2) - 2.0), INK)


def stepladder(s):
    """Held by one leg, half open."""
    rail = Finish("BCC6D2", 0.35, 0.6, second="7E8896", grain=14)
    for a, b in ((0, 4), (28, 24)):
        s.add(box(((a + b) / 2, 0, 21), (1.8, 3.0, 48), turn((0, 1, 0), np.degrees(np.arctan2(b - a, 96))), soft=0.4), rail)
        s.add(rod((b, -5, 66), (a, -24, -26), 1.7), rail)
        s.add(box((a, 0, -27), (2.8, 4, 2.4), soft=0.6), INK)
        s.add(ball((a, -24, -27), 2.8), INK)
    for z in (-14, 8, 30, 50):
        t = (z + 27) / 96 * 4
        s.add(box((14, 0.6, z), (13.4 - t, 4.6, 1.7), soft=0.5), YELLOW)
    s.add(rod((1, -19, -4), (27, -19, -4), 1.4), rail)
    s.add(box((14, -2, 69), (13.6, 8, 2.4), soft=0.8), RED)


def newspaper(s):
    roll = disc((0, 0, 21), 5.8, 43)
    s.add(cut(roll, both(corkscrew_end(1.5), lambda p: 21 - np.abs(p[:, 2] - 21) + 20.4)), PAPER)
    ink = Finish("3A3834", 0.9, second="24221E")
    column = lambda p: (np.arctan2(p[:, 0], p[:, 1]) + 0.7) * 5.8
    for low, high, a, b in ((55, 59, -5, 6), (49, 52, -2, 6), (28, 34, 0.6, 6.4)):
        s.add(lambda p, low=low, high=high, a=a, b=b: np.maximum(between(roll, low, high)(p), np.maximum(a - column(p), column(p) - b)), ink)
    s.add(lambda p: np.maximum(between(roll, 36, 46)(p), np.maximum(-1 - column(p), column(p) - 6.4)), GREY)
    for z in (31, 25, 21.6, 18.2, 3, -0.4, -3.8, -10, -13.4, -16.8):
        s.add(lambda p, z=z: np.maximum(between(roll, z - 0.6, z + 0.6)(p), np.maximum(-6.6 - column(p), column(p) - (6.4 if z < 28 else -1.8))), ink)
    s.add(ring((0, 0, 11), 6.0, 1.2), RED)


def corkscrew_end(gap):
    """The gap between one turn of a roll and the next."""
    def f(p):
        r, a = np.hypot(p[:, 0], p[:, 1]), np.arctan2(p[:, 1], p[:, 0]) / (2 * np.pi)
        return np.maximum(np.abs((r / 2.6 - a) % 1 - 0.5) * 2.6 - 0.45, r - 5)
    return f


def wet_towel(s):
    """Wrung out, but not very."""
    line = np.array(curve([(0, 0, -24), (0, 0, 0), (0, 0, 28), (6, 0, 50), (20, 0, 58), (33, 0, 47), (36, 0, 28)], 33))
    way = np.gradient(line, axis=0)
    way /= np.linalg.norm(way, axis=-1, keepdims=True)
    side = np.cross(way, (0, 1, 0))
    for k, m in enumerate((Finish("4E9AD8", 0.7, second="2A609A", grain=3), Finish("EEF2F2", 0.7, second="B4C2CC", grain=3))):
        a = np.linspace(0, 5.5 * np.pi, 33) + k * np.pi
        wide = np.interp(np.arange(33), [0, 8, 20, 32], [2.0, 2.0, 3.4, 3.6])
        s.add(path(line + (side * np.cos(a)[:, None] + V(0, 1, 0) * np.sin(a)[:, None]) * wide[:, None], wide * 1.25), m)
    # It comes undone at the end.
    for x, m in ((30, 0), (36, 1), (42, 0)):
        s.add(path([(36, 0, 30), (x, 1.5 * (m - 0.5), 18), (x + (x - 36) * 0.3, 0, 8)], [3.4, 4.0, 3.4]), Finish("4E9AD8", 0.7, second="2A609A", grain=3) if m else Finish("EEF2F2", 0.7, second="B4C2CC", grain=3), 1.0)
    drops(s, ((33, 2, -2), (42, 0, -4), (22, 1, 42), (10, 3, 36)), 2.3)


def mop(s):
    shaft(s, -28, 58, 2.4, Finish("C89A5C", 0.7, second="8E6430", grain=6))
    yarn, dirty = Finish("E4DCC6", 1.0, second="A89E84", grain=3), Finish("BDB49C", 1.0, second="807860", grain=3)
    s.add(spun([(0, 50), (4, 50), (7.4, 58), (7.4, 64), (0, 64)], soft=0.5), BLUE)
    s.add(ball((0, 0, 66), (8, 8, 5)), yarn)
    rng = np.random.default_rng(5)

    def strand(c, d, k):
        far, low = rng.uniform(13, 17), rng.uniform(34, 46)
        s.add(path([(3 * c, 3 * d, 66), (0.62 * far * c, 0.62 * far * d, 72), (far * c, far * d, 64), ((far + 1.4) * c, (far + 1.4) * d, 54), (far * c, far * d, low)], [2.0, 2.4, 2.5, 2.4, 1.9]), yarn if k % 3 else dirty)
    many(s, 13, strand)


def leek(s):
    white, pale, dark = Finish("F2F2DE", 0.5, second="D0D8AC", grain=8), Finish("9CCB6A", 0.5, second="6CA040", grain=5), Finish("3E8E3A", 0.6, second="1E5A22", grain=5)
    s.add(path([(0, 0, -20), (0, 0, -14), (0, 0, 22)], [4.6, 5.0, 4.4]), white)
    s.add(path([(0, 0, 16), (0, 0, 26), (0, 0, 38)], [4.8, 5.4, 6.6]), pale, 2.0)
    for k, (x, y) in enumerate(((-3, 1), (0, -2), (3, 1), (-1, 3), (2, -3))):
        s.add(rod((x * 0.6, y * 0.6, -23), (x * 1.7, y * 1.7, -32 - k % 2 * 3), 0.9, 0.5), CREAM)

    def leaf(points, wide, y):
        f = path(curve([(x, 0, z) for x, z in points], 9), np.interp(np.linspace(0, 1, 9), [0, 0.4, 0.8, 1], [wide * 0.8, wide, wide * 0.7, 0.8]))
        s.add(lambda p: f((p - V(0, y, 0)) * V(1, 2.4, 1)) * 0.45, dark if y else pale)
    leaf([(0, 32), (1, 56), (3, 84)], 5.4, 0)
    leaf([(-2, 32), (-9, 52), (-20, 74)], 5.6, 2.4)
    leaf([(2, 32), (12, 52), (24, 70)], 5.6, 2.0)
    leaf([(-3, 30), (-15, 44), (-26, 46), (-32, 34)], 5.0, -2.0)
    leaf([(3, 30), (16, 42), (29, 44), (36, 32)], 5.0, -2.4)


# ---- Bows, or at any rate things that send something a long way off ------------------------------

def fishing_rod(s):
    """What it caught, not what it nearly caught."""
    cane = Finish("3A2A6A", 0.35, second="1C1238", grain=9)
    line = curve([(0, 0, -34), (0, 0, 0), (2, 0, 34), (10, 0, 62), (28, 0, 80)], 17)
    s.add(path(line, np.linspace(2.5, 1.0, 17)), cane)
    s.add(path([(0, 0, -36), (0, 0, -18), (0, 0, 10)], [3.6, 3.0, 3.4]), Finish("C89A62", 0.95, second="8A6234", grain=2))
    s.add(rod((0, 0, 14), (-7, 0, 14), 1.4), STEEL)
    s.add(disc((-10, 0, 14), 7.4, 3.0, axis=1, soft=0.6), SHINY)
    s.add(disc((-10, 0, 14), 5.0, 3.6, axis=1), RED)
    s.add(path([(-10, 4, 14), (-14, 5, 10), (-14, 8.4, 10)], [1.2, 1.2, 1.9]), INK)
    for k in (8, 12):
        s.add(ring(line[k] + V(-3, 0, 1.4), 1.9, 0.7, axis=1), STEEL)
    s.add(rod((28, 0, 80), (30, 0, 22), 0.7), WHITE)
    s.add(ball((29.4, 0, 42), 4.2), RED)
    s.add(both(ball((29.4, 0, 42), 4.5), lambda p: 42 - p[:, 2]), WHITE)
    fish = Finish("FF9A30", 0.3, second="E05A10", grain=4)
    s.add(ball((30, 0, 12), (5.4, 3.2, 9)), fish)
    s.add(slab([(30, 6), (38, -7), (30, -3), (22, -7)], 0, 1.0), fish)
    s.add(slab([(34, 14), (39, 9), (34, 6)], 0, 0.9), fish)
    s.add(ball((28.6, 2.4, 16), 1.9), WHITE)
    s.add(ball((28.6, 3.8, 16), 1.0), INK)


def water_pistol(s):
    green, orange, water = Finish("5ED83A", 0.25, second="36A01E", grain=16), Finish("FF7A20", 0.25, second="D8500A", grain=16), lit("3AA8FF", 0.35)
    s.add(box((-1, 0, -5), (4.6, 3.2, 12), turn((0, 1, 0), 10), soft=1.8), green)
    s.add(box((9, 0, 11), (20, 4.8, 6), soft=2.6), green)
    s.add(ball((-10, 0, 12), (7, 4.6, 6.4)), green, 2)
    s.add(both(ring((8, 0, 2), 6.0, 1.3, axis=1), lambda p: p[:, 2] - 7), green)
    s.add(rod((6.4, 0, 6), (8.4, 0, 0), 1.5), orange)
    s.add(ball((5, 0, 24), (15, 7.4, 8.6)), water)
    s.add(disc((5, 0, 17), 7.6, 2.0), orange)
    s.add(rod((-10, 0, 25), (-14, 0, 25), 3.6), orange)
    s.add(rod((26, 0, 12), (43, 0, 12), 3.8, 3.2), orange)
    s.add(disc((42, 0, 12), 5.0, 1.8, axis=0, soft=0.6), YELLOW)
    s.add(box((14, 5.0, 11), (8, 0.7, 2.0), soft=0.5), YELLOW)
    drops(s, ((49, 0, 11), (54, 1, 6)), 2.2)


def boomerang(s):
    """It keeps coming back, and nobody has said anything about it."""
    line = [V(x, z) for x, _, z in curve([(-5, 0, -26), (0, 0, -4), (8, 0, 18), (12, 0, 32), (3, 0, 47), (-14, 0, 60), (-32, 0, 70)], 21)]

    def flat(q):
        d = np.full(len(q), 1e9)
        for k in range(20):
            a, e = line[k], line[k + 1] - line[k]
            t = np.clip(((q - a) @ e) / (e @ e), 0, 1)
            d = np.minimum(d, np.linalg.norm(q - a - t[:, None] * e, axis=-1) - 5.6 - 1.8 * np.sin(np.pi * (k + t) / 20))
        return d
    shape = lambda p: smax(flat(p[:, [0, 2]]), np.abs(p[:, 1]) - 2.4, 2.0)
    s.add(shape, Finish("B8682E", 0.45, second="7E3E14", grain=7))
    for k, m in ((1, CREAM), (2, RED), (18, CREAM), (17, RED)):
        at, way = (line[k] + line[k + 1]) / 2, line[k + 1] - line[k]
        way = way / np.linalg.norm(way)
        s.add(lambda p, at=at, way=way: np.maximum(shape(p) - 0.35, np.abs((p[:, [0, 2]] - at) @ way) - 1.7), m)
    # It has been broken before, just there.
    for tilt in (40, -35):
        s.add(box((9, 0, 34), (9.4, 3.3, 3.0), turn((0, 1, 0), tilt), soft=0.6), Finish("F0C09A", 0.9, second="D89E74"))
    s.add(box((9, 0, 34), (2.8, 3.8, 2.8), turn((0, 1, 0), 40), soft=0.4), Finish("FAE6D0", 0.9))


def dartboard(s):
    """Held up like a shield. All three went in next to it."""
    at, x0 = V(0, 0, 6), 10.0
    red, green = Finish("D8302A", 0.8, second="A01C18"), Finish("2E9A48", 0.8, second="1C6A30")
    s.add(disc((7, 0, 6), 29, 2.8, axis=0, soft=0.6), INK)
    s.add(ring((x0, 0, 6), 28.4, 1.1, axis=0), STEEL)
    s.add(rod((0, 0, -10), (0, 0, 12), 2.4), LEATHER)
    for z in (-10, 12):
        s.add(rod((0, 0, z), (6, 0, z), 2.0), LEATHER)

    def face(low, high, odd, out):
        def f(p):
            y, z = p[:, 1], p[:, 2] - 6
            r, a = np.hypot(y, z), np.arctan2(y, z)
            w = np.pi / 20 - np.abs((a + np.pi / 10) % (np.pi / 5) - np.pi / 10)
            return np.maximum(np.maximum(low - r, r - high), np.maximum((w if odd else -w) * r, np.abs(p[:, 0] - x0) - out))
        return f
    s.add(face(4, 23, True, 0.5), CREAM)
    for low, high in ((12, 15), (21, 24)):
        s.add(face(low, high, True, 0.9), green)
        s.add(face(low, high, False, 0.9), red)
    s.add(disc((x0, 0, 6), 4.4, 0.8, axis=0), green)
    s.add(disc((x0, 0, 6), 2.2, 1.3, axis=0), red)
    for (y, z), way, m in (((4.8, 18.8), (1, 0.12, 0.16), YELLOW), ((-4.6, 19), (1, -0.24, 0.10), PINK), ((0.6, 23.6), (1, 0.0, 0.34), BLUE)):
        a, way = V(x0, y, z), V(*way) / np.linalg.norm(way)
        s.add(path([a, a + way * 5, a + way * 6, a + way * 13], [0.6, 0.8, 1.7, 1.5]), SHINY)
        rot = towards(way)
        for t in (0, 90):
            s.add(moved(box((0, 0, 19), (4.0, 0.6, 4.4)), a, rot @ turn((0, 0, 1), 45 + t)), m)


def peashooter(s):
    """The pod it is held by is empty."""
    cane, pod = Finish("F0EADA", 0.5, second="CCC2A8"), Finish("6CC23E", 0.5, second="3C8A20", grain=6)
    s.add(cut(rod((-22, 0, 14), (44, 0, 14), 4.4), box((47.6, 0, 14), (4, 9, 9))), cane)
    s.add(disc((43.4, 0, 14), 3.0, 0.7, axis=0), INK)
    pipe = lambda p: np.hypot(p[:, 1], p[:, 2] - 14) - 4.8
    for x in range(-16, 41, 11):
        s.add(lambda p, x=x: np.maximum(pipe(p), np.abs(p[:, 0] - x + 0.5 * p[:, 2] - 7) - 2.1), RED)
    s.add(spun_x([(0, -30), (6.4, -30), (4.6, -22), (0, -22)], 14), BLUE)
    line = curve([(-4, 0, 9), (0, 0, 0), (1, 0, -10), (-5, 0, -26)], 9)
    body = path(line, [2.4, 4.4, 5.6, 6.0, 6.0, 5.6, 4.8, 3.0, 0.8])
    s.add(cut(body, path([V(*q) + V(0, 4.4, 0) for q in line], [0.5, 3.0, 4.4, 4.9, 4.9, 4.4, 3.4, 1.4, 0.3])), pod)
    bed = path([V(*q) + V(0, 0.4, 0) for q in line], [0.5, 2.2, 3.4, 3.9, 3.9, 3.4, 2.6, 0.9, 0.3])
    for k in (2, 4, 6):  # where they were
        bed = cut(bed, ball(line[k] + V(0, 4.4, 0), 3.4 if k < 6 else 2.6))
    s.add(bed, Finish("C4EE92", 0.6, second="98CC62"))
    for x in (-6, -3):
        s.add(ring((x, 0, 14), 5.0, 1.0, axis=0), STRING)


def spun_x(points, z):
    """Turned on a lathe lying down: points are (how far out, how far along)."""
    flat = outline(points)
    return lambda p: flat(np.stack([np.hypot(p[:, 1], p[:, 2] - z), p[:, 0]], -1))


def coat_hanger(s):
    beech = Finish("C88A4A", 0.4, second="8A5422", grain=8)
    s.add(path(curve([(-20, 0, -50), (-7, 0, -30), (0, 0, -12), (1, 0, 0), (0, 0, 12), (-7, 0, 30), (-20, 0, 50)], 19), [2.4, 2.8, 3.2, 3.4, 3.4, 3.4, 3.4, 3.4, 3.4, 3.4, 3.4, 3.4, 3.4, 3.4, 3.4, 3.4, 3.2, 2.8, 2.4]), beech)
    s.add(path(curve([(2, 0, 0), (13, 0, 0), (19, 0, -7), (29, 0, -8), (36, 0, 1), (31, 0, 11), (22, 0, 11)], 19), [1.6] * 19), SHINY)
    s.add(disc((5, 0, 0), 2.8, 1.4, axis=0), GOLD)
    lace = Finish("E83A3A", 0.8, second="F4F0E6", grain=2.4, amount=0.6)
    s.add(path([(-19, 0, -48), (-32, 0, 0), (-19, 0, 48)], [1.3] * 3), lace)
    for z in (-48, 48):
        s.add(ring((-19, 0, z), 2.8, 1.4, axis=2), lace)
    for z in (-1, 1):  # tied in a bow, which makes it one
        s.add(path(curve([(-32, 0, 0), (-40, 1, z * 4), (-43, 1, z * 12), (-36, 1, z * 13), (-32, 0, 0)], 11), [1.3] * 11), lace)
        s.add(path([(-32, 0, 0), (-41, 2, z * 2.4), (-49, 3, z * 7)], [1.2] * 3), lace)
        s.add(rod((-49, 3, z * 7), (-53, 3, z * 9.4), 1.3), WHITE)


def paper_plane(s, at, rot, size, m, lined=True):
    """Its nose points along X."""
    wing = outline([(30, 0), (-22, 17), (-22, 0)])
    fold = outline([(30, 0), (-22, 0), (-22, -11), (-12, -10)])
    put = lambda f: moved(f, at, rot, size)
    both_wings = lambda p, thick: np.maximum(wing(np.stack([p[:, 0], np.abs(p[:, 1])], -1)), np.abs(p[:, 2] - 0.24 * np.abs(p[:, 1])) - thick) * 0.9
    s.add(put(lambda p: both_wings(p, 0.8 / size)), m)
    s.add(put(lambda p: np.maximum(fold(p[:, [0, 2]]), np.abs(p[:, 1]) - 0.9 / size)), m)
    if lined:
        ink = Finish("4A7AC8", 0.9, amount=0.0)
        s.add(put(lambda p: np.maximum(both_wings(p, 1.15 / size), np.maximum(np.abs((np.abs(p[:, 1]) + 1.6) % 4.4 - 2.2) - 0.42 / size, 3 - np.abs(p[:, 1])))), ink)


def paper_planes(s):
    """A maths lesson went into these."""
    sheet = Finish("F4F2EA", 0.9, second="D4D0C4", grain=14)
    paper_plane(s, (2, 0, 4), turn((0, 1, 0), -8), 1.25, sheet)
    paper_plane(s, (-16, 5, 34), turn((0, 1, 0), -26) @ turn((1, 0, 0), 16), 0.72, Finish("FFE27A", 0.9, second="E0B840", grain=14), False)
    paper_plane(s, (4, -6, -28), turn((0, 1, 0), 14) @ turn((1, 0, 0), -10), 0.72, Finish("9AD0F0", 0.9, second="68A8D0", grain=14), False)


def peg(s, at, rot, size, m, wire):
    """The jaws point along X."""
    half = outline([(-36, 10), (-35, 15.4), (2, 8), (32, 6.4), (37, 4), (37, 0.5), (29, 0.5), (26, 2.6), (22, 2.6), (19, 0.5), (9, 0.5), (4, 3.0), (-1, 1.6)])
    put = lambda f: moved(f, at, rot, size)
    s.add(put(lambda p: smax(half(np.stack([p[:, 0], np.abs(p[:, 2])], -1)), np.abs(p[:, 1]) - 5, 0.8)), m)
    for y in (-1, 1):
        s.add(put(ring((4, y * 5.8, 0), 4.4, 1.5, axis=1)), wire)
    for z in (-1, 1):
        s.add(put(path([(4, 5.8, z * 4.4), (14, 5.8, z * 7.6), (14, 0, z * 8.6), (14, -5.8, z * 7.6)], [1.4] * 4)), wire)


def clothes_pegs(s):
    """One big one, loaded with little ones."""
    peg(s, (0, 0, 2), np.eye(3), 1.2, Finish("E0B87E", 0.7, second="AE8248", grain=8), SHINY)
    for at, tilt, m in (((-34, 0, 27), -70, RED), ((-20, 0, 25), -78, BLUE), ((-6, 0, 22), -86, YELLOW)):
        t = Sculpt()
        half = outline([(-17, 5), (-16, 7.6), (2, 4.4), (17, 3.6), (18, 0.4), (4, 0.4), (-1, 1)])
        s.add(moved(lambda p, half=half: np.maximum(half(np.stack([p[:, 0], np.abs(p[:, 2])], -1)), np.abs(p[:, 1]) - 3.4), at, turn((0, 1, 0), -tilt)), m)
        s.add(moved(disc((1, 0, 0), 2.6, 4.2, axis=1), at), SHINY)


# ---- Staves --------------------------------------------------------------------------------------

def plasma_ball(s):
    shaft(s, -62, 40, 2.6, BLACK)
    s.add(spun([(0, 36), (6, 36), (13, 42), (13.6, 48), (9, 53), (0, 53)], soft=0.6), INK)
    s.add(disc((0, 13.4, 45), 1.6, 0.8, axis=1), lit("FF3040", 1.0))
    s.add(ball((0, 0, 74), 24), Finish("5420B0", 0.1, glow=0.4, second="2C0C78", grain=16, amount=0.7))
    rng = np.random.default_rng(12)
    for k in range(9):  # forks of it, all the way round
        a = k * 2.39996 + 0.5
        h = 0.92 - 1.5 * (k + 0.5) / 9
        way = V(np.sqrt(1 - h * h) * np.cos(a), np.sqrt(1 - h * h) * np.sin(a), h)
        side = np.cross(way, (0, 0, 1.0))
        side /= np.linalg.norm(side)
        up = np.cross(side, way)
        for f in range(3):
            b = rng.uniform(0, 0.8) + f * 2.1
            pts, away = [], 0.0
            for j in range(4):
                q = way + (side * np.cos(b) + up * np.sin(b)) * away
                pts.append(V(0, 0, 74) + q / np.linalg.norm(q) * 24.0)
                away += 0.2
                b += rng.uniform(-0.55, 0.55)
            s.add(path(pts, [2.0, 1.6, 1.3, 0.7]), lit("FF9AF4", 1.0))
        s.add(ball(V(0, 0, 74) + way * 22.8, 3.8), lit("FFF0FF", 1.0))


def karaoke(s):
    shaft(s, -60, 42, 1.9, BLACK)
    s.add(spun([(0, -66), (15, -66), (15, -63), (4, -59), (0, -59)], soft=0.5), BLACK)
    s.add(disc((0, 0, -4), 3.4, 5, soft=0.8), SHINY)
    s.add(path([(-1, 0, 38), (2, 1, 46), (10, 3, 66)], [3.4, 4.6, 7.6]), INK)
    head = V(14.4, 4, 78)
    mesh = ball(head, 14.4)
    s.add(mesh, SHINY)
    rot = towards((0.36, 0.1, 0.93))
    s.add(moved(ring((0, 0, 0), 13.9, 2.0), head, rot), GOLD)
    weave = lambda p: 1.1 - np.minimum(np.abs((p[:, 2] + 2.4) % 4.8 - 2.4), np.abs((np.arctan2(p[:, 1], p[:, 0]) * 7 / np.pi) % 1 - 0.5) * 2 * np.pi / 14 * np.hypot(p[:, 0], p[:, 1]) * 1.0)
    s.add(moved(lambda p: np.maximum(np.linalg.norm(p, axis=-1) - 14.7, weave(p)), head, rot), Finish("5A616C", 0.4, 0.6, second="3A4048"))
    # A feather boa, for the big number.
    a = np.linspace(0, 6 * np.pi, 37)
    s.add(rough(path(np.stack([5.4 * np.cos(a), 5.4 * np.sin(a), np.linspace(2, 38, 37)], -1), [3.6] * 37), 3, 1.5, 4), Finish("FF5AB0", 1.0, second="C02478", grain=3))
    s.add(rough(path([(-5, 2, 4), (-12, 4, -4), (-13, 4, -20)], [3.4, 3.4, 2.4]), 3, 1.4, 6), Finish("FF5AB0", 1.0, second="C02478", grain=3))


def lava_lamp(s):
    shaft(s, -62, 30, 2.6, SHINY)
    s.add(spun([(0, 22), (14, 22), (10, 37), (12.4, 42), (0, 42)], soft=0.4), GOLD)
    glass = spun([(0, 42), (11.8, 42), (16, 57), (8.4, 90), (0, 90)], soft=0.4)
    s.add(glass, lit("5A2AD8", 0.45))
    s.add(spun([(0, 90), (9.4, 90), (6, 103), (0, 103)], soft=0.4), GOLD)
    wax = lit("FF8A2A", 0.95)
    for x, y, z, r in ((-5, 7, 50, 9.6), (8, -8, 52, 9), (4, 9, 68, 6.4), (-10, -4, 69, 6), (-4, 6, 80, 5.0), (9, -1, 81, 4.4), (6, 5, 61, 3.0)):
        s.add(both(ball((x, y, z), (r, r, r * 1.15)), lambda p: glass(p) - 0.9), wax)


def desk_lamp(s):
    """Where were you on the night of the fourteenth?"""
    paint = Finish("D83A2A", 0.3, second="96180E", grain=14)
    shaft(s, -62, 26, 2.6, BLACK)
    for a, b in (((0, 28), (-15, 52)), ((-15, 52), (2, 80))):
        for y in (-2.4, 2.4):
            s.add(rod((a[0], y, a[1]), (b[0], y, b[1]), 1.4), SHINY)
        m = V(a[0] * 0.75 + b[0] * 0.25, 0, a[1] * 0.75 + b[1] * 0.25), V(a[0] * 0.35 + b[0] * 0.65, 0, a[1] * 0.35 + b[1] * 0.65)
        s.add(rod(m[0], m[1], 1.7), GOLD)
    for x, z in ((0, 28), (-15, 52), (2, 80)):
        s.add(disc((x, 0, z), 4.2, 4.4, axis=1, soft=0.6), paint)
    rot = towards((0.86, 0.32, -0.42))
    shade = lambda f: moved(f, (4, 0, 82), rot)
    s.add(shade(spun([(0, -5), (4.6, -5), (6.4, 4), (8, 9), (18, 25), (16.4, 25), (6.6, 10.4), (0, 9)], soft=0.4)), paint)
    s.add(shade(ball((0, 0, 17), (7.4, 7.4, 8.4))), lit("FFF0B0", 1.0))
    s.add(shade(spun([(0, 9.6), (6.4, 10.4), (15, 22), (14, 22.4), (0, 13)])), lit("FFD870", 0.5))


def broom(s):
    s.add(rough(path([(0, 0, -64), (1, 0, -20), (-1, 0, 20), (0, 0, 46)], [2.4, 2.7, 2.5, 2.7]), 7, 0.7, 3), WOOD)
    twig, dark = Finish("C8924A", 0.95, second="7E5220", grain=4), Finish("96642C", 0.95, second="5A3814", grain=4)
    s.add(path([(0, 0, 36), (0, 0, 46), (0, 0, 60), (0, 0, 80)], [4.4, 7.4, 12, 12]), dark)
    rng = np.random.default_rng(8)

    def sprig(c, d, k):
        far = rng.uniform(17, 23)
        s.add(path([(4 * c, 4 * d, 34), (8 * c, 8 * d, 48), (13.4 * c, 13.4 * d, 66), (far * c, far * d, rng.uniform(84, 97))], [1.8, 2.5, 2.9, 0.9]), twig if k % 4 else dark)
    many(s, 15, sprig)
    many(s, 6, lambda c, d, k: s.add(rod((4 * c, 4 * d, 76), (7 * c + 1, 7 * d, 92 + 2 * (k % 3)), 2.2, 0.6), twig))
    for z, r in ((41, 7.4), (47, 9.4)):
        s.add(ring((0, 0, z), r, 1.4), RED)


def birthday_candle(s):
    """Still has some of the cake on."""
    wax = rod((0, 0, -58), (0, 0, 64), 5.0)
    s.add(wax, WHITE)
    s.add(corkscrew(wax, 17, 0.5, 0.4), Finish("FF5A9A", 0.5, second="D83274", grain=20))
    s.add(ball((3.4, 3.4, 58), (2.6, 2.6, 6)), WHITE, 1.0)
    s.add(rod((0, 0, 66), (0, 0, 73), 0.9), INK)
    s.add(spun([(0, 70), (5, 73), (8, 79), (7, 86), (3.2, 94), (0, 103)], soft=0.3), lit("FFA028", 1.0))
    s.add(ball((-1, 5, 79), (4.4, 4.4, 6.4)), lit("FFF4B0", 1.0))
    s.add(rough(box((0, 0, -62), (12, 12, 5), soft=2), 6, 1.0, 3), Finish("C8883A", 0.95, second="8E5A20", grain=3))
    s.add(rough(box((0, 0, -55.6), (12.6, 12.6, 3), soft=2.4), 6, 1.4, 5), Finish("FFF4EC", 0.4, second="F0D0D8"))
    for x, y, m in ((-8, 9, RED), (3, 10, BLUE), (9, 7, YELLOW), (-9, -4, GREEN), (-3, 7, YELLOW)):
        s.add(ball((x, y, -52.4), 1.6), m)


def bubble_wand(s):
    pink, film = Finish("FF4E9A", 0.25, second="D02070", grain=20), Finish("9AE4FF", 0.05, glow=0.3, second="E0A0FF", grain=9, amount=0.9)
    s.add(rod((0, 0, -58), (0, 0, 44), 2.8), pink)
    for z in (-58, -30, 14, 40):
        s.add(ball((0, 0, z), 4.2), Finish("40C8F0", 0.25, second="1C90C0"))
    s.add(ring((0, 0, 64), 20, 3.0, axis=1), pink)
    many(s, 16, lambda c, d, k: s.add(rod((17 * c, 0, 64 + 17 * d), (23.4 * c, 0, 64 + 23.4 * d), 1.5), pink))
    s.add(disc((0, 0, 64), 18, 0.8, axis=1), film)
    for x, y, z, r in ((-19, 12, 84, 9.4), (-32, 8, 64, 6), (20, 10, 88, 6.4), (-2, 14, 98, 4.8), (-34, 6, 90, 4.0)):
        s.add(ball((x, y, z), r), film)
        s.add(ball((x - r * 0.36, y + r * 0.76, z + r * 0.42), r * 0.26), lit("FFFFFF", 0.9))


def remote(s):
    stick(s, 61, -62, 40, 2.6, WOOD, 3)
    s.add(box((0, 2, 58), (11, 3.8, 28), soft=2.0), Finish("2C2C34", 0.4, second="1A1A20", grain=20))
    key, y = Finish("D8D8E0", 0.5, second="B4B4C0"), 6.2
    s.add(disc((-5.6, y, 80), 2.6, 1.0, axis=1), lit("FF3A30", 0.9))
    s.add(disc((0, y, 66.6), 6.6, 0.9, axis=1), key)
    s.add(disc((0, y, 66.6), 2.6, 1.6, axis=1), INK)
    for j in range(3):
        for k in range(3):
            s.add(box(((k - 1) * 6.4, y, 55 - 5.4 * j), (2.1, 1.0, 1.7), soft=0.4), key)
    for k, m in enumerate((RED, GREEN, YELLOW, BLUE)):
        s.add(box((-7.2 + 4.8 * k, y, 74.8), (1.7, 1.0, 1.3)), m)
    tape = Finish("B4B8BE", 0.4, second="82868E", grain=6)
    s.add(box((0, 1.4, 35.4), (12, 5.6, 3.0), turn((0, 1, 0), 5), soft=1.0), tape)
    s.add(both(ball((0, 0, 24), (5, 5, 10)), lambda p: np.abs(p[:, 2] - 24) - 5), tape)
    s.add(ball((0, 2, 86.6), (3.4, 2.6, 1.6)), lit("FF4040", 0.5))


# ---- Heads ---------------------------------------------------------------------------------------

def wig(s):
    """The court will notice nothing."""
    hair, deep = Finish("F4EFE2", 0.95, second="C4BCA8", grain=3), Finish("8E8470", 0.95, second="746A58", grain=3)
    s.add(rough(cut(dome(16.6, 1.05, -10, 3), box((0, 18, -14), (11.4, 12, 13), soft=4)), 3, 0.7, 2), hair)

    def curl(at, way, half, r=3.7):
        at, way = V(*at), V(*way) / np.linalg.norm(way)
        s.add(rod(at - way * half, at + way * half, r), hair)
        s.add(moved(disc((0, 0, 0), 2.1, 0.7), at + way * (half + r - 0.2), towards(way + V(0.001, 0, 0))), deep)
    # Rolled up in rows, each row stopping short of the face.
    for up, count, first in ((-15, 9, 28), (-7.6, 9, 24), (0, 8, 38)):
        r = 16.8 if up < -2 else 15.0
        for k in range(count):
            a = np.radians(90 + first + 8 + (360 - 2 * (first + 8)) * (k + 0.5) / count)
            c, d = np.cos(a), np.sin(a)
            forward = V(-d, c, 0) if c > 0 else V(d, -c, 0)
            curl((r * c, r * d, up), forward if forward[1] > 0 else -forward, 2.0)
    # Combed forward, over the brow.
    for x in (-10, -5, 0, 5, 10):
        s.add(rough(path(curve([(x * 0.5, -3, 8), (x * 0.9, 7, 6.4), (x * 1.1, 13.4 - 0.05 * x * x, -0.6)], 7), [2.0, 2.4, 2.7, 3.0, 3.2, 3.2, 2.8]), 3, 0.4, 4), hair)
    for x in (-1, 1):
        s.add(rough(path([(x * 4, -17, -16), (x * 5, -20, -24), (x * 5, -19, -32)], [3.0, 2.4, 2.0]), 3, 0.4, 5), hair)
        s.add(ball((x * 5, -20, -23), (3.4, 3.2, 1.8)), INK)


def sombrero(s):
    crown = [(0, -11), (15, -11), (13.4, 2), (10, 12), (6, 17), (0, 18.4)]
    brim = [(0, -11), (15, -11.6), (26, -10), (33, -6), (36, 1), (34, 2), (30.6, -3.4), (25, -6.6), (14, -7.6), (0, -8)]
    s.add(spun(brim, soft=0.4), STRAW)
    s.add(spun(crown, soft=0.5), STRAW)
    s.add(ring((0, 0, 1.4), 35, 1.7), RED)
    top = spun(crown, soft=0.5)
    s.add(between(top, -8, -3.4, 0.9), GREEN)
    s.add(lambda p: np.maximum(top(p) - 0.8, np.abs(p[:, 2] - 2 - 3.4 * (np.abs((np.arctan2(p[:, 1], p[:, 0]) * 5 / np.pi) % 1 - 0.5) * 4 - 1)) * 0.6 - 1.0), RED)
    rim = spun(brim, soft=0.4)
    s.add(lambda p: np.maximum(np.maximum(rim(p) - 0.7, np.abs(np.hypot(p[:, 0], p[:, 1]) - 25) - 1.5), -8.4 - p[:, 2]), Finish("2A8AC8", 0.8, second="165A8C"))
    many(s, 14, lambda c, d, k: s.add(ball((36.4 * c, 36.4 * d, -3.4), 2.7), (WHITE, GREEN)[k % 2]))


def mortarboard(s):
    """Three years, and the bill is still pinned to it."""
    felt = Finish("2C2A3A", 0.85, second="1A1824", grain=12)
    s.add(spun([(0, 5), (14, 5), (15.4, -10), (14, -10), (12.4, 3), (0, 3)], soft=0.3), felt)
    at = turn((0, 0, 1), 45)
    s.add(box((0, 0, 6), (20, 20, 1.2), at, soft=0.5), felt)
    s.add(ball((0, 0, 7.6), (2.4, 2.4, 1.4)), GOLD)
    s.add(path([(0, 0, 8), (14, 1, 8), (27.4, 1, 7.4), (28.6, 1, 2), (28.6, 1, -3)], [1.1] * 5), GOLD)
    s.add(ball((28.6, 1, -4), 2.5), GOLD)
    s.add(path([(28.6, 1, -5), (28.8, 1, -16)], [2.0, 3.6]), GOLD)
    put = lambda f: moved(f, rot=at)
    # What is left of the loan, hanging off the edge.
    for f, m in ((box((-8, 13, 7.6), (7.4, 8, 0.6)), WHITE), (box((-8, 20.8, -1.4), (7.4, 0.6, 9.4)), WHITE), (box((-8, 21.4, 4.6), (7.4, 0.5, 2.2)), RED),
                 (box((-9.4, 21.4, -0.6), (4.4, 0.5, 0.7)), INK), (box((-9.4, 21.4, -3.2), (4.4, 0.5, 0.7)), INK), (box((-6.6, 21.4, -7.4), (4.4, 0.5, 1.3)), RED)):
        s.add(put(f), m)


def wizard_hat(s):
    """Fits most heads. Not a toy, says the label, in eleven languages."""
    felt = Finish("4A3AC0", 0.6, second="2A1C80", grain=12)
    line = curve([(0, 0, -11), (0, 0, 2), (2, 0, 14), (8, 0, 25), (18, 0, 28)], 13)
    cone = both(path(line, np.interp(np.linspace(0, 4, 13), range(5), [15.4, 11.6, 7.4, 4.0, 1.0])), lambda p: -11 - p[:, 2])
    s.add(lambda p: np.maximum(np.hypot(p[:, 0], p[:, 1]) - 26, np.abs(p[:, 2] + 11 - 1.8 * np.sin(np.arctan2(p[:, 1], p[:, 0]) * 3 + 0.6) * np.clip(np.hypot(p[:, 0], p[:, 1]) / 26, 0, 1)) - 1.0) * 0.8, felt)
    s.add(cone, felt)
    s.add(between(cone, -9.6, -5.6, 0.7), GOLD)
    foil = Finish("FFE04A", 0.3, glow=0.35, amount=0.1)
    for x, z, r in ((6, 1.4, 5.0), (0.4, 13, 3.6), (9, 23, 2.8)):
        s.add(printed(cone, outline(star(r, x, z)), 0.8), foil)
        s.add(lambda p, x=x, z=z, r=r: printed(cone, outline(star(r, -x, z)), 0.8)(p * V(1, -1, 1)), foil)
    # The price is still on.
    lean = turn((1, 0, 0), -16) @ turn((0, 0, 1), 24)
    put = lambda f: moved(f, (-7.6, 13.4, 1), lean)
    s.add(put(disc((0, 0, 0), 7.4, 0.8, axis=1)), YELLOW)
    s.add(put(path(curve([(0.4, 1.0, 3), (-2, 1.0, 4), (-3.2, 1.0, 1.6), (-2.6, 1.0, -1), (-4, 1.0, -3.6), (0.4, 1.0, -3.6)], 11), [0.75] * 11)), RED)
    s.add(put(rod((-4.4, 1.0, 0), (-0.8, 1.0, 0), 0.7)), RED)
    s.add(put(path([(2.2, 1.0, 2.2), (4, 1.0, 4), (4, 1.0, -3.8)], [0.8] * 3)), RED)


def soft_hard_hat(s):
    """Padded, buttoned and trimmed, in case somebody disagrees."""
    pink, fluff = Finish("F48AB4", 0.8, second="CC6090", grain=12), Finish("FFF6F2", 1.0, second="D8C4C8", grain=3)
    s.add(dome(17.4, 1.0, -8, 3), pink)
    # A peak and three ridges: it was a hard hat once.
    s.add(both(ball((0, 9, -7), (17, 19, 3.4)), lambda p: 4 - p[:, 1]), pink)
    for x in (-7, 0, 7):
        s.add(both(ball((x, 0, -8), (3.2 if x else 4.0, 18.8 - abs(x) * 0.36, 18.9 - abs(x) * 0.22)), lambda p: -5 - p[:, 2]), Finish("FFC4DA", 0.7, second="EC9CBC"), 0.6)
    for x in (-1, 1):
        for y, up in ((7, 26), (-7, 26), (0, 8)):
            e = np.radians(up)
            out = V(x * np.sqrt(max(1 - (y / 17.4) ** 2 - np.sin(e) ** 2, 0)), y / 17.4, np.sin(e))
            at = V(0, 0, -8) + out * 17.6
            s.add(ball(at, 1.7), WHITE)
    s.add(rough(both(ring((0, 0, -8.6), 17.6, 3.0), lambda p: p[:, 1] - 8), 3, 1.2, 4), fluff)
    heart(s, 18.2, -0.4, 1.15, RED)


def headband(s):
    red = Finish("D82A24", 0.85, second="90120E", grain=6)
    band_ = cut(disc((0, 0, -4), 16.8, 4.8, soft=0.6), disc((0, 0, -4), 15.2, 9))
    s.add(band_, red)
    s.add(lambda p: np.maximum(cut(disc((0, 0, -4), 17.1, 1.3), disc((0, 0, -4), 15, 9))(p), 0), WHITE)
    s.add(slab(star(6.4, 0, -4), 17.4, 1.0), GOLD)
    # Tied at the side, with ends to stream out behind when he runs for the bus.
    s.add(ball((-17, -2, -4), (3.4, 4.0, 4.4)), red)
    for a, b, c in (((-24, -4, 1), (-31, -7, -5), (-38, -8, -3)), ((-22, -4, -10), (-27, -6, -18), (-34, -8, -22))):
        f = path(curve([(-17, -2, -4), a, b, c], 9), [2.0, 2.8, 3.4, 3.8, 4.0, 4.0, 4.0, 4.0, 4.0])
        way = V(*c) - V(-17, -2, -4)
        flat = np.cross(way, (0, 0, 1.0)) / np.linalg.norm(np.cross(way, (0, 0, 1.0)))
        s.add(lambda p, f=f, flat=flat, a=a: np.maximum(f(p), np.abs((p - V(-17, -2, -4)) @ flat - 0.8 * np.sin(p[:, 0] * 0.4)) - 0.9), red)
    drops(s, ((10, 15.4, 5), (15, 11, 1)), 1.9)


def viking(s):
    """There was never one with horns. There is now."""
    iron, horn = Finish("9AA2AE", 0.4, 0.7, second="5E6672", grain=8), Finish("F2E6C4", 0.5, second="B0905A", grain=7)
    bowl = dome(16.4, 1.05, -9)
    s.add(bowl, iron)
    for w in (0, 1):
        s.add(lambda p, w=w: np.maximum(bowl(p) - 0.9, np.abs(p[:, w]) - 2.2), GOLD)
    s.add(cut(disc((0, 0, -7.4), 17.8, 2.8, soft=0.6), disc((0, 0, -8), 14.6, 6)), GOLD)
    many(s, 12, lambda c, d, k: s.add(ball((17.8 * c, 17.8 * d, -7.4), 1.3), iron))
    s.add(ball((0, 0, 9), (3, 3, 2.4)), GOLD)
    for x in (-1, 1):
        s.add(path(curve([(x * 13, 0, 0), (x * 23, 0, 2), (x * 31, 0, 11), (x * 31, 0, 24), (x * 25, 0, 33)], 13), np.linspace(6.2, 0.6, 13)), horn)
        s.add(moved(ring((0, 0, 0), 6.0, 1.5), (x * 17, 0, 0.6), towards((x, 0, 0.14))), GOLD)
        s.add(moved(ring((0, 0, 0), 4.2, 0.9), (x * 27.6, 0, 6.6), towards((x, 0, 1))), GOLD)


def colander(s):
    tin = Finish("C6CCD4", 0.3, 0.7, second="8A929C", grain=12)
    bowl = both(cut(ball((0, 0, -8), (18, 18, 21)), ball((0, 0, -9.4), (16.4, 16.4, 19.4))), lambda p: -8 - p[:, 2])
    bowl = both(bowl, lambda p: p[:, 2] - 10.6)
    s.add(bowl, tin)
    s.add(ring((0, 0, -8), 18.4, 1.5), tin)
    s.add(spun([(8.0, 9), (9.6, 9), (10.4, 14.4), (9.2, 14.4)], soft=0.3), tin)
    s.add(disc((0, 0, 10), 9, 0.8), tin)
    for x in (-1, 1):
        s.add(path(curve([(x * 18, -7, -7), (x * 25, -6, -6), (x * 27, 0, -5.6), (x * 25, 6, -6), (x * 18, 7, -7)], 9), [1.6] * 9), tin)
    hole = Finish("14141A", 0.9, amount=0.0)
    for up, count, r in ((8, 18, 1.45), (24, 18, 1.35), (40, 12, 1.35)):
        for k in range(count):
            a, e = 2 * np.pi * (k + (0.5 if up == 24 else 0)) / count, np.radians(up)
            at = V(18 * np.cos(e) * np.cos(a), 18 * np.cos(e) * np.sin(a), -8 + 21 * np.sin(e))
            s.add(both(ball(at, r * 1.15), lambda p: ball((0, 0, -8), (18.3, 18.3, 21.3))(p)), hole)
    many(s, 6, lambda c, d, k: s.add(ball((5.4 * c, 5.4 * d, 10.8), (1.4, 1.4, 0.5)), hole))


def swimming_cap(s):
    """Very smooth, very tight, very pink about the ears."""
    blue, white = Finish("2A7AE0", 0.2, second="1850A0", grain=20), Finish("F4F6F8", 0.25, second="D0D6DE")
    cap = both(cut(ball((0, 0, -10), (16, 18, 18)), ball((0, 0, -11), (14, 16, 16))), lambda p: -10 - p[:, 2])
    s.add(cap, blue)
    for x in (-1, 1):
        s.add(ball((x * 15.4, -1, -7), (2.4, 4, 4.4)), blue, 1.5)
    s.add(lambda p: np.maximum(cap(p) - 0.35, np.abs(np.abs(p[:, 0]) - 2.6) - 1.3), white)
    # Goggles, pushed up.
    strap = lambda p: np.maximum(np.maximum(cap(p) - 1.0, np.abs(p[:, 2] + 1.6 - 0.12 * p[:, 1]) - 1.7), 0 * p[:, 0] - 9)
    s.add(strap, INK)
    for x in (-1, 1):
        way = turn((0, 0, 1), -x * 20)
        s.add(moved(box((0, 0, 0), (6.0, 2.6, 4.4), soft=2.0), (x * 6.8, 16.6, 0.6), way), Finish("FF9A20", 0.3, second="D06A08"))
        s.add(moved(box((0, 1.6, 0), (4.4, 2.0, 3.0), soft=1.4), (x * 6.8, 16.6, 0.6), way), lit("7AF0FF", 0.45))
    drops(s, ((-13, 14, -13), (15, 10, -15)), 1.7)


def party_hat(s):
    cone = spun([(0, -14), (13.6, -14), (0.8, 21), (0, 21)])
    s.add(cone, Finish("FF4E8E", 0.4, second="D82A6A", grain=20))
    s.add(corkscrew(cone, 17, 0.42, 0.5), Finish("FFE04A", 0.4, second="F0B820", grain=20))
    s.add(ring((0, 0, -13.6), 13.6, 1.5), Finish("38C8E8", 0.4, second="1890B8"))
    many(s, 16, lambda c, d, k: s.add(rod((13.6 * c, 13.6 * d, -13.6), (16.4 * c, 16.4 * d, -16.4), 1.3, 0.9), Finish("38C8E8", 0.4, second="1890B8")))
    s.add(ball((0, 0, 23), 3.4), Finish("38C8E8", 0.8, second="1890B8", grain=2))
    for k in range(13):  # a pompom made of ribbon
        h = 1 - 1.7 * (k + 0.5) / 13
        a = k * 2.4
        way = V(np.sqrt(1 - h * h) * np.cos(a), np.sqrt(1 - h * h) * np.sin(a), h)
        s.add(rod(V(0, 0, 23), V(0, 0, 23) + way * 8, 1.3, 0.8), Finish("38C8E8", 0.8, second="1890B8", grain=2))
    s.add(path(curve([(-13.4, 0, -14), (-11, 2, -21), (0, 3, -25), (11, 2, -21), (13.4, 0, -14)], 13), [0.7] * 13), WHITE)


def lampshade(s):
    cloth, trim = Finish("F6DEA6", 0.85, second="D8B468", grain=12), Finish("A8283A", 0.85, second="6E1422", grain=4)
    shape = spun([(9, 15), (10.2, 15), (13.4, 4), (19.4, -13), (18.2, -13), (12.2, 4)], soft=0.2)
    pleats = lambda p: shape(p) + 0.45 * np.cos(28 * np.arctan2(p[:, 1], p[:, 0]))
    s.add(pleats, cloth)
    s.add(ring((0, 0, 15), 9.8, 1.4), trim)
    s.add(ring((0, 0, -13), 19, 1.7), trim)
    fringe = spun([(18.2, -13), (19.8, -13), (20.0, -20), (18.6, -20)])
    s.add(lambda p: np.maximum(fringe(p), (np.abs((np.arctan2(p[:, 1], p[:, 0]) * 13 / np.pi) % 1 - 0.5) - 0.3) * 4.6), GOLD)
    # What it hung from. It is not hanging from it now.
    for a in (0, 60, 120):
        c, d = np.cos(np.radians(a)), np.sin(np.radians(a))
        s.add(rod((-9.6 * c, -9.6 * d, 14), (9.6 * c, 9.6 * d, 14), 0.9), STEEL)
    s.add(ring((0, 0, 14.4), 3.6, 1.1), STEEL)
    s.add(disc((0, 0, 9.6), 11, 0.8), Finish("5A3A24", 0.95))


def shower_cap(s):
    film, dot = Finish("BFE6F4", 0.2, second="8CC4DC", grain=14), Finish("FF6A9A", 0.3, second="E04478")
    r_ = lambda p: np.hypot(p[:, 0], p[:, 1])
    folds = lambda p: 0.9 * np.cos(18 * np.arctan2(p[:, 1], p[:, 0])) * np.clip((6 - p[:, 2]) / 14, 0, 1)
    puff = lambda p: ball((0, 0, 0), (21, 21, 16))(p) + folds(p)
    s.add(both(puff, lambda p: -10 - p[:, 2]), film)
    frill = lambda p: np.maximum(np.abs(r_(p) - 16.4 - np.clip(-10 - p[:, 2], 0, 9) * 0.55 - 1.0 * np.cos(20 * np.arctan2(p[:, 1], p[:, 0])) * np.clip((-10 - p[:, 2]) / 5, 0, 1)) - 0.9, np.maximum(-16 - p[:, 2], p[:, 2] + 9)) * 0.75
    s.add(frill, film)
    s.add(ring((0, 0, -10), 16.8, 1.4), Finish("FFFFFF", 0.6, second="D8E4EA"))
    for up, count, shift in ((8, 9, 0.0), (36, 7, 0.4), (66, 4, 0.1)):
        for k in range(count):
            a, e = 2 * np.pi * (k + shift) / count, np.radians(up)
            at = V(21 * np.cos(e) * np.cos(a), 21 * np.cos(e) * np.sin(a), 16 * np.sin(e))
            s.add(both(ball(at, 3.2), lambda p: puff(p) - 0.45), dot)


def flowerpot(s):
    """Something in it has not given up."""
    clay = Finish("D0683A", 0.95, second="96401C", grain=8)
    s.add(spun([(0, 15), (11.4, 15), (14.6, -5), (17.4, -5), (18.2, -15), (16.4, -15), (13, -5), (10.4, 13), (0, 13)], soft=0.4), clay)
    s.add(disc((0, 0, 15.2), 3.4, 0.6), INK)
    s.add(both(ball((-7, 11, 4), (5, 6, 6)), lambda p: spun([(0, 15), (11.4, 15), (14.6, -5), (0, -5)], soft=0.4)(p) - 0.3), Finish("E8C8A8", 1.0, second="D08A5E", grain=3))
    s.add(path(curve([(0, 0, 14), (1, 0, 20), (-1, 0, 26), (2, 0, 31)], 9), [1.2] * 9), GREEN)
    for x, z, a in ((6, 23, -28), (-6, 26, 30)):
        s.add(moved(ball((0, 0, 0), (5.4, 2.6, 1.6)), (x, 0, z), turn((0, 1, 0), a)), Finish("6FC04E", 0.7, second="3E8A28"))
    face_ = turn((1, 0, 0), -30)
    put = lambda f: moved(f, (2, 1, 33), face_)
    many(s, 8, lambda c, d, k: s.add(put(ball((5.4 * c, 0, 5.4 * d), (2.7 if abs(c) > 0.5 else 2.1, 1.2, 2.7 if abs(d) > 0.5 else 2.1))), WHITE))
    s.add(put(ball((0, 1, 0), (3.2, 1.8, 3.2))), YELLOW)


# ---- Rings ---------------------------------------------------------------------------------------

def one_ring_road(s):
    """There is no way off it."""
    r, mid = 15.4, V(0, 0, -3)
    far = lambda p: np.hypot(p[:, 0], p[:, 2] - mid[2])
    lap = lambda p: np.arctan2(p[:, 2] - mid[2], p[:, 0])
    flat = lambda low, high, y, half: (lambda p: np.maximum(np.maximum(low - far(p), far(p) - high), np.abs(p[:, 1] - y) - half))
    s.add(flat(r - 6.4, r + 6.4, 0, 2.4), Finish("4A4C55", 0.95, second="303238", grain=3))
    for edge in (r - 7.0, r + 7.0):
        s.add(ring(mid, edge, 1.8 if edge < r else 1.6, axis=1), GOLD)
    s.add(flat(r - 8.4, r + 7.6, -2.6, 1.0), GOLD)
    paint = Finish("FFFFFF", 0.5, glow=0.3, amount=0.0)
    s.add(lambda p: np.maximum(flat(r - 0.6, r + 0.6, 2.4, 0.5)(p), (np.abs((lap(p) * 6 / np.pi) % 1 - 0.5) - 0.27) * 8), paint)
    glass = Finish("1C2430", 0.2, second="101620")
    # Seen from above, going round and round.
    for a, side, m in ((142, 1, Finish("FF3A2A", 0.25, second="C01810")), (62, 1, Finish("FFD028", 0.25, second="E0A000")), (205, -1, Finish("3AA0FF", 0.25, second="1C68C8")),
                       (20, -1, Finish("F0F0F4", 0.25)), (262, 1, Finish("58E068", 0.25, second="2C9A3A")), (318, -1, Finish("FF8AC8", 0.25, second="D05090"))):
        c, d = np.cos(np.radians(a)), np.sin(np.radians(a))
        rot = np.stack([V(d, 0, -c) * side, V(c, 0, d), V(0, 1, 0)], -1)
        if np.linalg.det(rot) < 0:
            rot[:, 1] *= -1
        put = lambda f, rot=rot, c=c, d=d, side=side: moved(f, mid + V((r + 3.4 * side) * c, 2.2, (r + 3.4 * side) * d), rot)
        s.add(put(box((0, 0, 1.6), (4.7, 2.5, 1.5), soft=0.7)), m)
        s.add(put(box((-0.6, 0, 3.4), (2.7, 2.0, 1.2), soft=0.5)), glass)
        s.add(put(box((-0.8, 0, 4.4), (1.6, 1.7, 0.6), soft=0.2)), m)
        for w in (-1.5, 1.5):
            s.add(put(ball((4.6, w, 1.9), 1.0)), lit("FFF6C0", 1.0))
    # The sign says to go round again.
    s.add(rod((0, -2, 16), (0, -2, 27), 1.0), GREY)
    s.add(disc((0, -1, 30), 7.8, 1.0, axis=1), Finish("1E5AC8", 0.4, second="123C8A"))
    for k in range(3):
        a0 = np.radians(120 * k + 10)
        s.add(path([(4.3 * np.cos(a0 + t), 0.2, 30 + 4.3 * np.sin(a0 + t)) for t in np.linspace(0, 1.25, 5)], [0.9] * 5), paint)
        e, back = a0 + 1.67, a0 + 1.2
        s.add(slab([(4.3 * np.cos(e), 30 + 4.3 * np.sin(e)), (6.7 * np.cos(back), 30 + 6.7 * np.sin(back)), (2.0 * np.cos(back), 30 + 2.0 * np.sin(back))], 0.2, 0.8), paint)


def unscanned(s):
    """Red light, no beep."""
    band(s, GOLD)
    s.add(box((0, 0, 16), (15, 1.4, 10), soft=0.7), WHITE)
    x = -12.4
    for k, w in enumerate((1.1, 0.6, 1.6, 0.6, 1.0, 1.8, 0.6, 1.2, 0.6, 1.5)):
        s.add(box((x + w, 1.7, 16.8), (w, 0.5, 7.2)), INK)
        x += 2 * w + (1.0 if k % 3 else 0.7)
    s.add(box((0, 2.6, 17), (17.4, 0.7, 0.9)), lit("FF2020", 1.0))
    for x in (-1, 1):
        s.add(ball((x * 17.6, 2.6, 17), 1.7), lit("FF6A5A", 1.0))


def shortcut(s):
    band(s, SHINY)
    for x, y, r in ((-9, 0, 5.4), (9, 0, 5.4), (-14, 0, 3.6), (14, 0, 3.6)):
        s.add(rough(ball((x, y, 9.4 - abs(x) * 0.12), (r, r, r)), 2.6, 1.0, int(x + 20)), GREEN)
    s.add(box((0, 0, 21), (1.7, 1.7, 17), soft=0.4), WOOD)
    s.add(slab([(-9, 26), (11, 26), (18, 31), (11, 36), (-9, 36)], 1.4, 1.5, 0.4), Finish("FFD028", 0.6, second="E0A410"))
    s.add(slab([(8, 15), (-8, 15), (-14, 19), (-8, 23), (8, 23)], 1.4, 1.4, 0.4), WHITE)
    # A path with a corner in it, and the way everybody goes.
    s.add(path([(-6, 3.0, 31), (0, 3.0, 31), (8, 3.0, 31)], [1.1] * 3), INK)
    s.add(slab([(7, 28), (12, 31), (7, 34)], 3.0, 0.7), INK)
    s.add(path([(4, 3.0, 17.4), (0, 3.0, 20.6), (-3, 3.0, 17.4), (-8, 3.0, 19)], [0.9] * 4), RED)


def second_helping(s):
    """Bangers and mash. Again."""
    band(s, SHINY)
    lean = turn((1, 0, 0), -22)
    put = lambda f: moved(f, (0, 1, 9), lean)
    s.add(put(spun([(0, -1.6), (9, -1.6), (19, 2.6), (19, 4), (10, 0.6), (0, 0.6)], soft=0.3)), WHITE)
    s.add(put(ring((0, 0, 3.4), 18.4, 1.1)), BLUE)
    s.add(put(rough(ball((-1, -1, 3), (11, 9.6, 10)), 4, 1.3, 3)), Finish("F8E8A8", 0.8, second="E0C46C", grain=5))
    s.add(put(rough(both(ball((-1, -1, 3), (11.8, 10.4, 10.8)), lambda p: 7.6 + 1.8 * np.sin(np.arctan2(p[:, 1], p[:, 0]) * 5) - p[:, 2]), 3, 0.3, 5)), Finish("7A3E12", 0.15, second="52240A", grain=5))
    for a, b in (((-5, 1, 8), (-15, 2, 22)), ((3, 1, 9), (9, 2, 25))):
        s.add(put(rod(a, b, 3.7)), Finish("B85A2A", 0.3, second="7E3210", grain=3))
    for x, y, z in ((9, 9, 3), (13, 6, 4), (12, 10.4, 4), (6, 11.6, 3), (9.4, 12.6, 4), (14.6, 2, 4), (10.4, 8, 6.4)):
        s.add(put(ball((x, y, z), 2.2)), Finish("6CD03A", 0.4, second="3E9A1C"))


def on_read(s):
    """Two ticks, and nothing since Tuesday."""
    band(s, SHINY)
    bubble = Finish("F6F4EE", 0.5, second="DCD8CC", grain=20)
    s.add(box((0, 0, 18), (16, 3.2, 9.4), soft=3.0), bubble)
    s.add(slab([(-12, 11), (-3, 11), (-13, 3)], 0, 2.2, 0.6), bubble)
    tick = lit("2E8CFF", 0.7)
    for x in (-4.4, 3.4):
        s.add(path([(x - 4.4, 3.6, 18), (x - 1, 3.6, 14), (x + 6, 3.6, 23)], [1.4, 1.5, 1.4]), tick)


def all_the_shopping(s):
    """Seven bags, one finger."""
    s.add(ring((0, 0, 15), 9.4, 2.7, axis=1), GOLD)
    for x, y, z, w, lean, m in ((-15, 0, -10, 6.4, 14, Finish("F07A28", 0.5, second="C05410", grain=6)), (14.6, 0, -11, 6.6, -14, Finish("3AA858", 0.5, second="1E7038", grain=6)),
                                (-5.4, 5, -13, 6.4, 5, Finish("F4F2EC", 0.5, second="C8C6C0", grain=6)), (5.8, 6, -12, 6.2, -6, Finish("3A88D8", 0.5, second="1E5A9A", grain=6))):
        rot = turn((0, 1, 0), lean)
        out = lambda p, x=x, y=y, z=z, rot=rot: (p - V(x, y, z)) @ rot
        s.add(rough(lambda p, w=w, out=out: smax(np.abs(out(p)[:, 0]) - w + 0.09 * (out(p)[:, 2] + 9), smax(np.abs(out(p)[:, 1]) - 4.6, np.abs(out(p)[:, 2]) - 9, 1.6), 1.6), 5, 0.8, int(x + 20)), m)
        top = V(x, y, z) + rot @ V(0, 0, 8)
        for d in (-3, 3):
            s.add(path([top + V(d, 0, 0), (d * 0.5 + x * 0.12, y * 0.3, 6)], [1.2, 1.1]), m)
    s.add(rod((-17, -1, 0), (-21, -3, 14), 2.6, 2.0), BREAD)
    s.add(rod((16, -1, -2), (19, -1, 6), 1.9), Finish("F2F2DE", 0.5))
    for x in (17, 20, 24):
        s.add(rod((19, -1, 5), (x, -1, 14), 1.8, 0.8), GREEN)


def quite_bendy(s):
    """Somebody holding on to their own ankles."""
    def bow(low, high, y, thick, end=None, r=15.0):
        a = np.radians(np.linspace(low, high, 9))
        s_ = [(r * np.cos(t), y, -2 + r * np.sin(t)) for t in a]
        return path(s_, np.linspace(thick, end or thick, 9))
    kit, tights = Finish("FF4E96", 0.5, second="C82468", grain=9), Finish("5A3AC0", 0.6, second="381E88", grain=9)
    for y in (-3, 3):
        s.add(bow(262, 408, y, 2.7, 4.0), tights, 1.0)
        s.add(ball((15.4 * np.cos(np.radians(256)), y, -2 + 15.4 * np.sin(np.radians(256))), (4.6, 2.3, 2.4)), SKIN)
        s.add(bow(128, 254, y * 1.5, 2.6, 2.0), SKIN, 0.6)
        s.add(ball((15 * np.cos(np.radians(248)), y * 1.4, -2 + 15 * np.sin(np.radians(248))), 2.7), SKIN)
    s.add(bow(44, 124, 0, 5.4, 5.0), kit)
    for y in (-3, 3):
        s.add(ball((15 * np.cos(np.radians(126)), y * 1.4, -2 + 15 * np.sin(np.radians(126))), 3.6), kit, 1.0)
    head = V(18.6 * np.cos(np.radians(152)), 0, 0.6 + 19 * np.sin(np.radians(152)))
    s.add(ball(head, 6.8), SKIN)
    s.add(both(ball(head + V(-0.6, -0.8, 0), 7.4), lambda p: (p - head) @ V(0.35, 0.72, 0.6) - 1.2), Finish("6A3A1A", 0.8, second="3E1E0A", grain=3))
    s.add(ball(head + V(-6, -3, -6.4), 3.6), Finish("6A3A1A", 0.8, second="3E1E0A", grain=3))
    for x in (-1, 1):
        s.add(ball(head + V(x * 2.4, 6.0, 2.6), 1.0), INK)
    s.add(path([head + V(-2.4, 6.5, -0.6), head + V(0, 7.0, -1.8), head + V(2.4, 6.5, -0.6)], [0.6] * 3), RED)


def onion_ring(s):
    crumb = Finish("D8902E", 0.95, second="96520E", grain=3, amount=0.8)
    whole = rough(rough(ring((0, 0, 0), 13, 6.0, axis=1), 6, 1.4, 3), 2.2, 0.9, 7)
    bite = lambda p: np.minimum(ball((8, 5, 15), 8.4)(p), ball((16, 5, 8), 7)(p))
    s.add(cut(whole, bite), crumb)
    s.add(cut(ring((0, 0, 0), 13, 4.2, axis=1), lambda p: bite(p) + 1.6), Finish("FBF6E4", 0.35, second="DCE0B8", grain=4))
    s.add(cut(ring((0, 0, 0), 13, 2.0, axis=1), lambda p: bite(p) + 2.4), Finish("D8E0A8", 0.35, second="B8C888"))


def washer(s):
    metal, rust = Finish("A9B0B8", 0.4, 0.7, second="6E7680", grain=7), Finish("A8501E", 0.95, second="6E2E0C", grain=4)
    flat = cut(disc((0, 0, 0), 18, 2.2, axis=1, soft=0.6), disc((0, 0, 0), 8.4, 6, axis=1))
    s.add(flat, metal)
    for x, z, r in ((11, 11, 6), (-13, -4, 5), (2, -15, 4)):
        s.add(both(lambda p: flat(p) - 0.35, rough(ball((x, 0, z), r), 4, 1.8, int(x + 20))), rust)
    # And a bit of what it was supposed to keep in.
    s.add(ball((-4, 1.6, -18), (3, 2.4, 3)), DROP)
    s.add(ball((-4, 1, -26), (2.6, 2.6, 3.6)), DROP)
    s.add(rod((-4, 1, -26), (-4, 1, -20.6), 1.6, 0.4), DROP)


def ring_pull(s):
    tin = Finish("D4D9E0", 0.25, 0.7, second="98A0AC", grain=12)
    egg = outline([(12 * np.cos(a) * (1 - 0.13 * np.sin(a)), 21 * np.sin(a)) for a in np.linspace(0, 2 * np.pi, 32, endpoint=False)])
    hole = outline([(0 + 7.6 * np.cos(a), 7 + 9 * np.sin(a)) for a in np.linspace(0, 2 * np.pi, 24, endpoint=False)])
    small = outline([(6 * np.cos(a), -11.4 + 4.6 * np.sin(a)) for a in np.linspace(0, 2 * np.pi, 20, endpoint=False)])
    f = lambda p: egg(p[:, [0, 2]])
    g = lambda p: hole(p[:, [0, 2]])
    h = lambda p: small(p[:, [0, 2]])
    # The rim is rolled over all the way round.
    s.add(lambda p: smax(np.maximum(f(p), np.maximum(-g(p), -h(p))), np.abs(p[:, 1]) - 1.1, 0.4), tin)
    s.add(lambda p: np.hypot(f(p) + 1.8, p[:, 1]) - 2.3, tin)
    s.add(lambda p: np.hypot(g(p) - 0.9, p[:, 1]) - 1.8, tin)
    s.add(box((0, -0.4, -12), (3.6, 0.8, 4.6), soft=0.5), tin)
    s.add(disc((0, 0.8, -12.6), 2.4, 1.6, axis=1, soft=0.7), Finish("8A929E", 0.3, 0.7))
    s.add(slab([(-5, -19), (5, -19), (6.6, -26), (3, -30), (-4, -28), (-7, -25)], -1.6, 0.8), Finish("3AB0E0", 0.3, second="1A78A8"))


def cracker_ring(s):
    """One size fits nobody."""
    plastic = Finish("FF5AA8", 0.25, second="D82A80", grain=20)
    s.add(cut(lambda p: np.maximum(np.abs(np.hypot(p[:, 0], p[:, 2] + 7) - 12.6) - 1.5, np.abs(p[:, 1]) - 3.4), box((0, 0, -21), (4, 9, 6))), plastic)
    s.add(spun([(0, 4), (8, 4), (12, 8), (0, 8)], soft=0.4), Finish("FFD23A", 0.25, 0.4, second="E0A010"))

    def gem(p):
        q = p - V(0, 0, 9)
        d = np.full(len(q), -1e9)
        for tilt, far, count, shift in ((0, 14, 8, 0), (45, 13.4, 8, 0.5), (-40, 11, 8, 0.5)):
            for k in range(count):
                a = 2 * np.pi * (k + shift) / count
                t = np.radians(tilt)
                d = np.maximum(d, q @ V(np.cos(a) * np.cos(t), np.sin(a) * np.cos(t), np.sin(t)) - far)
        return np.maximum(d, q[:, 2] - 11)
    s.add(gem, Finish("38E8F0", 0.08, glow=0.3, second="18A8E0", grain=16, amount=0.7))
    many(s, 4, lambda c, d, k: s.add(path([(9 * (c + d) * 0.72, 9 * (d - c) * 0.72, 5), (14.6 * (c + d) * 0.72, 14.6 * (d - c) * 0.72, 11), (12.4 * (c + d) * 0.72, 12.4 * (d - c) * 0.72, 15)], [1.7, 1.6, 1.4]), Finish("FFD23A", 0.25, 0.4, second="E0A010")))


# ---- Necklaces: the cord always comes first, because it is made again to go round a neck ----------

def dog_tags(s):
    hung(s, SHINY)
    s.add(ring((0, 0, 0), 2.4, 0.9, axis=1), SHINY)
    lean = turn((0, 1, 0), 28)
    put = lambda f: moved(f, (-7, -0.6, -10), lean)
    bone = lambda p: np.minimum(np.maximum(np.abs(p[:, 0]) - 9, np.abs(p[:, 2]) - 3.2), np.hypot(np.abs(p[:, 0]) - 9.4, np.abs(p[:, 2]) - 3.6) - 4.2)
    s.add(put(lambda p: smax(bone(p), np.abs(p[:, 1]) - 1.3, 0.5)), GOLD)
    s.add(disc((8, 1.4, -12), 11, 1.4, axis=1, soft=0.5), Finish("2A8AE0", 0.35, second="1858A0", grain=20))
    s.add(ring((8, 2.4, -12), 10.2, 0.9, axis=1), SHINY)
    s.add(ball((8, 2.8, -15), (4.6, 1.1, 3.8)), WHITE)
    for x, z in ((-5.6, -10), (-2, -6.6), (2, -6.6), (5.6, -10)):
        s.add(ball((8 + x, 2.8, z), (1.7, 1.0, 2.2)), WHITE)


def monocle(s):
    """It has seen what you are wearing."""
    hung(s, GOLD)
    skin, brow = Finish("F4C6A2", 0.7, second="E0A67E"), Finish("5A3418", 0.9, second="3A200E", grain=3)
    s.add(disc((0, 0, -14), 14.4, 1.6, axis=1), skin)
    s.add(ring((0, 0, -14), 15.4, 1.9, axis=1), GOLD)
    s.add(ball((0, 0, 2.4), 2.6), GOLD)
    lid = lambda p: p[:, 2] + 14.6 + 0.12 * p[:, 0]
    s.add(both(ball((0, 1.4, -16.4), (11, 1.9, 7.4)), lid), WHITE)
    s.add(both(ball((1.6, 2.4, -16.4), (5.0, 1.8, 5.4)), lid), Finish("2E9A74", 0.3, second="1A6A4E"))
    s.add(both(ball((1.6, 3.4, -16.8), (2.6, 1.5, 2.8)), lid), INK)
    s.add(both(ball((0, 1.2, -14.2), (11.6, 2.8, 5.0)), lambda p: -lid(p)), Finish("E8AA80", 0.7, second="CC8A60"))
    s.add(path([(-11, 2.0, -13.2), (0, 3.4, -14.6), (11, 2.0, -15.9)], [0.9, 1.2, 0.9]), brow)
    s.add(path([(-10, 2.0, -4.4), (0, 2.6, -5.6), (9.6, 2.2, -9)], [1.7, 2.3, 1.4]), brow)


def stopwatch(s):
    hung(s, INK)
    s.add(disc((0, 0, -15), 15.4, 3.4, axis=1, soft=1.4), SHINY)
    s.add(disc((0, 3.0, -15), 12.6, 0.9, axis=1), WHITE)
    s.add(rod((0, 0, -1), (0, 0, 2), 2.4), SHINY)
    s.add(disc((0, 0, 3), 3.8, 1.8, soft=0.5), RED)
    for x in (-1, 1):
        s.add(rod((x * 9.6, 0, -5), (x * 13.4, 0, -1.4), 1.9), SHINY)
        s.add(rod((x * 12.4, 0, -2.4), (x * 14, 0, -0.8), 2.7), INK)
    many(s, 12, lambda c, d, k: s.add(rod(((8.6 if k % 3 == 0 else 9.8) * c, 4.0, -15 + (8.6 if k % 3 == 0 else 9.8) * d), (11.2 * c, 4.0, -15 + 11.2 * d), 0.8), INK))
    s.add(rod((-2.4, 4.6, -18), (6.4, 4.6, -7), 1.0, 0.7), lit("FF3020", 0.4))
    s.add(disc((0, 4.4, -15), 1.9, 0.9, axis=1), RED)


def cowbell(s):
    hung(s, LEATHER)
    brass = Finish("E0A83A", 0.35, 0.7, second="9A661A", grain=7)

    def bell(grow):
        def f(p):
            t = (0 - p[:, 2]) / 24
            return smax(smax(np.abs(p[:, 0]) - 8 - 5.6 * t - grow, np.abs(p[:, 1]) - 4.4 - 4.4 * t - grow, 2.0), np.maximum(p[:, 2] + 1 - grow, -25 - p[:, 2] - (9 if grow < 0 else 0)), 0.8) * 0.9
        return f
    s.add(cut(bell(0), bell(-1.6)), brass)
    s.add(both(cut(bell(0.9), bell(-1.0)), lambda p: p[:, 2] + 21.6), brass)
    for x in (-1, 1):
        for z in (-5, -11, -17):
            s.add(ball((x * (6 + 0.234 * -z * 0.9), 4.6 - 0.17 * z, z), 1.2), Finish("8A5A18", 0.4, 0.6))
    s.add(both(ring((0, 0, 0), 4.0, 1.5, axis=1), lambda p: -1.6 - p[:, 2]), brass)
    s.add(rod((0, 0, -6), (1.5, 1, -26), 1.1), IRON)
    s.add(ball((1.6, 1, -27.6), 3.8), IRON)


def bit_of_string(s):
    """It is a bit of string."""
    line = curve([(0, 0, 2), (-8, 0, 5), (-14, 0, 12), (-13.4, 0, 22), (-7, 0, 28), (0, 0, 29), (7, 0, 28), (13.4, 0, 22), (14, 0, 12), (8, 0, 5), (0, 0, 2)], 41)
    twine = Finish("D8B87E", 0.95, second="8E6A36", grain=1.8, amount=0.9)
    s.add(rough(path(line, [1.5] * 41), 2.4, 0.4, 3), twine)
    s.add(rough(ball((0, 0.4, 1.4), (3.6, 3.2, 3.2)), 2, 0.7, 4), twine)
    for x in (-1, 1):
        s.add(path(curve([(0, 1, 1.6), (x * 8, 2, 4.4), (x * 12, 2, -0.6), (x * 8, 2, -4.6), (0, 1, 1)], 13), [1.4] * 13), twine)
        end = V(x * 7, 1, -17 - 3 * x)
        s.add(path(curve([(0, 0.6, 0), (x * 3, 1, -7), (x * 4.6, 1, -12), end], 9), [1.4] * 9), twine)
        for k in (-1, 0, 1):
            s.add(rod(end, end + V(k * 2.6 + x, 0.4 * k, -5.4), 0.8, 0.4), twine)


def whistle(s):
    hung(s, RED)
    body, dark = Finish("FFC21E", 0.25, second="E08E08", grain=20), Finish("1E1410", 0.9, amount=0.0)
    side = outline([(-4 + 10.4 * np.cos(a), -13 + 10.4 * np.sin(a)) for a in np.linspace(np.pi / 2, 2 * np.pi - 0.1, 24)] + [(20, -10), (20, -2.6)])
    s.add(lambda p: smax(side(p[:, [0, 2]]), np.abs(p[:, 1]) - 6, 1.2), body)
    s.add(box((4.4, 0, -3), (3.0, 4.6, 3.4)), dark)
    s.add(ball((2.6, 0, -5.4), 3.8), CREAM)
    s.add(disc((-4, 0, -13), 5.6, 6.5, axis=1), Finish("E08E08", 0.3, second="B86A04"))
    s.add(box((17.6, 0, -6.4), (1.4, 6.5, 4.0), soft=0.5), INK)
    s.add(ring((-1, 0, 0.2), 2.8, 1.1, axis=1), SHINY)


def air_freshener(s):
    """In the shape of what it smells of."""
    hung(s)
    shape = [(-19, -20), (-19.4, -13), (-17, -10.6), (-11.4, -9.6), (-6.4, -2.4), (6, -2.4), (11.4, -9), (18, -11), (19.4, -14), (19, -20)]
    s.add(slab([(x * 1.09, -11.6 + (z + 11.6) * 1.17) for x, z in shape], 0, 0.8), WHITE)
    s.add(slab(shape, 0.5, 1.0), Finish("28B878", 0.6, second="158050", grain=20))
    pane = Finish("CFF4FF", 0.3, glow=0.12, amount=0.1)
    s.add(slab([(-9, -9.6), (-5.4, -4.4), (-1.2, -4.4), (-1.2, -9.6)], 1.4, 0.7), pane)
    s.add(slab([(0.8, -9.6), (0.8, -4.4), (5.2, -4.4), (9, -9.6)], 1.4, 0.7), pane)
    for x in (-10.4, 10.4):
        s.add(disc((x, 0.8, -20), 5.0, 1.8, axis=1), INK)
        s.add(disc((x, 1.4, -20), 2.3, 1.8, axis=1), SHINY)
    s.add(ball((17.4, 1.5, -13.6), (1.5, 0.8, 1.3)), lit("FFF2A0", 0.8))
    s.add(ring((0, 0, 0.4), 2.2, 0.9, axis=1), WHITE)
    for k, x in enumerate((-20, -14.6)):  # you can nearly smell it
        s.add(path(curve([(x, 0, -5 + 3 * k), (x - 2.6, 0, 0 + 3 * k), (x + 1.4, 0, 5 + 3 * k), (x - 1.6, 0, 10 + 3 * k)], 9), [1.0, 1.2, 1.3, 1.3, 1.3, 1.2, 1.0, 0.8, 0.5]), Finish("A8F0C8", 0.6, glow=0.3, amount=0.1))


WEAPONS_FOUND = {
    "PlungerOfFullCommitment": plunger, "GardenGnomeOfBluntOpinions": garden_gnome, "TennisRacketOfShoutingAtTheUmpire": tennis_racket,
    "RollingPinOfSternWords": rolling_pin, "SpadeOfCallingItASpade": spade, "StepladderOfGettingAboveYourself": stepladder,
    "RolledUpNewspaper": newspaper, "WetTowel": wet_towel, "MopOfLastResort": mop, "LeekOfModestThreat": leek,
    "FishingRodOfTheOneThatGotAway": fishing_rod, "WaterPistolOfMildInconvenience": water_pistol, "BoomerangOfUnresolvedIssues": boomerang,
    "DartboardOfNearlyATrebleTwenty": dartboard, "PeashooterPeasNotIncluded": peashooter, "CoatHangerAndAShoelace": coat_hanger,
    "PaperPlanesOfBoredom": paper_planes, "ClothesPegsFiredInAnger": clothes_pegs,
    "PlasmaBallFromTheNineties": plasma_ball, "KaraokeMicrophoneOfMisplacedConfidence": karaoke, "LavaLampOfDeepThoughts": lava_lamp,
    "DeskLampOfInterrogation": desk_lamp, "BroomWithoutAWitch": broom, "BirthdayCandle": birthday_candle, "BubbleWand": bubble_wand,
    "RemoteForADifferentTelly": remote}

STUFF = {
    "WigOfPlausibleDeniability": wig, "SombreroOfPersonalShade": sombrero, "MortarboardOfCrushingDebt": mortarboard,
    "WizardHatFromThePoundShop": wizard_hat, "HardHatOfSoftOpinions": soft_hard_hat, "HeadbandOfTakingItTooSeriously": headband,
    "VikingHelmetHistoricallyInaccurate": viking, "Colander": colander, "SwimmingCapOfNoDignity": swimming_cap,
    "HatFromSomeoneElsesParty": party_hat, "LampshadeFromAGoodNight": lampshade, "ShowerCap": shower_cap, "FlowerpotUpsideDown": flowerpot,
    "TheOneRingRoad": one_ring_road, "RingOfForgettingToScanIt": unscanned, "RingOfKnowingAShortcut": shortcut,
    "RingOfTheSecondHelping": second_helping, "RingOfLeavingItOnRead": on_read, "RingOfAllTheShoppingInOneTrip": all_the_shopping,
    "RingOfBeingQuiteBendyActually": quite_bendy, "OnionRing": onion_ring, "WasherFromUnderTheSink": washer, "RingPull": ring_pull,
    "ToyRingFromACracker": cracker_ring,
    "DogTagsOfAGoodBoy": dog_tags, "MonocleOfQuietDisapproval": monocle, "StopwatchOfTimingYourself": stopwatch,
    "CowbellOfBeingFound": cowbell, "BitOfString": bit_of_string, "WhistleNobodyRespects": whistle, "AirFreshenerNewCarSmell": air_freshener}

# How each hat sits on a head: see HATS in worn.py.
HATS = {
    "WigOfPlausibleDeniability": ((0.86, 0.98, 0.95), -8, 171.0), "SombreroOfPersonalShade": ((0.90, 1.0, 0.92), -11, 172.5),
    "MortarboardOfCrushingDebt": ((0.92, 1.05, 0.95), -10, 171.0), "WizardHatFromThePoundShop": ((0.90, 1.02, 1.0), -11, 173.0),
    "HardHatOfSoftOpinions": ((0.86, 0.98, 0.92), -8, 172.5), "HeadbandOfTakingItTooSeriously": ((0.84, 0.96, 0.95), -8.8, 170.0),
    "VikingHelmetHistoricallyInaccurate": ((0.86, 0.98, 0.92), -9, 172.0), "Colander": ((0.82, 0.94, 0.88), -8, 172.5),
    "SwimmingCapOfNoDignity": ((0.86, 0.92, 0.90), -10, 170.0), "HatFromSomeoneElsesParty": ((0.80, 0.80, 0.95), -14, 180.0),
    "LampshadeFromAGoodNight": ((0.95, 1.05, 1.0), -13, 172.0), "ShowerCap": ((0.84, 0.92, 0.92), -10, 172.0),
    "FlowerpotUpsideDown": ((0.92, 1.02, 0.95), -15, 172.0)}

# And what else round_neck in worn.py should know about what hangs round a neck, if anything.
NECKS = {
    "DogTagsOfAGoodBoy": (0.55, SHINY), "MonocleOfQuietDisapproval": (0.55, GOLD), "StopwatchOfTimingYourself": (0.55, INK),
    "CowbellOfBeingFound": (0.6, LEATHER), "BitOfString": (0.7, Finish("D8B87E", 0.95, second="8E6A36", grain=1.8, amount=0.9)),
    "WhistleNobodyRespects": (0.55, RED), "AirFreshenerNewCarSmell": ()}
