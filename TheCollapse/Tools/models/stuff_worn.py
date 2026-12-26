"""More to find: everything made of cloth, and shoes. The same rules as in stuff.py.

Shoes are sculpted one at a time, pointing along +Y with the sole at the bottom, so that worn_more.py can put the same
one on a foot. Here they are turned to be looked at from the side."""
from stuff import *


# ---- What they have in common --------------------------------------------------------------------

def sq(x, z, wide, high):
    return lambda q: np.maximum(np.abs(q[:, 0] - x) - wide, np.abs(q[:, 1] - z) - high)


def dot(x, z, r, squash=1.0):
    return lambda q: np.hypot(q[:, 0] - x, (q[:, 1] - z) / squash) - r


def stroke(points, r):
    """A line drawn with a pen."""
    pts = [V(*p) for p in points]

    def f(q):
        best = np.full(len(q), 1e9)
        for a, b in zip(pts, pts[1:]):
            e, w = b - a, q - a
            t = np.clip((w @ e) / max(e @ e, 1e-9), 0, 1)
            best = np.minimum(best, np.linalg.norm(w - t[:, None] * e, axis=-1))
        return best - r
    return f


def any_of(*flats):
    return lambda q: np.min([f(q) for f in flats], axis=0)


def all_of(*flats):
    return lambda q: np.max([f(q) for f in flats], axis=0)


def shifted(flat, x, z, size=1.0):
    return lambda q: flat((q - V(x, z)) / size) * size


def splat(x, z, r, seed=0, arms=5):
    """Something that was thrown, or spilt."""
    def f(q):
        a, d = np.arctan2(q[:, 1] - z, q[:, 0] - x), np.hypot(q[:, 0] - x, q[:, 1] - z)
        return (d - r * (1 + 0.17 * np.sin(2 * a + seed) + 0.11 * np.sin((arms - 1) * a + seed * 2.3) + 0.09 * np.sin((arms + 4) * a + seed * 1.7))) * 0.8
    return f


HEART = outline([(0, -5), (4, -0.8), (4.9, 1.8), (4.2, 3.9), (2.4, 4.6), (0.7, 3.8), (0, 2.6), (-0.7, 3.8), (-2.4, 4.6), (-4.2, 3.9), (-4.9, 1.8), (-4, -0.8)])
STAR = outline([(np.sin(k * np.pi / 5) * (4.6 if k % 2 == 0 else 1.9), np.cos(k * np.pi / 5) * (4.6 if k % 2 == 0 else 1.9)) for k in range(10)])
SEVEN = stroke([(-3.4, 5.6), (3.4, 5.6), (-0.9, -5.6)], 1.35)
ZED = stroke([(-2.4, 3), (2.4, 3), (-2.4, -3), (2.4, -3)], 0.9)
SMILE = any_of(dot(-1.7, 1.4, 0.75, 1.5), dot(1.7, 1.4, 0.75, 1.5), stroke([(-2.6, -0.9), (-1.5, -2.2), (0, -2.7), (1.5, -2.2), (2.6, -0.9)], 0.55))


def mark(s, shape, flat, finish, out=0.4, back=False):
    """Something printed or sewn on the front of a shape. flat is what it looks like from there."""
    side = 1 if back else -1
    s.add(both(lambda p: shape(p) - out, lambda p: np.maximum(flat(p[:, [0, 2]]), side * p[:, 1])), finish)


def so_far(s):
    """Everything there is up to now, as one shape."""
    t = Sculpt()
    t.parts = list(s.parts)
    return t.field


def place(s, one, at=(0, 0, 0), rot=None, size=1.0):
    t = Sculpt()
    one(t)
    for f, m, blend in t.parts:
        s.add(moved(f, at, rot, size), m, blend)


def both_feet(s, one, other=None, spin=-38, gap=8.6, ahead=5.0):
    """A pair, turned so that you see them from the side, one a little in front."""
    rot = turn((0, 0, 1), spin)
    place(s, one, rot @ V(-gap, ahead, 0), rot)
    place(s, other or one, rot @ V(gap, -ahead, 0), rot)


def blown(p, low, high, wind):
    return p - V(1, 0, 0) * (wind * np.clip((high - p[:, 2]) / (high - low), 0, 1) ** 1.6)[:, None]


def flared(low, high, top, bottom, deep=0.62, folds=0.0, many=18, hem=None, thick=1.5, wind=0.0):
    """A skirt with nobody in it. hem lifts the bottom, going by the angle, and wind takes it to one side."""
    def f(p):
        p = blown(p, low, high, wind)
        a = np.arctan2(p[:, 1], p[:, 0])
        t = np.clip((high - p[:, 2]) / (high - low), 0, 1)
        up = hem(a) if hem else 0.0
        w = top + (bottom - top) * t ** 0.8 + np.maximum(up, 0) * 0.45 * t
        ridge = folds * np.cos(many * a) * (0.35 + 0.65 * t)
        r = (np.hypot(p[:, 0] / w, p[:, 1] / (w * deep)) - 1) * w * (deep + 1) / 2 - ridge
        return np.maximum(np.maximum(r, -(r + thick)), np.maximum(low + up - p[:, 2], p[:, 2] - high)) * 0.7
    return f


# ---- Chests --------------------------------------------------------------------------------------

# A flat face has corners only under its frame, where no light gets in. A trace of glow keeps it from going dark.
CLEAN = Finish("F4F2EA", 0.7, glow=0.02, second="D8D4C8", grain=12)
PLUSH, SATIN = Finish("7A2A52", 1.0, second="431230", grain=3, amount=0.7), Finish("E0BC74", 0.8, second="A88240", grain=4)
TEAM, RIVAL = Finish("6A2C9C", 0.75, second="42186A"), Finish("F2D22E", 0.7, second="C09A14")
TOMATO = Finish("D8281A", 0.35, second="8E120C", grain=3)
LIFE, BAIZE = Finish("F4641A", 0.75, second="B83E08"), Finish("127A52", 0.6, second="084830", grain=5)
LAB, GOO = Finish("EEF0F2", 0.85, second="C2C8D0", grain=10), Finish("7CF03A", 0.3, glow=0.45, second="3EA018", grain=4)
BIN, TIES = Finish("42424F", 0.2, second="17171E", grain=7, amount=0.6), Finish("F2C81E", 0.4, second="B88E0C")
TOWEL, BAND = Finish("4AA6D8", 1.0, second="2E78A8", grain=2), Finish("F4F2EA", 1.0, second="CFCBBE", grain=2)
SHIRTING, STAIN, STAIN_EDGE = Finish("E2DCCB", 0.9, second="B9B19B", grain=9), Finish("7E9A1E", 0.5, second="4E6A0E", grain=4), Finish("4A4A10", 0.6, second="2E300A", grain=4)
BIB, PIPING = Finish("FFF4B0", 0.9, glow=0.02, second="E4D68A", grain=9), Finish("3E9AD0", 0.8, second="25709E")
SAUCE, PEA = Finish("E0521C", 0.4, second="A8300C", grain=4), Finish("58B82E", 0.5, second="357A16")
BARE = Finish("D8A07C", 0.6, second="A8704E")


def dressing_gown(s):
    """Dressed from the neck to as far as the camera sees."""
    shape = torso(s, PLUSH, 11, 23, 16.5, 6, cuff=SATIN)
    mark(s, shape, outline([(-7, 26), (7, 26), (0, 3)]), WHITE, 0.3)
    mark(s, shape, outline([(-1.7, 18), (1.7, 18), (1.2, 15), (2.6, 7), (0, 3.4), (-2.6, 7), (-1.2, 15)]), BLUE, 1.0)
    for x in (-1, 1):
        s.add(box((x * 3.4, 6.0, 17.2), (2.9, 1.0, 1.5), turn((0, 1, 0), x * 34), soft=0.4), WHITE)
        mark(s, shape, stroke([(x * 8.4, 22), (x * 7.4, 14), (x * 0.8, 1), (x * 0.8, -3)], 2.3), SATIN, 1.5)
        s.add(box((x * 9.4, 6.6, -12), (4.0, 1.1, 4.4), soft=0.8), PLUSH)
        s.add(box((x * 9.4, 7.2, -8.4), (4.2, 1.0, 1.0), soft=0.4), SATIN)
    mark(s, shape, stroke([(0.8, -4), (1.4, -24)], 0.7), SATIN, 0.7)
    strip(s, shape, -5.4, -2.2, SATIN, 1.4)
    s.add(ball((0, 8.4, -3.8), (2.8, 1.8, 2.4)), SATIN)
    for x, z in ((-3.4, -15), (3.8, -13)):
        s.add(path([(0, 8.8, -4), (x * 0.7, 9.4, -9), (x, 8.8, z)], [1.2, 1.3, 1.5]), SATIN)


def team_shirt(s):
    """Somebody has let you know what they think of it."""
    shape = torso(s, TEAM, 8, 19, 15, 5.4, cuff=TEAM)
    s.add(both(lambda p: shape(p) - 0.3, lambda p: 14.2 - np.abs(p[:, 0]) - 0.25 * (p[:, 2] - 6)), RIVAL)
    mark(s, shape, any_of(stroke([(-6, 21), (0, 11)], 1.3), stroke([(6, 21), (0, 11)], 1.3)), RIVAL, 0.7)
    strip(s, shape, -21, -17.6, RIVAL)
    mark(s, shape, shifted(SEVEN, -1, -3.5, 1.35), RIVAL, 0.7)
    mark(s, shape, outline([(6.4, 11), (11.4, 11), (11.4, 7), (8.9, 4.4), (6.4, 7)]), WHITE, 0.7)
    s.add(rough(both(lambda p: shape(p) - 1.5, lambda p: np.maximum(splat(-8.6, 8.4, 4.2, 1)(p[:, [0, 2]]), -p[:, 1])), 3, 0.4), TOMATO)
    for x, z, long in ((-9.6, 5, 5), (-7, 5, 3)):
        s.add(rod((x, 7.0, z), (x, 7.0, z - long), 1.0), TOMATO)
    for x, z in ((-9.6, 9.4), (-7.6, 7.2), (-7.4, 10)):
        s.add(ball((x, 8.3, z), (0.8, 0.6, 0.8)), YELLOW)


def life_jacket(s):
    """There is no water for miles."""
    shape = torso(s, LIFE, 0, 19, 13, 6.0, strap=5.4)
    for x in (-1, 1):
        for z, wide, high in ((8.0, 4.6, 5.2), (-3.4, 5.8, 5.0), (-14.6, 5.8, 5.0)):
            s.add(box((x * (wide + 0.9), 5.6, z), (wide, 4.0, high), soft=2.6), LIFE)
            s.add(box((x * (wide + 0.9), -5.6, z), (wide, 3.6, high), soft=2.6), LIFE)
    s.add(both(ring((0, -1, 19), 8.4, 4.0, squash=(1.05, 0.8)), lambda p: p[:, 1] - 4), LIFE)
    tape = Finish("F4F6F8", 0.25, glow=0.2, amount=0.1)
    for z in (2.2, -9.0):
        s.add(both(lambda p: smax(box((0, 0, z), (13.8, 10.4, 1.7), soft=1.2)(p), 0 * p[:, 0] - 9, 0), lambda p: 6.2 - np.maximum(np.abs(p[:, 1]), np.abs(p[:, 0]) - 6)), INK)
        s.add(box((0, 10.6, z), (3.2, 1.3, 2.5), soft=0.5), YELLOW)
    for x in (-1, 1):
        s.add(box((x * 6, 9.6, 10.8), (4.0, 0.6, 1.4)), tape)
    s.add(rod((8.2, 9, 16), (8.2, 9, 20), 2.0), lit("FF3A2A", 0.9))
    s.add(path([(-6, 7, 14), (-5, 10.4, 7), (-5, 10.8, 5)], [0.5, 0.5, 0.5]), WHITE)
    s.add(disc((-5.4, 11, 3), 2.2, 1.4, axis=1, soft=0.4), YELLOW)
    s.add(box((-2.8, 11, 4.2), (2.2, 1.3, 0.9), soft=0.3), YELLOW)


