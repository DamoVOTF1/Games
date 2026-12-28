"""The top tier. Everyday things that somebody upstairs has had a word with: white gold, red light and a halo each.
The same rules as in stuff.py.
"""
from stuff_held import between
from stuff_worn import *

HOLY = Finish("FFF0CC", 0.24, 0.7, glow=0.05, second="DDBE84", grain=10, amount=0.45)
TRIM = Finish("FFC84A", 0.25, 0.8, glow=0.06, second="C88A1E", grain=7, amount=0.5)
HALO = lit("FFE6A0", 1.0)
RAY = lit("FF2A2A", 1.0)
DOWN = Finish("FFFDF6", 0.8, glow=0.06, second="E2D8C4", grain=6, amount=0.4)


def halo(s, at, r, rot=None, thick=1.5, rays=0, reach=6.0, gap=2.6, start=0.0):
    """A ring of light, and red rays standing off it all the way round."""
    s.add(moved(ring((0, 0, 0), r, thick), at, rot), HALO)
    for k in range(rays):
        a = start + 2 * np.pi * k / rays
        c, d = np.cos(a), np.sin(a)
        far = r + gap + thick + (reach if k % 2 == 0 else reach * 0.55)
        s.add(moved(rod(((r + gap + thick) * c, (r + gap + thick) * d, 0), (far * c, far * d, 0), 1.25, 0.5), at, rot), RAY)


# ---- Up close ------------------------------------------------------------------------------------

def nans_rolling_pin(s):
    """It says EAT UP. It is not a suggestion."""
    wood = Finish("D09A58", 0.7, second="F6E6C8", grain=5, amount=0.7)
    mid, r = 38, 8.8
    s.add(spun([(0, -30), (3.0, -29.4), (4.4, -27), (3.8, -24.4), (2.5, -22.6), (3.1, -12), (3.3, -4), (2.6, 7), (4.6, 9.6), (4.6, 12), (0, 12)]), HOLY)
    s.add(spun([(0, 64), (4.6, 64), (4.6, 66.4), (2.6, 68.4), (3.3, 76), (2.6, 83), (3.8, 85), (4.4, 87.4), (3.0, 90), (0, 90.6)]), HOLY)
    body = disc((0, 0, mid), r, 27, soft=1.6)
    s.add(body, wood)
    for z in (15.4, 60.6):
        s.add(between(body, z - 1.5, z + 1.5, 0.8), TRIM)
    # Burnt in along both sides, still hot.
    pen = {"E": [[(1, 0), (0, 0), (0, 1), (1, 1)], [(0, 0.5), (0.8, 0.5)]], "A": [[(0, 0), (0.5, 1), (1, 0)], [(0.22, 0.38), (0.78, 0.38)]],
           "T": [[(0, 1), (1, 1)], [(0.5, 1), (0.5, 0)]], "U": [[(0, 1), (0, 0.3), (0.25, 0), (0.75, 0), (1, 0.3), (1, 1)]],
           "P": [[(0, 0), (0, 1), (0.8, 1), (1, 0.82), (1, 0.62), (0.8, 0.44), (0, 0.44)]]}
    wide, high, u, lines = 5.6, 9.6, -19.4, []
    for c in "EAT UP":
        for line in pen.get(c, []):
            lines.append(stroke([(u + x * wide, (z - 0.5) * high) for x, z in line], 0.95))
        u += wide + 2.3 if c != " " else 4.0
    words = any_of(*lines)
    for side in (1, -1):
        s.add(both(lambda p: body(p) - 0.45, lambda p, side=side: words(np.stack([p[:, 2] - mid, -r * np.arctan2(side * p[:, 0], side * p[:, 1])], -1))), RAY)
    # Flour, where she took hold of it.
    for a, z in ((75, 24), (100, 50), (-80, 44), (-105, 25)):
        c, d = np.sin(np.radians(a)), np.cos(np.radians(a))
        s.add(both(lambda p: body(p) - 0.5, rough(ball((r * c, r * d, z), (5, 5, 6)), 3, 1.4, z)), Finish("FFFFFF", 1.0, amount=0))
    halo(s, (0, 0, 74), 15, turn((1, 0, 0), 26) @ turn((0, 1, 0), 10), 1.6, 14, 8, 2.4)


# ---- From a distance -----------------------------------------------------------------------------