def waistcoat(s):
    """He has never made a break of more than eleven."""
    t = Sculpt()
    shape = torso(t, BAIZE, 0, 19, 14, 6.2, strap=4.0)
    shape = cut(shape, lambda p: np.maximum(p[:, 2] + 14.0 + 0.9 * np.abs(np.abs(p[:, 0]) - 6.2) - 0.0, -p[:, 1] - 20) + 0.0)
    s.add(shape, BAIZE)
    mark(s, shape, outline([(-8.6, 22), (8.6, 22), (0, -1.5)]), CLEAN, 0.35)
    for x in (-1, 1):
        mark(s, shape, stroke([(x * 8.2, 21), (x * 0.4, -1.6)], 0.8), GOLD, 0.7)
        s.add(moved(blade([(0, 0), (6.4, 3.4), (6.4, -3.4)], 1.7), (0, 7.2, 14.6), turn((0, 1, 0), 0 if x > 0 else 180)), INK)
        mark(s, shape, stroke([(x * 4.6, -5.4), (x * 10.6, -4.6)], 0.8), GOLD, 0.6)
    s.add(ball((0, 7.8, 14.6), (1.7, 1.5, 1.8)), INK)
    mark(s, shape, stroke([(0, -2), (0, -14)], 0.35), INK, 0.5)
    for z in (-3.6, -7.4, -11.2):
        s.add(ball((1.9, 7.0, z), 1.2), GOLD)
    s.add(ball((7.6, 7.0, -3.0), 3.4), Finish("D01C18", 0.1, second="A01010"))
    s.add(box((-7.6, 7.0, -3.2), (2.2, 2.0, 2.2), soft=0.3), Finish("2A78E0", 0.9, second="1A56A8"))
    a, b = V(-19, -9, -20), V(17, -9, 25)
    s.add(rod(a, a + (b - a) * 0.32, 2.0, 1.7), DARKWOOD)
    s.add(rod(a + (b - a) * 0.32, b, 1.7, 1.0), Finish("E0B46A", 0.4, second="B8863E"))
    s.add(rod(b, b + (b - a) * 0.035, 1.2), Finish("2A78E0", 0.9))


def lab_coat(s):
    """The experiment is still going on."""
    shape = torso(s, LAB, 11, 23, 15.5, 6, cuff=LAB)
    mark(s, shape, outline([(-6.6, 26), (6.6, 26), (0, 4)]), Finish("34506E", 0.9, second="1E3248"), 0.3)
    dim = Finish("B8C0CA", 0.85, second="98A2AE")
    for x in (-1, 1):
        mark(s, shape, outline([(x * 6, 23), (x * 9.6, 14), (x * 6.6, 12.4), (x * 0.4, 3), (x * 0.4, 6)]), dim, 1.0)
    mark(s, shape, stroke([(0, 4), (0, -25)], 0.55), INK, 0.45)
    for z in (0, -7, -14):
        s.add(ball((2.4, 7.0, z), 1.2), INK)
    s.add(box((8.2, 6.8, 4), (3.6, 0.9, 3.8), soft=0.5), dim)
    for x, m in ((6.2, RED), (8.0, BLUE)):
        s.add(rod((x, 7.0, 4), (x, 7.0, 10), 0.8), m)
    s.add(rod((10.4, 7.2, 4), (10.4, 7.2, 12.4), 1.2), GLASS)
    s.add(rod((10.4, 7.6, 6), (10.4, 7.6, 10.4), 1.2), GOO)
    s.add(both(lambda p: shape(p) - 1.0, lambda p: np.maximum(splat(-7.4, -9, 4.8, 2)(p[:, [0, 2]]), -p[:, 1])), GOO)
    for x, z, long in ((-9.4, -12, 7), (-6.2, -13, 4.4)):
        s.add(rod((x, 6.9, z), (x, 6.8, z - long), 1.3, 1.6), GOO)
    mark(s, shape, splat(-8.4, 7.4, 2.4, 4, 6), Finish("6A4A2A", 1.0, second="2E1E10", grain=2), 0.45)
    mark(s, shape, splat(-8.4, 7.4, 1.4, 4, 6), INK, 0.7)


def bin_bag(s):
    t = Sculpt()
    shape = torso(t, BIN, 0, 20, 16, 5.4, strap=5.0)
    shape = chiselled(melt(shape, box((0, 0, -14), (14, 6.4, 7), soft=4), 3), 6.5, 1.8, 6)
    s.add(cut(shape, ball((0, 1.5, 22), (5.2, 9, 7))), BIN)
    s.add(both(lambda p: shape(p) - 0.9, lambda p: np.abs(p[:, 2] + 17.4 - 0.5 * np.sin(p[:, 0])) - 1.3), TIES)
    for x in (-1, 1):  # tied at the bottom, which used to be the top
        s.add(path(curve([(2, 9, -17.4), (2 + x * 4, 10.4, -13.6), (2 + x * 7.4, 10, -16), (2 + x * 4, 9.6, -18.4), (2, 9, -17.4)], 13), [1.1] * 13), TIES)
        s.add(path([(2, 9.6, -17.4), (2 + x * 2.6, 10, -24)], [1.1, 1.0]), TIES)
        # The holes were torn, not cut.
        rot = turn((0, 0, 1), -x * 48)
        s.add(moved(ball((0, 0, 0), (3.9, 2.0, 5.4)), (x * 11.0, 4.4, 7.4), rot), Finish("08080A", 1.0, amount=0))
        s.add(chiselled(moved(ring((0, 0, 0), 4.6, 1.3, axis=1, squash=(0.85, 1.2)), (x * 11.0, 4.8, 7.4), rot), 2.6, 0.8, 3), Finish("5A5A6A", 0.2, second="34343E", grain=4))
    s.add(ball((2, 9.6, -17.4), 1.9), TIES)


def towel_folds(p, amount=2.2):
    t = np.clip((14 - p[:, 2]) / 34, 0, 1)
    return p[:, 1] + 3 + 3.0 * t - amount * (0.25 + 0.75 * t) * np.sin(p[:, 0] * 0.62)


def bath_towel(s):
    """It is a cape. Ask anybody."""
    edge = lambda p: np.maximum(np.abs(p[:, 0]) - np.interp(-p[:, 2], [-18, -10, 6, 20], [5, 11, 16, 19]), np.maximum(p[:, 2] - 18, -20.5 - p[:, 2]))
    cloth = lambda p, thick=1.1: smax(np.abs(towel_folds(p)) - thick, edge(p), 0.8) * 0.72
    s.add(cloth, TOWEL)
    for z, half in ((-8, 2.6), (-14, 1.5), (3, 1.5)):
        s.add(both(lambda p: cloth(p, 1.5), lambda p, z=z, half=half: np.abs(p[:, 2] - z) - half), BAND)
    s.add(both(lambda p: cloth(p, 1.3) - 1.4, lambda p: np.maximum(p[:, 2] + 19.8, np.abs((p[:, 0] % 2.4) - 1.2) - 0.75)), BAND)  # fringe
    s.add(rough(ring((0, 1.0, 17), 7.6, 3.0, squash=(1.05, 0.8)), 3, 0.7, 2), TOWEL)
    s.add(rough(ball((0, 8.6, 15.4), (3.4, 2.8, 3.0)), 3, 0.5, 4), TOWEL)
    for x in (-1, 1):
        s.add(rough(path([(0, 8.8, 15), (x * 4.4, 10, 11), (x * 5.6, 9.4, 6)], [2.0, 2.4, 2.8]), 3, 0.5, 5), TOWEL)
        s.add(rod((x * 5.3, 9.6, 7.6), (x * 5.5, 9.5, 6.4), 2.9), BAND)


def stained_shirt(s):
    """Nobody has asked, and nobody is going to."""
    shape = torso(s, SHIRTING, 11, 20, 15, 5.4, cuff=WHITE)
    for x in (-1, 1):
        s.add(moved(blade([(0, 2.6), (6.4, 4.6), (6.0, -1.0), (3.0, -4.2)], 0.9), (0, 6.4, 15.8), turn((0, 0, 1), 0) @ np.diag([x, 1.0, 1.0])), WHITE)
    mark(s, shape, sq(0, -4, 1.5, 17), WHITE, 0.55)
    s.add(box((-7.6, 6.7, 5.6), (3.4, 0.8, 3.6), soft=0.4), WHITE)
    stain = any_of(splat(3.6, -5.6, 7.0, 3, 4), dot(11, 4, 1.7), dot(-6.4, -11.4, 1.5), dot(8.8, 6.6, 1.0))
    mark(s, shape, stain, STAIN_EDGE, 0.75)
    mark(s, shape, lambda q: stain(q) + 1.1, STAIN, 1.05)
    s.add(rod((2, 6.9, -11), (1.8, 6.9, -17.6), 1.1, 1.5), STAIN)
    for z in (9, 3, -9, -15):
        s.add(ball((0, 7.4, z), 1.0), INK)


def sandwich_board(s):
    wood = Finish("A8743C", 0.8, second="744A20", grain=5)
    for y, a in ((8.5, 11), (-8.5, -11)):
        rot = turn((1, 0, 0), a)
        s.add(moved(box((0, 0, 0), (13.4, 0.7, 17.4)), (0, y, -2), rot), CLEAN)
        for x in (-1, 1):
            s.add(moved(box((x * 14, 0, 0), (1.5, 1.5, 19.4), soft=0.3), (0, y, -2), rot), wood)
            s.add(moved(box((0, 0, x * 17.4), (14, 1.3, 1.5), soft=0.3), (0, y, -2), rot), wood)
    for x in (-8, 8):
        s.add(path(curve([(x, 5.8, 13), (x, 5.0, 18), (x, 0, 21), (x, -5.0, 18), (x, -5.8, 13)], 11), [1.5] * 11), LEATHER)
        s.add(ball((x, 6.6, 14.8), 1.3), GOLD)


def bib(s):
    whole = lambda q: np.maximum(melt(lambda q: np.hypot(q[:, 0] / 1.0, q[:, 1] + 4) - 14.0, lambda q: np.maximum(np.abs(q[:, 0]) - 9.4, np.abs(q[:, 1] - 8) - 8), 5)(q), 6.6 - np.hypot(q[:, 0], q[:, 1] - 16.5))
    bend = lambda p: p[:, 1] + 0.014 * p[:, 0] ** 2 - 0.4 * np.sin(p[:, 0] * 0.6)
    sheet = lambda flat, a, b: lambda p: np.maximum(flat(p[:, [0, 2]]), np.maximum(a - bend(p), bend(p) - b)) * 0.85
    s.add(sheet(whole, -0.9, 0.9), BIB)
    s.add(sheet(lambda q: np.abs(whole(q) + 0.6) - 1.2, -1.4, 1.4), PIPING)
    for x in (-1, 1):  # tied behind the neck
        s.add(path(curve([(x * 7.6, 0, 15), (x * 6.6, -2, 19), (x * 1.4, -4, 21.4), (-x * 3.4, -4, 23.6)], 9), [0.9] * 9), PIPING)
    pocket = lambda p: np.maximum(whole(p[:, [0, 2]]) + 0.4, p[:, 2] + 9 + 0.03 * p[:, 0] ** 2)
    s.add(lambda p: np.maximum(pocket(p), np.maximum(-bend(p), bend(p) - 4.4 - 0.16 * np.minimum(p[:, 2] + 9, 0))) * 0.8, PIPING)
    for x, z in ((-6, -9.4), (-3.4, -7.6), (-0.6, -8.8), (5.4, -9.0)):
        s.add(ball((x, 3.4, z), 1.7), PEA)
    s.add(box((2.4, 3.2, -6.4), (1.2, 1.1, 4.2), turn((0, 1, 0), 20), soft=0.2), Finish("F0C048", 0.7, second="C08A20"))
    s.add(sheet(any_of(splat(-4.4, 2.6, 3.7, 2), dot(1.8, 6.4, 1.1), dot(-9.4, -2.4, 1.2)), 0, 1.7), SAUCE)
    s.add(sheet(any_of(splat(5.8, -1.6, 2.7, 1, 4), dot(8.4, 4, 0.9)), 0, 1.8), Finish("6E4A1E", 0.5, second="462C0E"))
    s.add(rod((-4, 1.8, 0), (-4.4, 1.6, -5), 1.0), SAUCE)


# ---- Hands and arms ------------------------------------------------------------------------------

PUNCH, CANVAS = Finish("CC1E1A", 0.22, second="861010"), Finish("F0EEE6", 0.7, second="C6C2B6")
KEEPER, NITRILE = Finish("8EE02A", 0.7, second="5AA014"), Finish("6CB4E4", 0.3, second="4A8CC0")
SHELL, PAD = Finish("D42A1A", 0.18, second="8E140C"), Finish("26262E", 0.95, second="141418", grain=3)
TWEED, SUEDE = Finish("9A8A62", 1.0, second="4E4430", grain=1.6, amount=0.95), Finish("6A3A1C", 0.9, second="452410", grain=4)
PASTRY, MEAT = Finish("D89A42", 0.55, second="985A1C", grain=4, amount=0.8), Finish("D88A7A", 0.7, second="A8584C", grain=2)
CLEAR = Finish("CFE6F0", 0.12, second="9CC0D0", grain=7, amount=0.6)
KNIT, KNIT_TRIM = Finish("C22A34", 1.0, second="80141E", grain=1.8, amount=0.8), Finish("F2ECDC", 1.0, second="C8BEA6", grain=1.8)
SOCK_A, SOCK_B = Finish("9A9CA6", 1.0, second="686A76", grain=2), Finish("4EA04A", 1.0, second="2C6A2A", grain=2)
GARDEN, SOIL = Finish("4E9A46", 0.95, second="2E6A2A", grain=3), Finish("5A3A1E", 1.0, second="34200E", grain=2)
TAPE = Finish("EDB94A", 0.1, second="C08A28", grain=6, amount=0.6)
BOBBLES = [Finish(a, 0.45, second=b) for a, b in (("F0409A", "A81E66"), ("38B8E8", "1E7EA8"), ("F8D028", "C09810"), ("58D060", "2E8E38"), ("F0702A", "A84410"), ("A85AE0", "6E2EA0"), ("F0EEE8", "C0BCB2"))]
PARK = [Finish(a, 0.4, glow=0.12, second=b) for a, b in (("FF3E9E", "C02070"), ("B8F02A", "80B010"), ("2AB4F8", "1880C0"), ("FF9A1E", "C86A08"))]
STRIPES = Finish("5E8ED0", 0.9, second="3E68A4")


def boxing_gloves(s):
    """They only want to talk."""
    for x, side in ((-11, -1), (11, 1)):
        s.add(ball((x, 0.5, 7), (9.6, 7.6, 10.4)), PUNCH)
        s.add(box((x, 0, -4), (7.0, 5.6, 7), soft=4), PUNCH, 4)
        s.add(path([(x + side * 5.4, 2, -4), (x + side * 11.4, 3.0, 1), (x + side * 11.6, 3.4, 7)], [3.2, 3.7, 3.5]), PUNCH, 0.5)
        s.add(spun([(5.4, -20), (7.8, -20), (7.2, -9), (4, -9), (4, -16), (5.4, -16)], (x, 0, 0), 0.4), CANVAS)
        s.add(ring((x, 0, -9.4), 7.0, 1.2), GOLD)
        for z in (-18, -15, -12):
            s.add(path([(x - 2.8, 7.7, z), (x + 2.8, 7.7, z + 1.8)], [0.8, 0.8]), INK)
        face = moved(ball((0, 0, 0), (5.6, 1.6, 5.6)), (x - side * 1.0, 7.2, 8.4), turn((1, 0, 0), 8))
        s.add(face, Finish("FFD22A", 0.4, second="E0A010"))
        mark(s, face, shifted(SMILE, x - side * 1.0, 8.6, 1.2), INK, 0.5)


def magicians_gloves(s):
    """Nothing up here."""
    pair(s, CANVAS, fingers=12, cuff=INK)
    for x in (-10, 10):
        for k in (-1, 0, 1):
            s.add(rod((x + k * 2.6, 3.5, -5), (x + k * 3.0, 3.7, 2), 0.55), INK)
        s.add(ring((x, 0, -17), 6.0, 2.2, squash=(1, 0.65)), INK)
        s.add(ball((x + 3, 4.0, -16.6), 1.1), GOLD)
    back, face = Finish("2A56B8", 0.5, second="1A3A80"), Finish("FBFAF4", 0.4, glow=0.02, amount=0)
    for x, y, z, a, flat, ink in ((-14, 5.4, 9, -20, HEART, lit("E02020", 0.15)), (15, -3.8, 12, 26, HEART, lit("E02020", 0.15)), (9.4, -4.8, 15, 6, STAR, INK)):
        rot = turn((0, 1, 0), a)
        s.add(moved(box((0, -0.5, 0), (6.4, 0.4, 9.0), soft=0.3), (x, y, z), rot), back)
        s.add(moved(box((0, 0.2, 0), (5.9, 0.5, 8.5)), (x, y, z), rot), face)
        s.add(moved(lambda p, flat=flat: np.maximum(flat(p[:, [0, 2]] / 0.72) * 0.72, np.abs(p[:, 1] - 0.6) - 0.6), (x, y, z + 0.4), rot), ink)
        for dx, dz in ((-4, 6.2), (4, -6.2)):
            s.add(moved(disc((dx, 0.6, dz), 1.1, 0.6, axis=1), (x, y, z), rot), ink)


def goalkeeper_gloves(s):
    """There it goes."""
    for x, side in ((-14.6, 1), (14.6, -1)):
        s.add(box((x, 0, -3), (8.0, 4.0, 8), soft=3.4), CANVAS)
        for k in range(4):
            at = x + (k - 1.5) * 4.7
            top = 16 - abs(k - 1.4) * 1.6
            s.add(rod((at, 0, 4), (at * 1.0 + (k - 1.5) * 0.7, 0, top), 2.7), KEEPER, 0.4)
            s.add(rod((at, 2.0, 5), (at + (k - 1.5) * 0.6, 2.0, top - 1), 1.7), INK)
        s.add(path([(x + side * 6, 0, -5), (x + side * 11.4, 1, 1), (x + side * 12, 1, 5)], [3.0, 2.8, 2.6]), KEEPER, 0.6)
        s.add(box((x, 3.4, -1.6), (5.4, 1.2, 4.2), soft=0.6), KEEPER)
        s.add(box((x, 0, -14), (7.2, 4.8, 3.6), soft=1.6), INK)
        s.add(box((x - side * 1, 4.8, -14), (4.4, 0.8, 2.2), soft=0.3), KEEPER)
    r, gold = 7.6, (1 + 5 ** 0.5) / 2
    at = V(0, 5, -13)
    spots = [V(*q) / np.linalg.norm(q) for a in (-1, 1) for b in (-gold, gold) for q in ((0, a, b), (a, b, 0), (b, 0, a))]
    spots = np.array(spots) @ turn((1, 0.4, 0), 25).T
    s.add(ball(at, r), WHITE)
    s.add(both(ball(at, r + 0.2), lambda p: (0.925 - (((p - at) / np.maximum(np.linalg.norm(p - at, axis=-1, keepdims=True), 1e-6)) @ spots.T).max(-1)) * r * 2), INK)


def cough_gloves(s):
    """These will be cold."""
    pair(s, NITRILE, fingers=12, cuff=Finish("8CC8EE", 0.3, second="6CA8D0"))
    tube = Finish("2A2C34", 0.4, second="16171C")
    s.add(path(curve([(-7, 6, -1), (-6, 7.4, -8), (0, 7.4, -14), (8, 7.0, -11), (12, 6.4, -3), (6, 6.8, 5), (3, 6.6, 12)], 25), [1.3] * 25), tube)
    s.add(path([(3, 6.6, 12), (-1, 6, 17), (-0.6, 5, 22)], [1.0, 0.9, 0.9]), STEEL)
    s.add(path([(3, 6.6, 12), (7.6, 6, 17), (7.8, 5, 22)], [1.0, 0.9, 0.9]), STEEL)
    for x in (-0.6, 7.8):
        s.add(ball((x, 5, 23), 1.7), tube)
    s.add(disc((-7.4, 6.4, 3), 5.4, 1.4, axis=1, soft=0.6), STEEL)
    s.add(disc((-7.4, 7.8, 3), 4.0, 0.7, axis=1), Finish("F4F4F0", 0.3, amount=0.1))


def foam_shape(size=1.0):
    """A hand that has only the one finger, seen from the front, with its wrist at the bottom."""
    fist = outline([(-9.6, -9), (9.0, -9), (9.6, 4), (8.4, 6.6), (5.4, 7.2), (3.8, 6.0), (1.4, 7.2), (-1.4, 6.2), (-2.4, 21), (-4.2, 23.6), (-7.4, 23.6), (-9.2, 21)])
    thumb = stroke([(-8, -5), (-13.4, -1), (-14.6, 4.4)], 3.2)
    cuff = outline([(-8, -17), (8, -17), (7.4, -8), (-7.4, -8)])
    flat = any_of(fist, thumb, cuff)
    return lambda p: smax(flat(p[:, [0, 2]] / size) * size, np.abs(p[:, 1]) - 4.6 * size, 2.0 * size)


ONE = any_of(stroke([(-1.8, 2.6), (0.6, 4.6), (0.6, -4.2)], 1.25), stroke([(-2, -4.4), (3.2, -4.4)], 1.25))


def foam_finger(s):
    """The same team."""
    shape = foam_shape()
    s.add(shape, RIVAL)
    mark(s, shape, shifted(ONE, 0.4, -2.2, 1.15), TEAM, 0.8)
    s.add(both(lambda p: shape(p) - 0.5, lambda p: np.abs(p[:, 2] + 14.4) - 1.7), TEAM)
    for z in (4.6, 0.8):  # the fingers that are folded
        mark(s, shape, stroke([(5.4, z), (9.6, z)], 0.45), Finish("B08A10", 0.8), 0.25)