def restraining_order(s):
    """He is to stay at least one hundred metres away, and stop shooting people."""
    half = [(2.6, 0), (4.4, 9), (12, 18), (15, 28), (10, 41), (-3, 52), (-7.4, 58), (-4.6, 63)]
    thick = [3.6, 3.6, 3.9, 4.0, 3.5, 2.7, 2.2, 1.8]
    for up in (1, -1):
        pts = curve([(x, 0, up * z) for x, z in half], 22)
        s.add(path(pts, np.interp(np.linspace(0, 7, 22), range(8), thick)), HOLY)
        s.add(ball((-4.2, 0, up * 63.6), 3.0), TRIM)
        s.add(ring((-7, 0, up * 57), 2.8, 1.2), TRIM)
        # A small wing on each limb, five feathers to a wing.
        for k, (long, way) in enumerate(((27, 62), (26, 46), (23, 30), (18, 14), (12, -4))):
            a = np.radians(way)
            b = V(13.6 + 0.5 * k, 0, up * (31.5 - 3.3 * k))
            e = V(np.cos(a), 0, up * np.sin(a))
            bend = V(np.cos(a + 0.5), 0, up * np.sin(a + 0.5))
            f = path([b, b + e * long * 0.55, b + e * long * 0.8 + bend * long * 0.22], [2.4, 3.2, 1.0])
            s.add(both(f, lambda p, k=k: np.abs(p[:, 1] - 0.35 * (k - 2)) - 1.5), DOWN if k % 2 == 0 else Finish("F2E2C0", 0.8, second="D0B88C", grain=6, amount=0.4))
        s.add(ball((14, 0, up * 25), (4.2, 4.2, 7)), TRIM)
    s.add(rod((-7.4, 0, -57), (-7.4, 0, 57), 0.7), lit("FF5A4A", 0.8))
    # The heart, in the hollow, and taped off.
    love = lambda q: HEART((q - V(17, 0.6)) / 2.35) * 2.35
    heart_ = lambda p: smax(love(p[:, [0, 2]]), np.abs(p[:, 1]) - 5.0, 4.0)
    s.add(heart_, lit("FF2238", 0.75))
    c, d = np.cos(np.radians(32)), np.sin(np.radians(32))
    along = lambda p: (p[:, 0] - 17) * c + p[:, 2] * d
    across = lambda p: np.abs((p[:, 2] - 0.4) * c - (p[:, 0] - 17) * d) - 2.7
    s.add(both(lambda p: heart_(p) - 0.8, across), Finish("FFFFFF", 0.6, amount=0))
    s.add(both(lambda p: heart_(p) - 1.15, lambda p: np.maximum(across(p) + 0.05, np.abs(((along(p) + 0.5 * p[:, 2]) / 7.0) % 1 - 0.5) * 7.0 - 1.7)), Finish("C8101A", 0.6, amount=0))
    for k, z in enumerate(np.arange(-8.4, 8.5, 2.8)):
        x = np.interp(abs(z), [0, 9], [2.6, 4.4])
        s.add(ring((x, 0, z), 3.0, 1.55), Finish("FFFFFF", 0.6, amount=0) if k % 2 else Finish("D8141E", 0.6, amount=0))
    # Served on him in person.
    sway = lambda p: 5.4 + 1.3 * np.sin((p[:, 2] + 34) * 0.24)
    deed = lambda p: np.maximum(np.abs(p[:, 1] - sway(p)) - 0.8, np.maximum(np.abs(p[:, 0] - 15) - 9.4, np.abs(p[:, 2] + 48) - 13.6)) * 0.9
    s.add(deed, Finish("FFF6DC", 0.9, glow=0.05, second="E8D6A8", grain=9, amount=0.4))
    lines = [sq(15, -39.4, 6.8, 1.5)] + [sq(15 - 0.9 * (k % 2), -44.6 - 3.3 * k, 7.2 - 0.9 * (k % 2), 0.7) for k in range(3)]
    for y, back in ((0, False), (0, True)):
        s.add(both(lambda p: deed(p) - 0.35, lambda p, back=back: np.maximum(any_of(*lines)(p[:, [0, 2]]), (p[:, 1] - sway(p)) * (1 if back else -1))), INK)
    s.add(path([(9.4, 0, -40), (10, 3, -36.5), (15, 5.4, -35.4)], [0.9, 0.9, 1.1]), Finish("D8141E", 0.6, amount=0))
    for x in (17.6, 21.4):
        s.add(moved(box((0, 0, 0), (1.3, 0.5, 5), soft=0.2), (x, 7.4, -62), turn((0, 1, 0), (x - 19.5) * 6)), Finish("D8141E", 0.6, amount=0))
    many(s, 10, lambda c, d, k: s.add(ball((19.5 + 3.1 * c, 7.2, -56.4 + 3.1 * d), (1.5, 1.3, 1.5)), lit("FF2A2A", 0.8)))
    s.add(disc((19.5, 7.6, -56.4), 3.2, 1.3, axis=1, soft=0.5), lit("FF2A2A", 0.8))
    halo(s, (-5, 0, 72.5), 10.5, turn((1, 0, 0), 24) @ turn((0, 1, 0), -14), 1.4)
    for a in (-24, -8, 8, 24):
        c, d = np.cos(np.radians(a)), np.sin(np.radians(a))
        s.add(rod((18 + 14 * c, 0, 17 * d), (18 + 23 * c, 0, 28 * d), 1.4, 0.6), RAY)


# ---- Magic ---------------------------------------------------------------------------------------