def plaster_cast(s):
    """The best wishes are from people he does not like."""
    plaster, wool = Finish("F4F1E8", 0.95, second="CFCABC", grain=5), Finish("FFFFFF", 1.0, second="D8D8DC", grain=2)
    arm = rough(path([(-11, 0, 16), (-11, -1, -6), (-7, -1, -10), (6, 0, -8), (18, 0, -5)], [6.8, 7.4, 7.4, 6.6, 5.6]), 5, 0.5, 2)
    arm = both(both(arm, lambda p: p[:, 2] - 14), lambda p: p[:, 0] - 17)
    arm = cut(cut(arm, rod((-11, 0, 10), (-11, 0, 24), 5.0)), rod((12, 0, -6.4), (26, 0, -4), 4.0))
    s.add(arm, plaster)
    s.add(rough(ring((-11, 0, 14), 5.9, 1.5), 2, 0.4), wool)
    s.add(moved(rough(ring((0, 0, 0), 4.9, 1.4), 2, 0.4), (17, 0, -5.2), turn((0, 1, 0), 78)), wool)
    pens = [Finish(c, 0.5, amount=0.1) for c in ("E0201C", "1E60D8", "18984A", "8A2AC0", "F07814")]
    mark(s, arm, shifted(HEART, -11.4, 6.4, 0.78), pens[0], 0.55)
    mark(s, arm, any_of(stroke([(-15.4, -1.6), (-14, 1), (-12.6, -1.6), (-11.4, 0.8), (-10, -1.4), (-7, -0.6)], 0.65)), pens[1], 0.55)
    mark(s, arm, any_of(shifted(lambda q: np.abs(np.hypot(q[:, 0], q[:, 1]) - 4.0) - 0.55, -10.4, -9.4), shifted(SMILE, -10.4, -9.4)), pens[2], 0.55)
    mark(s, arm, stroke([(-3.6, -5.6), (-2, -3.4), (-0.8, -5.8), (0.6, -3.6), (1.8, -5.4), (6, -4)], 0.6), pens[3], 0.55)
    mark(s, arm, any_of(*[stroke([(x - 1.3, z - 1.3), (x + 1.3, z + 1.3)], 0.55) for x, z in ((-2, -11), (2, -10.6))], *[stroke([(x + 1.3, z - 1.3), (x - 1.3, z + 1.3)], 0.55) for x, z in ((-2, -11), (2, -10.6))]), pens[0], 0.55)
    mark(s, arm, shifted(STAR, 8.6, -8.6, 0.72), pens[4], 0.55)
    mark(s, arm, stroke([(8.4, -3.6), (9.8, -1.8), (11, -4), (12.6, -2.2), (14.4, -3.2)], 0.55), pens[1], 0.55)


FLAMES = outline([(-7, -9), (7, -9), (7.4, 1), (5.4, -1.6), (4.4, 5.4), (2.0, 0.6), (0.2, 7.6), (-2.2, 0.4), (-4.6, 4.6), (-5.4, -1.4), (-7.4, 1.6)])


def elbow_pads(s):
    """The skateboard comes on Tuesday."""
    for x in (-10, 10):
        s.add(cut(rough(spun([(0, -13), (6.6, -13), (8.0, 0), (6.8, 13), (0, 13)], (x, -1, 0), 0.6), 3, 0.3), disc((x, -1, 0), 5.4, 20)), PAD)
        for z in (-9.6, 9.6):
            s.add(cut(disc((x, -1, z), 8.6, 1.7, soft=0.5), disc((x, -1, z), 5.6, 4)), CANVAS)
        cap = lambda p, x=x: smax(ball((x, 3.4, 0), (8.2, 7.2, 10.4))(p), 3.0 - p[:, 1], 1.0)
        s.add(cap, SHELL)
        mark(s, cap, shifted(FLAMES, x, -1.0), Finish("FF9A18", 0.3, second="F07008"), 0.45)
        mark(s, cap, shifted(FLAMES, x, -3.2, 0.66), Finish("FFE040", 0.3, second="FFC020"), 0.85)
        for z in (-8, 8):
            s.add(ball((x, 7.8, z), 1.1), STEEL)


def elbow_patches(s):
    """There is a lot of chalk in this."""
    for x, lean in ((-9.4, -2.0), (9.4, 2.0)):
        arm = path(curve([(x - lean, -6, 18), (x, 2.4, 7), (x + lean * 0.6, 4.0, -1), (x, -1, -10), (x - lean, -6, -18)], 9), [6.6, 6.6, 6.7, 6.8, 6.6, 6.3, 6.0, 5.8, 5.6])
        arm = both(arm, lambda p: np.abs(p[:, 2]) - 17)
        arm = cut(cut(arm, rod((x - lean, -6, 14), (x - lean, -8, 24), 5.2)), rod((x - lean, -6, -14), (x - lean, -8, -24), 4.4))
        s.add(arm, TWEED)
        s.add(both(lambda p, arm=arm: arm(p) - 0.7, lambda p: np.abs(p[:, 2] + 14.6) - 1.9), Finish("6E6040", 1.0, second="3E3624", grain=2))
        for z in (-9.4, 11.6):
            mark(s, arm, sq(x, z, 9, 0.4), Finish("B0502E", 1.0), 0.25)
        oval = lambda q, x=x: (np.hypot((q[:, 0] - x) / 4.9, (q[:, 1] - 0.6) / 7.4) - 1) * 5.4
        mark(s, arm, oval, SUEDE, 0.9)
        stitches = any_of(*[dot(x + 3.9 * np.cos(a), 0.6 + 6.2 * np.sin(a), 0.62) for a in np.arange(12) * np.pi / 6])
        mark(s, arm, stitches, Finish("F0D8A0", 0.8), 1.3)


def sausage_rolls(s):
    """Protection, and lunch."""
    for x, a in ((-9, 7), (9, -5)):
        t = Sculpt()
        t.add(rough(box((0, 0, 0), (7.0, 6.4, 15.0), soft=5.2), 5, 0.5, 3), PASTRY)
        for z in (-1, 1):
            t.add(rough(rod((0, 0, z * 9), (0, 0, z * 12.6), 5.0, 4.6), 2, 0.6, 2), MEAT)
        for z in (-11, -3.6, 0, 3.6, 11):
            t.add(rod((-3.6, 6.2, z - 1.4), (3.6, 6.2, z + 1.4), 1.0), Finish("8A4E16", 0.7, second="6A380C"))
        for z in (-7.4, 7.4):
            t.add(cut(box((0, 0, z), (7.9, 7.3, 1.6), soft=0.6), box((0, 0, z), (5, 5, 4))), LEATHER)
            t.add(cut(box((2.0, 7.4, z), (2.3, 0.9, 2.4), soft=0.4), box((2.0, 8, z), (1.1, 2, 1.2))), GOLD)
        for f, m, blend in t.parts:
            s.add(moved(f, (x, 0, 0), turn((0, 1, 0), a)), m, blend)


def slice_of_bread(at, size=1.0):
    flat = any_of(sq(0, -1.6, 5.0, 4.6), dot(-2.6, 3.0, 3.3, 0.9), dot(2.6, 3.0, 3.3, 0.9))
    return lambda grow, thick, y: lambda p: smax(flat((p[:, [0, 2]] - V(at[0], at[2])) / size) * size - grow, np.abs(p[:, 1] - at[1] - y) - thick, 0.4)


def sandwich_bags(s):
    zipper = Finish("2A6AE0", 0.4, second="1A48A8")
    for x, a, full in ((-10, 5, True), (10, -6, False)):
        t = Sculpt()
        bag = lambda p: smax(np.maximum(np.abs(p[:, 0]) - 8.8, np.abs(p[:, 2] + 2) - 14), np.abs(p[:, 1]) - 1.2 - 2.6 * np.clip((10 - p[:, 2]) / 14, 0, 1), 2.4)
        t.add(chiselled(bag, 6, 0.9, 4 if full else 9), CLEAR)
        t.add(box((0, 0, 9.4), (9.0, 2.0, 0.9), soft=0.3), zipper)
        t.add(box((0, 0, 6.8), (9.0, 2.4, 0.6), soft=0.3), zipper)
        if full:
            bread = slice_of_bread((0, 3.2, -5.4), 1.05)
            t.add(bread(1.0, 0.7, -0.4), Finish("F0C84A", 0.5))  # cheese
            t.add(rough(bread(1.3, 0.5, 0.4), 2, 0.5), GREEN)
            t.add(bread(0.7, 1.0, 1.6), Finish("A8662A", 0.8, second="7E4818"))
            t.add(bread(-0.6, 1.0, 2.0), Finish("F6E6BE", 0.9, second="DCC490", grain=2))
        else:
            for u, v, r in ((-3, -10, 1.0), (1, -11, 1.3), (4, -9.4, 0.8), (-1, -7, 0.7)):
                t.add(ball((u, 3.9, v), r), BREAD)
        for f, m, blend in t.parts:
            s.add(moved(f, (x, 0, 1), turn((0, 1, 0), a)), m, blend)


FLAKE = any_of(*[stroke([(-4 * np.cos(a), -4 * np.sin(a)), (4 * np.cos(a), 4 * np.sin(a))], 0.6) for a in (np.pi / 6, np.pi / 2, 5 * np.pi / 6)],
               *[stroke([(1.4 * np.cos(a - 0.5) + 1.2 * np.cos(a), 1.4 * np.sin(a - 0.5) + 1.2 * np.sin(a)), (2.4 * np.cos(a), 2.4 * np.sin(a)), (1.4 * np.cos(a + 0.5) + 1.2 * np.cos(a), 1.4 * np.sin(a + 0.5) + 1.2 * np.sin(a))], 0.45) for a in np.arange(6) * np.pi / 3 + np.pi / 6])


def string_mittens(s):
    """So as not to lose them."""
    for x, side in ((-9.4, -1), (9.4, 1)):
        mitt = melt(box((x, 0, 3), (7.2, 4.2, 12), soft=4.1), path([(x + side * 5, 0, -4), (x + side * 10.6, 1, 3.4)], [3.6, 3.2]), 1.5)
        mitt = rough(mitt, 2, 0.35, 3)
        s.add(mitt, KNIT)
        s.add(both(lambda p, mitt=mitt: mitt(p) - 0.3, lambda p: 11.4 - p[:, 2] + 1.4 * np.sin(p[:, 0] * 1.5)), KNIT_TRIM)
        mark(s, mitt, shifted(FLAKE, x - side * 0.6, 3.4, 1.0), KNIT_TRIM, 0.6)
        cuff = lambda p, x=x: smax(np.hypot(p[:, 0] - x, p[:, 1] * 1.45) - 6.6 - 0.4 * np.cos(np.arctan2(p[:, 1], p[:, 0] - x) * 14), np.abs(p[:, 2] + 11.6) - 3.4, 1.0) * 0.8
        s.add(cuff, KNIT_TRIM)
    s.add(path(curve([(-9.4, 3, -14.6), (-10.5, 5, -19.5), (-5, 6, -22), (0, 6, -17), (4, 6, -13.6), (6.4, 6, -17), (2, 6, -22), (10, 5, -21), (9.4, 3, -14.6)], 33), [1.1] * 33), Finish("4E9AD8", 0.9, second="2E6AA0"))


def puppet_head(s, kind):
    """Faces +Y with its mouth open at the origin."""
    wool, inside, hair = (SOCK_A, Finish("C8283A", 0.9), ORANGE) if kind == 0 else (SOCK_B, Finish("C8283A", 0.9), Finish("6A34B0", 0.9, second="42186E"))
    s.add(rough(ball((0, 1, 3.4), (6.9, 9.4, 4.6)), 3, 0.3, 2), wool)
    s.add(rough(ball((0, 0, -3.8), (6.0, 7.8, 3.2)), 3, 0.3, 4), wool)
    s.add(ball((0, -4, 0), (6.6, 5.6, 6.0)), wool, 1.5)
    s.add(ball((0, 0.6, -0.6), (5.8, 7.8, 2.6)), inside)
    s.add(path([(0, 5, -1.4), (0.8, 9.6, -1.4), (1.2, 10.6, -4.2)], [2.0, 2.1, 1.9]), PINK)
    for x, r in ((-3.1, 2.7), (3.1, 2.7 if kind == 0 else 3.5)):
        at = V(x, 5.2, 7.4)
        s.add(ball(at, r), Finish("FAF8F0", 0.3, amount=0))
        s.add(ball(at + V(0.4 if kind else -x * 0.12, r * 0.72, 0.1), r * 0.52), INK)
    for k in range(7):
        a = k * 1.05
        s.add(path([(1.6 * np.cos(a), -2 + 1.8 * np.sin(a), 6.6), (3.4 * np.cos(a), -2.4 + 3.4 * np.sin(a), 10.6), (5.6 * np.cos(a), -2.6 + 4.4 * np.sin(a), 9.6 - k % 3)], [1.2, 1.2, 0.9]), hair)


def sock_puppets(s):
    """One of them does all the talking."""
    for x, kind, spin in ((-9.6, 0, 6), (9.6, 1, 34)):
        wool, trim = (SOCK_A, RED) if kind == 0 else (SOCK_B, YELLOW)
        arm = both(rough(path([(x, -3, 4), (x, -4, -8), (x, -4, -24)], [6.0, 5.4, 6.4]), 4, 0.4, kind), lambda p: -19 - p[:, 2])
        s.add(cut(arm, rod((x, -4, -26), (x, -4, -15), 4.8)), wool)
        for z in (-17, -13):
            s.add(both(lambda p, arm=arm: arm(p) - 0.45, lambda p, z=z: np.abs(p[:, 2] - z) - 1.1), trim)
        place(s, lambda t, kind=kind: puppet_head(t, kind), (x, 1, 7), turn((0, 0, 1), spin))


def gardening_gloves(s):
    """The hole is the only thing they have ever dug."""
    cream = Finish("EADFC0", 0.95, second="C0B088", grain=5)
    pair(s, GARDEN, fingers=11, cuff=cream)
    for x, side in ((-10, 1), (10, -1)):
        for k in range(4):
            at = x + (k - 1.5) * 3.6
            top = 14 - abs(k - 1.4) * 1.5
            s.add(rod((at, 0, top - 3.0), (at, 0, top), 2.25, 2.05), cream if (x, k) != (-10, 1) else BARE)
        for a, b in ((-3.4, -6), (3.6, -7.6), (3.4, 2.4), (-4.0, 1.6)) if x > 0 else ((-3.6, -7), (4.0, -8)):  # daisies
            s.add(ball((x + a, 3.4, b), (1.7, 0.9, 1.7)), WHITE)
            s.add(ball((x + a, 4.2, b), 0.7), YELLOW)
        s.add(rough(ball((x + side * 4, 2.4, 9.6), (3.4, 1.4, 1.8)), 2, 0.6, 4), SOIL)
    # And a finger out of the end of another.
    s.add(rod((-11.8, 0, 13), (-11.8, 0, 17.6), 1.9, 1.7), BARE)
    s.add(ball((-11.8, 1.5, 18.2), (1.1, 0.5, 1.3)), Finish("F4D0B8", 0.4))
    s.add(rough(ring((-10, 3.7, -1), 3.6, 0.9, axis=1), 2, 0.5, 2), Finish("2C5A28", 1.0))
    s.add(ball((-10, 2.4, -1), (3.5, 1.7, 3.5)), BARE)
    s.add(rod((0, -5, -22), (0, -5, -12), 1.9, 1.6), RED)
    s.add(rod((0, -5, -12), (0, -5, -5), 0.9), STEEL)
    s.add(moved(blade([(-3.6, -4), (3.6, -4), (4.0, 6), (0, 15), (-4.0, 6)], 1.2), (0, -5, 0)), STEEL)


def hair_bobbles(s):
    """You never know."""
    for k, (x, z, a) in enumerate(((-12, 11, 20), (1, 14, -30), (13.4, 9, 60), (-5.4, 0.6, -70), (8.4, -3.6, 10), (-13.4, -10, 120), (0.4, -13, 160), (13.6, -14, 210))):
        y, m = (2.4 if k % 2 else -1.6), BOBBLES[k % 7]
        if k in (3, 6):  # the sort made of cloth
            s.add(lambda p, x=x, y=y, z=z: (np.hypot(np.hypot(p[:, 0] - x, p[:, 2] - z) - 5.0, p[:, 1] - y) - 2.5 - 0.6 * np.cos(np.arctan2(p[:, 2] - z, p[:, 0] - x) * 11)) * 0.75, m)
            continue
        s.add(ring((x, y, z), 5.4, 1.15, axis=1), m)
        c, d = np.cos(np.radians(a + 90)), np.sin(np.radians(a + 90))
        for u in (-2.2, 2.2):
            s.add(ball((x + 5.6 * c - u * d, y + 1.0, z + 5.6 * d + u * c), 2.35), Finish("F8E83A", 0.15, second="E0B010") if k == 1 else m)


def sticky_tape(s):
    """All of it."""
    at = lambda p: np.hypot(p[:, 0] + 3, p[:, 2] - 2)
    tube = lambda inner, outer, half: lambda p: np.maximum(np.maximum(at(p) - outer, inner - at(p)), np.abs(p[:, 1]) - half)
    s.add(tube(9.4, 16.0, 5.0), TAPE)
    s.add(tube(7.8, 9.6, 5.3), CARD)
    for r in (11.6, 13.8):
        s.add(tube(r - 0.25, r + 0.25, 5.25), Finish("A87E30", 0.3))
    line = curve([(-3, 0, 18.2), (6, 0, 17.6), (15, 0, 14), (18.6, 0, 6), (15.6, 0, -2), (17, 0, -8), (22.6, 0, -9), (23, 0, -15), (17, 0, -17), (13.4, 0, -13.4), (10, 0, -18.4), (0, 0, -20)], 41)
    flat = stroke([(q[0], q[2]) for q in line], 0.75)
    s.add(lambda p: np.maximum(flat(p[:, [0, 2]]), np.abs(p[:, 1]) - 4.6 + 0.8 * (np.abs((p[:, 1] % 1.6) - 0.8)) * (p[:, 0] < 1.4) * (p[:, 2] < -16)), TAPE)


def park_wristbands(s):
    """All inclusive, since the summer before last."""
    sun = any_of(dot(0, 0, 1.3), *[stroke([(1.9 * np.cos(a), 1.9 * np.sin(a)), (2.6 * np.cos(a), 2.6 * np.sin(a))], 0.35) for a in np.arange(8) * np.pi / 4])
    for k, (x, y, z, a) in enumerate(((-10.6, 3, -9, 10), (10.6, 3, -10, -12), (-10.4, -4, 8, -14), (10.6, -4, 8, 12))):
        t = Sculpt()
        band = spun([(8.3, -3.7), (9.3, -3.7), (9.3, 3.7), (8.3, 3.7)], soft=0.1)
        t.add(band, PARK[k])
        t.add(box((9.2, 5.6, 0), (4.4, 0.45, 3.2), turn((0, 0, 1), -38), soft=0.2), PARK[k])  # the end that nobody cuts off
        t.add(ball((5.4, 7.6, 0), 1.6), WHITE)
        t.add(both(lambda p: band(p) - 0.35, lambda p: np.maximum(np.minimum(sun(p[:, [0, 2]] - V(-2.2, 0)), np.abs(np.abs(p[:, 2]) - 3.0) - 0.35), -p[:, 1])), WHITE if k != 1 else INK)
        for f, m, blend in t.parts:
            s.add(moved(f, (x, y, z), turn((0, 1, 0), a) @ turn((1, 0, 0), 14)), m, blend)


def just_sleeves(s):
    """The rest of it is on somebody else's hanger."""
    wire = Finish("AEB6C0", 0.3, 0.8)
    s.add(path([(-16, 0, 10.6), (0, 0, 17), (16, 0, 10.6), (-16, 0, 10.6)], [0.9] * 4), wire)
    s.add(path(curve([(0, 0, 17), (0, 0, 20), (3, 0, 22.4), (0.6, 0, 25.6), (-2.6, 0, 24)], 11), [0.9] * 11), wire)
    for x in (-1, 1):
        a, b = V(x * 11.5, 0, 8), V(x * 13.4, 1.4, -17)
        along = lambda p, a=a, b=b: np.clip((a[2] - p[:, 2]) / (a[2] - b[2]), -0.3, 1.2)
        arm = rough(path([a, (a + b) / 2 + V(x * 0.8, 1, 0), b], [6.6, 5.8, 5.2]), 5, 0.5, 4)
        torn = lambda p: p[:, 2] - 8.4 - 1.7 * np.abs((p[:, 0] * 0.42 + p[:, 1] * 0.2) % 2 - 1)
        arm = cut(both(both(arm, torn), lambda p: -19 - p[:, 2]), rod(a - V(0, 0, 3), a + V(0, 0, 12), 5.2))
        s.add(arm, CANVAS)
        mid = lambda p, along=along, x=x: x * 11.5 + x * (1.9 * along(p) + 1.4 * np.sin(np.clip(along(p), 0, 1) * np.pi))
        s.add(both(lambda p, arm=arm: arm(p) - 0.3, lambda p, mid=mid: np.maximum(np.abs((p[:, 0] - mid(p) + 1.6) % 3.2 - 1.6) - 0.62, -15 - p[:, 2])), STRIPES)
        s.add(cut(both(rod(b - V(0, 0, 6), b + V(0, 0, 2), 5.9), lambda p: np.abs(p[:, 2] + 16.4) - 3.0), rod(b - V(0, 0, 9), b + V(0, 0, 3), 4.6)), STRIPES)
        s.add(ball(b + V(x * 1.0, 6.0, 0.6), 1.2), GOLD)
        s.add(box((x * 11.5, 3.6, 11), (1.3, 4.2, 3.0), turn((1, 0, 0), 14), soft=0.4), RED)  # pegs


# ---- Legs ------------------------------------------------------------------------------------------