def the_remote(s):
    """The one that was down the back of the sofa. It does all the tellies."""
    s.add(spun([(0, -60), (2.6, -58), (3.9, -54), (2.6, -50), (2.5, -30), (2.8, 0), (2.5, 22), (2.7, 28), (5.2, 31), (6.4, 34), (3, 38), (0, 38)]), HOLY)
    for z in (-47, -18, 19, 25):
        s.add(ring((0, 0, z), 2.8, 1.5), TRIM)
    mid = 66.0
    case = box((0, 0, mid), (14.0, 4.4, 31), soft=3.0)
    s.add(case, HOLY)
    for side in (1, -1):
        # The same on both sides, because he never knows which way up it is.
        s.add(box((0, side * 3.9, mid), (11.4, 1.0, 28.4), soft=0.5), Finish("17171E", 0.2, second="0C0C12", grain=20))
        y = side * 5.0
        s.add(disc((-6.6, y, 89), 3.2, 1.1, axis=1, soft=0.4), RAY)
        s.add(ring((0, y, 75.8), 6.6, 1.9, axis=1), HOLY)
        s.add(disc((0, y, 75.8), 2.7, 1.1, axis=1), RAY)
        for j in range(4):
            for k in range(3):
                s.add(box(((k - 1) * 7.0, y, 62.4 - 6.2 * j), (2.5, 1.0, 2.0), soft=0.4), RAY)
    # And the sun behind it, like something you would carry through a town on a cushion.
    s.add(ring((0, 0, mid + 4), 24, 1.7, axis=1), HALO)
    for k in range(18):
        a = 2 * np.pi * k / 18
        c, d = np.sin(a), np.cos(a)
        if d < -0.8 or abs(c) < 0.5 and d > 0:
            continue
        far = 41 if k % 2 == 0 else 35
        s.add(rod((28.6 * c, 0, mid + 4 + 28.6 * d), (far * c, 0, mid + 4 + far * d), 1.7, 0.6), RAY if k % 2 == 0 else HALO)
    for x, far in ((-9, 107), (0, 111), (9, 107)):
        s.add(rod((x, 0, 100), (x * 1.4, 0, far), 1.7, 0.6), RAY if x == 0 else HALO)


# ---- Hands ---------------------------------------------------------------------------------------

QUILT = Finish("FFFBF0", 0.9, second="E4D8C0", grain=5, amount=0.5)
SEAM = Finish("E4CE9C", 0.9, amount=0)
FLAMES = Finish("FF2414", 0.4, glow=1.0, second="FF7A20", grain=5, amount=0.7)


def quilted(s, shape, flat, size=7.4, wide=0.45, out=0.22):
    """Stitched down along diagonal lines. flat says where each point is on the cloth."""
    s.add(shape, QUILT)

    def lines(p):
        q = flat(p)
        a, b = (q[:, 0] + q[:, 1]) / 1.414 / size, (q[:, 0] - q[:, 1]) / 1.414 / size
        return np.minimum(np.abs(a - np.round(a)), np.abs(b - np.round(b))) * size - wide
    s.add(both(lambda p: shape(p) - out, lines), SEAM)


def sunburst(x, z, r, many_=8):
    """A small sun, drawn on paper."""
    pts = [(x + np.sin(k * np.pi / many_) * r * (1 if k % 2 == 0 else 0.52), z + np.cos(k * np.pi / many_) * r * (1 if k % 2 == 0 else 0.52)) for k in range(2 * many_)]
    return outline(pts)


def almighty_gloves(s):
    """Rated for the heat of creation. Do not tumble dry."""
    for x, side in ((-12, 1), (12, -1)):
        mitt = melt(melt(box((x, 0, -2), (8.4, 4.4, 13), soft=4.2), ball((x, 0, 8), (8.6, 4.9, 8.6)), 2), path([(x - side * 6, 0, -4), (x - side * 11.4, 0, 3.4)], [4, 3.8]), 2)
        quilted(s, mitt, lambda p, x=x: np.stack([p[:, 0] - x, p[:, 2] - 3.4], -1))
        for back in (False, True):
            mark(s, mitt, sunburst(x, 3.4, 6.6), RAY, 0.7, back)
            mark(s, mitt, dot(x, 3.4, 2.0), HALO, 1.2, back)
        s.add(ring((x, 0, -15), 7.7, 1.9, squash=(1, 0.62)), TRIM)
        s.add(ring((x + side * 8.4, 0, -19), 2.4, 0.8, axis=1), TRIM)
        for k in range(8):
            a = 2 * np.pi * k / 8 + 0.35
            c, d = np.cos(a), np.sin(a)
            long = 9.5 if k % 2 == 0 else 6.5
            at = V(x + 7.6 * c, 4.8 * d, -16)
            s.add(path([at, at + V(2.6 * c, 2.6 * d, 1.5), at + V(3.6 * c, 3.8 * d, long * 0.6), at + V(2.4 * c, 2.8 * d, long)], [1.6, 2.1, 1.5, 0.3]), FLAMES)
        s.add(moved(ring((0, 0, 0), 6.2, 1.0), (x, 0, 21.6), turn((1, 0, 0), 14)), HALO)


WEAPONS_FOUND = {"NansRollingPin": nans_rolling_pin, "CupidsRestrainingOrder": restraining_order, "TheRemoteControl": the_remote}
STUFF = {"OvenGlovesOfTheAlmighty": almighty_gloves}