RUBBER, WET = Finish("7A8246", 0.6, second="525A2A", grain=8), Finish("4A5428", 0.25, second="2E3618", grain=8)
LYCRA, HAZARD = Finish("2C3040", 0.3, second="181A26", grain=9), Finish("C8F020", 0.5, second="90B410")
SIGN = Finish("1E78E8", 0.4, second="1454A8")
PLAID, PLAID_BAND = Finish("B8241E", 0.95, second="861410", grain=5), Finish("1E5A36", 0.95, second="103A22", grain=5)
PJ, PJ_BAND, MUD = Finish("8EC4EE", 0.95, second="6AA0CC", grain=8), Finish("FAF8F0", 0.95, second="D8D4C8", grain=8), Finish("5E3E20", 1.0, second="3C2610", grain=3)
JEAN, THREAD = Finish("4A74B4", 0.95, second="2E4C80", grain=3), Finish("F0A030", 0.7)
STRAW, STRAW_DARK = Finish("DCC058", 0.9, second="8EA03A", grain=3, amount=0.9), Finish("8AA03A", 0.9, second="5E7424", grain=3)
WOOLLY = Finish("E6DAC0", 1.0, second="B4A488", grain=1.6, amount=0.8)
WOOLLY_TRIM = Finish("B83A2E", 1.0, second="7E221A", grain=2)
PETALS = [Finish(a, 0.7, second=b) for a, b in (("FF4E8E", "C82A64"), ("FFFFFF", "E0D8D0"), ("FF8A2A", "D05E0C"))]


def flower(s, at, m, size=1.0, middle=YELLOW, rot=None):
    t = Sculpt()
    for k in range(5):
        a = k * 1.2566
        t.add(ball((2.3 * np.cos(a), 0, 2.3 * np.sin(a)), (1.9, 0.9, 1.9)), m)
    t.add(ball((0, 0.8, 0), 1.2), middle)
    for f, m, blend in t.parts:
        s.add(moved(f, at, rot, size), m, blend)


def waders(s):
    """The tide line says how far."""
    t = Sculpt()
    trousers(t, WET, long=27, r=6.2, end=5.4)
    for f, m, blend in t.parts[:-1]:
        s.add(moved(f, (0, 0, -4)), m, blend)
    bib_ = lambda grow: lambda p: np.maximum((np.hypot(p[:, 0] / 11.6, p[:, 1] / 7.0) - 1) * 7.0 - grow, np.maximum(8 - p[:, 2], p[:, 2] - 21 + 0.012 * p[:, 0] ** 2 * (p[:, 1] < 0)))
    hole = lambda p: np.maximum((np.hypot(p[:, 0] / 10.2, p[:, 1] / 5.6) - 1) * 5.6, 15 - p[:, 2])
    s.add(cut(bib_(0), hole), WET, 1.5)
    s.add(both(cut(bib_(0.4), hole), lambda p: 14 + 0.5 * np.sin(p[:, 0]) - p[:, 2]), RUBBER)
    s.add(both(cut(bib_(0.8), hole), lambda p: np.abs(p[:, 2] - 13.4 - 0.5 * np.sin(p[:, 0])) - 0.6), Finish("DCEBF0", 0.3, second="A8C8D4"))
    for x in (-1, 1):
        s.add(path(curve([(x * 7.4, 6.4, 18), (x * 9.4, 5, 23), (x * 10, 0, 26), (x * 9, -5, 23), (x * 7, -6.6, 18)], 11), [1.4] * 11), RED)
        s.add(box((x * 7.4, 6.8, 18), (2.2, 1.0, 2.0), soft=0.4), GOLD)
        s.add(ball((x * 8.8, 3.6, -20.6), (6.2, 9.4, 4.8)), INK)
        s.add(rod((x * 8.6, 0, -20), (x * 8.6, 0, -13.6), 6.2, 6.0), INK, 2)
        s.add(ring((x * 8.6, 0, -13.4), 5.8, 1.2), RUBBER)
    # Somebody else is in there.
    scale = Finish("F08A2A", 0.3, second="C85A10", grain=3)
    s.add(rod((0, 1.5, 14), (0, 1.5, 28), 4.4, 1.9), scale)
    s.add(moved(blade([(0, -1), (7.4, 7.4), (6.0, 11.6), (0, 7.6), (-6.0, 11.6), (-7.4, 7.4)], 1.7), (0, 1.5, 27.4)), scale)


def sporran(s, at, size):
    """It holds the keys, and the kilt down."""
    t = Sculpt()
    t.add(box((0, 0, -1.6), (4.6, 1.7, 4.6), soft=1.6), Finish("8A5226", 0.6, second="5A3214", grain=4))
    t.add(both(box((0, 0, -1.6), (5.1, 2.2, 5.1), soft=1.6), lambda p: 0.4 - p[:, 2]), GOLD)
    for x in (-2.8, 0, 2.8):
        t.add(ball((x, 2.0, -1.8), 1.0), GOLD)
        t.add(rod((x, 2.2, -2.8), (x, 2.6, -8.0), 0.8, 1.4), WHITE)
    for f, m, blend in t.parts:
        s.add(moved(f, at, None, size), m, blend)


def kilt_lift(a):
    return 8.0 * np.exp(-((np.angle(np.exp(1j * (a - 0.35)))) / 0.8) ** 2)


def kilt(s):
    """There it is again."""
    cloth = flared(-18, 12, 11, 17, folds=0.8, many=16, hem=kilt_lift, wind=9.0)
    s.add(cloth, PLAID)

    def lines(p, wide, high):
        p = blown(p, -18, 12, 9.0)
        a = np.arctan2(p[:, 1], p[:, 0])
        return np.minimum((np.abs((a * 8 / (2 * np.pi)) % 1 - 0.5) - wide) * 11, np.abs((p[:, 2] + 18 - kilt_lift(a)) % 10 - 5) - high)
    s.add(both(lambda p: cloth(p) - 0.3, lambda p: lines(p, 0.13, 1.4)), PLAID_BAND)
    s.add(both(lambda p: cloth(p) - 0.5, lambda p: lines(p, 0.022, 0.32)), Finish("E0B83A", 0.8, second="B08A20"))
    s.add(flared(9.4, 14, 11.8, 12.4, thick=2.4), INK)
    s.add(box((0, 8.2, 11.8), (3.0, 1.0, 2.4), soft=0.4), STEEL)
    sporran(s, (1.2, 10.6, 0.4), 1.0)


def info_sign(s, shape, x, z, size=1.0):
    """The one at every tourist office."""
    ys = np.linspace(0, 16, 120)
    y = ys[shape(np.stack([np.full(120, x), ys, np.full(120, z)], -1)) < 0].max()
    lean = turn((0, 0, 1), -np.degrees(np.arctan2(x - np.sign(x) * 6.4, 7.0)))
    s.add(moved(disc((0, 0.3, 0), 3.7 * size, 1.1, axis=1, soft=0.3), (x, y, z), lean), SIGN)
    s.add(moved(disc((0, 1.4, 1.9 * size), 0.85 * size, 0.6, axis=1), (x, y, z), lean), CLEAN)
    s.add(moved(box((0, 1.4, -0.8 * size), (0.75 * size, 0.6, 1.6 * size)), (x, y, z), lean), CLEAN)


def cycling_shorts(s):
    """Nobody asked for any of it."""
    trousers(s, LYCRA, long=22, r=6.4, end=6.4)
    shape = so_far(s)
    s.add(both(lambda p: shape(p) - 0.35, lambda p: np.maximum(11.2 - np.abs(p[:, 0]) - 0.1 * (p[:, 2] - 4), p[:, 2] - 17.4)), HAZARD)
    strip(s, shape, -11, -8.0, HAZARD, 0.5)
    for x, z, size in ((-5.6, 10.6, 1.05), (5.8, 6.4, 1.25), (-7.2, 0.4, 1.3), (7.4, -4.0, 1.0)):
        info_sign(s, shape, x, z, size)


def pyjama_bottoms(s):
    trousers(s, PJ, r=6.8, end=6.2, belt=PJ_BAND)
    shape = so_far(s)
    mid = lambda p: np.sign(p[:, 0]) * np.interp(-p[:, 2], [-13, 2, 18], [5, 7, 8.5])
    s.add(both(lambda p: shape(p) - 0.3, lambda p: np.maximum(np.abs((p[:, 0] - mid(p) + 2.1) % 4.2 - 2.1) - 0.72, p[:, 2] - 17)), PJ_BAND)
    s.add(both(lambda p: shape(p) - 0.7, lambda p: p[:, 2] + 18.4 + 1.6 * np.sin(p[:, 0] * 0.9 + p[:, 1])), MUD)  # it had been raining
    for x in (-1, 1):
        s.add(path(curve([(0, 7.4, 17.6), (x * 4.6, 8.6, 19), (x * 5.4, 8.8, 15), (0, 7.8, 17)], 9), [0.8] * 9), RED)
        s.add(path([(0, 7.8, 17), (x * 2.0, 8.6, 10), (x * 2.6, 8.4, 6)], [0.8, 0.8, 0.9]), RED)


POCKET = outline([(-3.7, 3.4), (3.7, 3.4), (3.7, -2.4), (0, -4.6), (-3.7, -2.4)])


def backwards_trousers(s):
    """He is walking away from you. He is not."""
    trousers(s, JEAN, r=6.4, end=5.4, belt=JEAN)
    shape = so_far(s)
    mark(s, shape, any_of(stroke([(0, 18), (0, 3)], 0.4), stroke([(-11, 14.4), (0, 11.4), (11, 14.4)], 0.4)), THREAD, 0.35)
    for x in (-6.0, 6.0):
        mark(s, shape, shifted(POCKET, x, 6.6, 1.12), THREAD, 0.7)
        mark(s, shape, lambda q, x=x: shifted(POCKET, x, 6.6, 1.12)(q) + 0.75, Finish("5E8ACC", 0.95, second="3E60A0", grain=3), 1.1)
        mark(s, shape, stroke([(x - 2.8, 6.6), (x, 5.0), (x + 2.8, 6.6)], 0.35), THREAD, 1.4)
    s.add(box((6.4, 6.0, 19), (3.4, 0.9, 2.1), turn((0, 0, 1), -20), soft=0.3), LEATHER)
    for x in (-8.4, 0):
        s.add(box((x, 6.6 - 0.02 * x * x, 19), (0.7, 0.8, 2.3)), THREAD)
    # A comb, in what is now the front.
    s.add(box((-6.6, 8.0, 11.8), (2.8, 0.6, 1.1), soft=0.2), RED)
    for k in range(5):
        s.add(box((-8.9 + k * 1.15, 8.0, 14.2), (0.36, 0.5, 1.9)), RED)
    s.add(box((0, -5.4, 22.6), (2.4, 0.4, 2.2)), WHITE)


def grass_skirt(s):
    ragged = lambda a: 1.6 + 1.6 * np.sin(a * 13) + 1.4 * np.sin(a * 29 + 1)
    s.add(flared(-19, 11, 10, 17.5, folds=1.5, many=26, hem=ragged, thick=2.2), STRAW)
    s.add(flared(-11, 11.6, 10.8, 16.6, folds=1.7, many=17, hem=lambda a: 1.5 * ragged(a + 1), thick=2.2), STRAW_DARK)
    s.add(rough(flared(8.6, 13.4, 11.6, 12.2, thick=3.0), 2, 0.6), Finish("A87A34", 0.9, second="6E4C1A", grain=2))
    for k, x in enumerate((-10, -5.2, 0, 5.2, 10)):
        y = 8.2 * np.sqrt(max(1 - (x / 13.2) ** 2, 0)) + 0.8
        flower(s, (x, y, 11 - (k % 2) * 1.2), PETALS[k % 3], 1.12, rot=turn((0, 0, 1), -x * 4.4))


def long_johns(s):
    """Seen from behind, which is where the buttons are."""
    trousers(s, WOOLLY, r=5.9, end=3.9)
    shape = so_far(s)
    strip(s, shape, -23, -18.4, WOOLLY_TRIM, 0.5)
    strip(s, shape, 17.2, 22, WOOLLY_TRIM, 0.5)
    flap = outline([(-8.6, 14.6), (8.6, 14.6), (8.6, 4.6), (6.6, 0.4), (-6.6, 0.4), (-8.6, 4.6)])
    mark(s, shape, flap, WOOLLY_TRIM, 0.9)
    mark(s, shape, lambda q: flap(q) + 1.0, WOOLLY, 1.5)
    for x, y in ((-6.6, 7.2), (-0.6, 8.2), (5.6, 7.4)):
        s.add(ball((x, y, 11.6), (1.8, 1.1, 1.8)), WOOLLY_TRIM)


# ---- Feet ------------------------------------------------------------------------------------------
# One of each, at x = 0.

FUR, FACE = Finish("B08A5C", 1.0, second="6E4C2C", grain=2.4, amount=0.8), Finish("F4E2B8", 0.95, second="D8BC84", grain=5)
FIN, FIN_RIB = Finish("FF7A14", 0.35, second="D85404", grain=9), Finish("22242C", 0.4, second="121318")
SKATE, WHEEL = Finish("F4F2EE", 0.4, second="C8C6C0", grain=9), Finish("FF4E9A", 0.4, second="C82A6A")
LANE_A, LANE_B, LANE_C = Finish("C8261E", 0.4, second="8A120E"), Finish("2456B0", 0.4, second="163672"), Finish("F0E6CC", 0.5, second="C8BA94")
PATENT = Finish("2A2A34", 0.08, second="16161C", grain=9)
GREY_SOCK = Finish("8C929E", 1.0, second="5E6470", grain=2)
NEWS = Finish("E8E2D0", 0.95, glow=0.02, second="CFC8B4", grain=5)
SOCK_RED, SOCK_GREEN, SPOTS = Finish("D82E2A", 1.0, second="981A18", grain=2), Finish("2E9A5A", 1.0, second="1A6A3A", grain=2), Finish("F6D63A", 1.0, second="CCA41A", grain=2)
LID = Finish("F07020", 0.6, second="B84C0C", grain=9)
SANDAL = Finish("8A5426", 0.75, second="5A3414", grain=4)


def sloth_slipper(s):
    """It has not opened its eyes yet either."""
    shoe(s, 0, FUR, sole=GOLD, top=-1.0, toe=-4.0, thick=2.2, inside=FACE)
    s.add(rough(ring((0, -6.4, -2.4), 5.2, 1.7, squash=(0.92, 1.2)), 2, 0.5, 3), GOLD)
    s.add(rough(ball((0, 8.4, -4.2), (8.0, 7.6, 7.2)), 2.4, 0.5, 5), FUR, 1.5)
    s.add(ball((0, 11.4, -4.6), (6.1, 6.0, 5.4)), FACE)
    dark = Finish("4A2E1A", 0.8, second="2E1A0C")
    for x in (-1, 1):
        s.add(moved(ball((0, 0, 0), (2.9, 1.7, 1.5)), (x * 3.3, 15.6, -3.8), turn((0, 1, 0), x * 24)), dark)
        s.add(path([(x * 1.9, 17.3, -3.4), (x * 3.0, 17.3, -4.1), (x * 4.3, 16.7, -4.0)], [0.45] * 3), FACE)
    s.add(ball((0, 17.0, -5.4), (1.6, 1.1, 1.1)), INK)
    s.add(path([(-2.6, 16.3, -7.2), (-1.2, 16.9, -8.0), (1.2, 16.9, -8.0), (2.6, 16.3, -7.2)], [0.45] * 4), dark)
    for x in (-3.6, 0, 3.6):  # it is holding on
        s.add(path([(x * 1.9, 4.0 - abs(x) * 0.2, -11.4), (x * 1.9, 9 - abs(x) * 0.2, -12.4)], [1.5, 1.0]), FACE)


def lazy_slippers(s):
    for x, a in ((-9.6, 12), (9.6, 26)):
        place(s, sloth_slipper, (x * 1.12, 0, -3), turn((0, 0, 1), a), 1.16)
    gold = Finish("FFD450", 0.3, glow=0.75, second="FFB020", amount=0.5)
    for x, z, size, a in ((-3.4, 3.0, 0.8, -8), (3.0, 8.0, 1.1, 8), (11.6, 13.2, 1.45, -6)):
        s.add(moved(lambda p, size=size: np.maximum(ZED(p[:, [0, 2]] / size) * size, np.abs(p[:, 1]) - 1.2), (x, -4, z), turn((0, 1, 0), a)), gold)


def flipper(s):
    """Longer than they need to be."""
    sole = lambda p: melt(rod((0, -9, -12), (0, 4, -12), 5.4, 6.0), rod((0, 4, -12), (0, 8, -12), 6.0, 6.2), 2)(p)
    pocket = both(lambda p: melt(rod((0, -8, -10.6), (0, 6, -10), 5.6, 6.0), rod((0, 6, -10), (0, 11, -11.6), 5.8, 4.4), 2)(p), lambda p: -14.4 - p[:, 2])
    s.add(cut(pocket, box((0, -9.4, -3), (3.9, 9.4, 7.0), soft=2)), FIN_RIB)
    s.add(both(sole, lambda p: np.abs(p[:, 2] + 13.4) - 1.0), FIN_RIB)
    wide = lambda p: np.interp(p[:, 1], [6, 14, 30, 36], [5.6, 8.4, 12.2, 12.6])
    level = lambda p: p[:, 2] + 12.4 + 0.004 * np.clip(p[:, 1] - 8, 0, None) ** 2
    end = lambda p: p[:, 1] - 36 + 0.022 * p[:, 0] ** 2
    fin = lambda thick: lambda p: np.maximum(np.maximum(np.abs(p[:, 0]) - wide(p), np.abs(level(p)) - thick), np.maximum(4 - p[:, 1], end(p))) * 0.85
    s.add(fin(0.9), FIN)
    for u in (-0.93, -0.36, 0.36, 0.93):
        s.add(both(fin(2.0), lambda p, u=u: np.maximum(np.abs(p[:, 0] - u * wide(p)) - 0.95, p[:, 1] - 33)), FIN_RIB)
    s.add(both(fin(1.3), lambda p: np.abs(p[:, 1] - 28) - 1.6), YELLOW)


def flippers(s):
    up = np.array([[-1.0, 0, 0], [0, 0, 1], [0, 1, 0]])  # stood on their heels
    for x, a in ((-11, -9), (11, 9)):
        place(s, flipper, (x, 6, -9), turn((0, 1, 0), a) @ turn((1, 0, 0), 10) @ up, 0.86)


def roller_skate(s, squat=False):
    shape = shoe(s, 0, SKATE, sole=LANE_A, high=9, top=1.5, toe=-4.4, thick=2.2, heel=0.0, r=5.4)
    strip(s, shape, 6.4, 9, LANE_A, 0.6)
    laces(s, 0, shape, (0.4, 3.0, 5.6), LANE_A, 0.75)
    s.add(both(lambda p: shape(p) - 0.4, lambda p: np.abs(p[:, 1] + 4.0 + (p[:, 2] + 4) * 0.5) - 1.2), WHEEL)
    s.add(both(lambda p: shape(p) - 0.4, lambda p: np.abs(p[:, 1] + 0.4 + (p[:, 2] + 4) * 0.5) - 1.2), YELLOW)
    down, wide = (-14.4, 6.6) if squat else (-19.0, 4.6)
    for y in (-8.4, 8.2):
        s.add(box((0, y, -16 if not squat else -15), (2.2, 2.6, 2.6), soft=0.5), STEEL)
        s.add(rod((-wide, y, down), (wide, y, down), 1.0), STEEL)
        for x in (-1, 1):
            s.add(disc((x * wide, y, down), 3.8, 1.9, axis=0, soft=0.7), WHEEL)
            s.add(disc((x * (wide + 1.9), y, down), 1.5, 0.5, axis=0), STEEL)
    s.add(rod((0, 13.4, -14), (0, 15.6, -16.4), 0.9), STEEL)  # where the brake was


def roller_skates(s):
    both_feet(s, roller_skate, spin=-44, gap=9, ahead=5.5)


def bowling_shoe(s, number=True):
    shape = shoe(s, 0, LANE_A, sole=Finish("C89858", 0.6, second="946A34"), top=0.2, toe=-5.0, thick=2.0, heel=1.4, inside=LANE_C)
    s.add(both(lambda p: shape(p) - 0.35, lambda p: p[:, 1] + 3.4 + 0.3 * (p[:, 2] + 8)), LANE_B)
    s.add(both(lambda p: shape(p) - 0.6, lambda p: np.abs(p[:, 1] + 2.4 + 0.3 * (p[:, 2] + 8)) - 1.1), LANE_C)
    s.add(both(lambda p: shape(p) - 0.45, lambda p: 8.4 - p[:, 1] - 0.05 * p[:, 0] ** 2), LANE_C)
    laces(s, 0, shape, (0.6, 3.0, 5.4), LANE_C, 0.75)
    if number:  # whose they are is written on the back
        s.add(both(lambda p: shape(p) - 0.7, lambda p: np.maximum(np.hypot(p[:, 0], p[:, 2] + 6.2) - 4.0, p[:, 1] + 9)), LANE_C)
        s.add(both(lambda p: shape(p) - 1.2, lambda p: np.maximum(stroke([(1.6, -8.6), (-1.6, -5.4), (-1.4, -4.2), (0.2, -3.6), (1.6, -4.6), (1.4, -5.8), (-1.4, -5.6)], 0.62)(p[:, [0, 2]]), p[:, 1] + 9)), INK)


def bowling_shoes(s):
    place(s, lambda t: bowling_shoe(t, False), (-9.4, 3, 0), turn((0, 0, 1), -46))
    place(s, bowling_shoe, (9.6, 1, 0), turn((0, 0, 1), 158))
    pin = [(0, -16), (3.6, -16), (5.0, -10), (6.2, -4), (5.6, 3), (3.4, 9), (2.7, 13), (3.5, 17), (3.7, 20), (2.4, 23.4), (0, 24.6)]
    s.add(spun(pin, (1, -13, 0), 0.4), Finish("F8F6F0", 0.15, second="DCD8CC"))
    for z in (10.4, 13.6):
        s.add(ring((1, -13, z), 3.1 if z < 12 else 2.9, 0.8), LANE_A)


def tap_shoe(s):
    shape = shoe(s, 0, PATENT, sole=INK, top=-0.6, toe=-5.0, thick=1.8, heel=3.0, inside=Finish("C83A3A", 0.8))
    foot = footprint(0)
    s.add(lambda p: smax(np.maximum(foot(p) - 1.5, 5.2 - p[:, 1]), np.abs(p[:, 2] + 15.0) - 1.1, 0.4), STEEL)
    s.add(lambda p: smax(np.maximum(foot(p) - 1.3, p[:, 1] + 4), np.abs(p[:, 2] + 18.0) - 1.0, 0.4), STEEL)
    for x in (-1, 1):
        s.add(path(curve([(0, 2.4, -1.4), (x * 4.4, 4.0, 0.8), (x * 5.6, 2.6, -1.2), (x * 3.6, 1.2, -2.0), (0, 2.4, -1.4)], 13), [1.0] * 13), WHITE)
        s.add(path([(0, 2.6, -1.4), (x * 3.4, 6.0, -3.4)], [1.0, 0.9]), WHITE)
    s.add(ball((0, 2.4, -1.6), 1.5), WHITE)
    s.add(both(lambda p: shape(p) - 0.3, lambda p: np.abs(p[:, 1] - 6.4) - 0.5), Finish("6A6A7A", 0.1))


def tap_shoes(s):
    """Everybody knows where he is."""
    place(s, tap_shoe, (-8.6, 3, 0), turn((0, 0, 1), -32))
    place(s, tap_shoe, (9.4, -3, 4.5), turn((0, 0, 1), -32) @ turn((1, 0, 0), 30))
    loud = lit("FFE040", 0.8)
    for a, b in (((16, 14, -8), (18, 17, -4)), ((19, 11, -11), (23.6, 13, -9.4)), ((18, 9, -15.4), (22.6, 11, -17))):
        s.add(rod(a, b, 1.1, 0.7), loud)


def sock(s, finish, toe=None, high=13.0, r=5.0, cuff=None):
    """Gives back its shape. The foot in it is flat on the floor."""
    shape = path([(0, -6.4, high + 6), (0, -6.4, -3), (0, -5.6, -8), (0, 0, -9.6), (0, 8.4, -10)], [r + 0.9, r, r + 0.3, r - 0.2, r - 0.1])
    shape = both(both(shape, lambda p: p[:, 2] - high), lambda p: -14.0 - p[:, 2], 1.0)
    shape = cut(shape, rod((0, -6.4, high - 5), (0, -6.4, high + 9), r - 0.5))
    s.add(shape, finish)
    if toe:
        s.add(both(lambda p: shape(p) - 0.3, lambda p: np.minimum(8.0 - p[:, 1], np.maximum(p[:, 1] + 6.0 + (p[:, 2] + 9) * 0.6, p[:, 2] + 3.4))), toe)
    if cuff:
        strip(s, shape, high - 3.4, high, cuff, 0.5)
    return shape


def crumpled(at, r, seed):
    return chiselled(ball(at, r), 4.0, 1.9, seed)


def news_sock(s):
    sock(s, GREY_SOCK, Finish("C8423A", 1.0, second="8E2420", grain=2), high=9)


def news_page(s, at, rot, size=1.0, seed=0, headline=True):
    """A sheet that has been scrunched up and has not come all the way back."""
    wave = lambda p: p[:, 1] - 0.9 * np.sin(p[:, 0] * 0.55 + seed) - 0.5 * np.sin(p[:, 2] * 0.7 + seed * 2)
    edge = lambda p, wide, low, high: np.maximum(np.abs(p[:, 0]) - wide, np.maximum(low - p[:, 2], p[:, 2] - high))
    s.add(moved(lambda p: np.maximum(np.abs(wave(p)) - 0.65, edge(p, 4.6, -7, 6.4 + 0.0)) * 0.75, at, rot, size), NEWS)
    ink = lambda flat: lambda p: np.maximum(np.abs(wave(p)) - 0.95, flat(p[:, [0, 2]])) * 0.75
    lines = [sq(1.9, z, 1.6, 0.36) for z in (1.5, 0.0, -1.5)] + [sq(0, z, 3.6, 0.36) for z in (-3.2, -4.7)]
    s.add(moved(ink(any_of(*lines)), at, rot, size), Finish("A09C90", 0.9, second="8A867C"))
    if headline:
        s.add(moved(ink(any_of(sq(0, 4.0, 3.6, 0.95), sq(-1.9, 0.0, 1.6, 1.9))), at, rot, size), Finish("33333A", 0.9, second="26262C"))


def news_top(s):
    """What is sticking out of it, turned to where it will be looked at from."""
    for ahead, aside, up, round_, side, seed in ((-3.0, 2.2, 17.0, 60, -14, 2), (0.6, -1.4, 13.6, 72, 8, 1)):
        rot = turn((0, 0, 1), round_)
        news_page(s, V(0, -6.4, up) + rot @ V(aside, ahead, 0), rot @ turn((1, 0, 0), -10) @ turn((0, 1, 0), side), 1.25, seed)


def news_socks(s):
    both_feet(s, lambda t: (news_sock(t), news_top(t)), spin=-46, gap=8.6, ahead=4.5)


def striped_sock(s):
    shape = sock(s, SOCK_RED, high=15)
    s.add(both(lambda p: shape(p) - 0.3, lambda p: np.abs((np.where(p[:, 1] > -2 + 0.4 * (p[:, 2] + 8), p[:, 1] + 9.4, -p[:, 2] + 2.0)) % 6.0 - 3.0) - 1.4), WHITE)


SPOTTED = [(x, y, z) for x, y, z in ((4.6, -6, 11), (-4.6, -6, 11), (0, -1.4, 7), (0, -11.4, 7), (4.8, -6, 2.4), (-4.8, -6, 2.4), (0, -1, -2), (0, -11, -1.4), (4.6, -5, -7), (-4.6, -5, -7), (3, 2, -6), (-3, 2, -6), (0, 6, -5), (4.6, 7, -9), (-4.6, 7, -9), (0, 12.6, -8.6))]


def spotted_sock(s):
    shape = sock(s, SOCK_GREEN, high=8, cuff=SPOTS)
    s.add(both(lambda p: shape(p) - 0.35, lambda p: np.min([np.linalg.norm(p - V(*q), axis=-1) for q in SPOTTED], axis=0) - 2.0), SPOTS)


def odd_socks(s):
    """There is another pair like it at home."""
    both_feet(s, striped_sock, spotted_sock, spin=-46, gap=8.6, ahead=5)


def shoebox(s, tissue=True):
    """Size nine, it says."""
    s.add(cut(box((0, 1, -9.6), (7.8, 15, 5.2), soft=0.4), box((0, 1, -6), (7.0, 14.2, 7.4))), CARD)
    lid = cut(box((0, 1, -4.2), (8.6, 15.8, 2.2), soft=0.4), box((0, 1, -6.2), (7.8, 15, 2.8)))
    s.add(cut(lid, ball((0, -6, -2), (5.6, 6.6, 6))), LID)
    s.add(box((0, 16.6, -4.2), (3.4, 0.5, 1.2)), WHITE)
    s.add(box((-0.6, 16.4, -10.2), (5.4, 0.6, 3.0)), WHITE)
    shoe_ = outline([(-4.4, -2), (4.4, -2), (4.4, -0.4), (0.8, 0.6), (-1, 2), (-4.2, 2)])
    s.add(lambda p: np.maximum(shoe_(p[:, [0, 2]] - V(-0.6, -10.2)), np.abs(p[:, 1] - 16.8) - 0.6), INK)
    if tissue:
        s.add(chiselled(cut(ball((0, -6, -2.4), (6.4, 7.2, 3.6)), ball((0, -6, 1.6), (3.8, 4.6, 5))), 3, 1.0, 4), Finish("F6F4F0", 0.8, second="CFD4DC", grain=4))


def shoeboxes(s):
    place(s, shoebox, (-9.6, 2, -1), turn((0, 0, 1), -24))
    place(s, shoebox, (10.4, -3, -1), turn((0, 0, 1), -10))


def sandal(s):
    shape = sock(s, Finish("F6F4EE", 1.0, second="D0CCC0", grain=2), high=12)
    for z in (6.4, 10.2):
        strip(s, shape, z - 1.0, z + 1.0, LANE_B if z < 8 else LANE_A, 0.35)
    foot = footprint(0)
    s.add(lambda p: smax(foot(p) - 1.0, np.abs(p[:, 2] + 14.4) - 1.4, 0.5), SANDAL)
    s.add(lambda p: smax(foot(p) - 1.1, np.abs(p[:, 2] + 16.4) - 0.9, 0.4), INK)
    for test in (lambda p: np.abs(p[:, 1] - 7.0) - 2.2, lambda p: np.maximum(np.abs(p[:, 1] - 1.0) - 1.7, p[:, 2] + 3.4),
                 lambda p: np.maximum(np.abs(p[:, 2] + 3.2 + 0.25 * p[:, 1]) - 1.5, 0 * p[:, 0] - 1), lambda p: np.maximum(np.abs(p[:, 1] + 5.6) - 1.4, p[:, 2] + 3.0)):
        s.add(both(lambda p: shape(p) - 1.0, test), SANDAL)
    s.add(cut(box((5.4, 0.2, -4.0), (0.9, 2.2, 2.0), soft=0.3), box((6, 0.2, -4.0), (2, 1.0, 0.9))), GOLD)
    s.add(cut(box((-5.4, 0.2, -4.0), (0.9, 2.2, 2.0), soft=0.3), box((-6, 0.2, -4.0), (2, 1.0, 0.9))), GOLD)


def sandals(s):
    """On purpose."""
    both_feet(s, sandal, spin=-44, gap=8.6, ahead=5)


STUFF = {
    "DressingGownOfWorkingFromHome": dressing_gown, "ShirtOfATeamYouDontSupport": team_shirt, "LifeJacketOfOverreacting": life_jacket,
    "WaistcoatOfSnookerAmbitions": waistcoat, "LabCoatOfNoQualifications": lab_coat, "BinBagWithArmHoles": bin_bag,
    "BathTowelWornAsACape": bath_towel, "ShirtWithASuspiciousStain": stained_shirt, "SandwichBoardBothSidesBlank": sandwich_board,
    "BibForMessyEaters": bib,
    "BoxingGlovesOfConflictResolution": boxing_gloves, "MagiciansGlovesOfObviousPalming": magicians_gloves,
    "GoalkeeperGlovesOfLettingOneIn": goalkeeper_gloves, "GlovesOfAskingYouToCough": cough_gloves, "FoamFingerOfBlindSupport": foam_finger,
    "SandwichBagsOnePerHand": sandwich_bags, "MittensOnAString": string_mittens, "SockPuppetsOfPoorCompany": sock_puppets,
    "GardeningGlovesWithAHole": gardening_gloves,
    "PlasterCastEverybodySigned": plaster_cast, "ElbowPadsOfAMidlifeCrisis": elbow_pads, "ElbowPatchesOfTenure": elbow_patches,
    "SausageRollsStrappedOn": sausage_rolls, "HairBobblesSeveral": hair_bobbles, "StickyTapeAppliedGenerously": sticky_tape,
    "WristbandsFromAHolidayPark": park_wristbands, "SleevesNoShirt": just_sleeves,
    "WadersOfGettingInTooDeep": waders, "KiltOfUnexpectedBreezes": kilt, "CyclingShortsOfTooMuchInformation": cycling_shorts,
    "PyjamaBottomsWornOutside": pyjama_bottoms, "TrousersWornBackwards": backwards_trousers, "GrassSkirt": grass_skirt,
    "LongJohnsOfNobodysBusiness": long_johns,
    "SlippersOfDoingItTomorrow": lazy_slippers, "FlippersOfCommittingToTheBit": flippers, "RollerSkatesOfNoBrakes": roller_skates,
    "BowlingShoesYouForgotToGiveBack": bowling_shoes, "TapShoesOfNotSneakingUp": tap_shoes, "NewspaperStuffedInSocks": news_socks,
    "OddSocks": odd_socks, "ShoeboxesNotTheShoes": shoeboxes, "SandalsWithSocks": sandals}
